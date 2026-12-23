// ======================================================================
// \title  PosixUartDriverTester.hpp
// \brief  hpp file for PosixUartDriver component test harness implementation class
// ======================================================================

#ifndef Drv_PosixUartDriverTester_HPP
#define Drv_PosixUartDriverTester_HPP

#include "Drv/PosixUartDriver/PosixUartDriver.hpp"
#include "Drv/PosixUartDriver/PosixUartDriverGTestBase.hpp"
#include "Os/Mutex.hpp"

#include <termios.h>
#include <atomic>
#include <vector>

namespace Drv {

//! Tests run against a pseudo-terminal pair: the component opens the slave side as its UART
//! device and the tester plays the remote end of the serial line on the master side.
class PosixUartDriverTester final : public PosixUartDriverGTestBase {
  public:
    // ----------------------------------------------------------------------
    // Constants
    // ----------------------------------------------------------------------

    // Maximum size of histories storing events, telemetry, and port outputs
    static const FwSizeType MAX_HISTORY_SIZE = 100;

    // Instance ID supplied to the component instance under test
    static const FwEnumStoreType TEST_INSTANCE_ID = 0;

    // Receive allocation size used unless a test states otherwise
    static const FwSizeType DEFAULT_ALLOCATION_SIZE = 256;

  public:
    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

    //! Construct object PosixUartDriverTester
    PosixUartDriverTester();

    //! Destroy object PosixUartDriverTester
    ~PosixUartDriverTester();

  public:
    // ----------------------------------------------------------------------
    // Tests
    // ----------------------------------------------------------------------

    //! Open applies the baud rate, no flow control, raw mode and the read timeout
    void testOpenConfiguresDevice();

    //! Open with hardware flow control enables RTS/CTS
    void testHardwareFlowControl();

    //! Open applies the requested baud rate
    void testBaudRate(PosixUartDriver::UartBaudRate baud, speed_t expectedSpeed);

    //! Open rejects a baud rate outside of the supported set
    void testInvalidBaudRate(I32 baud);

    //! Open with a valid parity setting
    void testParity(PosixUartDriver::UartParity parity  //!< The parity setting
    );

    //! Open rejects a parity outside of the supported set
    void testInvalidParity();

    //! Open without flow control turns off hardware flow control left enabled on the device
    void testOpenClearsStaleFlowControl();

    //! Open with even parity turns off odd parity left selected on the device
    void testOpenClearsStaleOddParity();

    //! Sent data arrives on the serial line and is counted in telemetry
    void testSend();

    //! A 1 byte buffer is sent, a 0 byte buffer is refused
    void testSendSizeBoundary();

    //! Data on the serial line is received by the read task and is counted in telemetry
    void testReceive();

    //! Data at and one byte past the allocation size is received without overrunning the buffer
    void testReceiveSizeBoundary();

    //! Buffers returned on recvReturnIn are deallocated
    void testBufferReturn();

    //! Open of a device that does not exist fails with an event
    void testOpenNonexistentDevice();

    //! Open of a file that is not a terminal fails with an event
    void testOpenNotATerminal();

    //! Send before open is refused
    void testSendUnopened();

    //! Send of a buffer without data is refused
    void testSendNullBuffer();

    //! A failed write is reported with an event
    void testWriteError();

    //! A failed read in the read task is reported with an event and an error status
    void testReadError();

    //! Stopping the read task while no data arrives hands the unused buffer back with an error status
    void testStopWhileIdle();

    //! A failed allocation in the read task is reported with an event and an error status
    void testNoBuffers();

  private:
    // ----------------------------------------------------------------------
    // Handler overrides for typed from ports
    // ----------------------------------------------------------------------

    //! Handler for from_allocate
    Fw::Buffer from_allocate_handler(FwIndexType portNum, FwSizeType size) override;

    //! Handler for from_recv
    void from_recv_handler(FwIndexType portNum, Fw::Buffer& buffer, const Drv::ByteStreamStatus& status) override;

  private:
    // ----------------------------------------------------------------------
    // Helper functions
    // ----------------------------------------------------------------------

    //! Connect ports
    void connectPorts();

    //! Initialize components
    void initComponents();

    //! Create the pseudo-terminal pair and record the slave device path
    void createPseudoTerminal();

    //! Close the master side of the pseudo-terminal
    void closeMaster();

    //! Open the component on the pseudo-terminal and check the resulting event and ready call
    void openDevice(PosixUartDriver::UartBaudRate baud = PosixUartDriver::BAUD_115K,
                    PosixUartDriver::UartFlowControl flowControl = PosixUartDriver::NO_FLOW,
                    PosixUartDriver::UartParity parity = PosixUartDriver::PARITY_NONE,
                    FwSizeType allocationSize = DEFAULT_ALLOCATION_SIZE);

    //! Read the terminal settings applied to the pseudo-terminal
    void readDeviceSettings(struct termios& settings);

    //! Set control flags on the device, as an earlier user of the port would leave them
    void presetDeviceFlags(int device,     //!< An open file descriptor of the device
                           tcflag_t flags  //!< The c_cflag bits to set
    );

    //! Check that open failed with a single OpenError event carrying the expected error string
    void checkOpenError(const char* device, int expectedErrno);

    //! Send data through the component and check status
    void sendData(U8* data, FwSizeType size, Drv::ByteStreamStatus expectedStatus);

    //! Read exactly size bytes from the master side, failing on timeout
    void readFromMaster(std::vector<U8>& data, FwSizeType size);

    //! Check that no data is pending on the master side
    void checkMasterEmpty();

    //! Write data to the master side
    void writeToMaster(const std::vector<U8>& data);

    //! Write random data to the master side and check that the read task delivers exactly that data
    void writeAndCheckReceived(FwSizeType size, FwSizeType allocationSize);

    //! Wait until the read task has requested at least count buffers
    void waitForAllocateCalls(U32 count);

    //! Check that the recv port was called once with an error status and an empty, allocated buffer
    void checkSingleErrorReceive();

    //! Wait until the read task has called the recv port at least count times
    void waitForRecvCalls(U32 count);

    //! Stop the read task and wait for it to exit
    void stopReadTask();

    //! Run the component and check the byte count telemetry
    void checkByteTelemetry(FwSizeType expectedSent, FwSizeType expectedReceived);

  private:
    // ----------------------------------------------------------------------
    // Member variables
    // ----------------------------------------------------------------------

    //! Slave device path, retained by the component for the life of the test
    char m_device[64];

    //! Master side of the pseudo-terminal
    int m_master;

    //! The component under test
    PosixUartDriver component;

    //! Protects the data shared with the read task
    Os::Mutex m_lock;

    //! Bytes received with OP_OK status, protected by m_lock
    std::vector<U8> m_receivedData;

    //! Size of each buffer received with OP_OK status, protected by m_lock
    std::vector<FwSizeType> m_receivedSizes;

    //! Number of recv port calls
    std::atomic<U32> m_recvCalls;

    //! Number of allocate port calls
    std::atomic<U32> m_allocateCalls;

    //! When set, the read task is told to quit on the first recv port call with an error status
    std::atomic<bool> m_quitOnError;

    //! When set, allocation requests return an empty buffer
    std::atomic<bool> m_failAllocation;
};

}  // namespace Drv

#endif
