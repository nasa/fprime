// ======================================================================
// \title  LinuxI2cDriverStubTestMain.cpp
// \brief  cpp file for LinuxI2cDriver component test main function, stubbed driver
//
// This test is built when the stubbed driver is selected (FPRIME_USE_STUBBED_DRIVERS).
// ======================================================================

#include "Fw/Test/UnitTest.hpp"
#include "LinuxI2cDriverTester.hpp"

TEST(Stub, OpenAndTransactionsSucceed) {
    REQUIREMENT("LINUX-I2C-COMP-001");
    Drv::LinuxI2cDriverTester tester;
    tester.testStub();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
