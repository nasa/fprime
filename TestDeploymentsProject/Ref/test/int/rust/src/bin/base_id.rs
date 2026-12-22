//! Finds the sequencer running it through `fprime_v1.base_id`, and commands that same
//! instance.
//!
//! `test_rust.py` checks the reported base ID is `Ref.wasmSeq`'s, and that the command
//! the sequence sent through the engine it found is that instance's.

#![no_std]
#![no_main]

use ref_int_sequences::*;

#[fprime_main]
pub fn main() {
    set_fail_mode(FailMode::Checked);

    // Fails the sequence with PanicCode::UnknownEngine on an engine the dictionary
    // does not list
    let engine = Svc::WasmSequencer::current();
    if engine != Ref.wasmSeq {
        exit(1);
    }

    // CONTINUE on a running sequencer is a no-op that succeeds, so this command reaches
    // the engine running the sequence only if its opcode is offset from that base ID
    engine.CONTINUE();

    messagef!(ActivityHigh, "running on base id {:#x}", engine_base_id());
}
