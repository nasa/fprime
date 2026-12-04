//! `panics` sequence tests, on the ground interpreter. Run with `fprime-wasm test`.

use fprime_test::*;
use ref_int_sequences::*;

#[fprime_test(sequence = "panics")]
fn refused_command_panics(t: Test) {
    t.expect_command(CdhCore.cmdDisp.CMD_NO_OP());
    t.expect_command(Ref.wasmSeq.GLOBAL_GET("", "no_such_global"))
        .responds(Desc::Response::EXECUTION_ERROR);
    t.never_event_containing("did not panic");
    // 2 is PanicCode::CmdFailed
    t.expect_panic(2);
}
