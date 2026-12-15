// ======================================================================
// \title  LinuxGpioDriverTestMain.cpp
// \brief  cpp file for LinuxGpioDriver component test main function
//
// These tests run without GPIO hardware. They cover the behavior of the driver up to the point
// where a GPIO chip character device is required.
// ======================================================================

#include "Fw/Test/UnitTest.hpp"
#include "LinuxGpioDriverTester.hpp"

TEST(Boundary, ConfigurationLowest) {
    REQUIREMENT("LINUX-GPIO-COMP-002");
    COMMENT("Configuration at the lower limit (GPIO_OUTPUT) and one below it");
    Drv::LinuxGpioDriverTester tester;
    tester.testConfigurationAccepted(Drv::LinuxGpioDriver::GPIO_OUTPUT);
    tester.testConfigurationRejected(Drv::LinuxGpioDriver::GPIO_OUTPUT - 1);
}

TEST(Boundary, ConfigurationHighest) {
    REQUIREMENT("LINUX-GPIO-COMP-002");
    COMMENT("Configuration at the upper limit (GPIO_INTERRUPT_BOTH_RISING_AND_FALLING_EDGES) and one past it");
    Drv::LinuxGpioDriverTester tester;
    tester.testConfigurationAccepted(Drv::LinuxGpioDriver::GPIO_INTERRUPT_BOTH_RISING_AND_FALLING_EDGES);
    tester.testConfigurationRejected(Drv::LinuxGpioDriver::MAX_GPIO_CONFIGURATION);
}

TEST(OffNominal, OpenMissingChip) {
    REQUIREMENT("LINUX-GPIO-COMP-008");
    Drv::LinuxGpioDriverTester tester;
    tester.testOpenMissingChip();
}

TEST(OffNominal, OpenNotAChip) {
    REQUIREMENT("LINUX-GPIO-COMP-008");
    Drv::LinuxGpioDriverTester tester;
    tester.testOpenNotAChip();
}

TEST(OffNominal, OpenNullDevice) {
    REQUIREMENT("LINUX-GPIO-COMP-002");
    Drv::LinuxGpioDriverTester tester;
    tester.testOpenNullDevice();
}

TEST(OffNominal, ReadUnopened) {
    REQUIREMENT("LINUX-GPIO-COMP-004");
    Drv::LinuxGpioDriverTester tester;
    tester.testReadUnopened();
}

TEST(OffNominal, WriteUnopened) {
    REQUIREMENT("LINUX-GPIO-COMP-004");
    Drv::LinuxGpioDriverTester tester;
    tester.testWriteUnopened();
}

TEST(OffNominal, StartUnopened) {
    REQUIREMENT("LINUX-GPIO-COMP-006");
    Drv::LinuxGpioDriverTester tester;
    tester.testStartUnopened();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
