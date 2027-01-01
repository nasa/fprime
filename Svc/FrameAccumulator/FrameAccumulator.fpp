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

        @ A frame was found but its checksum failed. The frame is discarded.
        event FrameChecksumError(
            count: U32 @< Number of frames discarded for checksum failure since startup
            frameSize: FwSizeType @< Size in bytes of the frame that failed
        ) \
            severity warning high \
            format "Frame checksum failed: {} frames discarded, last frame size {} bytes" \
            throttle FrameAccumulatorCfg.ChecksumErrorThrottle every { seconds = FrameAccumulatorCfg.ChecksumErrorThrottleSeconds }

        ###############################################################################
        # Standard AC Ports for Events 
        ###############################################################################
        @ Port for requesting the current time
        time get port timeCaller

        @ Ports for logging events
        import Fw.Event

    }
}
