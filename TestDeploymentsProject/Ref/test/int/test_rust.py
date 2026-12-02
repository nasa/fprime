"""test_rust.py:

Integration tests for Rust sequences, built with fprime-wasm, on the Ref deployment.

The crate in rust/ is built once against the running deployment's dictionary. Each test
uplinks one of its sequences (rust/src/bin/<sequence>.rs), runs it on Ref.wasmSeq (a
Svc.WasmSequencer), and checks how it ends and what it reports.

The sequencer reports the guest call stack for each command (CommandComplete /
CommandError), for telemetry and parameter reads (SequenceBacktrace), and in the event
that reports a failed sequence (SequenceTrapped / SequencePanic / SequenceHostFailure).
Every call stack a test checks is resolved with `fprime-wasm backtrace` against the
sequence's symbol file, and must name the source line that made the call: the line
carrying the matching `// backtrace: <KIND>...` marker in the sequence's source.
"""

import os
import re
import shutil
import subprocess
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

    def __init__(self, sequence, succeeded, events):
        self.sequence = sequence
        self.succeeded = succeeded
        self.events = events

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


def run_sequence(fprime_test_api, sequence):
    """Uplink a built sequence and run it to completion

    SequenceBacktrace is a DIAGNOSTIC event, which the event manager filters by default,
    so the filter is lifted for the run and restored afterwards.
    """
    module = ARTIFACTS / f"{sequence}.wasm"
    fprime_test_api.clear_histories()
    assert fprime_test_api.uplink_file_and_await_completion(
        str(module), destination=ONBOARD_NAME, timeout=30
    ), f"Uplink of {ONBOARD_NAME} did not complete"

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
    start = fprime_test_api.get_event_test_history().size()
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
        )
        assert (
            finished
        ), f"{sequence} did not finish within {SEQUENCE_TIMEOUT}s\n{run.describe()}"
        return run
    finally:
        if not finished:
            fprime_test_api.send_command(f"{SEQUENCER}.CANCEL")
        fprime_test_api.send_and_assert_command(
            "CdhCore.events.SET_EVENT_FILTER", ["DIAGNOSTIC", "DISABLED"], max_delay=5
        )
        # The flight software owns its working directory; ask it to remove the upload
        fprime_test_api.send_and_assert_command(
            "FileHandling.fileManager.RemoveFile",
            args=[ONBOARD_NAME, True],
            max_delay=5,
        )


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


def test_panics(fprime_test_api, dictionary):
    """A panicking sequence fails, and the panic's call stack names the line"""
    run = run_sequence(fprime_test_api, "panics")
    assert not run.succeeded, f"panics succeeded\n{run.describe()}"
    assert run.named("SequencePanic"), f"No SequencePanic\n{run.describe()}"

    assert_backtraces_resolve(dictionary, run)
