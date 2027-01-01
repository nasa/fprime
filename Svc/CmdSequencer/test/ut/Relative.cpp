// ======================================================================
// \title  Relative.cpp
// \author Canham/Bocchino
// \brief  Test relative command sequences
//
// \copyright
// Copyright (C) 2009-2018 California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
// ======================================================================

#include "Svc/CmdSequencer/test/ut/Relative.hpp"
#include "Fw/Com/ComPacket.hpp"
#include "Svc/CmdSequencer/test/ut/CommandBuffers.hpp"

namespace Svc {

namespace Relative {

// ----------------------------------------------------------------------
// Constructors
// ----------------------------------------------------------------------

CmdSequencerTester ::CmdSequencerTester(const SequenceFiles::File::Format::t a_format)
    : MixedRelativeBase::CmdSequencerTester(a_format) {}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void CmdSequencerTester ::AutoByCommand() {
    const U32 numRecords = 3;
    SequenceFiles::RelativeFile file(numRecords, this->format);
    const U32 numCommands = numRecords;
    const U32 bound = numCommands;
    this->parameterizedAutoByCommand(file, numCommands, bound);
}

void CmdSequencerTester ::Validate() {
    const U32 numRecords = 5;
    SequenceFiles::RelativeFile file(numRecords, this->format);
    this->parameterizedValidate(file);
}

void CmdSequencerTester ::StepWhileRecordPending() {
    const U32 numRecords = 2;
    SequenceFiles::RelativeFile file(numRecords, this->format);
    // Set the time
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, 1, 0);
    this->setTestTime(testTime);
    // Write the file
    const char* const fileName = file.getName().toChar();
    file.write();
    // Load the sequence in manual mode
    this->goToManualMode(10);
    this->runSequence(0, fileName);
    ASSERT_from_comCmdOut_SIZE(0);
    // Start: the first relative record arms the command timer
    this->startSequence(14, fileName);
    ASSERT_from_comCmdOut_SIZE(0);
    ASSERT_EQ(CmdSequencerComponentImpl::Timer::SET, this->component.m_cmdTimer.m_state);
    const Fw::Time pendingTime = this->component.m_cmdTimer.expirationTime;
    // Step again before the record is dispatched: rejected, pending record kept
    const U32 stepCmdSeq = 12;
    this->sendCmd_CS_STEP(0, stepCmdSeq);
    this->clearAndDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CmdSequencerComponentImpl::OPCODE_CS_STEP, stepCmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CS_StepRecordPending_SIZE(1);
    ASSERT_EVENTS_CS_StepRecordPending(0, fileName, pendingTime.getSeconds(), pendingTime.getUSeconds());
    ASSERT_from_comCmdOut_SIZE(0);
    ASSERT_EQ(CmdSequencerComponentImpl::Timer::SET, this->component.m_cmdTimer.m_state);
    ASSERT_EQ(Fw::TimeComparison::EQ, Fw::Time::compare(pendingTime, this->component.m_cmdTimer.expirationTime));
    // The first record still goes out once its time tag is reached
    this->setTestTime(pendingTime);
    this->invoke_to_schedIn(0, 0);
    this->clearAndDispatch();
    Fw::ComBuffer comBuff;
    CommandBuffers::create(comBuff, 0, 1);
    ASSERT_from_comCmdOut_SIZE(1);
    ASSERT_from_comCmdOut(0, comBuff, 0U);
    ASSERT_EQ(CmdSequencerComponentImpl::Timer::CLEAR, this->component.m_cmdTimer.m_state);
    // With the timer cleared, the next step is accepted again and arms the timer for record 1
    this->stepSequence(13);
    ASSERT_EVENTS_CS_StepRecordPending_SIZE(0);
    ASSERT_EQ(CmdSequencerComponentImpl::Timer::SET, this->component.m_cmdTimer.m_state);
}

void CmdSequencerTester ::StaleCommandResponse() {
    const U32 numRecords = 2;
    SequenceFiles::RelativeFile file(numRecords, this->format);
    const char* const fileName = file.getName().toChar();
    this->runRelativeSequence(file);
    // A response while record 0 still waits for its time tag answers no dispatched command
    this->invoke_to_cmdResponseIn(0, 0, 0, Fw::CmdResponse::EXECUTION_ERROR);
    this->clearAndDispatch();
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CS_UnexpectedCompletion(0, 0);
    ASSERT_EQ(CmdSequencerComponentImpl::RUNNING, this->component.m_runMode);
    ASSERT_EQ(CmdSequencerComponentImpl::Timer::SET, this->component.m_cmdTimer.m_state);
    this->dispatchFirstRecord();
    ASSERT_EQ(CmdSequencerComponentImpl::Timer::SET, this->component.m_cmdTimeoutTimer.m_state);
    // A response for another opcode neither fails nor completes the dispatched command
    const FwOpcodeType staleOpcode = 0x10;
    const Fw::CmdResponse staleResponses[] = {Fw::CmdResponse::EXECUTION_ERROR, Fw::CmdResponse::OK};
    for (const Fw::CmdResponse& staleResponse : staleResponses) {
        this->invoke_to_cmdResponseIn(0, staleOpcode, 0, staleResponse);
        this->clearAndDispatch();
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_CS_UnexpectedCompletion(0, staleOpcode);
        ASSERT_TLM_SIZE(0);
        ASSERT_from_seqDone_SIZE(0);
    }
    ASSERT_EQ(CmdSequencerComponentImpl::RUNNING, this->component.m_runMode);
    ASSERT_EQ(0U, this->component.m_executedCount);
    ASSERT_EQ(CmdSequencerComponentImpl::Timer::SET, this->component.m_cmdTimeoutTimer.m_state);
    // The matching response completes the command and arms the timer for record 1
    this->invoke_to_cmdResponseIn(0, 0, 0, Fw::CmdResponse::OK);
    this->clearAndDispatch();
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CS_CommandComplete(0, fileName, 0, 0);
    ASSERT_EQ(1U, this->component.m_executedCount);
    ASSERT_EQ(CmdSequencerComponentImpl::Timer::SET, this->component.m_cmdTimer.m_state);
}

void CmdSequencerTester ::MalformedCommandResponse(const bool truncated) {
    const U32 numRecords = 2;
    SequenceFiles::RelativeFile file(numRecords, this->format);
    const char* const fileName = file.getName().toChar();
    this->runRelativeSequence(file);
    this->dispatchFirstRecord();
    // Replace the dispatched record with a buffer the command dispatcher cannot decode
    Fw::ComBuffer& command = this->component.m_record.m_command;
    command.resetSer();
    const FwPacketDescriptorType descriptor =
        truncated ? Fw::ComPacketType::FW_PACKET_COMMAND : Fw::ComPacketType::FW_PACKET_TELEM;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, command.serializeFrom(descriptor));
    if (not truncated) {
        const FwOpcodeType recordOpcode = 0x20;
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, command.serializeFrom(recordOpcode));
    }
    // The dispatcher rejects such a buffer with opcode 0; that response must still fail the sequence
    this->invoke_to_cmdResponseIn(0, 0, 0, Fw::CmdResponse::VALIDATION_ERROR);
    this->clearAndDispatch();
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CS_CommandError(0, fileName, 0, 0, Fw::CmdResponse::VALIDATION_ERROR);
    ASSERT_from_seqDone_SIZE(1);
    ASSERT_from_seqDone(0, 0U, 0U, Fw::CmdResponse(Fw::CmdResponse::EXECUTION_ERROR));
    ASSERT_EQ(CmdSequencerComponentImpl::STOPPED, this->component.m_runMode);
    ASSERT_EQ(CmdSequencerComponentImpl::Timer::CLEAR, this->component.m_cmdTimeoutTimer.m_state);
}

void CmdSequencerTester ::TimeBaseChangeWhileRecordPending() {
    const U32 numRecords = 2;
    SequenceFiles::RelativeFile file(numRecords, this->format);
    this->runRelativeSequence(file);
    // The clock moves to another time base, far past the time tag
    const Fw::Time pendingTime = this->component.m_cmdTimer.expirationTime;
    this->setTestTime(Fw::Time(TimeBase::TB_PROC_TIME, pendingTime.getSeconds() + 1000, 0));
    this->invoke_to_schedIn(0, 0);
    this->clearAndDispatch();
    this->assertCanceledForTimeBase(file.getName().toChar(), TimeBase::TB_PROC_TIME);
}

void CmdSequencerTester ::TimeBaseChangeWhileCommandRunning() {
    const U32 numRecords = 2;
    SequenceFiles::RelativeFile file(numRecords, this->format);
    this->runRelativeSequence(file);
    this->dispatchFirstRecord();
    ASSERT_EQ(CmdSequencerComponentImpl::Timer::SET, this->component.m_cmdTimeoutTimer.m_state);
    // The clock moves to another time base, before the command timeout
    this->setTestTime(Fw::Time(TimeBase::TB_PROC_TIME, 0, 0));
    this->invoke_to_schedIn(0, 0);
    this->clearAndDispatch();
    ASSERT_EVENTS_CS_SequenceTimeout_SIZE(0);
    this->assertCanceledForTimeBase(file.getName().toChar(), TimeBase::TB_PROC_TIME);
}

void CmdSequencerTester ::TimeBaseChangeBetweenCommands() {
    const U32 numRecords = 2;
    SequenceFiles::RelativeFile file(numRecords, this->format);
    this->runRelativeSequence(file);
    this->dispatchFirstRecord();
    // The clock moves to another time base while no timer is set
    this->component.m_cmdTimeoutTimer.clear();
    this->setTestTime(Fw::Time(TimeBase::TB_PROC_TIME, 1000, 0));
    this->invoke_to_schedIn(0, 0);
    this->clearAndDispatch();
    ASSERT_EVENTS_SIZE(0);
    ASSERT_EQ(CmdSequencerComponentImpl::RUNNING, this->component.m_runMode);
    // Record 0 completes: the time tag of record 1 is set in the time base of the sequence
    this->invoke_to_cmdResponseIn(0, 0, 0, Fw::CmdResponse::OK);
    this->clearAndDispatch();
    ASSERT_from_comCmdOut_SIZE(0);
    ASSERT_EQ(CmdSequencerComponentImpl::Timer::SET, this->component.m_cmdTimer.m_state);
    // The next schedIn call detects the change
    this->invoke_to_schedIn(0, 0);
    this->clearAndDispatch();
    this->assertCanceledForTimeBase(file.getName().toChar(), TimeBase::TB_PROC_TIME);
}

void CmdSequencerTester ::TimeBaseChangeWhileBlocking() {
    const U32 numRecords = 2;
    SequenceFiles::RelativeFile file(numRecords, this->format);
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 1, 0));
    const char* const fileName = file.getName().toChar();
    file.write();
    const U32 runCmdSeq = 7;
    this->sendCmd_CS_RUN(0, runCmdSeq, Fw::CmdStringArg(fileName), Svc::BlockState::BLOCK);
    this->clearAndDispatch();
    ASSERT_CMD_RESPONSE_SIZE(0);
    ASSERT_EQ(CmdSequencerComponentImpl::Timer::SET, this->component.m_cmdTimer.m_state);
    this->setTestTime(Fw::Time(TimeBase::TB_PROC_TIME, 1000, 0));
    this->invoke_to_schedIn(0, 0);
    this->clearAndDispatch();
    this->assertCanceledForTimeBase(fileName, TimeBase::TB_PROC_TIME);
    // The blocked CS_RUN is answered with an error
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CmdSequencerComponentBase::OPCODE_CS_RUN, runCmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
}

void CmdSequencerTester ::DuplicateResponseInManualMode() {
    const U32 numRecords = 2;
    SequenceFiles::RelativeFile file(numRecords, this->format);
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 1, 0));
    const char* const fileName = file.getName().toChar();
    file.write();
    this->goToManualMode(10);
    this->runSequence(0, fileName);
    // A response before any command is dispatched answers nothing
    this->invoke_to_cmdResponseIn(0, 0, 0, Fw::CmdResponse::OK);
    this->clearAndDispatch();
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CS_UnexpectedCompletion(0, 0);
    ASSERT_EQ(0U, this->component.m_executedCount);
    // Start: record 0 is dispatched once its time tag is reached, then completes
    this->startSequence(14, fileName);
    this->dispatchFirstRecord();
    this->invoke_to_cmdResponseIn(0, 0, 0, Fw::CmdResponse::OK);
    this->clearAndDispatch();
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CS_CommandComplete(0, fileName, 0, 0);
    ASSERT_EQ(1U, this->component.m_executedCount);
    // A second response with the same opcode, successful or not, is ignored until the next step
    const Fw::CmdResponse duplicates[] = {Fw::CmdResponse::OK, Fw::CmdResponse::EXECUTION_ERROR};
    for (const Fw::CmdResponse& duplicate : duplicates) {
        this->invoke_to_cmdResponseIn(0, 0, 0, duplicate);
        this->clearAndDispatch();
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_CS_UnexpectedCompletion(0, 0);
        ASSERT_EQ(1U, this->component.m_executedCount);
        ASSERT_EQ(CmdSequencerComponentImpl::RUNNING, this->component.m_runMode);
        ASSERT_from_seqDone_SIZE(0);
    }
}

void CmdSequencerTester ::ResponseWhileSteppedRecordPending() {
    const U32 numRecords = 3;
    SequenceFiles::RelativeFile file(numRecords, this->format);
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 1, 0));
    const char* const fileName = file.getName().toChar();
    file.write();
    this->goToManualMode(10);
    this->runSequence(0, fileName);
    this->startSequence(14, fileName);
    this->dispatchFirstRecord();
    // Step past record 0 before it is answered: record 1 waits for its time tag
    this->stepSequence(13);
    ASSERT_from_comCmdOut_SIZE(0);
    ASSERT_EQ(CmdSequencerComponentImpl::Timer::SET, this->component.m_cmdTimer.m_state);
    // Neither the late response to record 0 nor a response with the opcode of record 1 is awaited
    const FwOpcodeType opcodes[] = {0, 1};
    for (const FwOpcodeType opcode : opcodes) {
        this->invoke_to_cmdResponseIn(0, opcode, 0, Fw::CmdResponse::EXECUTION_ERROR);
        this->clearAndDispatch();
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_CS_UnexpectedCompletion(0, opcode);
        ASSERT_EQ(0U, this->component.m_executedCount);
        ASSERT_EQ(CmdSequencerComponentImpl::RUNNING, this->component.m_runMode);
        ASSERT_from_seqDone_SIZE(0);
        ASSERT_EQ(CmdSequencerComponentImpl::Timer::SET, this->component.m_cmdTimer.m_state);
    }
    // Record 1 is dispatched at its time tag and its response is then accepted
    this->setTestTime(this->component.m_cmdTimer.expirationTime);
    this->invoke_to_schedIn(0, 0);
    this->clearAndDispatch();
    ASSERT_from_comCmdOut_SIZE(1);
    this->invoke_to_cmdResponseIn(0, 1, 0, Fw::CmdResponse::OK);
    this->clearAndDispatch();
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CS_CommandComplete(0, fileName, 0, 1);
    ASSERT_EQ(1U, this->component.m_executedCount);
}

// ----------------------------------------------------------------------
// Private helper methods
// ----------------------------------------------------------------------

void CmdSequencerTester ::runRelativeSequence(SequenceFiles::File& file) {
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 1, 0));
    const char* const fileName = file.getName().toChar();
    file.write();
    this->runSequence(0, fileName);
    ASSERT_EQ(CmdSequencerComponentImpl::Timer::SET, this->component.m_cmdTimer.m_state);
}

void CmdSequencerTester ::dispatchFirstRecord() {
    this->setTestTime(this->component.m_cmdTimer.expirationTime);
    this->invoke_to_schedIn(0, 0);
    this->clearAndDispatch();
    Fw::ComBuffer comBuff;
    CommandBuffers::create(comBuff, 0, 1);
    ASSERT_from_comCmdOut_SIZE(1);
    ASSERT_from_comCmdOut(0, comBuff, 0U);
    ASSERT_EQ(CmdSequencerComponentImpl::Timer::CLEAR, this->component.m_cmdTimer.m_state);
}

void CmdSequencerTester ::assertCanceledForTimeBase(const char* const fileName, const TimeBase newTimeBase) {
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CS_TimeBaseMismatch_SIZE(1);
    ASSERT_EVENTS_CS_TimeBaseMismatch(0, fileName, newTimeBase, TimeBase::TB_WORKSTATION_TIME);
    ASSERT_TLM_CS_Errors_SIZE(1);
    ASSERT_from_comCmdOut_SIZE(0);
    ASSERT_from_seqDone_SIZE(1);
    ASSERT_from_seqDone(0, 0U, 0U, Fw::CmdResponse(Fw::CmdResponse::EXECUTION_ERROR));
    ASSERT_EQ(CmdSequencerComponentImpl::STOPPED, this->component.m_runMode);
    ASSERT_EQ(CmdSequencerComponentImpl::Timer::CLEAR, this->component.m_cmdTimer.m_state);
    ASSERT_EQ(CmdSequencerComponentImpl::Timer::CLEAR, this->component.m_cmdTimeoutTimer.m_state);
}

void CmdSequencerTester ::executeCommandsAuto(const char* const fileName,
                                              const U32 numCommands,
                                              const U32 bound,
                                              const CmdExecMode::t mode) {
    for (U32 i = 0; i < numCommands; ++i) {
        // Set the time to after time of command
        Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, 2 * i + 3, 0);
        this->setTestTime(testTime);
        // Run a cycle. Should dispatch timed command
        this->invoke_to_schedIn(0, 0);
        this->clearAndDispatch();
        // Assert that timer is clear
        ASSERT_EQ(CmdSequencerComponentImpl::Timer::CLEAR, this->component.m_cmdTimer.m_state);
        // Check command buffer
        Fw::ComBuffer comBuff;
        CommandBuffers::create(comBuff, i, i + 1);
        ASSERT_from_comCmdOut_SIZE(1);
        ASSERT_from_comCmdOut(0, comBuff, 0U);
        // Send status back
        this->invoke_to_cmdResponseIn(0, i, 0, Fw::CmdResponse::OK);
        this->clearAndDispatch();
        if (i < numCommands - 1) {
            // Assert events
            ASSERT_EVENTS_SIZE(1);
            ASSERT_EVENTS_CS_CommandComplete(0, fileName, i, i);
            // Assert telemetry
            ASSERT_TLM_SIZE(1);
            ASSERT_TLM_CS_CommandsExecuted(0, i + 1);
            // Assert that timer is set for next i
            ASSERT_EQ(CmdSequencerComponentImpl::Timer::SET, this->component.m_cmdTimer.m_state);
        } else {
            // Assert events
            ASSERT_EVENTS_SIZE(2);
            ASSERT_EVENTS_CS_CommandComplete(0, fileName, i, i);
            ASSERT_EVENTS_CS_SequenceComplete_SIZE(1);
            // Assert telemetry
            ASSERT_TLM_SIZE(3);
            ASSERT_TLM_CS_SequencesCompleted(0, 1);
            ASSERT_TLM_CS_CommandsExecuted(0, i + 1);
            // Current sequence channel is cleared on completion
            ASSERT_TLM_CS_CurrentSequence(0, this->component.NO_SEQ.toChar());
            // Assert that timer is clear
            ASSERT_EQ(CmdSequencerComponentImpl::Timer::CLEAR, this->component.m_cmdTimer.m_state);
            // Assert command complete on seqDone
            ASSERT_from_seqDone_SIZE(1);
            ASSERT_from_seqDone(0, 0U, 0U, Fw::CmdResponse(Fw::CmdResponse::OK));
        }
        // No port call
        ASSERT_from_comCmdOut_SIZE(0);
        // Run a cycle. Should be no output.
        this->invoke_to_schedIn(0, 0);
        this->clearAndDispatch();
        ASSERT_from_comCmdOut_SIZE(0);
        // Command and sequence complete EVR
        ASSERT_EVENTS_SIZE(0);
        ASSERT_TLM_SIZE(0);
    }
}

}  // namespace Relative

}  // namespace Svc
