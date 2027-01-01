// ======================================================================
// \title  Events.cpp
// \brief  Rule implementations for the Events rule group
//
// The rules drive EventManager through its input ports and commands and
// check only what leaves the component (packets, FATAL announcements,
// events, telemetry, command and ping responses). Queued messages are
// dispatched one at a time on the test thread.
// ======================================================================

#include <Fw/Log/LogPacket.hpp>
#include <Fw/Test/UnitTest.hpp>
#include <config/EventManagerCfg.hpp>
#include "STest/Pick/Pick.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "Svc/EventManager/test/ut/EventManagerTester.hpp"

namespace Svc {

namespace {

const Fw::LogSeverity::T SEVERITIES[] = {
    Fw::LogSeverity::FATAL,       Fw::LogSeverity::WARNING_HI,  Fw::LogSeverity::WARNING_LO, Fw::LogSeverity::COMMAND,
    Fw::LogSeverity::ACTIVITY_HI, Fw::LogSeverity::ACTIVITY_LO, Fw::LogSeverity::DIAGNOSTIC,
};

const Fw::LogSeverity::T FILTERABLE[] = {
    Fw::LogSeverity::WARNING_HI,  Fw::LogSeverity::WARNING_LO,  Fw::LogSeverity::COMMAND,
    Fw::LogSeverity::ACTIVITY_HI, Fw::LogSeverity::ACTIVITY_LO, Fw::LogSeverity::DIAGNOSTIC,
};

//! Event IDs come from a small range so they collide with the ID filter
constexpr U32 ID_RANGE = 2 * TELEM_ID_FILTER_SIZE;

FwEventIdType pickId() {
    return static_cast<FwEventIdType>(STest::Pick::startLength(0, ID_RANGE));
}

Fw::Time pickTime() {
    return Fw::Time(TimeBase::TB_WORKSTATION_TIME, STest::Pick::any(), STest::Pick::startLength(0, 1000000));
}

}  // namespace

constexpr U32 EventManagerTester::RULES_NUM_FILTERABLE;
constexpr FwSizeType EventManagerTester::RULES_QUEUE_DEPTH;

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------

U32 EventManagerTester::rulesFilterIndex(Fw::LogSeverity severity) {
    switch (severity.e) {
        case Fw::LogSeverity::WARNING_HI:
            return 0;
        case Fw::LogSeverity::WARNING_LO:
            return 1;
        case Fw::LogSeverity::COMMAND:
            return 2;
        case Fw::LogSeverity::ACTIVITY_HI:
            return 3;
        case Fw::LogSeverity::ACTIVITY_LO:
            return 4;
        case Fw::LogSeverity::DIAGNOSTIC:
            return 5;
        default:
            return RULES_NUM_FILTERABLE;
    }
}

bool EventManagerTester::rulesExpectForwarded(FwEventIdType id, Fw::LogSeverity severity) const {
    const U32 index = rulesFilterIndex(severity);
    if (index >= RULES_NUM_FILTERABLE) {
        // FATAL is never filtered, by severity or by ID
        return true;
    }
    return this->m_rulesEnabled[index] && (this->m_rulesIdFilter.count(id) == 0);
}

void EventManagerTester::rulesDispatch() {
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
}

void EventManagerTester::rulesAssertQueueEmpty() {
    // Dispatching from an empty queue would block, so probe with a ping instead:
    // if the ping is the next message out, nothing was queued ahead of it
    const U32 pingsBefore = this->fromPortHistory_pingOut->size();
    const U32 key = 0xA5A55A5A;
    this->invoke_to_pingIn(0, key);
    this->rulesDispatch();
    ASSERT_from_pingOut_SIZE(pingsBefore + 1);
    ASSERT_from_pingOut(pingsBefore, key);
}

void EventManagerTester::rulesSetIdFilter(FwEventIdType id, bool enable) {
    this->clearHistory();
    const U32 cmdSeq = this->m_rulesNextCmdSeq++;
    this->sendCmd_SET_ID_FILTER(0, cmdSeq, id, enable ? EventManager_Enabled::ENABLED : EventManager_Enabled::DISABLED);
    this->rulesDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_EVENTS_SIZE(1);
    const bool present = (this->m_rulesIdFilter.count(id) != 0);
    if (enable) {
        if (present || (this->m_rulesIdFilter.size() < TELEM_ID_FILTER_SIZE)) {
            this->m_rulesIdFilter.insert(id);
            ASSERT_EVENTS_ID_FILTER_ENABLED_SIZE(1);
            ASSERT_EVENTS_ID_FILTER_ENABLED(0, id);
            ASSERT_CMD_RESPONSE(0, EventManager::OPCODE_SET_ID_FILTER, cmdSeq, Fw::CmdResponse::OK);
        } else {
            ASSERT_EVENTS_ID_FILTER_LIST_FULL_SIZE(1);
            ASSERT_EVENTS_ID_FILTER_LIST_FULL(0, id);
            ASSERT_CMD_RESPONSE(0, EventManager::OPCODE_SET_ID_FILTER, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
        }
    } else {
        if (present) {
            this->m_rulesIdFilter.erase(id);
            ASSERT_EVENTS_ID_FILTER_REMOVED_SIZE(1);
            ASSERT_EVENTS_ID_FILTER_REMOVED(0, id);
            ASSERT_CMD_RESPONSE(0, EventManager::OPCODE_SET_ID_FILTER, cmdSeq, Fw::CmdResponse::OK);
        } else {
            ASSERT_EVENTS_ID_FILTER_NOT_FOUND_SIZE(1);
            ASSERT_EVENTS_ID_FILTER_NOT_FOUND(0, id);
            ASSERT_CMD_RESPONSE(0, EventManager::OPCODE_SET_ID_FILTER, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
        }
    }
    ASSERT_from_PktSend_SIZE(0);
    ASSERT_TLM_SIZE(0);
}

void EventManagerTester::rulesRunAndCheckDropped() {
    this->clearHistory();
    this->invoke_to_run(0, 0);
    this->rulesDispatch();
    // EventsDropped is "update on change": it is written the first time and when the count changes
    if (!this->m_rulesDroppedReported || (this->m_rulesDropped != this->m_rulesDroppedLastReported)) {
        ASSERT_TLM_SIZE(1);
        ASSERT_TLM_EventsDropped(0, this->m_rulesDropped);
        this->m_rulesDroppedReported = true;
        this->m_rulesDroppedLastReported = this->m_rulesDropped;
    } else {
        ASSERT_TLM_SIZE(0);
    }
    ASSERT_EVENTS_SIZE(0);
    ASSERT_from_PktSend_SIZE(0);
    ASSERT_CMD_RESPONSE_SIZE(0);
}

void EventManagerTester::rulesCheckPacket(U32 index,
                                          FwEventIdType id,
                                          const Fw::Time& timeTag,
                                          const Fw::LogBuffer& args) {
    ASSERT_LT(index, this->m_rulesPackets.size());
    Fw::LogPacket packet;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, packet.deserializeFrom(this->m_rulesPackets[index]));
    ASSERT_EQ(id, packet.getId());
    ASSERT_EQ(timeTag, packet.getTimeTag());
    ASSERT_EQ(args, packet.getLogBuffer());
}

void EventManagerTester::runRandomRules(U32 steps, bool connectOutputs) {
    this->m_rulesConnectOutputs = connectOutputs;
    // Start-up severity filter documented by the configuration
    this->m_rulesEnabled[rulesFilterIndex(Fw::LogSeverity::WARNING_HI)] = FILTER_WARNING_HI_DEFAULT;
    this->m_rulesEnabled[rulesFilterIndex(Fw::LogSeverity::WARNING_LO)] = FILTER_WARNING_LO_DEFAULT;
    this->m_rulesEnabled[rulesFilterIndex(Fw::LogSeverity::COMMAND)] = FILTER_COMMAND_DEFAULT;
    this->m_rulesEnabled[rulesFilterIndex(Fw::LogSeverity::ACTIVITY_HI)] = FILTER_ACTIVITY_HI_DEFAULT;
    this->m_rulesEnabled[rulesFilterIndex(Fw::LogSeverity::ACTIVITY_LO)] = FILTER_ACTIVITY_LO_DEFAULT;
    this->m_rulesEnabled[rulesFilterIndex(Fw::LogSeverity::DIAGNOSTIC)] = FILTER_DIAGNOSTIC_DEFAULT;
    Events__Log log;
    Events__LogOversize logOversize;
    Events__SetSeverityFilter setSeverityFilter;
    Events__AddIdFilter addIdFilter;
    Events__RemoveIdFilter removeIdFilter;
    Events__FillIdFilter fillIdFilter;
    Events__DumpFilterState dumpFilterState;
    Events__Run run;
    Events__Ping ping;
    Events__QueueOverflow queueOverflow;
    STest::Rule<EventManagerTester>* rules[] = {
        &log, &logOversize, &setSeverityFilter, &addIdFilter, &removeIdFilter, &fillIdFilter, &dumpFilterState,
        &run, &ping,        &queueOverflow,
    };
    STest::RandomScenario<EventManagerTester> random("Random Events rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
    STest::BoundedScenario<EventManagerTester> bounded("Bounded random Events rules", random, steps);
    const U32 applied = bounded.run(*this);
    ASSERT_EQ(steps, applied);
}

// ----------------------------------------------------------------------
// Log: an event is packetized unless its severity or ID is filtered
// ----------------------------------------------------------------------

bool EventManagerTester::Events__Log__precondition() const {
    return true;
}

void EventManagerTester::Events__Log__action() {
    this->clearHistory();
    this->m_rulesPackets.clear();
    const FwEventIdType id = pickId();
    const Fw::LogSeverity severity = SEVERITIES[STest::Pick::startLength(0, FW_NUM_ARRAY_ELEMENTS(SEVERITIES))];
    Fw::Time timeTag = pickTime();
    Fw::LogBuffer args;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, args.serializeFrom(static_cast<U32>(STest::Pick::any())));
    this->invoke_to_LogRecv(0, id, timeTag, severity, args);

    if (!this->rulesExpectForwarded(id, severity)) {
        // A filtered event is not even queued
        this->rulesAssertQueueEmpty();
        ASSERT_from_PktSend_SIZE(0);
        ASSERT_from_FatalAnnounce_SIZE(0);
        return;
    }

    // FATAL is announced immediately, before the packet leaves the queue
    const bool fatal = (severity == Fw::LogSeverity::FATAL);
    if (fatal && this->m_rulesConnectOutputs) {
        ASSERT_from_FatalAnnounce_SIZE(1);
        ASSERT_from_FatalAnnounce(0, id);
    } else {
        ASSERT_from_FatalAnnounce_SIZE(0);
    }
    ASSERT_from_PktSend_SIZE(0);

    this->rulesDispatch();
    if (this->m_rulesConnectOutputs) {
        ASSERT_from_PktSend_SIZE(1);
        this->rulesCheckPacket(0, id, timeTag, args);
    } else {
        ASSERT_from_PktSend_SIZE(0);
    }
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(0);
    ASSERT_CMD_RESPONSE_SIZE(0);
}

// ----------------------------------------------------------------------
// LogOversize: arguments that fill the log buffer do not fit in a packet
// and the event is dropped instead of being sent
// ----------------------------------------------------------------------

bool EventManagerTester::Events__LogOversize__precondition() const {
    return true;
}

void EventManagerTester::Events__LogOversize__action() {
    this->clearHistory();
    this->m_rulesPackets.clear();
    const FwEventIdType id = pickId();
    Fw::Time timeTag = pickTime();
    Fw::LogBuffer args;
    while (args.getDeserializeSizeLeft() < args.getCapacity()) {
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, args.serializeFrom(static_cast<U8>(STest::Pick::any())));
    }
    // FATAL always passes the filters
    this->invoke_to_LogRecv(0, id, timeTag, Fw::LogSeverity::FATAL, args);
    this->rulesDispatch();
    ASSERT_from_PktSend_SIZE(0);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(0);
}

// ----------------------------------------------------------------------
// SetSeverityFilter: enable or disable forwarding of one severity
// ----------------------------------------------------------------------

bool EventManagerTester::Events__SetSeverityFilter__precondition() const {
    return true;
}

void EventManagerTester::Events__SetSeverityFilter__action() {
    this->clearHistory();
    const Fw::LogSeverity severity = FILTERABLE[STest::Pick::startLength(0, FW_NUM_ARRAY_ELEMENTS(FILTERABLE))];
    const U32 index = rulesFilterIndex(severity);
    const bool enable = (STest::Pick::lowerUpper(0, 1) == 1);
    const U32 cmdSeq = this->m_rulesNextCmdSeq++;
    // The command's FilterSeverity enumerators are ordered like the filter index
    this->sendCmd_SET_EVENT_FILTER(0, cmdSeq, static_cast<EventManager_FilterSeverity::T>(index),
                                   enable ? EventManager_Enabled::ENABLED : EventManager_Enabled::DISABLED);
    this->m_rulesEnabled[index] = enable;
    // The command is synchronous
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, EventManager::OPCODE_SET_EVENT_FILTER, cmdSeq, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(0);
    this->rulesAssertQueueEmpty();
}

// ----------------------------------------------------------------------
// AddIdFilter / RemoveIdFilter / FillIdFilter
// ----------------------------------------------------------------------

bool EventManagerTester::Events__AddIdFilter__precondition() const {
    return true;
}

void EventManagerTester::Events__AddIdFilter__action() {
    this->rulesSetIdFilter(pickId(), true);
}

bool EventManagerTester::Events__RemoveIdFilter__precondition() const {
    return true;
}

void EventManagerTester::Events__RemoveIdFilter__action() {
    this->rulesSetIdFilter(pickId(), false);
}

bool EventManagerTester::Events__FillIdFilter__precondition() const {
    return this->m_rulesIdFilter.size() < TELEM_ID_FILTER_SIZE;
}

void EventManagerTester::Events__FillIdFilter__action() {
    for (FwEventIdType id = 0; this->m_rulesIdFilter.size() < TELEM_ID_FILTER_SIZE; id++) {
        ASSERT_LT(id, ID_RANGE);
        if (this->m_rulesIdFilter.count(id) == 0) {
            this->rulesSetIdFilter(id, true);
        }
    }
    // The list is full: a new ID is refused, a listed ID is still accepted
    for (FwEventIdType id = 0; id < ID_RANGE; id++) {
        if (this->m_rulesIdFilter.count(id) == 0) {
            this->rulesSetIdFilter(id, true);
            ASSERT_EQ(0U, this->m_rulesIdFilter.count(id));
            break;
        }
    }
    this->rulesSetIdFilter(*this->m_rulesIdFilter.begin(), true);
}

// ----------------------------------------------------------------------
// DumpFilterState: one event per severity, one per filtered ID
// ----------------------------------------------------------------------

bool EventManagerTester::Events__DumpFilterState__precondition() const {
    return true;
}

void EventManagerTester::Events__DumpFilterState__action() {
    this->clearHistory();
    const U32 cmdSeq = this->m_rulesNextCmdSeq++;
    this->sendCmd_DUMP_FILTER_STATE(0, cmdSeq);
    this->rulesDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, EventManager::OPCODE_DUMP_FILTER_STATE, cmdSeq, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(RULES_NUM_FILTERABLE + this->m_rulesIdFilter.size());
    ASSERT_EVENTS_SEVERITY_FILTER_STATE_SIZE(RULES_NUM_FILTERABLE);
    for (U32 index = 0; index < RULES_NUM_FILTERABLE; index++) {
        ASSERT_EVENTS_SEVERITY_FILTER_STATE(index, static_cast<EventManager_FilterSeverity::T>(index),
                                            this->m_rulesEnabled[index]);
    }
    // The order in which filtered IDs are reported is not specified: compare as sets
    ASSERT_EVENTS_ID_FILTER_ENABLED_SIZE(this->m_rulesIdFilter.size());
    std::set<FwEventIdType> reported;
    for (U32 i = 0; i < this->eventHistory_ID_FILTER_ENABLED->size(); i++) {
        reported.insert(this->eventHistory_ID_FILTER_ENABLED->at(i).ID);
    }
    ASSERT_EQ(this->m_rulesIdFilter, reported);
}

// ----------------------------------------------------------------------
// Run: report the dropped-message count
// ----------------------------------------------------------------------

bool EventManagerTester::Events__Run__precondition() const {
    return true;
}

void EventManagerTester::Events__Run__action() {
    this->rulesRunAndCheckDropped();
    // Repeated ticks before a rulesDispatch queue only one report
    this->clearHistory();
    this->invoke_to_run(0, 0);
    this->invoke_to_run(0, 0);
    this->rulesDispatch();
    this->rulesAssertQueueEmpty();
    ASSERT_TLM_SIZE(0);
}

// ----------------------------------------------------------------------
// Ping: the key is echoed
// ----------------------------------------------------------------------

bool EventManagerTester::Events__Ping__precondition() const {
    return true;
}

void EventManagerTester::Events__Ping__action() {
    this->clearHistory();
    const U32 key = STest::Pick::any();
    this->invoke_to_pingIn(0, key);
    this->rulesDispatch();
    ASSERT_from_pingOut_SIZE(1);
    ASSERT_from_pingOut(0, key);
}

// ----------------------------------------------------------------------
// QueueOverflow: with the queue full, further events, pings and ticks are
// dropped without disturbing the queued events, and reporting recovers
// ----------------------------------------------------------------------

bool EventManagerTester::Events__QueueOverflow__precondition() const {
    return true;
}

void EventManagerTester::Events__QueueOverflow__action() {
    this->clearHistory();
    this->m_rulesPackets.clear();
    Fw::Time timeTag = pickTime();
    Fw::LogBuffer args;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, args.serializeFrom(static_cast<U32>(STest::Pick::any())));
    // FATAL always passes the filters: fill the queue
    for (FwSizeType i = 0; i < RULES_QUEUE_DEPTH; i++) {
        this->invoke_to_LogRecv(0, static_cast<FwEventIdType>(i), timeTag, Fw::LogSeverity::FATAL, args);
    }
    // Each of these arrives at a full queue
    this->invoke_to_LogRecv(0, static_cast<FwEventIdType>(RULES_QUEUE_DEPTH), timeTag, Fw::LogSeverity::FATAL, args);
    this->m_rulesDropped++;
    this->invoke_to_pingIn(0, STest::Pick::any());
    this->m_rulesDropped++;
    this->invoke_to_run(0, 0);

    // The queued events come out in order and nothing else does
    for (FwSizeType i = 0; i < RULES_QUEUE_DEPTH; i++) {
        this->rulesDispatch();
    }
    ASSERT_from_pingOut_SIZE(0);
    this->rulesAssertQueueEmpty();
    ASSERT_TLM_SIZE(0);
    if (this->m_rulesConnectOutputs) {
        ASSERT_from_PktSend_SIZE(RULES_QUEUE_DEPTH);
        // The announcement is not queued, so the dropped event is announced too
        ASSERT_from_FatalAnnounce_SIZE(RULES_QUEUE_DEPTH + 1);
        for (FwSizeType i = 0; i < RULES_QUEUE_DEPTH; i++) {
            this->rulesCheckPacket(static_cast<U32>(i), static_cast<FwEventIdType>(i), timeTag, args);
        }
    } else {
        ASSERT_from_PktSend_SIZE(0);
        ASSERT_from_FatalAnnounce_SIZE(0);
    }

    // The dropped tick does not block later ticks, which report the new count
    this->rulesRunAndCheckDropped();
}

}  // namespace Svc
