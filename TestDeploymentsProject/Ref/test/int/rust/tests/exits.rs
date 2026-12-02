//! `exits` sequence tests, on the ground interpreter. Run with `fprime-wasm test`.

use fprime_test::*;
use ref_int_sequences::*;

#[fprime_test(sequence = "exits")]
fn exits_with_its_code(t: Test) {
    t.expect_command(CdhCore.cmdDisp.CMD_NO_OP());
    t.expect_exit(7);
}
