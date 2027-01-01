#include <Fw/Test/UnitTest.hpp>
#include "PassiveConsoleTextLoggerTester.hpp"
#include "STest/Random/Random.hpp"

TEST(Filtering, SeverityFilter) {
    REQUIREMENT("ISF-PTL-001");
    REQUIREMENT("ISF-PTL-002");
    Svc::PassiveConsoleTextLoggerTester tester;
    tester.testSeverityFilter();
}

TEST(Filtering, FatalNeverFiltered) {
    REQUIREMENT("ISF-PTL-003");
    Svc::PassiveConsoleTextLoggerTester tester;
    tester.testSeverityFilterFatalNeverFiltered();
}

TEST(Filtering, DisableAll) {
    REQUIREMENT("ISF-PTL-002");
    REQUIREMENT("ISF-PTL-003");
    Svc::PassiveConsoleTextLoggerTester tester;
    tester.testSeverityFilterDisableAll();
}

TEST(Filtering, IdFilterLimits) {
    COMMENT("A filter of PASSIVE_TEXT_LOGGER_ID_FILTER_SIZE IDs is accepted and applied; one ID more asserts.");
    REQUIREMENT("ISF-PTL-002");
    Svc::PassiveConsoleTextLoggerTester tester;
    tester.testIdFilterLimits();
}

TEST(OffNominal, InvalidSeverity) {
    COMMENT("An event with a severity outside the enumeration is printed with a severity error label.");
    REQUIREMENT("ISF-PTL-001");
    Svc::PassiveConsoleTextLoggerTester tester;
    tester.testInvalidSeverity();
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

TEST(PassiveConsoleTextLoggerRules, Random) {
    REQUIREMENT("ISF-PTL-002");
    REQUIREMENT("ISF-PTL-003");
    COMMENT("Random dispatch of the Log rules against a shadow model of the severity and ID filters");
    STest::Random::seed();
    Svc::PassiveConsoleTextLoggerTester tester;
    tester.rulesSetUp();
    tester.runRandomScenario(5000);
}

TEST(PassiveConsoleTextLoggerRules, LineLimit) {
    REQUIREMENT("ISF-PTL-001");
    COMMENT("Texts that fill the formatted line exactly, exceed it by one character, and fill the text argument");
    Svc::PassiveConsoleTextLoggerTester tester;
    tester.rulesSetUp();
    tester.runLineLimit();
}
