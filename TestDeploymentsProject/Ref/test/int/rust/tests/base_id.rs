//! `base_id` sequence tests, on the ground interpreter. Run with `fprime-wasm test`.

use fprime_test::*;
use ref_int_sequences::*;

#[fprime_test(sequence = "base_id")]
fn commands_the_engine_it_runs_on(t: Test) {
    t.running_on(Ref.wasmSeq);
    t.expect_command(Ref.wasmSeq.CONTINUE());
    t.expect_event_exactly("running on base id 0x10007000");
    t.expect_ok();
}

#[fprime_test(sequence = "base_id")]
fn an_unknown_engine_panics(t: Test) {
    t.running_on(0x2000_0000u32);
    t.never_command(Ref.wasmSeq.CONTINUE);
    // 12 is PanicCode::UnknownEngine
    t.expect_panic(12);
}
