// ======================================================================
// \title  LinuxI2cDriver.hpp
// \author tcanham
// \brief  cpp file for LinuxI2cDriver test harness implementation class
//
// \copyright
// Copyright 2009-2015, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================

#include "LinuxI2cDriverTester.hpp"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <vector>

namespace Drv {

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

LinuxI2cDriverTester ::LinuxI2cDriverTester()
    : LinuxI2cDriverGTestBase("Tester", MAX_HISTORY_SIZE), component("LinuxI2cDriver") {
    this->initComponents();
    this->connectPorts();
}

LinuxI2cDriverTester ::~LinuxI2cDriverTester() {}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void LinuxI2cDriverTester ::sendData(U32 addr, U8* data, Fw::Buffer::SizeType size) {
    Fw::Buffer dataBuff;
    dataBuff.setData(data);
    dataBuff.setSize(size);
    (void)this->invoke_to_write(0, addr, dataBuff);
}

void LinuxI2cDriverTester::open(const char* device) {
    (void)this->component.open(device);
}

void LinuxI2cDriverTester ::testUnopened() {
    this->checkAllTransactions(I2cStatus::I2C_OPEN_ERR);
}

void LinuxI2cDriverTester ::testOpenMissingDevice() {
    // The directory does not exist, so that nothing can be opened there
    ASSERT_FALSE(this->component.open("./linux_i2c_missing_dir/i2c-0"));
    this->checkAllTransactions(I2cStatus::I2C_OPEN_ERR);
}

void LinuxI2cDriverTester ::testOpenNullDevice() {
    ASSERT_DEATH_IF_SUPPORTED((void)this->component.open(nullptr), "Assert: .*LinuxI2cDriver");
}

void LinuxI2cDriverTester ::testNotAnI2cDevice() {
    this->openRegularFile();
    // A regular file refuses the address selection: nothing is written or read
    U8 writeData[] = {0x11, 0x22, 0x33};
    Fw::Buffer writeBuffer(writeData, sizeof(writeData));
    EXPECT_EQ(this->invoke_to_write(0, 0x48, writeBuffer), I2cStatus::I2C_ADDRESS_ERR);
    U8 readData[] = {0xA1, 0xA2, 0xA3};
    Fw::Buffer readBuffer(readData, sizeof(readData));
    EXPECT_EQ(this->invoke_to_read(0, 0x48, readBuffer), I2cStatus::I2C_ADDRESS_ERR);
    EXPECT_EQ(readData[0], 0xA1);
    EXPECT_EQ(readData[1], 0xA2);
    EXPECT_EQ(readData[2], 0xA3);
    // A regular file refuses the combined transaction
    EXPECT_EQ(this->invoke_to_writeRead(0, 0x48, writeBuffer, readBuffer), I2cStatus::I2C_OTHER_ERR);
    EXPECT_EQ(readData[0], 0xA1);
    EXPECT_EQ(readData[1], 0xA2);
    EXPECT_EQ(readData[2], 0xA3);
    this->removeRegularFile();
}

void LinuxI2cDriverTester ::testWriteReadAddressBoundary() {
    this->openRegularFile();
    // At the limit: accepted and passed on to the device, which refuses the transaction
    EXPECT_EQ(this->writeReadOnRegularFile(MAX_WRITE_READ_FIELD, 1, 1), I2cStatus::I2C_OTHER_ERR);
    // One past the limit: rejected
    EXPECT_DEATH_IF_SUPPORTED((void)this->writeReadOnRegularFile(MAX_WRITE_READ_FIELD + 1, 1, 1),
                              "Assert: .*LinuxI2cDriver");
    this->removeRegularFile();
}

void LinuxI2cDriverTester ::testWriteReadWriteSizeBoundary() {
    this->openRegularFile();
    EXPECT_EQ(this->writeReadOnRegularFile(0x48, MAX_WRITE_READ_FIELD, 1), I2cStatus::I2C_OTHER_ERR);
    EXPECT_DEATH_IF_SUPPORTED((void)this->writeReadOnRegularFile(0x48, MAX_WRITE_READ_FIELD + 1, 1),
                              "Assert: .*LinuxI2cDriver");
    this->removeRegularFile();
}

void LinuxI2cDriverTester ::testWriteReadReadSizeBoundary() {
    this->openRegularFile();
    EXPECT_EQ(this->writeReadOnRegularFile(0x48, 1, MAX_WRITE_READ_FIELD), I2cStatus::I2C_OTHER_ERR);
    EXPECT_DEATH_IF_SUPPORTED((void)this->writeReadOnRegularFile(0x48, 1, MAX_WRITE_READ_FIELD + 1),
                              "Assert: .*LinuxI2cDriver");
    this->removeRegularFile();
}

void LinuxI2cDriverTester ::testWriteReadNullBuffers() {
    this->openRegularFile();
    U8 data[] = {0x11, 0x22};
    Fw::Buffer validBuffer(data, sizeof(data));
    Fw::Buffer nullBuffer(nullptr, sizeof(data));
    EXPECT_DEATH_IF_SUPPORTED((void)this->invoke_to_writeRead(0, 0x48, nullBuffer, validBuffer),
                              "Assert: .*LinuxI2cDriver");
    EXPECT_DEATH_IF_SUPPORTED((void)this->invoke_to_writeRead(0, 0x48, validBuffer, nullBuffer),
                              "Assert: .*LinuxI2cDriver");
    this->removeRegularFile();
}

void LinuxI2cDriverTester ::testStub() {
    // The stubbed driver opens anything, including a device that does not exist
    ASSERT_TRUE(this->component.open("./linux_i2c_missing_dir/i2c-0"));
    this->checkAllTransactions(I2cStatus::I2C_OK);
}

// ----------------------------------------------------------------------
// Helper methods
// ----------------------------------------------------------------------

namespace {
const char* const REGULAR_FILE = "./linux_i2c_not_a_device.tmp";
}

void LinuxI2cDriverTester ::openRegularFile() {
    FILE* const file = ::fopen(REGULAR_FILE, "w");
    ASSERT_NE(file, nullptr) << strerror(errno);
    (void)::fclose(file);
    ASSERT_TRUE(this->component.open(REGULAR_FILE));
}

void LinuxI2cDriverTester ::removeRegularFile() {
    ASSERT_EQ(::remove(REGULAR_FILE), 0) << strerror(errno);
}

void LinuxI2cDriverTester ::checkAllTransactions(I2cStatus expectedStatus) {
    U8 writeData[] = {0x11, 0x22, 0x33};
    U8 readData[] = {0xA1, 0xA2, 0xA3};
    Fw::Buffer writeBuffer(writeData, sizeof(writeData));
    Fw::Buffer readBuffer(readData, sizeof(readData));
    ASSERT_EQ(this->invoke_to_write(0, 0x48, writeBuffer), expectedStatus);
    ASSERT_EQ(this->invoke_to_read(0, 0x48, readBuffer), expectedStatus);
    ASSERT_EQ(this->invoke_to_writeRead(0, 0x48, writeBuffer, readBuffer), expectedStatus);
    ASSERT_EQ(writeData[0], 0x11);
    ASSERT_EQ(writeData[1], 0x22);
    ASSERT_EQ(writeData[2], 0x33);
    ASSERT_EQ(readData[0], 0xA1);
    ASSERT_EQ(readData[1], 0xA2);
    ASSERT_EQ(readData[2], 0xA3);
}

I2cStatus LinuxI2cDriverTester ::writeReadOnRegularFile(U32 addr, FwSizeType writeSize, FwSizeType readSize) {
    std::vector<U8> writeData(writeSize, 0x5A);
    std::vector<U8> readData(readSize, 0xA5);
    Fw::Buffer writeBuffer(writeData.data(), writeSize);
    Fw::Buffer readBuffer(readData.data(), readSize);
    return this->invoke_to_writeRead(0, addr, writeBuffer, readBuffer);
}

}  // end namespace Drv
