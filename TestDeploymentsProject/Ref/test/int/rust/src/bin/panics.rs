//! Fails a command in `Checked` mode, which panics the sequence.
//!
//! `test_rust.py` checks the sequencer reports the panic, and that the call stacks it
//! reports for the refused command and the panic resolve to their marked lines.

#![no_std]
#![no_main]

use ref_int_sequences::*;

/// The refused command, and the panic it causes, are both reported at the call here.
#[inline(never)]
fn read_missing_global() {
    let _ = Ref.wasmSeq.GLOBAL_GET("", "no_such_global"); // backtrace: COMMAND_ERROR PANIC
}

#[fprime_main]
pub fn main() {
    set_fail_mode(FailMode::Checked);

    CdhCore.cmdDisp.CMD_NO_OP();
    // A refused command in Checked mode panics the sequence with PanicCode::CmdFailed
    read_missing_global();

    message(EventSeverity::ActivityHigh, "panics sequence did not panic");
}
