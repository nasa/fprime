//! Executes a Wasm `unreachable`, which traps the sequence.
//!
//! `test_rust.py` checks the sequencer reports the trap and its reason, and that the call
//! stack it reports for the trap resolves to the marked line.

#![no_std]
#![no_main]

use ref_int_sequences::*;

/// Kept out of line so the trap's backtrace has a caller frame as well.
#[inline(never)]
fn trap() -> ! {
    unreachable_instruction() // backtrace: TRAP
}

/// Wasm's `unreachable` instruction. A Wasm intrinsic, so the host build every sequence
/// also gets has a stand-in.
#[inline(always)]
fn unreachable_instruction() -> ! {
    #[cfg(target_family = "wasm")]
    core::arch::wasm32::unreachable();
    #[cfg(not(target_family = "wasm"))]
    unreachable!("a sequence only runs on the interpreter")
}

#[fprime_main]
pub fn main() {
    set_fail_mode(FailMode::Checked);

    CdhCore.cmdDisp.CMD_NO_OP();
    trap();
}
