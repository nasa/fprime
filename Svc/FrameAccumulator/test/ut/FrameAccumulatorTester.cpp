// ======================================================================
// \title  FrameAccumulatorTester.cpp
// \author thomas-bc
// \brief  cpp file for FrameAccumulator component test harness implementation class
// ======================================================================

#include "FrameAccumulatorTester.hpp"
#include "STest/Random/Random.hpp"
#include "Utils/Types/test/ut/CircularBuffer/CircularBufferTester.hpp"

namespace Svc {

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

FrameAccumulatorTester ::FrameAccumulatorTester()
    : FrameAccumulatorGTestBase("FrameAccumulatorTester", FrameAccumulatorTester::MAX_HISTORY_SIZE),
      component("FrameAccumulator"),
      m_failBufferAllocate(false),
      m_bufferAllocateShortfall(0) {
    component.configure(this->mockDetector, 1, this->mallocator, 2048);
    this->initComponents();
    this->connectPorts();
}

FrameAccumulatorTester ::~FrameAccumulatorTester() {
    component.cleanup();
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void FrameAccumulatorTester ::testFrameDetected() {
    // Prepare a random size buffer
    U32 buffer_size = STest::Random::lowerUpper(1, 1024);
    U8 data[buffer_size];
    Fw::Buffer buffer(data, buffer_size);
    ComCfg::FrameContext context;
    // Set the mock detector to report success of size_out = buffer_size
    this->mockDetector.set_next_result(FrameDetector::Status::FRAME_DETECTED, buffer_size);
    // Receive the buffer on dataIn
    this->invoke_to_dataIn(0, buffer, context);
    // Checks
    ASSERT_from_dataReturnOut_SIZE(1);                                            // input buffer ownership was returned
    ASSERT_from_dataOut_SIZE(1);                                                  // frame was sent
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), 0);                  // no data left in ring buffer
    ASSERT_EQ(this->fromPortHistory_dataOut->at(0).data.getSize(), buffer_size);  // all data was sent out
}

void FrameAccumulatorTester ::testMoreDataNeeded() {
    // Prepare a random size buffer
    U32 buffer_size = STest::Random::lowerUpper(1, 1024);
    U8 data[buffer_size];
    Fw::Buffer buffer(data, buffer_size);
    ComCfg::FrameContext context;
    // Set the mock detector to report more data needed
    this->mockDetector.set_next_result(FrameDetector::Status::MORE_DATA_NEEDED, buffer_size + 1);
    // Receive the buffer on dataIn
    this->invoke_to_dataIn(0, buffer, context);
    // Checks
    ASSERT_from_dataReturnOut_SIZE(1);                                      // input buffer ownership was returned
    ASSERT_from_dataOut_SIZE(0);                                            // frame was not sent (waiting on more data)
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), buffer_size);  // data left in ring buffer
}

void FrameAccumulatorTester ::testNoFrameDetected() {
    // Prepare a random size buffer
    U32 buffer_size = STest::Random::lowerUpper(1, 1024);
    U8 data[buffer_size];
    Fw::Buffer buffer(data, buffer_size);
    ComCfg::FrameContext context;
    // Set the mock detector
    this->mockDetector.set_next_result(FrameDetector::Status::NO_FRAME_DETECTED, 0);
    // Receive the buffer on dataIn
    this->invoke_to_dataIn(0, buffer, context);
    // Checks
    ASSERT_from_dataReturnOut_SIZE(1);                            // input buffer ownership was returned
    ASSERT_from_dataOut_SIZE(0);                                  // No frame was sent out
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), 0);  // all data was consumed and discarded
}

void FrameAccumulatorTester ::testReceiveZeroSizeBuffer() {
    // Prepare a zero size buffer
    U8 data[1] = {0};
    Fw::Buffer buffer(data, 0);
    ComCfg::FrameContext context;
    // Receive the buffer on dataIn
    this->invoke_to_dataIn(0, buffer, context);
    // Checks
    ASSERT_from_dataReturnOut_SIZE(1);                            // input buffer ownership was returned
    ASSERT_from_dataOut_SIZE(0);                                  // No frame was sent out
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), 0);  // No data in ring buffer
    ASSERT_EQ(Types::CircularBufferTester::tester_get_m_head_idx(this->component.m_inRing), 0);
}

void FrameAccumulatorTester ::testAccumulateTwoBuffers() {
    Fw::Buffer::SizeType buffer1_size = 10;
    Fw::Buffer::SizeType buffer2_size = 20;
    U8 data1[buffer1_size];
    U8 data2[buffer2_size];
    Fw::Buffer buffer1(data1, buffer1_size);
    Fw::Buffer buffer2(data2, buffer2_size);
    ComCfg::FrameContext context;

    this->mockDetector.set_next_result(FrameDetector::Status::MORE_DATA_NEEDED, buffer2_size);
    // Receive the buffer on dataIn
    this->invoke_to_dataIn(0, buffer1, context);
    // Next result is detection of a full frame, size = buffer1_size + buffer2_size
    this->mockDetector.set_next_result(FrameDetector::Status::FRAME_DETECTED, buffer1_size + buffer2_size);
    // Receive the buffer on dataIn
    this->invoke_to_dataIn(0, buffer2, context);

    // Checks
    ASSERT_from_dataReturnOut_SIZE(2);                            // both input buffers ownership were returned
    ASSERT_from_dataOut_SIZE(1);                                  // Exactly one frame was sent out
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), 0);  // No data in ring buffer
}

void FrameAccumulatorTester ::testAccumulateBuffersEmitFrame() {
    U32 frame_size = 0;
    U32 buffer_count = 0;
    this->mockAccumulateFullFrame(frame_size, buffer_count);
    // Checks
    ASSERT_from_dataReturnOut_SIZE(buffer_count);                 // all input buffers ownership were returned
    ASSERT_from_dataOut_SIZE(1);                                  // Exactly one frame was sent out
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), 0);  // No data left in ring buffer
    ASSERT_EQ(this->fromPortHistory_dataOut->at(0).data.getSize(), frame_size);  // accumulated buffer size
}

void FrameAccumulatorTester ::testAccumulateBuffersEmitManyFrames() {
    U32 max_iters = STest::Random::lowerUpper(1, 10);
    U32 total_buffer_received = 0;

    U32 frame_size = 0;
    U32 buffer_count = 0;

    // Send frames successively, perform some checks after each frame
    for (U32 i = 0; i < max_iters; i++) {
        this->mockAccumulateFullFrame(frame_size, buffer_count);
        total_buffer_received += buffer_count;

        ASSERT_from_dataReturnOut_SIZE(total_buffer_received);                       // all input buffers returned
        ASSERT_from_dataOut_SIZE(i + 1);                                             // Exactly one frame was sent out
        ASSERT_EQ(this->component.m_inRing.get_allocated_size(), 0);                 // No data left in ring buffer
        ASSERT_EQ(this->fromPortHistory_dataOut->at(i).data.getSize(), frame_size);  // accumulated buffer size
    }
    // Final checks
    ASSERT_from_dataReturnOut_SIZE(total_buffer_received);        // all input buffers returned
    ASSERT_from_dataOut_SIZE(max_iters);                          // Exactly max_iters frames were sent out
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), 0);  // No data left in ring buffer
}

void FrameAccumulatorTester ::testBufferReturnDeallocation() {
    U8 data[1];
    Fw::Buffer buffer(data, sizeof(data));
    ComCfg::FrameContext context;
    this->invoke_to_dataReturnIn(0, buffer, context);
    ASSERT_from_bufferDeallocate_SIZE(1);  // incoming buffer should be deallocated
    ASSERT_EQ(this->fromPortHistory_bufferDeallocate->at(0).fwBuffer.getData(), data);
    ASSERT_EQ(this->fromPortHistory_bufferDeallocate->at(0).fwBuffer.getSize(), sizeof(data));
}

void FrameAccumulatorTester ::testDropValidFrameWhenAllocationFailsAndRingIsFull() {
    U8 data[2048] = {};
    Fw::Buffer buffer(data, sizeof(data));
    ComCfg::FrameContext context;
    const FwSizeType ringCapacity = this->component.m_inRing.get_capacity();

    ASSERT_EQ(ringCapacity, sizeof(data));
    ASSERT_EQ(this->component.m_inRing.get_free_size(), ringCapacity);

    this->m_failBufferAllocate = true;
    this->mockDetector.set_next_result(FrameDetector::Status::FRAME_DETECTED, buffer.getSize());
    this->invoke_to_dataIn(0, buffer, context);

    ASSERT_from_dataReturnOut_SIZE(1);  // input buffer ownership was returned
    ASSERT_from_dataOut_SIZE(0);        // no frame was sent because allocation failed
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), 0);
    ASSERT_EQ(this->component.m_inRing.get_free_size(), ringCapacity);
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_NoBufferAvailable_SIZE(1);
    ASSERT_EVENTS_FrameDetectionValidFrameDropped_SIZE(1);
}

void FrameAccumulatorTester ::testUndersizedAllocationIsReturnedUnused() {
    const U8 fill = 0x5A;
    const U8 canary = 0xA5;
    U8 data[8];
    ::memset(data, fill, sizeof(data));
    Fw::Buffer buffer(data, sizeof(data));
    ComCfg::FrameContext context;
    // Canary in the byte just past the undersized allocation
    this->m_buffer_slot[sizeof(data) - 1] = canary;

    this->m_bufferAllocateShortfall = 1;
    this->mockDetector.set_next_result(FrameDetector::Status::FRAME_DETECTED, buffer.getSize());
    this->invoke_to_dataIn(0, buffer, context);

    ASSERT_from_dataReturnOut_SIZE(1);  // input buffer ownership was returned
    ASSERT_from_dataOut_SIZE(0);        // no frame was sent because the allocation was too small
    ASSERT_from_bufferAllocate_SIZE(1);
    ASSERT_from_bufferAllocate(0, sizeof(data));
    ASSERT_from_bufferDeallocate_SIZE(1);  // undersized buffer was returned to the provider
    ASSERT_EQ(this->fromPortHistory_bufferDeallocate->at(0).fwBuffer.getData(), this->m_buffer_slot);
    ASSERT_EQ(this->fromPortHistory_bufferDeallocate->at(0).fwBuffer.getSize(), sizeof(data) - 1);
    ASSERT_EQ(this->m_buffer_slot[sizeof(data) - 1], canary);  // nothing written past the allocation
    for (FwSizeType i = 0; i < sizeof(data) - 1; i++) {
        ASSERT_EQ(this->m_buffer_slot[i], 0);  // nothing written into the allocation
    }
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), sizeof(data));  // frame retained for a retry
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_NoBufferAvailable_SIZE(1);
}

void FrameAccumulatorTester ::testZeroSizeAllocationIsReturnedUnused() {
    const U8 canary = 0xA5;
    U8 data[8] = {};
    Fw::Buffer buffer(data, sizeof(data));
    ComCfg::FrameContext context;
    this->m_buffer_slot[0] = canary;

    this->m_bufferAllocateShortfall = sizeof(data);
    this->mockDetector.set_next_result(FrameDetector::Status::FRAME_DETECTED, buffer.getSize());
    this->invoke_to_dataIn(0, buffer, context);

    ASSERT_from_dataReturnOut_SIZE(1);     // input buffer ownership was returned
    ASSERT_from_dataOut_SIZE(0);           // no frame was sent because the allocation was empty
    ASSERT_from_bufferDeallocate_SIZE(1);  // non-null buffer was returned to the provider
    ASSERT_EQ(this->fromPortHistory_bufferDeallocate->at(0).fwBuffer.getData(), this->m_buffer_slot);
    ASSERT_EQ(this->fromPortHistory_bufferDeallocate->at(0).fwBuffer.getSize(), 0);
    ASSERT_EQ(this->m_buffer_slot[0], canary);                               // nothing written
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), sizeof(data));  // frame retained for a retry
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_NoBufferAvailable_SIZE(1);
}

void FrameAccumulatorTester ::testDropValidFrameWhenAllocationIsUndersizedAndRingIsFull() {
    U8 data[2048] = {};
    Fw::Buffer buffer(data, sizeof(data));
    ComCfg::FrameContext context;
    const FwSizeType ringCapacity = this->component.m_inRing.get_capacity();
    ASSERT_EQ(ringCapacity, sizeof(data));

    this->m_bufferAllocateShortfall = 1;
    this->mockDetector.set_next_result(FrameDetector::Status::FRAME_DETECTED, buffer.getSize());
    this->invoke_to_dataIn(0, buffer, context);

    ASSERT_from_dataReturnOut_SIZE(1);     // input buffer ownership was returned
    ASSERT_from_dataOut_SIZE(0);           // no frame was sent because the allocation was too small
    ASSERT_from_bufferDeallocate_SIZE(1);  // undersized buffer was returned to the provider
    ASSERT_EQ(this->fromPortHistory_bufferDeallocate->at(0).fwBuffer.getData(), this->m_buffer_slot);
    ASSERT_EQ(this->fromPortHistory_bufferDeallocate->at(0).fwBuffer.getSize(), sizeof(data) - 1);
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), 0);  // frame dropped: no room to retry
    ASSERT_EQ(this->component.m_inRing.get_free_size(), ringCapacity);
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_NoBufferAvailable_SIZE(1);
    ASSERT_EVENTS_FrameDetectionValidFrameDropped_SIZE(1);
}

void FrameAccumulatorTester ::testFrameEmittedOnRetryAfterUndersizedAllocation() {
    const U8 fill = 0x5A;
    U8 data[8];
    ::memset(data, fill, sizeof(data));
    Fw::Buffer buffer(data, sizeof(data));
    ComCfg::FrameContext context;

    // First attempt: undersized allocation, frame retained
    this->m_bufferAllocateShortfall = 1;
    this->mockDetector.set_next_result(FrameDetector::Status::FRAME_DETECTED, buffer.getSize());
    this->invoke_to_dataIn(0, buffer, context);
    ASSERT_from_dataOut_SIZE(0);
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), sizeof(data));

    // Second attempt: allocations succeed, the retained frame and the new one are both emitted
    this->invoke_to_dataIn(0, buffer, context);
    ASSERT_from_dataReturnOut_SIZE(2);
    ASSERT_from_dataOut_SIZE(2);
    ASSERT_from_bufferDeallocate_SIZE(1);  // only the undersized buffer was returned
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), 0);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_NoBufferAvailable_SIZE(1);
    const Fw::Buffer& frame = this->fromPortHistory_dataOut->at(0).data;
    ASSERT_EQ(frame.getSize(), sizeof(data));
    for (FwSizeType i = 0; i < sizeof(data); i++) {
        ASSERT_EQ(frame.getData()[i], fill);
    }
}

void FrameAccumulatorTester ::testDetectionErrorHandling() {
    FwSizeType too_large_size = this->component.m_inRing.get_capacity() + 1;
    // Using buffer_size=1 to simplify test since otherwise Accumulator will loop `buffer_size` times
    Fw::Buffer::SizeType buffer_size = 1;
    U8 data[buffer_size];
    Fw::Buffer buffer(data, buffer_size);
    ComCfg::FrameContext context;

    // Too large size reported by detector should emit event and continue
    this->mockDetector.set_next_result(FrameDetector::Status::FRAME_DETECTED, too_large_size);
    this->invoke_to_dataIn(0, buffer, context);
    // Checks
    ASSERT_from_dataReturnOut_SIZE(1);                         // input buffer ownership was returned
    ASSERT_from_dataOut_SIZE(0);                               // No frame was sent out
    ASSERT_EVENTS_SIZE(1);                                     // One event should be logged:
    ASSERT_EVENTS_FrameDetectionSizeError_SIZE(1);             // FrameDetectionSizeError
    ASSERT_EVENTS_FrameDetectionSizeError(0, too_large_size);  // with expected size_out

    this->clearHistory();

    // Too large size reported by detector should emit event and continue
    this->mockDetector.set_next_result(FrameDetector::Status::MORE_DATA_NEEDED, too_large_size);
    this->invoke_to_dataIn(0, buffer, context);
    // Checks
    ASSERT_from_dataReturnOut_SIZE(1);                         // input buffer ownership was returned
    ASSERT_from_dataOut_SIZE(0);                               // No frame was sent out
    ASSERT_EVENTS_SIZE(1);                                     // One event should be logged:
    ASSERT_EVENTS_FrameDetectionSizeError_SIZE(1);             // FrameDetectionSizeError
    ASSERT_EVENTS_FrameDetectionSizeError(0, too_large_size);  // with expected size_out

    this->clearHistory();

    // Too large size reported by detector should emit event and continue
    this->mockDetector.set_next_result(FrameDetector::Status::NO_FRAME_DETECTED, too_large_size);
    this->invoke_to_dataIn(0, buffer, context);
    // Checks
    ASSERT_from_dataReturnOut_SIZE(1);                         // input buffer ownership was returned
    ASSERT_from_dataOut_SIZE(0);                               // No frame was sent out
    ASSERT_EVENTS_SIZE(1);                                     // One event should be logged:
    ASSERT_EVENTS_FrameDetectionSizeError_SIZE(1);             // FrameDetectionSizeError
    ASSERT_EVENTS_FrameDetectionSizeError(0, too_large_size);  // with expected size_out
}

void FrameAccumulatorTester ::testContextForwarded() {
    // Set up a context with non-default values
    ComCfg::FrameContext context;
    context.set_apid(ComCfg::Apid::FW_PACKET_TELEM);
    context.set_vcId(5);

    // Single-buffer frame detection: context should be forwarded
    U32 buffer_size = STest::Random::lowerUpper(1, 1024);
    U8 data[buffer_size];
    Fw::Buffer buffer(data, buffer_size);
    this->mockDetector.set_next_result(FrameDetector::Status::FRAME_DETECTED, buffer_size);
    this->invoke_to_dataIn(0, buffer, context);

    ASSERT_from_dataOut_SIZE(1);
    ASSERT_EQ(this->fromPortHistory_dataOut->at(0).context.get_apid(), ComCfg::Apid::FW_PACKET_TELEM);
    ASSERT_EQ(this->fromPortHistory_dataOut->at(0).context.get_vcId(), 5);

    this->clearHistory();

    // Multi-buffer accumulation: context of the completing call should be forwarded
    ComCfg::FrameContext context1;
    context1.set_apid(ComCfg::Apid::FW_PACKET_COMMAND);
    context1.set_vcId(1);

    ComCfg::FrameContext context2;
    context2.set_apid(ComCfg::Apid::FW_PACKET_LOG);
    context2.set_vcId(3);

    Fw::Buffer::SizeType buffer1_size = 10;
    Fw::Buffer::SizeType buffer2_size = 20;
    U8 data1[buffer1_size];
    U8 data2[buffer2_size];
    Fw::Buffer buffer1(data1, buffer1_size);
    Fw::Buffer buffer2(data2, buffer2_size);

    this->mockDetector.set_next_result(FrameDetector::Status::MORE_DATA_NEEDED, buffer2_size);
    this->invoke_to_dataIn(0, buffer1, context1);
    ASSERT_from_dataOut_SIZE(0);

    this->mockDetector.set_next_result(FrameDetector::Status::FRAME_DETECTED, buffer1_size + buffer2_size);
    this->invoke_to_dataIn(0, buffer2, context2);
    ASSERT_from_dataOut_SIZE(1);
    // The context forwarded should be from the second (completing) call
    ASSERT_EQ(this->fromPortHistory_dataOut->at(0).context.get_apid(), ComCfg::Apid::FW_PACKET_LOG);
    ASSERT_EQ(this->fromPortHistory_dataOut->at(0).context.get_vcId(), 3);
}

// ----------------------------------------------------------------------
// Helper functions
// ----------------------------------------------------------------------

void FrameAccumulatorTester ::mockAccumulateFullFrame(U32& frame_size, U32& buffer_count) {
    // Constants need to be picked so that:
    // - the worst case doesn't overflow the ring buffer size (max_size * iters < 2048)
    // - iters < MAX_HISTORY_SIZE
    const U32 buffer_max_size = 64;
    const U32 iters = STest::Random::lowerUpper(0, 10);

    U8 data[buffer_max_size];
    U32 buffer_size;
    Fw::Buffer buffer(data, sizeof(data));
    U32 accumulated_size = 0;
    ComCfg::FrameContext context;

    // Send multiple buffers with MORE_DATA_NEEDED
    for (U32 i = 0; i < iters; i++) {
        buffer_size = STest::Random::lowerUpper(1, buffer_max_size);
        accumulated_size += buffer_size;
        buffer.setSize(buffer_size);
        // Detector reports MORE_DATA_NEEDED and size needed bigger than accumulated size so far
        this->mockDetector.set_next_result(FrameDetector::Status::MORE_DATA_NEEDED, accumulated_size + 1);
        this->invoke_to_dataIn(0, buffer, context);
    }

    // Send last buffer with FRAME_DETECTED
    buffer_size = STest::Random::lowerUpper(1, buffer_max_size);
    buffer.setSize(buffer_size);
    accumulated_size += buffer_size;  // accumulate once more (sending last buffer below)
    // Send last buffer with finally FRAME_DETECTED and total accumulated + last buffer
    this->mockDetector.set_next_result(FrameDetector::Status::FRAME_DETECTED, accumulated_size);
    // Receive the last buffer on dataIn
    this->invoke_to_dataIn(0, buffer, context);
    frame_size = accumulated_size;
    buffer_count = iters + 1;
}

// ----------------------------------------------------------------------
// Port handler overrides
// ----------------------------------------------------------------------
Fw::Buffer FrameAccumulatorTester ::from_bufferAllocate_handler(FwIndexType portNum, FwSizeType size) {
    this->pushFromPortEntry_bufferAllocate(size);
    if (this->m_failBufferAllocate) {
        this->m_failBufferAllocate = false;
        return Fw::Buffer();
    }
    FW_ASSERT(this->m_bufferAllocateShortfall <= size);
    size -= this->m_bufferAllocateShortfall;
    this->m_bufferAllocateShortfall = 0;
    this->m_buffer.set(this->m_buffer_slot, size);
    ::memset(this->m_buffer.getData(), 0, size);
    return this->m_buffer;
}

}  // namespace Svc
