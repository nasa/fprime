//! Exits with a non-zero code, which fails the sequence without a fault.
//!
//! `test_rust.py` checks the sequencer reports the exit code and counts the failure.

#![no_std]
#![no_main]

use ref_int_sequences::*;

/// The code the sequence exits with; `test_rust.py` checks for it.
const EXIT_CODE: i32 = 7;

#[fprime_main]
pub fn main() {
    set_fail_mode(FailMode::Checked);

    CdhCore.cmdDisp.CMD_NO_OP();
    exit(EXIT_CODE);
}
