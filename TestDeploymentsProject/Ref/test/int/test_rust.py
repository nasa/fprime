"""test_rust.py:

Integration tests for Rust sequences, built with fprime-wasm, on the Ref deployment.

The crate in rust/ is built once against the running deployment's dictionary. Each test
uplinks one of its sequences (rust/src/bin/<sequence>.rs), runs it on Ref.wasmSeq (a
Svc.WasmSequencer), and checks how it ends and what it reports.

Every built sequence carries the `fp1` CRC32 header the sequencer checks at load (while
its REQUIRE_CRC parameter is set, as by default, a module without one is refused).

The sequencer reports the guest call stack for each command (CommandComplete /
CommandError), for telemetry and parameter reads (SequenceBacktrace, while
READ_BACKTRACE_ENABLED is set), and in the event that reports a failed sequence
(SequenceTrapped / SequencePanic / SequenceHostFailure).
Every call stack a test checks is resolved with `fprime-wasm backtrace` against the
sequence's symbol file, and must name the source line that made the call: the line
carrying the matching `// backtrace: <KIND>...` marker in the sequence's source.
"""

import json
import os
import re
import shutil
import subprocess
import zlib
from pathlib import Path

import pytest

from fprime_gds.common.testing_fw import predicates

pytestmark = pytest.mark.skipif(
    shutil.which("fprime-wasm") is None, reason="fprime-wasm is not installed"
)

SEQUENCER = "Ref.wasmSeq"
CRATE = Path(__file__).parent / "rust"
ARTIFACTS = CRATE / "target" / "wasm32v1-none" / "release"
# Relative to the flight software's working directory, which FileUplink is sandboxed to
ONBOARD_NAME = "rust_int_test.wasm"
# Sequences sleep, and the flight software may be running under valgrind
SEQUENCE_TIMEOUT = 120
# A module's `fp1` header follows its 8-byte magic and version: custom section id 0,
# size 8, name length 3, "fp1", then the big-endian CRC32 of every byte after it
WASM_PREAMBLE_SIZE = 8
FP1_PREFIX = b"\x00\x08\x03fp1"
FP1_HEADER_SIZE = len(FP1_PREFIX) + 4


def fprime_wasm(dictionary, *args):
    """Run fprime-wasm in the crate against the given deployment dictionary"""
    env = dict(os.environ)
    env["REF_DICTIONARY"] = str(Path(dictionary).resolve())
    result = subprocess.run(
        ["fprime-wasm", *args], cwd=CRATE, env=env, capture_output=True, text=True
    )
    assert (
        result.returncode == 0
    ), f"fprime-wasm {' '.join(args)} failed:\n{result.stdout}\n{result.stderr}"
    return result.stdout


@pytest.fixture(scope="session")
def dictionary(fprime_test_api_session):
    """Build every sequence in the crate, once, and return the dictionary they used"""
    path = fprime_test_api_session.dictionaries.dictionary_path
    fprime_wasm(path, "build")
    return path


class Run:
    """A finished sequence run: how it ended, and the events it produced"""

    def __init__(self, sequence, succeeded, events, tlm_start):
        self.sequence = sequence
        self.succeeded = succeeded
        self.events = events
        # Where this run's telemetry starts in the test API's telemetry history
        self.tlm_start = tlm_start

    def named(self, name):
        """This run's events from the sequencer with the given short name"""
        full = f"{SEQUENCER}.{name}"
        return [
            event for event in self.events if event.template.get_full_name() == full
        ]

    def describe(self):
        """The sequencer's events, for failure messages"""
        lines = [
            str(event)
            for event in self.events
            if event.template.get_full_name().startswith(SEQUENCER)
        ]
        return "\n".join([f"Events from {SEQUENCER}:"] + (lines or ["(none)"]))

    def backtraces(self):
        """The first reported call stack of each kind, innermost first

        Kinds are COMMAND and COMMAND_ERROR (CommandComplete / CommandError), the host
        function of a SequenceBacktrace (TELEMETRY or PARAMETER), and TRAP, PANIC and
        HOST_FAILURE for the failure events.
        """
        found = {}
        for event in self.events:
            name = event.template.get_full_name()
            args = [arg.val for arg in event.get_args()]
            if name == f"{SEQUENCER}.CommandComplete":
                kind, pcs = "COMMAND", args[1]
            elif name == f"{SEQUENCER}.CommandError":
                kind, pcs = "COMMAND_ERROR", args[2]
            elif name == f"{SEQUENCER}.SequenceBacktrace":
                host_function, depth, pcs = args
                kind = host_function
                pcs = pcs[: min(depth, len(pcs))]
            elif name == f"{SEQUENCER}.SequenceTrapped":
                kind, pcs = "TRAP", args[3]
            elif name == f"{SEQUENCER}.SequencePanic":
                kind, pcs = "PANIC", args[3]
            elif name == f"{SEQUENCER}.SequenceHostFailure":
                kind, pcs = "HOST_FAILURE", args[4]
            else:
                continue
            # Zeros pad a call stack past its outermost frame
            found.setdefault(kind, [pc for pc in pcs if pc != 0])
        return found


def uplink(fprime_test_api, module):
    """Uplink a module to ONBOARD_NAME, clearing the test histories first"""
    fprime_test_api.clear_histories()
    assert fprime_test_api.uplink_file_and_await_completion(
        str(module), destination=ONBOARD_NAME, timeout=30
    ), f"Uplink of {ONBOARD_NAME} did not complete"


def remove_upload(fprime_test_api):
    """The flight software owns its working directory; ask it to remove the upload"""
    fprime_test_api.send_and_assert_command(
        "FileHandling.fileManager.RemoveFile",
        args=[ONBOARD_NAME, True],
        max_delay=5,
    )


def run_sequence(fprime_test_api, sequence, read_backtraces=True):
    """Uplink a built sequence and run it to completion

    SequenceBacktrace is a DIAGNOSTIC event, which the event manager filters by default,
    so the filter is lifted for the run and restored afterwards. The sequencer emits it
    only while READ_BACKTRACE_ENABLED is set (default false); `read_backtraces` sets it
    for the run, and it is cleared afterwards either way.
    """
    uplink(fprime_test_api, ARTIFACTS / f"{sequence}.wasm")

    run_command = f"{SEQUENCER}.RUN"
    run_opcode = fprime_test_api.translate_command_name(run_command)
    succeeded = fprime_test_api.get_event_pred(f"{SEQUENCER}.SequenceSucceeded")
    # A sequence here never runs other sequences, so an error for RUN's opcode is the
    # ground command failing, which is how a failed sequence reports itself
    failed = fprime_test_api.get_event_pred(
        "CdhCore.cmdDisp.OpCodeError", [run_opcode, None]
    )
    fprime_test_api.send_and_assert_command(
        "CdhCore.events.SET_EVENT_FILTER", ["DIAGNOSTIC", "ENABLED"], max_delay=5
    )
    fprime_test_api.send_and_assert_command(
        f"{SEQUENCER}.READ_BACKTRACE_ENABLED_PRM_SET", [read_backtraces], max_delay=5
    )
    start = fprime_test_api.get_event_test_history().size()
    tlm_start = fprime_test_api.get_telemetry_test_history().size()
    finished = False
    try:
        fprime_test_api.send_command(run_command, [ONBOARD_NAME, "BLOCK"])
        outcome = fprime_test_api.find_history_item(
            predicates.satisfies_any([succeeded, failed]),
            fprime_test_api.get_event_test_history(),
            start=start,
            timeout=SEQUENCE_TIMEOUT,
        )
        finished = outcome is not None
        run = Run(
            sequence,
            finished and succeeded(outcome),
            fprime_test_api.get_event_test_history().retrieve(start),
            tlm_start,
        )
        assert (
            finished
        ), f"{sequence} did not finish within {SEQUENCE_TIMEOUT}s\n{run.describe()}"
        return run
    finally:
        if not finished:
            fprime_test_api.send_command(f"{SEQUENCER}.CANCEL")
        fprime_test_api.send_and_assert_command(
            f"{SEQUENCER}.READ_BACKTRACE_ENABLED_PRM_SET", [False], max_delay=5
        )
        fprime_test_api.send_and_assert_command(
            "CdhCore.events.SET_EVENT_FILTER", ["DIAGNOSTIC", "DISABLED"], max_delay=5
        )
        remove_upload(fprime_test_api)


def await_channel(fprime_test_api, run, channel, value=None, timeout=10):
    """The first update of one of the sequencer's channels since the run started

    The channels update on change, written on the sequencer's rate group, so an update
    may arrive after the event that ended the run.
    """
    update = fprime_test_api.await_telemetry(
        f"{SEQUENCER}.{channel}",
        value=value,
        start=run.tlm_start,
        timeout=timeout,
    )
    wanted = "" if value is None else f" to {value}"
    assert update is not None, f"No {channel} update{wanted} during {run.sequence}"
    return update


def expect_command_failure(fprime_test_api, command, args, event, event_args=None):
    """Send one of the sequencer's commands and check it fails, reporting `event`"""
    fprime_test_api.clear_histories()
    opcode = fprime_test_api.translate_command_name(command)
    start = fprime_test_api.get_event_test_history().size()
    fprime_test_api.send_command(command, args)
    assert fprime_test_api.await_event(
        "CdhCore.cmdDisp.OpCodeError", [opcode, None], start=start, timeout=10
    ), f"{command} {args} did not fail"
    assert fprime_test_api.await_event(
        f"{SEQUENCER}.{event}", event_args, start=start, timeout=5
    ), f"{command} {args} did not report {event}"


def assert_backtraces_resolve(dictionary, run):
    """Each kind a `// backtrace: <KIND>...` marker in the sequence's source names has
    its reported call stack resolve to that line"""
    source = CRATE / "src" / "bin" / f"{run.sequence}.rs"
    markers = {}
    for number, line in enumerate(source.read_text().splitlines(), 1):
        # A marker ends a line of code, and may name several kinds; a doc comment can
        # name one without being one
        match = re.search(r"\S.*// backtrace: ([\w ]+?)\s*$", line)
        if match and not line.lstrip().startswith("//"):
            for kind in match.group(1).split():
                markers[kind] = number
    assert markers, f"{source.name} has no `// backtrace:` markers"

    backtraces = run.backtraces()
    missing = sorted(set(markers) - set(backtraces))
    assert not missing, f"No call stack reported for {missing}\n{run.describe()}"

    location = f"{source.relative_to(CRATE).as_posix()}:"
    for kind, line in markers.items():
        pcs = backtraces[kind]
        resolved = fprime_wasm(
            dictionary,
            "backtrace",
            str(ARTIFACTS / f"{run.sequence}.sym"),
            "--pc",
            ",".join(f"{pc:#x}" for pc in pcs),
        )
        # fprime-wasm prints a location as `at <path>:<line>:<column>`
        assert re.search(
            rf"at \S*{re.escape(location)}{line}:\d+", resolved
        ), f"{kind} call stack {[hex(pc) for pc in pcs]} did not resolve to {location}{line}:\n{resolved}"


def test_host_calls(fprime_test_api, dictionary):
    """Every kind of host call against the live deployment

    The sequence sends commands (one refused), reads telemetry, a parameter and the
    time, sleeps, and emits events. It checks each answer, exiting non-zero on a wrong
    one, so a successful run means the deployment answered as expected.
    """
    run = run_sequence(fprime_test_api, "host_calls")
    assert run.succeeded, f"host_calls failed\n{run.describe()}"

    # Its messages reach the ground as the sequencer's guest events, at the requested
    # severities
    for event, message in [
        ("LogWarningHi", "warning hi from rust"),
        ("LogWarningLo", "warning lo from rust"),
        ("LogActivityLo", "activity lo from rust"),
        ("LogActivityHi", "rust host_calls sequence complete"),
    ]:
        assert any(
            logged.get_args()[0].val == message for logged in run.named(event)
        ), f"No {event} '{message}'\n{run.describe()}"

    # An unnamed RUN is named for the file it was loaded from
    assert [started.get_args()[1].val for started in run.named("SequenceStarting")] == [
        Path(ONBOARD_NAME).stem
    ], run.describe()

    assert_backtraces_resolve(dictionary, run)

    # The refused GLOBAL_GET counts as a failed command, and the run as a success
    await_channel(fprime_test_api, run, "SequencesSucceeded")
    await_channel(fprime_test_api, run, "CommandsDispatched")
    await_channel(fprime_test_api, run, "CommandsFailed")


def test_read_backtraces_off_by_default(fprime_test_api, dictionary):
    """With READ_BACKTRACE_ENABLED clear, reads report no call stack, but commands do

    The DIAGNOSTIC filter is still lifted for the run, so no SequenceBacktrace means the
    sequencer did not emit one.
    """
    run = run_sequence(fprime_test_api, "host_calls", read_backtraces=False)
    assert run.succeeded, f"host_calls failed\n{run.describe()}"
    assert not run.named("SequenceBacktrace"), run.describe()
    backtraces = run.backtraces()
    assert "COMMAND" in backtraces and "COMMAND_ERROR" in backtraces, run.describe()


def test_panics(fprime_test_api, dictionary):
    """A panicking sequence fails, and the panic's call stack names the line"""
    run = run_sequence(fprime_test_api, "panics")
    assert not run.succeeded, f"panics succeeded\n{run.describe()}"
    assert run.named("SequencePanic"), f"No SequencePanic\n{run.describe()}"

    assert_backtraces_resolve(dictionary, run)


def test_traps(fprime_test_api, dictionary):
    """A trapping sequence fails, says why, and the trap's call stack names the line"""
    run = run_sequence(fprime_test_api, "traps")
    assert not run.succeeded, f"traps succeeded\n{run.describe()}"
    trapped = run.named("SequenceTrapped")
    assert trapped, f"No SequenceTrapped\n{run.describe()}"
    assert trapped[0].get_args()[2].val == "UNREACHABLE", run.describe()

    assert_backtraces_resolve(dictionary, run)

    await_channel(fprime_test_api, run, "LastTrapReason", "UNREACHABLE")
    await_channel(fprime_test_api, run, "SequencesFailed")


def test_exits(fprime_test_api, dictionary):
    """A non-zero exit fails the sequence with its code, and is not a fault"""
    run = run_sequence(fprime_test_api, "exits")
    assert not run.succeeded, f"exits succeeded\n{run.describe()}"
    exited = run.named("SequenceExited")
    assert [event.get_args()[2].val for event in exited] == [7], run.describe()
    for fault in ("SequenceTrapped", "SequencePanic", "SequenceHostFailure"):
        assert not run.named(fault), f"Unexpected {fault}\n{run.describe()}"

    await_channel(fprime_test_api, run, "SequencesFailed")


def test_base_id(fprime_test_api, dictionary):
    """A sequence finds the sequencer running it by its base ID, and commands it

    The base ID it reports must be Ref.wasmSeq's, and the CONTINUE it sends through the
    engine it found must reach Ref.wasmSeq.
    """
    run = run_sequence(fprime_test_api, "base_id")
    assert run.succeeded, f"base_id failed\n{run.describe()}"

    instances = json.loads(Path(dictionary).read_text())["componentInstances"]
    base_id = next(i["baseId"] for i in instances if i["name"] == SEQUENCER)
    assert any(
        logged.get_args()[0].val == f"running on base id {base_id:#x}"
        for logged in run.named("LogActivityHi")
    ), f"No base id {base_id:#x} reported\n{run.describe()}"

    continue_opcode = fprime_test_api.translate_command_name(f"{SEQUENCER}.CONTINUE")
    assert [
        completed.get_args()[0].val for completed in run.named("CommandComplete")
    ] == [continue_opcode], run.describe()


def test_run_missing_file(fprime_test_api):
    """RUN of a file that is not on board fails to open it"""
    expect_command_failure(
        fprime_test_api,
        f"{SEQUENCER}.RUN",
        ["no_such_sequence.wasm", "BLOCK"],
        "FileOpenError",
        ["no_such_sequence.wasm", None],
    )


def test_run_not_a_module(fprime_test_api, tmp_path):
    """RUN of a file that is not a Wasm module fails to load it

    Such a file has no `fp1` header either, and REQUIRE_CRC (default true) refuses it
    for that before decoding it.
    """
    garbage = tmp_path / "not_a_module.wasm"
    garbage.write_text("this is not a wasm module\n")
    uplink(fprime_test_api, garbage)
    try:
        expect_command_failure(
            fprime_test_api,
            f"{SEQUENCER}.RUN",
            [ONBOARD_NAME, "BLOCK"],
            "ModuleLoadFailed",
            [None, "CHECKSUM_MISSING"],
        )
    finally:
        remove_upload(fprime_test_api)


def without_header(module):
    """A module's bytes without the `fp1` header `fprime-wasm build` gave it"""
    data = module.read_bytes()
    assert (
        data[WASM_PREAMBLE_SIZE : WASM_PREAMBLE_SIZE + len(FP1_PREFIX)] == FP1_PREFIX
    ), f"{module.name} has no fp1 header"
    return data[:WASM_PREAMBLE_SIZE] + data[WASM_PREAMBLE_SIZE + FP1_HEADER_SIZE :]


def test_built_sequences_carry_checksum(dictionary):
    """`fprime-wasm build` gives each sequence an `fp1` header the sequencer accepts

    Its CRC32 is big-endian, and covers every byte of the module after the header.
    """
    for module in sorted(ARTIFACTS.glob("*.wasm")):
        data = module.read_bytes()
        header = data[WASM_PREAMBLE_SIZE : WASM_PREAMBLE_SIZE + FP1_HEADER_SIZE]
        assert (
            header[: len(FP1_PREFIX)] == FP1_PREFIX
        ), f"{module.name} has no fp1 header"
        stored = int.from_bytes(header[len(FP1_PREFIX) :], "big")
        computed = zlib.crc32(data[WASM_PREAMBLE_SIZE + FP1_HEADER_SIZE :])
        assert (
            stored == computed
        ), f"{module.name}: stored {stored:#010x}, computed {computed:#010x}"


def test_run_checksum_mismatch(fprime_test_api, dictionary, tmp_path):
    """A module whose bytes do not match its `fp1` CRC is refused before it runs

    One byte of the module's last section is flipped after the header was computed.
    """
    data = bytearray((ARTIFACTS / "exits.wasm").read_bytes())
    stored = int.from_bytes(
        data[
            WASM_PREAMBLE_SIZE + len(FP1_PREFIX) : WASM_PREAMBLE_SIZE + FP1_HEADER_SIZE
        ],
        "big",
    )
    data[-1] ^= 0xFF
    computed = zlib.crc32(data[WASM_PREAMBLE_SIZE + FP1_HEADER_SIZE :])
    corrupt = tmp_path / "corrupt.wasm"
    corrupt.write_bytes(bytes(data))

    uplink(fprime_test_api, corrupt)
    try:
        expect_command_failure(
            fprime_test_api,
            f"{SEQUENCER}.RUN",
            [ONBOARD_NAME, "BLOCK"],
            "ModuleChecksumMismatch",
            [stored, computed],
        )
        # expect_command_failure cleared the histories before sending RUN, so the whole
        # history belongs to this run
        assert fprime_test_api.await_event(
            f"{SEQUENCER}.ModuleLoadFailed",
            [None, "CHECKSUM_MISMATCH"],
            start=0,
            timeout=5,
        ), "No ModuleLoadFailed for the checksum mismatch"
        started = [
            event
            for event in fprime_test_api.get_event_test_history().retrieve()
            if event.template.get_full_name() == f"{SEQUENCER}.SequenceStarting"
        ]
        assert not started, "The corrupted sequence started"
    finally:
        remove_upload(fprime_test_api)


def test_run_missing_checksum(fprime_test_api, dictionary, tmp_path):
    """A module without an `fp1` header is refused while REQUIRE_CRC is set (the
    default), and runs with a warning while it is clear

    REQUIRE_CRC is restored to true afterwards (and is never saved).
    """
    bare = tmp_path / "bare.wasm"
    bare.write_bytes(without_header(ARTIFACTS / "host_calls.wasm"))

    uplink(fprime_test_api, bare)
    try:
        expect_command_failure(
            fprime_test_api,
            f"{SEQUENCER}.RUN",
            [ONBOARD_NAME, "BLOCK"],
            "ModuleLoadFailed",
            [None, "CHECKSUM_MISSING"],
        )

        fprime_test_api.send_and_assert_command(
            f"{SEQUENCER}.REQUIRE_CRC_PRM_SET", [False], max_delay=5
        )
        start = fprime_test_api.get_event_test_history().size()
        # host_calls sleeps, so its BLOCK RUN completes long after the default timeout
        fprime_test_api.send_and_assert_command(
            f"{SEQUENCER}.RUN",
            [ONBOARD_NAME, "BLOCK"],
            max_delay=SEQUENCE_TIMEOUT,
            timeout=SEQUENCE_TIMEOUT,
        )
        assert fprime_test_api.await_event(
            f"{SEQUENCER}.ModuleMissingChecksumIgnored", start=start, timeout=5
        ), "No ModuleMissingChecksumIgnored for the module without a checksum"
        assert fprime_test_api.await_event(
            f"{SEQUENCER}.SequenceSucceeded", start=start, timeout=5
        ), "The module without a checksum did not run to completion"
    finally:
        fprime_test_api.send_and_assert_command(
            f"{SEQUENCER}.REQUIRE_CRC_PRM_SET", [True], max_delay=5
        )
        remove_upload(fprime_test_api)


def test_run_outside_base_dir(fprime_test_api):
    """With SEQ_BASE_DIR set, a sequence path that climbs out of it is refused

    SEQ_BASE_DIR is restored to its default, empty, afterwards (and is never saved).
    """
    fprime_test_api.send_and_assert_command(
        f"{SEQUENCER}.SEQ_BASE_DIR_PRM_SET", ["seqs"], max_delay=5
    )
    try:
        expect_command_failure(
            fprime_test_api,
            f"{SEQUENCER}.RUN",
            ["../escape.wasm", "BLOCK"],
            "SequenceFilePathNotContained",
            ["seqs", "../escape.wasm"],
        )
    finally:
        fprime_test_api.send_and_assert_command(
            f"{SEQUENCER}.SEQ_BASE_DIR_PRM_SET", [""], max_delay=5
        )


def test_continue_when_idle(fprime_test_api):
    """CONTINUE with no sequence running fails"""
    expect_command_failure(
        fprime_test_api, f"{SEQUENCER}.CONTINUE", [], "SequenceNotRunning"
    )


def test_global_get_missing_module(fprime_test_api):
    """GLOBAL_GET from a module that is not loaded fails"""
    expect_command_failure(
        fprime_test_api,
        f"{SEQUENCER}.GLOBAL_GET",
        ["no_such_module", "no_such_global"],
        "GlobalGetFailed",
        ["no_such_module", "no_such_global", None],
    )
