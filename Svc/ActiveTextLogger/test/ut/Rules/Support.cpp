// ======================================================================
// \title  Support.cpp
// \brief  Black-box, rules-based tests for ActiveTextLogger
//
// The component is driven only through its input port and its public
// configuration functions, and observed only through the text it logs.
// Expected behavior comes from a shadow model of the two filters.
// ======================================================================

#include <gtest/gtest.h>
#include <Fw/Logger/Logger.hpp>
#include <Fw/Test/UnitTest.hpp>
#include <Fw/Time/Time.hpp>
#include <Fw/Types/String.hpp>
#include <cinttypes>
#include <cstdio>
#include <deque>
#include <set>
#include <string>
#include <vector>

#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "Svc/ActiveTextLogger/test/ut/ActiveTextLoggerTester.hpp"
#include "TestUtils/RuleBasedTesting.hpp"
#include "config/ActiveTextLoggerCfg.hpp"

namespace Svc {

namespace {

constexpr FwSizeType RULES_QUEUE_DEPTH = 10;

//! The severities and the names they are logged with
struct Severity {
    Fw::LogSeverity::T value;
    const char* name;
};
const Severity SEVERITIES[] = {
    {Fw::LogSeverity::FATAL, "FATAL"},
    {Fw::LogSeverity::WARNING_HI, "WARNING_HI"},
    {Fw::LogSeverity::WARNING_LO, "WARNING_LO"},
    {Fw::LogSeverity::COMMAND, "COMMAND"},
    {Fw::LogSeverity::ACTIVITY_HI, "ACTIVITY_HI"},
    {Fw::LogSeverity::ACTIVITY_LO, "ACTIVITY_LO"},
    {Fw::LogSeverity::DIAGNOSTIC, "DIAGNOSTIC"},
};
static_assert(FW_NUM_ARRAY_ELEMENTS(SEVERITIES) == ActiveTextLoggerTester::NUM_SEVERITIES, "One entry per severity");
constexpr U32 NUM_SEVERITIES = ActiveTextLoggerTester::NUM_SEVERITIES;

//! Event IDs come from a small range so that filtered IDs are hit often
constexpr U32 MAX_EVENT_ID = 40;

}  // namespace

constexpr U32 ActiveTextLoggerTester::NUM_SEVERITIES;

void ActiveTextLoggerTester::CapturingLogger::writeMessage(const Fw::ConstStringBase& message) {
    this->m_messages.push_back(message.toChar());
}

void ActiveTextLoggerTester::rulesSetUp() {
    this->m_rulesGuard.m_tester = this;
    // Every severity is logged by default, except DIAGNOSTIC
    for (U32 index = 0; index < NUM_SEVERITIES; index++) {
        this->m_enabled[index] = (SEVERITIES[index].value != Fw::LogSeverity::DIAGNOSTIC);
    }
    Fw::Logger::registerLogger(&this->m_logger);
}

void ActiveTextLoggerTester::rulesTearDown() {
    Fw::Logger::registerLogger(nullptr);
}

void ActiveTextLoggerTester::runRandomScenario(U32 steps) {
    Log__SetSeverityFilter setSeverityFilter;
    Log__ConfigureIds configureIds;
    Log__SendEvent sendEvent;
    Log__Dispatch dispatch;
    STest::Rule<ActiveTextLoggerTester>* rules[] = {&setSeverityFilter, &configureIds, &sendEvent, &sendEvent,
                                                    &sendEvent,         &dispatch,     &dispatch};
    STest::RandomScenario<ActiveTextLoggerTester> random("Random Log rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
    STest::BoundedScenario<ActiveTextLoggerTester> bounded("Bounded random Log rules", random, steps);
    const U32 applied = bounded.run(*this);
    ASSERT_EQ(steps, applied);
    // Everything still queued is logged in order
    while (!this->m_queued.empty()) {
        dispatch.apply(*this);
    }
}

bool ActiveTextLoggerTester::Log__SetSeverityFilter__precondition() const {
    return true;
}

void ActiveTextLoggerTester::Log__SetSeverityFilter__action() {
    const U32 index = STest::Pick::lowerUpper(0, NUM_SEVERITIES - 1);
    const bool enabled = (STest::Pick::lowerUpper(0, 1) == 1);
    this->component.setSeverityFilter(SEVERITIES[index].value, enabled);
    // FATAL events cannot be filtered out
    if (SEVERITIES[index].value != Fw::LogSeverity::FATAL) {
        this->m_enabled[index] = enabled;
    }
}

bool ActiveTextLoggerTester::Log__ConfigureIds__precondition() const {
    return true;
}

void ActiveTextLoggerTester::Log__ConfigureIds__action() {
    // Anything from no IDs to a full list; an ID may appear twice
    FwEventIdType ids[ACTIVE_TEXT_LOGGER_ID_FILTER_SIZE];
    const FwSizeType count = STest::Pick::lowerUpper(0, ACTIVE_TEXT_LOGGER_ID_FILTER_SIZE);
    this->m_ids.clear();
    for (FwSizeType index = 0; index < count; index++) {
        ids[index] = static_cast<FwEventIdType>(STest::Pick::lowerUpper(0, MAX_EVENT_ID));
        this->m_ids.insert(ids[index]);
    }
    this->component.configure((count == 0) ? nullptr : ids, count);
}

bool ActiveTextLoggerTester::Log__SendEvent__precondition() const {
    // A full queue is an assertion failure, which this test does not cover
    return this->m_queued.size() < RULES_QUEUE_DEPTH;
}

void ActiveTextLoggerTester::Log__SendEvent__action() {
    const U32 index = STest::Pick::lowerUpper(0, NUM_SEVERITIES - 1);
    const FwEventIdType id = static_cast<FwEventIdType>(STest::Pick::lowerUpper(0, MAX_EVENT_ID));
    Fw::Time time(TimeBase::TB_PROC_TIME, STest::Pick::any(), STest::Pick::lowerUpper(0, 999999));
    Fw::TextLogString text;
    text.format("message %" PRIu32, STest::Pick::any());
    this->invoke_to_TextLogger(0, id, time, Fw::LogSeverity(SEVERITIES[index].value), text);
    // Nothing is logged until the component task runs
    ASSERT_TRUE(this->m_logger.m_messages.empty());
    if (this->m_enabled[index] && (this->m_ids.count(id) == 0)) {
        Fw::String expected;
        expected.format("EVENT: (%" PRI_FwEventIdType ") (%" PRI_FwTimeBaseStoreType ":%" PRIu32 ",%" PRIu32
                        ") %s: %s\n",
                        id, static_cast<FwTimeBaseStoreType>(time.getTimeBase()), time.getSeconds(), time.getUSeconds(),
                        SEVERITIES[index].name, text.toChar());
        this->m_queued.push_back(expected.toChar());
    }
}

bool ActiveTextLoggerTester::Log__Dispatch__precondition() const {
    // The task blocks on an empty queue
    return !this->m_queued.empty();
}

void ActiveTextLoggerTester::Log__Dispatch__action() {
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, dispatchOne(this->component));
    ASSERT_EQ(1U, this->m_logger.m_messages.size());
    ASSERT_EQ(this->m_queued.front(), this->m_logger.m_messages[0]);
    this->m_queued.pop_front();
    this->m_logger.m_messages.clear();
}
}  // namespace Svc
