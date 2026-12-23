// ======================================================================
// \title  PosixUartDriverTestMain.cpp
// \brief  cpp file for PosixUartDriver component test main function
// ======================================================================

#include "Fw/Test/UnitTest.hpp"
#include "PosixUartDriverTester.hpp"
#include "STest/Random/Random.hpp"

#include <termios.h>

TEST(Nominal, OpenConfiguresDevice) {
    REQUIREMENT("POSIX-UART-COMP-002");
    REQUIREMENT("POSIX-UART-COMP-003");
    Drv::PosixUartDriverTester tester;
    tester.testOpenConfiguresDevice();
}

TEST(Nominal, HardwareFlowControl) {
    REQUIREMENT("POSIX-UART-COMP-003");
    Drv::PosixUartDriverTester tester;
    tester.testHardwareFlowControl();
}

TEST(Nominal, BaudRates) {
    REQUIREMENT("POSIX-UART-COMP-002");
    COMMENT("Each baud rate between the lowest and the highest is applied to the device");
    const struct {
        Drv::PosixUartDriver::UartBaudRate baud;
        speed_t speed;
    } rates[] = {
        {Drv::PosixUartDriver::BAUD_19200, B19200},   {Drv::PosixUartDriver::BAUD_38400, B38400},
        {Drv::PosixUartDriver::BAUD_57600, B57600},   {Drv::PosixUartDriver::BAUD_115K, B115200},
        {Drv::PosixUartDriver::BAUD_230K, B230400},
#ifdef B460800
        {Drv::PosixUartDriver::BAUD_460K, B460800},
#endif
#ifdef B921600
        {Drv::PosixUartDriver::BAUD_921K, B921600},
#endif
#ifdef B1000000
        {Drv::PosixUartDriver::BAUD_1000K, B1000000},
#endif
#ifdef B1152000
        {Drv::PosixUartDriver::BAUD_1152K, B1152000},
#endif
#ifdef B1500000
        {Drv::PosixUartDriver::BAUD_1500K, B1500000},
#endif
#ifdef B2000000
        {Drv::PosixUartDriver::BAUD_2000K, B2000000},
#endif
#ifdef B2500000
        {Drv::PosixUartDriver::BAUD_2500K, B2500000},
#endif
#ifdef B3000000
        {Drv::PosixUartDriver::BAUD_3000K, B3000000},
#endif
#ifdef B3500000
        {Drv::PosixUartDriver::BAUD_3500K, B3500000},
#endif
    };
    for (const auto& rate : rates) {
        Drv::PosixUartDriverTester tester;
        tester.testBaudRate(rate.baud, rate.speed);
    }
}

TEST(Nominal, Send) {
    REQUIREMENT("POSIX-UART-COMP-001");
    REQUIREMENT("POSIX-UART-COMP-006");
    Drv::PosixUartDriverTester tester;
    tester.testSend();
}

TEST(Nominal, Receive) {
    REQUIREMENT("POSIX-UART-COMP-001");
    REQUIREMENT("POSIX-UART-COMP-005");
    REQUIREMENT("POSIX-UART-COMP-006");
    REQUIREMENT("POSIX-UART-COMP-008");
    Drv::PosixUartDriverTester tester;
    tester.testReceive();
}

TEST(Nominal, BufferReturn) {
    REQUIREMENT("POSIX-UART-COMP-008");
    Drv::PosixUartDriverTester tester;
    tester.testBufferReturn();
}

TEST(Boundary, BaudRateLowest) {
    REQUIREMENT("POSIX-UART-COMP-002");
    COMMENT("Baud rate at the lower limit (9600) and one below it");
    {
        Drv::PosixUartDriverTester tester;
        tester.testBaudRate(Drv::PosixUartDriver::BAUD_9600, B9600);
    }
    {
        Drv::PosixUartDriverTester tester;
        tester.testInvalidBaudRate(Drv::PosixUartDriver::BAUD_9600 - 1);
    }
}

TEST(Boundary, BaudRateHighest) {
    REQUIREMENT("POSIX-UART-COMP-002");
    COMMENT("Baud rate at the upper limit of the platform and one past it");
#ifdef B4000000
    const Drv::PosixUartDriver::UartBaudRate highest = Drv::PosixUartDriver::BAUD_4000K;
    const speed_t highestSpeed = B4000000;
#else
    const Drv::PosixUartDriver::UartBaudRate highest = Drv::PosixUartDriver::BAUD_230K;
    const speed_t highestSpeed = B230400;
#endif
    {
        Drv::PosixUartDriverTester tester;
        tester.testBaudRate(highest, highestSpeed);
    }
    {
        Drv::PosixUartDriverTester tester;
        tester.testInvalidBaudRate(highest + 1);
    }
}

TEST(Boundary, Parity) {
    REQUIREMENT("POSIX-UART-COMP-004");
    COMMENT("Parity at the first (PARITY_NONE) and last (PARITY_EVEN) valid settings, PARITY_ODD between them,");
    COMMENT("and one past the last valid setting");
    const Drv::PosixUartDriver::UartParity valid[] = {
        Drv::PosixUartDriver::PARITY_NONE, Drv::PosixUartDriver::PARITY_ODD, Drv::PosixUartDriver::PARITY_EVEN};
    for (const Drv::PosixUartDriver::UartParity parity : valid) {
        Drv::PosixUartDriverTester tester;
        tester.testParity(parity);
    }
    Drv::PosixUartDriverTester tester;
    tester.testInvalidParity();
}

TEST(Boundary, SendSize) {
    REQUIREMENT("POSIX-UART-COMP-001");
    REQUIREMENT("POSIX-UART-COMP-006");
    COMMENT("Send buffer at the smallest valid size (1 byte) and one below it (0 bytes)");
    Drv::PosixUartDriverTester tester;
    tester.testSendSizeBoundary();
}

TEST(Boundary, ReceiveSize) {
    REQUIREMENT("POSIX-UART-COMP-005");
    REQUIREMENT("POSIX-UART-COMP-008");
    COMMENT("Received data at the allocation size and one byte past the allocation size");
    Drv::PosixUartDriverTester tester;
    tester.testReceiveSizeBoundary();
}

TEST(OffNominal, OpenClearsStaleFlowControl) {
    REQUIREMENT("POSIX-UART-COMP-003");
    COMMENT("NO_FLOW is applied to a device left with hardware flow control enabled");
    Drv::PosixUartDriverTester tester;
    tester.testOpenClearsStaleFlowControl();
}

TEST(OffNominal, OpenClearsStaleOddParity) {
    REQUIREMENT("POSIX-UART-COMP-004");
    COMMENT("PARITY_EVEN is applied to a device left with odd parity selected");
    Drv::PosixUartDriverTester tester;
    tester.testOpenClearsStaleOddParity();
}

TEST(OffNominal, OpenNonexistentDevice) {
    REQUIREMENT("POSIX-UART-COMP-007");
    Drv::PosixUartDriverTester tester;
    tester.testOpenNonexistentDevice();
}

TEST(OffNominal, OpenNotATerminal) {
    REQUIREMENT("POSIX-UART-COMP-007");
    Drv::PosixUartDriverTester tester;
    tester.testOpenNotATerminal();
}

TEST(OffNominal, SendUnopened) {
    REQUIREMENT("POSIX-UART-COMP-001");
    Drv::PosixUartDriverTester tester;
    tester.testSendUnopened();
}

TEST(OffNominal, SendNullBuffer) {
    REQUIREMENT("POSIX-UART-COMP-001");
    Drv::PosixUartDriverTester tester;
    tester.testSendNullBuffer();
}

TEST(OffNominal, WriteError) {
    REQUIREMENT("POSIX-UART-COMP-007");
    Drv::PosixUartDriverTester tester;
    tester.testWriteError();
}

TEST(OffNominal, ReadError) {
    REQUIREMENT("POSIX-UART-COMP-007");
    REQUIREMENT("POSIX-UART-COMP-008");
    Drv::PosixUartDriverTester tester;
    tester.testReadError();
}

TEST(OffNominal, StopWhileIdle) {
    REQUIREMENT("POSIX-UART-COMP-005");
    REQUIREMENT("POSIX-UART-COMP-008");
    Drv::PosixUartDriverTester tester;
    tester.testStopWhileIdle();
}

TEST(OffNominal, NoBuffers) {
    REQUIREMENT("POSIX-UART-COMP-007");
    REQUIREMENT("POSIX-UART-COMP-008");
    Drv::PosixUartDriverTester tester;
    tester.testNoBuffers();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    STest::Random::seed();
    return RUN_ALL_TESTS();
}
