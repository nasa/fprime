// ======================================================================
// \title  Support.cpp
// \brief  Set-up, handlers, helpers and scenario of the black-box, rules-based tests of SeqDispatcher
// ======================================================================

#include "Svc/SeqDispatcher/test/ut/SeqDispatcherTester.hpp"

#include <Fw/Test/UnitTest.hpp>
#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"

namespace Svc {

constexpr FwOpcodeType SeqDispatcherTester::OPCODE_RUN;
constexpr FwOpcodeType SeqDispatcherTester::OPCODE_RUN_ARGS;
constexpr FwOpcodeType SeqDispatcherTester::OPCODE_LOG_STATUS;
constexpr FwOpcodeType SeqDispatcherTester::OPCODE_CANCEL_NAME;
constexpr FwOpcodeType SeqDispatcherTester::OPCODE_CANCEL_ALL;

// ----------------------------------------------------------------------
// Set-up
// ----------------------------------------------------------------------

void SeqDispatcherTester::rulesSetUp() {
    this->m_dispatched = 0;
    this->m_errors = 0;
    this->m_canceled = 0;
    this->m_nextCmdSeq = 0;
}

// ----------------------------------------------------------------------
// Handlers for typed from ports
// ----------------------------------------------------------------------

void SeqDispatcherTester::from_seqRunOut_handler(FwIndexType portNum,
                                                 const Fw::StringBase& filename,
                                                 const Svc::SeqArgs& args) {
    this->pushFromPortEntry_seqRunOut(filename, args);
    this->m_runPorts.push_back(portNum);
}

void SeqDispatcherTester::from_seqCancelOut_handler(FwIndexType portNum) {
    this->pushFromPortEntry_seqCancelOut();
    this->m_cancelPorts.push_back(portNum);
}

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------

U32 SeqDispatcherTester::available() const {
    U32 count = 0;
    for (const Slot& slot : this->m_slots) {
        count += (slot.state == SeqDispatcher_CmdSequencerState::AVAILABLE) ? 1 : 0;
    }
    return count;
}

FwIndexType SeqDispatcherTester::nextAvailable() const {
    for (FwIndexType i = 0; i < SeqDispatcherSequencerPorts; i++) {
        if (this->m_slots[i].state == SeqDispatcher_CmdSequencerState::AVAILABLE) {
            return i;
        }
    }
    return -1;
}

Fw::String SeqDispatcherTester::pickName() {
    static const char* const names[] = {"a.bin", "b.bin", "c.bin"};
    return Fw::String(names[STest::Pick::startLength(0, FW_NUM_ARRAY_ELEMENTS(names))]);
}

Svc::SeqArgs SeqDispatcherTester::pickArgs() {
    return Svc::SeqArgs(STest::Pick::lowerUpper(0, SequenceArgumentsMaxSize), static_cast<U8>(STest::Pick::any()));
}

void SeqDispatcherTester::dispatch() {
    this->m_runPorts.clear();
    this->m_cancelPorts.clear();
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, dispatchOne(this->component));
}

void SeqDispatcherTester::checkRun(bool isCommand,
                                   FwOpcodeType opCode,
                                   U32 cmdSeq,
                                   const Fw::String& name,
                                   Svc::BlockState block,
                                   const Svc::SeqArgs& args) {
    const FwIndexType idx = this->nextAvailable();
    if (idx == -1) {
        // Nothing can take the sequence: warn, and fail a command
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_NoAvailableSequencers_SIZE(1);
        ASSERT_from_seqRunOut_SIZE(0);
        ASSERT_TLM_SIZE(0);
        if (isCommand) {
            ASSERT_CMD_RESPONSE_SIZE(1);
            ASSERT_CMD_RESPONSE(0, opCode, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
        } else {
            ASSERT_CMD_RESPONSE_SIZE(0);
        }
        return;
    }

    Slot& slot = this->m_slots[idx];
    slot.state = (block == Svc::BlockState::NO_BLOCK) ? SeqDispatcher_CmdSequencerState::RUNNING_SEQUENCE_NO_BLOCK
                                                      : SeqDispatcher_CmdSequencerState::RUNNING_SEQUENCE_BLOCK;
    slot.sequence = name.toChar();
    slot.opCode = opCode;
    slot.cmdSeq = cmdSeq;
    this->m_dispatched++;

    // The sequence goes to the first available sequencer
    ASSERT_EVENTS_SIZE(0);
    ASSERT_from_seqRunOut_SIZE(1);
    ASSERT_from_seqRunOut(0, name, args);
    ASSERT_EQ(idx, this->m_runPorts.at(0));
    ASSERT_TLM_SIZE(2);
    ASSERT_TLM_sequencersAvailable(0, this->available());
    ASSERT_TLM_dispatchedCount(0, this->m_dispatched);
    if (isCommand && (block == Svc::BlockState::NO_BLOCK)) {
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, opCode, cmdSeq, Fw::CmdResponse::OK);
    } else {
        // A blocking command responds only when the sequence finishes
        ASSERT_CMD_RESPONSE_SIZE(0);
    }
}

U32 SeqDispatcherTester::checkCancel(const std::vector<FwIndexType>& candidates) {
    U32 canceled = 0;
    for (const FwIndexType idx : candidates) {
        this->m_canceled++;
        EXPECT_EQ(idx, this->m_cancelPorts.at(canceled));
        ASSERT_EVENTS_SequenceCanceled(canceled, static_cast<U16>(idx), this->m_slots[idx].sequence.c_str());
        ASSERT_TLM_canceledCount(canceled, this->m_canceled);
        canceled++;
    }
    ASSERT_from_seqCancelOut_SIZE(canceled);
    ASSERT_EVENTS_SequenceCanceled_SIZE(canceled);
    ASSERT_TLM_SIZE(canceled);
    ASSERT_from_seqRunOut_SIZE(0);
    return canceled;
}

void SeqDispatcherTester::runRandomScenario(U32 steps) {
    Dispatch__RunCmd runCmd;
    Dispatch__RunArgsCmd runArgsCmd;
    Dispatch__RunPort runPort;
    Dispatch__SeqStart seqStart;
    Dispatch__SeqDone seqDone;
    Dispatch__LogStatus logStatus;
    Dispatch__CancelName cancelName;
    Dispatch__CancelAll cancelAll;
    STest::Rule<SeqDispatcherTester>* rules[] = {
        &runCmd, &runArgsCmd, &runPort, &seqStart, &seqDone, &logStatus, &cancelName, &cancelAll,
    };
    STest::RandomScenario<SeqDispatcherTester> random("Random Dispatch rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
    STest::BoundedScenario<SeqDispatcherTester> bounded("Bounded random Dispatch rules", random, steps);
    const U32 applied = bounded.run(*this);
    ASSERT_EQ(steps, applied);
}

}  // namespace Svc
