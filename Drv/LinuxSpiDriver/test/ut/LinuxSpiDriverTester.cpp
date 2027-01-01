// ======================================================================
// \title  LinuxSpiDriver.hpp
// \author tcanham
// \brief  cpp file for LinuxSpiDriver test harness implementation class
//
// \copyright
// Copyright 2009-2015, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================

#include "LinuxSpiDriverTester.hpp"

#include <limits>
#include <vector>

namespace Drv {

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

LinuxSpiDriverTester ::LinuxSpiDriverTester()
    : LinuxSpiDriverGTestBase("Tester", MAX_HISTORY_SIZE), component("LinuxSpiDriver") {
    this->initComponents();
    this->connectPorts();
}

LinuxSpiDriverTester ::~LinuxSpiDriverTester() {}

// ----------------------------------------------------------------------
// Helper methods
// ----------------------------------------------------------------------

namespace {
//! Largest device number and chip select: no such spidev device exists
const FwIndexType NO_SUCH_INDEX = std::numeric_limits<FwIndexType>::max();
}  // namespace

void LinuxSpiDriverTester ::checkOpenError(FwIndexType device, FwIndexType select) {
    this->clearHistory();
    ASSERT_FALSE(this->component.open(device, select, SPI_FREQUENCY_1MHZ));
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_SPI_OpenError_SIZE(1);
    ASSERT_EVENTS_SPI_OpenError(0, device, select, -1);
    this->checkUnopened();
}

SpiStatus LinuxSpiDriverTester ::transfer(FwSizeType writeSize, FwSizeType readSize) {
    std::vector<U8> writeData(writeSize, 0x5A);
    std::vector<U8> readData(readSize, 0xA5);
    Fw::Buffer writeBuffer(writeData.data(), writeSize);
    Fw::Buffer readBuffer(readData.data(), readSize);
    return this->invoke_to_SpiWriteRead(0, writeBuffer, readBuffer);
}

void LinuxSpiDriverTester ::checkUnopened() {
    this->clearHistory();
    U8 writeData[] = {0x11, 0x22, 0x33};
    U8 readData[] = {0xA1, 0xA2, 0xA3};
    Fw::Buffer writeBuffer(writeData, sizeof(writeData));
    Fw::Buffer readBuffer(readData, sizeof(readData));
    ASSERT_EQ(this->invoke_to_SpiWriteRead(0, writeBuffer, readBuffer), SpiStatus::SPI_OPEN_ERR);
    // The deprecated port performs the same transfer without a status
    this->invoke_to_SpiReadWrite(0, writeBuffer, readBuffer);
    ASSERT_EQ(readData[0], 0xA1);
    ASSERT_EQ(readData[1], 0xA2);
    ASSERT_EQ(readData[2], 0xA3);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(0);
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void LinuxSpiDriverTester ::testUnopened() {
    this->checkUnopened();
}

void LinuxSpiDriverTester ::testOpenMissingDevice() {
    this->checkOpenError(NO_SUCH_INDEX, NO_SUCH_INDEX);
}

void LinuxSpiDriverTester ::testDeviceBoundary() {
    // At the limit: accepted, the open is attempted
    this->checkOpenError(0, NO_SUCH_INDEX);
    // One below the limit: rejected
    ASSERT_DEATH_IF_SUPPORTED((void)this->component.open(-1, NO_SUCH_INDEX, SPI_FREQUENCY_1MHZ),
                              "Assert: .*LinuxSpiDriver");
}

void LinuxSpiDriverTester ::testSelectBoundary() {
    // At the limit: accepted, the open is attempted
    this->checkOpenError(NO_SUCH_INDEX, 0);
    // One below the limit: rejected
    ASSERT_DEATH_IF_SUPPORTED((void)this->component.open(NO_SUCH_INDEX, -1, SPI_FREQUENCY_1MHZ),
                              "Assert: .*LinuxSpiDriver");
}

void LinuxSpiDriverTester ::testTransferSizeBoundary() {
    const FwSizeType SIZE = 16;
    // Equal sizes: accepted, the transfer stops at the unopened device
    ASSERT_EQ(this->transfer(SIZE, SIZE), SpiStatus::SPI_OPEN_ERR);
    // Read buffer one byte larger or smaller than the write buffer: rejected
    ASSERT_DEATH_IF_SUPPORTED((void)this->transfer(SIZE, SIZE + 1), "Assert: .*LinuxSpiDriver");
    ASSERT_DEATH_IF_SUPPORTED((void)this->transfer(SIZE, SIZE - 1), "Assert: .*LinuxSpiDriver");
}

void LinuxSpiDriverTester ::testInvalidBuffers() {
    U8 data[] = {0x11, 0x22};
    Fw::Buffer validBuffer(data, sizeof(data));
    Fw::Buffer invalidBuffer;
    ASSERT_DEATH_IF_SUPPORTED((void)this->invoke_to_SpiWriteRead(0, invalidBuffer, validBuffer),
                              "Assert: .*LinuxSpiDriver");
    ASSERT_DEATH_IF_SUPPORTED((void)this->invoke_to_SpiWriteRead(0, validBuffer, invalidBuffer),
                              "Assert: .*LinuxSpiDriver");
    ASSERT_DEATH_IF_SUPPORTED(this->invoke_to_SpiReadWrite(0, invalidBuffer, validBuffer), "Assert: .*LinuxSpiDriver");
    ASSERT_DEATH_IF_SUPPORTED(this->invoke_to_SpiReadWrite(0, validBuffer, invalidBuffer), "Assert: .*LinuxSpiDriver");
}

void LinuxSpiDriverTester ::testStub() {
    ASSERT_FALSE(this->component.open(NO_SUCH_INDEX, NO_SUCH_INDEX, SPI_FREQUENCY_1MHZ));
    U8 writeData[] = {0x11, 0x22, 0x33};
    U8 readData[] = {0xA1, 0xA2, 0xA3};
    Fw::Buffer writeBuffer(writeData, sizeof(writeData));
    Fw::Buffer readBuffer(readData, sizeof(readData));
    ASSERT_EQ(this->invoke_to_SpiWriteRead(0, writeBuffer, readBuffer), SpiStatus::SPI_OK);
    this->invoke_to_SpiReadWrite(0, writeBuffer, readBuffer);
    ASSERT_EQ(readData[0], 0xA1);
    ASSERT_EQ(readData[1], 0xA2);
    ASSERT_EQ(readData[2], 0xA3);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(0);
}

// ----------------------------------------------------------------------
// Bench harness, for use with hardware
// ----------------------------------------------------------------------

#if FW_ENABLE_TEXT_LOGGING
void LinuxSpiDriverTester::textLogIn(FwEventIdType id,                //!< The event ID
                                     const Fw::Time& timeTag,         //!< The time
                                     const Fw::LogSeverity severity,  //!< The severity
                                     const Fw::TextLogString& text    //!< The event string
) {
    TextLogEntry e = {id, timeTag, severity, text};

    printTextLogHistoryEntry(e, stdout);
}
#endif

void LinuxSpiDriverTester::sendBuffer(U8* buffer, FwSizeType size) {
    (void)this->component.open(8, 0, SPI_FREQUENCY_1MHZ);

    Fw::Buffer w(buffer, size);

    printf("WRITE: ");
    for (FwSizeType byte = 0; byte < size; byte++) {
        printf("0x%02X ", buffer[byte]);
    }
    printf("\n");

    std::vector<U8> rb(size);
    Fw::Buffer r(rb.data(), size);

    this->invoke_to_SpiReadWrite(0, w, r);

    printf("READ: ");
    for (FwSizeType byte = 0; byte < size; byte++) {
        printf("0x%02X ", rb[byte]);
    }
    printf("\n");
}

}  // end namespace Drv
