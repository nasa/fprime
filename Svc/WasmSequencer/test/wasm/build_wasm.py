#!/usr/bin/env python3
# ======================================================================
# build_wasm.py
#
# Regenerates the binary WebAssembly test modules for the WasmSequencer
# unit tests from the WAT sources in ./src
#
# Every module is given the `fp1` CRC32 header section the sequencer checks
# at load time (see "Custom Sections" in docs/sdd.md), as a sequence built
# for flight would be.
#
# Requirements, on PATH:
#   - `wat2wasm` (from WABT), built with custom page-size support
#   - `fprime-wasm`, whose `transform --only header` adds the `fp1` header
#
# Usage:  python3 build_wasm.py
# ======================================================================

import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "src")

# Bytes of a module up to its `fp1` header: the Wasm magic and version
WASM_PREAMBLE_SIZE = 8
# The `fp1` header: section id 0, size 8, name length 3, "fp1", then the CRC32
FP1_PREFIX = b"\x00\x08\x03fp1"
FP1_HEADER_SIZE = len(FP1_PREFIX) + 4
# Larger than WasmSequencerConfig::LOAD_READ_CHUNK_SIZE several times over, so the
# module is read, and its CRC computed, across several chunks
MULTICHUNK_PAD_SIZE = 1500


def add_header(paths: list[str]) -> bool:
    """Give each module the `fp1` header, in place"""
    fprime_wasm = shutil.which("fprime-wasm")
    if fprime_wasm is None:
        print("ERROR: fprime-wasm not found on PATH.", file=sys.stderr)
        return False
    result = subprocess.run(
        [fprime_wasm, "transform", "--only", "header", *paths],
        capture_output=True,
        text=True,
    )
    if result.returncode != 0:
        print(f"FAIL fprime-wasm transform:\n{result.stderr}", file=sys.stderr)
        return False
    return True


def build_wat() -> bool:
    wat2wasm = shutil.which("wat2wasm")
    if wat2wasm is None:
        print("ERROR: wat2wasm not found on PATH (install WABT).", file=sys.stderr)
        return False

    ok = True
    built: list[str] = []
    for name in sorted(os.listdir(SRC)):
        if not name.endswith(".wat"):
            continue
        src_path = os.path.join(SRC, name)
        out_path = os.path.join(HERE, name[:-4] + ".wasm")
        cmd = [wat2wasm, "--enable-custom-page-sizes", src_path, "-o", out_path]
        result = subprocess.run(cmd, capture_output=True, text=True)
        if result.returncode != 0:
            print(f"FAIL {name}:\n{result.stderr}", file=sys.stderr)
            ok = False
        else:
            built.append(out_path)

    ok = add_header(built) and ok
    for out_path in built:
        size = os.path.getsize(out_path)
        print(
            f"  {os.path.basename(out_path)[:-5]}.wat -> {os.path.basename(out_path)} ({size} bytes)"
        )
    return ok


# Hand-crafted modules written so far, reported once they are final
HAND_CRAFTED: list[str] = []


def write(name: str, data: bytes) -> str:
    path = os.path.join(HERE, name)
    with open(path, "wb") as f:
        f.write(data)
    HAND_CRAFTED.append(name)
    return path


def read(name: str) -> bytes:
    with open(os.path.join(HERE, name), "rb") as f:
        return f.read()


def leb128(value: int) -> bytes:
    """Unsigned LEB128 encoding of `value`"""
    out = bytearray()
    while True:
        byte = value & 0x7F
        value >>= 7
        if value:
            out.append(byte | 0x80)
        else:
            out.append(byte)
            return bytes(out)


def read_leb128(data: bytes, offset: int) -> tuple[int, int]:
    """Decode an unsigned LEB128 at `offset`: returns (value, offset past it)"""
    value = 0
    shift = 0
    while True:
        byte = data[offset]
        offset += 1
        value |= (byte & 0x7F) << shift
        shift += 7
        if not byte & 0x80:
            return value, offset


def custom_section(name: bytes, payload: bytes) -> bytes:
    body = leb128(len(name)) + name + payload
    return b"\x00" + leb128(len(body)) + body


def strip_header(module: bytes) -> bytes:
    """`module` without its `fp1` header"""
    assert module[WASM_PREAMBLE_SIZE:].startswith(
        FP1_PREFIX
    ), "module has no fp1 header"
    return module[:WASM_PREAMBLE_SIZE] + module[WASM_PREAMBLE_SIZE + FP1_HEADER_SIZE :]


def build_invalid() -> bool:
    # malformed.wasm: bad magic/version -- fails at the very first decode step. Not a
    # Wasm module, so it cannot be given an `fp1` header either.
    write("malformed.wasm", b"\x00not-a-wasm-module\x00")

    # truncated.wasm: valid magic + version, then cut off mid-stream -> EOF-class
    # decode error. Its `fp1` header covers the bytes it does have, so the CRC
    # matches and the decode error is what fails the load.
    truncated = write(
        "truncated.wasm",
        b"\x00asm"  # magic
        + b"\x01\x00\x00\x00"  # version 1
        + b"\x01\x07\x01",  # start of a type section, declared len 7, then EOF
    )
    return add_header([truncated])


def build_crc() -> bool:
    """Modules for the `fp1` CRC checks, derived from empty.wasm (built by build_wat)"""
    with_header = read("empty.wasm")
    no_header = strip_header(with_header)

    # crc_missing.wasm: a valid module with no `fp1` header at all
    write("crc_missing.wasm", no_header)

    # crc_bad_stored.wasm: the header's stored CRC is wrong; the rest of the module is intact
    crc_at = WASM_PREAMBLE_SIZE + len(FP1_PREFIX)
    stored = bytes(b ^ 0xFF for b in with_header[crc_at : crc_at + 4])
    write(
        "crc_bad_stored.wasm", with_header[:crc_at] + stored + with_header[crc_at + 4 :]
    )

    # crc_not_first.wasm: a correct `fp1` header, but placed after the type section
    # rather than first, which the sequencer does not look for
    first_size, size_end = read_leb128(no_header, WASM_PREAMBLE_SIZE + 1)
    first_end = size_end + first_size
    header = with_header[WASM_PREAMBLE_SIZE : WASM_PREAMBLE_SIZE + FP1_HEADER_SIZE]
    write("crc_not_first.wasm", no_header[:first_end] + header + no_header[first_end:])

    # crc_short_header.wasm: ends partway through the `fp1` header's CRC
    write(
        "crc_short_header.wasm", with_header[: WASM_PREAMBLE_SIZE + len(FP1_PREFIX) + 1]
    )

    # crc_multichunk.wasm: empty.wasm padded by a trailing custom section, so its CRC
    # is computed over several read chunks
    pad = bytes(i % 251 for i in range(MULTICHUNK_PAD_SIZE))
    multichunk = write("crc_multichunk.wasm", no_header + custom_section(b"pad", pad))
    if not add_header([multichunk]):
        return False

    # crc_multichunk_invalid.wasm: crc_multichunk.wasm with its type section repeated,
    # so the decoder refuses it in its first read chunk, long before the end of the file
    first = no_header[WASM_PREAMBLE_SIZE:first_end]
    invalid = write(
        "crc_multichunk_invalid.wasm",
        no_header[:first_end]
        + first
        + no_header[first_end:]
        + custom_section(b"pad", pad),
    )
    if not add_header([invalid]):
        return False

    # crc_multichunk_invalid_corrupt.wasm: crc_multichunk_invalid.wasm with its last
    # byte, which the decoder never reads, flipped after the header was added
    good = read("crc_multichunk_invalid.wasm")
    write("crc_multichunk_invalid_corrupt.wasm", good[:-1] + bytes([good[-1] ^ 0xFF]))
    return True


def main() -> None:
    print("Assembling WAT sources:")
    ok = build_wat()
    print("Writing hand-crafted binaries:")
    ok = build_invalid() and ok
    ok = build_crc() and ok
    for name in HAND_CRAFTED:
        print(
            f"  (hand-crafted) -> {name} ({os.path.getsize(os.path.join(HERE, name))} bytes)"
        )
    if not ok:
        sys.exit(1)
    print("Done.")


if __name__ == "__main__":
    main()
