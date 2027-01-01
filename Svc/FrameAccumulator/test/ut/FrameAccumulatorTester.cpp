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
      m_failBufferAllocate(false) {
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

void FrameAccumulatorTester ::testChecksumFailed() {
    const FwSizeType frame_size = 16;
    const U32 throttle = FrameAccumulatorCfg::ChecksumErrorThrottle;
    // Each byte received triggers one detection, hence one checksum failure
    U8 data[1] = {0};
    Fw::Buffer buffer(data, sizeof(data));
    ComCfg::FrameContext context;
    Fw::Time time(TimeBase::TB_WORKSTATION_TIME, 0, 0);
    this->setTestTime(time);
    this->mockDetector.set_next_result(FrameDetector::Status::CHECKSUM_FAILED, frame_size);

    // Failures up to the throttle limit each emit an event carrying the running count
    for (U32 i = 0; i < throttle; i++) {
        this->invoke_to_dataIn(0, buffer, context);
        ASSERT_EVENTS_FrameChecksumError_SIZE(i + 1);
        ASSERT_EVENTS_FrameChecksumError(i, i + 1, frame_size);
        ASSERT_EQ(this->component.m_inRing.get_allocated_size(), 0);  // data was discarded
    }
    // Failures past the throttle limit are counted but not reported
    this->invoke_to_dataIn(0, buffer, context);
    ASSERT_EVENTS_SIZE(throttle);
    ASSERT_EVENTS_FrameChecksumError_SIZE(throttle);
    ASSERT_EQ(this->component.m_checksumErrorCount, throttle + 1);

    // Once the throttle interval expires the event reports the full count
    time.set(FrameAccumulatorCfg::ChecksumErrorThrottleSeconds, 0);
    this->setTestTime(time);
    this->invoke_to_dataIn(0, buffer, context);
    ASSERT_EVENTS_FrameChecksumError_SIZE(throttle + 1);
    ASSERT_EVENTS_FrameChecksumError(throttle, throttle + 2, frame_size);
    ASSERT_from_dataOut_SIZE(0);                   // No frame was sent out
    ASSERT_from_dataReturnOut_SIZE(throttle + 2);  // every input buffer was returned

    // The count saturates rather than wrapping
    this->component.m_checksumErrorCount = std::numeric_limits<U32>::max();
    time.set(2 * FrameAccumulatorCfg::ChecksumErrorThrottleSeconds, 0);
    this->setTestTime(time);
    this->invoke_to_dataIn(0, buffer, context);
    ASSERT_EQ(this->component.m_checksumErrorCount, std::numeric_limits<U32>::max());
    ASSERT_EVENTS_FrameChecksumError(throttle + 1, std::numeric_limits<U32>::max(), frame_size);
}

void FrameAccumulatorTester ::testValidFrameAfterChecksumFailed() {
    constexpr FwSizeType HEADER_SIZE = FprimeProtocol::FrameHeader::SERIALIZED_SIZE;
    constexpr FwSizeType PAYLOAD_SIZE = 4;
    constexpr FwSizeType FRAME_SIZE = HEADER_SIZE + PAYLOAD_SIZE + FprimeProtocol::FrameTrailer::SERIALIZED_SIZE;
    // Use the F Prime detector in place of the mock
    const FrameDetectors::FprimeFrameDetector fprimeDetector;
    this->component.m_detector = &fprimeDetector;

    // Build a valid frame: header, payload, CRC over header and payload
    U8 frame[FRAME_SIZE] = {};
    FprimeProtocol::FrameHeader header;
    header.set_lengthField(PAYLOAD_SIZE);
    Fw::ExternalSerializeBuffer headerSerializer(frame, HEADER_SIZE);
    ASSERT_EQ(header.serializeTo(headerSerializer), Fw::FW_SERIALIZE_OK);
    for (FwSizeType i = 0; i < PAYLOAD_SIZE; i++) {
        frame[HEADER_SIZE + i] = static_cast<U8>(i + 1);
    }
    Utils::Hash hash;
    Utils::HashBuffer hashBuffer;
    hash.update(frame, HEADER_SIZE + PAYLOAD_SIZE);
    hash.finalize(hashBuffer);
    for (FwSizeType i = 0; i < FprimeProtocol::FrameTrailer::SERIALIZED_SIZE; i++) {
        frame[HEADER_SIZE + PAYLOAD_SIZE + i] = static_cast<U8>(hashBuffer.asBigEndianU32() >> (8 * (3 - i)));
    }

    // Stream: the frame with one corrupted payload byte, followed by the valid frame
    U8 data[2 * FRAME_SIZE];
    ::memcpy(data, frame, FRAME_SIZE);
    ::memcpy(&data[FRAME_SIZE], frame, FRAME_SIZE);
    data[HEADER_SIZE] ^= 0xFF;
    Fw::Buffer buffer(data, sizeof(data));
    ComCfg::FrameContext context;
    this->invoke_to_dataIn(0, buffer, context);
    // Restore the mock so the component does not keep a pointer to the local detector
    this->component.m_detector = &this->mockDetector;

    // The corrupted frame is reported once and discarded
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_FrameChecksumError_SIZE(1);
    ASSERT_EVENTS_FrameChecksumError(0, 1, FRAME_SIZE);
    // The valid frame is emitted intact
    ASSERT_from_dataOut_SIZE(1);
    const Fw::Buffer& out = this->fromPortHistory_dataOut->at(0).data;
    ASSERT_EQ(out.getSize(), FRAME_SIZE);
    ASSERT_EQ(::memcmp(out.getData(), frame, FRAME_SIZE), 0);
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), 0);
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
    this->m_buffer.set(this->m_buffer_slot, size);
    ::memset(this->m_buffer.getData(), 0, size);
    return this->m_buffer;
}

}  // namespace Svc
