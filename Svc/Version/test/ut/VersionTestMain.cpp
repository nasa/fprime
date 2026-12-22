// ======================================================================
// \title  VersionTestMain.cpp
// \author sreddy
// \brief  cpp file for Version component test main function
// ======================================================================

#include <Fw/Test/UnitTest.hpp>
#include "STest/Random/Random.hpp"
#include "VersionTester.hpp"

TEST(Nominal, test_startup) {
    REQUIREMENT("SVC-VERSION-001");
    REQUIREMENT("SVC-VERSION-002");
    REQUIREMENT("SVC-VERSION-003");
    REQUIREMENT("SVC-VERSION-004");
    Svc::VersionTester tester;
    tester.test_startup();
}

TEST(Nominal, test_cmds) {
    REQUIREMENT("SVC-VERSION-005");
    REQUIREMENT("SVC-VERSION-006");
    REQUIREMENT("SVC-VERSION-007");
    REQUIREMENT("SVC-VERSION-008");
    REQUIREMENT("SVC-VERSION-009");
    REQUIREMENT("SVC-VERSION-010");
    REQUIREMENT("SVC-VERSION-011");
    REQUIREMENT("SVC-VERSION-012");
    REQUIREMENT("SVC-VERSION-013");
    Svc::VersionTester tester;
    tester.test_commands();
}

TEST(OffNominal, test_invalid_version_type) {
    COMMENT("A VERSION command with a version type outside the enumeration is rejected");
    REQUIREMENT("SVC-VERSION-005");
    Svc::VersionTester tester;
    tester.test_invalidVersionType();
}

TEST(Nominal, test_custom_events_disabled) {
    REQUIREMENT("SVC-VERSION-004");
    REQUIREMENT("SVC-VERSION-009");
    Svc::VersionTester tester;
    tester.test_customEventsDisabled();
}

TEST(Nominal, test_set_version_rewrite) {
    REQUIREMENT("SVC-VERSION-014");
    Svc::VersionTester tester;
    tester.test_setVerRewrite();
}

TEST(Nominal, test_ports) {
    REQUIREMENT("SVC-VERSION-014");
    REQUIREMENT("SVC-VERSION-015");
    Svc::VersionTester tester;
    tester.test_ports();
}

TEST(Nominal, test_schedIn) {
    REQUIREMENT("SVC-VERSION-016");
    Svc::VersionTester tester;
    tester.test_schedIn();
}

TEST(Nominal, test_send_event_param) {
    REQUIREMENT("SVC-VERSION-016");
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
    REQUIREMENT("SVC-VERSION-005");
    REQUIREMENT("SVC-VERSION-006");
    REQUIREMENT("SVC-VERSION-007");
    REQUIREMENT("SVC-VERSION-008");
    REQUIREMENT("SVC-VERSION-009");
    REQUIREMENT("SVC-VERSION-014");
    REQUIREMENT("SVC-VERSION-015");
    REQUIREMENT("SVC-VERSION-016");
    COMMENT("Random dispatch of the Versions rules against a shadow model, verbosity enabled at start-up");
    traceRequirements();
    STest::Random::seed();
    Svc::VersionTester tester;
    tester.rulesSetUp(true);
    tester.runRandomScenario(RANDOM_STEPS);
}

TEST(VersionRules, RandomStartDisabled) {
    REQUIREMENT("SVC-VERSION-005");
    REQUIREMENT("SVC-VERSION-006");
    REQUIREMENT("SVC-VERSION-007");
    REQUIREMENT("SVC-VERSION-008");
    REQUIREMENT("SVC-VERSION-009");
    REQUIREMENT("SVC-VERSION-014");
    REQUIREMENT("SVC-VERSION-015");
    REQUIREMENT("SVC-VERSION-016");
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

TEST(VersionRules, CustomSlotLimit) {
    COMMENT("Set and get the last configured custom slot, then the slot one past it");
    REQUIREMENT("SVC-VERSION-014");
    REQUIREMENT("SVC-VERSION-015");
    Svc::VersionTester tester;
    tester.rulesSetUp(true);
    tester.runSlotLimit();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
