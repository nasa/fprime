// ======================================================================
// \title  LinuxSpiDriver/test/ut/Tester.hpp
// \author tcanham
// \brief  hpp file for LinuxSpiDriver test harness implementation class
//
// \copyright
// Copyright 2009-2015, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================

#ifndef TESTER_HPP
#define TESTER_HPP

#include "Drv/LinuxSpiDriver/LinuxSpiDriverComponentImpl.hpp"
#include "LinuxSpiDriverGTestBase.hpp"

namespace Drv {

class LinuxSpiDriverTester : public LinuxSpiDriverGTestBase {
  public:
    // ----------------------------------------------------------------------
    // Constants
    // ----------------------------------------------------------------------

    // Maximum size of histories storing events, telemetry, and port outputs
    static const FwSizeType MAX_HISTORY_SIZE = 10;

    // Instance ID supplied to the component instance under test
    static const FwEnumStoreType TEST_INSTANCE_ID = 0;

    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

  public:
    //! Construct object LinuxSpiDriverTester
    //!
    LinuxSpiDriverTester();

    //! Destroy object LinuxSpiDriverTester
    //!
    ~LinuxSpiDriverTester();

  public:
    // ----------------------------------------------------------------------
    // Tests
    // ----------------------------------------------------------------------

    //! To do
    //!
    void sendBuffer(U8* buffer, FwSizeType size);

    //! Transfers before a device is opened report an open error
    void testUnopened();

    //! Open of a device that does not exist fails with an event
    void testOpenMissingDevice();

    //! Device number at the lower limit (0) is accepted, one below it is rejected
    void testDeviceBoundary();

    //! Chip select at the lower limit (0) is accepted, one below it is rejected
    void testSelectBoundary();

    //! A read buffer of the size of the write buffer is accepted, one byte more or less is rejected
    void testTransferSizeBoundary();

    //! Transfers without write data or without read data are rejected
    void testInvalidBuffers();

    //! Stubbed driver: open fails and transfers succeed without touching the buffers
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

    //! Check that open of a device that does not exist fails with a single SPI_OpenError event
    void checkOpenError(FwIndexType device, FwIndexType select);

    //! Transfer with buffers of the given sizes and return the status
    SpiStatus transfer(FwSizeType writeSize, FwSizeType readSize);

    //! Check that the driver has no device open: a transfer reports an open error and leaves the data untouched
    void checkUnopened();

#if FW_ENABLE_TEXT_LOGGING
    void textLogIn(FwEventIdType id,                //!< The event ID
                   const Fw::Time& timeTag,         //!< The time
                   const Fw::LogSeverity severity,  //!< The severity
                   const Fw::TextLogString& text    //!< The event string
                   ) override;
#endif

  private:
    // ----------------------------------------------------------------------
    // Variables
    // ----------------------------------------------------------------------

    //! The component under test
    //!
    LinuxSpiDriverComponentImpl component;
};

}  // end namespace Drv

#endif
