// ======================================================================
// \title  LinuxSpiDriverTestMain.cpp
// \brief  cpp file for LinuxSpiDriver component test main function
//
// These tests run without SPI hardware. They cover the behavior of the driver up to the point
// where a spidev character device is required. main.cpp in this directory is a bench harness
// for use with hardware and is not part of this test.
// ======================================================================

#include "Fw/Test/UnitTest.hpp"
#include "LinuxSpiDriverTester.hpp"

TEST(Boundary, Device) {
    REQUIREMENT("LINUX-SPI-COMP-002");
    COMMENT("Device number at the lower limit (0) and one below it (-1)");
    Drv::LinuxSpiDriverTester tester;
    tester.testDeviceBoundary();
}

TEST(Boundary, Select) {
    REQUIREMENT("LINUX-SPI-COMP-002");
    COMMENT("Chip select at the lower limit (0) and one below it (-1)");
    Drv::LinuxSpiDriverTester tester;
    tester.testSelectBoundary();
}

TEST(Boundary, TransferSize) {
    REQUIREMENT("LINUX-SPI-COMP-005");
    COMMENT("Read buffer of the size of the write buffer, and one byte more and less");
    Drv::LinuxSpiDriverTester tester;
    tester.testTransferSizeBoundary();
}

TEST(OffNominal, Unopened) {
    REQUIREMENT("LINUX-SPI-COMP-005");
    REQUIREMENT("LINUX-SPI-COMP-007");
    Drv::LinuxSpiDriverTester tester;
    tester.testUnopened();
}

TEST(OffNominal, OpenMissingDevice) {
    REQUIREMENT("LINUX-SPI-COMP-002");
    REQUIREMENT("LINUX-SPI-COMP-006");
    Drv::LinuxSpiDriverTester tester;
    tester.testOpenMissingDevice();
}

TEST(OffNominal, InvalidBuffers) {
    REQUIREMENT("LINUX-SPI-COMP-005");
    Drv::LinuxSpiDriverTester tester;
    tester.testInvalidBuffers();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
