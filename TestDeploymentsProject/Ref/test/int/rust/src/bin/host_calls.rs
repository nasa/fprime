//! Makes each kind of `fprime_v1` host call against the live deployment, and checks the
//! answers it gets back.
//!
//! `test_rust.py` also resolves the call stacks the sequencer reports through this
//! sequence's `.sym`, and checks each lands on the line carrying its `// backtrace:`
//! marker, so keep each marked call on a single line.

#![no_std]
#![no_main]

use ref_int_sequences::*;

/// Kept out of line so the command's backtrace has a caller frame as well.
#[inline(never)]
fn ping() {
    CdhCore.cmdDisp.CMD_NO_OP(); // backtrace: COMMAND
}

#[fprime_main]
pub fn main() {
    set_fail_mode(FailMode::Checked);

    // Commands
    ping();
    CdhCore.cmdDisp.CMD_NO_OP_STRING("hello from rust");

    // A command that fails, with the response handled here instead of panicking
    set_fail_mode(FailMode::Permissive);
    let rejected = Ref.wasmSeq.GLOBAL_GET("", "no_such_global"); // backtrace: COMMAND_ERROR
    set_fail_mode(FailMode::Checked);
    if rejected != CmdResponse::ExecutionError {
        exit(1);
    }

    // Telemetry: the dispatcher has written this channel long before a sequence runs
    let (dispatched, _) = Tlm::CdhCore.cmdDisp.CommandsDispatched(); // backtrace: TELEMETRY
    if dispatched == 0 {
        exit(2);
    }

    // Parameters: one that was never saved reads as invalid, which panics the sequence,
    // so save it first, at its default, which leaves the deployment as it was
    Ref.wasmSeq.INSTRUCTION_FUEL_PRM_SET(Dict::Svc::Wasm::DEFAULT_INSTRUCTION_FUEL);
    Ref.wasmSeq.INSTRUCTION_FUEL_PRM_SAVE();
    // PRM_SAVE completes once the write is queued on the database's async port
    rsleep(1_000_000);
    let fuel = Prm::Ref.wasmSeq.INSTRUCTION_FUEL(); // backtrace: PARAMETER
    if fuel != Dict::Svc::Wasm::DEFAULT_INSTRUCTION_FUEL {
        exit(3);
    }

    // Time and sleep: the relative sleep above moved the clock forward
    let before = now();
    rsleep(1_000_000);
    if now().seconds <= before.seconds {
        exit(4);
    }

    // Events, at every severity a sequence may use
    message(EventSeverity::WarningHi, "warning hi from rust");
    message(EventSeverity::WarningLow, "warning lo from rust");
    message(EventSeverity::ActivityLo, "activity lo from rust");
    message(EventSeverity::ActivityHigh, "rust host_calls sequence complete");
}
