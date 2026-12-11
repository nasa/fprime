// ======================================================================
// \title  FileDispatcherTestMain.cpp
// \author tcanham
// \brief  cpp file for FileDispatcher component test main function
// ======================================================================

#include "FileDispatcherTester.hpp"
#include "Fw/Test/UnitTest.hpp"

TEST(Nominal, DispatchTest) {
    REQUIREMENT("FPRIME-FDISP-001");
    REQUIREMENT("FPRIME-FDISP-003");
    Svc::FileDispatcherTester tester;
    tester.dispatchTest();
}

TEST(Nominal, DispatchMaxLengthNameTest) {
    REQUIREMENT("FPRIME-FDISP-001");
    REQUIREMENT("FPRIME-FDISP-003");
    Svc::FileDispatcherTester tester;
    tester.dispatchMaxLengthNameTest();
}

TEST(Nominal, DispatchPastMaxLengthNameTest) {
    REQUIREMENT("FPRIME-FDISP-001");
    Svc::FileDispatcherTester tester;
    tester.dispatchPastMaxLengthNameTest();
}

TEST(Nominal, DispatchAllDisabledTest) {
    REQUIREMENT("FPRIME-FDISP-002");
    REQUIREMENT("FPRIME-FDISP-003");
    Svc::FileDispatcherTester tester;
    tester.dispatchAllDisabledTest();
}

TEST(Nominal, DispatchAllCmdDisabledTest) {
    REQUIREMENT("FPRIME-FDISP-002");
    REQUIREMENT("FPRIME-FDISP-003");
    Svc::FileDispatcherTester tester;
    tester.dispatchAllCmdDisabledTest();
}

TEST(Nominal, DispatchAllCmdEnabledTest) {
    REQUIREMENT("FPRIME-FDISP-002");
    REQUIREMENT("FPRIME-FDISP-003");
    Svc::FileDispatcherTester tester;
    tester.dispatchAllCmdEnabledTest();
}

TEST(Nominal, DispatchPingTest) {
    Svc::FileDispatcherTester tester;
    tester.dispatchPingTest();
}

TEST(Boundary, ConfigureEntriesPastLimitTest) {
    COMMENT("A table of FILE_DISPATCHER_MAX_TABLE_SIZE entries is accepted; one entry more asserts.");
    REQUIREMENT("FPRIME-FDISP-002");
    Svc::FileDispatcherTester tester;
    tester.configureEntriesPastLimitTest();
}

TEST(Boundary, ConfigurePortLimitsTest) {
    COMMENT("The last dispatch port is accepted and dispatched to; MAX_FILE_DISPATCH_PORTS asserts.");
    REQUIREMENT("FPRIME-FDISP-002");
    REQUIREMENT("FPRIME-FDISP-003");
    Svc::FileDispatcherTester tester;
    tester.configurePortLimitsTest();
}

TEST(Boundary, ConfigureExtensionLimitsTest) {
    COMMENT("A one-character file extension is accepted and dispatched; an empty extension asserts.");
    REQUIREMENT("FPRIME-FDISP-002");
    Svc::FileDispatcherTester tester;
    tester.configureExtensionLimitsTest();
}

TEST(Boundary, NotConnectedThrottleTest) {
    COMMENT("FileDispatchPortNotConnected is emitted 5 times, its throttle, and not a sixth.");
    Svc::FileDispatcherTester tester(false);
    tester.notConnectedThrottleTest();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
