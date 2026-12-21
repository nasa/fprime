module Svc {
    @ Accumulates data into frames
    passive component FrameAccumulator {

        # ----------------------------------------------------------------------
        # FrameAccumulator interface
        # ----------------------------------------------------------------------
        import Svc.FrameAccumulator

        @ Port for deallocating buffers holding extracted frames
        output port bufferDeallocate: Fw.BufferSend

        @ Port for allocating buffer to hold extracted frame
        output port bufferAllocate: Fw.BufferGet

        @ An error occurred while deserializing a packet
        event NoBufferAvailable \
            severity warning high \
            format "Could not allocate a valid buffer to fit the detected frame"

        @ A frame was detected whose size exceeds the internal accumulation buffer
        @ capacity. No choice but to drop the frame.
        event FrameDetectionSizeError(size_out: FwSizeType) \
            severity warning high \
            format "Reported size_out={} exceeds accumulation buffer capacity"

        @ A frame was detected but dropped because there was no buffer to hold it
        event FrameDetectionValidFrameDropped \
            severity warning high \
            format "A valid frame was detected but dropped"

        @ Data waiting for the rest of a frame was discarded because no further data
        @ arrived within PARTIAL_FRAME_TIMEOUT
        event PartialFrameDiscarded(
            pendingSize: FwSizeType @< Bytes that were waiting in the accumulation buffer
        ) \
            severity warning high \
            format "Incomplete frame discarded after the partial frame timeout; {} bytes were waiting"

        @ Whether data waiting for the rest of a frame is discarded when no further data
        @ arrives within PARTIAL_FRAME_TIMEOUT
        param PARTIAL_FRAME_TIMEOUT_ENABLE: Fw.Enabled default Fw.Enabled.DISABLED

        @ Time without new data, in seconds, after which data waiting for the rest of a
        @ frame is discarded. Used when PARTIAL_FRAME_TIMEOUT_ENABLE is ENABLED.
        param PARTIAL_FRAME_TIMEOUT: U32 default 5

        ###############################################################################
        # Standard AC Ports for Events, Commands and Parameters
        ###############################################################################
        @ Port for requesting the current time
        time get port timeCaller

        @ Ports for logging events
        import Fw.Event

        @ Ports for the commands that set and save the parameters
        import Fw.Command

        @ Port to return the value of a parameter
        param get port prmGetOut

        @ Port to set the value of a parameter
        param set port prmSetOut

    }
}
