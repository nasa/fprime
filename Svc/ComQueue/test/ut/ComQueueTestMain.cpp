// ----------------------------------------------------------------------
// TestMain.cpp
// ----------------------------------------------------------------------

#include "ComQueueTester.hpp"
#include "Fw/Test/UnitTest.hpp"

TEST(Nominal, Send) {
    REQUIREMENT("SVC-COMQUEUE-010");
    REQUIREMENT("SVC-COMQUEUE-001");
    REQUIREMENT("SVC-COMQUEUE-002");
    Svc::ComQueueTester tester;
    tester.testQueueSend();
}

TEST(Nominal, Flush) {
    REQUIREMENT("SVC-COMQUEUE-011");
    Svc::ComQueueTester tester;
    tester.testQueueFlush();
}

TEST(OffNominal, FlushInvalidIndex) {
    REQUIREMENT("SVC-COMQUEUE-011");
    Svc::ComQueueTester tester;
    tester.testQueueFlushInvalidIndex();
}

TEST(Nominal, FlushAll) {
    REQUIREMENT("SVC-COMQUEUE-011");
    Svc::ComQueueTester tester;
    tester.testQueueFlushAll();
}

TEST(Nominal, Pause) {
    REQUIREMENT("SVC-COMQUEUE-003");
    Svc::ComQueueTester tester;
    tester.testQueuePause();
}

TEST(Nominal, Priority) {
    REQUIREMENT("SVC-COMQUEUE-008");
    REQUIREMENT("SVC-COMQUEUE-005");
    Svc::ComQueueTester tester;
    tester.testPrioritySend();
}

TEST(Nominal, ExternalQueueOverflow) {
    REQUIREMENT("SVC-COMQUEUE-006");
    REQUIREMENT("SVC-COMQUEUE-007");
    REQUIREMENT("SVC-COMQUEUE-009");
    Svc::ComQueueTester tester;
    tester.testExternalQueueOverflow();
}

TEST(Nominal, InternalQueueOverflow) {
    REQUIREMENT("SVC-COMQUEUE-010");
    Svc::ComQueueTester tester;
    tester.testInternalQueueOverflow();
}

TEST(OffNominal, ComPacketAsyncIngressDrop) {
    REQUIREMENT("SVC-COMQUEUE-013");
    COMMENT("Count rejected ComBuffer ingress packets and report them after an async run drop.");
    Svc::ComQueueTester tester;
    tester.testComPacketAsyncIngressDrop();
}

TEST(OffNominal, BufferAsyncIngressDrop) {
    REQUIREMENT("SVC-COMQUEUE-013");
    COMMENT("Count rejected Buffer ingress messages and return rejected buffers to the sender.");
    Svc::ComQueueTester tester;
    tester.testBufferAsyncIngressDrop();
}

TEST(OffNominal, ConcurrentComAsyncIngressDrop) {
    REQUIREMENT("SVC-COMQUEUE-013");
    COMMENT("Verify concurrent ComBuffer ingress drop counts from multiple producer tasks.");
    Svc::ComQueueTester tester;
    tester.testConcurrentComAsyncIngressDrop();
}

TEST(OffNominal, FifoDropNewestAccounting) {
    REQUIREMENT("SVC-COMQUEUE-013");
    COMMENT("Count managed queue DROP_NEWEST overflows without inflating ingress counters.");
    Svc::ComQueueTester tester;
    tester.testFifoDropNewestAccounting();
}

TEST(OffNominal, FifoDropOldestAccounting) {
    REQUIREMENT("SVC-COMQUEUE-013");
    COMMENT("Count managed queue DROP_OLDEST replacements and return displaced buffers.");
    Svc::ComQueueTester tester;
    tester.testFifoDropOldestAccounting();
}

TEST(Nominal, DepthZeroQueue) {
    REQUIREMENT("SVC-COMQUEUE-012");
    Svc::ComQueueTester tester;
    tester.testDepthZeroQueue();
}

TEST(Nominal, SetEnabledParameter) {
    REQUIREMENT("SVC-COMQUEUE-014");
    REQUIREMENT("SVC-COMQUEUE-015");
    Svc::ComQueueTester tester;
    tester.testSetEnabledParameter();
}

TEST(Nominal, DisableRetainsQueuedData) {
    REQUIREMENT("SVC-COMQUEUE-014");
    REQUIREMENT("SVC-COMQUEUE-015");
    Svc::ComQueueTester tester;
    tester.testDisableRetainsQueuedData();
}

TEST(Nominal, LoadDisabledParameter) {
    REQUIREMENT("SVC-COMQUEUE-014");
    REQUIREMENT("SVC-COMQUEUE-016");
    Svc::ComQueueTester tester;
    tester.testLoadDisabledParameter();
}

TEST(Nominal, DisabledIgnoresQueueConfiguration) {
    REQUIREMENT("SVC-COMQUEUE-014");
    Svc::ComQueueTester tester;
    tester.testDisabledIgnoresQueueConfiguration();
}

TEST(OffNominal, AllQueuesDisabled) {
    REQUIREMENT("SVC-COMQUEUE-012");
    Svc::ComQueueTester tester;
    tester.testAllQueuesDisabled();
}

TEST(Nominal, ReadyFirst) {
    REQUIREMENT("SVC-COMQUEUE-002");
    Svc::ComQueueTester tester;
    tester.testReadyFirst();
}

TEST(Nominal, ContextData) {
    Svc::ComQueueTester tester;
    tester.testContextData();
}

TEST(QueueModes, FIFOMode) {
    Svc::ComQueueTester tester;
    tester.testFIFOMode();
}

TEST(QueueModes, LIFOMode) {
    Svc::ComQueueTester tester;
    tester.testLIFOMode();
}

TEST(OverflowModes, DropNewest) {
    REQUIREMENT("SVC-COMQUEUE-007");
    Svc::ComQueueTester tester;
    tester.testDropNewestMode();
}

TEST(OverflowModes, DropOldest) {
    REQUIREMENT("SVC-COMQUEUE-007");
    Svc::ComQueueTester tester;
    tester.testDropOldestMode();
}

TEST(CombinedModes, LIFOWithDropOldest) {
    Svc::ComQueueTester tester;
    tester.testLIFOWithDropOldest();
}

TEST(BufferQueueModes, FIFOMode) {
    Svc::ComQueueTester tester;
    tester.testBufferQueueFIFOMode();
}

TEST(BufferQueueModes, LIFOMode) {
    Svc::ComQueueTester tester;
    tester.testBufferQueueLIFOMode();
}

TEST(BufferQueueOverflowModes, DropOldest) {
    REQUIREMENT("SVC-COMQUEUE-007");
    Svc::ComQueueTester tester;
    tester.testBufferQueueDropOldestMode();
}

TEST(Commands, SetQueuePriority) {
    REQUIREMENT("SVC-COMQUEUE-005");
    Svc::ComQueueTester tester;
    tester.testSetQueuePriorityCommand();
}

TEST(Commands, SetQueuePriorityInvalidIndex) {
    Svc::ComQueueTester tester;
    tester.testSetQueuePriorityInvalidIndex();
}

TEST(Commands, SetQueuePriorityInvalidBufferIndex) {
    Svc::ComQueueTester tester;
    tester.testSetQueuePriorityInvalidBufferIndex();
}

TEST(Commands, SetQueuePriorityNegativeIndex) {
    Svc::ComQueueTester tester;
    tester.testSetQueuePriorityNegativeIndex();
}

TEST(Commands, SetQueuePriorityInvalidPriority) {
    Svc::ComQueueTester tester;
    tester.testSetQueuePriorityInvalidPriority();
}

TEST(Commands, SetQueuePriorityNegativePriority) {
    Svc::ComQueueTester tester;
    tester.testSetQueuePriorityNegativePriority();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
