// ======================================================================
// \title  Support.cpp
// \brief  Black-box, rules-based tests for CmdSequencer
//
// The component is driven only through its commands and ports, and
// observed only through its events, command responses and port calls.
// Expected behavior comes from a shadow model: whether a sequence runs,
// which sequence is loaded, how many of its commands are left, and which
// command waits for the end of the sequence.
//
// The random rules run the component in its automatic mode, with
// sequences whose commands are due at once. The manual mode has its own
// test.
// ======================================================================

#include <gtest/gtest.h>
#include <string>
#include <vector>

#include "Fw/Types/String.hpp"
#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "Svc/CmdSequencer/formats/AMPCSSequence.hpp"
#include "Svc/CmdSequencer/test/ut/CmdSequencerTester.hpp"
#include "Svc/CmdSequencer/test/ut/CommandBuffers.hpp"
#include "Svc/CmdSequencer/test/ut/SequenceFiles/AMPCS/AMPCS.hpp"
#include "Svc/CmdSequencer/test/ut/SequenceFiles/FPrime/FPrime.hpp"
#include "Svc/CmdSequencer/test/ut/SequenceFiles/ImmediateFile.hpp"

namespace Svc {

namespace {

constexpr FwEnumStoreType RULES_INSTANCE = 0;
constexpr U32 MAX_COMMANDS = 4;  //!< The sequence files hold from one command to this number

// The opcodes of the commands
constexpr FwOpcodeType OP_RUN = 0;
constexpr FwOpcodeType OP_VALIDATE = 1;
constexpr FwOpcodeType OP_CANCEL = 2;
constexpr FwOpcodeType OP_START = 3;
constexpr FwOpcodeType OP_STEP = 4;
constexpr FwOpcodeType OP_AUTO = 5;
constexpr FwOpcodeType OP_MANUAL = 6;
constexpr FwOpcodeType OP_JOIN_WAIT = 7;

//! The name of a file that does not exist
const char* const MISSING_FILE = "bin/rules_missing.bin";

//! The size of a command that is too large for a command buffer, and fits in the sequence buffer
constexpr U32 LARGE_COMMAND_SIZE = FW_COM_BUFFER_MAX_SIZE + 8;

//! A file whose only record holds a command too large for a command buffer
class LargeCommandFile : public SequenceFiles::File {
  public:
    explicit LargeCommandFile(const Format::t a_format) : File("rules_large_command", a_format) {}

    void serializeFPrime(Fw::LinearBufferBase& buffer) override {
        const U32 recordSize = sizeof(U8) + 3 * sizeof(U32) + LARGE_COMMAND_SIZE;
        SequenceFiles::FPrime::Headers::serialize(recordSize + SequenceFiles::FPrime::CRCs::SIZE, 1,
                                                  TimeBase::TB_WORKSTATION_TIME, 0, buffer);
        ASSERT_EQ(Fw::FW_SERIALIZE_OK,
                  buffer.serializeFrom(static_cast<U8>(CmdSequencerComponentImpl::Sequence::Record::RELATIVE)));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(static_cast<U32>(0)));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(static_cast<U32>(0)));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(static_cast<U32>(LARGE_COMMAND_SIZE)));
        for (U32 i = 0; i < LARGE_COMMAND_SIZE; i++) {
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(static_cast<U8>(i)));
        }
        SequenceFiles::FPrime::CRCs::serialize(buffer);
    }

    void serializeAMPCS(Fw::LinearBufferBase& buffer) override {
        SequenceFiles::AMPCS::Headers::serialize(buffer);
        const AMPCSSequence::Record::TimeFlag::Serial::t flag = AMPCSSequence::Record::TimeFlag::RELATIVE;
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(flag));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(static_cast<AMPCSSequence::Record::Time::t>(0)));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK,
                  buffer.serializeFrom(static_cast<AMPCSSequence::Record::CmdLength::t>(LARGE_COMMAND_SIZE)));
        for (U32 i = 0; i < LARGE_COMMAND_SIZE; i++) {
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(static_cast<U8>(i)));
        }
        SequenceFiles::AMPCS::CRCs::createFile(buffer, this->getName().toChar());
    }
};

//! A file that ends before the end of its records
class ShortFile : public SequenceFiles::File {
  public:
    explicit ShortFile(const Format::t a_format) : File("rules_short", a_format) {}

    //! The header tells of two records. The file holds one.
    void serializeFPrime(Fw::LinearBufferBase& buffer) override {
        SequenceFiles::FPrime::Headers::serialize(
            SequenceFiles::FPrime::Records::STANDARD_SIZE + SequenceFiles::FPrime::CRCs::SIZE, 2,
            TimeBase::TB_WORKSTATION_TIME, 0, buffer);
        Fw::Time time(TimeBase::TB_WORKSTATION_TIME, 0, 0);
        SequenceFiles::FPrime::Records::serialize(CmdSequencerComponentImpl::Sequence::Record::RELATIVE, time, 0, 1,
                                                  buffer);
        SequenceFiles::FPrime::CRCs::serialize(buffer);
    }

    //! The record tells of a command longer than the rest of the file
    void serializeAMPCS(Fw::LinearBufferBase& buffer) override {
        SequenceFiles::AMPCS::Headers::serialize(buffer);
        const AMPCSSequence::Record::TimeFlag::Serial::t flag = AMPCSSequence::Record::TimeFlag::RELATIVE;
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(flag));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(static_cast<AMPCSSequence::Record::Time::t>(0)));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(static_cast<AMPCSSequence::Record::CmdLength::t>(100)));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(static_cast<U32>(0)));
        SequenceFiles::AMPCS::CRCs::createFile(buffer, this->getName().toChar());
    }
};

}  // namespace

void CmdSequencerTester::rulesSetUp() {
    this->m_rulesGuard.m_tester = this;
    // The existing set-up leaves these two ports unconnected
    this->connect_to_seqCancelIn(0, this->component.get_seqCancelIn_InputPort(0));
    this->component.set_seqStartOut_OutputPort(0, this->get_from_seqStartOut(0));
    // The time base of the sequence files is the one of the test clock
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 1, 1));
    // The sequence files: file n holds n commands, all due at once
    for (U32 n = 1; n <= MAX_COMMANDS; n++) {
        SequenceFiles::ImmediateFile file(n, SequenceFiles::File::Format::F_PRIME);
        file.write();
        this->m_fileNames.push_back(file.getName().toChar());
    }
}

void CmdSequencerTester::rulesTearDown() {
    for (U32 n = 1; n <= MAX_COMMANDS; n++) {
        SequenceFiles::ImmediateFile file(n, SequenceFiles::File::Format::F_PRIME);
        file.remove();
    }
}

void CmdSequencerTester::runRandomScenario(U32 steps) {
    Sequencer__RunCommand runCommand;
    Sequencer__RunPort runPort;
    Sequencer__CommandResponse commandResponse;
    Sequencer__Cancel cancel;
    Sequencer__JoinWait joinWait;
    Sequencer__Validate validate;
    Sequencer__Start start;
    Sequencer__Step step;
    Sequencer__Auto autoMode;
    Sequencer__Sched sched;
    Sequencer__Ping ping;
    STest::Rule<CmdSequencerTester>* rules[] = {
        &runCommand,      &runCommand, &runPort,  &runPort,  &commandResponse, &commandResponse, &commandResponse,
        &commandResponse, &cancel,     &joinWait, &joinWait, &validate,        &start,           &step,
        &autoMode,        &sched,      &ping};
    STest::RandomScenario<CmdSequencerTester> random("Random Sequencer rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
    STest::BoundedScenario<CmdSequencerTester> bounded("Bounded random Sequencer rules", random, steps);
    const U32 applied = bounded.run(*this);
    ASSERT_EQ(steps, applied);
}

void CmdSequencerTester::dispatch() {
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, dispatchOne(this->component));
}

Fw::String CmdSequencerTester::fileName(U32 commands) const {
    return Fw::String(this->m_fileNames[commands - 1].c_str());
}

void CmdSequencerTester::checkResponse(FwOpcodeType opcode, U32 seq, Fw::CmdResponse response) {
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, opcode, seq, response);
}

void CmdSequencerTester::sendSimple(FwOpcodeType opcode, U32 seq) {
    this->clearHistory();
    switch (opcode) {
        case OP_CANCEL:
            this->sendCmd_CS_CANCEL(RULES_INSTANCE, seq);
            break;
        case OP_START:
            this->sendCmd_CS_START(RULES_INSTANCE, seq);
            break;
        case OP_STEP:
            this->sendCmd_CS_STEP(RULES_INSTANCE, seq);
            break;
        case OP_AUTO:
            this->sendCmd_CS_AUTO(RULES_INSTANCE, seq);
            break;
        case OP_MANUAL:
            this->sendCmd_CS_MANUAL(RULES_INSTANCE, seq);
            break;
        default:
            this->sendCmd_CS_JOIN_WAIT(RULES_INSTANCE, seq);
            break;
    }
    this->dispatch();
}

void CmdSequencerTester::sendRun(U32 seq, const Fw::String& name, bool block) {
    this->clearHistory();
    this->sendCmd_CS_RUN(RULES_INSTANCE, seq, name, block ? Svc::BlockState::BLOCK : Svc::BlockState::NO_BLOCK);
    this->dispatch();
}

void CmdSequencerTester::sendRunPort(const Fw::String& name) {
    this->clearHistory();
    this->invoke_to_seqRunIn(0, name, Svc::SeqArgs());
    this->dispatch();
}

void CmdSequencerTester::sendResponse(FwOpcodeType opcode, Fw::CmdResponse response) {
    this->clearHistory();
    this->invoke_to_cmdResponseIn(0, opcode, 0, response);
    this->dispatch();
}

void CmdSequencerTester::loadSequence(const Fw::String& name) {
    this->clearHistory();
    this->component.loadSequence(name);
}

void CmdSequencerTester::sendValidate(U32 seq, const Fw::StringBase& name) {
    this->clearHistory();
    this->sendCmd_CS_VALIDATE(RULES_INSTANCE, seq, name);
    this->dispatch();
}

void CmdSequencerTester::assertRecordInvalid(U32 size) {
    ASSERT_EVENTS_CS_RecordInvalid_SIZE(size);
}

void CmdSequencerTester::assertSequenceValid(U32 size) {
    ASSERT_EVENTS_CS_SequenceValid_SIZE(size);
}

void CmdSequencerTester::assertInvalidMode(U32 size) {
    ASSERT_EVENTS_CS_InvalidMode_SIZE(size);
}

void CmdSequencerTester::assertNoSequenceActive(U32 size) {
    ASSERT_EVENTS_CS_NoSequenceActive_SIZE(size);
}

void CmdSequencerTester::assertCmdStarted(U32 size) {
    ASSERT_EVENTS_CS_CmdStarted_SIZE(size);
}

void CmdSequencerTester::assertCmdStepped(U32 size) {
    ASSERT_EVENTS_CS_CmdStepped_SIZE(size);
}

void CmdSequencerTester::assertCommandComplete(U32 size) {
    ASSERT_EVENTS_CS_CommandComplete_SIZE(size);
}

void CmdSequencerTester::assertSequenceComplete(U32 size) {
    ASSERT_EVENTS_CS_SequenceComplete_SIZE(size);
}

void CmdSequencerTester::assertSequenceLoaded(U32 size) {
    ASSERT_EVENTS_CS_SequenceLoaded_SIZE(size);
}

void CmdSequencerTester::assertFileNotFound(U32 size) {
    ASSERT_EVENTS_CS_FileNotFound_SIZE(size);
}

void CmdSequencerTester::assertPortSequenceStarted(U32 size) {
    ASSERT_EVENTS_CS_PortSequenceStarted_SIZE(size);
}

void CmdSequencerTester::assertModeSwitched(U32 size) {
    ASSERT_EVENTS_CS_ModeSwitched_SIZE(size);
}

void CmdSequencerTester::assertCommandsOut(U32 size) {
    ASSERT_from_comCmdOut_SIZE(size);
}

void CmdSequencerTester::assertSeqStart(U32 size) {
    ASSERT_from_seqStartOut_SIZE(size);
}

void CmdSequencerTester::assertSeqDone(Fw::CmdResponse response) {
    ASSERT_from_seqDone_SIZE(1);
    ASSERT_from_seqDone(0, 0U, 0U, response);
}

void CmdSequencerTester::begin() {
    this->clearHistory();
    this->m_expectResponses.clear();
    this->m_expectDone.clear();
    this->m_expectCommands = 0;
    this->m_expectStarts = 0;
}

void CmdSequencerTester::check() {
    ASSERT_CMD_RESPONSE_SIZE(this->m_expectResponses.size());
    for (U32 i = 0; i < this->m_expectResponses.size(); i++) {
        const Response& expected = this->m_expectResponses[i];
        ASSERT_CMD_RESPONSE(i, expected.opcode, expected.seq, expected.response);
    }
    ASSERT_from_seqDone_SIZE(this->m_expectDone.size());
    for (U32 i = 0; i < this->m_expectDone.size(); i++) {
        ASSERT_from_seqDone(i, 0U, 0U, this->m_expectDone[i]);
    }
    ASSERT_from_comCmdOut_SIZE(this->m_expectCommands);
    if (this->m_expectCommands == 1) {
        // Command i of a sequence file has opcode i and argument i + 1
        const U32 sent = this->m_loaded - this->m_remaining;
        Fw::ComBuffer expected;
        CommandBuffers::create(expected, sent, sent + 1);
        ASSERT_from_comCmdOut(0, expected, 0U);
    }
    ASSERT_from_seqStartOut_SIZE(this->m_expectStarts);
}

void CmdSequencerTester::expectResponse(FwOpcodeType opcode, U32 seq, Fw::CmdResponse response) {
    this->m_expectResponses.push_back({opcode, seq, response});
}

void CmdSequencerTester::load(U32 commands) {
    this->m_loaded = commands;
    ASSERT_EVENTS_CS_SequenceLoaded_SIZE(1);
}

void CmdSequencerTester::start() {
    this->m_running = true;
    this->m_remaining = this->m_loaded;
    this->m_expectCommands++;
    this->m_expectStarts++;
}

void CmdSequencerTester::end(Fw::CmdResponse response) {
    this->m_running = false;
    this->m_expectDone.push_back(response);
    if (this->m_block || this->m_join) {
        this->expectResponse(this->m_waitOpcode, this->m_waitSeq, response);
    }
    this->m_block = false;
    this->m_join = false;
}

void CmdSequencerTester::cancel() {
    this->end(Fw::CmdResponse::EXECUTION_ERROR);
}

U32 CmdSequencerTester::pickFile() const {
    return (STest::Pick::lowerUpper(0, 5) == 0) ? 0 : STest::Pick::lowerUpper(1, MAX_COMMANDS);
}

Fw::String CmdSequencerTester::pickedName(U32 commands) const {
    return (commands == 0) ? Fw::String(MISSING_FILE) : this->fileName(commands);
}

// ----------------------------------------------------------------------
// Rule definitions
// ----------------------------------------------------------------------

bool CmdSequencerTester::Sequencer__RunCommand__precondition() const {
    return true;
}

void CmdSequencerTester::Sequencer__RunCommand__action() {
    this->runCommand();
}

bool CmdSequencerTester::Sequencer__RunPort__precondition() const {
    return true;
}

void CmdSequencerTester::Sequencer__RunPort__action() {
    this->runPort();
}

bool CmdSequencerTester::Sequencer__CommandResponse__precondition() const {
    return true;
}

void CmdSequencerTester::Sequencer__CommandResponse__action() {
    this->commandResponse();
}

bool CmdSequencerTester::Sequencer__Cancel__precondition() const {
    return true;
}

void CmdSequencerTester::Sequencer__Cancel__action() {
    this->cancelSequence();
}

bool CmdSequencerTester::Sequencer__JoinWait__precondition() const {
    return true;
}

void CmdSequencerTester::Sequencer__JoinWait__action() {
    this->joinWait();
}

bool CmdSequencerTester::Sequencer__Validate__precondition() const {
    return true;
}

void CmdSequencerTester::Sequencer__Validate__action() {
    this->validate();
}

bool CmdSequencerTester::Sequencer__Start__precondition() const {
    return true;
}

void CmdSequencerTester::Sequencer__Start__action() {
    this->startLoaded();
}

bool CmdSequencerTester::Sequencer__Step__precondition() const {
    return true;
}

void CmdSequencerTester::Sequencer__Step__action() {
    this->step();
}

bool CmdSequencerTester::Sequencer__Auto__precondition() const {
    return true;
}

void CmdSequencerTester::Sequencer__Auto__action() {
    this->autoMode();
}

bool CmdSequencerTester::Sequencer__Sched__precondition() const {
    return true;
}

void CmdSequencerTester::Sequencer__Sched__action() {
    this->sched();
}

bool CmdSequencerTester::Sequencer__Ping__precondition() const {
    return true;
}

void CmdSequencerTester::Sequencer__Ping__action() {
    this->ping();
}

void CmdSequencerTester::runCommand() {
    const U32 commands = this->pickFile();
    const bool block = STest::Pick::lowerUpper(0, 1) == 0;
    const U32 seq = ++this->m_seq;
    this->begin();
    this->sendCmd_CS_RUN(RULES_INSTANCE, seq, this->pickedName(commands),
                         block ? Svc::BlockState::BLOCK : Svc::BlockState::NO_BLOCK);
    this->dispatch();
    if (this->m_running) {
        // One sequence at a time
        ASSERT_EVENTS_CS_InvalidMode_SIZE(1);
        ASSERT_EVENTS_CS_JoinWaitingNotComplete_SIZE(this->m_join ? 1 : 0);
        this->expectResponse(OP_RUN, seq, Fw::CmdResponse::EXECUTION_ERROR);
    } else if (commands == 0) {
        // No file: nothing is loaded any more
        ASSERT_EVENTS_CS_FileNotFound_SIZE(1);
        this->m_loaded = 0;
        this->expectResponse(OP_RUN, seq, Fw::CmdResponse::EXECUTION_ERROR);
    } else {
        this->load(commands);
        this->start();
        if (block) {
            this->m_block = true;
            this->m_waitOpcode = OP_RUN;
            this->m_waitSeq = seq;
        } else {
            this->expectResponse(OP_RUN, seq, Fw::CmdResponse::OK);
        }
    }
    this->check();
}

void CmdSequencerTester::runPort() {
    // One time in four, the name is empty: the sequence already loaded is to run
    const bool loaded = STest::Pick::lowerUpper(0, 3) == 0;
    const U32 commands = this->pickFile();
    Fw::String name = loaded ? Fw::String("") : this->pickedName(commands);
    this->begin();
    if (STest::Pick::lowerUpper(0, 1) == 0) {
        this->invoke_to_seqRunIn(0, name, Svc::SeqArgs());
    } else {
        this->invoke_to_seqDispatchIn(0, name);
    }
    this->dispatch();
    if (this->m_running) {
        ASSERT_EVENTS_CS_InvalidMode_SIZE(1);
        this->m_expectDone.push_back(Fw::CmdResponse::EXECUTION_ERROR);
    } else if (loaded && (this->m_loaded == 0)) {
        ASSERT_EVENTS_CS_NoSequenceActive_SIZE(1);
        this->m_expectDone.push_back(Fw::CmdResponse::EXECUTION_ERROR);
    } else if ((!loaded) && (commands == 0)) {
        ASSERT_EVENTS_CS_FileNotFound_SIZE(1);
        this->m_loaded = 0;
        this->m_expectDone.push_back(Fw::CmdResponse::EXECUTION_ERROR);
    } else {
        if (!loaded) {
            this->load(commands);
        }
        this->start();
        ASSERT_EVENTS_CS_PortSequenceStarted_SIZE(1);
    }
    this->check();
}

void CmdSequencerTester::commandResponse() {
    // One time in five, the command failed
    const bool good = STest::Pick::lowerUpper(0, 4) != 0;
    // Command i of a sequence file has opcode i. One time in four, the response is for some other command.
    const FwOpcodeType awaited = this->m_loaded - this->m_remaining;
    const FwOpcodeType opcode = (STest::Pick::lowerUpper(0, 3) != 0) ? awaited : STest::Pick::lowerUpper(0, 100);
    this->begin();
    this->invoke_to_cmdResponseIn(0, opcode, STest::Pick::any(),
                                  good ? Fw::CmdResponse::OK : Fw::CmdResponse::EXECUTION_ERROR);
    this->dispatch();
    if ((!this->m_running) || (opcode != awaited)) {
        ASSERT_EVENTS_CS_UnexpectedCompletion_SIZE(1);
    } else if (!good) {
        ASSERT_EVENTS_CS_CommandError_SIZE(1);
        this->cancel();
    } else {
        ASSERT_EVENTS_CS_CommandComplete_SIZE(1);
        this->m_remaining--;
        if (this->m_remaining == 0) {
            // The end of the sequence: nothing is loaded any more
            ASSERT_EVENTS_CS_SequenceComplete_SIZE(1);
            this->m_loaded = 0;
            this->end(Fw::CmdResponse::OK);
        } else {
            this->m_expectCommands++;
        }
    }
    this->check();
}

void CmdSequencerTester::cancelSequence() {
    const bool byCommand = STest::Pick::lowerUpper(0, 1) == 0;
    const U32 seq = ++this->m_seq;
    this->begin();
    if (byCommand) {
        this->sendCmd_CS_CANCEL(RULES_INSTANCE, seq);
    } else {
        this->invoke_to_seqCancelIn(0);
    }
    this->dispatch();
    if (this->m_running) {
        ASSERT_EVENTS_CS_SequenceCanceled_SIZE(1);
        this->cancel();
    } else {
        ASSERT_EVENTS_CS_NoSequenceActive_SIZE(1);
    }
    if (byCommand) {
        this->expectResponse(OP_CANCEL, seq, Fw::CmdResponse::OK);
    }
    this->check();
}

void CmdSequencerTester::joinWait() {
    const U32 seq = ++this->m_seq;
    this->begin();
    this->sendCmd_CS_JOIN_WAIT(RULES_INSTANCE, seq);
    this->dispatch();
    if (!this->m_running) {
        ASSERT_EVENTS_CS_NoSequenceActive_SIZE(1);
        this->expectResponse(OP_JOIN_WAIT, seq, Fw::CmdResponse::OK);
    } else if (this->m_block || this->m_join) {
        // A command waits already
        ASSERT_EVENTS_CS_JoinWaitingNotComplete_SIZE(1);
        this->expectResponse(OP_JOIN_WAIT, seq, Fw::CmdResponse::EXECUTION_ERROR);
    } else {
        ASSERT_EVENTS_CS_JoinWaiting_SIZE(1);
        this->m_join = true;
        this->m_waitOpcode = OP_JOIN_WAIT;
        this->m_waitSeq = seq;
    }
    this->check();
}

void CmdSequencerTester::validate() {
    const U32 commands = this->pickFile();
    const U32 seq = ++this->m_seq;
    this->begin();
    this->sendCmd_CS_VALIDATE(RULES_INSTANCE, seq, this->pickedName(commands));
    this->dispatch();
    if (this->m_running) {
        ASSERT_EVENTS_CS_InvalidMode_SIZE(1);
        this->expectResponse(OP_VALIDATE, seq, Fw::CmdResponse::EXECUTION_ERROR);
    } else {
        // Good file or not, nothing is loaded any more
        this->m_loaded = 0;
        ASSERT_EVENTS_CS_SequenceValid_SIZE((commands == 0) ? 0 : 1);
        ASSERT_EVENTS_CS_FileNotFound_SIZE((commands == 0) ? 1 : 0);
        this->expectResponse(OP_VALIDATE, seq,
                             (commands == 0) ? Fw::CmdResponse::EXECUTION_ERROR : Fw::CmdResponse::OK);
    }
    this->check();
}

void CmdSequencerTester::startLoaded() {
    const U32 seq = ++this->m_seq;
    this->begin();
    this->sendCmd_CS_START(RULES_INSTANCE, seq);
    this->dispatch();
    if (this->m_running) {
        // The component looks first for a command of the sequence that is not sent yet
        ASSERT_EVENTS_CS_NoSequenceActive_SIZE((this->m_remaining == 1) ? 1 : 0);
        ASSERT_EVENTS_CS_InvalidMode_SIZE((this->m_remaining == 1) ? 0 : 1);
        this->expectResponse(OP_START, seq, Fw::CmdResponse::EXECUTION_ERROR);
    } else if (this->m_loaded == 0) {
        ASSERT_EVENTS_CS_NoSequenceActive_SIZE(1);
        this->expectResponse(OP_START, seq, Fw::CmdResponse::EXECUTION_ERROR);
    } else {
        // A sequence that was canceled is still loaded, and starts again
        ASSERT_EVENTS_CS_CmdStarted_SIZE(1);
        this->start();
        this->expectResponse(OP_START, seq, Fw::CmdResponse::OK);
    }
    this->check();
}

void CmdSequencerTester::step() {
    const U32 seq = ++this->m_seq;
    this->begin();
    this->sendCmd_CS_STEP(RULES_INSTANCE, seq);
    this->dispatch();
    ASSERT_EVENTS_CS_InvalidMode_SIZE(1);
    this->expectResponse(OP_STEP, seq, Fw::CmdResponse::EXECUTION_ERROR);
    this->check();
}

void CmdSequencerTester::autoMode() {
    const U32 seq = ++this->m_seq;
    this->begin();
    this->sendCmd_CS_AUTO(RULES_INSTANCE, seq);
    this->dispatch();
    ASSERT_EVENTS_CS_InvalidMode_SIZE(this->m_running ? 1 : 0);
    ASSERT_EVENTS_CS_ModeSwitched_SIZE(this->m_running ? 0 : 1);
    this->expectResponse(OP_AUTO, seq, this->m_running ? Fw::CmdResponse::EXECUTION_ERROR : Fw::CmdResponse::OK);
    this->check();
}

void CmdSequencerTester::sched() {
    this->begin();
    this->invoke_to_schedIn(0, 0);
    this->dispatch();
    ASSERT_EVENTS_SIZE(0);
    this->check();
}

void CmdSequencerTester::ping() {
    const U32 key = STest::Pick::any();
    this->begin();
    this->invoke_to_pingIn(0, key);
    this->dispatch();
    ASSERT_from_pingOut_SIZE(1);
    ASSERT_from_pingOut(0, key);
    this->check();
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void CmdSequencerTester::rulesTestRandom() {
    this->runRandomScenario(20000);
}

void CmdSequencerTester::rulesTestManualMode() {
    this->sendSimple(OP_MANUAL, 1);
    this->checkResponse(OP_MANUAL, 1, Fw::CmdResponse::OK);
    this->assertModeSwitched(1);

    // A run that waits for the end of the sequence is refused: the answer would never come
    this->sendRun(2, this->fileName(2), true);
    this->checkResponse(OP_RUN, 2, Fw::CmdResponse::EXECUTION_ERROR);
    this->assertInvalidMode(1);
    this->assertSequenceLoaded(0);
    // A run by port is refused
    this->sendRunPort(this->fileName(2));
    this->assertInvalidMode(1);
    this->assertSeqDone(Fw::CmdResponse::EXECUTION_ERROR);

    // A run that does not wait loads the sequence, and sends no command
    this->sendRun(3, this->fileName(2), false);
    this->checkResponse(OP_RUN, 3, Fw::CmdResponse::OK);
    this->assertSequenceLoaded(1);
    this->assertCommandsOut(0);
    this->assertSeqStart(0);
    // A step is refused before the start
    this->sendSimple(OP_STEP, 4);
    this->checkResponse(OP_STEP, 4, Fw::CmdResponse::EXECUTION_ERROR);
    this->assertInvalidMode(1);

    // The start sends the first command
    this->sendSimple(OP_START, 5);
    this->checkResponse(OP_START, 5, Fw::CmdResponse::OK);
    this->assertCmdStarted(1);
    this->assertCommandsOut(1);
    this->assertSeqStart(1);
    // The end of the first command sends nothing
    this->sendResponse(0, Fw::CmdResponse::OK);
    this->assertCommandComplete(1);
    this->assertCommandsOut(0);
    // A step sends the second command, which is the last
    this->sendSimple(OP_STEP, 6);
    this->checkResponse(OP_STEP, 6, Fw::CmdResponse::OK);
    this->assertCmdStepped(1);
    this->assertCommandsOut(1);
    // One more step finds no command
    this->sendSimple(OP_STEP, 7);
    this->checkResponse(OP_STEP, 7, Fw::CmdResponse::EXECUTION_ERROR);
    this->assertNoSequenceActive(1);
    this->assertCommandsOut(0);
    // The end of the last command is the end of the sequence
    this->sendResponse(1, Fw::CmdResponse::OK);
    this->assertCommandComplete(1);
    this->assertSequenceComplete(1);
    this->assertSeqDone(Fw::CmdResponse::OK);

    // Back to the automatic mode
    this->sendSimple(OP_AUTO, 8);
    this->checkResponse(OP_AUTO, 8, Fw::CmdResponse::OK);
}

void CmdSequencerTester::rulesTestLoadSequence() {
    // A file that does not exist leaves nothing to run
    this->loadSequence(Fw::String(MISSING_FILE));
    this->assertFileNotFound(1);
    this->sendRunPort(Fw::String(""));
    this->assertNoSequenceActive(1);
    this->assertSeqDone(Fw::CmdResponse::EXECUTION_ERROR);
    // A good file runs
    this->loadSequence(this->fileName(1));
    this->assertSequenceLoaded(1);
    this->sendRunPort(Fw::String(""));
    this->assertPortSequenceStarted(1);
    this->assertCommandsOut(1);
    this->assertSeqStart(1);
    this->sendResponse(0, Fw::CmdResponse::OK);
    this->assertSequenceComplete(1);
    this->assertSeqDone(Fw::CmdResponse::OK);
}

namespace {

//! Check that the validation of a file fails on its first record
void checkRecordInvalid(CmdSequencerTester& tester, SequenceFiles::File& file) {
    file.write();
    tester.sendValidate(1, file.getName());
    file.remove();
    if (file.format == SequenceFiles::File::Format::AMPCS) {
        SequenceFiles::AMPCS::CRCs::removeFile(file.getName().toChar());
    }
    tester.checkResponse(OP_VALIDATE, 1, Fw::CmdResponse::EXECUTION_ERROR);
    tester.assertRecordInvalid(1);
    tester.assertSequenceValid(0);
}

}  // namespace

void CmdSequencerTester::rulesTestBadRecords() {
    LargeCommandFile large(SequenceFiles::File::Format::F_PRIME);
    checkRecordInvalid(*this, large);
    ShortFile shortFile(SequenceFiles::File::Format::F_PRIME);
    checkRecordInvalid(*this, shortFile);
}

void CmdSequencerTester::rulesTestBadRecordsAMPCS() {
    LargeCommandFile large(SequenceFiles::File::Format::AMPCS);
    checkRecordInvalid(*this, large);
    ShortFile shortFile(SequenceFiles::File::Format::AMPCS);
    checkRecordInvalid(*this, shortFile);
}

}  // namespace Svc
