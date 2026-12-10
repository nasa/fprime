// ======================================================================
// \title  Support.cpp
// \brief  Set-up, helpers and scenario of the rules-based tests for PassiveConsoleTextLogger
// ======================================================================

#include "Svc/PassiveConsoleTextLogger/test/ut/PassiveConsoleTextLoggerTester.hpp"

#include <Fw/Test/UnitTest.hpp>
#include <algorithm>
#include <config/PassiveTextLoggerCfg.hpp>
#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"

namespace Svc {

constexpr U32 PassiveConsoleTextLoggerTester::NUM_FILTERABLE;

// ----------------------------------------------------------------------
// Set-up and tear-down
// ----------------------------------------------------------------------

void PassiveConsoleTextLoggerTester::rulesSetUp() {
    this->m_rulesGuard.m_tester = this;
    // Start-up state documented by the configuration: per-severity defaults and an empty ID filter
    this->m_enabled[filterIndex(Fw::LogSeverity::WARNING_HI)] = PASSIVE_TEXT_LOGGER_FILTER_WARNING_HI_DEFAULT;
    this->m_enabled[filterIndex(Fw::LogSeverity::WARNING_LO)] = PASSIVE_TEXT_LOGGER_FILTER_WARNING_LO_DEFAULT;
    this->m_enabled[filterIndex(Fw::LogSeverity::COMMAND)] = PASSIVE_TEXT_LOGGER_FILTER_COMMAND_DEFAULT;
    this->m_enabled[filterIndex(Fw::LogSeverity::ACTIVITY_HI)] = PASSIVE_TEXT_LOGGER_FILTER_ACTIVITY_HI_DEFAULT;
    this->m_enabled[filterIndex(Fw::LogSeverity::ACTIVITY_LO)] = PASSIVE_TEXT_LOGGER_FILTER_ACTIVITY_LO_DEFAULT;
    this->m_enabled[filterIndex(Fw::LogSeverity::DIAGNOSTIC)] = PASSIVE_TEXT_LOGGER_FILTER_DIAGNOSTIC_DEFAULT;

    Fw::Logger::registerLogger(&this->m_logger);
}

void PassiveConsoleTextLoggerTester::rulesTearDown() {
    Fw::Logger::registerLogger(nullptr);
}

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------

void PassiveConsoleTextLoggerTester::CaptureLogger::writeMessage(const Fw::ConstStringBase& message) {
    this->m_messages.push_back(message.toChar());
}

U32 PassiveConsoleTextLoggerTester::filterIndex(Fw::LogSeverity severity) {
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
            // FATAL and unknown severities cannot be filtered
            return NUM_FILTERABLE;
    }
}

bool PassiveConsoleTextLoggerTester::expectDropped(FwEventIdType id, Fw::LogSeverity severity) const {
    const U32 index = filterIndex(severity);
    if ((index < NUM_FILTERABLE) && !this->m_enabled[index]) {
        return true;
    }
    return std::find(this->m_filteredIds.begin(), this->m_filteredIds.end(), id) != this->m_filteredIds.end();
}

void PassiveConsoleTextLoggerTester::sendAndCheck(FwEventIdType id,
                                                  Fw::LogSeverity severity,
                                                  const char* severityName) {
    this->m_logger.m_messages.clear();
    Fw::Time timeTag(TimeBase::TB_NONE, STest::Pick::any(), STest::Pick::startLength(0, 1000000));
    Fw::TextLogString text;
    text.format("text %" PRIu32, STest::Pick::any());
    this->invoke_to_TextLogger(0, id, timeTag, severity, text);

    if (this->expectDropped(id, severity)) {
        ASSERT_EQ(0U, this->m_logger.m_messages.size());
        return;
    }
    // One line carrying the ID, time, severity name and text
    ASSERT_EQ(1U, this->m_logger.m_messages.size());
    Fw::String expected;
    expected.format("EVENT: (%" PRI_FwEventIdType ") (%" PRI_FwTimeBaseStoreType ":%" PRIu32 ",%" PRIu32 ") %s: %s\n",
                    id, static_cast<FwTimeBaseStoreType>(timeTag.getTimeBase()), timeTag.getSeconds(),
                    timeTag.getUSeconds(), severityName, text.toChar());
    ASSERT_STREQ(expected.toChar(), this->m_logger.m_messages[0].c_str());
}

void PassiveConsoleTextLoggerTester::runRandomScenario(U32 steps) {
    Log__Event event;
    Log__FilteredIdEvent filteredIdEvent;
    Log__SetSeverityFilter setSeverityFilter;
    Log__ConfigureIds configureIds;
    STest::Rule<PassiveConsoleTextLoggerTester>* rules[] = {&event, &filteredIdEvent, &setSeverityFilter,
                                                            &configureIds};
    STest::RandomScenario<PassiveConsoleTextLoggerTester> random("Random Log rules", rules,
                                                                 FW_NUM_ARRAY_ELEMENTS(rules));
    STest::BoundedScenario<PassiveConsoleTextLoggerTester> bounded("Bounded random Log rules", random, steps);
    const U32 applied = bounded.run(*this);
    ASSERT_EQ(steps, applied);
}

}  // namespace Svc
