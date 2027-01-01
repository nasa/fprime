// ----------------------------------------------------------------------
// Main.cpp
// ----------------------------------------------------------------------

#include "Fw/Test/UnitTest.hpp"
#include "HealthTester.hpp"

TEST(Test, NominalTlm) {
    Svc::HealthTester tester;
    tester.nominalTlm();
}

TEST(Test, WarningTlm) {
    Svc::HealthTester tester;
    tester.warningTlm();
}

TEST(Test, FaultTlm) {
    Svc::HealthTester tester;
    tester.faultTlm();
}

TEST(Test, EqualWarnFatalCycles) {
    REQUIREMENT("HTH-002");
    REQUIREMENT("HTH-003");
    Svc::HealthTester tester;
    tester.equalWarnFatalCycles();
}

TEST(Test, PingEntryLimits) {
    REQUIREMENT("HTH-001");
    REQUIREMENT("HTH-002");
    Svc::HealthTester tester;
    tester.pingEntryLimits();
}

TEST(Test, DisableAllMonitoring) {
    Svc::HealthTester tester;
    tester.disableAllMonitoring();
}

TEST(Test, DisableOneMonitoring) {
    Svc::HealthTester tester;
    tester.disableOneMonitoring();
}

TEST(Test, UpdatePingTimeout) {
    Svc::HealthTester tester;
    tester.updatePingTimeout();
}

TEST(Test, UpdateTimeoutDuringPendingPing) {
    REQUIREMENT("HTH-006");
    Svc::HealthTester tester;
    tester.updateTimeoutDuringPendingPing();
}

TEST(Test, WatchdogCheck) {
    Svc::HealthTester tester;
    tester.watchdogCheck();
}

TEST(Test, WatchdogStopsOnLatePing) {
    Svc::HealthTester tester;
    tester.watchdogStopsOnLatePing(0);
}

TEST(Test, WatchdogStopsOnLatePingLastEntry) {
    Svc::HealthTester tester;
    tester.watchdogStopsOnLatePing(tester.lastPingEntry());
}

TEST(Test, NominalCmd) {
    REQUIREMENT("HTH-004");
    REQUIREMENT("HTH-005");
    REQUIREMENT("HTH-006");
    Svc::HealthTester tester;
    tester.nominalCmd();
}

TEST(Test, Nominal2CmdsDuringTlm) {
    REQUIREMENT("HTH-004");
    Svc::HealthTester tester;
    tester.nominal2CmdsDuringTlm();
}

TEST(Test, Miscellaneous) {
    Svc::HealthTester tester;
    tester.miscellaneous();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
