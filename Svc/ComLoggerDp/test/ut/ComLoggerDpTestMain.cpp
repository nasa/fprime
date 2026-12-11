// ======================================================================
// \title  ComLoggerDpTestMain.cpp
// \author tcanham
// \brief  cpp file for ComLoggerDp component test main function
// ======================================================================

#include "ComLoggerDpTester.hpp"
#include "Fw/Test/UnitTest.hpp"

TEST(Nominal, ComLogging) {
    REQUIREMENT("SVC-COMLOGGERDP-001");
    Svc::ComLoggerDpTester tester;
    tester.testComLogging();
}

TEST(Nominal, StartComDp) {
    REQUIREMENT("SVC-COMLOGGERDP-002");
    Svc::ComLoggerDpTester tester;
    tester.testStartComDp();
}

TEST(Nominal, StopComDp) {
    REQUIREMENT("SVC-COMLOGGERDP-003");
    Svc::ComLoggerDpTester tester;
    tester.testStopComDp();
}

TEST(Nominal, UpdatePriority) {
    REQUIREMENT("SVC-COMLOGGERDP-004");
    Svc::ComLoggerDpTester tester;
    tester.testUpdatePriority();
}

// Test ping functionality
TEST(Nominal, Ping) {
    Svc::ComLoggerDpTester tester;
    tester.testPing();
}

// Test container fill behavior
TEST(Nominal, ContainerFill) {
    REQUIREMENT("SVC-COMLOGGERDP-001");
    Svc::ComLoggerDpTester tester;
    tester.testContainerFill();
}

TEST(OffNominal, AllocationFailure) {
    Svc::ComLoggerDpTester tester;
    tester.testAllocationFailure();
}

// Test validation failure via port
TEST(OffNominal, PortValidationFailure) {
    REQUIREMENT("SVC-COMLOGGERDP-002");
    Svc::ComLoggerDpTester tester;
    tester.testPortValidationFailure();
}

// Test telemetry functionality
TEST(Nominal, Telemetry) {
    Svc::ComLoggerDpTester tester;
    tester.testTelemetry();
}

// Test priority is preserved when starting from disabled state
TEST(Nominal, PriorityPreserved) {
    REQUIREMENT("SVC-COMLOGGERDP-002");
    REQUIREMENT("SVC-COMLOGGERDP-004");
    Svc::ComLoggerDpTester tester;
    tester.testPriorityPreserved();
}

// Test starting recording via port
TEST(Nominal, StartRecordingPort) {
    REQUIREMENT("SVC-COMLOGGERDP-002");
    Svc::ComLoggerDpTester tester;
    tester.testStartRecordingPort();
}

// Test stopping recording via port
TEST(Nominal, StopRecordingPort) {
    REQUIREMENT("SVC-COMLOGGERDP-003");
    Svc::ComLoggerDpTester tester;
    tester.testStopRecordingPort();
}

// Test clearing counters
TEST(Nominal, ClearCounters) {
    Svc::ComLoggerDpTester tester;
    tester.testClearCounters();
}

// Test buffer overflow handling
TEST(Nominal, BufferOverflow) {
    Svc::ComLoggerDpTester tester;
    tester.testBufferOverflow();
}

// Test DpBufferError event throttling
TEST(OffNominal, DpBufferErrorThrottling) {
    Svc::ComLoggerDpTester tester;
    tester.testDpBufferErrorThrottling();
}

// Test UpdatePriority when not recording
TEST(EdgeCases, UpdatePriorityNotRecording) {
    REQUIREMENT("SVC-COMLOGGERDP-004");
    Svc::ComLoggerDpTester tester;
    tester.testUpdatePriorityNotRecording();
}

// Test UpdatePriority when no container allocated
TEST(EdgeCases, UpdatePriorityNoContainer) {
    REQUIREMENT("SVC-COMLOGGERDP-004");
    Svc::ComLoggerDpTester tester;
    tester.testUpdatePriorityNoContainer();
}

// Test data product format validation (sentry + ComBuffer structure)
TEST(Nominal, DataProductFormat) {
    REQUIREMENT("SVC-COMLOGGERDP-001");
    Svc::ComLoggerDpTester tester;
    tester.testDataProductFormat();
}

// Test configure() with enabled=true
TEST(Nominal, ConfigureEnabled) {
    REQUIREMENT("SVC-COMLOGGERDP-005");
    Svc::ComLoggerDpTester tester;
    tester.testConfigureEnabled();
}

// Test reconfiguring while already recording with partial container
TEST(Nominal, ReconfigureWithPartialContainer) {
    REQUIREMENT("SVC-COMLOGGERDP-005");
    Svc::ComLoggerDpTester tester;
    tester.testReconfigureWithPartialContainer();
}

// Test packet too large to fit in container
TEST(OffNominal, PacketTooLarge) {
    Svc::ComLoggerDpTester tester;
    tester.testPacketTooLarge();
}

// Test container overflow with partial send and retry
TEST(Nominal, ContainerOverflowRetry) {
    REQUIREMENT("SVC-COMLOGGERDP-001");
    Svc::ComLoggerDpTester tester;
    tester.testContainerOverflowRetry();
}

// Test CLEAR_COUNTERS command functionality
TEST(Nominal, SerializationFailureCounter) {
    Svc::ComLoggerDpTester tester;
    tester.testSerializationFailureCounter();
}

// Test auto-flush after timeout with no new packets
TEST(Nominal, AutoFlush) {
    Svc::ComLoggerDpTester tester;
    tester.testAutoFlush();
}

// Test auto-flush counter resets on packet arrival
TEST(Nominal, AutoFlushResetOnPacket) {
    Svc::ComLoggerDpTester tester;
    tester.testAutoFlushResetOnPacket();
}

// Test auto-flush does not occur when disabled
TEST(Nominal, AutoFlushDisabled) {
    Svc::ComLoggerDpTester tester;
    tester.testAutoFlushDisabled();
}

// Test packetsPerContainer validation rejects excessive values
TEST(OffNominal, PacketsPerContainerTooLarge) {
    REQUIREMENT("SVC-COMLOGGERDP-002");
    Svc::ComLoggerDpTester tester;
    tester.testPacketsPerContainerTooLarge();
}

// Test stopping when already stopped is idempotent
TEST(EdgeCases, StopWhenAlreadyStopped) {
    REQUIREMENT("SVC-COMLOGGERDP-003");
    Svc::ComLoggerDpTester tester;
    tester.testStopWhenAlreadyStopped();
}

// Test sending ComBuffer when logging is disabled
TEST(EdgeCases, ComBufferWhenDisabled) {
    REQUIREMENT("SVC-COMLOGGERDP-005");
    Svc::ComLoggerDpTester tester;
    tester.testComBufferWhenDisabled();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
