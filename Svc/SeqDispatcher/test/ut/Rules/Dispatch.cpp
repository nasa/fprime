// ======================================================================
// \title  Dispatch.cpp
// \brief  Rule implementations for the Dispatch rule group (black-box)
// ======================================================================

#include <Fw/Test/UnitTest.hpp>
#include "STest/Pick/Pick.hpp"
#include "Svc/SeqDispatcher/test/ut/SeqDispatcherTester.hpp"

namespace Svc {

namespace {
Svc::BlockState pickBlock() {
    return (STest::Pick::lowerUpper(0, 1) == 0) ? Svc::BlockState::NO_BLOCK : Svc::BlockState::BLOCK;
}
}  // namespace

// ----------------------------------------------------------------------
// RunCmd: RUN dispatches with empty arguments
// ----------------------------------------------------------------------

bool SeqDispatcherTester::Dispatch__RunCmd__precondition() const {
    return true;
}

void SeqDispatcherTester::Dispatch__RunCmd__action() {
    this->clearHistory();
    const Fw::String name = pickName();
    const Svc::BlockState block = pickBlock();
    const U32 cmdSeq = this->m_nextCmdSeq++;
    this->sendCmd_RUN(0, cmdSeq, name, block);
    this->dispatch();
    this->checkRun(true, OPCODE_RUN, cmdSeq, name, block, Svc::SeqArgs(0, 0));
}

// ----------------------------------------------------------------------
// RunArgsCmd: RUN_ARGS dispatches with the given arguments
// ----------------------------------------------------------------------

bool SeqDispatcherTester::Dispatch__RunArgsCmd__precondition() const {
    return true;
}

void SeqDispatcherTester::Dispatch__RunArgsCmd__action() {
    this->clearHistory();
    const Fw::String name = pickName();
    const Svc::BlockState block = pickBlock();
    const Svc::SeqArgs args = pickArgs();
    const U32 cmdSeq = this->m_nextCmdSeq++;
    this->sendCmd_RUN_ARGS(0, cmdSeq, name, block, args);
    this->dispatch();
    this->checkRun(true, OPCODE_RUN_ARGS, cmdSeq, name, block, args);
}

// ----------------------------------------------------------------------
// RunPort: seqRunIn dispatches without blocking and without a response
// ----------------------------------------------------------------------

bool SeqDispatcherTester::Dispatch__RunPort__precondition() const {
    return true;
}

void SeqDispatcherTester::Dispatch__RunPort__action() {
    this->clearHistory();
    const Fw::String name = pickName();
    const Svc::SeqArgs args = pickArgs();
    this->invoke_to_seqRunIn(0, name, args);
    this->dispatch();
    this->checkRun(false, 0, 0, name, Svc::BlockState::NO_BLOCK, args);
}

// ----------------------------------------------------------------------
// SeqStart: a sequencer reports that it started a sequence
// ----------------------------------------------------------------------

bool SeqDispatcherTester::Dispatch__SeqStart__precondition() const {
    return true;
}

void SeqDispatcherTester::Dispatch__SeqStart__action() {
    this->clearHistory();
    const FwIndexType idx = static_cast<FwIndexType>(STest::Pick::startLength(0, SeqDispatcherSequencerPorts));
    const Fw::String name = pickName();
    Slot& slot = this->m_slots[idx];
    this->invoke_to_seqStartIn(idx, name, pickArgs());
    this->dispatch();

    if (slot.state == SeqDispatcher_CmdSequencerState::AVAILABLE) {
        // Started outside the dispatcher: the sequencer becomes busy, non-blocking
        slot.state = SeqDispatcher_CmdSequencerState::RUNNING_SEQUENCE_NO_BLOCK;
        slot.sequence = name.toChar();
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_UnexpectedSequenceStarted_SIZE(1);
        ASSERT_EVENTS_UnexpectedSequenceStarted(0, static_cast<U16>(idx), name.toChar());
        ASSERT_TLM_SIZE(1);
        ASSERT_TLM_sequencersAvailable(0, this->available());
    } else if (slot.sequence != name.toChar()) {
        // A different sequence than the one dispatched: warn and track the new name
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_ConflictingSequenceStarted_SIZE(1);
        ASSERT_EVENTS_ConflictingSequenceStarted(0, static_cast<U16>(idx), name.toChar(), slot.sequence.c_str());
        ASSERT_TLM_SIZE(0);
        slot.sequence = name.toChar();
    } else {
        // The dispatched sequence started as expected
        ASSERT_EVENTS_SIZE(0);
        ASSERT_TLM_SIZE(0);
    }
    ASSERT_CMD_RESPONSE_SIZE(0);
    ASSERT_from_seqRunOut_SIZE(0);
    ASSERT_from_seqCancelOut_SIZE(0);
}

// ----------------------------------------------------------------------
// SeqDone: a sequencer reports that it finished a sequence
// ----------------------------------------------------------------------

bool SeqDispatcherTester::Dispatch__SeqDone__precondition() const {
    return true;
}

void SeqDispatcherTester::Dispatch__SeqDone__action() {
    this->clearHistory();
    const FwIndexType idx = static_cast<FwIndexType>(STest::Pick::startLength(0, SeqDispatcherSequencerPorts));
    static const Fw::CmdResponse::T responses[] = {Fw::CmdResponse::OK, Fw::CmdResponse::EXECUTION_ERROR,
                                                   Fw::CmdResponse::VALIDATION_ERROR, Fw::CmdResponse::BUSY};
    const Fw::CmdResponse response = responses[STest::Pick::startLength(0, FW_NUM_ARRAY_ELEMENTS(responses))];
    Slot& slot = this->m_slots[idx];
    const SeqDispatcher_CmdSequencerState before = slot.state;
    this->invoke_to_seqDoneIn(idx, STest::Pick::any(), STest::Pick::any(), response);
    this->dispatch();

    slot.state = SeqDispatcher_CmdSequencerState::AVAILABLE;
    slot.sequence = "<no seq>";

    if (before == SeqDispatcher_CmdSequencerState::AVAILABLE) {
        // Nothing was known to be running
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_UnknownSequenceFinished_SIZE(1);
        ASSERT_EVENTS_UnknownSequenceFinished(0, static_cast<U16>(idx));
        ASSERT_TLM_SIZE(0);
        ASSERT_CMD_RESPONSE_SIZE(0);
    } else if (before == SeqDispatcher_CmdSequencerState::RUNNING_SEQUENCE_BLOCK) {
        // The blocked command is answered with the sequence's result
        ASSERT_EVENTS_SIZE(0);
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, slot.opCode, slot.cmdSeq, response);
        if (response == Fw::CmdResponse::EXECUTION_ERROR) {
            this->m_errors++;
            ASSERT_TLM_SIZE(2);
            ASSERT_TLM_errorCount(0, this->m_errors);
        } else {
            ASSERT_TLM_SIZE(1);
        }
        ASSERT_TLM_sequencersAvailable(0, this->available());
    } else {
        ASSERT_EVENTS_SIZE(0);
        ASSERT_CMD_RESPONSE_SIZE(0);
        ASSERT_TLM_SIZE(1);
        ASSERT_TLM_sequencersAvailable(0, this->available());
    }
    ASSERT_from_seqRunOut_SIZE(0);
    ASSERT_from_seqCancelOut_SIZE(0);
}

// ----------------------------------------------------------------------
// LogStatus: one status event per sequencer
// ----------------------------------------------------------------------

bool SeqDispatcherTester::Dispatch__LogStatus__precondition() const {
    return true;
}

void SeqDispatcherTester::Dispatch__LogStatus__action() {
    this->clearHistory();
    const U32 cmdSeq = this->m_nextCmdSeq++;
    this->sendCmd_LOG_STATUS(0, cmdSeq);
    this->dispatch();
    ASSERT_EVENTS_SIZE(SeqDispatcherSequencerPorts);
    ASSERT_EVENTS_LogSequencerStatus_SIZE(SeqDispatcherSequencerPorts);
    for (FwIndexType idx = 0; idx < SeqDispatcherSequencerPorts; idx++) {
        ASSERT_EVENTS_LogSequencerStatus(static_cast<U32>(idx), static_cast<U16>(idx), this->m_slots[idx].state,
                                         this->m_slots[idx].sequence.c_str());
    }
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOG_STATUS, cmdSeq, Fw::CmdResponse::OK);
    ASSERT_TLM_SIZE(0);
    ASSERT_from_seqRunOut_SIZE(0);
    ASSERT_from_seqCancelOut_SIZE(0);
}

// ----------------------------------------------------------------------
// CancelName: cancel every running sequence with the given name
// ----------------------------------------------------------------------

bool SeqDispatcherTester::Dispatch__CancelName__precondition() const {
    return true;
}

void SeqDispatcherTester::Dispatch__CancelName__action() {
    this->clearHistory();
    const Fw::String name = pickName();
    const U32 cmdSeq = this->m_nextCmdSeq++;
    this->sendCmd_CANCEL_NAME(0, cmdSeq, name);
    this->dispatch();

    std::vector<FwIndexType> candidates;
    for (FwIndexType idx = 0; idx < SeqDispatcherSequencerPorts; idx++) {
        if ((this->m_slots[idx].state != SeqDispatcher_CmdSequencerState::AVAILABLE) &&
            (this->m_slots[idx].sequence == name.toChar())) {
            candidates.push_back(idx);
        }
    }
    const U32 canceled = this->checkCancel(candidates);
    ASSERT_CMD_RESPONSE_SIZE(1);
    if (canceled > 0) {
        ASSERT_EVENTS_SIZE(canceled);
        ASSERT_CMD_RESPONSE(0, OPCODE_CANCEL_NAME, cmdSeq, Fw::CmdResponse::OK);
    } else {
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_CancelSequenceNotFound_SIZE(1);
        ASSERT_EVENTS_CancelSequenceNotFound(0, name.toChar());
        ASSERT_CMD_RESPONSE(0, OPCODE_CANCEL_NAME, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
    }
}

// ----------------------------------------------------------------------
// CancelAll: cancel every running sequence
// ----------------------------------------------------------------------

bool SeqDispatcherTester::Dispatch__CancelAll__precondition() const {
    return true;
}

void SeqDispatcherTester::Dispatch__CancelAll__action() {
    this->clearHistory();
    const U32 cmdSeq = this->m_nextCmdSeq++;
    this->sendCmd_CANCEL_ALL(0, cmdSeq);
    this->dispatch();

    std::vector<FwIndexType> candidates;
    for (FwIndexType idx = 0; idx < SeqDispatcherSequencerPorts; idx++) {
        if (this->m_slots[idx].state != SeqDispatcher_CmdSequencerState::AVAILABLE) {
            candidates.push_back(idx);
        }
    }
    const U32 canceled = this->checkCancel(candidates);
    ASSERT_EVENTS_SIZE(canceled);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_CANCEL_ALL, cmdSeq, Fw::CmdResponse::OK);
}

}  // namespace Svc
