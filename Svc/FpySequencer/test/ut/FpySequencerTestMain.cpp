// ----------------------------------------------------------------------
// TestMain.cpp
// ----------------------------------------------------------------------

#include <cmath>
#include "FpySequencerTester.hpp"
#include "Fw/Com/ComPacket.hpp"
#include "Fw/Test/UnitTest.hpp"
#include "Fw/Time/TimePortAc.hpp"
#include "Fw/Types/MallocAllocator.hpp"
#include "Os/FileSystem.hpp"
#include "STest/Random/Random.hpp"
#include "Svc/FpySequencer/FppConstantsAc.hpp"
#include "config/SerialPortIndexEnumAc.hpp"

namespace Svc {

using Signal = FpySequencer_SequencerStateMachineStateMachineBase::Signal;
using State = FpySequencer_SequencerStateMachineStateMachineBase::State;
using DirectiveError = Fpy::DirectiveErrorCode;

namespace {
// Registered below; deserialization is expected to fail before this can run
void failIfInvokedTimePortCallback(Fw::PassiveComponentBase* callComp, FwIndexType portNum, Fw::Time& time) {
    FAIL() << "Time port callback should not run when the payload is too small to deserialize";
}
}  // namespace

TEST_F(FpySequencerTester, waitRel) {
    REQUIREMENT("FPY-SEQ-007");
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_WaitRelDirective directive{};
    Fw::Time testTime(100, 100);
    setTestTime(testTime);

    tester_push<U32>(5);
    tester_push<U32>(123);
    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_waitRel_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_beginSleep);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->wakeupTime, Fw::Time(105, 223));
}

TEST_F(FpySequencerTester, waitRel_invalidUSeconds) {
    REQUIREMENT("FPY-SEQ-007");
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_WaitRelDirective directive{};
    Fw::Time testTime(100, 100);
    setTestTime(testTime);

    tester_push<U32>(5);
    tester_push<U32>(1000000);
    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_waitRel_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::INVALID_ARG);
}

TEST_F(FpySequencerTester, waitAbs) {
    REQUIREMENT("FPY-SEQ-008");
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_WaitAbsDirective directive{};

    tester_push<FwTimeBaseStoreType>(0);
    tester_push<U8>(0);
    tester_push<U32>(5);
    tester_push<U32>(123);
    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_waitAbs_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_beginSleep);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->wakeupTime, Fw::Time(5, 123));
}

TEST_F(FpySequencerTester, waitAbs_invalidUSeconds) {
    REQUIREMENT("FPY-SEQ-008");
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_WaitAbsDirective directive{};

    tester_push<FwTimeBaseStoreType>(0);
    tester_push<U8>(0);
    tester_push<U32>(5);
    tester_push<U32>(1000000);
    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_waitAbs_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::INVALID_ARG);
}

TEST_F(FpySequencerTester, goto) {
    REQUIREMENT("FPY-SEQ-001");
    REQUIREMENT("FPY-SEQ-017");
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_GotoDirective directive(123);
    tester_get_m_sequenceObj_ptr()->get_header().set_statementCount(456);
    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_goto_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->nextStatementIndex, 123);

    tester_get_m_runtime_ptr()->nextStatementIndex = 0;
    // out of bounds
    directive.set_statementIndex(111111);
    result = tester_goto_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STMT_OUT_OF_BOUNDS);
    err = DirectiveError::NO_ERROR;
    ASSERT_EQ(tester_get_m_runtime_ptr()->nextStatementIndex, 0);

    tester_get_m_runtime_ptr()->nextStatementIndex = 0;
    // just inside bounds
    directive.set_statementIndex(456);
    result = tester_goto_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->nextStatementIndex, 456);
}

TEST_F(FpySequencerTester, if) {
    REQUIREMENT("FPY-SEQ-001");
    REQUIREMENT("FPY-SEQ-021");
    tester_get_m_runtime_ptr()->nextStatementIndex = 100;
    tester_get_m_sequenceObj_ptr()->get_header().set_statementCount(123);
    tester_push<U8>(1);
    FpySequencer_IfDirective directive(111);
    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_if_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    // should not have changed stmtidx
    ASSERT_EQ(tester_get_m_runtime_ptr()->nextStatementIndex, 100);

    tester_push<U8>(0);  // set it to false
    result = tester_if_directiveHandler(directive, err);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    // should have changed stmtidx
    ASSERT_EQ(tester_get_m_runtime_ptr()->nextStatementIndex, 111);

    tester_get_m_runtime_ptr()->nextStatementIndex = 100;

    directive.set_falseGotoStmtIndex(tester_get_m_sequenceObj_ptr()->get_header().get_statementCount());
    tester_push<U8>(0);
    result = tester_if_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    // should have succeeded
    ASSERT_EQ(tester_get_m_runtime_ptr()->nextStatementIndex,
              tester_get_m_sequenceObj_ptr()->get_header().get_statementCount());

    tester_get_m_runtime_ptr()->nextStatementIndex = 100;

    // check underflow
    result = tester_if_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_UNDERFLOW);
    err = DirectiveError::NO_ERROR;
    // should not have changed stmtidx
    ASSERT_NE(tester_get_m_runtime_ptr()->nextStatementIndex, 111);

    tester_push<U8>(1);
    directive.set_falseGotoStmtIndex(tester_get_m_sequenceObj_ptr()->get_header().get_statementCount() + 1);
    result = tester_if_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STMT_OUT_OF_BOUNDS);
    err = DirectiveError::NO_ERROR;
    // should not have changed stmtidx
    ASSERT_NE(tester_get_m_runtime_ptr()->nextStatementIndex, 111);
}

TEST_F(FpySequencerTester, noOp) {
    REQUIREMENT("FPY-SEQ-018");
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_NoOpDirective directive;
    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_noOp_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
}

TEST_F(FpySequencerTester, pushTlmVal) {
    REQUIREMENT("FPY-SEQ-003");
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_PushTlmValDirective directive(456);
    nextTlmId = 456;
    nextTlmValue.setBuffLen(2);
    nextTlmValue.getBuffAddr()[0] = 200;
    nextTlmValue.getBuffAddr()[1] = 100;
    nextTlmTime.set(888, 777);
    DirectiveError err = DirectiveError::NO_ERROR;
    tester_get_m_runtime_ptr()->stack.size = 1;
    Signal result = tester_pushTlmVal_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_from_getTlmChan_SIZE(1);
    ASSERT_from_getTlmChan(0, 456, Fw::Time(), Fw::TlmBuffer());
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[1], nextTlmValue.getBuffAddr()[0]);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[2], nextTlmValue.getBuffAddr()[1]);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, nextTlmValue.getSize() + 1);
    clearHistory();

    // try getting a nonexistent chan
    directive.set_chanId(111);
    result = tester_pushTlmVal_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::TLM_CHAN_NOT_FOUND);
    err = DirectiveError::NO_ERROR;
    directive.set_chanId(456);

    // try overflow: one byte short of tlmValue.getSize()
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE - 1;
    result = tester_pushTlmVal_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_OVERFLOW);
    err = DirectiveError::NO_ERROR;

    // exact fit: exactly tlmValue.getSize() bytes free, must succeed
    tester_get_m_runtime_ptr()->stack.size =
        Fpy::MAX_STACK_SIZE - static_cast<Fpy::StackSizeType>(nextTlmValue.getSize());
    result = tester_pushTlmVal_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, Fpy::MAX_STACK_SIZE);
}

TEST_F(FpySequencerTester, pushTlmValAndTime) {
    REQUIREMENT("FPY-SEQ-003");
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_PushTlmValAndTimeDirective directive(456);
    nextTlmId = 456;
    nextTlmValue.setBuffLen(1);
    nextTlmValue.getBuffAddr()[0] = 200;
    nextTlmTime.set(888, 777);
    DirectiveError err = DirectiveError::NO_ERROR;
    tester_get_m_runtime_ptr()->stack.size = 0;
    Signal result = tester_pushTlmValAndTime_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_from_getTlmChan_SIZE(1);
    ASSERT_from_getTlmChan(0, 456, Fw::Time(), Fw::TlmBuffer());
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], nextTlmValue.getBuffAddr()[0]);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, nextTlmValue.getSize() + Fw::Time::SERIALIZED_SIZE);
    Fw::Time deserTime;
    Fw::ExternalSerializeBuffer esb(tester_get_m_runtime_ptr()->stack.bytes + 1, Fw::Time::SERIALIZED_SIZE);
    esb.setBuffLen(Fw::Time::SERIALIZED_SIZE);
    ASSERT_EQ(esb.deserializeTo(deserTime), Fw::SerializeStatus::FW_SERIALIZE_OK);
    ASSERT_EQ(deserTime, nextTlmTime);
    clearHistory();

    // try getting a nonexistent chan
    directive.set_chanId(111);
    result = tester_pushTlmValAndTime_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::TLM_CHAN_NOT_FOUND);
    err = DirectiveError::NO_ERROR;
    directive.set_chanId(456);

    // try overflow stack
    // should be one byte over (free space = Time::SERIALIZED_SIZE, but need tlmValue.getSize() + Time::SERIALIZED_SIZE)
    // Old double-subtraction form (MAX - tlmValue.getSize() - timeEsb.getSize() < stack.size) would
    // underflow to a large U32 when tlmValue.getSize() + timeEsb.getSize() > MAX_STACK_SIZE, silently
    // bypassing this check. The new remaining-capacity form avoids that underflow.
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE - Fw::Time::SERIALIZED_SIZE;
    result = tester_pushTlmValAndTime_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_OVERFLOW);

    // exact fit: exactly (tlmValue.getSize() + Time::SERIALIZED_SIZE) bytes free, must succeed
    err = DirectiveError::NO_ERROR;
    tester_get_m_runtime_ptr()->stack.size =
        Fpy::MAX_STACK_SIZE - static_cast<Fpy::StackSizeType>(nextTlmValue.getSize()) - Fw::Time::SERIALIZED_SIZE;
    result = tester_pushTlmValAndTime_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, Fpy::MAX_STACK_SIZE);
}

// Largest possible request: a full telemetry buffer plus a time. FpySequencer.hpp only requires
// MAX_STACK_SIZE >= FW_TLM_BUFFER_MAX_SIZE, so a configuration with MAX_STACK_SIZE == FW_TLM_BUFFER_MAX_SIZE
// is allowed and there the request does not fit. The subtraction form
// (MAX - tlmValue.getSize() - timeEsb.getSize() < stack.size) underflows in that configuration, accepts
// the push, and the stack then asserts. The remaining-capacity form reports STACK_OVERFLOW.
// In the default configuration (65535) the request fits and the test checks the exact resulting size.
TEST_F(FpySequencerTester, pushTlmValAndTimeFullBuffer) {
    REQUIREMENT("FPY-SEQ-003");
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_PushTlmValAndTimeDirective directive(456);
    nextTlmId = 456;
    nextTlmValue.setBuffLen(FW_TLM_BUFFER_MAX_SIZE);
    nextTlmTime.set(888, 777);
    DirectiveError err = DirectiveError::NO_ERROR;
    tester_get_m_runtime_ptr()->stack.size = 0;
    const FwSizeType needed = static_cast<FwSizeType>(FW_TLM_BUFFER_MAX_SIZE) + Fw::Time::SERIALIZED_SIZE;
    Signal result = tester_pushTlmValAndTime_directiveHandler(directive, err);
    if (needed > static_cast<FwSizeType>(Fpy::MAX_STACK_SIZE)) {
        ASSERT_EQ(result, Signal::stmtResponse_failure);
        ASSERT_EQ(err, DirectiveError::STACK_OVERFLOW);
        ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 0);
    } else {
        ASSERT_EQ(result, Signal::stmtResponse_success);
        ASSERT_EQ(err, DirectiveError::NO_ERROR);
        ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, needed);
    }
}

TEST_F(FpySequencerTester, pushPrm) {
    REQUIREMENT("FPY-SEQ-004");
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_PushPrmDirective directive(456);
    nextPrmId = 456;
    nextPrmValue.setBuffLen(2);
    nextPrmValue.getBuffAddr()[0] = 200;
    nextPrmValue.getBuffAddr()[1] = 100;
    DirectiveError err = DirectiveError::NO_ERROR;
    tester_get_m_runtime_ptr()->stack.size = 1;
    Signal result = tester_pushPrm_directiveHandler(directive, err);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_from_getParam_SIZE(1);
    ASSERT_from_getParam(0, 456, Fw::ParamBuffer());
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[1], nextPrmValue.getBuffAddr()[0]);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[2], nextPrmValue.getBuffAddr()[1]);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, nextPrmValue.getSize() + 1);
    clearHistory();

    // try getting a nonexistent param
    directive.set_prmId(111);
    result = tester_pushPrm_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::PRM_NOT_FOUND);
    err = DirectiveError::NO_ERROR;
    directive.set_prmId(456);

    // try stack overflow: one byte short of prmValue.getSize()
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE - 1;
    result = tester_pushPrm_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_OVERFLOW);
    err = DirectiveError::NO_ERROR;

    // exact fit: exactly prmValue.getSize() bytes free, must succeed
    tester_get_m_runtime_ptr()->stack.size =
        Fpy::MAX_STACK_SIZE - static_cast<Fpy::StackSizeType>(nextPrmValue.getSize());
    result = tester_pushPrm_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, Fpy::MAX_STACK_SIZE);

    tester_get_m_runtime_ptr()->stack.size = 1;
    clearHistory();

    tester_disconnect_getParam();
    result = tester_pushPrm_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::PRM_GET_NOT_CONNECTED);
    this->component.set_getParam_OutputPort(0, this->get_from_getParam(0));
}

TEST_F(FpySequencerTester, cmd) {
    REQUIREMENT("FPY-SEQ-013");
    REQUIREMENT("FPY-SEQ-021");
    U8 data[4] = {0x12, 0x23, 0x34, 0x45};
    FpySequencer_ConstCmdDirective directive(123, 0, sizeof(data));
    memcpy(directive.get_argBuf(), data, sizeof(data));
    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_constCmd_directiveHandler(directive, err);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(result, Signal::stmtResponse_keepWaiting);

    Fw::ComBuffer expected;
    ASSERT_EQ(expected.serializeFrom(static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_COMMAND)),
              Fw::SerializeStatus::FW_SERIALIZE_OK);
    ASSERT_EQ(expected.serializeFrom(directive.get_opCode()), Fw::SerializeStatus::FW_SERIALIZE_OK);
    ASSERT_EQ(expected.serializeFrom(data, sizeof(data), Fw::Serialization::OMIT_LENGTH),
              Fw::SerializeStatus::FW_SERIALIZE_OK);
    ASSERT_from_cmdOut_SIZE(1);
    ASSERT_from_cmdOut(0, expected, 0);
    this->clearHistory();

    // try dispatching again, make sure cmd uid is right
    tester_set_m_statementsDispatched(123);
    result = tester_constCmd_directiveHandler(directive, err);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(result, Signal::stmtResponse_keepWaiting);
    ASSERT_from_cmdOut(0, expected, tester_get_m_statementsDispatched());
    this->clearHistory();

    // modify sequences started, make sure correct
    tester_set_m_sequencesStarted(456);
    result = tester_constCmd_directiveHandler(directive, err);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(result, Signal::stmtResponse_keepWaiting);
    ASSERT_from_cmdOut(
        0, expected,
        (((tester_get_m_sequencesStarted() & 0xFFFF) << 16) | (tester_get_m_statementsDispatched() & 0xFFFF)));
}

TEST_F(FpySequencerTester, cmdStackOverflow) {
    REQUIREMENT("FPY-SEQ-013");
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_ConstCmdDirective directive(123, 0, 0);
    DirectiveError err = DirectiveError::NO_ERROR;
    // fill the stack so there is no room left to push the cmd response code
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE;
    Signal result = tester_constCmd_directiveHandler(directive, err);
    ASSERT_EQ(err, DirectiveError::STACK_OVERFLOW);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    // the cmd should not have been dispatched
    ASSERT_from_cmdOut_SIZE(0);

    // with exactly enough room for the response code, the cmd should be dispatched
    err = DirectiveError::NO_ERROR;
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE - sizeof(Fw::CmdResponse::SerialType);
    result = tester_constCmd_directiveHandler(directive, err);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(result, Signal::stmtResponse_keepWaiting);
    ASSERT_from_cmdOut_SIZE(1);
}

TEST_F(FpySequencerTester, stackOp) {
    REQUIREMENT("FPY-SEQ-021");
    // Test EQ (equal)
    FpySequencer_StackOpDirective directiveEQ(Fpy::DirectiveId::IEQ);
    tester_push<I64>(10);
    tester_push<I64>(10);
    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_stackOp_directiveHandler(directiveEQ, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 1);
    tester_get_m_runtime_ptr()->stack.size = 0;

    // Test NE (not equal)
    FpySequencer_StackOpDirective directiveNE(Fpy::DirectiveId::INE);
    tester_push<I64>(10);
    tester_push<I64>(20);
    result = tester_stackOp_directiveHandler(directiveNE, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 1);
    tester_get_m_runtime_ptr()->stack.size = 0;

    // Test OR (bitwise OR)
    FpySequencer_StackOpDirective directiveOR(Fpy::DirectiveId::OR);
    tester_push<U8>(5);   // 0b0101;
    tester_push<U8>(10);  // 0b1010;
    result = tester_stackOp_directiveHandler(directiveOR, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], 15);  // 0b1111
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 1);       // 0b1111
    tester_get_m_runtime_ptr()->stack.size = 0;

    // Test AND (bitwise AND)
    FpySequencer_StackOpDirective directiveAND(Fpy::DirectiveId::AND);
    tester_push<U8>(12);  // 0b1100;
    tester_push<U8>(10);  // 0b1010;
    result = tester_stackOp_directiveHandler(directiveAND, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], 8);  // 0b1111
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 1);      // 0b1111
    tester_get_m_runtime_ptr()->stack.size = 0;

    // Test signed comparison (SLT - signed less than)
    FpySequencer_StackOpDirective directiveSLT(Fpy::DirectiveId::SLT);
    tester_push<I64>(-5);
    tester_push<I64>(10);
    result = tester_stackOp_directiveHandler(directiveSLT, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 1);
    tester_get_m_runtime_ptr()->stack.size = 0;

    // Test unsigned comparison (ULT - unsigned less than)
    FpySequencer_StackOpDirective directiveULT(Fpy::DirectiveId::ULT);
    tester_push<I64>(5);
    tester_push<I64>(10);
    result = tester_stackOp_directiveHandler(directiveULT, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 1);
    tester_get_m_runtime_ptr()->stack.size = 0;

    // Test unsigned comparison (UGT - unsigned greater than)
    FpySequencer_StackOpDirective directiveUGT(Fpy::DirectiveId::UGT);
    tester_push<I64>(10);
    tester_push<I64>(5);
    result = tester_stackOp_directiveHandler(directiveUGT, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 1);
    tester_get_m_runtime_ptr()->stack.size = 0;

    // Test floating-point comparison (FLT - floating-point less than)
    FpySequencer_StackOpDirective directiveFLT(Fpy::DirectiveId::FLT);
    tester_push<F64>(5.5);
    tester_push<F64>(10.1);
    result = tester_stackOp_directiveHandler(directiveFLT, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 1);
    tester_get_m_runtime_ptr()->stack.size = 0;

    // Test floating-point comparison (FGE - floating-point greater or equal)
    FpySequencer_StackOpDirective directiveFGE(Fpy::DirectiveId::FGE);
    tester_push<F64>(10.1);
    tester_push<F64>(10.1);
    result = tester_stackOp_directiveHandler(directiveFGE, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 1);
    tester_get_m_runtime_ptr()->stack.size = 0;

    // Test out-of-bounds stack access
    FpySequencer_StackOpDirective directiveOOB(Fpy::DirectiveId::IEQ);
    result = tester_stackOp_directiveHandler(directiveOOB, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_UNDERFLOW);

    // Test invalid operation
    FpySequencer_StackOpDirective directiveInvalid(Fpy::DirectiveId::NO_OP);
    ASSERT_DEATH_IF_SUPPORTED(tester_stackOp_directiveHandler(directiveInvalid, err), "Assert: ");
}

TEST_F(FpySequencerTester, ieq) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<I64>(-1);
    tester_push<I64>(-1);
    ASSERT_EQ(tester_op_ieq(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;
    tester_push<I64>(-1);
    tester_push<I64>(1);
    ASSERT_EQ(tester_op_ieq(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
}

TEST_F(FpySequencerTester, ine) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<I64>(-1);
    tester_push<I64>(-1);
    ASSERT_EQ(tester_op_ine(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;
    tester_push<I64>(-1);
    tester_push<I64>(1);
    ASSERT_EQ(tester_op_ine(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
}

TEST_F(FpySequencerTester, or) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<U8>(FW_SERIALIZE_TRUE_VALUE);
    tester_push<U8>(FW_SERIALIZE_TRUE_VALUE);
    ASSERT_EQ(tester_op_or(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;
    tester_push<U8>(FW_SERIALIZE_TRUE_VALUE);
    tester_push<U8>(FW_SERIALIZE_FALSE_VALUE);
    ASSERT_EQ(tester_op_or(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;
    tester_push<U8>(FW_SERIALIZE_FALSE_VALUE);
    tester_push<U8>(FW_SERIALIZE_FALSE_VALUE);
    ASSERT_EQ(tester_op_or(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
}

TEST_F(FpySequencerTester, and) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<U8>(FW_SERIALIZE_FALSE_VALUE);
    tester_push<U8>(FW_SERIALIZE_FALSE_VALUE);
    ASSERT_EQ(tester_op_and(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;
    tester_push<U8>(FW_SERIALIZE_TRUE_VALUE);
    tester_push<U8>(FW_SERIALIZE_FALSE_VALUE);
    ASSERT_EQ(tester_op_and(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;
    tester_push<U8>(FW_SERIALIZE_TRUE_VALUE);
    tester_push<U8>(FW_SERIALIZE_TRUE_VALUE);
    ASSERT_EQ(tester_op_and(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
}

TEST_F(FpySequencerTester, ult) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<U64>(0);
    tester_push<U64>(std::numeric_limits<U64>::max());
    ASSERT_EQ(tester_op_ult(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<U64>(0);
    tester_push<U64>(0);
    ASSERT_EQ(tester_op_ult(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<U64>(0);
    tester_push<U64>(1);
    ASSERT_EQ(tester_op_ult(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
}

TEST_F(FpySequencerTester, ule) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<U64>(0);
    tester_push<U64>(std::numeric_limits<U64>::max());
    ASSERT_EQ(tester_op_ule(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<U64>(0);
    tester_push<U64>(0);
    ASSERT_EQ(tester_op_ule(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<U64>(0);
    tester_push<U64>(1);
    ASSERT_EQ(tester_op_ule(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<U64>(2);
    tester_push<U64>(1);
    ASSERT_EQ(tester_op_ule(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
}

TEST_F(FpySequencerTester, ugt) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<U64>(std::numeric_limits<U64>::max());
    tester_push<U64>(0);
    ASSERT_EQ(tester_op_ugt(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<U64>(0);
    tester_push<U64>(0);
    ASSERT_EQ(tester_op_ugt(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<U64>(1);
    tester_push<U64>(0);
    ASSERT_EQ(tester_op_ugt(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
}

TEST_F(FpySequencerTester, uge) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<U64>(std::numeric_limits<U64>::max());
    tester_push<U64>(0);
    ASSERT_EQ(tester_op_uge(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<U64>(0);
    tester_push<U64>(0);
    ASSERT_EQ(tester_op_uge(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<U64>(1);
    tester_push<U64>(0);
    ASSERT_EQ(tester_op_uge(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<U64>(1);
    tester_push<U64>(2);
    ASSERT_EQ(tester_op_uge(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
}

TEST_F(FpySequencerTester, slt) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<I64>(0);
    tester_push<I64>(std::numeric_limits<I64>::max());
    ASSERT_EQ(tester_op_slt(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<I64>(0);
    tester_push<I64>(0);
    ASSERT_EQ(tester_op_slt(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<I64>(0);
    tester_push<I64>(1);
    ASSERT_EQ(tester_op_slt(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
}

TEST_F(FpySequencerTester, sle) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<I64>(0);
    tester_push<I64>(std::numeric_limits<I64>::max());
    ASSERT_EQ(tester_op_sle(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<I64>(0);
    tester_push<I64>(0);
    ASSERT_EQ(tester_op_sle(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<I64>(0);
    tester_push<I64>(-1);
    ASSERT_EQ(tester_op_sle(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
}

TEST_F(FpySequencerTester, sgt) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<I64>(0);
    tester_push<I64>(std::numeric_limits<I64>::max());
    ASSERT_EQ(tester_op_sgt(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<I64>(0);
    tester_push<I64>(0);
    ASSERT_EQ(tester_op_sgt(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<I64>(0);
    tester_push<I64>(-1);
    ASSERT_EQ(tester_op_sgt(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
}

TEST_F(FpySequencerTester, sge) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<I64>(0);
    tester_push<I64>(std::numeric_limits<I64>::max());
    ASSERT_EQ(tester_op_sge(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<I64>(0);
    tester_push<I64>(0);
    ASSERT_EQ(tester_op_sge(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<I64>(0);
    tester_push<I64>(-1);
    ASSERT_EQ(tester_op_sge(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
}

TEST_F(FpySequencerTester, flt) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<F64>(0.0);
    tester_push<F64>(std::numeric_limits<F64>::max());
    ASSERT_EQ(tester_op_flt(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<F64>(0.0);
    tester_push<F64>(0.0);
    ASSERT_EQ(tester_op_flt(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<F64>(0.0);
    tester_push<F64>(-1.0);
    ASSERT_EQ(tester_op_flt(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<F64>(0.0);
    tester_push<F64>(std::numeric_limits<F64>::quiet_NaN());
    ASSERT_EQ(tester_op_flt(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
}

TEST_F(FpySequencerTester, fle) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<F64>(0.0);
    tester_push<F64>(std::numeric_limits<F64>::max());
    ASSERT_EQ(tester_op_fle(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<F64>(0.0);
    tester_push<F64>(0.0);
    ASSERT_EQ(tester_op_fle(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<F64>(0.0);
    tester_push<F64>(-1.0);
    ASSERT_EQ(tester_op_fle(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<F64>(std::numeric_limits<F64>::quiet_NaN());
    tester_push<F64>(std::numeric_limits<F64>::quiet_NaN());
    ASSERT_EQ(tester_op_fle(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
}

TEST_F(FpySequencerTester, fgt) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<F64>(0.0);
    tester_push<F64>(std::numeric_limits<F64>::max());
    ASSERT_EQ(tester_op_fgt(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<F64>(0.0);
    tester_push<F64>(0.0);
    ASSERT_EQ(tester_op_fgt(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<F64>(0.0);
    tester_push<F64>(-1.0);
    ASSERT_EQ(tester_op_fgt(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<F64>(0.0);
    tester_push<F64>(std::numeric_limits<F64>::quiet_NaN());
    ASSERT_EQ(tester_op_fgt(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
}

TEST_F(FpySequencerTester, fge) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<F64>(0.0);
    tester_push<F64>(std::numeric_limits<F64>::max());
    ASSERT_EQ(tester_op_fge(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<F64>(0.0);
    tester_push<F64>(0.0);
    ASSERT_EQ(tester_op_fge(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<F64>(0.0);
    tester_push<F64>(-1.0);
    ASSERT_EQ(tester_op_fge(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<F64>(std::numeric_limits<F64>::quiet_NaN());
    tester_push<F64>(std::numeric_limits<F64>::quiet_NaN());
    ASSERT_EQ(tester_op_fge(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
}

TEST_F(FpySequencerTester, feq) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<F64>(0.0);
    tester_push<F64>(std::numeric_limits<F64>::max());
    ASSERT_EQ(tester_op_feq(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<F64>(0.0);
    tester_push<F64>(0.0);
    ASSERT_EQ(tester_op_feq(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<F64>(0.0);
    tester_push<F64>(-1.0);
    ASSERT_EQ(tester_op_feq(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<F64>(std::numeric_limits<F64>::quiet_NaN());
    tester_push<F64>(std::numeric_limits<F64>::quiet_NaN());
    ASSERT_EQ(tester_op_feq(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
}

TEST_F(FpySequencerTester, fne) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<F64>(0.0);
    tester_push<F64>(std::numeric_limits<F64>::max());
    ASSERT_EQ(tester_op_fne(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<F64>(0.0);
    tester_push<F64>(0.0);
    ASSERT_EQ(tester_op_fne(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<F64>(0.0);
    tester_push<F64>(-1.0);
    ASSERT_EQ(tester_op_fne(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
    tester_get_m_runtime_ptr()->stack.size = 0;

    tester_push<F64>(std::numeric_limits<F64>::quiet_NaN());
    tester_push<F64>(std::numeric_limits<F64>::quiet_NaN());
    ASSERT_EQ(tester_op_fne(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_TRUE_VALUE);
}

TEST_F(FpySequencerTester, not) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<U8>(FW_SERIALIZE_TRUE_VALUE);
    ASSERT_EQ(tester_op_not(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], FW_SERIALIZE_FALSE_VALUE);
}

TEST_F(FpySequencerTester, fptrunc) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    F64 src = 123.123;
    F32 expected = static_cast<F32>(src);

    tester_push<F64>(src);
    ASSERT_EQ(tester_op_fptrunc(), DirectiveError::NO_ERROR);
    ASSERT_EQ(expected, tester_pop<F32>());
}

TEST_F(FpySequencerTester, fpext) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    F32 src = 123.123f;
    F64 expected = static_cast<F64>(src);

    tester_push<F32>(src);
    ASSERT_EQ(tester_op_fpext(), DirectiveError::NO_ERROR);
    ASSERT_EQ(expected, tester_pop<F64>());
}

TEST_F(FpySequencerTester, fptosi) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    F64 src = 123.123;
    I64 expected = static_cast<I64>(src);

    tester_push<F64>(src);
    ASSERT_EQ(tester_op_fptosi(), DirectiveError::NO_ERROR);
    ASSERT_EQ(expected, tester_pop<I64>());
}

TEST_F(FpySequencerTester, fptosi_saturates) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    // saturating conversion: NaN -> 0, out-of-range clamps to I64 min/max
    tester_push<F64>(std::numeric_limits<F64>::quiet_NaN());
    ASSERT_EQ(tester_op_fptosi(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), 0);

    tester_push<F64>(std::numeric_limits<F64>::infinity());
    ASSERT_EQ(tester_op_fptosi(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), std::numeric_limits<I64>::max());

    tester_push<F64>(-std::numeric_limits<F64>::infinity());
    ASSERT_EQ(tester_op_fptosi(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), std::numeric_limits<I64>::min());

    tester_push<F64>(1e300);
    ASSERT_EQ(tester_op_fptosi(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), std::numeric_limits<I64>::max());

    tester_push<F64>(-1e300);
    ASSERT_EQ(tester_op_fptosi(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), std::numeric_limits<I64>::min());

    // truncation toward zero for in-range values
    tester_push<F64>(-3.7);
    ASSERT_EQ(tester_op_fptosi(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), -3);
}

TEST_F(FpySequencerTester, sitofp) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    I64 src = 123;
    F64 expected = static_cast<F64>(src);

    tester_push<I64>(src);
    ASSERT_EQ(tester_op_sitofp(), DirectiveError::NO_ERROR);
    ASSERT_EQ(expected, tester_pop<F64>());
}

TEST_F(FpySequencerTester, fptoui) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    F64 src = 123.123;
    U64 expected = static_cast<U64>(src);

    tester_push<F64>(src);
    ASSERT_EQ(tester_op_fptoui(), DirectiveError::NO_ERROR);
    ASSERT_EQ(expected, tester_pop<U64>());
}

TEST_F(FpySequencerTester, fptoui_saturates) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    // saturating conversion: NaN -> 0, negatives clamp to 0, out-of-range
    // clamps to U64 max
    tester_push<F64>(std::numeric_limits<F64>::quiet_NaN());
    ASSERT_EQ(tester_op_fptoui(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<U64>(), 0U);

    tester_push<F64>(-5.5);
    ASSERT_EQ(tester_op_fptoui(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<U64>(), 0U);

    tester_push<F64>(-std::numeric_limits<F64>::infinity());
    ASSERT_EQ(tester_op_fptoui(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<U64>(), 0U);

    tester_push<F64>(std::numeric_limits<F64>::infinity());
    ASSERT_EQ(tester_op_fptoui(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<U64>(), std::numeric_limits<U64>::max());

    tester_push<F64>(1e300);
    ASSERT_EQ(tester_op_fptoui(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<U64>(), std::numeric_limits<U64>::max());
}

TEST_F(FpySequencerTester, uitofp) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    U64 src = 123;
    F64 expected = static_cast<F64>(src);

    tester_push<U64>(src);
    ASSERT_EQ(tester_op_uitofp(), DirectiveError::NO_ERROR);
    ASSERT_EQ(expected, tester_pop<F64>());
}

TEST_F(FpySequencerTester, add) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<I64>(100);
    tester_push<I64>(23);
    ASSERT_EQ(tester_op_add(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), 123);
}

TEST_F(FpySequencerTester, sub) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<I64>(150);
    tester_push<I64>(27);
    ASSERT_EQ(tester_op_sub(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), 123);
}

TEST_F(FpySequencerTester, mul) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<I64>(41);
    tester_push<I64>(3);
    ASSERT_EQ(tester_op_mul(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), 123);
}

TEST_F(FpySequencerTester, udiv) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<U64>(246);
    tester_push<U64>(2);
    ASSERT_EQ(tester_op_udiv(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<U64>(), 123);
}

TEST_F(FpySequencerTester, sdiv) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<I64>(-246);
    tester_push<I64>(-2);
    ASSERT_EQ(tester_op_sdiv(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), 123);
}

TEST_F(FpySequencerTester, sdiv_floors_toward_negative_infinity) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    // Fpy // floors (Python semantics); C++ / truncates toward zero and
    // rounds negative inexact quotients the wrong way
    tester_push<I64>(-7);
    tester_push<I64>(2);
    ASSERT_EQ(tester_op_sdiv(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), -4);

    tester_push<I64>(7);
    tester_push<I64>(-2);
    ASSERT_EQ(tester_op_sdiv(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), -4);

    tester_push<I64>(-7);
    tester_push<I64>(-2);
    ASSERT_EQ(tester_op_sdiv(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), 3);

    // exact quotients need no adjustment
    tester_push<I64>(-6);
    tester_push<I64>(2);
    ASSERT_EQ(tester_op_sdiv(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), -3);
}

TEST_F(FpySequencerTester, sdiv_int_min_by_minus_one_overflows) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    // the one signed division that can overflow: |I64 min / -1| = 2^63
    tester_push<I64>(std::numeric_limits<I64>::min());
    tester_push<I64>(-1);
    ASSERT_EQ(tester_op_sdiv(), DirectiveError::ARITHMETIC_OVERFLOW);
}

TEST_F(FpySequencerTester, umod) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<U64>(123);
    tester_push<U64>(10);
    ASSERT_EQ(tester_op_umod(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<U64>(), 3);
}

TEST_F(FpySequencerTester, smod) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<I64>(-7);
    tester_push<I64>(-3);
    ASSERT_EQ(tester_op_smod(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), -1);
}

TEST_F(FpySequencerTester, fadd) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<F64>(100.5);
    tester_push<F64>(22.5);
    ASSERT_EQ(tester_op_fadd(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<F64>(), 123.0);
}

TEST_F(FpySequencerTester, fsub) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<F64>(150.5);
    tester_push<F64>(27.5);
    ASSERT_EQ(tester_op_fsub(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<F64>(), 123.0);
}

TEST_F(FpySequencerTester, fmul) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<F64>(41.0);
    tester_push<F64>(3.0);
    ASSERT_EQ(tester_op_fmul(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<F64>(), 123.0);
}

TEST_F(FpySequencerTester, fdiv) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<F64>(246.0);
    tester_push<F64>(2.0);
    ASSERT_EQ(tester_op_fdiv(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<F64>(), 123.0);
}

TEST_F(FpySequencerTester, fpow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<F64>(3.0);
    tester_push<F64>(2.0);
    ASSERT_EQ(tester_op_fpow(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<F64>(), 9.0);
}

TEST_F(FpySequencerTester, flog) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<F64>(2.718281828459045);  // e
    ASSERT_EQ(tester_op_flog(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<F64>(), 1.0);
}
TEST_F(FpySequencerTester, fmod) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<F64>(-8.5);
    tester_push<F64>(-2.5);
    ASSERT_EQ(tester_op_fmod(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<F64>(), -1.0);
}

TEST_F(FpySequencerTester, fmod_exact_multiple_zero_sign) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    // Python float %: a zero result takes the divisor's sign
    tester_push<F64>(2.0);
    tester_push<F64>(-1.0);
    ASSERT_EQ(tester_op_fmod(), DirectiveError::NO_ERROR);
    F64 res = tester_pop<F64>();
    ASSERT_EQ(res, 0.0);
    ASSERT_TRUE(std::signbit(res));

    tester_push<F64>(-1.5);
    tester_push<F64>(0.5);
    ASSERT_EQ(tester_op_fmod(), DirectiveError::NO_ERROR);
    res = tester_pop<F64>();
    ASSERT_EQ(res, 0.0);
    ASSERT_FALSE(std::signbit(res));
}

TEST_F(FpySequencerTester, ffloor) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<F64>(7.5);
    ASSERT_EQ(tester_op_ffloor(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<F64>(), 7.0);
    // floors toward -inf, not toward zero
    tester_push<F64>(-0.5);
    ASSERT_EQ(tester_op_ffloor(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<F64>(), -1.0);
    // a value in (0, 1) floors to 0.0
    tester_push<F64>(0.5);
    ASSERT_EQ(tester_op_ffloor(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<F64>(), 0.0);
}

TEST_F(FpySequencerTester, ffloor_preserves_zero_sign) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<F64>(-0.0);
    ASSERT_EQ(tester_op_ffloor(), DirectiveError::NO_ERROR);
    F64 res = tester_pop<F64>();
    ASSERT_EQ(res, 0.0);
    ASSERT_TRUE(std::signbit(res));
    tester_push<F64>(0.0);
    ASSERT_EQ(tester_op_ffloor(), DirectiveError::NO_ERROR);
    res = tester_pop<F64>();
    ASSERT_EQ(res, 0.0);
    ASSERT_FALSE(std::signbit(res));
}

TEST_F(FpySequencerTester, ffloor_inf_nan_passthrough) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<F64>(std::numeric_limits<F64>::infinity());
    ASSERT_EQ(tester_op_ffloor(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<F64>(), std::numeric_limits<F64>::infinity());
    tester_push<F64>(-std::numeric_limits<F64>::infinity());
    ASSERT_EQ(tester_op_ffloor(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<F64>(), -std::numeric_limits<F64>::infinity());
    tester_push<F64>(std::numeric_limits<F64>::quiet_NaN());
    ASSERT_EQ(tester_op_ffloor(), DirectiveError::NO_ERROR);
    ASSERT_TRUE(std::isnan(tester_pop<F64>()));
}

TEST_F(FpySequencerTester, iabs) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<I64>(-5);
    ASSERT_EQ(tester_op_iabs(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), 5);
    tester_push<I64>(5);
    ASSERT_EQ(tester_op_iabs(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), 5);
    tester_push<I64>(std::numeric_limits<I64>::max());
    ASSERT_EQ(tester_op_iabs(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), std::numeric_limits<I64>::max());
}

TEST_F(FpySequencerTester, iabs_int_min_overflows) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    // abs(I64 min) is not representable in I64
    tester_push<I64>(std::numeric_limits<I64>::min());
    ASSERT_EQ(tester_op_iabs(), DirectiveError::ARITHMETIC_OVERFLOW);
}

TEST_F(FpySequencerTester, fabs) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<F64>(-2.5);
    ASSERT_EQ(tester_op_fabs(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<F64>(), 2.5);
    tester_push<F64>(2.5);
    ASSERT_EQ(tester_op_fabs(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<F64>(), 2.5);
}

TEST_F(FpySequencerTester, fabs_clears_zero_sign) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<F64>(-0.0);
    ASSERT_EQ(tester_op_fabs(), DirectiveError::NO_ERROR);
    F64 res = tester_pop<F64>();
    ASSERT_EQ(res, 0.0);
    ASSERT_FALSE(std::signbit(res));
}

TEST_F(FpySequencerTester, fabs_inf_nan) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<F64>(-std::numeric_limits<F64>::infinity());
    ASSERT_EQ(tester_op_fabs(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<F64>(), std::numeric_limits<F64>::infinity());
    tester_push<F64>(std::numeric_limits<F64>::quiet_NaN());
    ASSERT_EQ(tester_op_fabs(), DirectiveError::NO_ERROR);
    ASSERT_TRUE(std::isnan(tester_pop<F64>()));
}

TEST_F(FpySequencerTester, ffloor_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_ffloor(), DirectiveError::STACK_UNDERFLOW);
    tester_push<U32>(0);
    ASSERT_EQ(tester_op_ffloor(), DirectiveError::STACK_UNDERFLOW);
}

TEST_F(FpySequencerTester, iabs_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_iabs(), DirectiveError::STACK_UNDERFLOW);
    tester_push<U32>(0);
    ASSERT_EQ(tester_op_iabs(), DirectiveError::STACK_UNDERFLOW);
}

TEST_F(FpySequencerTester, fabs_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_fabs(), DirectiveError::STACK_UNDERFLOW);
    tester_push<U32>(0);
    ASSERT_EQ(tester_op_fabs(), DirectiveError::STACK_UNDERFLOW);
}

// ======================================================================
// Binary op stack underflow tests
// Each binary op is tested with an empty stack and with only one operand.
// ======================================================================

// --- or / and (need 2x U8) ---
TEST_F(FpySequencerTester, or_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    // empty stack
    ASSERT_EQ(tester_op_or(), DirectiveError::STACK_UNDERFLOW);
    // only one operand
    tester_push<U8>(1);
    ASSERT_EQ(tester_op_or(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, and_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_and(), DirectiveError::STACK_UNDERFLOW);
    tester_push<U8>(1);
    ASSERT_EQ(tester_op_and(), DirectiveError::STACK_UNDERFLOW);
}

// --- ieq / ine (need 2x I64) ---
TEST_F(FpySequencerTester, ieq_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_ieq(), DirectiveError::STACK_UNDERFLOW);
    tester_push<I64>(1);
    ASSERT_EQ(tester_op_ieq(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, ine_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_ine(), DirectiveError::STACK_UNDERFLOW);
    tester_push<I64>(1);
    ASSERT_EQ(tester_op_ine(), DirectiveError::STACK_UNDERFLOW);
}

// --- unsigned comparisons (need 2x U64) ---
TEST_F(FpySequencerTester, ult_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_ult(), DirectiveError::STACK_UNDERFLOW);
    tester_push<U64>(1);
    ASSERT_EQ(tester_op_ult(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, ule_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_ule(), DirectiveError::STACK_UNDERFLOW);
    tester_push<U64>(1);
    ASSERT_EQ(tester_op_ule(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, ugt_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_ugt(), DirectiveError::STACK_UNDERFLOW);
    tester_push<U64>(1);
    ASSERT_EQ(tester_op_ugt(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, uge_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_uge(), DirectiveError::STACK_UNDERFLOW);
    tester_push<U64>(1);
    ASSERT_EQ(tester_op_uge(), DirectiveError::STACK_UNDERFLOW);
}

// --- signed comparisons (need 2x I64) ---
TEST_F(FpySequencerTester, slt_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_slt(), DirectiveError::STACK_UNDERFLOW);
    tester_push<I64>(1);
    ASSERT_EQ(tester_op_slt(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, sle_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_sle(), DirectiveError::STACK_UNDERFLOW);
    tester_push<I64>(1);
    ASSERT_EQ(tester_op_sle(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, sgt_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_sgt(), DirectiveError::STACK_UNDERFLOW);
    tester_push<I64>(1);
    ASSERT_EQ(tester_op_sgt(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, sge_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_sge(), DirectiveError::STACK_UNDERFLOW);
    tester_push<I64>(1);
    ASSERT_EQ(tester_op_sge(), DirectiveError::STACK_UNDERFLOW);
}

// --- float comparisons (need 2x F64) ---
TEST_F(FpySequencerTester, feq_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_feq(), DirectiveError::STACK_UNDERFLOW);
    tester_push<F64>(1.0);
    ASSERT_EQ(tester_op_feq(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, fne_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_fne(), DirectiveError::STACK_UNDERFLOW);
    tester_push<F64>(1.0);
    ASSERT_EQ(tester_op_fne(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, flt_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_flt(), DirectiveError::STACK_UNDERFLOW);
    tester_push<F64>(1.0);
    ASSERT_EQ(tester_op_flt(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, fle_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_fle(), DirectiveError::STACK_UNDERFLOW);
    tester_push<F64>(1.0);
    ASSERT_EQ(tester_op_fle(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, fgt_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_fgt(), DirectiveError::STACK_UNDERFLOW);
    tester_push<F64>(1.0);
    ASSERT_EQ(tester_op_fgt(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, fge_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_fge(), DirectiveError::STACK_UNDERFLOW);
    tester_push<F64>(1.0);
    ASSERT_EQ(tester_op_fge(), DirectiveError::STACK_UNDERFLOW);
}

// --- integer arithmetic (need 2x I64) ---
TEST_F(FpySequencerTester, add_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_add(), DirectiveError::STACK_UNDERFLOW);
    tester_push<I64>(1);
    ASSERT_EQ(tester_op_add(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, sub_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_sub(), DirectiveError::STACK_UNDERFLOW);
    tester_push<I64>(1);
    ASSERT_EQ(tester_op_sub(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, mul_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_mul(), DirectiveError::STACK_UNDERFLOW);
    tester_push<I64>(1);
    ASSERT_EQ(tester_op_mul(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, sdiv_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_sdiv(), DirectiveError::STACK_UNDERFLOW);
    tester_push<I64>(1);
    ASSERT_EQ(tester_op_sdiv(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, smod_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_smod(), DirectiveError::STACK_UNDERFLOW);
    tester_push<I64>(1);
    ASSERT_EQ(tester_op_smod(), DirectiveError::STACK_UNDERFLOW);
}

// --- unsigned arithmetic (need 2x U64) ---
TEST_F(FpySequencerTester, udiv_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_udiv(), DirectiveError::STACK_UNDERFLOW);
    tester_push<U64>(1);
    ASSERT_EQ(tester_op_udiv(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, umod_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_umod(), DirectiveError::STACK_UNDERFLOW);
    tester_push<U64>(1);
    ASSERT_EQ(tester_op_umod(), DirectiveError::STACK_UNDERFLOW);
}

// --- float arithmetic (need 2x F64) ---
TEST_F(FpySequencerTester, fadd_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_fadd(), DirectiveError::STACK_UNDERFLOW);
    tester_push<F64>(1.0);
    ASSERT_EQ(tester_op_fadd(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, fsub_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_fsub(), DirectiveError::STACK_UNDERFLOW);
    tester_push<F64>(1.0);
    ASSERT_EQ(tester_op_fsub(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, fmul_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_fmul(), DirectiveError::STACK_UNDERFLOW);
    tester_push<F64>(1.0);
    ASSERT_EQ(tester_op_fmul(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, fdiv_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_fdiv(), DirectiveError::STACK_UNDERFLOW);
    tester_push<F64>(1.0);
    ASSERT_EQ(tester_op_fdiv(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, fpow_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_fpow(), DirectiveError::STACK_UNDERFLOW);
    tester_push<F64>(1.0);
    ASSERT_EQ(tester_op_fpow(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, fmod_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_fmod(), DirectiveError::STACK_UNDERFLOW);
    tester_push<F64>(1.0);
    ASSERT_EQ(tester_op_fmod(), DirectiveError::STACK_UNDERFLOW);
}

// ======================================================================
// Unary op stack underflow tests (not, fpext, fptrunc, fptosi, sitofp,
// fptoui, uitofp, flog, siext, ziext, itrunc)
// ======================================================================

TEST_F(FpySequencerTester, not_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_not(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, fpext_underflow) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_fpext(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, fptrunc_underflow) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_fptrunc(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, fptosi_underflow) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_fptosi(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, sitofp_underflow) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_sitofp(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, fptoui_underflow) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_fptoui(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, uitofp_underflow) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_uitofp(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, flog_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_flog(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, siext_8_64_underflow) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_siext_8_64(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, siext_16_64_underflow) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_siext_16_64(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, siext_32_64_underflow) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_siext_32_64(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, ziext_8_64_underflow) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_ziext_8_64(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, ziext_16_64_underflow) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_ziext_16_64(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, ziext_32_64_underflow) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_ziext_32_64(), DirectiveError::STACK_UNDERFLOW);
}

// ======================================================================
// Widening op stack overflow tests (fpext, siext, ziext). These pop a
// narrow value and push a wider one, so with the narrow operand at the top
// of a full stack the result does not fit. The op must report
// STACK_OVERFLOW and leave the stack unchanged rather than assert.
// ======================================================================

TEST_F(FpySequencerTester, fpext_overflow) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE - sizeof(F32);
    tester_push<F32>(1.5f);
    ASSERT_EQ(tester_op_fpext(), DirectiveError::STACK_OVERFLOW);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, Fpy::MAX_STACK_SIZE);
    ASSERT_EQ(tester_pop<F32>(), 1.5f);

    // Exactly enough room for the wider result succeeds
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE - sizeof(F64);
    tester_push<F32>(1.5f);
    ASSERT_EQ(tester_op_fpext(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, Fpy::MAX_STACK_SIZE);
    ASSERT_EQ(tester_pop<F64>(), 1.5);
}
TEST_F(FpySequencerTester, siext_8_64_overflow) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE - sizeof(I8);
    tester_push<I8>(-42);
    ASSERT_EQ(tester_op_siext_8_64(), DirectiveError::STACK_OVERFLOW);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, Fpy::MAX_STACK_SIZE);
    ASSERT_EQ(tester_pop<I8>(), -42);

    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE - sizeof(I64);
    tester_push<I8>(-42);
    ASSERT_EQ(tester_op_siext_8_64(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), -42);
}
TEST_F(FpySequencerTester, siext_16_64_overflow) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE - sizeof(I16);
    tester_push<I16>(-1000);
    ASSERT_EQ(tester_op_siext_16_64(), DirectiveError::STACK_OVERFLOW);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, Fpy::MAX_STACK_SIZE);
    ASSERT_EQ(tester_pop<I16>(), -1000);

    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE - sizeof(I64);
    tester_push<I16>(-1000);
    ASSERT_EQ(tester_op_siext_16_64(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), -1000);
}
TEST_F(FpySequencerTester, siext_32_64_overflow) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE - sizeof(I32);
    tester_push<I32>(-100000);
    ASSERT_EQ(tester_op_siext_32_64(), DirectiveError::STACK_OVERFLOW);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, Fpy::MAX_STACK_SIZE);
    ASSERT_EQ(tester_pop<I32>(), -100000);

    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE - sizeof(I64);
    tester_push<I32>(-100000);
    ASSERT_EQ(tester_op_siext_32_64(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), -100000);
}
TEST_F(FpySequencerTester, ziext_8_64_overflow) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE - sizeof(U8);
    tester_push<U8>(200);
    ASSERT_EQ(tester_op_ziext_8_64(), DirectiveError::STACK_OVERFLOW);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, Fpy::MAX_STACK_SIZE);
    ASSERT_EQ(tester_pop<U8>(), 200);

    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE - sizeof(U64);
    tester_push<U8>(200);
    ASSERT_EQ(tester_op_ziext_8_64(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<U64>(), 200);
}
TEST_F(FpySequencerTester, ziext_16_64_overflow) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE - sizeof(U16);
    tester_push<U16>(60000);
    ASSERT_EQ(tester_op_ziext_16_64(), DirectiveError::STACK_OVERFLOW);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, Fpy::MAX_STACK_SIZE);
    ASSERT_EQ(tester_pop<U16>(), 60000);

    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE - sizeof(U64);
    tester_push<U16>(60000);
    ASSERT_EQ(tester_op_ziext_16_64(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<U64>(), 60000);
}
TEST_F(FpySequencerTester, ziext_32_64_overflow) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE - sizeof(U32);
    tester_push<U32>(4000000000U);
    ASSERT_EQ(tester_op_ziext_32_64(), DirectiveError::STACK_OVERFLOW);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, Fpy::MAX_STACK_SIZE);
    ASSERT_EQ(tester_pop<U32>(), 4000000000U);

    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE - sizeof(U64);
    tester_push<U32>(4000000000U);
    ASSERT_EQ(tester_op_ziext_32_64(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<U64>(), 4000000000U);
}
TEST_F(FpySequencerTester, itrunc_64_8_underflow) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_itrunc_64_8(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, itrunc_64_16_underflow) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_itrunc_64_16(), DirectiveError::STACK_UNDERFLOW);
}
TEST_F(FpySequencerTester, itrunc_64_32_underflow) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    ASSERT_EQ(tester_op_itrunc_64_32(), DirectiveError::STACK_UNDERFLOW);
}

// ======================================================================
// Arithmetic overflow/underflow tests
// ======================================================================

// --- add overflow/underflow ---
TEST_F(FpySequencerTester, add_overflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<I64>(std::numeric_limits<I64>::max());
    tester_push<I64>(1);
    ASSERT_EQ(tester_op_add(), DirectiveError::ARITHMETIC_OVERFLOW);
}
TEST_F(FpySequencerTester, add_arithmetic_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<I64>(std::numeric_limits<I64>::min());
    tester_push<I64>(-1);
    ASSERT_EQ(tester_op_add(), DirectiveError::ARITHMETIC_UNDERFLOW);
}

// --- sub overflow/underflow ---
TEST_F(FpySequencerTester, sub_overflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    // lhs positive, rhs negative: lhs - rhs overflows
    tester_push<I64>(std::numeric_limits<I64>::max());
    tester_push<I64>(-1);
    ASSERT_EQ(tester_op_sub(), DirectiveError::ARITHMETIC_OVERFLOW);
}
TEST_F(FpySequencerTester, sub_overflow_lhs_zero) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    // lhs zero, rhs most negative: 0 - rhs overflows (nasa/fprime#6501)
    tester_push<I64>(0);
    tester_push<I64>(std::numeric_limits<I64>::min());
    ASSERT_EQ(tester_op_sub(), DirectiveError::ARITHMETIC_OVERFLOW);
    // lhs zero, rhs one above the most negative: the result is the largest value
    tester_push<I64>(0);
    tester_push<I64>(std::numeric_limits<I64>::min() + 1);
    ASSERT_EQ(tester_op_sub(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), std::numeric_limits<I64>::max());
}
TEST_F(FpySequencerTester, sub_arithmetic_underflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    // lhs negative, rhs positive: lhs - rhs underflows
    tester_push<I64>(std::numeric_limits<I64>::min());
    tester_push<I64>(1);
    ASSERT_EQ(tester_op_sub(), DirectiveError::ARITHMETIC_UNDERFLOW);
}

// --- mul overflow (both positive, both negative) and underflow (mixed signs) ---
TEST_F(FpySequencerTester, mul_overflow_pos_pos) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<I64>(std::numeric_limits<I64>::max());
    tester_push<I64>(2);
    ASSERT_EQ(tester_op_mul(), DirectiveError::ARITHMETIC_OVERFLOW);
}
TEST_F(FpySequencerTester, mul_overflow_neg_neg) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<I64>(std::numeric_limits<I64>::min() / 2 - 1);
    tester_push<I64>(-3);
    ASSERT_EQ(tester_op_mul(), DirectiveError::ARITHMETIC_OVERFLOW);
}
// I64 min has no positive counterpart, so any negation-based guard misses these cases
TEST_F(FpySequencerTester, mul_overflow_min_neg_one) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<I64>(std::numeric_limits<I64>::min());
    tester_push<I64>(-1);
    ASSERT_EQ(tester_op_mul(), DirectiveError::ARITHMETIC_OVERFLOW);
}
TEST_F(FpySequencerTester, mul_overflow_neg_one_min) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<I64>(-1);
    tester_push<I64>(std::numeric_limits<I64>::min());
    ASSERT_EQ(tester_op_mul(), DirectiveError::ARITHMETIC_OVERFLOW);
}
TEST_F(FpySequencerTester, mul_overflow_min_neg_two) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<I64>(std::numeric_limits<I64>::min());
    tester_push<I64>(-2);
    ASSERT_EQ(tester_op_mul(), DirectiveError::ARITHMETIC_OVERFLOW);
}
TEST_F(FpySequencerTester, mul_overflow_neg_two_min) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<I64>(-2);
    tester_push<I64>(std::numeric_limits<I64>::min());
    ASSERT_EQ(tester_op_mul(), DirectiveError::ARITHMETIC_OVERFLOW);
}
TEST_F(FpySequencerTester, mul_overflow_min_min) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<I64>(std::numeric_limits<I64>::min());
    tester_push<I64>(std::numeric_limits<I64>::min());
    ASSERT_EQ(tester_op_mul(), DirectiveError::ARITHMETIC_OVERFLOW);
}
TEST_F(FpySequencerTester, mul_neg_neg_boundary_ok) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    // (-3037000499)^2 = 9223372030926249001, the largest both-negative square within I64 max
    tester_push<I64>(-3037000499LL);
    tester_push<I64>(-3037000499LL);
    ASSERT_EQ(tester_op_mul(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), 9223372030926249001LL);
}
TEST_F(FpySequencerTester, mul_neg_neg_boundary_overflow) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    // (-3037000500)^2 = 9223372037000250000, just above I64 max
    tester_push<I64>(-3037000500LL);
    tester_push<I64>(-3037000500LL);
    ASSERT_EQ(tester_op_mul(), DirectiveError::ARITHMETIC_OVERFLOW);
}
TEST_F(FpySequencerTester, mul_neg_one_neg_one) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<I64>(-1);
    tester_push<I64>(-1);
    ASSERT_EQ(tester_op_mul(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), 1);
}
TEST_F(FpySequencerTester, mul_underflow_neg_pos) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    // lhs negative, rhs positive
    tester_push<I64>(std::numeric_limits<I64>::min());
    tester_push<I64>(2);
    ASSERT_EQ(tester_op_mul(), DirectiveError::ARITHMETIC_UNDERFLOW);
}
TEST_F(FpySequencerTester, mul_underflow_pos_neg) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    // lhs positive, rhs negative
    tester_push<I64>(std::numeric_limits<I64>::max());
    tester_push<I64>(-2);
    ASSERT_EQ(tester_op_mul(), DirectiveError::ARITHMETIC_UNDERFLOW);
}

// ======================================================================
// Domain error tests (division/mod by zero, log of non-positive)
// ======================================================================

TEST_F(FpySequencerTester, udiv_domain_error) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<U64>(42);
    tester_push<U64>(0);
    ASSERT_EQ(tester_op_udiv(), DirectiveError::DOMAIN_ERROR);
}
TEST_F(FpySequencerTester, sdiv_domain_error) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<I64>(42);
    tester_push<I64>(0);
    ASSERT_EQ(tester_op_sdiv(), DirectiveError::DOMAIN_ERROR);
}
TEST_F(FpySequencerTester, umod_domain_error) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<U64>(42);
    tester_push<U64>(0);
    ASSERT_EQ(tester_op_umod(), DirectiveError::DOMAIN_ERROR);
}
TEST_F(FpySequencerTester, smod_domain_error) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<I64>(42);
    tester_push<I64>(0);
    ASSERT_EQ(tester_op_smod(), DirectiveError::DOMAIN_ERROR);
}
TEST_F(FpySequencerTester, smod_int_min_by_minus_one_is_zero) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    // I64 min % -1 is 0, the mathematical remainder (matching wasm i64.rem_s);
    // the C++ expression is UB (SIGFPE on x86) and must be special-cased
    tester_push<I64>(std::numeric_limits<I64>::min());
    tester_push<I64>(-1);
    ASSERT_EQ(tester_op_smod(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), 0);
}
TEST_F(FpySequencerTester, flog_domain_error) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    // log(0) is undefined
    tester_push<F64>(0.0);
    ASSERT_EQ(tester_op_flog(), DirectiveError::DOMAIN_ERROR);
    // log(negative) is undefined
    tester_push<F64>(-1.0);
    ASSERT_EQ(tester_op_flog(), DirectiveError::DOMAIN_ERROR);
}
TEST_F(FpySequencerTester, fmod_zero_divisor_yields_nan) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    // A zero divisor is not an error for floats; the result is NaN, matching Rust and C#.
    tester_push<F64>(1.0);
    tester_push<F64>(0.0);
    ASSERT_EQ(tester_op_fmod(), DirectiveError::NO_ERROR);
    ASSERT_TRUE(std::isnan(tester_pop<F64>()));
}

// ======================================================================
// smod Python-adjustment special case
// When the remainder and divisor have differing signs, the result is
// adjusted by adding the divisor (to match Python's % semantics).
// ======================================================================

TEST_F(FpySequencerTester, smod_python_adjustment_pos_remainder_neg_divisor) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    // C++: 7 % -3 = 1 (positive remainder, negative divisor)
    // Python: 7 % -3 = -2 (adjusted: 1 + (-3) = -2)
    tester_push<I64>(7);
    tester_push<I64>(-3);
    ASSERT_EQ(tester_op_smod(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), -2);
}
TEST_F(FpySequencerTester, smod_python_adjustment_neg_remainder_pos_divisor) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    // C++: -7 % 3 = -1 (negative remainder, positive divisor)
    // Python: -7 % 3 = 2 (adjusted: -1 + 3 = 2)
    tester_push<I64>(-7);
    tester_push<I64>(3);
    ASSERT_EQ(tester_op_smod(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), 2);
}

// ======================================================================
// fmod Python-adjustment special case (same floored-modulo semantics as smod)
// ======================================================================

TEST_F(FpySequencerTester, fmod_python_adjustment_pos_remainder_neg_divisor) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    // frem: fmod(7.5, -2.5) = 0.0... take a case with a nonzero remainder.
    // frem: fmod(7.0, -3.0) = 1.0 (positive remainder, negative divisor)
    // Python: 7.0 % -3.0 = -2.0 (adjusted: 1.0 + (-3.0) = -2.0)
    tester_push<F64>(7.0);
    tester_push<F64>(-3.0);
    ASSERT_EQ(tester_op_fmod(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<F64>(), -2.0);
}
TEST_F(FpySequencerTester, fmod_python_adjustment_neg_remainder_pos_divisor) {
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-021");
    // frem: fmod(-7.0, 3.0) = -1.0 (negative remainder, positive divisor)
    // Python: -7.0 % 3.0 = 2.0 (adjusted: -1.0 + 3.0 = 2.0)
    tester_push<F64>(-7.0);
    tester_push<F64>(3.0);
    ASSERT_EQ(tester_op_fmod(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<F64>(), 2.0);
}

TEST_F(FpySequencerTester, exit) {
    REQUIREMENT("FPY-SEQ-016");
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_ExitDirective directive;
    DirectiveError err = DirectiveError::NO_ERROR;
    tester_get_m_sequenceObj_ptr()->get_header().set_statementCount(123);
    tester_push<I32>(0);
    Signal result = tester_exit_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_sequenceObj_ptr()->get_header().get_statementCount(), 123);

    tester_push<I32>(123);
    result = tester_exit_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::EXIT_WITH_ERROR);
    ASSERT_EVENTS_SequenceExitedWithError_SIZE(1);
    ASSERT_EVENTS_SequenceExitedWithError(0, tester_get_m_sequenceFilePath().toChar(), 123);

    // the exit code is a signed I32; a negative code is an error too
    tester_push<I32>(-5);
    result = tester_exit_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::EXIT_WITH_ERROR);
    ASSERT_EVENTS_SequenceExitedWithError_SIZE(2);
    ASSERT_EVENTS_SequenceExitedWithError(1, tester_get_m_sequenceFilePath().toChar(), -5);
}

TEST_F(FpySequencerTester, discard) {
    REQUIREMENT("FPY-SEQ-006");
    REQUIREMENT("FPY-SEQ-021");
    // Test discarding 4 bytes
    tester_push<U32>(0x12345678);
    FpySequencer_DiscardDirective directive(4);
    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_discard_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 0);

    // Test error case - try to discard more bytes than available
    tester_push<U8>(0x12);
    directive.set_size(2);
    result = tester_discard_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_UNDERFLOW);
}

TEST_F(FpySequencerTester, stackCmd) {
    REQUIREMENT("FPY-SEQ-010");
    REQUIREMENT("FPY-SEQ-013");
    REQUIREMENT("FPY-SEQ-021");
    // Test valid command
    tester_push<U32>(0x12345678);    // Args
    tester_push<FwOpcodeType>(123);  // Opcode

    FpySequencer_StackCmdDirective directive(4);  // 4 bytes of args
    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_stackCmd_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_keepWaiting);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_from_cmdOut_SIZE(1);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 0);

    // Test error case - not enough bytes on stack
    tester_push<U8>(0x12);
    result = tester_stackCmd_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_UNDERFLOW);

    // Test overflow protection: argsSize near max U32
    // If we use naive check (stack.size < argsSize + sizeof(FwOpcodeType)),
    // argsSize = 0xFFFFFFFC would cause addition with 4 to overflow to 0,
    // making the check (0 < 0) pass incorrectly.
    directive = FpySequencer_StackCmdDirective(static_cast<Fpy::StackSizeType>(0xFFFFFFFC));
    tester_get_m_runtime_ptr()->stack.size = 0;
    result = tester_stackCmd_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_UNDERFLOW);
}

TEST_F(FpySequencerTester, stackCmdPushOverflow) {
    REQUIREMENT("FPY-SEQ-010");
    REQUIREMENT("FPY-SEQ-013");
    REQUIREMENT("FPY-SEQ-021");
    // Post-pop overflow check in stackCmd_directiveHandler: after the opcode and args are
    // popped there must be room to push the cmd response code when the command completes.
    // Old form: (Fpy::MAX_STACK_SIZE - sizeof(Fw::CmdResponse::SerialType) < stack.size)
    // New form: (sizeof(Fw::CmdResponse::SerialType) > Fpy::MAX_STACK_SIZE - stack.size)
    // With the default types (FwOpcodeType is U32, CmdResponse is U8) popping the opcode frees
    // more room than the response needs, so this check cannot fire and both forms agree on
    // every reachable stack size. The fullest reachable state is a stack that is completely
    // full before the pop: this pins that the handler still dispatches there, and spells out
    // the outcome for a configuration whose response type is wider than its opcode type.
    FpySequencer_StackCmdDirective directive(0);  // argsSize = 0
    DirectiveError err = DirectiveError::NO_ERROR;
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE - sizeof(FwOpcodeType);
    tester_push<FwOpcodeType>(42);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, Fpy::MAX_STACK_SIZE);
    Signal result = tester_stackCmd_directiveHandler(directive, err);
    if (sizeof(Fw::CmdResponse::SerialType) <= sizeof(FwOpcodeType)) {
        ASSERT_EQ(err, DirectiveError::NO_ERROR);
        ASSERT_EQ(result, Signal::stmtResponse_keepWaiting);
        ASSERT_from_cmdOut_SIZE(1);
        ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, Fpy::MAX_STACK_SIZE - sizeof(FwOpcodeType));
    } else {
        ASSERT_EQ(result, Signal::stmtResponse_failure);
        ASSERT_EQ(err, DirectiveError::STACK_OVERFLOW);
        ASSERT_from_cmdOut_SIZE(0);
    }
}

TEST_F(FpySequencerTester, memCmp) {
    REQUIREMENT("FPY-SEQ-021");
    // Test equal memory blocks
    tester_push<U32>(0x12345678);
    tester_push<U32>(0x12345678);

    FpySequencer_MemCmpDirective directive(4);
    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_memCmp_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<U8>(), FW_SERIALIZE_TRUE_VALUE);  // Should be true

    // Test unequal memory blocks
    tester_push<U32>(0x12345678);
    tester_push<U32>(0x87654321);
    result = tester_memCmp_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<U8>(), FW_SERIALIZE_FALSE_VALUE);  // Should be false

    // test not enough bytes on stack
    tester_push<U32>(0x12345678);
    tester_push<U8>(0x11);
    directive.set_size(3);
    result = tester_memCmp_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_UNDERFLOW);

    // Test overflow protection: size * 2 would overflow U32
    // With size = 0x80000001, size * 2 = 0x100000002 which truncates to 0x2 in U32
    // This would make the check (stack.size < 2) pass when it shouldn't
    directive.set_size(static_cast<Fpy::StackSizeType>(0x80000001));
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE;
    result = tester_memCmp_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_UNDERFLOW);

    // Zero-size MEMCMP pops 0 bytes and pushes 1 byte;
    // at MAX_STACK_SIZE it must report STACK_OVERFLOW instead of asserting
    err = DirectiveError::NO_ERROR;
    directive.set_size(0);
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE;
    result = tester_memCmp_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_OVERFLOW);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, Fpy::MAX_STACK_SIZE);

    // At MAX_STACK_SIZE - 1, zero-size MEMCMP fits exactly and pushes FW_SERIALIZE_TRUE_VALUE
    err = DirectiveError::NO_ERROR;
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE - 1;
    result = tester_memCmp_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, Fpy::MAX_STACK_SIZE);
    ASSERT_EQ(tester_pop<U8>(), FW_SERIALIZE_TRUE_VALUE);
}

TEST_F(FpySequencerTester, pushTime) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_PushTimeDirective directive;
    DirectiveError err = DirectiveError::NO_ERROR;
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, 0, 100, 100);
    setTestTime(testTime);
    tester_get_m_runtime_ptr()->stack.size = 0;
    Signal result = tester_pushTime_directiveHandler(directive, err);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, Fw::Time::SERIALIZED_SIZE);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);

    // make sure deser'd time is same as input time
    Fw::Time deserTime;
    Fw::ExternalSerializeBuffer esb(tester_get_m_runtime_ptr()->stack.bytes, Fw::Time::SERIALIZED_SIZE);
    esb.setBuffLen(Fw::Time::SERIALIZED_SIZE);
    ASSERT_EQ(esb.deserializeTo(deserTime), Fw::SerializeStatus::FW_SERIALIZE_OK);
    ASSERT_EQ(deserTime, testTime);
    clearHistory();

    // check almost overflow
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE - Fw::Time::SERIALIZED_SIZE;
    result = tester_pushTime_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, Fpy::MAX_STACK_SIZE);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);

    // check overflow
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE - Fw::Time::SERIALIZED_SIZE + 1;
    result = tester_pushTime_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_OVERFLOW);
}

TEST_F(FpySequencerTester, pushRand) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_PushRandDirective directive;
    DirectiveError err = DirectiveError::NO_ERROR;
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, 7, 123, 456);
    setTestTime(testTime);
    std::mt19937 expectedRng;
    std::seed_seq seedSeq{static_cast<U32>(testTime.getTimeBase()), static_cast<U32>(testTime.getContext()),
                          testTime.getSeconds(), testTime.getUSeconds()};
    expectedRng.seed(seedSeq);

    tester_get_m_runtime_ptr()->stack.size = 0;
    Signal result = tester_pushRand_directiveHandler(directive, err);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, sizeof(U32));
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<U32>(), expectedRng());

    // make sure subsequent calls advance the existing RNG instead of reseeding on new time
    setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 99, 999, 999));
    result = tester_pushRand_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<U32>(), expectedRng());

    // check almost overflow
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE - sizeof(U32);
    result = tester_pushRand_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, Fpy::MAX_STACK_SIZE);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);

    // check overflow
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE;
    result = tester_pushRand_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_OVERFLOW);
}

TEST_F(FpySequencerTester, setSeed) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_SetSeedDirective directive;
    DirectiveError err = DirectiveError::NO_ERROR;
    const U32 testSeed = 123456789U;
    std::mt19937 expectedRng;
    expectedRng.seed(testSeed);

    tester_push<U32>(testSeed);
    Signal result = tester_setSeed_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 0);

    // make sure the explicit seed overrides time-based initialization
    setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 77, 888, 999));
    result = tester_pushRand_directiveHandler(FpySequencer_PushRandDirective(), err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<U32>(), expectedRng());

    // underflow
    result = tester_setSeed_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_UNDERFLOW);
}

TEST_F(FpySequencerTester, getField) {
    REQUIREMENT("FPY-SEQ-019");
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_GetFieldDirective directive(4, 2);  // parent size 3, member size 2
    tester_push<U8>(123);
    tester_push<U8>(45);
    tester_push<U8>(67);
    tester_push<U8>(99);
    tester_push<Fpy::StackSizeType>(1);
    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_getField_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 2);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], 45);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[1], 67);

    // Test parent out of bounds
    tester_get_m_runtime_ptr()->stack.size = 0;
    tester_push<U64>(0);
    tester_push<Fpy::StackSizeType>(0);
    directive = FpySequencer_GetFieldDirective(20, 1);
    result = tester_getField_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_UNDERFLOW);

    // Test member out of bounds
    tester_get_m_runtime_ptr()->stack.size = 0;
    tester_push<U64>(0);
    tester_push<Fpy::StackSizeType>(0);
    directive = FpySequencer_GetFieldDirective(1, 6);
    result = tester_getField_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_ACCESS_OUT_OF_BOUNDS);

    // test not enough bytes
    tester_get_m_runtime_ptr()->stack.size = 0;
    directive = FpySequencer_GetFieldDirective(0, 0);
    result = tester_getField_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_UNDERFLOW);

    // Test overflow protection: offset + memberSize > parentSize
    directive = FpySequencer_GetFieldDirective(100, 50);  // parentSize=100, memberSize=50
    tester_get_m_runtime_ptr()->stack.size = 0;
    for (int i = 0; i < 100; i++) {
        tester_push<U8>(static_cast<U8>(i));
    }
    tester_push<Fpy::StackSizeType>(60);  // 60 + 50 = 110 > 100
    result = tester_getField_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_ACCESS_OUT_OF_BOUNDS);

    // Test U32 overflow protection: offset + memberSize could overflow
    // With offset = 0xFFFFFFFF and memberSize = 10, offset + memberSize would wrap to 9
    // making the check (9 > parentSize) potentially pass incorrectly
    directive = FpySequencer_GetFieldDirective(100, 10);  // parentSize=100, memberSize=10
    tester_get_m_runtime_ptr()->stack.size = 0;
    for (int i = 0; i < 100; i++) {
        tester_push<U8>(static_cast<U8>(i));
    }
    tester_push<Fpy::StackSizeType>(0xFFFFFFFF);  // offset that would overflow with memberSize
    result = tester_getField_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_ACCESS_OUT_OF_BOUNDS);

    // Test insufficient stack after popping offset
    directive = FpySequencer_GetFieldDirective(100, 10);  // parentSize=100, memberSize=10
    tester_get_m_runtime_ptr()->stack.size = 0;
    tester_push<Fpy::StackSizeType>(0);  // Only 4 bytes, not enough for parentSize=100
    result = tester_getField_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_UNDERFLOW);
}

TEST_F(FpySequencerTester, storeRel) {
    REQUIREMENT("FPY-SEQ-009");
    REQUIREMENT("FPY-SEQ-021");
    // Test storing 2 bytes at offset 4 from stack_frame_start
    FpySequencer_StoreRelDirective directive(2);  // size = 2
    tester_get_m_runtime_ptr()->stack.size = 10;
    tester_get_m_runtime_ptr()->stack.currentFrameStart = 0;  // frame starts at 0
    tester_push<U8>(123);                                     // value byte 1
    tester_push<U8>(100);                                     // value byte 2
    tester_push<Fpy::SignedStackSizeType>(4);                 // lvar_offset = 4 (signed)
    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_storeRel_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 10);  // size after pop of offset and value
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[4], 123);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[5], 100);

    // Test with negative offset (accessing function arguments)
    tester_get_m_runtime_ptr()->stack.size = 10;
    tester_get_m_runtime_ptr()->stack.currentFrameStart = 4;  // frame starts at 4
    tester_push<U8>(55);                                      // value byte 1
    tester_push<U8>(66);                                      // value byte 2
    tester_push<Fpy::SignedStackSizeType>(-4);                // lvar_offset = -4 (negative, points to bytes 0-1)
    err = DirectiveError::NO_ERROR;
    result = tester_storeRel_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], 55);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[1], 66);

    // Test out of bounds storage (address too high)
    tester_get_m_runtime_ptr()->stack.size = 0;
    tester_get_m_runtime_ptr()->stack.currentFrameStart = 0;
    tester_push<U8>(123);
    tester_push<U8>(100);
    tester_push<Fpy::SignedStackSizeType>(100);  // offset too high
    directive.set_size(2);
    result = tester_storeRel_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_ACCESS_OUT_OF_BOUNDS);

    // Test negative offset going below zero
    tester_get_m_runtime_ptr()->stack.size = 0;
    tester_get_m_runtime_ptr()->stack.currentFrameStart = 2;  // frame at 2
    tester_push<U8>(123);
    tester_push<U8>(100);
    tester_push<Fpy::SignedStackSizeType>(-10);  // offset would result in negative address
    directive.set_size(2);
    result = tester_storeRel_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_ACCESS_OUT_OF_BOUNDS);

    // Test stack underflow (not enough bytes for value and offset)
    tester_get_m_runtime_ptr()->stack.size = 0;
    tester_get_m_runtime_ptr()->stack.currentFrameStart = 0;
    directive.set_size(100);  // request more bytes than available
    result = tester_storeRel_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_UNDERFLOW);

    // Test overflow protection: size near max
    directive.set_size(Fpy::MAX_STACK_SIZE);
    tester_get_m_runtime_ptr()->stack.size = 10;
    tester_get_m_runtime_ptr()->stack.currentFrameStart = 0;
    result = tester_storeRel_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_UNDERFLOW);
}

TEST_F(FpySequencerTester, peek) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_PeekDirective directive(0);
    // start by testing without pushing args to stack
    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_peek_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_UNDERFLOW);
    // okay now try duplicating two bytes on the top of the stack
    tester_push<U8>(12);
    tester_push<U8>(34);
    // push size
    tester_push<Fpy::StackSizeType>(2);
    // push offset
    tester_push<Fpy::StackSizeType>(0);
    err = DirectiveError::NO_ERROR;
    result = tester_peek_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);

    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 4);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], 12);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[1], 34);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[2], 12);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[3], 34);

    // okay now try duplicating two bytes at the bottom of the stack
    tester_get_m_runtime_ptr()->stack.size = 0;
    tester_push<U8>(12);
    tester_push<U8>(34);
    tester_push<U8>(0);
    tester_push<U8>(0);
    // push size
    tester_push<Fpy::StackSizeType>(2);
    // push offset
    tester_push<Fpy::StackSizeType>(2);
    err = DirectiveError::NO_ERROR;
    result = tester_peek_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);

    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 6);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], 12);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[1], 34);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[2], 0);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[3], 0);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[4], 12);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[5], 34);

    // test offset > stack size
    tester_get_m_runtime_ptr()->stack.size = 10;
    // push size
    tester_push<Fpy::StackSizeType>(0);
    // push offset
    tester_push<Fpy::StackSizeType>(11);
    err = DirectiveError::NO_ERROR;
    result = tester_peek_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_ACCESS_OUT_OF_BOUNDS);

    // test offset == stack size and byte count == 0
    tester_get_m_runtime_ptr()->stack.size = 10;
    // push size
    tester_push<Fpy::StackSizeType>(0);
    // push offset
    tester_push<Fpy::StackSizeType>(10);
    err = DirectiveError::NO_ERROR;
    result = tester_peek_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 10);

    // Test stack overflow
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE - 1 - sizeof(Fpy::StackSizeType) * 2;
    // push size
    tester_push<Fpy::StackSizeType>(2 + sizeof(Fpy::StackSizeType) * 2);
    // push offset
    tester_push<Fpy::StackSizeType>(0);
    result = tester_peek_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_OVERFLOW);

    // Test stack underflow
    // push size
    tester_push<Fpy::StackSizeType>(2);
    // push offset
    tester_push<Fpy::StackSizeType>(0);
    tester_get_m_runtime_ptr()->stack.size = 0;
    result = tester_peek_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_UNDERFLOW);

    // Test overflow protection: byteCount exceeds available stack space
    tester_get_m_runtime_ptr()->stack.size = 100;
    tester_push<Fpy::StackSizeType>(Fpy::MAX_STACK_SIZE);  // byteCount - way too large
    tester_push<Fpy::StackSizeType>(100);                  // offset = stack.size after pops (allowed)
    result = tester_peek_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_OVERFLOW);
}

TEST_F(FpySequencerTester, call) {
    REQUIREMENT("FPY-SEQ-005");
    REQUIREMENT("FPY-SEQ-021");
    // Set up a basic call scenario
    FpySequencer_CallDirective directive(0);  // empty U8 placeholder, target is popped from stack
    tester_get_m_runtime_ptr()->stack.size = 0;
    tester_get_m_runtime_ptr()->stack.currentFrameStart = 4;  // existing frame at offset 4

    // Set up a sequence with 20 statements for bounds checking
    tester_get_m_sequenceObj_ptr()->get_header().set_statementCount(20);

    // Set current statement index
    tester_get_m_runtime_ptr()->nextStatementIndex = 5;

    // Push target address (U32) - call to statement 10
    tester_push<U32>(10);

    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_call_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);

    // Check that return address (5) and old frame pointer (4) were pushed
    // Stack should now have: [old_frame_ptr(4 bytes), return_addr(4 bytes)]
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 8);

    // Check nextStatementIndex was set to target
    ASSERT_EQ(tester_get_m_runtime_ptr()->nextStatementIndex, 10);

    // Check new frame start is at old stack size (0 + 8 = 8)
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.currentFrameStart, 8);

    // Test stack underflow (no target address)
    tester_get_m_runtime_ptr()->stack.size = 0;
    err = DirectiveError::NO_ERROR;
    result = tester_call_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_UNDERFLOW);

    // Test target out of bounds
    tester_get_m_runtime_ptr()->stack.size = 0;
    tester_get_m_sequenceObj_ptr()->get_header().set_statementCount(5);
    tester_push<U32>(10);  // target 10 is out of bounds for 5 statements
    result = tester_call_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STMT_OUT_OF_BOUNDS);

    // Test overflow protection: stack near max when pushing frame ptr + return addr
    tester_get_m_sequenceObj_ptr()->get_header().set_statementCount(100);
    tester_get_m_runtime_ptr()->stack.size = 0;
    tester_push<U32>(10);                                          // target address at position 0-3
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE;  // artificially set to max
    tester_get_m_runtime_ptr()->stack.currentFrameStart = 0;
    result = tester_call_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_OVERFLOW);
}

TEST_F(FpySequencerTester, returnDirective) {
    REQUIREMENT("FPY-SEQ-005");
    REQUIREMENT("FPY-SEQ-021");
    // Set up a return scenario
    FpySequencer_ReturnDirective directive(4, 8);  // return_val_size = 4, call_args_size = 8

    // Set up a sequence with enough statements for return address
    tester_get_m_sequenceObj_ptr()->get_header().set_statementCount(20);

    // Initialize stack with:
    // [args (8 bytes)] [return_addr (4 bytes)] [old_frame_ptr (4 bytes)] [locals...] [return_val (4 bytes)]
    // Note: CALL pushes return address first, then frame pointer
    tester_get_m_runtime_ptr()->stack.size = 0;

    // Push 8 bytes of args
    tester_push<U64>(0x1122334455667788);

    // Push return address (statement 15) - pushed first by CALL
    tester_push<U32>(15);

    // Push old frame pointer (offset 2) - pushed second by CALL
    tester_push<U32>(2);

    // Stack frame starts here (after saved frame ptr)
    tester_get_m_runtime_ptr()->stack.currentFrameStart = 16;  // 8 + 4 + 4 = 16

    // Push some locals (let's say 4 bytes)
    tester_push<U32>(0xDEADBEEF);

    // Push return value (4 bytes) - this is the value we want to keep
    tester_push<U32>(0x12345678);

    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_return_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);

    // After return:
    // - Stack should have just the return value (4 bytes)
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 4);

    // Check return value bytes are at the bottom (stack stores big-endian)
    // 0x12345678 stored big-endian is: 0x12, 0x34, 0x56, 0x78
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[0], 0x12);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[1], 0x34);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[2], 0x56);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[3], 0x78);

    // Check frame pointer was restored
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.currentFrameStart, 2);

    // Check next statement index was set to return address
    ASSERT_EQ(tester_get_m_runtime_ptr()->nextStatementIndex, 15);

    // Test that return fails gracefully if return address is invalid (out of bounds)
    directive = FpySequencer_ReturnDirective(0, 0);  // return_val_size = 0, call_args_size = 0

    // Set up a sequence with only 10 statements
    tester_get_m_sequenceObj_ptr()->get_header().set_statementCount(10);

    tester_get_m_runtime_ptr()->stack.size = 0;

    // Push an invalid return address (statement 100, but only 10 statements exist)
    tester_push<U32>(100);

    // Push old frame pointer
    tester_push<U32>(0);

    // Stack frame starts here
    tester_get_m_runtime_ptr()->stack.currentFrameStart = 8;

    err = DirectiveError::NO_ERROR;
    result = tester_return_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STMT_OUT_OF_BOUNDS);

    // Test that return fails gracefully if saved frame pointer is invalid
    directive = FpySequencer_ReturnDirective(0, 0);  // return_val_size = 0, call_args_size = 0

    // Set up a sequence with enough statements
    tester_get_m_sequenceObj_ptr()->get_header().set_statementCount(100);

    tester_get_m_runtime_ptr()->stack.size = 0;

    // Push a valid return address
    tester_push<U32>(5);

    // Push an invalid saved frame pointer (points beyond where stack will be after popping)
    // After popping return addr and frame ptr, stack size will be 0
    // So a saved frame ptr of 100 is invalid
    tester_push<U32>(100);

    // Stack frame starts here
    tester_get_m_runtime_ptr()->stack.currentFrameStart = 8;

    err = DirectiveError::NO_ERROR;
    result = tester_return_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::FRAME_START_OUT_OF_BOUNDS);

    // Test that return fails gracefully if currentFrameStart is invalid (beyond stack size)
    directive = FpySequencer_ReturnDirective(0, 0);  // return_val_size = 0, call_args_size = 0

    tester_get_m_runtime_ptr()->stack.size = 8;

    // Push return address and frame pointer
    tester_push<U32>(5);
    tester_push<U32>(0);

    // Set currentFrameStart beyond current stack size (invalid)
    tester_get_m_runtime_ptr()->stack.currentFrameStart = 100;

    err = DirectiveError::NO_ERROR;
    result = tester_return_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::FRAME_START_OUT_OF_BOUNDS);

    // Test overflow protection: returnValSize > MAX_STACK_SIZE
    Fpy::StackSizeType oversizedReturnVal = Fpy::MAX_STACK_SIZE + 1;
    directive = FpySequencer_ReturnDirective(oversizedReturnVal, 0);
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE;
    tester_get_m_runtime_ptr()->stack.currentFrameStart = 0;
    result = tester_return_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_UNDERFLOW);

    // Test overflow protection: discarding more args than available
    tester_get_m_sequenceObj_ptr()->get_header().set_statementCount(100);
    tester_get_m_runtime_ptr()->stack.size = 0;
    for (int i = 0; i < 20; i++) {
        tester_push<U8>(static_cast<U8>(i));
    }
    tester_push<U32>(5);                 // return address
    tester_push<Fpy::StackSizeType>(0);  // saved frame pointer
    tester_get_m_runtime_ptr()->stack.currentFrameStart = tester_get_m_runtime_ptr()->stack.size;
    for (int i = 0; i < 10; i++) {
        tester_push<U8>(static_cast<U8>(i));
    }
    directive = FpySequencer_ReturnDirective(10, 50);  // try to discard 50 args but only 20 available
    result = tester_return_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_UNDERFLOW);
}

TEST_F(FpySequencerTester, loadAbs) {
    REQUIREMENT("FPY-SEQ-009");
    REQUIREMENT("FPY-SEQ-021");
    // Set up a load abs scenario
    FpySequencer_LoadAbsDirective directive(4, 2);  // globalOffset = 4, size = 2

    tester_get_m_runtime_ptr()->stack.size = 10;
    // Put some values in the stack at offset 4
    tester_get_m_runtime_ptr()->stack.bytes[4] = 0xAB;
    tester_get_m_runtime_ptr()->stack.bytes[5] = 0xCD;

    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_loadAbs_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);

    // Check bytes were pushed
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 12);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[10], 0xAB);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[11], 0xCD);

    // Test out of bounds (offset beyond stack)
    tester_get_m_runtime_ptr()->stack.size = 3;
    directive = FpySequencer_LoadAbsDirective(4, 2);  // offset 4 is beyond size 3
    result = tester_loadAbs_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_ACCESS_OUT_OF_BOUNDS);

    // Test stack overflow
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE - 1;
    directive = FpySequencer_LoadAbsDirective(0, 2);  // would overflow
    result = tester_loadAbs_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_OVERFLOW);

    // Test overflow protection: globalOffset + size overflow
    directive = FpySequencer_LoadAbsDirective(Fpy::MAX_STACK_SIZE, 100);  // offset near max
    tester_get_m_runtime_ptr()->stack.size = 1000;
    result = tester_loadAbs_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_ACCESS_OUT_OF_BOUNDS);
}

TEST_F(FpySequencerTester, storeAbs) {
    REQUIREMENT("FPY-SEQ-009");
    REQUIREMENT("FPY-SEQ-021");
    // Set up a store abs scenario
    FpySequencer_StoreAbsDirective directive(2);  // size = 2

    tester_get_m_runtime_ptr()->stack.size = 10;

    // Push value to store
    tester_push<U8>(0xEE);
    tester_push<U8>(0xFF);

    // Push global offset
    tester_push<Fpy::StackSizeType>(4);

    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_storeAbs_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);

    // Check bytes were stored at offset 4
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[4], 0xEE);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[5], 0xFF);

    // Stack size should be back to what it was before pushes
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 10);

    // Test out of bounds (offset too high)
    tester_get_m_runtime_ptr()->stack.size = 0;
    tester_push<U8>(0x11);
    tester_push<U8>(0x22);
    tester_push<Fpy::StackSizeType>(100);  // offset way too high
    result = tester_storeAbs_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_ACCESS_OUT_OF_BOUNDS);

    // Test stack underflow (not enough bytes)
    tester_get_m_runtime_ptr()->stack.size = 0;
    directive.set_size(10);
    result = tester_storeAbs_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_UNDERFLOW);

    // Test overflow protection: size near max
    directive.set_size(Fpy::MAX_STACK_SIZE);
    tester_get_m_runtime_ptr()->stack.size = 10;
    result = tester_storeAbs_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_UNDERFLOW);
}

TEST_F(FpySequencerTester, storeAbsConstOffset) {
    REQUIREMENT("FPY-SEQ-009");
    REQUIREMENT("FPY-SEQ-021");
    // Set up a store abs const offset scenario
    FpySequencer_StoreAbsConstOffsetDirective directive(4, 2);  // globalOffset = 4, size = 2

    tester_get_m_runtime_ptr()->stack.size = 10;

    // Push value to store
    tester_push<U8>(0xAA);
    tester_push<U8>(0xBB);

    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_storeAbsConstOffset_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);

    // Check bytes were stored at offset 4
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[4], 0xAA);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[5], 0xBB);

    // Stack size should be back to what it was before push
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 10);

    // Test out of bounds (offset + size > stack size after pop)
    tester_get_m_runtime_ptr()->stack.size = 0;
    tester_push<U8>(0x11);
    tester_push<U8>(0x22);
    directive = FpySequencer_StoreAbsConstOffsetDirective(100, 2);  // offset too high
    result = tester_storeAbsConstOffset_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_ACCESS_OUT_OF_BOUNDS);

    // Test stack underflow
    tester_get_m_runtime_ptr()->stack.size = 0;
    directive = FpySequencer_StoreAbsConstOffsetDirective(0, 10);
    result = tester_storeAbsConstOffset_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_UNDERFLOW);

    // Test overflow protection: globalOffset near max
    directive = FpySequencer_StoreAbsConstOffsetDirective(Fpy::MAX_STACK_SIZE, 100);
    tester_get_m_runtime_ptr()->stack.size = 100;
    result = tester_storeAbsConstOffset_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_ACCESS_OUT_OF_BOUNDS);
}

TEST_F(FpySequencerTester, checkShouldWakeMismatchBase) {
    REQUIREMENT("FPY-SEQ-007");
    REQUIREMENT("FPY-SEQ-021");
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, 0, 100, 100);
    setTestTime(testTime);
    tester_get_m_runtime_ptr()->wakeupTime = Fw::Time(TimeBase::TB_DONT_CARE, 0, 100, 100);
    Signal result = tester_checkShouldWake();
    ASSERT_EQ(result, Signal::result_timeOpFailed);
}

TEST_F(FpySequencerTester, checkShouldWakeMismatchContext) {
    REQUIREMENT("FPY-SEQ-007");
    REQUIREMENT("FPY-SEQ-021");
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, 0, 100, 100);
    setTestTime(testTime);
    tester_get_m_runtime_ptr()->wakeupTime = Fw::Time(TimeBase::TB_WORKSTATION_TIME, 10, 100, 100);
    Signal result = tester_checkShouldWake();
    ASSERT_EQ(result, Signal::result_checkShouldWake_wakeup);
}

TEST_F(FpySequencerTester, checkShouldWake) {
    REQUIREMENT("FPY-SEQ-007");
    REQUIREMENT("FPY-SEQ-021");
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, 0, 100, 100);
    setTestTime(testTime);

    // wake up at 200, currently 100
    tester_get_m_runtime_ptr()->wakeupTime = Fw::Time(TimeBase::TB_WORKSTATION_TIME, 0, 200, 100);
    Signal result = tester_checkShouldWake();
    ASSERT_EQ(result, Signal::result_checkShouldWake_keepSleeping);

    // wake up at 50, currently 100
    tester_get_m_runtime_ptr()->wakeupTime = Fw::Time(TimeBase::TB_WORKSTATION_TIME, 0, 50, 100);
    result = tester_checkShouldWake();
    ASSERT_EQ(result, Signal::result_checkShouldWake_wakeup);
}

TEST_F(FpySequencerTester, checkStatementTimeout) {
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, 0, 300, 100);
    setTestTime(testTime);

    // no timeout
    F32 timeout = 0;
    paramSet_STATEMENT_TIMEOUT_SECS(timeout, Fw::ParamValid::VALID);
    paramSend_STATEMENT_TIMEOUT_SECS(0, 0);
    Signal result = tester_checkStatementTimeout();
    ASSERT_EQ(result, Signal::result_checkStatementTimeout_noTimeout);

    timeout = 10;
    paramSet_STATEMENT_TIMEOUT_SECS(timeout, Fw::ParamValid::VALID);
    paramSend_STATEMENT_TIMEOUT_SECS(0, 0);

    // dispatched at 200, currently 300 (should time out)
    tester_get_m_runtime_ptr()->currentStatementDispatchTime = Fw::Time(TimeBase::TB_WORKSTATION_TIME, 0, 200, 100);
    result = tester_checkStatementTimeout();
    ASSERT_EQ(result, Signal::result_checkStatementTimeout_statementTimeout);

    // dispatched at 295, currently 300 (should not time out)
    tester_get_m_runtime_ptr()->currentStatementDispatchTime = Fw::Time(TimeBase::TB_WORKSTATION_TIME, 0, 295, 100);
    result = tester_checkStatementTimeout();
    ASSERT_EQ(result, Signal::result_checkStatementTimeout_noTimeout);

    // dispatched at 290, currently 300 (should time out)
    tester_get_m_runtime_ptr()->currentStatementDispatchTime = Fw::Time(TimeBase::TB_WORKSTATION_TIME, 0, 290, 100);
    result = tester_checkStatementTimeout();
    ASSERT_EQ(result, Signal::result_checkStatementTimeout_statementTimeout);
}

TEST_F(FpySequencerTester, checkStatementTimeoutU32OverflowMissed) {
    // Without widening getSeconds() to U64 before * 1000000, the product wraps every
    // 2^32 us (~4294.97 s). A statement dispatched at t=0 and checked at t=4300 s then
    // appears to have elapsed only ~5.03 s, so a 10 s timeout is missed (issue #5424).
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, 0, 4300, 0);
    setTestTime(testTime);

    F32 timeout = 10;
    paramSet_STATEMENT_TIMEOUT_SECS(timeout, Fw::ParamValid::VALID);
    paramSend_STATEMENT_TIMEOUT_SECS(0, 0);

    tester_get_m_runtime_ptr()->currentStatementDispatchTime = Fw::Time(TimeBase::TB_WORKSTATION_TIME, 0, 0, 0);
    Signal result = tester_checkStatementTimeout();
    ASSERT_EQ(result, Signal::result_checkStatementTimeout_statementTimeout);
}

TEST_F(FpySequencerTester, checkStatementTimeoutU32OverflowSpurious) {
    // Crossing the 2^32-us product boundary (4294 s → 4295 s) makes the wrapped current
    // value smaller than dispatch; U64 subtraction underflows to a huge elapsed time and
    // spuriously times out a 1 s wait under a 10 s timeout (issue #5424).
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, 0, 4295, 0);
    setTestTime(testTime);

    F32 timeout = 10;
    paramSet_STATEMENT_TIMEOUT_SECS(timeout, Fw::ParamValid::VALID);
    paramSend_STATEMENT_TIMEOUT_SECS(0, 0);

    tester_get_m_runtime_ptr()->currentStatementDispatchTime = Fw::Time(TimeBase::TB_WORKSTATION_TIME, 0, 4294, 0);
    Signal result = tester_checkStatementTimeout();
    ASSERT_EQ(result, Signal::result_checkStatementTimeout_noTimeout);
}

TEST_F(FpySequencerTester, checkStatementTimeoutDirectiveEvent) {
    setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 0, 300, 0));
    F32 timeout = 10;
    paramSet_STATEMENT_TIMEOUT_SECS(timeout, Fw::ParamValid::VALID);
    paramSend_STATEMENT_TIMEOUT_SECS(0, 0);
    this->clearHistory();

    tester_set_m_sequenceFilePath("test.bin");
    tester_get_m_runtime_ptr()->currentStatementOpcode = Fpy::DirectiveId::WAIT_REL;
    tester_get_m_runtime_ptr()->nextStatementIndex = 3;
    tester_get_m_runtime_ptr()->currentStatementDispatchTime = Fw::Time(TimeBase::TB_WORKSTATION_TIME, 0, 0, 0);
    ASSERT_EQ(tester_checkStatementTimeout(), Signal::result_checkStatementTimeout_statementTimeout);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_DirectiveTimedOut_SIZE(1);
    ASSERT_EVENTS_DirectiveTimedOut(0, Fpy::DirectiveId::WAIT_REL, 2, "test.bin");
}

TEST_F(FpySequencerTester, cmdResponseWhileAwaitingDirective) {
    REQUIREMENT("FPY-SEQ-013");
    const U16 sequenceIdx = 1;
    tester_set_m_sequencesStarted(sequenceIdx);
    tester_get_m_runtime_ptr()->currentStatementOpcode = Fpy::DirectiveId::WAIT_REL;
    this->tester_setState(State::RUNNING_AWAITING_STATEMENT_RESPONSE);
    const FwOpcodeType opcode = 123;
    invoke_to_cmdResponseIn(0, opcode, static_cast<U32>(sequenceIdx) << 16, Fw::CmdResponse::EXECUTION_ERROR);
    this->tester_doDispatch();
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CmdResponseWhileAwaitingDirective_SIZE(1);
    ASSERT_EVENTS_CmdResponseWhileAwaitingDirective(0, opcode, Fw::CmdResponse::EXECUTION_ERROR,
                                                    Fpy::DirectiveId::WAIT_REL);
}

TEST_F(FpySequencerTester, checkStatementTimeoutNaN) {
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, 0, 300, 100);
    setTestTime(testTime);

    F32 timeout = std::numeric_limits<F32>::quiet_NaN();
    paramSet_STATEMENT_TIMEOUT_SECS(timeout, Fw::ParamValid::VALID);
    paramSend_STATEMENT_TIMEOUT_SECS(0, 0);

    tester_get_m_runtime_ptr()->currentStatementDispatchTime = Fw::Time(TimeBase::TB_WORKSTATION_TIME, 0, 200, 100);
    Signal result = tester_checkStatementTimeout();
    ASSERT_EQ(result, Signal::result_checkStatementTimeout_noTimeout);
}

TEST_F(FpySequencerTester, checkStatementTimeoutMismatchBase) {
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, 0, 300, 100);
    setTestTime(testTime);

    F32 timeout = 10;
    paramSet_STATEMENT_TIMEOUT_SECS(timeout, Fw::ParamValid::VALID);
    paramSend_STATEMENT_TIMEOUT_SECS(0, 0);
    tester_get_m_runtime_ptr()->currentStatementDispatchTime = Fw::Time(TimeBase::TB_DONT_CARE, 0, 200, 100);
    Signal result = tester_checkStatementTimeout();
    ASSERT_EQ(result, Signal::result_timeOpFailed);
}

TEST_F(FpySequencerTester, checkStatementTimeoutMismatchContext) {
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, 0, 300, 100);
    setTestTime(testTime);

    F32 timeout = 10;
    paramSet_STATEMENT_TIMEOUT_SECS(timeout, Fw::ParamValid::VALID);
    paramSend_STATEMENT_TIMEOUT_SECS(0, 0);
    tester_get_m_runtime_ptr()->currentStatementDispatchTime = Fw::Time(TimeBase::TB_WORKSTATION_TIME, 10, 200, 100);
    Signal result = tester_checkStatementTimeout();
    ASSERT_EQ(result, Signal::result_checkStatementTimeout_statementTimeout);
}

TEST_F(FpySequencerTester, cmd_RUN) {
    REQUIREMENT("FPY-SEQ-012");
    allocMem();
    add_NO_OP();
    writeToFile("test.bin");
    sendCmd_RUN(0, 0, Fw::String("test.bin"), BlockState::BLOCK);
    dispatchUntilState(State::VALIDATING);
    ASSERT_EQ(tester_get_m_sequencesStarted(), 0);
    ASSERT_EQ(tester_get_m_statementsDispatched(), 0);
    dispatchUntilState(State::RUNNING_AWAITING_STATEMENT_RESPONSE);
    ASSERT_from_seqStartOut_SIZE(1);
    ASSERT_from_seqStartOut(0, Fw::String("test.bin"), Svc::SeqArgs(0, 0));
    ASSERT_EQ(tester_get_m_sequencesStarted(), 1);
    dispatchUntilState(State::IDLE);
    ASSERT_EQ(tester_get_m_statementsDispatched(), 1);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_RUN(), 0, Fw::CmdResponse::OK);
    ASSERT_from_seqDoneOut_SIZE(1);
    ASSERT_from_seqDoneOut(0, 0, 0, Fw::CmdResponse::OK);
    ASSERT_EQ(tester_get_m_tlm_ptr()->sequencesSucceeded, 1u);
    ASSERT_EQ(tester_get_m_tlm_ptr()->sequencesFailed, 0u);
    this->clearHistory();

    sendCmd_RUN(0, 0, Fw::String("test.bin"), BlockState::NO_BLOCK);
    this->tester_doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_RUN(), 0, Fw::CmdResponse::OK);
    ASSERT_from_seqDoneOut_SIZE(0);
    dispatchUntilState(State::VALIDATING);
    ASSERT_from_seqStartOut_SIZE(1);
    ASSERT_from_seqStartOut(0, Fw::String("test.bin"), Svc::SeqArgs(0, 0));
    dispatchUntilState(State::RUNNING_AWAITING_STATEMENT_RESPONSE);
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_from_seqDoneOut_SIZE(1);
    ASSERT_from_seqDoneOut(0, 0, 0, Fw::CmdResponse::OK);
    ASSERT_EQ(tester_get_m_tlm_ptr()->sequencesSucceeded, 2u);
    ASSERT_EQ(tester_get_m_tlm_ptr()->sequencesFailed, 0u);

    this->clearHistory();

    // blocking will take some queue emptying to respond
    sendCmd_RUN(0, 0, Fw::String("invalid seq"), BlockState::BLOCK);

    // should try validating, then go to idle cuz it failed
    dispatchUntilState(State::VALIDATING);
    dispatchUntilState(State::IDLE);

    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_RUN(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_from_seqDoneOut_SIZE(1);
    ASSERT_from_seqDoneOut(0, 0, 0, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EQ(tester_get_m_tlm_ptr()->sequencesFailed, 1u);
    ASSERT_EQ(tester_get_m_tlm_ptr()->sequencesSucceeded, 2u);

    this->clearHistory();

    // try running while already running
    this->tester_setState(State::RUNNING_DISPATCH_STATEMENT);
    sendCmd_RUN(0, 0, Fw::String("invalid seq"), BlockState::BLOCK);
    // dispatch cmd
    this->tester_doDispatch();
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_RUN(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    removeFile("test.bin");
}

TEST_F(FpySequencerTester, cmd_RUN_ARGS) {
    REQUIREMENT("FPY-SEQ-011");
    REQUIREMENT("FPY-SEQ-014");
    allocMem();
    addArgumentSpec("arg1", "U32", sizeof(U32));
    addArgumentSpec("arg2", "U32", sizeof(U32));
    add_LOAD_REL(0, sizeof(U32));  // Load first arg (U32 at offset 0) - duplicates it on stack
    add_LOAD_REL(4, sizeof(U32));  // Load second arg (U32 at offset 4) - duplicates it on stack
    add_DISCARD(16);               // Discard all: 2 loaded copies + 2 original args
    writeToFile("test.bin");

    // Pass two U32 args: 10 and 20
    Svc::SeqArgs args{0, 0};
    Fw::ExternalSerializeBuffer argBuf(args.get_buffer(), SequenceArgumentsMaxSize);
    U32 arg1 = 10, arg2 = 20;
    ASSERT_EQ(argBuf.serializeFrom(arg1), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(argBuf.serializeFrom(arg2), Fw::FW_SERIALIZE_OK);
    args.set_size(argBuf.getSize());

    sendCmd_RUN_ARGS(0, 0, Fw::String("test.bin"), BlockState::BLOCK, args);
    dispatchUntilState(State::VALIDATING);
    ASSERT_EQ(tester_get_m_sequencesStarted(), 0);
    ASSERT_EQ(tester_get_m_statementsDispatched(), 0);
    dispatchUntilState(State::RUNNING_AWAITING_STATEMENT_RESPONSE);
    ASSERT_from_seqStartOut_SIZE(1);
    ASSERT_EQ(tester_get_m_sequencesStarted(), 1);

    // Verify both args are on stack (8 bytes)
    auto* runtime = tester_get_m_runtime_ptr();
    ASSERT_EQ(runtime->stack.size, static_cast<Fpy::StackSizeType>(8));

    dispatchUntilState(State::IDLE);
    ASSERT_EQ(tester_get_m_statementsDispatched(), 3);  // LOAD_REL, LOAD_REL, DISCARD
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_RUN_ARGS(), 0, Fw::CmdResponse::OK);
    ASSERT_from_seqDoneOut_SIZE(1);
    ASSERT_from_seqDoneOut(0, 0, 0, Fw::CmdResponse::OK);

    // Stack should be empty after discards
    ASSERT_EQ(runtime->stack.size, static_cast<Fpy::StackSizeType>(0));

    removeFile("test.bin");
}

TEST_F(FpySequencerTester, cmd_RUN_ARGS_oversized) {
    REQUIREMENT("FPY-SEQ-011");
    REQUIREMENT("FPY-SEQ-014");
    allocMem();
    add_NO_OP();
    writeToFile("test.bin");

    // Create args that exceed MAX_STACK_SIZE
    Svc::SeqArgs largeArgs{0, 0};
    // Set size to MAX_STACK_SIZE + 1 to trigger overflow
    largeArgs.set_size(Fpy::MAX_STACK_SIZE + 1);

    sendCmd_RUN_ARGS(0, 0, Fw::String("test.bin"), BlockState::BLOCK, largeArgs);
    dispatchUntilState(State::VALIDATING);
    // should fail during validation when checking args size
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_RUN_ARGS(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_from_seqDoneOut_SIZE(1);
    ASSERT_from_seqDoneOut(0, 0, 0, Fw::CmdResponse::EXECUTION_ERROR);

    removeFile("test.bin");
}

TEST_F(FpySequencerTester, cmd_RUN_ARGS_residual_stack) {
    REQUIREMENT("FPY-SEQ-011");
    REQUIREMENT("FPY-SEQ-014");
    allocMem();
    addArgumentSpec("arg1", "U32", sizeof(U32));
    add_DISCARD(sizeof(U32));
    writeToFile("test.bin");

    Svc::SeqArgs args{0, 0};
    Fw::ExternalSerializeBuffer argBuf(args.get_buffer(), SequenceArgumentsMaxSize);
    U32 arg1 = 10;
    ASSERT_EQ(argBuf.serializeFrom(arg1), Fw::FW_SERIALIZE_OK);
    args.set_size(argBuf.getSize());

    // leave a residual stack from a previous run; validation must check the
    // args against the full stack limit, not the leftover runtime state
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE;

    sendCmd_RUN_ARGS(0, 0, Fw::String("test.bin"), BlockState::BLOCK, args);
    dispatchUntilState(State::VALIDATING);
    dispatchUntilState(State::RUNNING_AWAITING_STATEMENT_RESPONSE);

    // runtime was reset on RUNNING entry, then args were pushed
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, static_cast<Fpy::StackSizeType>(sizeof(U32)));

    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_RUN_ARGS(), 0, Fw::CmdResponse::OK);
    ASSERT_from_seqDoneOut_SIZE(1);
    ASSERT_from_seqDoneOut(0, 0, 0, Fw::CmdResponse::OK);
    ASSERT_EVENTS_ArgTotalSizeExceedsStackLimit_SIZE(0);

    removeFile("test.bin");
}

TEST_F(FpySequencerTester, isRunningState) {
    // must evaluate the state argument, not the sequencer's current state
    this->tester_setState(State::IDLE);
    ASSERT_TRUE(tester_isRunningState(State::RUNNING_AWAITING_STATEMENT_RESPONSE));
    ASSERT_TRUE(tester_isRunningState(State::RUNNING_DISPATCH_STATEMENT));
    ASSERT_TRUE(tester_isRunningState(State::RUNNING_PAUSED));
    ASSERT_TRUE(tester_isRunningState(State::RUNNING_SLEEPING));
    ASSERT_FALSE(tester_isRunningState(State::IDLE));
    ASSERT_FALSE(tester_isRunningState(State::VALIDATING));

    this->tester_setState(State::RUNNING_DISPATCH_STATEMENT);
    ASSERT_FALSE(tester_isRunningState(State::IDLE));
    ASSERT_FALSE(tester_isRunningState(State::VALIDATING));
    ASSERT_TRUE(tester_isRunningState(State::RUNNING_SLEEPING));
}

TEST_F(FpySequencerTester, cmd_VALIDATE) {
    REQUIREMENT("FPY-SEQ-012");
    sendCmd_VALIDATE(0, 0, Fw::String("invalid seq"));
    // should try validating, then go to idle cuz it failed
    dispatchUntilState(State::VALIDATING);
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_VALIDATE(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    this->clearHistory();

    allocMem();
    add_NO_OP();
    writeToFile("test.bin");
    sendCmd_VALIDATE(0, 0, Fw::String("test.bin"));
    dispatchUntilState(State::VALIDATING);
    ASSERT_EQ(tester_get_m_sequencesStarted(), 0);
    ASSERT_EQ(tester_get_m_statementsDispatched(), 0);
    dispatchUntilState(State::AWAITING_CMD_RUN_VALIDATED);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_VALIDATE(), 0, Fw::CmdResponse::OK);
    this->clearHistory();

    this->tester_setState(State::VALIDATING);
    sendCmd_VALIDATE(0, 0, Fw::String("test.bin"));
    this->tester_doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_VALIDATE(), 0, Fw::CmdResponse::EXECUTION_ERROR);
}

TEST_F(FpySequencerTester, cmd_RUN_VALIDATED) {
    REQUIREMENT("FPY-SEQ-012");
    // should fail because in idle
    this->tester_setState(State::IDLE);
    sendCmd_RUN_VALIDATED(0, 0, BlockState::NO_BLOCK);
    dispatchCurrentMessages(cmp);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_RUN_VALIDATED(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    this->clearHistory();

    allocMem();
    add_NO_OP();
    writeToFile("test.bin");
    sendCmd_VALIDATE(0, 0, Fw::String("test.bin"));
    dispatchUntilState(State::AWAITING_CMD_RUN_VALIDATED);
    this->clearHistory();
    // should succeed immediately
    sendCmd_RUN_VALIDATED(0, 0, BlockState::NO_BLOCK);
    this->tester_doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_RUN_VALIDATED(), 0, Fw::CmdResponse::OK);
    // should go back to IDLE because sequence is bad
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    clearHistory();

    sendCmd_VALIDATE(0, 0, Fw::String("test.bin"));
    dispatchUntilState(State::AWAITING_CMD_RUN_VALIDATED);
    this->clearHistory();
    // should succeed immediately
    sendCmd_RUN_VALIDATED(0, 0, BlockState::BLOCK);
    this->tester_doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(0);
    // should go back to IDLE because sequence is bad
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_RUN_VALIDATED(), 0, Fw::CmdResponse::OK);
}

TEST_F(FpySequencerTester, cmd_VALIDATE_ARGS) {
    REQUIREMENT("FPY-SEQ-011");
    REQUIREMENT("FPY-SEQ-014");
    allocMem();
    addArgumentSpec("arg1", "U32", sizeof(U32));
    addArgumentSpec("arg2", "U32", sizeof(U32));
    add_LOAD_REL(0, sizeof(U32));  // Load first arg (U32 at offset 0) - duplicates it on stack
    add_LOAD_REL(4, sizeof(U32));  // Load second arg (U32 at offset 4) - duplicates it on stack
    add_DISCARD(16);               // Discard all: 2 loaded copies + 2 original args
    writeToFile("test.bin");

    // Pass two U32 args: 10 and 20
    Svc::SeqArgs args{0, 0};
    Fw::ExternalSerializeBuffer argBuf(args.get_buffer(), SequenceArgumentsMaxSize);
    U32 arg1 = 10, arg2 = 20;
    ASSERT_EQ(argBuf.serializeFrom(arg1), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(argBuf.serializeFrom(arg2), Fw::FW_SERIALIZE_OK);
    args.set_size(argBuf.getSize());

    sendCmd_VALIDATE_ARGS(0, 0, Fw::String("test.bin"), args);
    dispatchUntilState(State::VALIDATING);
    ASSERT_EQ(tester_get_m_sequencesStarted(), 0);
    ASSERT_EQ(tester_get_m_statementsDispatched(), 0);
    dispatchUntilState(State::AWAITING_CMD_RUN_VALIDATED);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_VALIDATE_ARGS(), 0, Fw::CmdResponse::OK);
    this->clearHistory();

    // should succeed immediately
    sendCmd_RUN_VALIDATED(0, 0, BlockState::NO_BLOCK);
    this->tester_doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_RUN_VALIDATED(), 0, Fw::CmdResponse::OK);
    dispatchUntilState(State::RUNNING_AWAITING_STATEMENT_RESPONSE);
    ASSERT_EQ(tester_get_m_sequencesStarted(), 1);

    // Verify both args are on stack (8 bytes)
    auto* runtime = tester_get_m_runtime_ptr();
    ASSERT_EQ(runtime->stack.size, static_cast<Fpy::StackSizeType>(8));

    dispatchUntilState(State::IDLE);
    ASSERT_EQ(tester_get_m_statementsDispatched(), 3);  // LOAD_REL, LOAD_REL, DISCARD
    ASSERT_CMD_RESPONSE_SIZE(1);
    clearHistory();

    sendCmd_VALIDATE_ARGS(0, 0, Fw::String("test.bin"), args);
    dispatchUntilState(State::AWAITING_CMD_RUN_VALIDATED);
    this->clearHistory();
    // should succeed immediately
    sendCmd_RUN_VALIDATED(0, 0, BlockState::BLOCK);
    this->tester_doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(0);
    dispatchUntilState(State::RUNNING_AWAITING_STATEMENT_RESPONSE);
    ASSERT_EQ(tester_get_m_sequencesStarted(), 2);

    // Args should be on stack again (8 bytes)
    ASSERT_EQ(runtime->stack.size, static_cast<Fpy::StackSizeType>(8));

    // should go back to IDLE
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_RUN_VALIDATED(), 0, Fw::CmdResponse::OK);

    // Stack should be empty after discards
    ASSERT_EQ(runtime->stack.size, static_cast<Fpy::StackSizeType>(0));

    removeFile("test.bin");
}

TEST_F(FpySequencerTester, cmd_VALIDATE_ARGS_oversized) {
    REQUIREMENT("FPY-SEQ-011");
    REQUIREMENT("FPY-SEQ-014");
    allocMem();
    add_NO_OP();
    writeToFile("test.bin");

    // Create args that exceed MAX_STACK_SIZE
    Svc::SeqArgs largeArgs{0, 0};
    largeArgs.set_size(Fpy::MAX_STACK_SIZE + 1);

    sendCmd_VALIDATE_ARGS(0, 0, Fw::String("test.bin"), largeArgs);
    dispatchUntilState(State::VALIDATING);
    // should fail during validation when checking args size
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_VALIDATE_ARGS(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_from_seqDoneOut_SIZE(1);
    ASSERT_from_seqDoneOut(0, 0, 0, Fw::CmdResponse::EXECUTION_ERROR);

    removeFile("test.bin");
}

TEST_F(FpySequencerTester, cmd_VALIDATE_ARGS_spec_exceeds_stack_limit) {
    REQUIREMENT("FPY-SEQ-011");
    REQUIREMENT("FPY-SEQ-014");
    allocMem();
    // arg specs whose total size exceeds the stack limit
    addArgumentSpec("arg1", "bytes", Fpy::MAX_STACK_SIZE / 2 + 1);
    addArgumentSpec("arg2", "bytes", Fpy::MAX_STACK_SIZE / 2 + 1);
    add_NO_OP();
    writeToFile("test.bin");

    Svc::SeqArgs args{0, 0};
    sendCmd_VALIDATE_ARGS(0, 0, Fw::String("test.bin"), args);
    dispatchUntilState(State::VALIDATING);
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_VALIDATE_ARGS(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_ArgTotalSizeExceedsStackLimit_SIZE(1);
    ASSERT_EVENTS_ArgTotalSizeExceedsStackLimit(0, static_cast<Fpy::StackSizeType>(Fpy::MAX_STACK_SIZE / 2 + 1) * 2);

    removeFile("test.bin");
}

TEST_F(FpySequencerTester, cmd_VALIDATE_ARGS_zero_length_arg_name) {
    REQUIREMENT("FPY-SEQ-011");
    REQUIREMENT("FPY-SEQ-014");
    allocMem();
    clearSeq();

    // Create arg_spec with zero-length arg name (valid)
    addArgumentSpec("", "U32", sizeof(U32));  // Empty string for arg name
    add_NO_OP();
    writeToFile("test.bin");

    // Create valid args buffer
    Svc::SeqArgs args{0, 0};
    Fw::ExternalSerializeBuffer argBuf(args.get_buffer(), SequenceArgumentsMaxSize);
    U32 arg1Val = 42;
    ASSERT_EQ(argBuf.serializeFrom(arg1Val), Fw::FW_SERIALIZE_OK);
    args.set_size(argBuf.getSize());

    sendCmd_VALIDATE_ARGS(0, 0, Fw::String("test.bin"), args);
    dispatchUntilState(State::VALIDATING);
    ASSERT_EQ(tester_get_m_sequencesStarted(), 0);
    ASSERT_EQ(tester_get_m_statementsDispatched(), 0);
    dispatchUntilState(State::AWAITING_CMD_RUN_VALIDATED);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_VALIDATE_ARGS(), 0, Fw::CmdResponse::OK);

    removeFile("test.bin");
}

TEST_F(FpySequencerTester, cmd_VALIDATE_ARGS_zero_length_type_name) {
    REQUIREMENT("FPY-SEQ-011");
    REQUIREMENT("FPY-SEQ-014");
    allocMem();
    clearSeq();

    // Create arg_spec with zero-length type name (valid)
    addArgumentSpec("arg1", "", sizeof(U32));  // Empty string for type name
    add_NO_OP();
    writeToFile("test.bin");

    // Create valid args buffer
    Svc::SeqArgs args{0, 0};
    Fw::ExternalSerializeBuffer argBuf(args.get_buffer(), SequenceArgumentsMaxSize);
    U32 arg1Val = 42;
    ASSERT_EQ(argBuf.serializeFrom(arg1Val), Fw::FW_SERIALIZE_OK);
    args.set_size(argBuf.getSize());

    sendCmd_VALIDATE_ARGS(0, 0, Fw::String("test.bin"), args);
    dispatchUntilState(State::VALIDATING);
    ASSERT_EQ(tester_get_m_sequencesStarted(), 0);
    ASSERT_EQ(tester_get_m_statementsDispatched(), 0);
    dispatchUntilState(State::AWAITING_CMD_RUN_VALIDATED);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_VALIDATE_ARGS(), 0, Fw::CmdResponse::OK);

    removeFile("test.bin");
}

TEST_F(FpySequencerTester, cmd_VALIDATE_ARGS_max_length_strings) {
    REQUIREMENT("FPY-SEQ-011");
    REQUIREMENT("FPY-SEQ-014");
    allocMem();
    clearSeq();

    // Create arg_spec with maximum length strings (255 bytes each)
    char maxLengthName[256];
    memset(maxLengthName, 'A', 255);
    maxLengthName[255] = '\0';

    char maxLengthType[256];
    memset(maxLengthType, 'B', 255);
    maxLengthType[255] = '\0';

    addArgumentSpec(maxLengthName, maxLengthType, sizeof(U32));
    add_LOAD_REL(0, sizeof(U32));
    add_DISCARD(sizeof(U32) * 2);  // Discard loaded copy + original
    writeToFile("test.bin");

    // Create valid args buffer
    Svc::SeqArgs args{0, 0};
    Fw::ExternalSerializeBuffer argBuf(args.get_buffer(), SequenceArgumentsMaxSize);
    U32 arg1Val = 123;
    ASSERT_EQ(argBuf.serializeFrom(arg1Val), Fw::FW_SERIALIZE_OK);
    args.set_size(argBuf.getSize());

    sendCmd_VALIDATE_ARGS(0, 0, Fw::String("test.bin"), args);
    dispatchUntilState(State::VALIDATING);
    dispatchUntilState(State::AWAITING_CMD_RUN_VALIDATED);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_VALIDATE_ARGS(), 0, Fw::CmdResponse::OK);

    removeFile("test.bin");
}

TEST_F(FpySequencerTester, cmd_VALIDATE_ARGS_size_mismatch) {
    REQUIREMENT("FPY-SEQ-011");
    REQUIREMENT("FPY-SEQ-014");
    allocMem();
    clearSeq();

    addArgumentSpec("arg", "U64", sizeof(U64));  // U64 Arg
    add_NO_OP();
    writeToFile("test.bin");

    // Create args buffer with actual U32 (4 bytes)
    Svc::SeqArgs args{0, 0};
    Fw::ExternalSerializeBuffer argBuf(args.get_buffer(), SequenceArgumentsMaxSize);
    U32 arg1Val = 99;  // Passing in a U32
    ASSERT_EQ(argBuf.serializeFrom(arg1Val), Fw::FW_SERIALIZE_OK);
    args.set_size(argBuf.getSize());

    sendCmd_VALIDATE_ARGS(0, 0, Fw::String("test.bin"), args);
    dispatchUntilState(State::VALIDATING);
    // Should fail due to size mismatch: expected 8 bytes (from arg_spec), got 4 bytes (from args)
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_VALIDATE_ARGS(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_from_seqDoneOut_SIZE(1);
    ASSERT_from_seqDoneOut(0, 0, 0, Fw::CmdResponse::EXECUTION_ERROR);

    // Verify ArgSizeMismatch event was logged
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_ArgSizeMismatch_SIZE(1);
    ASSERT_EVENTS_ArgSizeMismatch(0, sizeof(U64), sizeof(U32), "test.bin");

    removeFile("test.bin");
}

TEST_F(FpySequencerTester, cmd_CANCEL) {
    this->tester_setState(State::IDLE);
    sendCmd_CANCEL(0, 0);
    this->tester_doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    // should fail if we're in IDLE
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_CANCEL(), 0, Fw::CmdResponse::EXECUTION_ERROR);

    dispatchCurrentMessages(cmp);
    ASSERT_EQ(this->tester_getState(), State::IDLE);

    this->clearHistory();
    this->tester_setState(State::RUNNING_SLEEPING);
    sendCmd_CANCEL(0, 0);
    this->tester_doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    // should succeed instantly
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_CANCEL(), 0, Fw::CmdResponse::OK);
    // should go back to idle
    dispatchUntilState(State::IDLE);
}

TEST_F(FpySequencerTester, cmd_CLEAR_BREAKPOINT) {
    tester_get_m_breakpoint_ptr()->breakpointInUse = true;
    sendCmd_CLEAR_BREAKPOINT(0, 0);
    // dispatch cmd
    this->tester_doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    // should always work
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_CLEAR_BREAKPOINT(), 0, Fw::CmdResponse::OK);
    // dispatch signal
    this->tester_doDispatch();
    ASSERT_FALSE(tester_get_m_breakpoint_ptr()->breakpointInUse);
}

TEST_F(FpySequencerTester, cmd_SET_BREAKPOINT) {
    sendCmd_SET_BREAKPOINT(0, 0, 123, true);
    // dispatch cmd handler
    this->tester_doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    // should always work
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_SET_BREAKPOINT(), 0, Fw::CmdResponse::OK);
    // dispatch signal
    this->tester_doDispatch();
    ASSERT_TRUE(tester_get_m_breakpoint_ptr()->breakpointInUse);
    ASSERT_TRUE(tester_get_m_breakpoint_ptr()->breakOnlyOnceOnBreakpoint);
    ASSERT_EQ(tester_get_m_breakpoint_ptr()->breakpointIndex, 123);
}

TEST_F(FpySequencerTester, cmd_BREAK) {
    // Test BREAK command in IDLE state (should fail)
    this->tester_setState(State::IDLE);
    tester_get_m_breakpoint_ptr()->breakBeforeNextLine = false;
    sendCmd_BREAK(0, 0);
    dispatchCurrentMessages(cmp);
    ASSERT_CMD_RESPONSE_SIZE(1);
    // Should fail in IDLE state
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_BREAK(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_FALSE(tester_get_m_breakpoint_ptr()->breakBeforeNextLine);

    // Test BREAK command in RUNNING state (should succeed)
    this->clearHistory();
    this->tester_setState(State::RUNNING_AWAITING_STATEMENT_RESPONSE);
    sendCmd_BREAK(0, 0);
    dispatchCurrentMessages(cmp);
    ASSERT_CMD_RESPONSE_SIZE(1);
    // Should succeed in RUNNING state
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_BREAK(), 0, Fw::CmdResponse::OK);
    // now dispatch the signal
    dispatchCurrentMessages(cmp);
    ASSERT_TRUE(tester_get_m_breakpoint_ptr()->breakBeforeNextLine);

    tester_get_m_breakpoint_ptr()->breakBeforeNextLine = false;
    // Test BREAK command in RUNNING_PAUSED state (should fail)
    this->clearHistory();
    this->tester_setState(State::RUNNING_PAUSED);
    sendCmd_BREAK(0, 0);
    dispatchCurrentMessages(cmp);
    ASSERT_CMD_RESPONSE_SIZE(1);
    // Should fail in RUNNING_PAUSED state
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_BREAK(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_FALSE(tester_get_m_breakpoint_ptr()->breakBeforeNextLine);
}

TEST_F(FpySequencerTester, cmd_CONTINUE) {
    this->tester_setState(State::IDLE);
    sendCmd_CONTINUE(0, 0);
    this->tester_doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    // should fail in IDLE
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_CONTINUE(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    this->clearHistory();

    this->tester_setState(State::RUNNING_PAUSED);
    sendCmd_CONTINUE(0, 0);
    // dispatch cmd handler
    this->tester_doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    // should work in debug_broken
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_CONTINUE(), 0, Fw::CmdResponse::OK);
    // dispatch signal handler
    this->tester_doDispatch();
    // should have gone to dispatch stmt
    ASSERT_EQ(this->tester_getState(), State::RUNNING_DISPATCH_STATEMENT);
}

TEST_F(FpySequencerTester, cmd_STEP) {
    // Test STEP command in IDLE state (should fail)
    this->tester_setState(State::IDLE);
    sendCmd_STEP(0, 0);
    dispatchCurrentMessages(cmp);
    ASSERT_CMD_RESPONSE_SIZE(1);
    // Should fail in IDLE state
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_STEP(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_InvalidCommand_SIZE(1);
    ASSERT_EVENTS_InvalidCommand(0, static_cast<I32>(State::IDLE));

    // Test STEP command in RUNNING state (should fail - must be paused)
    this->clearHistory();
    this->tester_setState(State::RUNNING_DISPATCH_STATEMENT);
    sendCmd_STEP(0, 0);
    dispatchCurrentMessages(cmp);
    ASSERT_CMD_RESPONSE_SIZE(1);
    // Should fail in RUNNING state
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_STEP(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    this->tester_setState(State::IDLE);

    // Test STEP command in RUNNING_PAUSED state (should succeed)
    this->clearHistory();
    // Setup test sequence
    allocMem();
    add_NO_OP();  // Statement 0
    add_NO_OP();  // Statement 1
    add_NO_OP();  // Statement 2
    writeAndRun();

    // tell it to break before stmt 0
    tester_get_m_breakpoint_ptr()->breakpointInUse = true;
    tester_get_m_breakpoint_ptr()->breakpointIndex = 0;

    // run until we get to paused
    dispatchUntilState(State::RUNNING_PAUSED);

    // Send STEP command
    sendCmd_STEP(0, 0);
    // should go to dispatch stmt
    dispatchUntilState(State::RUNNING_DISPATCH_STATEMENT);
    ASSERT_CMD_RESPONSE_SIZE(1);
    // Should succeed in RUNNING_PAUSED state
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_STEP(), 0, Fw::CmdResponse::OK);

    // and then back to paused
    dispatchUntilState(State::RUNNING_PAUSED);
    // Should be ready to execute statement 1 next
    ASSERT_EQ(tester_get_m_runtime_ptr()->nextStatementIndex, 1);
    ASSERT_FALSE(tester_get_m_breakpoint_ptr()->breakBeforeNextLine);

    this->clearHistory();
    // okay try stepping to end of seq
    tester_set_m_sequenceFilePath("test.bin");
    tester_get_m_runtime_ptr()->nextStatementIndex = 3;
    // Send STEP command
    sendCmd_STEP(0, 0);
    // should go to dispatch stmt
    dispatchUntilState(State::RUNNING_DISPATCH_STATEMENT);
    // once it gets past here should end seq
    ASSERT_CMD_RESPONSE_SIZE(1);
    // Should succeed in RUNNING_PAUSED state
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_STEP(), 0, Fw::CmdResponse::OK);
    dispatchUntilState(State::IDLE);
    ASSERT_EVENTS_SequenceDone_SIZE(1);
    ASSERT_EVENTS_SequenceDone(0, "test.bin");
}

TEST_F(FpySequencerTester, cmd_DUMP_STACK_TO_FILE) {
    // Test command in IDLE state (should fail)
    this->tester_setState(State::IDLE);
    sendCmd_DUMP_STACK_TO_FILE(0, 0, Fw::String("test"));
    dispatchCurrentMessages(cmp);
    ASSERT_CMD_RESPONSE_SIZE(1);
    // Should fail in IDLE state
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_DUMP_STACK_TO_FILE(), 0,
                        Fw::CmdResponse::EXECUTION_ERROR);

    // Test STEP command in RUNNING_PAUSED state (should succeed)
    this->clearHistory();
    // Setup test sequence
    allocMem();
    add_PUSH_VAL<U8>(0x00);
    add_PUSH_VAL<U8>(0x11);
    add_PUSH_VAL<U8>(0x22);
    writeAndRun();

    // tell it to break before the end
    tester_get_m_breakpoint_ptr()->breakpointInUse = true;
    tester_get_m_breakpoint_ptr()->breakpointIndex = 3;

    // run until we get to paused
    dispatchUntilState(State::RUNNING_PAUSED);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 3);

    sendCmd_DUMP_STACK_TO_FILE(0, 0, Fw::String("output.bin"));
    dispatchCurrentMessages(cmp);
    ASSERT_CMD_RESPONSE_SIZE(1);
    // Should succeed in RUNNING_PAUSED state
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_DUMP_STACK_TO_FILE(), 0, Fw::CmdResponse::OK);

    // assert that the file was created and has the right data
    Os::File outputFile;
    ASSERT_EQ(outputFile.open("output.bin", Os::FileInterface::Mode::OPEN_READ), Os::File::Status::OP_OK);
    U8 bytes[3] = {};
    FwSizeType size = sizeof(bytes);
    ASSERT_EQ(outputFile.read(bytes, size), Os::File::Status::OP_OK);
    ASSERT_EQ(size, sizeof(bytes));
    ASSERT_EQ(bytes[0], 0x00);
    ASSERT_EQ(bytes[1], 0x11);
    ASSERT_EQ(bytes[2], 0x22);

    removeFile("output.bin");
}

TEST_F(FpySequencerTester, readHeader) {
    REQUIREMENT("FPY-SEQ-012");
    U8 seqBuf[Fpy::Header::SERIALIZED_SIZE] = {0};
    tester_get_m_sequenceBuffer_ptr()->setExtBuffer(seqBuf, sizeof(seqBuf));
    Fpy::Header header;
    header.set_argumentCount(Fpy::MAX_SEQUENCE_ARG_COUNT);
    header.set_bodySize(50);
    header.set_schemaVersion(Fpy::SCHEMA_VERSION);
    header.set_statementCount(Fpy::MAX_SEQUENCE_STATEMENT_COUNT);

    ASSERT_EQ(tester_get_m_sequenceBuffer_ptr()->serializeFrom(header), Fw::SerializeStatus::FW_SERIALIZE_OK);

    ASSERT_EQ(tester_readHeader(), Fw::Success::SUCCESS);
    ASSERT_EQ(tester_get_m_sequenceObj_ptr()->get_header(), header);

    // check not enough bytes
    tester_get_m_sequenceBuffer_ptr()->resetDeser();
    tester_get_m_sequenceBuffer_ptr()->setBuffLen(tester_get_m_sequenceBuffer_ptr()->getSize() - 1);
    ASSERT_EQ(tester_readHeader(), Fw::Success::FAILURE);
    ASSERT_EVENTS_FileReadDeserializeError_SIZE(1);
    // all but the last byte of the last field (bodySize, a U32) is left unread
    ASSERT_EVENTS_FileReadDeserializeError(0, FpySequencer_FileReadStage::HEADER, "",
                                           static_cast<I32>(Fw::SerializeStatus::FW_DESERIALIZE_SIZE_MISMATCH),
                                           sizeof(U32) - 1, Fpy::Header::SERIALIZED_SIZE - 1);

    // check wrong schema version
    tester_get_m_sequenceBuffer_ptr()->resetSer();
    header.set_schemaVersion(Fpy::SCHEMA_VERSION + 1);
    ASSERT_EQ(tester_get_m_sequenceBuffer_ptr()->serializeFrom(header), Fw::SerializeStatus::FW_SERIALIZE_OK);
    ASSERT_EQ(tester_readHeader(), Fw::Success::FAILURE);
    ASSERT_EVENTS_WrongSchemaVersion_SIZE(1);
    ASSERT_EVENTS_WrongSchemaVersion(0, Fpy::SCHEMA_VERSION, Fpy::SCHEMA_VERSION + 1);
    header.set_schemaVersion(Fpy::SCHEMA_VERSION);
    clearHistory();

    // check too many args
    tester_get_m_sequenceBuffer_ptr()->resetSer();
    header.set_argumentCount(Fpy::MAX_SEQUENCE_ARG_COUNT + 1);
    ASSERT_EQ(tester_get_m_sequenceBuffer_ptr()->serializeFrom(header), Fw::SerializeStatus::FW_SERIALIZE_OK);
    ASSERT_EQ(tester_readHeader(), Fw::Success::FAILURE);
    ASSERT_EVENTS_TooManySequenceArgs_SIZE(1);
    ASSERT_EVENTS_TooManySequenceArgs(0, Fpy::MAX_SEQUENCE_ARG_COUNT + 1, Fpy::MAX_SEQUENCE_ARG_COUNT);
    header.set_argumentCount(Fpy::MAX_SEQUENCE_ARG_COUNT);

    // check too many stmts
    tester_get_m_sequenceBuffer_ptr()->resetSer();
    header.set_statementCount(Fpy::MAX_SEQUENCE_STATEMENT_COUNT + 1);
    ASSERT_EQ(tester_get_m_sequenceBuffer_ptr()->serializeFrom(header), Fw::SerializeStatus::FW_SERIALIZE_OK);
    ASSERT_EQ(tester_readHeader(), Fw::Success::FAILURE);
    ASSERT_EVENTS_TooManySequenceDirectives_SIZE(1);
    ASSERT_EVENTS_TooManySequenceDirectives(0, Fpy::MAX_SEQUENCE_STATEMENT_COUNT + 1,
                                            Fpy::MAX_SEQUENCE_STATEMENT_COUNT);
}

TEST_F(FpySequencerTester, readBody) {
    REQUIREMENT("FPY-SEQ-012");
    FwSizeType argSpecSize = Fpy::MAX_SEQUENCE_ARG_COUNT * Fpy::ArgSpec::SERIALIZED_SIZE;
    FwSizeType stmtSize = Fpy::MAX_SEQUENCE_STATEMENT_COUNT * Fpy::Statement::SERIALIZED_SIZE;

    U8 data[argSpecSize + stmtSize];

    tester_get_m_sequenceBuffer_ptr()->setExtBuffer(data, sizeof(data));

    // write some argSpecs
    tester_get_m_sequenceBuffer_ptr()->resetSer();
    Svc::SeqArgs maxArgs{0, 0};
    maxArgs.set_size(Fpy::MAX_SEQUENCE_ARG_COUNT * sizeof(U32));
    tester_set_m_sequenceArgs(maxArgs);
    for (U32 ii = 0; ii < Fpy::MAX_SEQUENCE_ARG_COUNT; ii++) {
        Fw::String argName;
        argName.format("arg%u", ii);
        Fw::String typeName("U32");
        ASSERT_EQ(tester_get_m_sequenceBuffer_ptr()->serializeFrom(argName), Fw::SerializeStatus::FW_SERIALIZE_OK);
        ASSERT_EQ(tester_get_m_sequenceBuffer_ptr()->serializeFrom(typeName), Fw::SerializeStatus::FW_SERIALIZE_OK);
        ASSERT_EQ(tester_get_m_sequenceBuffer_ptr()->serializeFrom(static_cast<U32>(sizeof(U32))),
                  Fw::SerializeStatus::FW_SERIALIZE_OK);
    }
    tester_get_m_sequenceObj_ptr()->get_header().set_argumentCount(Fpy::MAX_SEQUENCE_ARG_COUNT);
    tester_get_m_sequenceObj_ptr()->get_header().set_statementCount(0);

    ASSERT_EQ(tester_readBody(), Fw::Success::SUCCESS);

    for (U32 ii = 0; ii < Fpy::MAX_SEQUENCE_ARG_COUNT; ii++) {
        Fw::String expectedArgName;
        expectedArgName.format("arg%u", ii);
        ASSERT_EQ(tester_get_m_sequenceObj_ptr()->get_args()[ii].get_argName(), expectedArgName);
        ASSERT_EQ(tester_get_m_sequenceObj_ptr()->get_args()[ii].get_typeName(), Fw::String("U32"));
        ASSERT_EQ(tester_get_m_sequenceObj_ptr()->get_args()[ii].get_argSize(), sizeof(U32));
    }

    // check not writing enough arguments
    // -1 intended mistake
    tester_get_m_sequenceBuffer_ptr()->resetSer();

    for (U32 ii = 0; ii < Fpy::MAX_SEQUENCE_ARG_COUNT - 1; ii++) {
        ASSERT_EQ(tester_get_m_sequenceBuffer_ptr()->serializeFrom(""), Fw::SerializeStatus::FW_SERIALIZE_OK);
        ASSERT_EQ(tester_get_m_sequenceBuffer_ptr()->serializeFrom(""), Fw::SerializeStatus::FW_SERIALIZE_OK);
        ASSERT_EQ(tester_get_m_sequenceBuffer_ptr()->serializeFrom(static_cast<U32>(sizeof(U32))),
                  Fw::SerializeStatus::FW_SERIALIZE_OK);
    }
    ASSERT_EQ(tester_readBody(), Fw::Success::FAILURE);

    tester_get_m_sequenceBuffer_ptr()->resetSer();

    // write some statements
    Svc::SeqArgs noArgs{0, 0};
    tester_set_m_sequenceArgs(noArgs);
    tester_get_m_sequenceObj_ptr()->get_header().set_argumentCount(0);
    Fpy::Statement stmt(Fpy::DirectiveId::NO_OP, Fw::StatementArgBuffer());
    for (U32 ii = 0; ii < Fpy::MAX_SEQUENCE_STATEMENT_COUNT; ii++) {
        ASSERT_EQ(tester_get_m_sequenceBuffer_ptr()->serializeFrom(stmt), Fw::SerializeStatus::FW_SERIALIZE_OK);
    }
    tester_get_m_sequenceObj_ptr()->get_header().set_statementCount(Fpy::MAX_SEQUENCE_STATEMENT_COUNT);

    ASSERT_EQ(tester_readBody(), Fw::Success::SUCCESS);

    for (U32 ii = 0; ii < Fpy::MAX_SEQUENCE_STATEMENT_COUNT; ii++) {
        ASSERT_EQ(tester_get_m_sequenceObj_ptr()->get_statements()[ii], stmt);
    }

    tester_get_m_sequenceBuffer_ptr()->resetSer();
    tester_get_m_sequenceObj_ptr()->get_header().set_statementCount(1);
    // don't write any statements - should fail
    ASSERT_EQ(tester_readBody(), Fw::Success::FAILURE);

    // now see what happens if we don't write enough stmts
    tester_get_m_sequenceBuffer_ptr()->resetSer();
    tester_get_m_sequenceObj_ptr()->get_header().set_statementCount(Fpy::MAX_SEQUENCE_STATEMENT_COUNT);
    // the -1 here is the intended mistake
    for (U32 ii = 0; ii < Fpy::MAX_SEQUENCE_STATEMENT_COUNT - 1; ii++) {
        ASSERT_EQ(tester_get_m_sequenceBuffer_ptr()->serializeFrom(stmt), Fw::SerializeStatus::FW_SERIALIZE_OK);
    }
    ASSERT_EQ(tester_readBody(), Fw::Success::FAILURE);
}

TEST_F(FpySequencerTester, readFooter) {
    REQUIREMENT("FPY-SEQ-012");
    U8 data[Fpy::Footer::SERIALIZED_SIZE];

    tester_get_m_sequenceBuffer_ptr()->setExtBuffer(data, sizeof(data));

    tester_set_m_computedCRC(0x12345678);
    Fpy::Footer footer(static_cast<U32>(~0x12345678));
    ASSERT_EQ(tester_get_m_sequenceBuffer_ptr()->serializeFrom(footer), Fw::SerializeStatus::FW_SERIALIZE_OK);

    ASSERT_EQ(tester_readFooter(), Fw::Success::SUCCESS);
    ASSERT_EQ(tester_get_m_sequenceObj_ptr()->get_footer(), footer);

    tester_get_m_sequenceBuffer_ptr()->resetDeser();
    // try wrong crc
    tester_set_m_computedCRC(0x44444444);
    ASSERT_EQ(tester_readFooter(), Fw::Success::FAILURE);
    ASSERT_EVENTS_WrongCRC_SIZE(1);
    ASSERT_EVENTS_WrongCRC(0, footer.get_crc(), static_cast<U32>(~0x44444444));

    // try not enough remaining
    ASSERT_EQ(tester_get_m_sequenceBuffer_ptr()->setBuffLen(tester_get_m_sequenceBuffer_ptr()->getSize() - 1),
              Fw::SerializeStatus::FW_SERIALIZE_OK);
    this->clearHistory();
    ASSERT_EQ(tester_readFooter(), Fw::Success::FAILURE);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_FileReadDeserializeError_SIZE(1);
    ASSERT_EVENTS_FileReadDeserializeError(0, FpySequencer_FileReadStage::FOOTER, "",
                                           static_cast<I32>(Fw::SerializeStatus::FW_DESERIALIZE_SIZE_MISMATCH),
                                           Fpy::Footer::SERIALIZED_SIZE - 1, Fpy::Footer::SERIALIZED_SIZE - 1);
}

TEST_F(FpySequencerTester, readBytes) {
    REQUIREMENT("FPY-SEQ-012");
    // no statements, just header and footer
    writeToFile("test.bin");
    U8 data[Fpy::Sequence::SERIALIZED_SIZE] = {0};
    tester_get_m_sequenceBuffer_ptr()->setExtBuffer(data, sizeof(data));
    Os::File seqFile;
    ASSERT_EQ(seqFile.open("test.bin", Os::File::OPEN_READ), Os::File::OP_OK);
    ASSERT_EQ(tester_readBytes(seqFile, Fpy::Header::SERIALIZED_SIZE, FpySequencer_FileReadStage::HEADER, true),
              Fw::Success::SUCCESS);
    seqFile.close();

    // check capacity too low
    tester_get_m_sequenceBuffer_ptr()->setExtBuffer(data, Fpy::Header::SERIALIZED_SIZE - 1);
    ASSERT_EQ(seqFile.open("test.bin", Os::File::OPEN_READ), Os::File::OP_OK);
    ASSERT_EQ(tester_readBytes(seqFile, Fpy::Header::SERIALIZED_SIZE, FpySequencer_FileReadStage::HEADER, true),
              Fw::Success::FAILURE);
    seqFile.close();

    // check not enough bytes
    tester_get_m_sequenceBuffer_ptr()->setExtBuffer(data,
                                                    Fpy::Header::SERIALIZED_SIZE + Fpy::Footer::SERIALIZED_SIZE + 1);
    ASSERT_EQ(seqFile.open("test.bin", Os::File::OPEN_READ), Os::File::OP_OK);
    ASSERT_EQ(tester_readBytes(seqFile, Fpy::Header::SERIALIZED_SIZE + Fpy::Footer::SERIALIZED_SIZE + 1,
                               FpySequencer_FileReadStage::HEADER, true),
              Fw::Success::FAILURE);

    seqFile.close();
    removeFile("test.bin");

    // read after close
    ASSERT_DEATH_IF_SUPPORTED(tester_readBytes(seqFile, Fpy::Header::SERIALIZED_SIZE + Fpy::Footer::SERIALIZED_SIZE,
                                               FpySequencer_FileReadStage::HEADER, true),
                              "Assert: ");
}

TEST_F(FpySequencerTester, validate) {
    REQUIREMENT("FPY-SEQ-012");
    // nominal
    add_NO_OP();
    writeToFile("test.bin");
    U8 data[Fpy::Sequence::SERIALIZED_SIZE] = {0};
    tester_get_m_sequenceBuffer_ptr()->setExtBuffer(data, sizeof(data));
    tester_set_m_sequenceFilePath("test.bin");
    ASSERT_EQ(tester_validate(), Fw::Success::SUCCESS);

    // cause validation failure to open
    removeFile("test.bin");
    ASSERT_EQ(tester_validate(), Fw::Success::FAILURE);
    ASSERT_EVENTS_FileOpenError_SIZE(1);
    ASSERT_EVENTS_FileOpenError(0, "test.bin", static_cast<I32>(Os::File::DOESNT_EXIST));
    this->clearHistory();

    // cause not enough bytes for header
    tester_get_m_sequenceBuffer_ptr()->resetSer();
    writeToFile("test.bin", Fpy::Header::SERIALIZED_SIZE - 1);
    ASSERT_EQ(tester_validate(), Fw::Success::FAILURE);
    ASSERT_EVENTS_EndOfFileError_SIZE(1);
    ASSERT_EVENTS_EndOfFileError(0, FpySequencer_FileReadStage::HEADER, "test.bin");
    this->clearHistory();
    removeFile("test.bin");

    tester_get_m_sequenceBuffer_ptr()->resetSer();
    // cause fail to validate header
    seq.get_header().set_schemaVersion(Fpy::SCHEMA_VERSION + 1);
    writeToFile("test.bin");
    ASSERT_EQ(tester_validate(), Fw::Success::FAILURE);
    ASSERT_EVENTS_WrongSchemaVersion_SIZE(1);
    ASSERT_EVENTS_WrongSchemaVersion(0, Fpy::SCHEMA_VERSION, Fpy::SCHEMA_VERSION + 1);
    seq.get_header().set_schemaVersion(Fpy::SCHEMA_VERSION);
    this->clearHistory();
    removeFile("test.bin");

    // cause not enough bytes for body
    writeToFile("test.bin", Fpy::Header::SERIALIZED_SIZE + 1);
    ASSERT_EQ(tester_validate(), Fw::Success::FAILURE);
    ASSERT_EVENTS_EndOfFileError_SIZE(1);
    ASSERT_EVENTS_EndOfFileError(0, FpySequencer_FileReadStage::BODY, "test.bin");
    this->clearHistory();
    removeFile("test.bin");

    // cause body deser error
    // TODO cannot figure out how to cause this
    // // bad statement arg buf len
    // seq.get_statements()[0].get_argBuf().m_serLoc = Fpy::Sequence::SERIALIZED_SIZE + 1;
    // writeToFile("test.bin");
    // ASSERT_EQ(cmp.validate(), Fw::Success::FAILURE);
    // ASSERT_EVENTS_FileReadDeserializeError_SIZE(1);
    // this->clearHistory();
    // removeFile("test.bin");

    // write some more bytes after the file end
    writeToFile("test.bin");
    Os::File file;
    file.open("test.bin", Os::FileInterface::OPEN_APPEND);
    U8 extraByte[1] = {0};
    FwSizeType size = 1;
    ASSERT_EQ(file.write(extraByte, size), Os::File::OP_OK);
    file.close();
    ASSERT_EQ(tester_validate(), Fw::Success::FAILURE);
    ASSERT_EVENTS_ExtraBytesInSequence_SIZE(1);
    ASSERT_EVENTS_ExtraBytesInSequence(0, 1);
}

TEST_F(FpySequencerTester, validate_insufficientBufferSpace) {
    REQUIREMENT("FPY-SEQ-012");
    add_NO_OP();
    writeToFile("test.bin");
    // one byte too small to hold the header
    U8 data[Fpy::Header::SERIALIZED_SIZE - 1] = {0};
    tester_get_m_sequenceBuffer_ptr()->setExtBuffer(data, sizeof(data));
    tester_set_m_sequenceFilePath("test.bin");
    ASSERT_EQ(tester_validate(), Fw::Success::FAILURE);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_InsufficientBufferSpace_SIZE(1);
    ASSERT_EVENTS_InsufficientBufferSpace(0, sizeof(data), "test.bin");
    removeFile("test.bin");
}

TEST_F(FpySequencerTester, readBytes_fileReadError) {
    REQUIREMENT("FPY-SEQ-012");
    U8 data[Fpy::Header::SERIALIZED_SIZE] = {0};
    tester_get_m_sequenceBuffer_ptr()->setExtBuffer(data, sizeof(data));
    tester_set_m_sequenceFilePath("test.bin");
    // a file opened for writing only cannot be read
    Os::File file;
    ASSERT_EQ(file.open("test.bin", Os::FileInterface::OPEN_CREATE), Os::File::OP_OK);
    U8 expected[sizeof(data)] = {0};
    FwSizeType readLen = sizeof(expected);
    const Os::File::Status readStatus = file.read(expected, readLen);
    ASSERT_NE(readStatus, Os::File::OP_OK);
    ASSERT_EQ(tester_readBytes(file, sizeof(data), FpySequencer_FileReadStage::HEADER), Fw::Success::FAILURE);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_FileReadError_SIZE(1);
    ASSERT_EVENTS_FileReadError(0, FpySequencer_FileReadStage::HEADER, "test.bin", static_cast<I32>(readStatus));
    file.close();
    removeFile("test.bin");
}

TEST_F(FpySequencerTester, seqBaseDir_resolvesPath) {
    REQUIREMENT("FPY-SEQ-012");
    // a relative base dir should be prepended to the file name and the resolved
    // file should actually open and validate — m_sequenceFilePath (used by
    // tlm/events/file IO) should hold the fully resolved path
    allocMem();
    add_NO_OP();
    ASSERT_EQ(Os::FileSystem::createDirectory("seq_dir"), Os::FileSystem::Status::OP_OK);
    writeToFile("seq_dir/test.bin");

    paramSet_SEQ_BASE_DIR(Fw::ParamString("seq_dir"), Fw::ParamValid::VALID);
    paramSend_SEQ_BASE_DIR(0, 0);
    this->clearHistory();

    sendCmd_VALIDATE(0, 0, Fw::String("test.bin"));
    dispatchUntilState(State::VALIDATING);
    dispatchUntilState(State::AWAITING_CMD_RUN_VALIDATED);

    ASSERT_EQ(tester_get_m_sequenceFilePath(), Fw::String("seq_dir/test.bin"));
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_VALIDATE(), 0, Fw::CmdResponse::OK);

    removeFile("seq_dir/test.bin");
    ASSERT_EQ(Os::FileSystem::removeDirectory("seq_dir"), Os::FileSystem::Status::OP_OK);
}

TEST_F(FpySequencerTester, seqBaseDir_resolvesAbsolutePath) {
    REQUIREMENT("FPY-SEQ-012");
    // an absolute base dir should be prepended just the same, and the resolved
    // absolute path should open and validate. (the base dir must fit in the
    // SEQ_BASE_DIR param, FW_PARAM_STRING_MAX_SIZE, so use a short /tmp path)
    allocMem();
    add_NO_OP();
    const char* absBaseDir = "/tmp/fpy_seq_abs";
    const char* absFilePath = "/tmp/fpy_seq_abs/test.bin";
    ASSERT_EQ(Os::FileSystem::createDirectory(absBaseDir), Os::FileSystem::Status::OP_OK);
    writeToFile(absFilePath);

    paramSet_SEQ_BASE_DIR(Fw::ParamString(absBaseDir), Fw::ParamValid::VALID);
    paramSend_SEQ_BASE_DIR(0, 0);
    this->clearHistory();

    sendCmd_VALIDATE(0, 0, Fw::String("test.bin"));
    dispatchUntilState(State::VALIDATING);
    dispatchUntilState(State::AWAITING_CMD_RUN_VALIDATED);

    ASSERT_EQ(tester_get_m_sequenceFilePath(), Fw::String(absFilePath));
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_VALIDATE(), 0, Fw::CmdResponse::OK);

    removeFile(absFilePath);
    ASSERT_EQ(Os::FileSystem::removeDirectory(absBaseDir), Os::FileSystem::Status::OP_OK);
}

TEST_F(FpySequencerTester, seqBaseDir_emptyKeepsRawPath) {
    REQUIREMENT("FPY-SEQ-012");
    // empty base dir — m_sequenceFilePath should be the raw user-provided path
    allocMem();
    add_NO_OP();
    writeToFile("test.bin");

    paramSet_SEQ_BASE_DIR(Fw::ParamString(""), Fw::ParamValid::VALID);
    paramSend_SEQ_BASE_DIR(0, 0);
    this->clearHistory();

    sendCmd_VALIDATE(0, 0, Fw::String("test.bin"));
    dispatchUntilState(State::VALIDATING);
    dispatchUntilState(State::AWAITING_CMD_RUN_VALIDATED);

    ASSERT_EQ(tester_get_m_sequenceFilePath(), Fw::String("test.bin"));

    removeFile("test.bin");
}

TEST_F(FpySequencerTester, validate_emptySequenceFilePath) {
    REQUIREMENT("FPY-SEQ-012");
    allocMem();
    paramSet_SEQ_BASE_DIR(Fw::ParamString(""), Fw::ParamValid::VALID);
    paramSend_SEQ_BASE_DIR(0, 0);
    this->clearHistory();

    sendCmd_VALIDATE(0, 0, Fw::String(""));
    dispatchUntilState(State::VALIDATING);
    dispatchUntilState(State::IDLE);

    ASSERT_EVENTS_FileOpenError_SIZE(1);
    ASSERT_EVENTS_FileOpenError(0, "", static_cast<I32>(Os::File::INVALID_ARGUMENT));
    ASSERT_EQ(this->eventHistory_FileOpenError->at(0).errorCode, static_cast<I32>(Os::File::INVALID_ARGUMENT));
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_VALIDATE(), 0, Fw::CmdResponse::EXECUTION_ERROR);
}

TEST_F(FpySequencerTester, seqBaseDir_fileOpenLogsResolvedPath) {
    REQUIREMENT("FPY-SEQ-012");
    // a base dir that doesn't exist makes file open fail. the FileOpenError
    // event should report the fully resolved path, not the user-supplied one
    allocMem();
    paramSet_SEQ_BASE_DIR(Fw::ParamString("nonexistent_dir"), Fw::ParamValid::VALID);
    paramSend_SEQ_BASE_DIR(0, 0);
    this->clearHistory();

    sendCmd_VALIDATE(0, 0, Fw::String("test.bin"));
    dispatchUntilState(State::VALIDATING);
    dispatchUntilState(State::IDLE);

    ASSERT_EVENTS_FileOpenError_SIZE(1);
    ASSERT_EVENTS_FileOpenError(0, "nonexistent_dir/test.bin", static_cast<I32>(Os::File::DOESNT_EXIST));
}

TEST_F(FpySequencerTester, seqBaseDir_pathTooLongTruncates) {
    REQUIREMENT("FPY-SEQ-012");
    // if SEQ_BASE_DIR plus the user-supplied file name together exceed the
    // sequence file path buffer (FileNameStringSize), the resolved path gets
    // truncated. the sequencer should log SequenceFilePathTooLong so the operator
    // knows why, rather than silently acting on a wrong (truncated) path.

    // size the base dir and file name so that "<baseDir>/<fileName>" is exactly one
    // character too long for the sequence file path buffer (max strlen
    // FileNameStringSize), forcing truncation. the separator accounts for the +1:
    //   baseDirLen + 1 (separator) + fileNameLen == FileNameStringSize + 1
    const FwSizeType baseDirLen = 8;
    const FwSizeType fileNameLen = FileNameStringSize - baseDirLen;
    std::string longBaseDir(baseDirLen, 'a');
    paramSet_SEQ_BASE_DIR(Fw::ParamString(longBaseDir.c_str()), Fw::ParamValid::VALID);
    paramSend_SEQ_BASE_DIR(0, 0);
    this->clearHistory();

    // call the action directly because the command path would truncate the file
    // name to FW_CMD_STRING_MAX_SIZE before it could ever overflow.
    std::string longFileName(fileNameLen, 'b');
    FpySequencer_SequenceExecutionArgs args;
    args.set_filePath(Fw::String(longFileName.c_str()));
    tester_setSequenceFilePath(args);

    ASSERT_EVENTS_SequenceFilePathTooLong_SIZE(1);
    ASSERT_EQ(this->eventHistory_SequenceFilePathTooLong->at(0).baseDir, Fw::LogStringArg(longBaseDir.c_str()));
    // the stored path was truncated to the maximum length that fits the buffer
    ASSERT_EQ(tester_get_m_sequenceFilePath().length(), static_cast<FwSizeType>(FileNameStringSize));
}

TEST_F(FpySequencerTester, cmd_DUMP_STACK_TO_FILE_openErrorLogsDumpFileName) {
    // when the dump file fails to open, the FileOpenError event must report the
    // dump file name, not the path of the sequence currently loaded
    allocMem();
    add_PUSH_VAL<U8>(0x00);
    add_PUSH_VAL<U8>(0x11);
    add_PUSH_VAL<U8>(0x22);
    writeAndRun();

    // pause before the end so we land in RUNNING_PAUSED
    tester_get_m_breakpoint_ptr()->breakpointInUse = true;
    tester_get_m_breakpoint_ptr()->breakpointIndex = 3;
    dispatchUntilState(State::RUNNING_PAUSED);

    // make the loaded sequence path distinct from the dump path so that, if the
    // event were to (incorrectly) log m_sequenceFilePath, this test would fail
    tester_set_m_sequenceFilePath("loaded_sequence.bin");
    this->clearHistory();

    // dump into a directory that doesn't exist so the open fails
    sendCmd_DUMP_STACK_TO_FILE(0, 0, Fw::String("nonexistent_dir/dump.bin"));
    dispatchCurrentMessages(cmp);

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_DUMP_STACK_TO_FILE(), 0,
                        Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_FileOpenError_SIZE(1);
    ASSERT_EVENTS_FileOpenError(0, "nonexistent_dir/dump.bin", static_cast<I32>(Os::File::DOESNT_EXIST));
}

TEST_F(FpySequencerTester, validate_sandbox) {
    REQUIREMENT("FPY-SEQ-012");
    // with no sandbox configured, any path is allowed
    add_NO_OP();
    writeToFile("test.bin");
    U8 data[Fpy::Sequence::SERIALIZED_SIZE] = {0};
    tester_get_m_sequenceBuffer_ptr()->setExtBuffer(data, sizeof(data));
    tester_set_m_sequenceFilePath("test.bin");
    ASSERT_EQ(tester_validate(), Fw::Success::SUCCESS);
    ASSERT_EVENTS_FileOutsideSandbox_SIZE(0);

    // a sequence inside the sandbox validates normally
    cmp.configureSandbox(".");
    tester_get_m_sequenceBuffer_ptr()->resetSer();
    ASSERT_EQ(tester_validate(), Fw::Success::SUCCESS);
    ASSERT_EVENTS_FileOutsideSandbox_SIZE(0);

    // a sequence outside the sandbox is rejected before it is opened
    cmp.configureSandbox("sandbox_dir");
    tester_get_m_sequenceBuffer_ptr()->resetSer();
    this->clearHistory();
    ASSERT_EQ(tester_validate(), Fw::Success::FAILURE);
    ASSERT_EVENTS_FileOutsideSandbox_SIZE(1);
    ASSERT_EQ(this->eventHistory_FileOutsideSandbox->at(0).filePath, Fw::LogStringArg("test.bin"));
    ASSERT_EVENTS_FileOpenError_SIZE(0);

    // a ".." segment that resolves outside the sandbox is rejected too
    cmp.configureSandbox(".");
    tester_set_m_sequenceFilePath("../test.bin");
    this->clearHistory();
    ASSERT_EQ(tester_validate(), Fw::Success::FAILURE);
    ASSERT_EVENTS_FileOutsideSandbox_SIZE(1);
    ASSERT_EVENTS_FileOpenError_SIZE(0);
    removeFile("test.bin");
}

TEST_F(FpySequencerTester, cmd_DUMP_STACK_TO_FILE_sandbox) {
    // DUMP_STACK_TO_FILE writes a file named by the command; outside the sandbox it is
    // rejected before the file is opened
    allocMem();
    add_PUSH_VAL<U8>(0x00);
    add_PUSH_VAL<U8>(0x11);
    add_PUSH_VAL<U8>(0x22);
    writeAndRun();

    // pause before the end so we land in RUNNING_PAUSED
    tester_get_m_breakpoint_ptr()->breakpointInUse = true;
    tester_get_m_breakpoint_ptr()->breakpointIndex = 3;
    dispatchUntilState(State::RUNNING_PAUSED);

    cmp.configureSandbox(".");
    removeFile("../sandbox_dump.bin");
    this->clearHistory();
    sendCmd_DUMP_STACK_TO_FILE(0, 0, Fw::String("../sandbox_dump.bin"));
    dispatchCurrentMessages(cmp);

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_DUMP_STACK_TO_FILE(), 0,
                        Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_FileOutsideSandbox_SIZE(1);
    ASSERT_EQ(this->eventHistory_FileOutsideSandbox->at(0).filePath, Fw::LogStringArg("../sandbox_dump.bin"));
    ASSERT_EVENTS_FileOpenError_SIZE(0);
    Os::File outputFile;
    ASSERT_NE(outputFile.open("../sandbox_dump.bin", Os::FileInterface::Mode::OPEN_READ), Os::File::Status::OP_OK)
        << "Dump file outside the sandbox must not be created";

    // inside the sandbox the dump still succeeds
    this->clearHistory();
    sendCmd_DUMP_STACK_TO_FILE(0, 0, Fw::String("sandbox_dump.bin"));
    dispatchCurrentMessages(cmp);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_DUMP_STACK_TO_FILE(), 0, Fw::CmdResponse::OK);
    ASSERT_EVENTS_FileOutsideSandbox_SIZE(0);
    removeFile("sandbox_dump.bin");
}

TEST_F(FpySequencerTester, prmSeqBaseDirTlm) {
    // setting the param should emit the telemetry channel via parameterUpdated
    Fw::ParamString val("/seq");
    paramSet_SEQ_BASE_DIR(val, Fw::ParamValid::VALID);
    paramSend_SEQ_BASE_DIR(0, 0);

    ASSERT_TLM_PRM_SEQ_BASE_DIR_SIZE(1);
    ASSERT_TLM_PRM_SEQ_BASE_DIR(0, val.toChar());
}

TEST_F(FpySequencerTester, allocateBuffer) {
    Fw::MallocAllocator alloc;
    cmp.allocateBuffer(0, alloc, 100);
    ASSERT_NE(tester_get_m_sequenceBuffer_ptr()->getBuffAddr(), nullptr);
    ASSERT_EQ(tester_get_m_sequenceBuffer_ptr()->getCapacity(), 100);
    cmp.deallocateBuffer(alloc);
    ASSERT_EQ(tester_get_m_sequenceBuffer_ptr()->getBuffAddr(), nullptr);
    ASSERT_EQ(tester_get_m_sequenceBuffer_ptr()->getCapacity(), 0);
}

// caught a bug
TEST_F(FpySequencerTester, dispatchStatement) {
    REQUIREMENT("FPY-SEQ-021");
    Fw::Time time(123, 123);
    setTestTime(time);

    add_NO_OP();
    *(tester_get_m_sequenceObj_ptr()) = seq;
    Signal result = tester_dispatchStatement();
    ASSERT_EQ(result, Signal::result_dispatchStatement_success);
    ASSERT_EQ(tester_get_m_runtime_ptr()->currentStatementOpcode, Fpy::DirectiveId::NO_OP);
    ASSERT_EQ(tester_get_m_runtime_ptr()->currentStatementDispatchTime, time);
    ASSERT_EQ(tester_get_m_statementsDispatched(), 1);
    // try dispatching again, should fail cuz no more stmts
    result = tester_dispatchStatement();
    ASSERT_EQ(result, Signal::result_dispatchStatement_noMoreStatements);
    ASSERT_EQ(tester_get_m_statementsDispatched(), 1);
    // reset counter, try dispatching a bad statement
    // TODO can't figure out how to do this without triggering compiler warning
    // cmp.m_runtime.nextStatementIndex = 0;
    // cmp.m_sequenceObj.get_statements()[0].set_opCode(reinterpret_cast<Svc::Fpy::DirectiveId::T>(200));
    // result = cmp.dispatchStatement();
    // ASSERT_EQ(result, Signal::result_dispatchStatement_failure);

    clearSeq();
    time = Fw::Time(456, 123);
    setTestTime(time);
    // okay try adding a command
    add_CONST_CMD(123);
    *(tester_get_m_sequenceObj_ptr()) = seq;
    tester_get_m_runtime_ptr()->nextStatementIndex = 0;
    result = tester_dispatchStatement();
    ASSERT_EQ(result, Signal::result_dispatchStatement_success);
    ASSERT_EQ(tester_get_m_runtime_ptr()->currentStatementOpcode, Fpy::DirectiveId::CONST_CMD);
    ASSERT_EQ(tester_get_m_runtime_ptr()->currentCmdOpcode, 123);
    ASSERT_EQ(tester_get_m_runtime_ptr()->currentStatementDispatchTime, time);

    tester_get_m_runtime_ptr()->nextStatementIndex =
        tester_get_m_sequenceObj_ptr()->get_header().get_statementCount() + 1;
    ASSERT_DEATH_IF_SUPPORTED(tester_dispatchStatement(), "Assert: ");
}

// caught one bug
TEST_F(FpySequencerTester, deserialize_waitRel) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer::DirectiveUnion actual;
    FpySequencer_WaitRelDirective waitRel;
    add_WAIT_REL();
    Fw::Success result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
    ASSERT_EQ(actual.waitRel, waitRel);
    // write some junk after buf, make sure it fails
    seq.get_statements()[0].get_argBuf().serializeFrom(123);
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    ASSERT_NO_FATAL_FAILURE(assertDirectiveDeserializeError(
        seq.get_statements()[0], Fw::SerializeStatus::FW_DESERIALIZE_SIZE_MISMATCH, sizeof(I32)));
    this->clearHistory();
    // clear args, make sure it succeeds
    seq.get_statements()[0].get_argBuf().resetSer();
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
    ASSERT_EVENTS_DirectiveDeserializeError_SIZE(0);
}
TEST_F(FpySequencerTester, deserialize_waitAbs) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer::DirectiveUnion actual;
    FpySequencer_WaitAbsDirective waitAbs;
    add_WAIT_ABS(waitAbs);
    Fw::Success result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
    ASSERT_EQ(actual.waitAbs, waitAbs);
    // write some junk after buf, make sure it fails
    seq.get_statements()[0].get_argBuf().serializeFrom(123);
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    ASSERT_NO_FATAL_FAILURE(assertDirectiveDeserializeError(
        seq.get_statements()[0], Fw::SerializeStatus::FW_DESERIALIZE_SIZE_MISMATCH, sizeof(I32)));
    this->clearHistory();
    // clear args, make sure it fails
    seq.get_statements()[0].get_argBuf().resetSer();
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
    ASSERT_EVENTS_DirectiveDeserializeError_SIZE(0);
}

TEST_F(FpySequencerTester, deserialize_errorReportsStatementIndex) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer::DirectiveUnion actual;
    add_GOTO(FpySequencer_GotoDirective(123));
    seq.get_statements()[0].get_argBuf().resetSer();
    // the statement being dispatched is the one before nextStatementIndex
    tester_get_m_runtime_ptr()->nextStatementIndex = 5;
    ASSERT_EQ(tester_deserializeDirective(seq.get_statements()[0], actual), Fw::Success::FAILURE);
    ASSERT_NO_FATAL_FAILURE(assertDirectiveDeserializeError(seq.get_statements()[0],
                                                            Fw::SerializeStatus::FW_DESERIALIZE_BUFFER_EMPTY, 0, 4));
}

TEST_F(FpySequencerTester, deserialize_goto) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer::DirectiveUnion actual;
    FpySequencer_GotoDirective gotoDir(123);
    add_GOTO(gotoDir);
    Fw::Success result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
    ASSERT_EQ(actual.gotoDirective, gotoDir);
    // write some junk after buf, make sure it fails
    seq.get_statements()[0].get_argBuf().serializeFrom(123);
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    // the arguments deserialize, the bytes after them are what fails
    ASSERT_NO_FATAL_FAILURE(
        assertDirectiveDeserializeError(seq.get_statements()[0], Fw::SerializeStatus::FW_SERIALIZE_OK, sizeof(I32)));
    this->clearHistory();
    // clear args, make sure it fails
    seq.get_statements()[0].get_argBuf().resetSer();
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    ASSERT_NO_FATAL_FAILURE(
        assertDirectiveDeserializeError(seq.get_statements()[0], Fw::SerializeStatus::FW_DESERIALIZE_BUFFER_EMPTY, 0));
}

TEST_F(FpySequencerTester, deserialize_if) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer::DirectiveUnion actual;
    FpySequencer_IfDirective ifDir(123);
    add_IF(ifDir);
    Fw::Success result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
    ASSERT_EQ(actual.ifDirective, ifDir);
    // write some junk after buf, make sure it fails
    seq.get_statements()[0].get_argBuf().serializeFrom(123);
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    // the arguments deserialize, the bytes after them are what fails
    ASSERT_NO_FATAL_FAILURE(
        assertDirectiveDeserializeError(seq.get_statements()[0], Fw::SerializeStatus::FW_SERIALIZE_OK, sizeof(I32)));
    this->clearHistory();
    // clear args, make sure it fails
    seq.get_statements()[0].get_argBuf().resetSer();
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    ASSERT_NO_FATAL_FAILURE(
        assertDirectiveDeserializeError(seq.get_statements()[0], Fw::SerializeStatus::FW_DESERIALIZE_BUFFER_EMPTY, 0));
}

TEST_F(FpySequencerTester, deserialize_noOp) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer::DirectiveUnion actual;
    FpySequencer_NoOpDirective noOp;
    add_NO_OP();
    Fw::Success result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
    ASSERT_EQ(actual.noOp, noOp);
    // write some junk after buf, make sure it fails
    seq.get_statements()[0].get_argBuf().serializeFrom(123);
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    ASSERT_NO_FATAL_FAILURE(assertDirectiveDeserializeError(
        seq.get_statements()[0], Fw::SerializeStatus::FW_DESERIALIZE_SIZE_MISMATCH, sizeof(I32)));
    this->clearHistory();
    // clear args, should succeed
    seq.get_statements()[0].get_argBuf().resetSer();
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
}

TEST_F(FpySequencerTester, deserialize_pushTlmVal) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer::DirectiveUnion actual;
    FpySequencer_PushTlmValDirective dir(123);
    add_PUSH_TLM_VAL(dir);
    Fw::Success result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
    ASSERT_EQ(actual.pushTlmVal, dir);
    // write some junk after buf, make sure it fails
    seq.get_statements()[0].get_argBuf().serializeFrom(123);
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    // the arguments deserialize, the bytes after them are what fails
    ASSERT_NO_FATAL_FAILURE(
        assertDirectiveDeserializeError(seq.get_statements()[0], Fw::SerializeStatus::FW_SERIALIZE_OK, sizeof(I32)));
    this->clearHistory();
    // clear args, make sure it fails
    seq.get_statements()[0].get_argBuf().resetSer();
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    ASSERT_NO_FATAL_FAILURE(
        assertDirectiveDeserializeError(seq.get_statements()[0], Fw::SerializeStatus::FW_DESERIALIZE_BUFFER_EMPTY, 0));
}

TEST_F(FpySequencerTester, deserialize_pushTlmValAndTime) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer::DirectiveUnion actual;
    FpySequencer_PushTlmValAndTimeDirective dir(123);
    add_PUSH_TLM_VAL_AND_TIME(dir);
    Fw::Success result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
    ASSERT_EQ(actual.pushTlmValAndTime, dir);
    // write some junk after buf, make sure it fails
    seq.get_statements()[0].get_argBuf().serializeFrom(123);
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    // the arguments deserialize, the bytes after them are what fails
    ASSERT_NO_FATAL_FAILURE(
        assertDirectiveDeserializeError(seq.get_statements()[0], Fw::SerializeStatus::FW_SERIALIZE_OK, sizeof(I32)));
    this->clearHistory();
    // clear args, make sure it fails
    seq.get_statements()[0].get_argBuf().resetSer();
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    ASSERT_NO_FATAL_FAILURE(
        assertDirectiveDeserializeError(seq.get_statements()[0], Fw::SerializeStatus::FW_DESERIALIZE_BUFFER_EMPTY, 0));
}

TEST_F(FpySequencerTester, deserialize_pushPrm) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer::DirectiveUnion actual;
    FpySequencer_PushPrmDirective dir(123);
    add_PUSH_PRM(dir);
    Fw::Success result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
    ASSERT_EQ(actual.pushPrm, dir);
    // write some junk after buf, make sure it fails
    seq.get_statements()[0].get_argBuf().serializeFrom(123);
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    // the arguments deserialize, the bytes after them are what fails
    ASSERT_NO_FATAL_FAILURE(
        assertDirectiveDeserializeError(seq.get_statements()[0], Fw::SerializeStatus::FW_SERIALIZE_OK, sizeof(I32)));
    this->clearHistory();
    // clear args, make sure it fails
    seq.get_statements()[0].get_argBuf().resetSer();
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    ASSERT_NO_FATAL_FAILURE(
        assertDirectiveDeserializeError(seq.get_statements()[0], Fw::SerializeStatus::FW_DESERIALIZE_BUFFER_EMPTY, 0));
}

TEST_F(FpySequencerTester, deserialize_stackOp) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer::DirectiveUnion actual;
    FpySequencer_StackOpDirective dir(Fpy::DirectiveId::AND);
    add_STACK_OP(Fpy::DirectiveId::AND);
    Fw::Success result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
    ASSERT_EQ(actual.stackOp, dir);
    // write some junk after buf, make sure it fails
    seq.get_statements()[0].get_argBuf().serializeFrom(123);
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    // caught two bugs (one here, and it reminded me of this somewhere else)
    ASSERT_EQ(result, Fw::Success::FAILURE);
    ASSERT_NO_FATAL_FAILURE(assertDirectiveDeserializeError(
        seq.get_statements()[0], Fw::SerializeStatus::FW_DESERIALIZE_SIZE_MISMATCH, sizeof(I32)));
    this->clearHistory();
    // clear args, make sure it succeeds
    seq.get_statements()[0].get_argBuf().resetSer();
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
    ASSERT_EVENTS_DirectiveDeserializeError_SIZE(0);
}

TEST_F(FpySequencerTester, deserialize_exit) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer::DirectiveUnion actual;
    FpySequencer_ExitDirective dir;
    add_EXIT();
    Fw::Success result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
    ASSERT_EQ(actual.exit, dir);
    // write some junk after buf, make sure it fails
    seq.get_statements()[0].get_argBuf().serializeFrom(123);
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    ASSERT_NO_FATAL_FAILURE(assertDirectiveDeserializeError(
        seq.get_statements()[0], Fw::SerializeStatus::FW_DESERIALIZE_SIZE_MISMATCH, sizeof(I32)));
    this->clearHistory();
    // clear args, make sure it succeeds
    seq.get_statements()[0].get_argBuf().resetSer();
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
    ASSERT_EVENTS_DirectiveDeserializeError_SIZE(0);
}

TEST_F(FpySequencerTester, deserialize_discard) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer::DirectiveUnion actual;
    FpySequencer_DiscardDirective dir(123);
    add_DISCARD(dir);
    Fw::Success result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
    ASSERT_EQ(actual.discard, dir);
    // write some junk after buf, make sure it fails
    seq.get_statements()[0].get_argBuf().serializeFrom(123);
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    // the arguments deserialize, the bytes after them are what fails
    ASSERT_NO_FATAL_FAILURE(
        assertDirectiveDeserializeError(seq.get_statements()[0], Fw::SerializeStatus::FW_SERIALIZE_OK, sizeof(I32)));
    this->clearHistory();
    // clear args, make sure it fails
    seq.get_statements()[0].get_argBuf().resetSer();
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    ASSERT_NO_FATAL_FAILURE(
        assertDirectiveDeserializeError(seq.get_statements()[0], Fw::SerializeStatus::FW_DESERIALIZE_BUFFER_EMPTY, 0));
}

TEST_F(FpySequencerTester, deserialize_stackCmd) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer::DirectiveUnion actual;
    FpySequencer_StackCmdDirective dir(123);
    add_STACK_CMD(dir);
    Fw::Success result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
    ASSERT_EQ(actual.stackCmd, dir);
    // write some junk after buf, make sure it fails
    seq.get_statements()[0].get_argBuf().serializeFrom(123);
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    // the arguments deserialize, the bytes after them are what fails
    ASSERT_NO_FATAL_FAILURE(
        assertDirectiveDeserializeError(seq.get_statements()[0], Fw::SerializeStatus::FW_SERIALIZE_OK, sizeof(I32)));
    this->clearHistory();
    // clear args, make sure it fails
    seq.get_statements()[0].get_argBuf().resetSer();
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    ASSERT_NO_FATAL_FAILURE(
        assertDirectiveDeserializeError(seq.get_statements()[0], Fw::SerializeStatus::FW_DESERIALIZE_BUFFER_EMPTY, 0));
}

TEST_F(FpySequencerTester, deserialize_setSeed) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer::DirectiveUnion actual;
    FpySequencer_SetSeedDirective dir;
    add_SET_SEED();
    Fw::Success result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
    ASSERT_EQ(actual.setSeed, dir);
    // write some junk after buf, make sure it fails
    seq.get_statements()[0].get_argBuf().serializeFrom(123);
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    ASSERT_NO_FATAL_FAILURE(assertDirectiveDeserializeError(
        seq.get_statements()[0], Fw::SerializeStatus::FW_DESERIALIZE_SIZE_MISMATCH, sizeof(I32)));
    this->clearHistory();
    // clear args, make sure it succeeds
    seq.get_statements()[0].get_argBuf().resetSer();
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
    ASSERT_EVENTS_DirectiveDeserializeError_SIZE(0);
}

TEST_F(FpySequencerTester, deserialize_pushRand) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer::DirectiveUnion actual;
    FpySequencer_PushRandDirective dir;
    add_PUSH_RAND();
    Fw::Success result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
    ASSERT_EQ(actual.pushRand, dir);
    // write some junk after buf, make sure it fails
    seq.get_statements()[0].get_argBuf().serializeFrom(123);
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    ASSERT_NO_FATAL_FAILURE(assertDirectiveDeserializeError(
        seq.get_statements()[0], Fw::SerializeStatus::FW_DESERIALIZE_SIZE_MISMATCH, sizeof(I32)));
    this->clearHistory();
    // clear args, make sure it succeeds
    seq.get_statements()[0].get_argBuf().resetSer();
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
    ASSERT_EVENTS_DirectiveDeserializeError_SIZE(0);
}

TEST_F(FpySequencerTester, deserialize_memCmp) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer::DirectiveUnion actual;
    FpySequencer_MemCmpDirective dir(123);
    add_MEMCMP(dir);
    Fw::Success result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
    ASSERT_EQ(actual.memCmp, dir);
    // write some junk after buf, make sure it fails
    seq.get_statements()[0].get_argBuf().serializeFrom(123);
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    // the arguments deserialize, the bytes after them are what fails
    ASSERT_NO_FATAL_FAILURE(
        assertDirectiveDeserializeError(seq.get_statements()[0], Fw::SerializeStatus::FW_SERIALIZE_OK, sizeof(I32)));
    this->clearHistory();
    // clear args, make sure it fails
    seq.get_statements()[0].get_argBuf().resetSer();
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    ASSERT_NO_FATAL_FAILURE(
        assertDirectiveDeserializeError(seq.get_statements()[0], Fw::SerializeStatus::FW_DESERIALIZE_BUFFER_EMPTY, 0));
}

TEST_F(FpySequencerTester, deserialize_getField) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer::DirectiveUnion actual;
    FpySequencer_GetFieldDirective dir(123, 123);
    add_GET_FIELD(dir);
    Fw::Success result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
    ASSERT_EQ(actual.getField, dir);
    // write some junk after buf, make sure it fails
    seq.get_statements()[0].get_argBuf().serializeFrom(123);
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    // the arguments deserialize, the bytes after them are what fails
    ASSERT_NO_FATAL_FAILURE(
        assertDirectiveDeserializeError(seq.get_statements()[0], Fw::SerializeStatus::FW_SERIALIZE_OK, sizeof(I32)));
    this->clearHistory();
    // clear args, make sure it fails
    seq.get_statements()[0].get_argBuf().resetSer();
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    ASSERT_NO_FATAL_FAILURE(
        assertDirectiveDeserializeError(seq.get_statements()[0], Fw::SerializeStatus::FW_DESERIALIZE_BUFFER_EMPTY, 0));
}

TEST_F(FpySequencerTester, deserialize_storeRel) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer::DirectiveUnion actual;
    FpySequencer_StoreRelDirective dir(123);
    add_STORE_REL(dir);
    Fw::Success result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
    ASSERT_EQ(actual.storeRel, dir);
    // write some junk after buf, make sure it fails
    seq.get_statements()[0].get_argBuf().serializeFrom(123);
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    // the arguments deserialize, the bytes after them are what fails
    ASSERT_NO_FATAL_FAILURE(
        assertDirectiveDeserializeError(seq.get_statements()[0], Fw::SerializeStatus::FW_SERIALIZE_OK, sizeof(I32)));
    this->clearHistory();
    // clear args, make sure it fails
    seq.get_statements()[0].get_argBuf().resetSer();
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    ASSERT_NO_FATAL_FAILURE(
        assertDirectiveDeserializeError(seq.get_statements()[0], Fw::SerializeStatus::FW_DESERIALIZE_BUFFER_EMPTY, 0));
}

TEST_F(FpySequencerTester, deserialize_peek) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer::DirectiveUnion actual;
    FpySequencer_PeekDirective dir(0);
    add_PEEK(dir);
    Fw::Success result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
    ASSERT_EQ(actual.peek, dir);
    // write some junk after buf, make sure it fails
    seq.get_statements()[0].get_argBuf().serializeFrom(123);
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    ASSERT_NO_FATAL_FAILURE(assertDirectiveDeserializeError(
        seq.get_statements()[0], Fw::SerializeStatus::FW_DESERIALIZE_SIZE_MISMATCH, sizeof(I32)));
    this->clearHistory();
    // clear args, make sure it succeeds
    seq.get_statements()[0].get_argBuf().resetSer();
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
    ASSERT_EVENTS_DirectiveDeserializeError_SIZE(0);
}

TEST_F(FpySequencerTester, deserialize_popEvent) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer::DirectiveUnion actual;
    FpySequencer_PopEventDirective popEvent;
    add_POP_EVENT();
    Fw::Success result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
    ASSERT_EQ(actual.popEvent, popEvent);
    // write some junk after buf, make sure it fails
    seq.get_statements()[0].get_argBuf().serializeFrom(123);
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    ASSERT_NO_FATAL_FAILURE(assertDirectiveDeserializeError(
        seq.get_statements()[0], Fw::SerializeStatus::FW_DESERIALIZE_SIZE_MISMATCH, sizeof(I32)));
    this->clearHistory();
    // clear args, should succeed
    seq.get_statements()[0].get_argBuf().resetSer();
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
}

TEST_F(FpySequencerTester, deserialize_popSerializable) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer::DirectiveUnion actual;
    FpySequencer_PopSerializableDirective popSerializable(0, 4);
    add_POP_SERIALIZABLE(popSerializable);
    Fw::Success result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::SUCCESS);
    ASSERT_EQ(actual.popSerializable, popSerializable);
    // write some junk after buf, make sure it fails
    seq.get_statements()[0].get_argBuf().serializeFrom(123);
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    // the arguments deserialize, the bytes after them are what fails
    ASSERT_NO_FATAL_FAILURE(
        assertDirectiveDeserializeError(seq.get_statements()[0], Fw::SerializeStatus::FW_SERIALIZE_OK, sizeof(I32)));
    this->clearHistory();
    // clear args, make sure it fails
    seq.get_statements()[0].get_argBuf().resetSer();
    result = tester_deserializeDirective(seq.get_statements()[0], actual);
    ASSERT_EQ(result, Fw::Success::FAILURE);
    ASSERT_NO_FATAL_FAILURE(
        assertDirectiveDeserializeError(seq.get_statements()[0], Fw::SerializeStatus::FW_DESERIALIZE_BUFFER_EMPTY, 0));
}

// caught a bug
TEST_F(FpySequencerTester, checkTimers) {
    REQUIREMENT("FPY-SEQ-007");
    REQUIREMENT("FPY-SEQ-021");
    allocMem();
    add_PUSH_VAL<U32>(10);
    add_PUSH_VAL<U32>(0);
    add_WAIT_REL();
    writeToFile("test.bin");
    sendCmd_RUN(0, 0, Fw::String("test.bin"), BlockState::BLOCK);
    Fw::Time time(0, 0);
    setTestTime(time);
    dispatchUntilState(State::RUNNING_SLEEPING);

    time = Fw::Time(5, 0);
    setTestTime(time);
    invoke_to_checkTimers(0, 0);
    dispatchCurrentMessages(cmp);
    // should not leave sleep
    ASSERT_EQ(this->tester_getState(), State::RUNNING_SLEEPING);

    time = Fw::Time(10, 0);
    setTestTime(time);
    invoke_to_checkTimers(0, 0);
    // should leave sleep
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_RUN(), 0, Fw::CmdResponse::OK);
    clearHistory();

    // okay now make sure it also works for checking timeout
    paramSet_STATEMENT_TIMEOUT_SECS(5, Fw::ParamValid::VALID);
    paramSend_STATEMENT_TIMEOUT_SECS(0, 0);
    clearHistory();

    sendCmd_RUN(0, 0, Fw::String("test.bin"), BlockState::BLOCK);
    dispatchUntilState(State::RUNNING_SLEEPING);
    time = Fw::Time(12, 0);
    setTestTime(time);
    invoke_to_checkTimers(0, 0);
    dispatchCurrentMessages(cmp);
    // should not leave sleep
    ASSERT_EQ(this->tester_getState(), State::RUNNING_SLEEPING);
    time = Fw::Time(15, 0);
    setTestTime(time);
    invoke_to_checkTimers(0, 0);
    dispatchUntilState(State::IDLE);
    // timed out, should give exec error
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_RUN(), 0, Fw::CmdResponse::EXECUTION_ERROR);
}

TEST_F(FpySequencerTester, ping) {
    invoke_to_pingIn(0, 0);
    this->tester_doDispatch();
    ASSERT_from_pingOut_SIZE(1);
}

TEST_F(FpySequencerTester, cmdResponse) {
    REQUIREMENT("FPY-SEQ-013");
    REQUIREMENT("FPY-SEQ-021");
    invoke_to_cmdResponseIn(0, 0, 0, Fw::CmdResponse::OK);
    this->tester_doDispatch();
    ASSERT_EVENTS_CmdResponseWhileNotRunningSequence_SIZE(1);
    ASSERT_EVENTS_CmdResponseWhileNotRunningSequence(0, static_cast<I32>(State::IDLE), 0, Fw::CmdResponse::OK);
    clearHistory();

    allocMem();
    add_CONST_CMD(123);
    writeToFile("test.bin");
    tester_set_m_sequencesStarted(255);
    tester_set_m_statementsDispatched(255);
    sendCmd_RUN(0, 0, Fw::String("test.bin"), BlockState::BLOCK);
    dispatchUntilState(State::RUNNING_AWAITING_STATEMENT_RESPONSE);
    // once we're here, we should have just added the cmd dir to the queue
    this->tester_doDispatch();
    // dispatch once more to execute the cmd dir, sending out the command

    // should be 256 for seq idx and 256 for cmd idx
    invoke_to_cmdResponseIn(0, 123, 0x01000100, Fw::CmdResponse::OK);
    // should be successful
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_RUN(), 0, Fw::CmdResponse::OK);
    clearHistory();
    // let's try that again but with a command that fails
    tester_set_m_sequencesStarted(255);
    tester_set_m_statementsDispatched(255);
    sendCmd_RUN(0, 0, Fw::String("test.bin"), BlockState::BLOCK);
    dispatchUntilState(State::RUNNING_AWAITING_STATEMENT_RESPONSE);

    invoke_to_cmdResponseIn(0, 123, 0x010000FF, Fw::CmdResponse::EXECUTION_ERROR);
    dispatchUntilState(State::IDLE);
    // should fail seq
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_RUN(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    clearHistory();

    tester_set_m_sequencesStarted(255);
    tester_set_m_statementsDispatched(255);
    sendCmd_RUN(0, 0, Fw::String("test.bin"), BlockState::BLOCK);
    dispatchUntilState(State::RUNNING_AWAITING_STATEMENT_RESPONSE);
    // send wrong cmd uid
    // should be 256 for seq idx and 256 for cmd idx
    // but we're gonna send 255 for seq idx and 256 for cmd idx
    invoke_to_cmdResponseIn(0, 123, 0x00FF0100, Fw::CmdResponse::OK);
    // should fail on seq idx, but should stay in running
    dispatchCurrentMessages(cmp);
    ASSERT_EQ(this->tester_getState(), State::RUNNING_AWAITING_STATEMENT_RESPONSE);

    // okay now send right seq idx but wrong cmd idx
    invoke_to_cmdResponseIn(0, 123, 0x01000101, Fw::CmdResponse::OK);
    // should fail on cmd idx and go back to IDLE
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_RUN(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    clearHistory();

    // okay now have a command response come in from this seq
    // while sleeping (coding err)
    clearSeq();
    add_PUSH_VAL<U32>(10);
    add_PUSH_VAL<U32>(0);
    add_WAIT_REL();
    add_CONST_CMD(123);
    writeToFile("test.bin");
    tester_set_m_sequencesStarted(255);
    tester_set_m_statementsDispatched(255);
    sendCmd_RUN(0, 0, Fw::String("test.bin"), BlockState::BLOCK);
    dispatchUntilState(State::RUNNING_SLEEPING);
    invoke_to_cmdResponseIn(0, 123, 0x01000100, Fw::CmdResponse::OK);
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_RUN(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    clearHistory();

    // okay now have the wrong opcode come in
    clearSeq();
    add_CONST_CMD(123);
    writeToFile("test.bin");
    tester_set_m_sequencesStarted(255);
    tester_set_m_statementsDispatched(255);
    sendCmd_RUN(0, 0, Fw::String("test.bin"), BlockState::BLOCK);
    dispatchUntilState(State::RUNNING_AWAITING_STATEMENT_RESPONSE);
    invoke_to_cmdResponseIn(0, 456, 0x01000100, Fw::CmdResponse::OK);
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_RUN(), 0, Fw::CmdResponse::EXECUTION_ERROR);
}

TEST_F(FpySequencerTester, tlmWrite) {
    invoke_to_tlmWrite(0, 0);
    this->tester_doDispatch();
    // make sure that all tlm is written every call
    ASSERT_TLM_SIZE(20);
}

TEST_F(FpySequencerTester, tlmWriteSingleMessageOnQueue) {
    // repeated calls before the queue is serviced collapse into one message
    invoke_to_tlmWrite(0, 0);
    invoke_to_tlmWrite(0, 0);
    invoke_to_tlmWrite(0, 0);
    ASSERT_EQ(tester_getMessagesAvailable(), 1);
    this->tester_doDispatch();
    ASSERT_EQ(tester_getMessagesAvailable(), 0);
    ASSERT_TLM_SIZE(20);
    // once serviced, the next call enqueues again
    tester_get_m_tlm_ptr()->statementsFailed++;
    invoke_to_tlmWrite(0, 0);
    ASSERT_EQ(tester_getMessagesAvailable(), 1);
    this->tester_doDispatch();
    ASSERT_EQ(tester_getMessagesAvailable(), 0);
    ASSERT_TLM_StatementsFailed_SIZE(2);
}

TEST_F(FpySequencerTester, checkTimersSingleMessageOnQueue) {
    REQUIREMENT("FPY-SEQ-007");
    REQUIREMENT("FPY-SEQ-021");
    allocMem();
    add_PUSH_VAL<U32>(10);
    add_PUSH_VAL<U32>(0);
    add_WAIT_REL();
    writeToFile("test.bin");
    sendCmd_RUN(0, 0, Fw::String("test.bin"), BlockState::BLOCK);
    Fw::Time time(0, 0);
    setTestTime(time);
    dispatchUntilState(State::RUNNING_SLEEPING);
    tester_dispatchAllMessages();
    ASSERT_EQ(this->tester_getState(), State::RUNNING_SLEEPING);

    // repeated calls before the queue is serviced collapse into one message
    invoke_to_checkTimers(0, 0);
    invoke_to_checkTimers(0, 0);
    invoke_to_checkTimers(0, 0);
    ASSERT_EQ(tester_getMessagesAvailable(), 1);
    // servicing it sends a single checkTimersIn signal to the state machine
    this->tester_doDispatch();
    ASSERT_EQ(tester_getMessagesAvailable(), 1);
    tester_dispatchAllMessages();
    // should not leave sleep
    ASSERT_EQ(this->tester_getState(), State::RUNNING_SLEEPING);

    // once serviced, the next call enqueues again and is acted on
    time = Fw::Time(10, 0);
    setTestTime(time);
    invoke_to_checkTimers(0, 0);
    ASSERT_EQ(tester_getMessagesAvailable(), 1);
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, Svc::FpySequencerTester::get_OPCODE_RUN(), 0, Fw::CmdResponse::OK);
}

TEST_F(FpySequencerTester, seqRunIn) {
    REQUIREMENT("FPY-SEQ-012");
    allocMem();
    add_NO_OP();
    writeToFile("test.bin");

    Svc::SeqArgs emptyArgs;
    invoke_to_seqRunIn(0, Fw::String("test.bin"), emptyArgs);
    this->tester_doDispatch();
    dispatchUntilState(State::VALIDATING);
    dispatchUntilState(State::RUNNING_AWAITING_STATEMENT_RESPONSE);
    dispatchUntilState(State::IDLE);

    ASSERT_from_seqStartOut_SIZE(1);
    ASSERT_from_seqStartOut(0, Fw::String("test.bin"), Svc::SeqArgs(0, 0));
    ASSERT_from_seqDoneOut_SIZE(1);
    ASSERT_from_seqDoneOut(0, 0, 0, Fw::CmdResponse::OK);

    this->clearHistory();

    // try running while already running
    this->tester_setState(State::RUNNING_DISPATCH_STATEMENT);
    invoke_to_seqRunIn(0, Fw::String("test.bin"), emptyArgs);
    // dispatch cmd
    this->tester_doDispatch();
    ASSERT_EVENTS_InvalidSeqRunCall_SIZE(1);
    ASSERT_EVENTS_InvalidSeqRunCall(0, static_cast<I32>(State::RUNNING_DISPATCH_STATEMENT));
    removeFile("test.bin");
}

TEST_F(FpySequencerTester, seqCancelIn) {
    this->tester_setState(State::IDLE);
    this->invoke_to_seqCancelIn(0);
    this->tester_doDispatch();
    // should fail if we're in IDLE
    ASSERT_EVENTS_InvalidSeqCancelCall_SIZE(1);
    ASSERT_EVENTS_InvalidSeqCancelCall(0, static_cast<I32>(State::IDLE));

    dispatchCurrentMessages(cmp);
    ASSERT_EQ(this->tester_getState(), State::IDLE);

    this->clearHistory();
    this->tester_setState(State::RUNNING_SLEEPING);
    tester_set_m_sequenceFilePath("test.bin");
    this->invoke_to_seqCancelIn(0);
    this->tester_doDispatch();
    // should go back to idle
    dispatchUntilState(State::IDLE);
    ASSERT_EVENTS_SequenceCancelled_SIZE(1);
    ASSERT_EVENTS_SequenceCancelled(0, "test.bin");
    ASSERT_from_seqDoneOut(0, 0, 0, Fw::CmdResponse::EXECUTION_ERROR);
}

TEST_F(FpySequencerTester, seqRunInArgs) {
    REQUIREMENT("FPY-SEQ-011");
    REQUIREMENT("FPY-SEQ-014");
    allocMem();
    addArgumentSpec("arg1", "U32", sizeof(U32));
    addArgumentSpec("arg2", "U32", sizeof(U32));
    add_LOAD_REL(0, sizeof(U32));  // Load first arg (U32 at offset 0) - duplicates it on stack
    add_LOAD_REL(4, sizeof(U32));  // Load second arg (U32 at offset 4) - duplicates it on stack
    add_DISCARD(16);               // Discard all: 2 loaded copies + 2 original args
    writeToFile("test.bin");

    // Pass two U32 args: 10 and 20
    Svc::SeqArgs args{0, 0};
    Fw::ExternalSerializeBuffer argBuf(args.get_buffer(), SequenceArgumentsMaxSize);
    U32 arg1 = 10, arg2 = 20;
    ASSERT_EQ(argBuf.serializeFrom(arg1), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(argBuf.serializeFrom(arg2), Fw::FW_SERIALIZE_OK);
    args.set_size(argBuf.getSize());

    invoke_to_seqRunIn(0, Fw::String("test.bin"), args);
    dispatchUntilState(State::VALIDATING);
    ASSERT_EQ(tester_get_m_sequencesStarted(), 0);
    ASSERT_EQ(tester_get_m_statementsDispatched(), 0);
    dispatchUntilState(State::RUNNING_AWAITING_STATEMENT_RESPONSE);
    ASSERT_from_seqStartOut_SIZE(1);
    ASSERT_EQ(tester_get_m_sequencesStarted(), 1);

    // Verify both args are on stack (8 bytes)
    auto* runtime = tester_get_m_runtime_ptr();
    ASSERT_EQ(runtime->stack.size, static_cast<Fpy::StackSizeType>(8));

    dispatchUntilState(State::IDLE);
    ASSERT_EQ(tester_get_m_statementsDispatched(), 3);  // LOAD_REL, LOAD_REL, DISCARD
    ASSERT_from_seqStartOut_SIZE(1);
    ASSERT_from_seqStartOut(0, Fw::String("test.bin"), args);
    ASSERT_from_seqDoneOut_SIZE(1);
    ASSERT_from_seqDoneOut(0, 0, 0, Fw::CmdResponse::OK);

    // Stack should be empty after discards
    ASSERT_EQ(runtime->stack.size, static_cast<Fpy::StackSizeType>(0));

    removeFile("test.bin");
}

// ----------------------------------------------------------------------
// Stack Unit Tests
// ----------------------------------------------------------------------

// Test push/pop template methods for various types
TEST_F(FpySequencerTester, StackPushPopU8) {
    auto* runtime = tester_get_m_runtime_ptr();
    runtime->stack.size = 0;

    U8 val = 0xAB;
    tester_push<U8>(val);
    ASSERT_EQ(runtime->stack.size, sizeof(U8));

    U8 popped = tester_pop<U8>();
    ASSERT_EQ(popped, val);
    ASSERT_EQ(runtime->stack.size, 0);
}

TEST_F(FpySequencerTester, StackPushPopU16) {
    auto* runtime = tester_get_m_runtime_ptr();
    runtime->stack.size = 0;

    U16 val = 0xABCD;
    tester_push<U16>(val);
    ASSERT_EQ(runtime->stack.size, sizeof(U16));

    U16 popped = tester_pop<U16>();
    ASSERT_EQ(popped, val);
    ASSERT_EQ(runtime->stack.size, 0);
}

TEST_F(FpySequencerTester, StackPushPopU32) {
    auto* runtime = tester_get_m_runtime_ptr();
    runtime->stack.size = 0;

    U32 val = 0xDEADBEEF;
    tester_push<U32>(val);
    ASSERT_EQ(runtime->stack.size, sizeof(U32));

    U32 popped = tester_pop<U32>();
    ASSERT_EQ(popped, val);
    ASSERT_EQ(runtime->stack.size, 0);
}

TEST_F(FpySequencerTester, StackPushPopU64) {
    auto* runtime = tester_get_m_runtime_ptr();
    runtime->stack.size = 0;

    U64 val = 0xDEADBEEFCAFEBABE;
    tester_push<U64>(val);
    ASSERT_EQ(runtime->stack.size, sizeof(U64));

    U64 popped = tester_pop<U64>();
    ASSERT_EQ(popped, val);
    ASSERT_EQ(runtime->stack.size, 0);
}

TEST_F(FpySequencerTester, StackPushPopI8) {
    auto* runtime = tester_get_m_runtime_ptr();
    runtime->stack.size = 0;

    I8 val = -42;
    tester_push<I8>(val);
    ASSERT_EQ(runtime->stack.size, sizeof(I8));

    I8 popped = tester_pop<I8>();
    ASSERT_EQ(popped, val);
    ASSERT_EQ(runtime->stack.size, 0);
}

TEST_F(FpySequencerTester, StackPushPopI16) {
    auto* runtime = tester_get_m_runtime_ptr();
    runtime->stack.size = 0;

    I16 val = -12345;
    tester_push<I16>(val);
    ASSERT_EQ(runtime->stack.size, sizeof(I16));

    I16 popped = tester_pop<I16>();
    ASSERT_EQ(popped, val);
    ASSERT_EQ(runtime->stack.size, 0);
}

TEST_F(FpySequencerTester, StackPushPopI32) {
    auto* runtime = tester_get_m_runtime_ptr();
    runtime->stack.size = 0;

    I32 val = -123456789;
    tester_push<I32>(val);
    ASSERT_EQ(runtime->stack.size, sizeof(I32));

    I32 popped = tester_pop<I32>();
    ASSERT_EQ(popped, val);
    ASSERT_EQ(runtime->stack.size, 0);
}

TEST_F(FpySequencerTester, StackPushPopI64) {
    auto* runtime = tester_get_m_runtime_ptr();
    runtime->stack.size = 0;

    I64 val = -1234567890123456789LL;
    tester_push<I64>(val);
    ASSERT_EQ(runtime->stack.size, sizeof(I64));

    I64 popped = tester_pop<I64>();
    ASSERT_EQ(popped, val);
    ASSERT_EQ(runtime->stack.size, 0);
}

TEST_F(FpySequencerTester, StackPushPopF32) {
    auto* runtime = tester_get_m_runtime_ptr();
    runtime->stack.size = 0;

    F32 val = 3.14159f;
    tester_push<F32>(val);
    ASSERT_EQ(runtime->stack.size, sizeof(F32));

    F32 popped = tester_pop<F32>();
    ASSERT_FLOAT_EQ(popped, val);
    ASSERT_EQ(runtime->stack.size, 0);
}

TEST_F(FpySequencerTester, StackPushPopF64) {
    auto* runtime = tester_get_m_runtime_ptr();
    runtime->stack.size = 0;

    F64 val = 2.718281828459045;
    tester_push<F64>(val);
    ASSERT_EQ(runtime->stack.size, sizeof(F64));

    F64 popped = tester_pop<F64>();
    ASSERT_DOUBLE_EQ(popped, val);
    ASSERT_EQ(runtime->stack.size, 0);
}

// Test pushing/popping multiple values
TEST_F(FpySequencerTester, StackPushPopMultiple) {
    auto* runtime = tester_get_m_runtime_ptr();
    runtime->stack.size = 0;

    U32 val1 = 0x11111111;
    U32 val2 = 0x22222222;
    U32 val3 = 0x33333333;

    tester_push<U32>(val1);
    tester_push<U32>(val2);
    tester_push<U32>(val3);
    ASSERT_EQ(runtime->stack.size, 3 * sizeof(U32));

    // Pop in LIFO order
    ASSERT_EQ(tester_pop<U32>(), val3);
    ASSERT_EQ(tester_pop<U32>(), val2);
    ASSERT_EQ(tester_pop<U32>(), val1);
    ASSERT_EQ(runtime->stack.size, 0);
}

// Test byte array push/pop
TEST_F(FpySequencerTester, StackPushPopByteArray) {
    auto* runtime = tester_get_m_runtime_ptr();
    runtime->stack.size = 0;

    U8 src[10] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    runtime->stack.push(src, 10);
    ASSERT_EQ(runtime->stack.size, 10);

    U8 dest[10] = {0};
    runtime->stack.pop(dest, 10);
    ASSERT_EQ(runtime->stack.size, 0);

    for (int i = 0; i < 10; i++) {
        ASSERT_EQ(dest[i], src[i]);
    }
}

// Test pushZeroes
TEST_F(FpySequencerTester, StackPushZeroes) {
    auto* runtime = tester_get_m_runtime_ptr();
    runtime->stack.size = 0;

    // Put some non-zero data first
    U8 nonZero[4] = {0xFF, 0xFF, 0xFF, 0xFF};
    memcpy(runtime->stack.bytes, nonZero, 4);

    runtime->stack.pushZeroes(4);
    ASSERT_EQ(runtime->stack.size, 4);

    // Verify the bytes are zero
    for (int i = 0; i < 4; i++) {
        ASSERT_EQ(runtime->stack.bytes[i], 0);
    }
}

// Test top() pointer
TEST_F(FpySequencerTester, StackTop) {
    auto* runtime = tester_get_m_runtime_ptr();
    runtime->stack.size = 0;

    ASSERT_EQ(runtime->stack.top(), runtime->stack.bytes);

    runtime->stack.size = 10;
    ASSERT_EQ(runtime->stack.top(), runtime->stack.bytes + 10);

    runtime->stack.size = 100;
    ASSERT_EQ(runtime->stack.top(), runtime->stack.bytes + 100);
}

// Test copy with non-overlapping regions
TEST_F(FpySequencerTester, StackCopyNonOverlapping) {
    auto* runtime = tester_get_m_runtime_ptr();
    runtime->stack.size = 0;

    // Set up source data at offset 0
    U8 srcData[8] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 0x11, 0x22};
    memcpy(runtime->stack.bytes, srcData, 8);
    runtime->stack.size = 16;  // 8 bytes source + 8 bytes dest space

    // Copy from offset 0 to offset 8
    runtime->stack.copy(8, 0, 8);

    // Verify both regions have the same data
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(runtime->stack.bytes[i], srcData[i]);
        ASSERT_EQ(runtime->stack.bytes[8 + i], srcData[i]);
    }
}

// Test copy with zero size (should be no-op)
TEST_F(FpySequencerTester, StackCopyZeroSize) {
    auto* runtime = tester_get_m_runtime_ptr();
    runtime->stack.size = 16;

    // This should not crash or modify anything
    runtime->stack.copy(0, 8, 0);
}

// Test move with overlapping regions (dest < src)
TEST_F(FpySequencerTester, StackMoveOverlappingDestBeforeSrc) {
    auto* runtime = tester_get_m_runtime_ptr();
    runtime->stack.size = 16;

    // Set up data: [0x00, 0x00, 0x00, 0x00, 0xAA, 0xBB, 0xCC, 0xDD, ...]
    memset(runtime->stack.bytes, 0, 16);
    runtime->stack.bytes[4] = 0xAA;
    runtime->stack.bytes[5] = 0xBB;
    runtime->stack.bytes[6] = 0xCC;
    runtime->stack.bytes[7] = 0xDD;

    // Move 4 bytes from offset 4 to offset 2 (overlapping)
    runtime->stack.move(2, 4, 4);

    // Verify the moved data
    ASSERT_EQ(runtime->stack.bytes[2], 0xAA);
    ASSERT_EQ(runtime->stack.bytes[3], 0xBB);
    ASSERT_EQ(runtime->stack.bytes[4], 0xCC);
    ASSERT_EQ(runtime->stack.bytes[5], 0xDD);
}

// Test move with overlapping regions (dest > src)
TEST_F(FpySequencerTester, StackMoveOverlappingDestAfterSrc) {
    auto* runtime = tester_get_m_runtime_ptr();
    runtime->stack.size = 16;

    // Set up data: [0xAA, 0xBB, 0xCC, 0xDD, 0x00, 0x00, ...]
    memset(runtime->stack.bytes, 0, 16);
    runtime->stack.bytes[0] = 0xAA;
    runtime->stack.bytes[1] = 0xBB;
    runtime->stack.bytes[2] = 0xCC;
    runtime->stack.bytes[3] = 0xDD;

    // Move 4 bytes from offset 0 to offset 2 (overlapping)
    runtime->stack.move(2, 0, 4);

    // Verify the moved data
    ASSERT_EQ(runtime->stack.bytes[2], 0xAA);
    ASSERT_EQ(runtime->stack.bytes[3], 0xBB);
    ASSERT_EQ(runtime->stack.bytes[4], 0xCC);
    ASSERT_EQ(runtime->stack.bytes[5], 0xDD);
}

// Test move with zero size (should be no-op)
TEST_F(FpySequencerTester, StackMoveZeroSize) {
    auto* runtime = tester_get_m_runtime_ptr();
    runtime->stack.size = 16;

    // This should not crash or modify anything
    runtime->stack.move(0, 8, 0);
}

// Test move non-overlapping (move should work like copy here)
TEST_F(FpySequencerTester, StackMoveNonOverlapping) {
    auto* runtime = tester_get_m_runtime_ptr();
    runtime->stack.size = 16;

    // Set up source data at offset 0
    U8 srcData[4] = {0x11, 0x22, 0x33, 0x44};
    memcpy(runtime->stack.bytes, srcData, 4);
    memset(runtime->stack.bytes + 8, 0, 4);

    // Move from offset 0 to offset 8 (non-overlapping)
    runtime->stack.move(8, 0, 4);

    // Verify both source and dest
    for (int i = 0; i < 4; i++) {
        ASSERT_EQ(runtime->stack.bytes[i], srcData[i]);      // source unchanged
        ASSERT_EQ(runtime->stack.bytes[8 + i], srcData[i]);  // dest has copy
    }
}

// Test big-endian byte order in push/pop
TEST_F(FpySequencerTester, StackBigEndianByteOrder) {
    auto* runtime = tester_get_m_runtime_ptr();
    runtime->stack.size = 0;

    // Push a known U32 value
    U32 val = 0x12345678;
    tester_push<U32>(val);

    // Verify big-endian byte order in stack bytes
    ASSERT_EQ(runtime->stack.bytes[0], 0x12);  // MSB first
    ASSERT_EQ(runtime->stack.bytes[1], 0x34);
    ASSERT_EQ(runtime->stack.bytes[2], 0x56);
    ASSERT_EQ(runtime->stack.bytes[3], 0x78);  // LSB last
}

// Test stack with mixed type operations
TEST_F(FpySequencerTester, StackMixedTypes) {
    auto* runtime = tester_get_m_runtime_ptr();
    runtime->stack.size = 0;

    U8 val8 = 0xAB;
    U16 val16 = 0xCDEF;
    U32 val32 = 0x12345678;

    tester_push<U8>(val8);
    tester_push<U16>(val16);
    tester_push<U32>(val32);

    ASSERT_EQ(runtime->stack.size, sizeof(U8) + sizeof(U16) + sizeof(U32));

    // Pop in reverse order
    ASSERT_EQ(tester_pop<U32>(), val32);
    ASSERT_EQ(tester_pop<U16>(), val16);
    ASSERT_EQ(tester_pop<U8>(), val8);
    ASSERT_EQ(runtime->stack.size, 0);
}

// Test allocate directive - allocates zeroed space on stack
TEST_F(FpySequencerTester, allocate) {
    REQUIREMENT("FPY-SEQ-006");
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_AllocateDirective directive(8);

    tester_get_m_runtime_ptr()->stack.size = 0;
    // Put some non-zero data in the stack buffer to verify zeroing
    memset(tester_get_m_runtime_ptr()->stack.bytes, 0xFF, 20);

    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_allocate_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 8);

    // Verify the allocated space is zeroed
    for (int i = 0; i < 8; i++) {
        ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[i], 0);
    }

    // Allocate more on top
    directive.set_size(4);
    result = tester_allocate_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 12);

    // Verify newly allocated space is zeroed
    for (int i = 8; i < 12; i++) {
        ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[i], 0);
    }

    // Test overflow protection
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE - 50;
    directive.set_size(100);
    result = tester_allocate_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_OVERFLOW);
}

// Test loadRel directive - loads from frame-relative offset to stack top
TEST_F(FpySequencerTester, loadRel) {
    REQUIREMENT("FPY-SEQ-009");
    REQUIREMENT("FPY-SEQ-021");
    // Set up stack with some data
    tester_get_m_runtime_ptr()->stack.size = 0;
    tester_push<U8>(0xAA);
    tester_push<U8>(0xBB);
    tester_push<U8>(0xCC);
    tester_push<U8>(0xDD);
    // Stack: [0xAA, 0xBB, 0xCC, 0xDD], size=4

    tester_get_m_runtime_ptr()->stack.currentFrameStart = 0;

    // Load 2 bytes from offset 1 (should get 0xBB, 0xCC)
    FpySequencer_LoadRelDirective directive(1, 2);
    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_loadRel_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 6);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[4], 0xBB);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[5], 0xCC);

    // Test with frame start offset
    tester_get_m_runtime_ptr()->stack.size = 10;
    tester_get_m_runtime_ptr()->stack.bytes[4] = 0x11;
    tester_get_m_runtime_ptr()->stack.bytes[5] = 0x22;
    tester_get_m_runtime_ptr()->stack.currentFrameStart = 4;
    directive = FpySequencer_LoadRelDirective(0, 2);  // offset 0 from frame start = absolute 4
    result = tester_loadRel_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 12);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[10], 0x11);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[11], 0x22);

    // Test negative offset (accessing call args before frame)
    tester_get_m_runtime_ptr()->stack.size = 10;
    tester_get_m_runtime_ptr()->stack.bytes[2] = 0x33;
    tester_get_m_runtime_ptr()->stack.bytes[3] = 0x44;
    tester_get_m_runtime_ptr()->stack.currentFrameStart = 4;
    directive = FpySequencer_LoadRelDirective(-2, 2);  // offset -2 from frame start = absolute 2
    result = tester_loadRel_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 12);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[10], 0x33);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[11], 0x44);

    // Test negative offset going below zero
    tester_get_m_runtime_ptr()->stack.size = 10;
    tester_get_m_runtime_ptr()->stack.currentFrameStart = 2;
    directive = FpySequencer_LoadRelDirective(-10, 2);  // would result in negative address
    result = tester_loadRel_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_ACCESS_OUT_OF_BOUNDS);

    // Test out of bounds (offset + size > stack.size)
    tester_get_m_runtime_ptr()->stack.size = 50;
    tester_get_m_runtime_ptr()->stack.currentFrameStart = 0;
    directive = FpySequencer_LoadRelDirective(0, 100);
    result = tester_loadRel_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_ACCESS_OUT_OF_BOUNDS);

    // Test overflow protection
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE - 50;
    tester_get_m_runtime_ptr()->stack.currentFrameStart = 0;
    directive = FpySequencer_LoadRelDirective(0, 100);
    result = tester_loadRel_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_OVERFLOW);

    // Test addr exceeding MAX_STACK_SIZE (currentFrameStart + lvarOffset > MAX_STACK_SIZE)
    tester_get_m_runtime_ptr()->stack.size = 100;
    tester_get_m_runtime_ptr()->stack.currentFrameStart = Fpy::MAX_STACK_SIZE;
    directive = FpySequencer_LoadRelDirective(1, 1);  // addr = MAX_STACK_SIZE + 1
    result = tester_loadRel_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_ACCESS_OUT_OF_BOUNDS);
}

// Test storeRelConstOffset directive - stores stack top to frame-relative offset
TEST_F(FpySequencerTester, storeRelConstOffset) {
    REQUIREMENT("FPY-SEQ-009");
    REQUIREMENT("FPY-SEQ-021");
    // Set up stack with space and a value to store
    tester_get_m_runtime_ptr()->stack.size = 10;
    tester_get_m_runtime_ptr()->stack.currentFrameStart = 0;

    // Push value to store
    tester_push<U8>(0xEE);
    tester_push<U8>(0xFF);
    // Stack size is now 12

    // Store 2 bytes at offset 4 from frame start
    FpySequencer_StoreRelConstOffsetDirective directive(4, 2);
    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_storeRelConstOffset_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 10);  // Size back to before push
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[4], 0xEE);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[5], 0xFF);

    // Test with frame start offset
    tester_get_m_runtime_ptr()->stack.size = 10;
    tester_get_m_runtime_ptr()->stack.currentFrameStart = 4;
    tester_push<U8>(0x11);
    tester_push<U8>(0x22);
    directive = FpySequencer_StoreRelConstOffsetDirective(2, 2);  // offset 2 from frame start = absolute 6
    result = tester_storeRelConstOffset_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 10);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[6], 0x11);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[7], 0x22);

    // Test negative offset (storing to call args before frame)
    tester_get_m_runtime_ptr()->stack.size = 10;
    tester_get_m_runtime_ptr()->stack.currentFrameStart = 4;
    tester_push<U8>(0x33);
    tester_push<U8>(0x44);
    directive = FpySequencer_StoreRelConstOffsetDirective(-2, 2);  // offset -2 from frame = absolute 2
    result = tester_storeRelConstOffset_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 10);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[2], 0x33);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[3], 0x44);

    // Test negative offset going below zero
    tester_get_m_runtime_ptr()->stack.size = 10;
    tester_get_m_runtime_ptr()->stack.currentFrameStart = 2;
    tester_push<U8>(0x55);
    tester_push<U8>(0x66);
    directive = FpySequencer_StoreRelConstOffsetDirective(-10, 2);  // would result in negative address
    result = tester_storeRelConstOffset_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_ACCESS_OUT_OF_BOUNDS);

    // Test out of bounds (dest + size > stack.size after pop)
    tester_get_m_runtime_ptr()->stack.size = 50;
    tester_get_m_runtime_ptr()->stack.currentFrameStart = 0;
    directive = FpySequencer_StoreRelConstOffsetDirective(0, 100);
    result = tester_storeRelConstOffset_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_UNDERFLOW);

    // Test addr exceeding MAX_STACK_SIZE (currentFrameStart + lvarOffset > MAX_STACK_SIZE)
    tester_get_m_runtime_ptr()->stack.size = 100;
    tester_get_m_runtime_ptr()->stack.currentFrameStart = Fpy::MAX_STACK_SIZE;
    tester_push<U8>(0x77);
    directive = FpySequencer_StoreRelConstOffsetDirective(1, 1);  // addr = MAX_STACK_SIZE + 1
    result = tester_storeRelConstOffset_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_ACCESS_OUT_OF_BOUNDS);
}

// Test pushVal directive - pushes constant value onto stack
TEST_F(FpySequencerTester, pushVal) {
    REQUIREMENT("FPY-SEQ-021");
    U8 testData[10] = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0xAA};
    FpySequencer_PushValDirective directive(0, 10);
    memcpy(directive.get_val(), testData, 10);

    tester_get_m_runtime_ptr()->stack.size = 0;

    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_pushVal_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 10);

    // Verify the pushed data
    for (int i = 0; i < 10; i++) {
        ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[i], testData[i]);
    }

    // Push more data on top
    U8 moreData[4] = {0xBB, 0xCC, 0xDD, 0xEE};
    FpySequencer_PushValDirective directive2(0, 4);
    memcpy(directive2.get_val(), moreData, 4);
    result = tester_pushVal_directiveHandler(directive2, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 14);
    for (int i = 0; i < 4; i++) {
        ASSERT_EQ(tester_get_m_runtime_ptr()->stack.bytes[10 + i], moreData[i]);
    }

    // Test overflow protection
    tester_get_m_runtime_ptr()->stack.size = Fpy::MAX_STACK_SIZE - 5;
    directive.set__valSize(10);
    result = tester_pushVal_directiveHandler(directive, err);
    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_OVERFLOW);
}

// ----------------------------------------------------------------------
// Sign/Zero Extension and Truncation Tests
// ----------------------------------------------------------------------

TEST_F(FpySequencerTester, siext_8_64) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    // Positive value
    tester_push<I8>(42);
    ASSERT_EQ(tester_op_siext_8_64(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), 42);

    // Negative value (sign extension)
    tester_push<I8>(-42);
    ASSERT_EQ(tester_op_siext_8_64(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), -42);

    // Min value
    tester_push<I8>(std::numeric_limits<I8>::min());
    ASSERT_EQ(tester_op_siext_8_64(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), static_cast<I64>(std::numeric_limits<I8>::min()));
}

TEST_F(FpySequencerTester, siext_16_64) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<I16>(1234);
    ASSERT_EQ(tester_op_siext_16_64(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), 1234);

    tester_push<I16>(-1234);
    ASSERT_EQ(tester_op_siext_16_64(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), -1234);

    tester_push<I16>(std::numeric_limits<I16>::min());
    ASSERT_EQ(tester_op_siext_16_64(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), static_cast<I64>(std::numeric_limits<I16>::min()));
}

TEST_F(FpySequencerTester, siext_32_64) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<I32>(123456);
    ASSERT_EQ(tester_op_siext_32_64(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), 123456);

    tester_push<I32>(-123456);
    ASSERT_EQ(tester_op_siext_32_64(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), -123456);

    tester_push<I32>(std::numeric_limits<I32>::min());
    ASSERT_EQ(tester_op_siext_32_64(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<I64>(), static_cast<I64>(std::numeric_limits<I32>::min()));
}

TEST_F(FpySequencerTester, ziext_8_64) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<U8>(200);
    ASSERT_EQ(tester_op_ziext_8_64(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<U64>(), 200);

    tester_push<U8>(0);
    ASSERT_EQ(tester_op_ziext_8_64(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<U64>(), 0);

    tester_push<U8>(std::numeric_limits<U8>::max());
    ASSERT_EQ(tester_op_ziext_8_64(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<U64>(), static_cast<U64>(std::numeric_limits<U8>::max()));
}

TEST_F(FpySequencerTester, ziext_16_64) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<U16>(50000);
    ASSERT_EQ(tester_op_ziext_16_64(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<U64>(), 50000);

    tester_push<U16>(std::numeric_limits<U16>::max());
    ASSERT_EQ(tester_op_ziext_16_64(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<U64>(), static_cast<U64>(std::numeric_limits<U16>::max()));
}

TEST_F(FpySequencerTester, ziext_32_64) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<U32>(3000000000U);
    ASSERT_EQ(tester_op_ziext_32_64(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<U64>(), 3000000000ULL);

    tester_push<U32>(std::numeric_limits<U32>::max());
    ASSERT_EQ(tester_op_ziext_32_64(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<U64>(), static_cast<U64>(std::numeric_limits<U32>::max()));
}

TEST_F(FpySequencerTester, itrunc_64_8) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<U64>(0x123456789ABCDE42ULL);
    ASSERT_EQ(tester_op_itrunc_64_8(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<U8>(), 0x42);

    tester_push<U64>(255);
    ASSERT_EQ(tester_op_itrunc_64_8(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<U8>(), 255);
}

TEST_F(FpySequencerTester, itrunc_64_16) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<U64>(0x123456789ABCDEFFULL);
    ASSERT_EQ(tester_op_itrunc_64_16(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<U16>(), 0xDEFF);

    tester_push<U64>(65535);
    ASSERT_EQ(tester_op_itrunc_64_16(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<U16>(), 65535);
}

TEST_F(FpySequencerTester, itrunc_64_32) {
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-021");
    tester_push<U64>(0x123456789ABCDEF0ULL);
    ASSERT_EQ(tester_op_itrunc_64_32(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<U32>(), 0x9ABCDEF0U);

    tester_push<U64>(0xFFFFFFFF);
    ASSERT_EQ(tester_op_itrunc_64_32(), DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_pop<U32>(), 0xFFFFFFFF);
}

// ----------------------------------------------------------------------
// Integration Tests (exercise internalInterfaceHandler paths)
// These tests run full sequences through writeAndRun() which goes
// through the state machine -> dispatchDirective() ->
// *_internalInterfaceInvoke() -> *_internalInterfaceHandler()
// ----------------------------------------------------------------------

TEST_F(FpySequencerTester, IntegrationGoto) {
    REQUIREMENT("FPY-SEQ-001");
    REQUIREMENT("FPY-SEQ-017");
    REQUIREMENT("FPY-SEQ-021");
    allocMem();
    // Sequence: GOTO(1), NO_OP
    // GOTO skips to stmt 1 (NO_OP), then sequence ends
    add_GOTO(1);
    add_NO_OP();
    writeAndRun();
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, get_OPCODE_RUN(), 0, Fw::CmdResponse::OK);
}

TEST_F(FpySequencerTester, IntegrationWaitAbs) {
    REQUIREMENT("FPY-SEQ-008");
    REQUIREMENT("FPY-SEQ-021");
    allocMem();
    // Push Fw::Time bytes for wakeup at time (0, 0)
    // Fw::Time serialized: U16 timeBase, U8 timeContext, U32 secs, U32 usecs
    add_PUSH_VAL<U16>(static_cast<U16>(TimeBase::TB_WORKSTATION_TIME));
    add_PUSH_VAL<U8>(0);
    add_PUSH_VAL<U32>(0);
    add_PUSH_VAL<U32>(0);
    add_WAIT_ABS();

    // Set test time past the wakeup time
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, 0, 1, 0);
    setTestTime(testTime);
    writeAndRun();
    dispatchUntilState(State::RUNNING_SLEEPING);

    // Wake up via checkTimers
    invoke_to_checkTimers(0, 0);
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, get_OPCODE_RUN(), 0, Fw::CmdResponse::OK);
}

TEST_F(FpySequencerTester, IntegrationAllocateDiscard) {
    REQUIREMENT("FPY-SEQ-006");
    REQUIREMENT("FPY-SEQ-021");
    allocMem();
    // Sequence: ALLOCATE(8), DISCARD(8)
    add_ALLOCATE(8);
    add_DISCARD(8);
    writeAndRun();
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, get_OPCODE_RUN(), 0, Fw::CmdResponse::OK);
}

TEST_F(FpySequencerTester, IntegrationStoreRelConstOffsetLoadRel) {
    REQUIREMENT("FPY-SEQ-009");
    REQUIREMENT("FPY-SEQ-021");
    allocMem();
    // Sequence: ALLOCATE(4), PUSH_VAL<U8>(0x42), STORE_REL_CONST_OFFSET(0, 1), LOAD_REL(0, 1), DISCARD(5)
    // Allocates 4 bytes, pushes 0x42, stores at offset 0, loads from offset 0, discards all
    add_ALLOCATE(4);
    add_PUSH_VAL<U8>(0x42);
    add_STORE_REL_CONST_OFFSET(0, 1);
    add_LOAD_REL(0, 1);
    add_DISCARD(5);
    writeAndRun();
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, get_OPCODE_RUN(), 0, Fw::CmdResponse::OK);
}

TEST_F(FpySequencerTester, IntegrationStoreRel) {
    REQUIREMENT("FPY-SEQ-009");
    REQUIREMENT("FPY-SEQ-021");
    allocMem();
    // Sequence: ALLOCATE(4), PUSH_VAL<U8>(0x42), PUSH_VAL<I32>(0), STORE_REL(1), DISCARD(4)
    // storeRel pops SignedStackSizeType offset from stack, then pops 'size' bytes and stores
    add_ALLOCATE(4);
    add_PUSH_VAL<U8>(0x42);
    add_PUSH_VAL<I32>(0);  // offset 0 from frame start
    add_STORE_REL(1);      // store 1 byte
    add_DISCARD(4);
    writeAndRun();
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, get_OPCODE_RUN(), 0, Fw::CmdResponse::OK);
}

TEST_F(FpySequencerTester, IntegrationMemCmp) {
    REQUIREMENT("FPY-SEQ-021");
    allocMem();
    // Sequence: PUSH_VAL<U8>(0x42), PUSH_VAL<U8>(0x42), MEMCMP(1), DISCARD(1)
    // Push two identical bytes, memcmp them (result=TRUE), discard result
    add_PUSH_VAL<U8>(0x42);
    add_PUSH_VAL<U8>(0x42);
    add_MEMCMP(1);
    add_DISCARD(1);
    writeAndRun();
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, get_OPCODE_RUN(), 0, Fw::CmdResponse::OK);
}

TEST_F(FpySequencerTester, IntegrationPushTime) {
    REQUIREMENT("FPY-SEQ-021");
    allocMem();
    // Sequence: PUSH_TIME, DISCARD(Fw::Time::SERIALIZED_SIZE)
    add_PUSH_TIME();
    add_DISCARD(static_cast<Fpy::StackSizeType>(Fw::Time::SERIALIZED_SIZE));
    writeAndRun();
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, get_OPCODE_RUN(), 0, Fw::CmdResponse::OK);
}

TEST_F(FpySequencerTester, IntegrationPushRand) {
    REQUIREMENT("FPY-SEQ-021");
    allocMem();
    // Sequence: PUSH_RAND, DISCARD(sizeof(U32))
    add_PUSH_RAND();
    add_DISCARD(sizeof(U32));
    writeAndRun();
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, get_OPCODE_RUN(), 0, Fw::CmdResponse::OK);
}

TEST_F(FpySequencerTester, IntegrationSetSeedPushRand) {
    REQUIREMENT("FPY-SEQ-021");
    allocMem();
    // Sequence: PUSH_VAL(seed), SET_SEED, PUSH_RAND, DISCARD(sizeof(U32))
    add_PUSH_VAL<U32>(123456789U);
    add_SET_SEED();
    add_PUSH_RAND();
    add_DISCARD(sizeof(U32));
    writeAndRun();
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, get_OPCODE_RUN(), 0, Fw::CmdResponse::OK);
}

TEST_F(FpySequencerTester, IntegrationGetField) {
    REQUIREMENT("FPY-SEQ-019");
    REQUIREMENT("FPY-SEQ-021");
    allocMem();
    // Push a 2-byte "parent": [0xAA, 0xBB]
    // Push offset 0 (as StackSizeType = U32)
    // GET_FIELD(parentSize=2, memberSize=1) extracts 1 byte at offset 0 from parent
    add_PUSH_VAL<U8>(0xAA);
    add_PUSH_VAL<U8>(0xBB);
    add_PUSH_VAL<U32>(0);  // offset into parent
    add_GET_FIELD(2, 1);
    add_DISCARD(1);
    writeAndRun();
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, get_OPCODE_RUN(), 0, Fw::CmdResponse::OK);
}

TEST_F(FpySequencerTester, IntegrationPeek) {
    REQUIREMENT("FPY-SEQ-021");
    allocMem();
    // Push a byte, then peek (duplicate) it
    // PEEK pops: offset (StackSizeType), byteCount (StackSizeType)
    // Then copies byteCount bytes from (top - offset - byteCount) to top
    add_PUSH_VAL<U8>(0xAA);
    add_PUSH_VAL<U32>(1);  // byteCount = 1
    add_PUSH_VAL<U32>(0);  // offset = 0 from top
    add_PEEK();
    add_DISCARD(2);  // discard original + copy
    writeAndRun();
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, get_OPCODE_RUN(), 0, Fw::CmdResponse::OK);
}

TEST_F(FpySequencerTester, IntegrationCallReturn) {
    REQUIREMENT("FPY-SEQ-005");
    REQUIREMENT("FPY-SEQ-021");
    allocMem();
    // Layout:
    //   Stmt 0: PUSH_VAL<U32>(4)  -- push target address (stmt 4 = function body)
    //   Stmt 1: CALL              -- saves returnAddr=2, jumps to stmt 4
    //   Stmt 2: GOTO(5)           -- after return, skip past function to end
    //   Stmt 3: NO_OP             -- padding (never reached)
    //   Stmt 4: RETURN(0, 0)      -- function body: return (no retval, no args)
    // Execution: 0 -> 1(CALL) -> 4(RETURN) -> 2(GOTO(5)) -> end
    add_PUSH_VAL<U32>(4);
    add_CALL();
    add_GOTO(5);
    add_NO_OP();
    add_RETURN(0, 0);
    writeAndRun();
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, get_OPCODE_RUN(), 0, Fw::CmdResponse::OK);
}

TEST_F(FpySequencerTester, IntegrationStoreAbsConstOffsetLoadAbs) {
    REQUIREMENT("FPY-SEQ-009");
    REQUIREMENT("FPY-SEQ-021");
    allocMem();
    // Sequence: ALLOCATE(4), PUSH_VAL<U8>(0x42), STORE_ABS_CONST_OFFSET(0, 1), LOAD_ABS(0, 1), DISCARD(5)
    add_ALLOCATE(4);
    add_PUSH_VAL<U8>(0x42);
    add_STORE_ABS_CONST_OFFSET(0, 1);
    add_LOAD_ABS(0, 1);
    add_DISCARD(5);
    writeAndRun();
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, get_OPCODE_RUN(), 0, Fw::CmdResponse::OK);
}

TEST_F(FpySequencerTester, IntegrationStoreAbs) {
    REQUIREMENT("FPY-SEQ-009");
    REQUIREMENT("FPY-SEQ-021");
    allocMem();
    // storeAbs pops StackSizeType offset from stack, then pops 'size' bytes and stores
    // Sequence: ALLOCATE(4), PUSH_VAL<U8>(0x42), PUSH_VAL<U32>(0), STORE_ABS(1), DISCARD(4)
    add_ALLOCATE(4);
    add_PUSH_VAL<U8>(0x42);
    add_PUSH_VAL<U32>(0);  // global offset = 0
    add_STORE_ABS(1);      // store 1 byte
    add_DISCARD(4);
    writeAndRun();
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, get_OPCODE_RUN(), 0, Fw::CmdResponse::OK);
}

TEST_F(FpySequencerTester, IntegrationPushPrm) {
    REQUIREMENT("FPY-SEQ-004");
    REQUIREMENT("FPY-SEQ-021");
    allocMem();
    // Set up param mock
    nextPrmId = 456;
    nextPrmValue.setBuffLen(2);
    nextPrmValue.getBuffAddr()[0] = 0xAA;
    nextPrmValue.getBuffAddr()[1] = 0xBB;

    add_PUSH_PRM(456);
    add_DISCARD(2);
    writeAndRun();
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, get_OPCODE_RUN(), 0, Fw::CmdResponse::OK);
}

TEST_F(FpySequencerTester, IntegrationPushTlmValAndTime) {
    REQUIREMENT("FPY-SEQ-003");
    REQUIREMENT("FPY-SEQ-021");
    allocMem();
    // Set up telemetry mock
    nextTlmId = 456;
    nextTlmValue.setBuffLen(1);
    nextTlmValue.getBuffAddr()[0] = 0xCC;
    nextTlmTime.set(888, 777);

    add_PUSH_TLM_VAL_AND_TIME(456);
    add_DISCARD(static_cast<Fpy::StackSizeType>(1 + Fw::Time::SERIALIZED_SIZE));
    writeAndRun();
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, get_OPCODE_RUN(), 0, Fw::CmdResponse::OK);
}

TEST_F(FpySequencerTester, IntegrationStackCmd) {
    REQUIREMENT("FPY-SEQ-010");
    REQUIREMENT("FPY-SEQ-013");
    REQUIREMENT("FPY-SEQ-021");
    allocMem();
    FwOpcodeType opcode = 123;
    // Push opcode (stack cmd pops opcode then args)
    add_PUSH_VAL<FwOpcodeType>(opcode);
    add_STACK_CMD(0);  // 0 bytes of args

    writeAndRun();
    dispatchUntilState(State::RUNNING_AWAITING_STATEMENT_RESPONSE);

    // The stackCmd directive will have been invoked via internal interface.
    // Process the internal interface handler message.
    tester_doDispatch();

    // State should still be RUNNING_AWAITING_STATEMENT_RESPONSE (waiting for cmd response)
    ASSERT_EQ(tester_getState(), State::RUNNING_AWAITING_STATEMENT_RESPONSE);

    // Send command response with matching UID
    // UID = (m_sequencesStarted & 0xFFFF) << 16 | (m_statementsDispatched & 0xFFFF)
    // m_sequencesStarted=1, m_statementsDispatched=2 (PUSH_VAL + STACK_CMD)
    U32 uid = (1 << 16) | 2;
    invoke_to_cmdResponseIn(0, opcode, uid, Fw::CmdResponse::OK);
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, get_OPCODE_RUN(), 0, Fw::CmdResponse::OK);
}

TEST_F(FpySequencerTester, CancelDropsQueuedDirective) {
    allocMem();
    add_CONST_CMD(123);
    writeAndRun();
    // the constCmd directive is queued but not yet executed
    dispatchUntilState(State::RUNNING_AWAITING_STATEMENT_RESPONSE);
    ASSERT_from_cmdOut_SIZE(0);

    sendCmd_CANCEL(0, 0);
    dispatchUntilState(State::IDLE);

    // service the directive queued by the cancelled sequence
    dispatchCurrentMessages(cmp);
    ASSERT_EQ(tester_getState(), State::IDLE);
    ASSERT_from_cmdOut_SIZE(0);
    ASSERT_EVENTS_DirectiveWhileNotAwaiting_SIZE(1);
    ASSERT_EVENTS_DirectiveWhileNotAwaiting(0, Fpy::DirectiveId::CONST_CMD, static_cast<I32>(State::IDLE));
}

TEST_F(FpySequencerTester, CancelledDirectiveDoesNotRunInNextSequence) {
    allocMem();
    add_ALLOCATE(8);
    writeAndRun();
    // the allocate directive is queued but not yet executed
    dispatchUntilState(State::RUNNING_AWAITING_STATEMENT_RESPONSE);

    sendCmd_CANCEL(0, 0);
    dispatchUntilState(State::IDLE);

    // start a new sequence before the cancelled sequence's directive is serviced
    clearSeq();
    add_NO_OP();
    writeAndRun();
    dispatchUntilState(State::RUNNING_AWAITING_STATEMENT_RESPONSE);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 0);

    // service the directive queued by the cancelled sequence
    tester_doDispatch();
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 0);
    ASSERT_EVENTS_DirectiveFromOldSequence_SIZE(1);
    ASSERT_EVENTS_DirectiveFromOldSequence(0, Fpy::DirectiveId::ALLOCATE, 1, 2);

    this->clearHistory();
    dispatchUntilState(State::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, get_OPCODE_RUN(), 0, Fw::CmdResponse::OK);
}

TEST_F(FpySequencerTester, CancelledCmdDoesNotRunInNextSequence) {
    allocMem();
    add_CONST_CMD(123);
    writeAndRun();
    // the constCmd directive is queued but not yet executed
    dispatchUntilState(State::RUNNING_AWAITING_STATEMENT_RESPONSE);

    sendCmd_CANCEL(0, 0);
    dispatchUntilState(State::IDLE);

    // start a new sequence before the cancelled sequence's directive is serviced. the RUN cmd and the
    // state machine signals it raises are higher priority than the queued directive, so the new sequence
    // is awaiting its first statement response when the cancelled sequence's directive is serviced
    clearSeq();
    add_NO_OP();
    writeAndRun();
    dispatchUntilState(State::RUNNING_AWAITING_STATEMENT_RESPONSE);

    this->clearHistory();
    dispatchUntilState(State::IDLE);
    ASSERT_from_cmdOut_SIZE(0);
    ASSERT_EVENTS_DirectiveFromOldSequence_SIZE(1);
    ASSERT_EVENTS_DirectiveFromOldSequence(0, Fpy::DirectiveId::CONST_CMD, 1, 2);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, get_OPCODE_RUN(), 0, Fw::CmdResponse::OK);
}

TEST_F(FpySequencerTester, waitRel_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_WaitRelDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::WAIT_REL, [&](U64 sequenceIndex) {
        tester_directive_waitRel_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, waitAbs_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_WaitAbsDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::WAIT_ABS, [&](U64 sequenceIndex) {
        tester_directive_waitAbs_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, goto_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_GotoDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::GOTO, [&](U64 sequenceIndex) {
        tester_directive_goto_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, if_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_IfDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::IF, [&](U64 sequenceIndex) {
        tester_directive_if_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, noOp_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_NoOpDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::NO_OP, [&](U64 sequenceIndex) {
        tester_directive_noOp_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, pushTlmVal_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_PushTlmValDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::PUSH_TLM_VAL, [&](U64 sequenceIndex) {
        tester_directive_pushTlmVal_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, pushTlmValAndTime_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_PushTlmValAndTimeDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::PUSH_TLM_VAL_AND_TIME, [&](U64 sequenceIndex) {
        tester_directive_pushTlmValAndTime_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, pushPrm_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_PushPrmDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::PUSH_PRM, [&](U64 sequenceIndex) {
        tester_directive_pushPrm_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, constCmd_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_ConstCmdDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::CONST_CMD, [&](U64 sequenceIndex) {
        tester_directive_constCmd_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, stackOp_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_StackOpDirective directive(Fpy::DirectiveId::ADD);
    checkDirectiveDropped(Fpy::DirectiveId::ADD, [&](U64 sequenceIndex) {
        tester_directive_stackOp_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, exit_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_ExitDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::EXIT, [&](U64 sequenceIndex) {
        tester_directive_exit_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, allocate_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_AllocateDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::ALLOCATE, [&](U64 sequenceIndex) {
        tester_directive_allocate_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, storeRelConstOffset_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_StoreRelConstOffsetDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::STORE_REL_CONST_OFFSET, [&](U64 sequenceIndex) {
        tester_directive_storeRelConstOffset_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, pushVal_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_PushValDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::PUSH_VAL, [&](U64 sequenceIndex) {
        tester_directive_pushVal_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, loadRel_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_LoadRelDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::LOAD_REL, [&](U64 sequenceIndex) {
        tester_directive_loadRel_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, discard_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_DiscardDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::DISCARD, [&](U64 sequenceIndex) {
        tester_directive_discard_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, memCmp_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_MemCmpDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::MEMCMP, [&](U64 sequenceIndex) {
        tester_directive_memCmp_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, stackCmd_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_StackCmdDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::STACK_CMD, [&](U64 sequenceIndex) {
        tester_directive_stackCmd_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, pushTime_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_PushTimeDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::PUSH_TIME, [&](U64 sequenceIndex) {
        tester_directive_pushTime_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, setSeed_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_SetSeedDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::SET_SEED, [&](U64 sequenceIndex) {
        tester_directive_setSeed_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, pushRand_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_PushRandDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::PUSH_RAND, [&](U64 sequenceIndex) {
        tester_directive_pushRand_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, getField_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_GetFieldDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::GET_FIELD, [&](U64 sequenceIndex) {
        tester_directive_getField_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, peek_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_PeekDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::PEEK, [&](U64 sequenceIndex) {
        tester_directive_peek_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, storeRel_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_StoreRelDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::STORE_REL, [&](U64 sequenceIndex) {
        tester_directive_storeRel_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, call_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_CallDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::CALL, [&](U64 sequenceIndex) {
        tester_directive_call_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, return_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_ReturnDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::RETURN, [&](U64 sequenceIndex) {
        tester_directive_return_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, loadAbs_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_LoadAbsDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::LOAD_ABS, [&](U64 sequenceIndex) {
        tester_directive_loadAbs_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, storeAbs_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_StoreAbsDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::STORE_ABS, [&](U64 sequenceIndex) {
        tester_directive_storeAbs_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, storeAbsConstOffset_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_StoreAbsConstOffsetDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::STORE_ABS_CONST_OFFSET, [&](U64 sequenceIndex) {
        tester_directive_storeAbsConstOffset_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, popEvent_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_PopEventDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::POP_EVENT, [&](U64 sequenceIndex) {
        tester_directive_popEvent_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, popSerializable_droppedWhenNotExpected) {
    REQUIREMENT("FPY-SEQ-021");
    FpySequencer_PopSerializableDirective directive{};
    checkDirectiveDropped(Fpy::DirectiveId::POP_SERIALIZABLE, [&](U64 sequenceIndex) {
        tester_directive_popSerializable_internalInterfaceHandler(directive, sequenceIndex);
    });
}

TEST_F(FpySequencerTester, popEvent) {
    REQUIREMENT("FPY-SEQ-021");
    const char* testMsg = "hello world";
    Fpy::StackSizeType msgLen = static_cast<Fpy::StackSizeType>(strlen(testMsg));

    FpySequencer_PopEventDirective directive;

    // Test each severity level emits the correct event
    // FATAL (1)
    {
        tester_push<Fw::LogSeverity::SerialType>(Fw::LogSeverity::FATAL);
        // Push message bytes (raw, no endian conversion)
        for (Fpy::StackSizeType i = 0; i < msgLen; i++) {
            tester_push<U8>(static_cast<U8>(testMsg[i]));
        }
        tester_push<Fpy::StackSizeType>(msgLen);
        DirectiveError err = DirectiveError::NO_ERROR;
        Signal result = tester_popEvent_directiveHandler(directive, err);
        ASSERT_EQ(result, Signal::stmtResponse_success);
        ASSERT_EQ(err, DirectiveError::NO_ERROR);
        ASSERT_EVENTS_LogFatal_SIZE(1);
        ASSERT_EVENTS_LogFatal(0, tester_get_m_sequenceFilePath().toChar(), testMsg);
        clearEvents();
    }

    // WARNING_HI (2)
    {
        tester_push<Fw::LogSeverity::SerialType>(Fw::LogSeverity::WARNING_HI);
        for (Fpy::StackSizeType i = 0; i < msgLen; i++) {
            tester_push<U8>(static_cast<U8>(testMsg[i]));
        }
        tester_push<Fpy::StackSizeType>(msgLen);
        DirectiveError err = DirectiveError::NO_ERROR;
        Signal result = tester_popEvent_directiveHandler(directive, err);
        ASSERT_EQ(result, Signal::stmtResponse_success);
        ASSERT_EQ(err, DirectiveError::NO_ERROR);
        ASSERT_EVENTS_LogWarningHi_SIZE(1);
        ASSERT_EVENTS_LogWarningHi(0, tester_get_m_sequenceFilePath().toChar(), testMsg);
        clearEvents();
    }

    // WARNING_LO (3)
    {
        tester_push<Fw::LogSeverity::SerialType>(Fw::LogSeverity::WARNING_LO);
        for (Fpy::StackSizeType i = 0; i < msgLen; i++) {
            tester_push<U8>(static_cast<U8>(testMsg[i]));
        }
        tester_push<Fpy::StackSizeType>(msgLen);
        DirectiveError err = DirectiveError::NO_ERROR;
        Signal result = tester_popEvent_directiveHandler(directive, err);
        ASSERT_EQ(result, Signal::stmtResponse_success);
        ASSERT_EQ(err, DirectiveError::NO_ERROR);
        ASSERT_EVENTS_LogWarningLo_SIZE(1);
        ASSERT_EVENTS_LogWarningLo(0, tester_get_m_sequenceFilePath().toChar(), testMsg);
        clearEvents();
    }

    // COMMAND (4)
    {
        tester_push<Fw::LogSeverity::SerialType>(Fw::LogSeverity::COMMAND);
        for (Fpy::StackSizeType i = 0; i < msgLen; i++) {
            tester_push<U8>(static_cast<U8>(testMsg[i]));
        }
        tester_push<Fpy::StackSizeType>(msgLen);
        DirectiveError err = DirectiveError::NO_ERROR;
        Signal result = tester_popEvent_directiveHandler(directive, err);
        ASSERT_EQ(result, Signal::stmtResponse_success);
        ASSERT_EQ(err, DirectiveError::NO_ERROR);
        ASSERT_EVENTS_LogCommand_SIZE(1);
        ASSERT_EVENTS_LogCommand(0, tester_get_m_sequenceFilePath().toChar(), testMsg);
        clearEvents();
    }

    // ACTIVITY_HI (5)
    {
        tester_push<Fw::LogSeverity::SerialType>(Fw::LogSeverity::ACTIVITY_HI);
        for (Fpy::StackSizeType i = 0; i < msgLen; i++) {
            tester_push<U8>(static_cast<U8>(testMsg[i]));
        }
        tester_push<Fpy::StackSizeType>(msgLen);
        DirectiveError err = DirectiveError::NO_ERROR;
        Signal result = tester_popEvent_directiveHandler(directive, err);
        ASSERT_EQ(result, Signal::stmtResponse_success);
        ASSERT_EQ(err, DirectiveError::NO_ERROR);
        ASSERT_EVENTS_LogActivityHi_SIZE(1);
        ASSERT_EVENTS_LogActivityHi(0, tester_get_m_sequenceFilePath().toChar(), testMsg);
        clearEvents();
    }

    // ACTIVITY_LO (6)
    {
        tester_push<Fw::LogSeverity::SerialType>(Fw::LogSeverity::ACTIVITY_LO);
        for (Fpy::StackSizeType i = 0; i < msgLen; i++) {
            tester_push<U8>(static_cast<U8>(testMsg[i]));
        }
        tester_push<Fpy::StackSizeType>(msgLen);
        DirectiveError err = DirectiveError::NO_ERROR;
        Signal result = tester_popEvent_directiveHandler(directive, err);
        ASSERT_EQ(result, Signal::stmtResponse_success);
        ASSERT_EQ(err, DirectiveError::NO_ERROR);
        ASSERT_EVENTS_LogActivityLo_SIZE(1);
        ASSERT_EVENTS_LogActivityLo(0, tester_get_m_sequenceFilePath().toChar(), testMsg);
        clearEvents();
    }

    // DIAGNOSTIC (7)
    {
        tester_push<Fw::LogSeverity::SerialType>(Fw::LogSeverity::DIAGNOSTIC);
        for (Fpy::StackSizeType i = 0; i < msgLen; i++) {
            tester_push<U8>(static_cast<U8>(testMsg[i]));
        }
        tester_push<Fpy::StackSizeType>(msgLen);
        DirectiveError err = DirectiveError::NO_ERROR;
        Signal result = tester_popEvent_directiveHandler(directive, err);
        ASSERT_EQ(result, Signal::stmtResponse_success);
        ASSERT_EQ(err, DirectiveError::NO_ERROR);
        ASSERT_EVENTS_LogDiagnostic_SIZE(1);
        ASSERT_EVENTS_LogDiagnostic(0, tester_get_m_sequenceFilePath().toChar(), testMsg);
        clearEvents();
    }

    // Test unknown severity returns error
    {
        tester_push<Fw::LogSeverity::SerialType>(0);  // 0 is not a valid severity
        for (Fpy::StackSizeType i = 0; i < msgLen; i++) {
            tester_push<U8>(static_cast<U8>(testMsg[i]));
        }
        tester_push<Fpy::StackSizeType>(msgLen);
        DirectiveError err = DirectiveError::NO_ERROR;
        Signal result = tester_popEvent_directiveHandler(directive, err);
        ASSERT_EQ(result, Signal::stmtResponse_failure);
        ASSERT_EQ(err, DirectiveError::INVALID_ARG);
        // Clean up stack
        tester_get_m_runtime_ptr()->stack.size = 0;
    }

    // Test stack underflow - not enough bytes for message + severity
    {
        // Push only the severity, no message bytes, then push messageSize claiming 10 bytes
        tester_push<Fw::LogSeverity::SerialType>(Fw::LogSeverity::ACTIVITY_HI);
        tester_push<Fpy::StackSizeType>(10);  // claims 10 bytes of message
        DirectiveError err = DirectiveError::NO_ERROR;
        Signal result = tester_popEvent_directiveHandler(directive, err);
        ASSERT_EQ(result, Signal::stmtResponse_failure);
        ASSERT_EQ(err, DirectiveError::STACK_UNDERFLOW);
        // Clean up stack
        tester_get_m_runtime_ptr()->stack.size = 0;
    }

    // Test message size overflow doesn't happen (nasa/fprime#5307)
    {
        // Push only the severity, no message bytes, then push the largest messageSize
        tester_push<Fw::LogSeverity::SerialType>(Fw::LogSeverity::ACTIVITY_HI);
        tester_push<Fpy::StackSizeType>(0xFFFFFFFF);  // claims 0xFFFFFFFF bytes of message
        DirectiveError err = DirectiveError::NO_ERROR;
        Signal result = tester_popEvent_directiveHandler(directive, err);
        ASSERT_EQ(result, Signal::stmtResponse_failure);
        ASSERT_EQ(err, DirectiveError::STACK_UNDERFLOW);
        // Clean up stack
        tester_get_m_runtime_ptr()->stack.size = 0;
    }

    // Test empty stack underflow (can't even pop messageSize)
    {
        DirectiveError err = DirectiveError::NO_ERROR;
        Signal result = tester_popEvent_directiveHandler(directive, err);
        ASSERT_EQ(result, Signal::stmtResponse_failure);
        ASSERT_EQ(err, DirectiveError::STACK_UNDERFLOW);
    }

    // Test empty message
    {
        tester_push<Fw::LogSeverity::SerialType>(Fw::LogSeverity::ACTIVITY_HI);
        tester_push<Fpy::StackSizeType>(0);
        DirectiveError err = DirectiveError::NO_ERROR;
        Signal result = tester_popEvent_directiveHandler(directive, err);
        ASSERT_EQ(result, Signal::stmtResponse_success);
        ASSERT_EQ(err, DirectiveError::NO_ERROR);
        ASSERT_EVENTS_LogActivityHi_SIZE(1);
        ASSERT_EVENTS_LogActivityHi(0, tester_get_m_sequenceFilePath().toChar(), "");
        clearEvents();
    }
}

// ======================================================================
// Hardcoded CRC32 value tests
//
// FpySequencer uses CRC32 with init 0xFFFFFFFF and ones' complement
// finalization (~crc). These tests verify that updateCrc produces known
// expected values for known inputs.
// ======================================================================

TEST_F(FpySequencerTester, CrcHardcodedValue_123456789) {
    REQUIREMENT("FPY-SEQ-012");
    const U8 data[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    tester_init_m_computedCRC();
    tester_update_m_computedCRC(data, sizeof(data));
    U32 finalCrc = tester_finalize_m_computedCRC();
    // Standard CRC32 of "123456789" = 0xCBF43926
    ASSERT_EQ(finalCrc, static_cast<U32>(0xCBF43926))
        << "FpySequencer CRC of \"123456789\" must equal 0xCBF43926 (standard CRC32)";
}

TEST_F(FpySequencerTester, CrcHardcodedValue_DEADBEEF) {
    REQUIREMENT("FPY-SEQ-012");
    const U8 data[] = {0xDE, 0xAD, 0xBE, 0xEF};
    tester_init_m_computedCRC();
    tester_update_m_computedCRC(data, sizeof(data));
    U32 finalCrc = tester_finalize_m_computedCRC();
    // Standard CRC32 of {0xDE,0xAD,0xBE,0xEF} = 0x7C9CA35A
    ASSERT_EQ(finalCrc, static_cast<U32>(0x7C9CA35A))
        << "FpySequencer CRC of {0xDE,0xAD,0xBE,0xEF} must equal 0x7C9CA35A";
}

TEST_F(FpySequencerTester, CrcHardcodedValue_SingleByte) {
    REQUIREMENT("FPY-SEQ-012");
    const U8 data[] = {0x00};
    tester_init_m_computedCRC();
    tester_update_m_computedCRC(data, sizeof(data));
    U32 finalCrc = tester_finalize_m_computedCRC();
    // Standard CRC32 of {0x00} = 0xD202EF8D
    ASSERT_EQ(finalCrc, static_cast<U32>(0xD202EF8D)) << "FpySequencer CRC of {0x00} must equal 0xD202EF8D";
}

TEST_F(FpySequencerTester, CrcHardcodedValue_Incremental) {
    REQUIREMENT("FPY-SEQ-012");
    // Verify that incremental updateCrc calls produce the same result
    const U8 data[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    tester_init_m_computedCRC();
    tester_update_m_computedCRC(data, 4);      // "1234"
    tester_update_m_computedCRC(data + 4, 5);  // "56789"
    U32 finalCrc = tester_finalize_m_computedCRC();
    ASSERT_EQ(finalCrc, static_cast<U32>(0xCBF43926))
        << "Incremental FpySequencer CRC of \"123456789\" must equal 0xCBF43926";
}

TEST_F(FpySequencerTester, CrcHardcodedValue_Hello) {
    REQUIREMENT("FPY-SEQ-012");
    const U8 data[] = {'H', 'e', 'l', 'l', 'o'};
    tester_init_m_computedCRC();
    tester_update_m_computedCRC(data, sizeof(data));
    U32 finalCrc = tester_finalize_m_computedCRC();
    // Standard CRC32 of "Hello" = 0xF7D18982
    ASSERT_EQ(finalCrc, static_cast<U32>(0xF7D18982)) << "FpySequencer CRC of \"Hello\" must equal 0xF7D18982";
}

TEST_F(FpySequencerTester, popSerializable_success) {
    REQUIREMENT("FPY-SEQ-019");
    REQUIREMENT("FPY-SEQ-021");
    // Test successful pop with valid port and data
    FpySequencer_PopSerializableDirective directive(0, 4);  // port 0, 4 bytes

    // Push test data onto stack
    tester_push<U32>(0x12345678);

    m_serialOutHistory.clear();
    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_popSerializable_directiveHandler(directive, err);

    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 0);  // Stack should be empty

    // Verify serialOut was called correctly
    ASSERT_EQ(m_serialOutHistory.size(), 1);
    ASSERT_EQ(m_serialOutHistory[0].portNum, 0);
    ASSERT_EQ(m_serialOutHistory[0].dataSize, 4);
    // Verify data (big-endian: 0x12, 0x34, 0x56, 0x78)
    ASSERT_EQ(m_serialOutHistory[0].data[0], 0x12);
    ASSERT_EQ(m_serialOutHistory[0].data[1], 0x34);
    ASSERT_EQ(m_serialOutHistory[0].data[2], 0x56);
    ASSERT_EQ(m_serialOutHistory[0].data[3], 0x78);
}

TEST_F(FpySequencerTester, popSerializable_portIndexOutOfBounds) {
    REQUIREMENT("FPY-SEQ-019");
    REQUIREMENT("FPY-SEQ-021");
    // Test port index exceeds MAX_SERIAL_PORTS
    constexpr U32 MAX_PORTS = static_cast<U32>(Svc::Fpy::SerialPortIndex::MAX_SERIAL_PORTS);
    FpySequencer_PopSerializableDirective directive(MAX_PORTS, 4);  // port index = MAX (out of bounds)

    tester_push<U32>(0xDEADBEEF);

    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_popSerializable_directiveHandler(directive, err);

    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::SERIAL_PORT_INVALID_INDEX);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 4);  // Stack unchanged
}

TEST_F(FpySequencerTester, popSerializable_portNotConnected) {
    REQUIREMENT("FPY-SEQ-019");
    REQUIREMENT("FPY-SEQ-021");
    // Port 1 is intentionally left disconnected in connectPorts() for this test
    FpySequencer_PopSerializableDirective directive(1, 4);
    tester_push<U32>(0xABCD1234);

    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_popSerializable_directiveHandler(directive, err);

    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::SERIAL_PORT_NOT_CONNECTED);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 4);  // Stack unchanged
}

TEST_F(FpySequencerTester, popSerializable_stackUnderflow) {
    REQUIREMENT("FPY-SEQ-019");
    REQUIREMENT("FPY-SEQ-021");
    // Test not enough bytes on stack
    FpySequencer_PopSerializableDirective directive(0, 10);  // Request 10 bytes

    tester_push<U32>(0x12345678);  // Only 4 bytes available

    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_popSerializable_directiveHandler(directive, err);

    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::STACK_UNDERFLOW);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 4);  // Stack unchanged
}

TEST_F(FpySequencerTester, popSerializable_typedPortDeserializeMismatch) {
    REQUIREMENT("FPY-SEQ-019");
    REQUIREMENT("FPY-SEQ-021");
    // Port 2 is unused by other tests. Connect it to a real typed input port (not the harness's
    // serial capture) so an undersized payload produces a genuine deserialize mismatch (#5859).
    Fw::InputTimePort typedPort;
    typedPort.init();
    typedPort.addCallComp(&this->cmp, &failIfInvokedTimePortCallback);
    this->cmp.set_serialOut_OutputPort(2, &typedPort);

    // Fw::Time's serialized size is well over 1 byte, so 1 byte fails to deserialize into it
    tester_push<U8>(0xAB);

    FpySequencer_PopSerializableDirective directive(2, 1);
    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_popSerializable_directiveHandler(directive, err);

    ASSERT_EQ(result, Signal::stmtResponse_failure);
    ASSERT_EQ(err, DirectiveError::SERIAL_PORT_DESERIALIZE_FAILURE);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 1);  // Stack unchanged; nothing was popped
}

TEST_F(FpySequencerTester, popSerializable_multipleTypes) {
    REQUIREMENT("FPY-SEQ-019");
    REQUIREMENT("FPY-SEQ-021");
    // Test popping different types - push all data first, then pop one at a time

    // Push data for all three types onto stack (LIFO order - last pushed is popped first)
    // 1. First push: U8 (1 byte) - will be at bottom
    tester_push<U8>(0xAB);

    // 2. Second push: Fw::Time (11 bytes) - will be in middle
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, 7, 123, 456);
    U8* stackTop = tester_get_m_runtime_ptr()->stack.top();
    Fw::ExternalSerializeBuffer timeBuf(stackTop, Fw::Time::SERIALIZED_SIZE);
    ASSERT_EQ(timeBuf.serializeFrom(testTime), Fw::SerializeStatus::FW_SERIALIZE_OK);
    tester_get_m_runtime_ptr()->stack.size += Fw::Time::SERIALIZED_SIZE;

    // 3. Third push: DirectiveError enum (1 byte as U8 representation) - will be at top
    tester_push<U8>(static_cast<U8>(DirectiveError::STACK_OVERFLOW));

    // Verify initial stack state: 1 + 11 + 1 = 13 bytes
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 13);

    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result;

    // Pop 1: DirectiveError enum (top of stack, 1 byte)
    m_serialOutHistory.clear();
    FpySequencer_PopSerializableDirective directive1(0, sizeof(U8));
    result = tester_popSerializable_directiveHandler(directive1, err);

    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 12);  // 13 - 1 = 12
    ASSERT_EQ(m_serialOutHistory.size(), 1);
    ASSERT_EQ(m_serialOutHistory[0].dataSize, sizeof(U8));

    // Deserialize and verify enum (U8 representation)
    Fw::ExternalSerializeBuffer enumBuf(m_serialOutHistory[0].data, m_serialOutHistory[0].dataSize);
    enumBuf.setBuffLen(m_serialOutHistory[0].dataSize);
    U8 receivedEnumRaw;
    ASSERT_EQ(enumBuf.deserializeTo(receivedEnumRaw), Fw::SerializeStatus::FW_SERIALIZE_OK);
    DirectiveError receivedEnum = static_cast<DirectiveError::T>(receivedEnumRaw);
    ASSERT_EQ(receivedEnum, DirectiveError::STACK_OVERFLOW);

    // Pop 2: Fw::Time (now at top, 11 bytes)
    m_serialOutHistory.clear();
    FpySequencer_PopSerializableDirective directive2(0, Fw::Time::SERIALIZED_SIZE);
    result = tester_popSerializable_directiveHandler(directive2, err);

    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 1);  // 12 - 11 = 1
    ASSERT_EQ(m_serialOutHistory.size(), 1);
    ASSERT_EQ(m_serialOutHistory[0].dataSize, Fw::Time::SERIALIZED_SIZE);

    // Deserialize and verify Time
    Fw::ExternalSerializeBuffer recvTimeBuf(m_serialOutHistory[0].data, m_serialOutHistory[0].dataSize);
    recvTimeBuf.setBuffLen(m_serialOutHistory[0].dataSize);
    Fw::Time receivedTime;
    ASSERT_EQ(recvTimeBuf.deserializeTo(receivedTime), Fw::SerializeStatus::FW_SERIALIZE_OK);
    ASSERT_EQ(receivedTime, testTime);

    // Pop 3: U8 (last item, 1 byte)
    m_serialOutHistory.clear();
    FpySequencer_PopSerializableDirective directive3(0, 1);
    result = tester_popSerializable_directiveHandler(directive3, err);

    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(tester_get_m_runtime_ptr()->stack.size, 0);  // 1 - 1 = 0, stack empty
    ASSERT_EQ(m_serialOutHistory.size(), 1);
    ASSERT_EQ(m_serialOutHistory[0].data[0], 0xAB);
}

TEST_F(FpySequencerTester, popSerializable_differentPorts) {
    REQUIREMENT("FPY-SEQ-019");
    REQUIREMENT("FPY-SEQ-021");
    // Test sending to different port indices

    // Port 0
    FpySequencer_PopSerializableDirective directive0(0, 2);
    tester_push<U16>(0x1234);

    m_serialOutHistory.clear();
    DirectiveError err = DirectiveError::NO_ERROR;
    Signal result = tester_popSerializable_directiveHandler(directive0, err);

    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(m_serialOutHistory.size(), 1);
    ASSERT_EQ(m_serialOutHistory[0].portNum, 0);

    // Port 4 (last valid port, MAX_SERIAL_PORTS - 1) - also connected in test harness
    constexpr U32 MAX_PORTS = static_cast<U32>(Svc::Fpy::SerialPortIndex::MAX_SERIAL_PORTS);
    FpySequencer_PopSerializableDirective directive4(MAX_PORTS - 1, 2);
    tester_push<U16>(0x5678);

    m_serialOutHistory.clear();
    result = tester_popSerializable_directiveHandler(directive4, err);
    ASSERT_EQ(result, Signal::stmtResponse_success);
    ASSERT_EQ(err, DirectiveError::NO_ERROR);
    ASSERT_EQ(m_serialOutHistory.size(), 1);
    ASSERT_EQ(m_serialOutHistory[0].portNum, 4);
}

TEST_F(FpySequencerTester, RulesRandom) {
    COMMENT("Random dispatch of the Sequencer rules against a shadow model of the state and of the stack");
    REQUIREMENT("FPY-SEQ-002");
    REQUIREMENT("FPY-SEQ-012");
    REQUIREMENT("FPY-SEQ-015");
    REQUIREMENT("FPY-SEQ-018");
    REQUIREMENT("FPY-SEQ-021");
    STest::Random::seed();
    this->runRandomRules(20000);
}

TEST_F(FpySequencerTester, RulesDirectiveArguments) {
    REQUIREMENT("FPY-SEQ-021");
    this->rulesSetUp();
    this->rulesTestDirectiveArguments();
}

TEST_F(FpySequencerTester, RulesUnknownDirectives) {
    COMMENT("Statements with a directive that the sequencer does not know fail the sequence");
    this->rulesSetUp();
    this->rulesTestUnknownDirectives();
}

TEST_F(FpySequencerTester, RulesDebugTelemetry) {
    COMMENT("The telemetry of a paused sequence names the next statement");
    this->rulesSetUp();
    this->rulesTestDebugTelemetry();
}

TEST_F(FpySequencerTester, RulesCommandResponses) {
    REQUIREMENT("FPY-SEQ-010");
    REQUIREMENT("FPY-SEQ-013");
    this->rulesSetUp();
    this->rulesTestCommandResponses();
}

TEST_F(FpySequencerTester, RulesTimeouts) {
    REQUIREMENT("FPY-SEQ-007");
    REQUIREMENT("FPY-SEQ-008");
    this->rulesSetUp();
    this->rulesTestTimeouts();
}

TEST_F(FpySequencerTester, RulesTelemetryWithFullQueue) {
    COMMENT("A request for telemetry when the queue is full is dropped");
    this->rulesSetUp();
    this->rulesTestTelemetryWithFullQueue();
}

TEST_F(FpySequencerTester, RulesStackFileErrors) {
    COMMENT("Stack files that the sequencer cannot write");
    this->rulesSetUp();
    this->rulesTestStackFileErrors();
}

TEST_F(FpySequencerTester, RulesSequenceFileErrors) {
    REQUIREMENT("FPY-SEQ-011");
    REQUIREMENT("FPY-SEQ-012");
    this->rulesSetUp();
    this->rulesTestSequenceFileErrors();
}

}  // namespace Svc
