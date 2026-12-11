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

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
