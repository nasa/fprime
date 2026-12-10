// ======================================================================
// \title  LinuxGpioDriverStubTestMain.cpp
// \brief  cpp file for LinuxGpioDriver component test main function, stubbed driver
//
// These tests are built when the stubbed driver is selected (FPRIME_USE_STUBBED_DRIVERS).
// ======================================================================

#include "Fw/Test/UnitTest.hpp"
#include "LinuxGpioDriverTester.hpp"

TEST(Stub, OpenNotSupported) {
    REQUIREMENT("LINUX-GPIO-COMP-002");
    Drv::LinuxGpioDriverTester tester;
    tester.testStubOpen();
}

TEST(Stub, ReadWriteFail) {
    REQUIREMENT("LINUX-GPIO-COMP-001");
    Drv::LinuxGpioDriverTester tester;
    tester.testStubReadWrite();
}

TEST(Stub, StartUnopened) {
    REQUIREMENT("LINUX-GPIO-COMP-006");
    Drv::LinuxGpioDriverTester tester;
    tester.testStartUnopened();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
