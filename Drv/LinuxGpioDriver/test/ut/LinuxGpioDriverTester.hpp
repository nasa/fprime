// ======================================================================
// \title  LinuxGpioDriverTester.hpp
// \brief  hpp file for LinuxGpioDriver component test harness implementation class
// ======================================================================

#ifndef Drv_LinuxGpioDriverTester_HPP
#define Drv_LinuxGpioDriverTester_HPP

#include "Drv/LinuxGpioDriver/LinuxGpioDriver.hpp"
#include "Drv/LinuxGpioDriver/LinuxGpioDriverGTestBase.hpp"

namespace Drv {

class LinuxGpioDriverTester final : public LinuxGpioDriverGTestBase {
  public:
    // ----------------------------------------------------------------------
    // Constants
    // ----------------------------------------------------------------------

    // Maximum size of histories storing events, telemetry, and port outputs
    static const FwSizeType MAX_HISTORY_SIZE = 10;

    // Instance ID supplied to the component instance under test
    static const FwEnumStoreType TEST_INSTANCE_ID = 0;

  public:
    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

    //! Construct object LinuxGpioDriverTester
    LinuxGpioDriverTester();

    //! Destroy object LinuxGpioDriverTester
    ~LinuxGpioDriverTester();

  public:
    // ----------------------------------------------------------------------
    // Tests
    // ----------------------------------------------------------------------

    //! A valid configuration passes argument checks: open proceeds to the chip and reports it missing
    void testConfigurationAccepted(LinuxGpioDriver::GpioConfiguration configuration);

    //! A configuration outside of the valid range is rejected before the chip is opened
    void testConfigurationRejected(I32 configuration);

    //! Open of a chip that does not exist fails with an event
    void testOpenMissingChip();

    //! Open of a file that is not a GPIO chip fails with an event
    void testOpenNotAChip();

    //! Open without a device path is rejected
    void testOpenNullDevice();

    //! Read before a pin is opened is rejected and leaves the state untouched
    void testReadUnopened();

    //! Write before a pin is opened is rejected
    void testWriteUnopened();

    //! The interrupt thread is not started before a pin is opened for interrupts
    void testStartUnopened();

    //! Stubbed driver: open reports that GPIO is not supported
    void testStubOpen();

    //! Stubbed driver: read and write report an error
    void testStubReadWrite();

  private:
    // ----------------------------------------------------------------------
    // Helper functions
    // ----------------------------------------------------------------------

    //! Connect ports
    void connectPorts();

    //! Initialize components
    void initComponents();

    //! Check that open failed with a single OpenChipError event and left the driver unopened
    void checkOpenChipError(const char* device, Os::File::Status expectedStatus);

    //! Check that the driver has no pin open: read, write and start are rejected
    void checkUnopened();

  private:
    // ----------------------------------------------------------------------
    // Member variables
    // ----------------------------------------------------------------------

    //! The component under test
    LinuxGpioDriver component;
};

}  // namespace Drv

#endif
