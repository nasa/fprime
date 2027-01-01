//! `host_calls` sequence tests, on the ground interpreter. Run with `fprime-wasm test`.

use fprime_test::*;
use ref_int_sequences::*;

#[fprime_test(sequence = "host_calls")]
fn makes_each_host_call(t: Test) {
    t.initial_telemetry(CdhCore.cmdDisp.CommandsDispatched, 3u32);
    t.initial_parameter(Ref.wasmSeq.INSTRUCTION_FUEL, 1000u64);

    t.expect_command(CdhCore.cmdDisp.CMD_NO_OP());
    t.expect_command(CdhCore.cmdDisp.CMD_NO_OP_STRING("hello from rust"));
    t.expect_command(Ref.wasmSeq.GLOBAL_GET("", "no_such_global"))
        .responds(Desc::Response::EXECUTION_ERROR);
    t.expect_telemetry_read(CdhCore.cmdDisp.CommandsDispatched);
    t.expect_command(Ref.wasmSeq.INSTRUCTION_FUEL_PRM_SET(1000u64));
    t.expect_command(Ref.wasmSeq.INSTRUCTION_FUEL_PRM_SAVE());
    t.expect_parameter_read(Ref.wasmSeq.INSTRUCTION_FUEL);
    t.expect_event_exactly("warning hi from rust");
    t.expect_event_exactly("warning lo from rust");
    t.expect_event_exactly("activity lo from rust");
    t.expect_event_exactly("rust host_calls sequence complete");
    t.expect_ok();
}

#[fprime_test(sequence = "host_calls")]
fn a_failed_command_that_should_have_failed_is_an_exit(t: Test) {
    // The sequence expects GLOBAL_GET of a missing global to be refused
    t.expect_command(Ref.wasmSeq.GLOBAL_GET("", "no_such_global"));
    t.expect_exit(1);
}
