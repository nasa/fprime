// ======================================================================
// \title  Log.cpp
// \brief  Rule implementations for the Log rule group (black-box)
// ======================================================================

#include <Fw/Test/UnitTest.hpp>
#include <config/PassiveTextLoggerCfg.hpp>
#include "STest/Pick/Pick.hpp"
#include "Svc/PassiveConsoleTextLogger/test/ut/PassiveConsoleTextLoggerTester.hpp"

namespace Svc {

namespace {

//! A severity and the name the logger prints for it
struct NamedSeverity {
    Fw::LogSeverity::T severity;
    const char* name;
};

const NamedSeverity SEVERITIES[] = {
    {Fw::LogSeverity::FATAL, "FATAL"},
    {Fw::LogSeverity::WARNING_HI, "WARNING_HI"},
    {Fw::LogSeverity::WARNING_LO, "WARNING_LO"},
    {Fw::LogSeverity::COMMAND, "COMMAND"},
    {Fw::LogSeverity::ACTIVITY_HI, "ACTIVITY_HI"},
    {Fw::LogSeverity::ACTIVITY_LO, "ACTIVITY_LO"},
    {Fw::LogSeverity::DIAGNOSTIC, "DIAGNOSTIC"},
};

//! Event IDs come from a small range so they collide with the ID filter
constexpr U32 ID_RANGE = 2 * PASSIVE_TEXT_LOGGER_ID_FILTER_SIZE;

const NamedSeverity& pickSeverity() {
    return SEVERITIES[STest::Pick::startLength(0, FW_NUM_ARRAY_ELEMENTS(SEVERITIES))];
}

}  // namespace

// ----------------------------------------------------------------------
// Event: an event is written unless its severity or ID is filtered
// ----------------------------------------------------------------------

bool PassiveConsoleTextLoggerTester::Log__Event__precondition() const {
    return true;
}

void PassiveConsoleTextLoggerTester::Log__Event__action() {
    const NamedSeverity& picked = pickSeverity();
    this->sendAndCheck(static_cast<FwEventIdType>(STest::Pick::startLength(0, ID_RANGE)), picked.severity, picked.name);
}

// ----------------------------------------------------------------------
// FilteredIdEvent: an event whose ID is in the ID filter is never written
// ----------------------------------------------------------------------

bool PassiveConsoleTextLoggerTester::Log__FilteredIdEvent__precondition() const {
    return !this->m_filteredIds.empty();
}

void PassiveConsoleTextLoggerTester::Log__FilteredIdEvent__action() {
    const NamedSeverity& picked = pickSeverity();
    const FwEventIdType id =
        this->m_filteredIds[STest::Pick::startLength(0, static_cast<U32>(this->m_filteredIds.size()))];
    ASSERT_TRUE(this->expectDropped(id, picked.severity));
    this->sendAndCheck(id, picked.severity, picked.name);
}

// ----------------------------------------------------------------------
// SetSeverityFilter: enable or disable one severity; FATAL cannot be disabled
// ----------------------------------------------------------------------

bool PassiveConsoleTextLoggerTester::Log__SetSeverityFilter__precondition() const {
    return true;
}

void PassiveConsoleTextLoggerTester::Log__SetSeverityFilter__action() {
    const NamedSeverity& picked = pickSeverity();
    const bool enabled = (STest::Pick::lowerUpper(0, 1) == 1);
    this->component.setSeverityFilter(picked.severity, enabled);
    const U32 index = filterIndex(picked.severity);
    if (index < NUM_FILTERABLE) {
        this->m_enabled[index] = enabled;
    }
    // The change is visible on the next event of that severity
    this->sendAndCheck(static_cast<FwEventIdType>(STest::Pick::startLength(0, ID_RANGE)), picked.severity, picked.name);
}

// ----------------------------------------------------------------------
// ConfigureIds: replace the ID filter with zero up to the maximum number of IDs
// ----------------------------------------------------------------------

bool PassiveConsoleTextLoggerTester::Log__ConfigureIds__precondition() const {
    return true;
}

void PassiveConsoleTextLoggerTester::Log__ConfigureIds__action() {
    FwEventIdType ids[PASSIVE_TEXT_LOGGER_ID_FILTER_SIZE];
    const FwSizeType count = STest::Pick::lowerUpper(0, PASSIVE_TEXT_LOGGER_ID_FILTER_SIZE);
    this->m_filteredIds.clear();
    for (FwSizeType i = 0; i < count; i++) {
        ids[i] = static_cast<FwEventIdType>(STest::Pick::startLength(0, ID_RANGE));
        this->m_filteredIds.push_back(ids[i]);
    }
    this->component.configure((count == 0) ? nullptr : ids, count);
}

}  // namespace Svc
