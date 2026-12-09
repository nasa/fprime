// ======================================================================
// \title  VersionTestMain.cpp
// \author sreddy
// \brief  cpp file for Version component test main function
// ======================================================================

#include <Fw/Test/UnitTest.hpp>
#include "STest/Random/Random.hpp"
#include "VersionTester.hpp"

TEST(Nominal, test_startup) {
    Svc::VersionTester tester;
    tester.test_startup();
}

TEST(Nominal, test_cmds) {
    Svc::VersionTester tester;
    tester.test_commands();
}

TEST(Nominal, test_custom_events_disabled) {
    Svc::VersionTester tester;
    tester.test_customEventsDisabled();
}

TEST(Nominal, test_set_version_rewrite) {
    Svc::VersionTester tester;
    tester.test_setVerRewrite();
}

TEST(Nominal, test_ports) {
    Svc::VersionTester tester;
    tester.test_ports();
}

TEST(Nominal, test_schedIn) {
    Svc::VersionTester tester;
    tester.test_schedIn();
}

TEST(Nominal, test_send_event_param) {
    Svc::VersionTester tester;
    tester.test_sendEventParam();
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

namespace {
constexpr U32 RANDOM_STEPS = 2000;

void traceRequirements() {
    REQUIREMENT("SVC-VERSION-001");
    REQUIREMENT("SVC-VERSION-002");
    REQUIREMENT("SVC-VERSION-003");
    REQUIREMENT("SVC-VERSION-004");
    REQUIREMENT("SVC-VERSION-005");
    REQUIREMENT("SVC-VERSION-006");
    REQUIREMENT("SVC-VERSION-007");
    REQUIREMENT("SVC-VERSION-008");
    REQUIREMENT("SVC-VERSION-009");
    REQUIREMENT("SVC-VERSION-010");
    REQUIREMENT("SVC-VERSION-011");
    REQUIREMENT("SVC-VERSION-012");
    REQUIREMENT("SVC-VERSION-013");
    REQUIREMENT("SVC-VERSION-014");
    REQUIREMENT("SVC-VERSION-015");
    REQUIREMENT("SVC-VERSION-016");
}
}  // namespace

TEST(VersionRules, RandomStartEnabled) {
    COMMENT("Random dispatch of the Versions rules against a shadow model, verbosity enabled at start-up");
    traceRequirements();
    STest::Random::seed();
    Svc::VersionTester tester;
    tester.rulesSetUp(true);
    tester.runRandomScenario(RANDOM_STEPS);
}

TEST(VersionRules, RandomStartDisabled) {
    COMMENT("Random dispatch of the Versions rules against a shadow model, verbosity disabled at start-up");
    traceRequirements();
    STest::Random::seed();
    Svc::VersionTester tester;
    tester.rulesSetUp(false);
    tester.runRandomScenario(RANDOM_STEPS);
}

TEST(VersionRules, AllCustomSlots) {
    COMMENT("Populate every configured custom slot, then request each version type");
    REQUIREMENT("SVC-VERSION-008");
    REQUIREMENT("SVC-VERSION-013");
    REQUIREMENT("SVC-VERSION-014");
    Svc::VersionTester tester;
    tester.rulesSetUp(true);
    tester.runAllSlots();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
