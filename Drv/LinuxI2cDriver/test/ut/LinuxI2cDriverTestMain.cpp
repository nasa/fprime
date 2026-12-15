// ======================================================================
// \title  LinuxI2cDriverTestMain.cpp
// \brief  cpp file for LinuxI2cDriver component test main function
//
// These tests run without I2C hardware. They cover the behavior of the driver up to the point
// where an I2C adapter character device is required. main.cpp in this directory is a bench
// harness for use with hardware and is not part of this test.
// ======================================================================

#include "Fw/Test/UnitTest.hpp"
#include "LinuxI2cDriverTester.hpp"

TEST(Boundary, WriteReadAddress) {
    REQUIREMENT("LINUX-I2C-COMP-005");
    COMMENT("Combined write/read address at the limit (65535) and one past the limit (65536)");
    Drv::LinuxI2cDriverTester tester;
    tester.testWriteReadAddressBoundary();
}

TEST(Boundary, WriteReadWriteSize) {
    REQUIREMENT("LINUX-I2C-COMP-005");
    COMMENT("Combined write/read write size at the limit (65535) and one past the limit (65536)");
    Drv::LinuxI2cDriverTester tester;
    tester.testWriteReadWriteSizeBoundary();
}

TEST(Boundary, WriteReadReadSize) {
    REQUIREMENT("LINUX-I2C-COMP-005");
    COMMENT("Combined write/read read size at the limit (65535) and one past the limit (65536)");
    Drv::LinuxI2cDriverTester tester;
    tester.testWriteReadReadSizeBoundary();
}

TEST(OffNominal, Unopened) {
    REQUIREMENT("LINUX-I2C-COMP-006");
    Drv::LinuxI2cDriverTester tester;
    tester.testUnopened();
}

TEST(OffNominal, OpenMissingDevice) {
    REQUIREMENT("LINUX-I2C-COMP-002");
    REQUIREMENT("LINUX-I2C-COMP-006");
    Drv::LinuxI2cDriverTester tester;
    tester.testOpenMissingDevice();
}

TEST(OffNominal, OpenNullDevice) {
    REQUIREMENT("LINUX-I2C-COMP-002");
    Drv::LinuxI2cDriverTester tester;
    tester.testOpenNullDevice();
}

TEST(OffNominal, NotAnI2cDevice) {
    REQUIREMENT("LINUX-I2C-COMP-006");
    Drv::LinuxI2cDriverTester tester;
    tester.testNotAnI2cDevice();
}

TEST(OffNominal, WriteReadNullBuffers) {
    REQUIREMENT("LINUX-I2C-COMP-005");
    Drv::LinuxI2cDriverTester tester;
    tester.testWriteReadNullBuffers();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
