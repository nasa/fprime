#!/usr/bin/env python3
"""verify_parameter_dp.py:

Verify that a PrmDpWriter parameter snapshot holds the values that
set_all_parameters.sh sent to the Ref deployment.

The decoding itself is done by `fprime-dp prm` (fprime_gds.common.dp.prm_dp), which reads
each EntryRecord -- a parameter ID followed by the raw serialized value -- and recovers the
typed value from the parameter section of the dictionary. This script runs that subcommand
in its JSON form and compares the result against the expected values, so that a wrong value
fails rather than merely being printed.

`fprime-dp prm` merges a directory of products and keeps the latest value of each parameter,
so a directory holding snapshots from several runs verifies against the most recent one.

Usage:
    ./verify_parameter_dp.py --dictionary DICT --bin-dir DIR
    ./verify_parameter_dp.py --dictionary DICT --bin-file FILE.fdp

`fprime-dp prm` is newer than some installed fprime-gds releases. When the installed one does
not have it, point this script at an fprime-gds source checkout that does:

    ./verify_parameter_dp.py --gds-src ~/source/fprime-gds/src ...
    FPRIME_GDS_SRC=~/source/fprime-gds/src ./verify_parameter_dp.py ...

Exits 0 when every expected parameter is present and correct, 1 otherwise.
"""

import argparse
import json
import os
import subprocess
import sys

# The values set_all_parameters.sh sends. Keep the two in step.
#
# Keyed by component instance, then parameter name, matching the "parameters" object that
# `fprime-dp prm -f json` emits (the same shape fprime-prm-write reads).
EXPECTED = {
    "Ref.typeDemo": {
        "CHOICE_PRM": "RED",
        "CHOICES_PRM": ["TWO", "BLUE"],
        "EXTRA_CHOICES_PRM": ["RED", "ONE"],
        "CHOICE_PAIR_PRM": {"firstChoice": "TWO", "secondChoice": "RED"},
        "GLUTTON_OF_CHOICE_PRM": {
            "tooManyChoices": [["ONE", "TWO"], ["RED", "BLUE"]],
            "separateChoice": "BLUE",
            "choicePair": {"firstChoice": "RED", "secondChoice": "ONE"},
            "choiceAsMemberArray": [1, 2],
        },
    },
    "Ref.wasmSeq": {
        "HOST_FUNCTION_TIMEOUT_SECS": 45.0,
        "INSTRUCTION_FUEL": 2000,
        "SEQ_BASE_DIR": "/seq",
        "READ_BACKTRACE_ENABLED": True,
        "REQUIRE_CRC": False,
    },
}

# Keys that the serializable types add to their JSON form alongside the real struct members.
# They describe the type rather than the value, so they are dropped before comparing.
METADATA_KEYS = {"format", "description", "type", "name", "size", "value_type"}


def strip_metadata(value):
    """Remove the type-describing keys from a decoded value, recursively.

    A nested struct decodes to its members plus entries such as "format" and "description";
    comparing those against the expected value would fail for reasons that say nothing about
    the parameter's value.
    """
    if isinstance(value, dict):
        return {
            k: strip_metadata(v) for k, v in value.items() if k not in METADATA_KEYS
        }
    if isinstance(value, list):
        return [strip_metadata(v) for v in value]
    return value


def decode(dictionary, bin_file=None, bin_dir=None, gds_src=None):
    """Run `fprime-dp prm -f json` and return its parsed output.

    Decoding is best effort by design: a bad record is reported as a warning on the file and
    the rest still decodes, and the subcommand exits 1 when anything was reported. The
    warnings are surfaced to the caller rather than treated as a hard failure here, so that a
    value mismatch and a decode warning are reported separately.

    With gds_src, the subcommand is run as a module out of that source tree instead of via the
    installed fprime-dp entry point, so a checkout that has `prm` can be used without
    installing it over the environment's fprime-gds.
    """
    environment = dict(os.environ)
    if gds_src:
        command = [sys.executable, "-m", "fprime_gds.executables.data_products", "prm"]
        existing = environment.get("PYTHONPATH")
        environment["PYTHONPATH"] = (
            f"{gds_src}{os.pathsep}{existing}" if existing else gds_src
        )
    else:
        command = ["fprime-dp", "prm"]
    command += ["--dictionary", dictionary, "--format", "json"]
    command += ["--bin-dir", bin_dir] if bin_dir else ["--bin-file", bin_file]

    try:
        result = subprocess.run(
            command, capture_output=True, text=True, env=environment
        )
    except FileNotFoundError:
        print(
            f"{command[0]} not found; is the fprime virtual environment active?",
            file=sys.stderr,
        )
        return None

    if not result.stdout.strip():
        print(
            f"fprime-dp prm produced no output (exit {result.returncode})",
            file=sys.stderr,
        )
        if result.stderr:
            print(result.stderr.strip(), file=sys.stderr)
        # The subcommand postdates some fprime-gds releases, so say how to supply it rather
        # than leaving the argparse error as the only clue.
        if "invalid choice: 'prm'" in result.stderr:
            print(
                "\nThe installed fprime-gds has no 'prm' subcommand. Pass --gds-src (or set "
                "FPRIME_GDS_SRC) to the src directory of an fprime-gds checkout that has it.",
                file=sys.stderr,
            )
        return None
    try:
        return json.loads(result.stdout)
    except json.JSONDecodeError as error:
        print(f"could not parse fprime-dp prm output: {error}", file=sys.stderr)
        print(result.stdout, file=sys.stderr)
        return None


def verify(decoded):
    """Compare the decoded parameters against EXPECTED. Returns the number of problems."""
    parameters = decoded.get("parameters", {})
    problems = 0

    print(f"{'Parameter':45} {'Result':8} Value")
    for component, expected_params in EXPECTED.items():
        found = parameters.get(component, {})
        for name, expected in expected_params.items():
            full_name = f"{component}.{name}"
            if name not in found:
                print(f"{full_name:45} {'MISSING':8} (expected {expected})")
                problems += 1
                continue
            actual = strip_metadata(found[name])
            if actual == expected:
                print(f"{full_name:45} {'OK':8} {actual}")
            else:
                print(f"{full_name:45} {'BAD':8} {actual}")
                print(f"{'':45} {'':8} expected {expected}")
                problems += 1

    # A parameter in the snapshot that is not expected is reported but is not a failure: the
    # deployment may legitimately hold parameters this script does not set.
    for component, found in parameters.items():
        for name in found:
            if name not in EXPECTED.get(component, {}):
                print(
                    f"{component + '.' + name:45} {'EXTRA':8} (not checked by this script)"
                )

    # Decode warnings do not fail a value comparison, but they mean the values may be
    # untrustworthy, so they are counted.
    for file_status in decoded.get("files", []):
        if file_status.get("error"):
            print(f"\nERROR {file_status['file']}: {file_status['error']}")
            problems += 1
        for warning in file_status.get("warnings", []):
            print(f"\nWARNING {file_status['file']}: {warning}")
            problems += 1

    return problems


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument(
        "-d", "--dictionary", required=True, help="Path to the F Prime JSON dictionary"
    )
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument(
        "-b", "--bin-file", help="A single PrmDpWriter data product file (.fdp)"
    )
    source.add_argument(
        "-B",
        "--bin-dir",
        help="A directory of data products; PrmDpWriter products are merged",
    )
    parser.add_argument(
        "--gds-src",
        default=os.environ.get("FPRIME_GDS_SRC"),
        help="src directory of an fprime-gds checkout providing `fprime-dp prm`, "
        "when the installed fprime-gds does not have it "
        "(default: $FPRIME_GDS_SRC)",
    )
    args = parser.parse_args()

    decoded = decode(args.dictionary, args.bin_file, args.bin_dir, args.gds_src)
    if decoded is None:
        return 1

    problems = verify(decoded)
    total = sum(len(params) for params in EXPECTED.values())
    if problems:
        print(f"\n{problems} problem(s) found across {total} expected parameters")
        return 1
    print(f"\nAll {total} parameters in the snapshot match the values that were set")
    return 0


if __name__ == "__main__":
    sys.exit(main())
