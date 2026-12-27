// ======================================================================
// \title  LinuxGpioDriverTester.cpp
// \brief  cpp file for LinuxGpioDriver component test harness implementation class
// ======================================================================

#include "LinuxGpioDriverTester.hpp"

#include <cerrno>
#include <cstdio>
#include <cstring>

namespace Drv {

namespace {
//! Chip path in a directory that does not exist, so that nothing can be opened or created there
const char* const MISSING_CHIP = "./linux_gpio_missing_dir/gpiochip0";
}  // namespace

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

LinuxGpioDriverTester ::LinuxGpioDriverTester()
    : LinuxGpioDriverGTestBase("LinuxGpioDriverTester", LinuxGpioDriverTester::MAX_HISTORY_SIZE),
      component("LinuxGpioDriver") {
    this->initComponents();
    this->connectPorts();
}

LinuxGpioDriverTester ::~LinuxGpioDriverTester() {}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void LinuxGpioDriverTester ::testConfigurationAccepted(LinuxGpioDriver::GpioConfiguration configuration) {
    this->clearHistory();
    ASSERT_EQ(this->component.open(MISSING_CHIP, 0, configuration), Os::File::Status::DOESNT_EXIST);
    this->checkOpenChipError(MISSING_CHIP, Os::File::Status::DOESNT_EXIST);
}

void LinuxGpioDriverTester ::testConfigurationRejected(I32 configuration) {
    ASSERT_DEATH_IF_SUPPORTED(
        (void)this->component.open(MISSING_CHIP, 0, static_cast<LinuxGpioDriver::GpioConfiguration>(configuration)),
        "Assert: .*LinuxGpioDriver");
}

void LinuxGpioDriverTester ::testOpenMissingChip() {
    this->clearHistory();
    ASSERT_EQ(this->component.open(MISSING_CHIP, 0, LinuxGpioDriver::GPIO_INPUT), Os::File::Status::DOESNT_EXIST);
    this->checkOpenChipError(MISSING_CHIP, Os::File::Status::DOESNT_EXIST);
}

void LinuxGpioDriverTester ::testOpenNotAChip() {
    const char* const device = "./linux_gpio_not_a_chip.tmp";
    FILE* const file = ::fopen(device, "w");
    ASSERT_NE(file, nullptr) << strerror(errno);
    (void)::fclose(file);

    this->clearHistory();
    // A regular file does not answer the chip information request
    const Os::File::Status status = this->component.open(device, 0, LinuxGpioDriver::GPIO_OUTPUT, Fw::Logic::HIGH);
    EXPECT_EQ(status, Os::File::Status::OTHER_ERROR);
    ASSERT_EQ(::remove(device), 0) << strerror(errno);
    this->checkOpenChipError(device, Os::File::Status::OTHER_ERROR);
}

void LinuxGpioDriverTester ::testOpenNullDevice() {
    ASSERT_DEATH_IF_SUPPORTED((void)this->component.open(nullptr, 0, LinuxGpioDriver::GPIO_INPUT),
                              "Assert: .*LinuxGpioDriver");
}

void LinuxGpioDriverTester ::testReadUnopened() {
    Fw::Logic state = Fw::Logic::HIGH;
    ASSERT_EQ(this->invoke_to_gpioRead(0, state), Drv::GpioStatus::INVALID_MODE);
    ASSERT_EQ(state, Fw::Logic::HIGH);
    state = Fw::Logic::LOW;
    ASSERT_EQ(this->invoke_to_gpioRead(0, state), Drv::GpioStatus::INVALID_MODE);
    ASSERT_EQ(state, Fw::Logic::LOW);
    ASSERT_EVENTS_SIZE(0);
}

void LinuxGpioDriverTester ::testWriteUnopened() {
    ASSERT_EQ(this->invoke_to_gpioWrite(0, Fw::Logic::HIGH), Drv::GpioStatus::INVALID_MODE);
    ASSERT_EQ(this->invoke_to_gpioWrite(0, Fw::Logic::LOW), Drv::GpioStatus::INVALID_MODE);
    ASSERT_EVENTS_SIZE(0);
}

void LinuxGpioDriverTester ::testStartUnopened() {
    ASSERT_EQ(this->component.start(), Drv::GpioStatus::INVALID_MODE);
    // No thread was started: no interrupt is reported
    this->component.stop();
    ASSERT_from_gpioInterrupt_SIZE(0);
    ASSERT_EVENTS_SIZE(0);
}

void LinuxGpioDriverTester ::testStubOpen() {
    const LinuxGpioDriver::GpioConfiguration configurations[] = {
        LinuxGpioDriver::GPIO_OUTPUT,
        LinuxGpioDriver::GPIO_INPUT,
        LinuxGpioDriver::GPIO_INTERRUPT_RISING_EDGE,
        LinuxGpioDriver::GPIO_INTERRUPT_FALLING_EDGE,
        LinuxGpioDriver::GPIO_INTERRUPT_BOTH_RISING_AND_FALLING_EDGES,
    };
    for (const LinuxGpioDriver::GpioConfiguration configuration : configurations) {
        ASSERT_EQ(this->component.open(MISSING_CHIP, 0, configuration), Os::File::Status::NOT_SUPPORTED);
        // The pin is not configured for interrupts, so the interrupt thread is refused
        ASSERT_EQ(this->component.start(), Drv::GpioStatus::INVALID_MODE);
    }
    ASSERT_EVENTS_SIZE(0);
}

void LinuxGpioDriverTester ::testStubReadWrite() {
    Fw::Logic state = Fw::Logic::HIGH;
    ASSERT_EQ(this->invoke_to_gpioRead(0, state), Drv::GpioStatus::UNKNOWN_ERROR);
    ASSERT_EQ(state, Fw::Logic::HIGH);
    ASSERT_EQ(this->invoke_to_gpioWrite(0, Fw::Logic::HIGH), Drv::GpioStatus::UNKNOWN_ERROR);
    ASSERT_EQ(this->invoke_to_gpioWrite(0, Fw::Logic::LOW), Drv::GpioStatus::UNKNOWN_ERROR);
    ASSERT_EVENTS_SIZE(0);
}

// ----------------------------------------------------------------------
// Helper functions
// ----------------------------------------------------------------------

void LinuxGpioDriverTester ::checkOpenChipError(const char* device, Os::File::Status expectedStatus) {
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_OpenChipError_SIZE(1);
    ASSERT_EVENTS_OpenChipError(0, device, Os::FileStatus(static_cast<Os::FileStatus::T>(expectedStatus)));
    this->checkUnopened();
}

void LinuxGpioDriverTester ::checkUnopened() {
    Fw::Logic state = Fw::Logic::HIGH;
    ASSERT_EQ(this->invoke_to_gpioRead(0, state), Drv::GpioStatus::INVALID_MODE);
    ASSERT_EQ(this->invoke_to_gpioWrite(0, Fw::Logic::HIGH), Drv::GpioStatus::INVALID_MODE);
    ASSERT_EQ(this->component.start(), Drv::GpioStatus::INVALID_MODE);
}

}  // namespace Drv
