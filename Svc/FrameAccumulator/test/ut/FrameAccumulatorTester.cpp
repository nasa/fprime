// ======================================================================
// \title  FrameAccumulatorTester.cpp
// \author thomas-bc
// \brief  cpp file for FrameAccumulator component test harness implementation class
// ======================================================================

#include "FrameAccumulatorTester.hpp"
#include "STest/Random/Random.hpp"
#include "Svc/FrameAccumulator/FrameDetector/CcsdsTcFrameDetector.hpp"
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

void FrameAccumulatorTester ::testPartialFrameTimeout() {
    const U32 timeout = 7;
    this->enablePartialFrameTimeout(timeout);
    const Fw::Buffer::SizeType buffer1_size = 10;
    const Fw::Buffer::SizeType buffer2_size = 20;
    const Fw::Buffer::SizeType buffer3_size = 30;
    U8 data1[buffer1_size] = {};
    U8 data2[buffer2_size] = {};
    U8 data3[buffer3_size] = {};
    Fw::Buffer buffer1(data1, buffer1_size);
    Fw::Buffer buffer2(data2, buffer2_size);
    Fw::Buffer buffer3(data3, buffer3_size);
    ComCfg::FrameContext context;
    const FwSizeType more_than_all = buffer1_size + buffer2_size + buffer3_size + 1;

    // Data waits for the rest of a frame
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 100, 500));
    this->mockDetector.set_next_result(FrameDetector::Status::MORE_DATA_NEEDED, more_than_all);
    this->invoke_to_dataIn(0, buffer1, context);
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), buffer1_size);

    // More data exactly at the timeout: the waiting data is kept
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 100 + timeout, 500));
    this->invoke_to_dataIn(0, buffer2, context);
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), buffer1_size + buffer2_size);
    ASSERT_EVENTS_SIZE(0);

    // More data one microsecond past the timeout, counted from the last data: the waiting data is discarded
    // and the new data is accumulated
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 100 + 2 * timeout, 501));
    this->invoke_to_dataIn(0, buffer3, context);
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), buffer3_size);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PartialFrameDiscarded_SIZE(1);
    ASSERT_EVENTS_PartialFrameDiscarded(0, buffer1_size + buffer2_size);
    ASSERT_from_dataOut_SIZE(0);
    ASSERT_from_dataReturnOut_SIZE(3);

    // The new data forms a frame of its own once it is complete
    this->mockDetector.set_next_result(FrameDetector::Status::FRAME_DETECTED, buffer3_size + buffer1_size);
    this->invoke_to_dataIn(0, buffer1, context);
    ASSERT_from_dataOut_SIZE(1);
    ASSERT_EQ(this->fromPortHistory_dataOut->at(0).data.getSize(), buffer3_size + buffer1_size);
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), 0);
    ASSERT_EVENTS_SIZE(1);

    // With nothing waiting, a long gap discards nothing
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 100 + 10 * timeout, 0));
    this->mockDetector.set_next_result(FrameDetector::Status::FRAME_DETECTED, buffer2_size);
    this->invoke_to_dataIn(0, buffer2, context);
    ASSERT_from_dataOut_SIZE(2);
    ASSERT_EVENTS_SIZE(1);
}

void FrameAccumulatorTester ::testPartialFrameTimeoutNotApplied() {
    const U32 timeout = 3;
    this->enablePartialFrameTimeout(timeout);
    const Fw::Buffer::SizeType buffer_size = 10;
    U8 data[buffer_size] = {};
    Fw::Buffer buffer(data, buffer_size);
    ComCfg::FrameContext context;
    FwSizeType expected = 0;
    this->mockDetector.set_next_result(FrameDetector::Status::MORE_DATA_NEEDED, 1000);

    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 1000, 0));
    this->invoke_to_dataIn(0, buffer, context);
    expected += buffer_size;

    // Time set back: nothing is discarded
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 10, 0));
    this->invoke_to_dataIn(0, buffer, context);
    expected += buffer_size;
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), expected);

    // The wait restarted at the time that was set back: data exactly the timeout after that time is
    // within the timeout, and nothing is discarded
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 10 + timeout, 0));
    this->invoke_to_dataIn(0, buffer, context);
    expected += buffer_size;
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), expected);

    // Time base changed: the times cannot be compared, nothing is discarded
    this->setTestTime(Fw::Time(TimeBase::TB_PROC_TIME, 100000, 0));
    this->invoke_to_dataIn(0, buffer, context);
    expected += buffer_size;
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), expected);

    // Timeout disabled: nothing is discarded after any gap
    this->component.m_partialFrameTimeoutEnable = Fw::Enabled::DISABLED;
    this->setTestTime(Fw::Time(TimeBase::TB_PROC_TIME, 900000, 0));
    this->invoke_to_dataIn(0, buffer, context);
    expected += buffer_size;
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), expected);

    ASSERT_EVENTS_SIZE(0);
    ASSERT_from_dataOut_SIZE(0);
}

void FrameAccumulatorTester ::testPartialFrameTimeoutKeepsDetectedFrame() {
    const U32 timeout = 4;
    this->enablePartialFrameTimeout(timeout);
    const Fw::Buffer::SizeType buffer_size = 16;
    U8 data[buffer_size] = {};
    Fw::Buffer buffer(data, buffer_size);
    ComCfg::FrameContext context;

    // A frame is detected but no buffer is available: it stays in the ring
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 50, 0));
    this->m_failBufferAllocate = true;
    this->mockDetector.set_next_result(FrameDetector::Status::FRAME_DETECTED, buffer_size);
    this->invoke_to_dataIn(0, buffer, context);
    ASSERT_from_dataOut_SIZE(0);
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), buffer_size);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_NoBufferAvailable_SIZE(1);

    // After the timeout the waiting frame is sent, and so is the frame received now
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 50 + timeout + 1, 0));
    this->invoke_to_dataIn(0, buffer, context);
    ASSERT_from_dataOut_SIZE(2);
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), 0);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PartialFrameDiscarded_SIZE(0);
}

void FrameAccumulatorTester ::testPartialFrameTimeoutReleasesHeldFrame() {
    const U32 timeout = 4;
    this->enablePartialFrameTimeout(timeout);
    // A TC frame header for the default spacecraft ID that declares a 1024-byte frame, and nothing more
    U8 partial[] = {0x20, 0x44, 0x07, 0xFF, 0x00};
    // A complete TC frame for the default spacecraft ID
    U8 frame[] = {0x20, 0x44, 0x18, 0x12, 0x00, 0x10, 0x00, 0xC0, 0x00, 0x00,
                  0x05, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x83};
    U8 data[sizeof(partial) + sizeof(frame)];
    (void)::memcpy(data, partial, sizeof(partial));
    (void)::memcpy(&data[sizeof(partial)], frame, sizeof(frame));
    Fw::Buffer partial_and_frame(data, sizeof(data));
    Fw::Buffer frame_only(frame, sizeof(frame));
    ComCfg::FrameContext context;
    FrameDetectors::CcsdsTcFrameDetector detector;
    this->mockDetector.delegate = &detector;

    // The detector accepts the frame on its own
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 10, 0));
    this->invoke_to_dataIn(0, frame_only, context);
    ASSERT_from_dataOut_SIZE(1);
    ASSERT_EQ(this->fromPortHistory_dataOut->at(0).data.getSize(), sizeof(frame));

    // Behind an incomplete frame it is held
    this->invoke_to_dataIn(0, partial_and_frame, context);
    ASSERT_from_dataOut_SIZE(1);
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), sizeof(data));

    // More data within the timeout: both frames are still held
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 10 + timeout, 0));
    this->invoke_to_dataIn(0, frame_only, context);
    ASSERT_from_dataOut_SIZE(1);
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), sizeof(data) + sizeof(frame));
    ASSERT_EVENTS_SIZE(0);

    // More data after the timeout: the incomplete frame is discarded, the two held frames are sent, and so
    // is the frame received now
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 10 + 2 * timeout + 1, 0));
    this->invoke_to_dataIn(0, frame_only, context);
    ASSERT_from_dataOut_SIZE(4);
    for (U32 i = 0; i < 4; i++) {
        ASSERT_EQ(this->fromPortHistory_dataOut->at(i).data.getSize(), sizeof(frame));
    }
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), 0);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PartialFrameDiscarded_SIZE(1);
    ASSERT_EVENTS_PartialFrameDiscarded(0, sizeof(data) + sizeof(frame));
}

void FrameAccumulatorTester ::testPartialFrameTimeoutDefaultDisabled() {
    const Fw::Buffer::SizeType buffer_size = 10;
    U8 data[buffer_size] = {};
    Fw::Buffer buffer(data, buffer_size);
    ComCfg::FrameContext context;

    // configure() was called without the timeout arguments: the defaults are disabled and 5 seconds
    ASSERT_EQ(this->component.m_partialFrameTimeoutEnable, Fw::Enabled::DISABLED);
    ASSERT_EQ(this->component.m_partialFrameTimeout, Fw::TimeInterval(5, 0));
    const U32 defaultSeconds = FrameAccumulator::DEFAULT_PARTIAL_FRAME_TIMEOUT_SECONDS;
    ASSERT_EQ(defaultSeconds, 5u);

    // With the defaults, data waiting for the rest of a frame is kept after any gap
    this->mockDetector.set_next_result(FrameDetector::Status::MORE_DATA_NEEDED, 1000);
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 100, 0));
    this->invoke_to_dataIn(0, buffer, context);
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 100000, 0));
    this->invoke_to_dataIn(0, buffer, context);
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), 2 * buffer_size);
    ASSERT_EVENTS_SIZE(0);

    // configure() with the timeout enabled and no time given keeps the default time; with both
    // arguments it takes both. configure() can be called once, so other instances are used.
    {
        FrameAccumulator enabledDefault("enabledDefault");
        enabledDefault.configure(this->mockDetector, 2, this->mallocator, 64, Fw::Enabled::ENABLED);
        ASSERT_EQ(enabledDefault.m_partialFrameTimeoutEnable, Fw::Enabled::ENABLED);
        ASSERT_EQ(enabledDefault.m_partialFrameTimeout, Fw::TimeInterval(5, 0));
        enabledDefault.cleanup();
        FrameAccumulator enabledTime("enabledTime");
        enabledTime.configure(this->mockDetector, 3, this->mallocator, 64, Fw::Enabled::ENABLED,
                              Fw::TimeInterval(30, 250000));
        ASSERT_EQ(enabledTime.m_partialFrameTimeoutEnable, Fw::Enabled::ENABLED);
        ASSERT_EQ(enabledTime.m_partialFrameTimeout, Fw::TimeInterval(30, 250000));
        enabledTime.cleanup();
    }

    // Enabled with the default time: data exactly 5 seconds after the last is kept, later data discards
    this->component.m_partialFrameTimeoutEnable = Fw::Enabled::ENABLED;
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 100005, 0));
    this->invoke_to_dataIn(0, buffer, context);
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), 3 * buffer_size);
    ASSERT_EVENTS_SIZE(0);
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 100010, 1));
    this->invoke_to_dataIn(0, buffer, context);
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), buffer_size);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PartialFrameDiscarded(0, 3 * buffer_size);

    // A timeout of zero: data at the same time is kept, data at any later time discards what waits
    this->clearHistory();
    this->enablePartialFrameTimeout(0);
    this->invoke_to_dataIn(0, buffer, context);
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), 2 * buffer_size);
    ASSERT_EVENTS_SIZE(0);
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 100010, 2));
    this->invoke_to_dataIn(0, buffer, context);
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), buffer_size);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PartialFrameDiscarded(0, 2 * buffer_size);

    // A timeout below one second: data exactly 250 ms after the last is kept, one microsecond later discards
    this->clearHistory();
    this->component.m_partialFrameTimeout = Fw::TimeInterval(0, 250000);
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 100010, 250002));
    this->invoke_to_dataIn(0, buffer, context);
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), 2 * buffer_size);
    ASSERT_EVENTS_SIZE(0);
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 100010, 500003));
    this->invoke_to_dataIn(0, buffer, context);
    ASSERT_EQ(this->component.m_inRing.get_allocated_size(), buffer_size);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PartialFrameDiscarded(0, 2 * buffer_size);
}

// ----------------------------------------------------------------------
// Helper functions
// ----------------------------------------------------------------------

void FrameAccumulatorTester ::enablePartialFrameTimeout(U32 seconds) {
    // configure() can be called once and the constructor called it with the defaults, so the values it
    // stores are set here; testPartialFrameTimeoutDefaultDisabled checks that configure() stores them
    this->component.m_partialFrameTimeoutEnable = Fw::Enabled::ENABLED;
    this->component.m_partialFrameTimeout = Fw::TimeInterval(seconds, 0);
}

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
