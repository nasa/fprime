// ======================================================================
// \title  LinuxSpiDriverStubTestMain.cpp
// \brief  cpp file for LinuxSpiDriver component test main function, stubbed driver
//
// This test is built when the stubbed driver is selected (FPRIME_USE_STUBBED_DRIVERS).
// ======================================================================

#include "Fw/Test/UnitTest.hpp"
#include "LinuxSpiDriverTester.hpp"

TEST(Stub, OpenFailsAndTransfersSucceed) {
    REQUIREMENT("LINUX-SPI-COMP-001");
    Drv::LinuxSpiDriverTester tester;
    tester.testStub();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
