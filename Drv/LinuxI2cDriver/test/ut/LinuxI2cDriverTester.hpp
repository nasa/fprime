// ======================================================================
// \title  LinuxI2cDriver/test/ut/Tester.hpp
// \author tcanham
// \brief  hpp file for LinuxI2cDriver test harness implementation class
//
// \copyright
// Copyright 2009-2015, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================

#ifndef TESTER_HPP
#define TESTER_HPP

#include "Drv/LinuxI2cDriver/LinuxI2cDriver.hpp"
#include "LinuxI2cDriverGTestBase.hpp"

namespace Drv {

class LinuxI2cDriverTester : public LinuxI2cDriverGTestBase {
  public:
    // ----------------------------------------------------------------------
    // Constants
    // ----------------------------------------------------------------------

    // Maximum size of histories storing events, telemetry, and port outputs
    static const FwSizeType MAX_HISTORY_SIZE = 10;

    // Instance ID supplied to the component instance under test
    static const FwEnumStoreType TEST_INSTANCE_ID = 0;

    // Largest address, write size and read size that a combined write/read transaction carries
    static const U32 MAX_WRITE_READ_FIELD = 0xFFFF;

    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

  public:
    //! Construct object LinuxI2cDriverTester
    //!
    LinuxI2cDriverTester();

    //! Destroy object LinuxI2cDriverTester
    //!
    ~LinuxI2cDriverTester();

  public:
    // ----------------------------------------------------------------------
    // Tests
    // ----------------------------------------------------------------------

    //! To do
    //!
    void sendData(U32 addr, U8* data, Fw::Buffer::SizeType size);

    void open(const char* device);

    //! Transactions before a device is opened report an open error
    void testUnopened();

    //! Open of a device that does not exist fails and transactions report an open error
    void testOpenMissingDevice();

    //! Open without a device path is rejected
    void testOpenNullDevice();

    //! Transactions on a file that is not an I2C device report address and transfer errors
    void testNotAnI2cDevice();

    //! Combined write/read address at the limit is passed to the device, one past the limit is rejected
    void testWriteReadAddressBoundary();

    //! Combined write/read write size at the limit is passed to the device, one past the limit is rejected
    void testWriteReadWriteSizeBoundary();

    //! Combined write/read read size at the limit is passed to the device, one past the limit is rejected
    void testWriteReadReadSizeBoundary();

    //! Combined write/read without write data or without read data is rejected
    void testWriteReadNullBuffers();

    //! Stubbed driver: open and all transactions succeed without touching the buffers
    void testStub();

  private:
    // ----------------------------------------------------------------------
    // Helper methods
    // ----------------------------------------------------------------------

    //! Connect ports
    //!
    void connectPorts();

    //! Initialize components
    //!
    void initComponents();

    //! Create an empty regular file and open it as the I2C device
    void openRegularFile();

    //! Remove the regular file
    void removeRegularFile();

    //! Check that write, read and combined write/read all return the expected status and leave the data untouched
    void checkAllTransactions(I2cStatus expectedStatus);

    //! Run a combined write/read transaction on the regular file with the given address and sizes
    I2cStatus writeReadOnRegularFile(U32 addr, FwSizeType writeSize, FwSizeType readSize);

  private:
    // ----------------------------------------------------------------------
    // Variables
    // ----------------------------------------------------------------------

    //! The component under test
    //!
    LinuxI2cDriver component;
};

}  // end namespace Drv

#endif
