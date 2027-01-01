module Drv {

  passive component PosixUartDriver {

    # ----------------------------------------------------------------------
    # General ports
    # ----------------------------------------------------------------------

    import ByteStreamDriver

    @ Allocation port used for allocating memory in the receive task
    output port allocate: Fw.BufferGet

    @ Deallocation of allocated buffers
    output port deallocate: Fw.BufferSend

    @ The rate group input for sending telemetry
    sync input port run: Svc.Sched

    # ----------------------------------------------------------------------
    # Special ports
    # ----------------------------------------------------------------------

    event port Log

    telemetry port Tlm

    text event port LogText

    time get port Time

    # ----------------------------------------------------------------------
    # Types
    # ----------------------------------------------------------------------

    @ Step of the device configuration performed by open
    enum ConfigStep {
      GET_ATTRIBUTES @< Reading the terminal attributes of the opened device
      SET_READ_TIMEOUT @< Writing the read timeout
      GET_FLOW_CONTROL @< Reading the terminal attributes before enabling hardware flow control
      SET_FLOW_CONTROL @< Writing hardware flow control, or the platform has no hardware flow control flags
      GET_LINE_SETTINGS @< Reading the terminal attributes before setting data bits, parity and baud rate
      SET_INPUT_BAUD @< Setting the input baud rate
      SET_OUTPUT_BAUD @< Setting the output baud rate
      SET_LINE_SETTINGS @< Writing data bits, parity and baud rate
    }

    # ----------------------------------------------------------------------
    # Events
    # ----------------------------------------------------------------------

    include "Events.fppi"

    # ----------------------------------------------------------------------
    # Telemetry
    # ----------------------------------------------------------------------

    include "Telemetry.fppi"

  }

}
