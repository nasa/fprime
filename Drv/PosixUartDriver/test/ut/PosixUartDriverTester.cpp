// ======================================================================
// \title  PosixUartDriverTester.cpp
// \brief  cpp file for PosixUartDriver component test harness implementation class
// ======================================================================

#include "PosixUartDriverTester.hpp"
#include "Os/Task.hpp"
#include "STest/Pick/Pick.hpp"

#include <fcntl.h>
#include <poll.h>
#include <unistd.h>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace Drv {

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

PosixUartDriverTester ::PosixUartDriverTester()
    : PosixUartDriverGTestBase("PosixUartDriverTester", PosixUartDriverTester::MAX_HISTORY_SIZE),
      m_device{},
      m_master(-1),
      component("PosixUartDriver"),
      m_recvCalls(0),
      m_allocateCalls(0),
      m_quitOnError(false),
      m_failAllocation(false) {
    this->initComponents();
    this->connectPorts();
}

PosixUartDriverTester ::~PosixUartDriverTester() {
    this->closeMaster();
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void PosixUartDriverTester ::testOpenConfiguresDevice() {
    this->createPseudoTerminal();
    this->openDevice(PosixUartDriver::BAUD_115K, PosixUartDriver::NO_FLOW, PosixUartDriver::PARITY_NONE);

    struct termios settings;
    this->readDeviceSettings(settings);
    ASSERT_EQ(cfgetispeed(&settings), static_cast<speed_t>(B115200));
    ASSERT_EQ(cfgetospeed(&settings), static_cast<speed_t>(B115200));
    // Local line, no hardware flow control. Character size and parity are not checked: a pseudo-terminal
    // forces 8 data bits without parity whatever is requested.
    ASSERT_NE(settings.c_cflag & static_cast<tcflag_t>(CLOCAL), 0U);
    ASSERT_EQ(settings.c_cflag & static_cast<tcflag_t>(CRTSCTS), 0U);
    // Raw input and output: no echo, no line editing, no output translation
    ASSERT_EQ(settings.c_lflag, 0U);
    ASSERT_EQ(settings.c_oflag, 0U);
    ASSERT_EQ(settings.c_iflag, static_cast<tcflag_t>(INPCK));
    // Reads return after 1 second without data
    ASSERT_EQ(settings.c_cc[VMIN], 0);
    ASSERT_EQ(settings.c_cc[VTIME], 10);
}

void PosixUartDriverTester ::testHardwareFlowControl() {
    this->createPseudoTerminal();
    this->openDevice(PosixUartDriver::BAUD_115K, PosixUartDriver::HW_FLOW, PosixUartDriver::PARITY_NONE);

    struct termios settings;
    this->readDeviceSettings(settings);
    ASSERT_NE(settings.c_cflag & static_cast<tcflag_t>(CRTSCTS), 0U);
}

void PosixUartDriverTester ::testBaudRate(PosixUartDriver::UartBaudRate baud, speed_t expectedSpeed) {
    this->createPseudoTerminal();
    this->openDevice(baud);

    struct termios settings;
    this->readDeviceSettings(settings);
    ASSERT_EQ(cfgetispeed(&settings), expectedSpeed);
    ASSERT_EQ(cfgetospeed(&settings), expectedSpeed);
}

void PosixUartDriverTester ::testInvalidBaudRate(I32 baud) {
    this->createPseudoTerminal();
    ASSERT_DEATH_IF_SUPPORTED(
        this->component.open(this->m_device, static_cast<PosixUartDriver::UartBaudRate>(baud), PosixUartDriver::NO_FLOW,
                             PosixUartDriver::PARITY_NONE, DEFAULT_ALLOCATION_SIZE),
        "Assert: .*PosixUartDriver");
}

void PosixUartDriverTester ::testParity(PosixUartDriver::UartParity parity) {
    this->createPseudoTerminal();
    if (parity == PosixUartDriver::PARITY_NONE) {
        this->openDevice(PosixUartDriver::BAUD_115K, PosixUartDriver::NO_FLOW, parity);
    } else {
        // A pseudo-terminal has no parity. Some C libraries report the dropped parity enable as a failed
        // configuration; the driver must then refuse the port with ConfigError.
        this->clearHistory();
        const bool opened = this->component.open(this->m_device, PosixUartDriver::BAUD_115K, PosixUartDriver::NO_FLOW,
                                                 parity, DEFAULT_ALLOCATION_SIZE);
        ASSERT_EVENTS_SIZE(1);
        if (not opened) {
            ASSERT_EVENTS_ConfigError_SIZE(1);
            const EventEntry_ConfigError& event = this->eventHistory_ConfigError->at(0);
            ASSERT_STREQ(event.device.toChar(), this->m_device);
            ASSERT_EQ(event.step, PosixUartDriver_ConfigStep::SET_LINE_SETTINGS);
            ASSERT_NE(event.error, 0);
            ASSERT_from_ready_SIZE(0);
            return;
        }
        ASSERT_EVENTS_PortOpened_SIZE(1);
    }

    struct termios settings;
    this->readDeviceSettings(settings);
    // Odd parity is selected for PARITY_ODD only. Parity enable (PARENB) is not checked: a pseudo-terminal
    // clears it whatever is requested, so PARITY_EVEN and PARITY_NONE read back alike.
    const bool oddSelected = (settings.c_cflag & static_cast<tcflag_t>(PARODD)) != 0U;
    ASSERT_EQ(oddSelected, parity == PosixUartDriver::PARITY_ODD);
}

void PosixUartDriverTester ::testOpenClearsStaleFlowControl() {
    this->createPseudoTerminal();
    // Holding the device open keeps its settings until the driver opens it
    const int device = ::open(this->m_device, O_RDWR | O_NOCTTY);
    ASSERT_NE(device, -1) << strerror(errno);
    this->presetDeviceFlags(device, CRTSCTS);

    this->openDevice(PosixUartDriver::BAUD_115K, PosixUartDriver::NO_FLOW, PosixUartDriver::PARITY_NONE);

    struct termios settings;
    this->readDeviceSettings(settings);
    (void)::close(device);
    ASSERT_EQ(settings.c_cflag & static_cast<tcflag_t>(CRTSCTS), 0U) << "NO_FLOW left hardware flow control enabled";
}

void PosixUartDriverTester ::testOpenClearsStaleOddParity() {
    this->createPseudoTerminal();
    const int device = ::open(this->m_device, O_RDWR | O_NOCTTY);
    ASSERT_NE(device, -1) << strerror(errno);
    this->presetDeviceFlags(device, PARODD);

    // The return value is not checked: some C libraries refuse parity on a pseudo-terminal (see testParity), after
    // the other line settings have been applied
    (void)this->component.open(this->m_device, PosixUartDriver::BAUD_115K, PosixUartDriver::NO_FLOW,
                               PosixUartDriver::PARITY_EVEN, DEFAULT_ALLOCATION_SIZE);

    struct termios settings;
    this->readDeviceSettings(settings);
    (void)::close(device);
    ASSERT_EQ(settings.c_cflag & static_cast<tcflag_t>(PARODD), 0U) << "PARITY_EVEN left odd parity selected";
}

void PosixUartDriverTester ::testInvalidParity() {
    this->createPseudoTerminal();
    ASSERT_DEATH_IF_SUPPORTED(
        this->component.open(this->m_device, PosixUartDriver::BAUD_115K, PosixUartDriver::NO_FLOW,
                             static_cast<PosixUartDriver::UartParity>(PosixUartDriver::PARITY_EVEN + 1),
                             DEFAULT_ALLOCATION_SIZE),
        "Assert: .*PosixUartDriver");
}

void PosixUartDriverTester ::testSend() {
    this->createPseudoTerminal();
    this->openDevice();

    std::vector<U8> data(STest::Pick::lowerUpper(1, 256));
    for (U8& byte : data) {
        byte = static_cast<U8>(STest::Pick::any());
    }
    this->sendData(data.data(), data.size(), ByteStreamStatus::OP_OK);
    std::vector<U8> received;
    this->readFromMaster(received, data.size());
    ASSERT_EQ(received, data);
    ASSERT_EVENTS_WriteError_SIZE(0);
    this->checkByteTelemetry(data.size(), 0);
}

void PosixUartDriverTester ::testSendSizeBoundary() {
    this->createPseudoTerminal();
    this->openDevice();
    U8 data[1] = {0xA5};

    // One below the smallest valid size: refused, nothing is transmitted
    this->sendData(data, 0, ByteStreamStatus::OTHER_ERROR);
    this->checkMasterEmpty();
    this->checkByteTelemetry(0, 0);

    // Smallest valid size: transmitted
    this->sendData(data, 1, ByteStreamStatus::OP_OK);
    std::vector<U8> received;
    this->readFromMaster(received, 1);
    ASSERT_EQ(received[0], data[0]);
    this->checkByteTelemetry(1, 0);
}

void PosixUartDriverTester ::testReceive() {
    this->createPseudoTerminal();
    this->openDevice();
    this->component.start();

    const FwSizeType size = STest::Pick::lowerUpper(1, static_cast<U32>(DEFAULT_ALLOCATION_SIZE));
    this->writeAndCheckReceived(size, DEFAULT_ALLOCATION_SIZE);
    this->stopReadTask();

    // The byte used to wake the read task on stop is received as well
    this->checkByteTelemetry(0, size + 1);
    ASSERT_EVENTS_ReadError_SIZE(0);
    ASSERT_EVENTS_NoBuffers_SIZE(0);
}

void PosixUartDriverTester ::testReceiveSizeBoundary() {
    const FwSizeType ALLOCATION_SIZE = 64;
    this->createPseudoTerminal();
    this->openDevice(PosixUartDriver::BAUD_115K, PosixUartDriver::NO_FLOW, PosixUartDriver::PARITY_NONE,
                     ALLOCATION_SIZE);
    this->component.start();

    // At the limit: the data fits the allocated buffer
    this->writeAndCheckReceived(ALLOCATION_SIZE, ALLOCATION_SIZE);
    // One past the limit: no buffer is overrun and the data continues in a further buffer
    this->writeAndCheckReceived(ALLOCATION_SIZE + 1, ALLOCATION_SIZE);
    {
        Os::ScopeLock lock(this->m_lock);
        ASSERT_GE(this->m_receivedSizes.size(), 2U);
    }
    this->stopReadTask();

    // Every receive buffer was requested at the configured allocation size
    ASSERT_GE(this->fromPortHistory_allocate->size(), 3U);
    for (U32 i = 0; i < this->fromPortHistory_allocate->size(); i++) {
        ASSERT_EQ(this->fromPortHistory_allocate->at(i).size, ALLOCATION_SIZE);
    }
}

void PosixUartDriverTester ::testBufferReturn() {
    U8 data[4];
    Fw::Buffer buffer(data, sizeof(data), 0x1234);
    this->invoke_to_recvReturnIn(0, buffer);
    ASSERT_from_deallocate_SIZE(1);
    ASSERT_from_deallocate(0, buffer);
}

void PosixUartDriverTester ::testOpenNonexistentDevice() {
    const char* const device = "./posix_uart_does_not_exist";
    this->checkOpenError(device, ENOENT);
    ASSERT_EVENTS_OpenError(0, device, -1, strerror(ENOENT));
}

void PosixUartDriverTester ::testOpenNotATerminal() {
    const char* const device = "./posix_uart_not_a_terminal.tmp";
    const int fd = ::open(device, O_RDWR | O_CREAT | O_TRUNC, 0600);
    ASSERT_NE(fd, -1) << strerror(errno);
    (void)::close(fd);
    // The device opens but refuses the terminal configuration
    this->clearHistory();
    ASSERT_FALSE(this->component.open(device, PosixUartDriver::BAUD_115K, PosixUartDriver::NO_FLOW,
                                      PosixUartDriver::PARITY_NONE, DEFAULT_ALLOCATION_SIZE));
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_ConfigError_SIZE(1);
    ASSERT_EVENTS_ConfigError(0, device, PosixUartDriver_ConfigStep::GET_ATTRIBUTES, ENOTTY);
    ASSERT_from_ready_SIZE(0);
    // The driver stays closed: sends are refused
    U8 data[] = {1};
    this->sendData(data, sizeof(data), ByteStreamStatus::OTHER_ERROR);
    ASSERT_EQ(::remove(device), 0) << strerror(errno);
}

void PosixUartDriverTester ::testSendUnopened() {
    U8 data[] = {1, 2, 3};
    this->sendData(data, sizeof(data), ByteStreamStatus::OTHER_ERROR);
    ASSERT_EVENTS_SIZE(0);
    this->checkByteTelemetry(0, 0);
}

void PosixUartDriverTester ::testSendNullBuffer() {
    this->createPseudoTerminal();
    this->openDevice();
    this->sendData(nullptr, 4, ByteStreamStatus::OTHER_ERROR);
    this->checkMasterEmpty();
    this->checkByteTelemetry(0, 0);
}

void PosixUartDriverTester ::testWriteError() {
#if defined TGT_OS_TYPE_LINUX
    this->createPseudoTerminal();
    this->openDevice();
    // With the far end of the line gone, writes to the device fail
    this->closeMaster();
    U8 data[] = {1, 2, 3};
    this->clearHistory();
    this->sendData(data, sizeof(data), ByteStreamStatus::OTHER_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_WriteError_SIZE(1);
    ASSERT_EVENTS_WriteError(0, this->m_device, -1);
    this->checkByteTelemetry(0, 0);
#else
    GTEST_SKIP() << "Write failure after the pseudo-terminal master closes is only known on Linux";
#endif
}

void PosixUartDriverTester ::testReadError() {
#if defined TGT_OS_TYPE_LINUX
    this->createPseudoTerminal();
    this->openDevice();
    this->clearHistory();
    // A read error repeats until the read task is stopped: stop it on the first one
    this->m_quitOnError = true;
    this->component.start();
    this->waitForAllocateCalls(1);
    // With the far end of the line gone, reads from the device fail
    this->closeMaster();
    ASSERT_EQ(this->component.join(), Os::Task::OP_OK);

    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_ReadError_SIZE(1);
    ASSERT_EVENTS_ReadError(0, this->m_device, -1);
    this->checkSingleErrorReceive();
    this->checkByteTelemetry(0, 0);
#else
    GTEST_SKIP() << "Read failure after the pseudo-terminal master closes is only known on Linux";
#endif
}

void PosixUartDriverTester ::testStopWhileIdle() {
    this->createPseudoTerminal();
    this->openDevice();
    this->clearHistory();
    this->component.start();
    this->waitForAllocateCalls(1);
    // No data arrives: the read task notices the request when its read times out
    this->component.quitReadThread();
    ASSERT_EQ(this->component.join(), Os::Task::OP_OK);

    ASSERT_EVENTS_SIZE(0);
    this->checkSingleErrorReceive();
    this->checkByteTelemetry(0, 0);
}

void PosixUartDriverTester ::testNoBuffers() {
    this->createPseudoTerminal();
    this->openDevice();
    this->clearHistory();
    this->m_failAllocation = true;
    this->component.start();
    this->waitForRecvCalls(1);
    this->component.quitReadThread();
    ASSERT_EQ(this->component.join(), Os::Task::OP_OK);

    ASSERT_GE(this->eventHistory_NoBuffers->size(), 1U);
    ASSERT_EVENTS_NoBuffers(0, this->m_device);
    ASSERT_EVENTS_SIZE(this->eventHistory_NoBuffers->size());
    // The empty buffer is passed on with an error status
    ASSERT_GE(this->fromPortHistory_recv->size(), 1U);
    for (U32 i = 0; i < this->fromPortHistory_recv->size(); i++) {
        ASSERT_EQ(this->fromPortHistory_recv->at(i).status, ByteStreamStatus::OTHER_ERROR);
        ASSERT_EQ(this->fromPortHistory_recv->at(i).buffer.getData(), nullptr);
    }
    this->checkByteTelemetry(0, 0);
}

// ----------------------------------------------------------------------
// Handler overrides for typed from ports
// ----------------------------------------------------------------------

Fw::Buffer PosixUartDriverTester ::from_allocate_handler(FwIndexType portNum, FwSizeType size) {
    this->pushFromPortEntry_allocate(size);
    this->m_allocateCalls++;
    if (this->m_failAllocation) {
        return Fw::Buffer();
    }
    return Fw::Buffer(new U8[size], size);
}

void PosixUartDriverTester ::from_recv_handler(FwIndexType portNum,
                                               Fw::Buffer& buffer,
                                               const Drv::ByteStreamStatus& status) {
    this->pushFromPortEntry_recv(buffer, status);
    if (status == ByteStreamStatus::OP_OK) {
        Os::ScopeLock lock(this->m_lock);
        this->m_receivedSizes.push_back(buffer.getSize());
        this->m_receivedData.insert(this->m_receivedData.end(), buffer.getData(), buffer.getData() + buffer.getSize());
    } else if (this->m_quitOnError) {
        this->component.quitReadThread();
    }
    delete[] buffer.getData();
    this->m_recvCalls++;
}

// ----------------------------------------------------------------------
// Helper functions
// ----------------------------------------------------------------------

void PosixUartDriverTester ::createPseudoTerminal() {
    this->m_master = ::posix_openpt(O_RDWR | O_NOCTTY);
    ASSERT_NE(this->m_master, -1) << strerror(errno);
    ASSERT_EQ(::grantpt(this->m_master), 0) << strerror(errno);
    ASSERT_EQ(::unlockpt(this->m_master), 0) << strerror(errno);
    const char* const name = ::ptsname(this->m_master);
    ASSERT_NE(name, nullptr) << strerror(errno);
    // Event arguments hold at most 39 characters of the device path
    ASSERT_LT(strlen(name), 40U);
    (void)snprintf(this->m_device, sizeof(this->m_device), "%s", name);
}

void PosixUartDriverTester ::closeMaster() {
    if (this->m_master != -1) {
        (void)::close(this->m_master);
        this->m_master = -1;
    }
}

void PosixUartDriverTester ::openDevice(PosixUartDriver::UartBaudRate baud,
                                        PosixUartDriver::UartFlowControl flowControl,
                                        PosixUartDriver::UartParity parity,
                                        FwSizeType allocationSize) {
    this->clearHistory();
    ASSERT_TRUE(this->component.open(this->m_device, baud, flowControl, parity, allocationSize));
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PortOpened_SIZE(1);
    ASSERT_EVENTS_PortOpened(0, this->m_device);
    ASSERT_from_ready_SIZE(1);
}

void PosixUartDriverTester ::readDeviceSettings(struct termios& settings) {
    // Both sides of a pseudo-terminal share one set of terminal settings
    ASSERT_EQ(::tcgetattr(this->m_master, &settings), 0) << strerror(errno);
}

void PosixUartDriverTester ::presetDeviceFlags(int device, tcflag_t flags) {
    struct termios settings;
    ASSERT_EQ(::tcgetattr(device, &settings), 0) << strerror(errno);
    settings.c_cflag |= flags;
    ASSERT_EQ(::tcsetattr(device, TCSANOW, &settings), 0) << strerror(errno);
    this->readDeviceSettings(settings);
    ASSERT_EQ(settings.c_cflag & flags, flags) << "The pseudo-terminal did not keep the preset flags";
}

void PosixUartDriverTester ::checkOpenError(const char* device, int expectedErrno) {
    this->clearHistory();
    ASSERT_FALSE(this->component.open(device, PosixUartDriver::BAUD_115K, PosixUartDriver::NO_FLOW,
                                      PosixUartDriver::PARITY_NONE, DEFAULT_ALLOCATION_SIZE));
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_OpenError_SIZE(1);
    ASSERT_STREQ(this->eventHistory_OpenError->at(0).device.toChar(), device);
    ASSERT_STREQ(this->eventHistory_OpenError->at(0).name.toChar(), strerror(expectedErrno));
    ASSERT_from_ready_SIZE(0);
    // The driver stays closed: sends are refused
    U8 data[] = {1};
    this->sendData(data, sizeof(data), ByteStreamStatus::OTHER_ERROR);
}

void PosixUartDriverTester ::sendData(U8* data, FwSizeType size, Drv::ByteStreamStatus expectedStatus) {
    Fw::Buffer buffer(data, size);
    ASSERT_EQ(this->invoke_to_send(0, buffer), expectedStatus);
}

void PosixUartDriverTester ::readFromMaster(std::vector<U8>& data, FwSizeType size) {
    data.assign(size, 0);
    FwSizeType total = 0;
    while (total < size) {
        struct pollfd descriptor = {this->m_master, POLLIN, 0};
        ASSERT_EQ(::poll(&descriptor, 1, 10000), 1) << "Timed out after " << total << " of " << size << " bytes";
        const ssize_t count = ::read(this->m_master, data.data() + total, size - total);
        ASSERT_GT(count, 0) << strerror(errno);
        total += static_cast<FwSizeType>(count);
    }
}

void PosixUartDriverTester ::checkMasterEmpty() {
    struct pollfd descriptor = {this->m_master, POLLIN, 0};
    ASSERT_EQ(::poll(&descriptor, 1, 0), 0) << "Unexpected data on the serial line";
}

void PosixUartDriverTester ::writeToMaster(const std::vector<U8>& data) {
    ASSERT_EQ(::write(this->m_master, data.data(), data.size()), static_cast<ssize_t>(data.size())) << strerror(errno);
}

void PosixUartDriverTester ::writeAndCheckReceived(FwSizeType size, FwSizeType allocationSize) {
    std::vector<U8> data(size);
    for (U8& byte : data) {
        byte = static_cast<U8>(STest::Pick::any());
    }
    {
        Os::ScopeLock lock(this->m_lock);
        this->m_receivedData.clear();
        this->m_receivedSizes.clear();
    }
    this->writeToMaster(data);
    // Wait for the read task to deliver all of the data
    bool complete = false;
    for (U32 wait = 0; (wait < 1000) && (not complete); wait++) {
        (void)Os::Task::delay(Fw::TimeInterval(0, 10000));
        Os::ScopeLock lock(this->m_lock);
        complete = this->m_receivedData.size() >= size;
    }
    Os::ScopeLock lock(this->m_lock);
    ASSERT_TRUE(complete) << "Timed out waiting for " << size << " bytes";
    ASSERT_EQ(this->m_receivedData, data);
    for (const FwSizeType receivedSize : this->m_receivedSizes) {
        ASSERT_GE(receivedSize, 1U);
        ASSERT_LE(receivedSize, allocationSize);
    }
}

void PosixUartDriverTester ::waitForAllocateCalls(U32 count) {
    for (U32 wait = 0; (wait < 1000) && (this->m_allocateCalls < count); wait++) {
        (void)Os::Task::delay(Fw::TimeInterval(0, 10000));
    }
    ASSERT_GE(this->m_allocateCalls, count) << "Timed out waiting for the read task";
}

void PosixUartDriverTester ::checkSingleErrorReceive() {
    ASSERT_from_allocate_SIZE(1);
    const FwSizeType expectedSize = DEFAULT_ALLOCATION_SIZE;
    ASSERT_from_allocate(0, expectedSize);
    ASSERT_from_recv_SIZE(1);
    ASSERT_EQ(this->fromPortHistory_recv->at(0).status, ByteStreamStatus::OTHER_ERROR);
    ASSERT_NE(this->fromPortHistory_recv->at(0).buffer.getData(), nullptr);
    ASSERT_EQ(this->fromPortHistory_recv->at(0).buffer.getSize(), 0U);
}

void PosixUartDriverTester ::waitForRecvCalls(U32 count) {
    for (U32 wait = 0; (wait < 1000) && (this->m_recvCalls < count); wait++) {
        (void)Os::Task::delay(Fw::TimeInterval(0, 10000));
    }
    ASSERT_GE(this->m_recvCalls, count) << "Timed out waiting for the read task";
}

void PosixUartDriverTester ::stopReadTask() {
    this->component.quitReadThread();
    // The read task blocks in read for up to 1 second: a byte on the line wakes it at once
    this->writeToMaster({0});
    ASSERT_EQ(this->component.join(), Os::Task::OP_OK);
}

void PosixUartDriverTester ::checkByteTelemetry(FwSizeType expectedSent, FwSizeType expectedReceived) {
    this->clearTlm();
    this->invoke_to_run(0, 0);
    ASSERT_TLM_SIZE(2);
    ASSERT_TLM_BytesSent_SIZE(1);
    ASSERT_TLM_BytesSent(0, expectedSent);
    ASSERT_TLM_BytesRecv_SIZE(1);
    ASSERT_TLM_BytesRecv(0, expectedReceived);
}

}  // namespace Drv
