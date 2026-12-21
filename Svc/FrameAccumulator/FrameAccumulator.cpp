// ======================================================================
// \title  FrameAccumulator.cpp
// \author mstarch
// \brief  cpp file for FrameAccumulator component implementation class
// ======================================================================

#include "Svc/FrameAccumulator/FrameAccumulator.hpp"
#include "Fw/FPrimeBasicTypes.hpp"
#include "Fw/Time/TimeInterval.hpp"
#include "Fw/Types/Assert.hpp"

namespace Svc {

// ----------------------------------------------------------------------
// Component construction and destruction
// ----------------------------------------------------------------------

FrameAccumulator ::FrameAccumulator(const char* const compName)
    : FrameAccumulatorComponentBase(compName),
      m_detector(nullptr),
      m_memoryAllocator(nullptr),
      m_memory(nullptr),
      m_allocatorId(0),
      m_lastDataTime() {}

FrameAccumulator ::~FrameAccumulator() {}

void FrameAccumulator ::configure(const FrameDetector& detector,
                                  FwEnumStoreType allocationId,
                                  Fw::MemAllocator& allocator,
                                  FwSizeType store_size) {
    bool recoverable = false;
    U8* const data = static_cast<U8*>(allocator.allocate(allocationId, store_size, recoverable));
    FW_ASSERT(data != nullptr);
    m_inRing.setup(data, store_size);

    this->m_detector = &detector;
    this->m_allocatorId = allocationId;
    this->m_memoryAllocator = &allocator;
    this->m_memory = data;
}

void FrameAccumulator ::cleanup() {
    // If configuration happened, we must deallocate
    if (this->m_memoryAllocator != nullptr) {
        this->m_memoryAllocator->deallocate(this->m_allocatorId, this->m_memory);
        this->m_memory = nullptr;
    }
}

// ----------------------------------------------------------------------
// Handler implementations for user-defined typed input ports
// ----------------------------------------------------------------------

void FrameAccumulator ::dataIn_handler(FwIndexType portNum, Fw::Buffer& buffer, const ComCfg::FrameContext& context) {
    // Check whether there is data to process
    if (buffer.isValid()) {
        const Fw::Time now = this->getTime();
        // Data that has waited too long for the rest of a frame must not hold the data received now
        this->discardStaleData(now, context);
        this->processBuffer(buffer, context);
        if (buffer.getSize() > 0) {
            this->m_lastDataTime = now;
        }
    }
    // Return ownership of the incoming data
    this->dataReturnOut_out(0, buffer, context);
}

void FrameAccumulator ::processBuffer(Fw::Buffer& buffer, const ComCfg::FrameContext& context) {
    const FwSizeType bufferSize = buffer.getSize();
    U8* const bufferData = buffer.getData();
    // Current offset into buffer
    FwSizeType offset = 0;
    // Remaining data in buffer
    FwSizeType remaining = bufferSize;

    for (FwSizeType i = 0; i < bufferSize; ++i) {
        // If there is no data left or no space, exit the loop
        if (remaining == 0 || this->m_inRing.get_free_size() == 0) {
            break;
        }
        // Compute the size of data to serialize
        const FwSizeType ringFreeSize = this->m_inRing.get_free_size();
        const FwSizeType serSize = (ringFreeSize <= remaining) ? ringFreeSize : remaining;
        // Serialize data into the ring buffer
        const Fw::SerializeStatus status = this->m_inRing.serialize(&bufferData[offset], serSize);
        // If data does not fit, there is a coding error
        FW_ASSERT(status == Fw::FW_SERIALIZE_OK, static_cast<FwAssertArgType>(status),
                  static_cast<FwAssertArgType>(offset), static_cast<FwAssertArgType>(serSize));
        // Process the data
        this->processRing(context);
        // Update buffer offset and remaining
        offset += serSize;
        remaining -= serSize;
    }
    // Either all the bytes from the data buffer must be processed, or the ring must be full
    FW_ASSERT(remaining == 0 || this->m_inRing.get_free_size() == 0, static_cast<FwAssertArgType>(remaining));
}

void FrameAccumulator ::discardStaleData(const Fw::Time& now, const ComCfg::FrameContext& context) {
    const FwSizeType pending = this->m_inRing.get_allocated_size();
    if (pending == 0) {
        return;
    }
    // Before the parameters are loaded neither value is valid, and the timeout is not applied
    Fw::ParamValid enabledValid = Fw::ParamValid::INVALID;
    const Fw::Enabled enabled = this->paramGet_PARTIAL_FRAME_TIMEOUT_ENABLE(enabledValid);
    Fw::ParamValid timeoutValid = Fw::ParamValid::INVALID;
    const U32 timeoutSeconds = this->paramGet_PARTIAL_FRAME_TIMEOUT(timeoutValid);
    const bool enabledUsable = (enabledValid == Fw::ParamValid::VALID) || (enabledValid == Fw::ParamValid::DEFAULT);
    const bool timeoutUsable = (timeoutValid == Fw::ParamValid::VALID) || (timeoutValid == Fw::ParamValid::DEFAULT);
    if ((not enabledUsable) || (not timeoutUsable) || (enabled != Fw::Enabled::ENABLED)) {
        return;
    }
    // The elapsed time is defined only when time moved forward in the same time base. Otherwise (time was
    // set back, or its base changed) nothing is discarded and the caller restarts the wait from now.
    if (Fw::Time::compare(now, this->m_lastDataTime) != Fw::TimeComparison::GT) {
        return;
    }
    const Fw::TimeInterval elapsed(this->m_lastDataTime, now);
    if (elapsed <= Fw::TimeInterval(timeoutSeconds, 0)) {
        return;
    }
    // Everything in the ring is older than the timeout. Process it first: a frame that only waited for an
    // output buffer is sent, not discarded. While the detector still waits for more data, discard one byte
    // and process again, which sends any complete frame held behind the incomplete one.
    const FwSizeType ringCapacity = this->m_inRing.get_capacity();
    FwSizeType discarded = 0;
    FrameDetector::Status status = this->processRing(context);
    for (FwSizeType i = 0; i < ringCapacity; i++) {
        if ((this->m_inRing.get_allocated_size() == 0) || (status != FrameDetector::MORE_DATA_NEEDED)) {
            break;
        }
        (void)this->m_inRing.rotate(1);
        discarded++;
        status = this->processRing(context);
    }
    if (discarded > 0) {
        this->log_WARNING_HI_PartialFrameDiscarded(pending);
    }
}

FrameDetector::Status FrameAccumulator ::processRing(const ComCfg::FrameContext& context) {
    FW_ASSERT(this->m_detector != nullptr);

    // The number of remaining bytes in the ring buffer
    FwSizeType remaining = 0;
    // The protocol status
    FrameDetector::Status status = FrameDetector::Status::FRAME_DETECTED;
    // The ring buffer capacity
    const FwSizeType ringCapacity = this->m_inRing.get_capacity();

    // Process the ring buffer looking for at least the header
    for (FwSizeType i = 0; i < ringCapacity; i++) {
        // Get the number of bytes remaining in the ring buffer
        remaining = this->m_inRing.get_allocated_size();
        // If there are none, we are done
        if (remaining == 0) {
            break;
        }
        // size_out is a return variable we initialize to zero, but it should be overwritten
        FwSizeType size_out = 0;
        // Attempt to detect the frame without changing the circular buffer
        status = this->m_detector->detect(this->m_inRing, size_out);
        // Detect must not consume data in the ring buffer
        FW_ASSERT(m_inRing.get_allocated_size() == remaining,
                  static_cast<FwAssertArgType>(m_inRing.get_allocated_size()), static_cast<FwAssertArgType>(remaining));

        // Drop frames that are too large to handle (can't fit in the accumulation circular buffer)
        if (size_out > ringCapacity) {
            // Detector reports a size_out larger than the accumulation buffer capacity, we will never be able
            // to process it. Log a warning and discard a byte, then keep iterating to look for a new frame
            this->log_WARNING_HI_FrameDetectionSizeError(size_out);
            // Discard a single byte of data and start again
            (void)this->m_inRing.rotate(1);
            FW_ASSERT(m_inRing.get_allocated_size() == remaining - 1,
                      static_cast<FwAssertArgType>(m_inRing.get_allocated_size()),
                      static_cast<FwAssertArgType>(remaining));
            continue;
        }

        // On successful detection, consume data from the ring buffer and place it into an allocated frame
        if (status == FrameDetector::FRAME_DETECTED) {
            // size_out must be set (non-zero) and must fit within the remaining data
            FW_ASSERT(size_out != 0);
            FW_ASSERT(size_out <= remaining, static_cast<FwAssertArgType>(size_out),
                      static_cast<FwAssertArgType>(remaining));
            Fw::Buffer buffer = this->bufferAllocate_out(0, size_out);
            if (buffer.isValid()) {
                // Copy data out of ring buffer into the allocated buffer
                Fw::SerializeStatus serialize_status = this->m_inRing.peek(buffer.getData(), size_out);
                buffer.setSize(size_out);
                FW_ASSERT(serialize_status == Fw::SerializeStatus::FW_SERIALIZE_OK);
                // Consume (rotate) the data from the ring buffer
                serialize_status = this->m_inRing.rotate(size_out);
                FW_ASSERT(serialize_status == Fw::SerializeStatus::FW_SERIALIZE_OK);
                FW_ASSERT(m_inRing.get_allocated_size() == remaining - size_out,
                          static_cast<FwAssertArgType>(m_inRing.get_allocated_size()),
                          static_cast<FwAssertArgType>(remaining), static_cast<FwAssertArgType>(size_out));
                this->dataOut_out(0, buffer, context);
            } else {
                // No buffer is available
                this->log_WARNING_HI_NoBufferAvailable();
                // In the case where no buffer is available and the circular buffer is full, we have to drop the buffer
                // as there is no other way to retry. Without dropping it, the back pressure would assert the
                // processing call, which is built on the assumption that at least one byte would process
                if (this->m_inRing.get_free_size() == 0) {
                    // Discard the whole frame as a last attempt to keep the system afloat
                    Fw::SerializeStatus serialize_status = this->m_inRing.rotate(size_out);
                    FW_ASSERT(serialize_status == Fw::SerializeStatus::FW_SERIALIZE_OK);
                    FW_ASSERT(m_inRing.get_allocated_size() == remaining - size_out,
                              static_cast<FwAssertArgType>(m_inRing.get_allocated_size()),
                              static_cast<FwAssertArgType>(remaining), static_cast<FwAssertArgType>(size_out));
                    this->log_WARNING_HI_FrameDetectionValidFrameDropped();
                }
                break;
            }
        }
        // More data needed
        else if (status == FrameDetector::MORE_DATA_NEEDED) {
            // Detection should report "more is needed" and set size_out to something larger than available data
            FW_ASSERT(size_out > remaining, static_cast<FwAssertArgType>(size_out),
                      static_cast<FwAssertArgType>(remaining));
            // Break out of loop: suspend detection until we receive another buffer
            break;
        }
        // No frame was detected or an unknown status was received
        else {
            // Discard a single byte of data and start again
            (void)this->m_inRing.rotate(1);
            FW_ASSERT(m_inRing.get_allocated_size() == remaining - 1,
                      static_cast<FwAssertArgType>(m_inRing.get_allocated_size()),
                      static_cast<FwAssertArgType>(remaining));
        }
    }
    return status;
}

void FrameAccumulator ::dataReturnIn_handler(FwIndexType portNum,
                                             Fw::Buffer& fwBuffer,
                                             const ComCfg::FrameContext& context) {
    // Frame buffer ownership is returned to the component. Component had allocated with a buffer manager,
    // so we return it to the buffer manager for deallocation
    this->bufferDeallocate_out(0, fwBuffer);
}

}  // namespace Svc
