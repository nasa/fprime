// ======================================================================
// \title  FrameAccumulatorTestMain.cpp
// \author thomas-bc
// \brief  cpp file for FrameAccumulator component test main function
// ======================================================================

#include "FrameAccumulatorTester.hpp"
#include "Fw/Test/UnitTest.hpp"
#include "STest/Random/Random.hpp"

TEST(FrameAccumulator, TestFrameDetected) {
    REQUIREMENT("SVC-FRAME-ACCUMULATOR-002");
    Svc::FrameAccumulatorTester tester;
    tester.testFrameDetected();
}

TEST(FrameAccumulator, TestMoreDataNeeded) {
    REQUIREMENT("SVC-FRAME-ACCUMULATOR-001");
    Svc::FrameAccumulatorTester tester;
    tester.testMoreDataNeeded();
}

TEST(FrameAccumulator, TestNoFrameDetected) {
    REQUIREMENT("SVC-FRAME-ACCUMULATOR-001");
    Svc::FrameAccumulatorTester tester;
    tester.testNoFrameDetected();
}

TEST(FrameAccumulator, TestReceiveZeroSizeBuffer) {
    Svc::FrameAccumulatorTester tester;
    tester.testReceiveZeroSizeBuffer();
}

TEST(FrameAccumulator, TestAccumulateTwoBuffers) {
    REQUIREMENT("SVC-FRAME-ACCUMULATOR-001");
    REQUIREMENT("SVC-FRAME-ACCUMULATOR-002");
    REQUIREMENT("SVC-FRAME-ACCUMULATOR-004");
    Svc::FrameAccumulatorTester tester;
    tester.testAccumulateTwoBuffers();
}

TEST(FrameAccumulator, testAccumulateBuffersEmitFrame) {
    REQUIREMENT("SVC-FRAME-ACCUMULATOR-001");
    REQUIREMENT("SVC-FRAME-ACCUMULATOR-002");
    REQUIREMENT("SVC-FRAME-ACCUMULATOR-003");
    REQUIREMENT("SVC-FRAME-ACCUMULATOR-004");
    Svc::FrameAccumulatorTester tester;
    tester.testAccumulateBuffersEmitFrame();
}

TEST(FrameAccumulator, testAccumulateBuffersEmitManyFrames) {
    REQUIREMENT("SVC-FRAME-ACCUMULATOR-001");
    REQUIREMENT("SVC-FRAME-ACCUMULATOR-002");
    REQUIREMENT("SVC-FRAME-ACCUMULATOR-003");
    REQUIREMENT("SVC-FRAME-ACCUMULATOR-004");
    Svc::FrameAccumulatorTester tester;
    tester.testAccumulateBuffersEmitManyFrames();
}

TEST(FrameAccumulator, testBufferReturnDeallocation) {
    Svc::FrameAccumulatorTester tester;
    tester.testBufferReturnDeallocation();
}

TEST(FrameAccumulator, testDropValidFrameWhenAllocationFailsAndRingIsFull) {
    Svc::FrameAccumulatorTester tester;
    tester.testDropValidFrameWhenAllocationFailsAndRingIsFull();
}

TEST(FrameAccumulator, testDetectionErrorHandling) {
    Svc::FrameAccumulatorTester tester;
    tester.testDetectionErrorHandling();
}

TEST(FrameAccumulator, testChecksumFailed) {
    REQUIREMENT("SVC-FRAME-ACCUMULATOR-005");
    Svc::FrameAccumulatorTester tester;
    tester.testChecksumFailed();
}

TEST(FrameAccumulator, testValidFrameAfterChecksumFailed) {
    REQUIREMENT("SVC-FRAME-ACCUMULATOR-002");
    REQUIREMENT("SVC-FRAME-ACCUMULATOR-005");
    Svc::FrameAccumulatorTester tester;
    tester.testValidFrameAfterChecksumFailed();
}

TEST(FrameAccumulator, testContextForwarded) {
    Svc::FrameAccumulatorTester tester;
    tester.testContextForwarded();
}

int main(int argc, char** argv) {
    STest::Random::seed();
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
