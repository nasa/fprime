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
#include <limits>
#include "Svc/CmdSequencer/test/ut/CommandBuffers.hpp"

namespace Svc {

namespace Relative {

//! The largest seconds value of a time
static const U32 MAX_SECONDS = std::numeric_limits<U32>::max();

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

void CmdSequencerTester ::DelayOverflow() {
    SequenceFiles::RelativeFile file(1, this->format);
    const char* const fileName = file.getName().toChar();
    file.write();
    // The records have a delay of 2 seconds: the seconds carry out of 32 bits
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, MAX_SECONDS - 1, 0);
    this->setTestTime(testTime);
    this->sendCmd_CS_RUN(0, 0, Fw::CmdStringArg(fileName), Svc::BlockState::NO_BLOCK);
    this->clearAndDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CmdSequencerComponentBase::OPCODE_CS_RUN, 0, Fw::CmdResponse::OK);
    this->assertDelayOverflow(fileName);
}

void CmdSequencerTester ::DelayOverflowBlock() {
    SequenceFiles::RelativeFile file(1, this->format);
    const char* const fileName = file.getName().toChar();
    file.write();
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, MAX_SECONDS, 0);
    this->setTestTime(testTime);
    this->sendCmd_CS_RUN(0, 0, Fw::CmdStringArg(fileName), Svc::BlockState::BLOCK);
    this->clearAndDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CmdSequencerComponentBase::OPCODE_CS_RUN, 0, Fw::CmdResponse::EXECUTION_ERROR);
    this->assertDelayOverflow(fileName);
}

void CmdSequencerTester ::DelayOverflowCarry() {
    // The records have a delay of 2 seconds and 999999 microseconds
    SequenceFiles::RelativeFile file(1, this->format, 999999);
    const char* const fileName = file.getName().toChar();
    file.write();
    // The seconds fit in 32 bits; the carry out of the microseconds does not
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, MAX_SECONDS - 2, 1);
    this->setTestTime(testTime);
    this->sendCmd_CS_RUN(0, 0, Fw::CmdStringArg(fileName), Svc::BlockState::NO_BLOCK);
    this->clearAndDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CmdSequencerComponentBase::OPCODE_CS_RUN, 0, Fw::CmdResponse::OK);
    this->assertDelayOverflow(fileName);
}

void CmdSequencerTester ::DelayOverflowByPort() {
    SequenceFiles::RelativeFile file(1, this->format);
    const char* const fileName = file.getName().toChar();
    file.write();
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, MAX_SECONDS, 0);
    this->setTestTime(testTime);
    // Invoke the seqRun port
    Fw::String fArg(fileName);
    Svc::SeqArgs emptyArgs{0, 0};
    this->invoke_to_seqRunIn(0, fArg, emptyArgs);
    this->clearAndDispatch();
    ASSERT_CMD_RESPONSE_SIZE(0);
    ASSERT_EVENTS_SIZE(3);
    ASSERT_EVENTS_CS_SequenceLoaded(0, fileName);
    ASSERT_EVENTS_CS_PortSequenceStarted(0, fileName);
    this->assertDelayOverflowCancel(fileName);
}

void CmdSequencerTester ::DelayOverflowManual() {
    // Two records with a delay of 2 seconds
    SequenceFiles::RelativeFile file(2, this->format);
    const char* const fileName = file.getName().toChar();
    file.write();
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, MAX_SECONDS - 2, 0);
    this->setTestTime(testTime);
    this->goToManualMode(0);
    this->loadSequence(fileName);
    // The first record is due at the largest seconds value
    this->startSequence(0, fileName);
    ASSERT_EQ(CmdSequencerComponentImpl::RUNNING, this->component.m_runMode);
    // Send the first command when it is due and complete it
    testTime.set(TimeBase::TB_WORKSTATION_TIME, MAX_SECONDS, 0);
    this->setTestTime(testTime);
    this->invoke_to_schedIn(0, 0);
    this->clearAndDispatch();
    ASSERT_from_comCmdOut_SIZE(1);
    this->invoke_to_cmdResponseIn(0, 0, 0, Fw::CmdResponse(Fw::CmdResponse::OK));
    this->clearAndDispatch();
    // The delay of the second record overflows when it is stepped
    this->stepSequence(0);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CS_RecordInvalid_SIZE(1);
    ASSERT_EVENTS_CS_RecordInvalid(0, fileName, 1, Fw::FW_DESERIALIZE_FORMAT_ERROR);
    ASSERT_from_comCmdOut_SIZE(0);
    ASSERT_EQ(CmdSequencerComponentImpl::STOPPED, this->component.m_runMode);
    ASSERT_EQ(CmdSequencerComponentImpl::Timer::CLEAR, this->component.m_cmdTimer.m_state);
    ASSERT_TLM_CS_Errors_SIZE(1);
    ASSERT_TLM_CS_Errors(0, 1);
    ASSERT_from_seqDone_SIZE(1);
    ASSERT_from_seqDone(0, 0U, 0U, Fw::CmdResponse(Fw::CmdResponse::EXECUTION_ERROR));
}

void CmdSequencerTester ::DelayAtLimit() {
    SequenceFiles::RelativeFile file(1, this->format);
    const char* const fileName = file.getName().toChar();
    file.write();
    // The records have a delay of 2 seconds: the command is due at the largest seconds value
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, MAX_SECONDS - 2, 999999);
    this->setTestTime(testTime);
    this->runSequence(0, fileName);
    ASSERT_from_comCmdOut_SIZE(0);
    ASSERT_EQ(CmdSequencerComponentImpl::RUNNING, this->component.m_runMode);
    ASSERT_EQ(CmdSequencerComponentImpl::Timer::SET, this->component.m_cmdTimer.m_state);
    const Fw::Time expected(TimeBase::TB_WORKSTATION_TIME, MAX_SECONDS, 999999);
    ASSERT_EQ(Fw::TimeComparison::EQ, Fw::Time::compare(expected, this->component.m_cmdTimer.expirationTime));
}

// ----------------------------------------------------------------------
// Private helper methods
// ----------------------------------------------------------------------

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

void CmdSequencerTester ::assertDelayOverflow(const char* const fileName) {
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_CS_SequenceLoaded(0, fileName);
    this->assertDelayOverflowCancel(fileName);
}

void CmdSequencerTester ::assertDelayOverflowCancel(const char* const fileName) {
    // The command is not sent and no timer is left running
    ASSERT_from_comCmdOut_SIZE(0);
    ASSERT_EQ(CmdSequencerComponentImpl::STOPPED, this->component.m_runMode);
    ASSERT_EQ(CmdSequencerComponentImpl::Timer::CLEAR, this->component.m_cmdTimer.m_state);
    ASSERT_EQ(CmdSequencerComponentImpl::Timer::CLEAR, this->component.m_cmdTimeoutTimer.m_state);
    ASSERT_EVENTS_CS_RecordInvalid_SIZE(1);
    ASSERT_EVENTS_CS_RecordInvalid(0, fileName, 0, Fw::FW_DESERIALIZE_FORMAT_ERROR);
    // Assert telemetry
    ASSERT_TLM_CS_Errors_SIZE(1);
    ASSERT_TLM_CS_Errors(0, 1);
    // Assert error on seqDone
    ASSERT_from_seqDone_SIZE(1);
    ASSERT_from_seqDone(0, 0U, 0U, Fw::CmdResponse(Fw::CmdResponse::EXECUTION_ERROR));
}

}  // namespace Relative

}  // namespace Svc
