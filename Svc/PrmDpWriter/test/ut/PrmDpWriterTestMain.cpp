// ======================================================================
// \title  PrmDpWriterTestMain.cpp
// \author tcanham
// \brief  cpp file for PrmDpWriter component test main function
// ======================================================================

#include "PrmDpWriterTester.hpp"

#include "Fw/Test/UnitTest.hpp"

TEST(Nominal, RequestDp) {
    REQUIREMENT("PRMDPWRITER-001");
    REQUIREMENT("PRMDPWRITER-002");
    Svc::PrmDpWriterTester tester;
    tester.testRequestDp();
}

TEST(Nominal, Chunking) {
    REQUIREMENT("PRMDPWRITER-003");
    Svc::PrmDpWriterTester tester;
    tester.testChunking();
}

TEST(Nominal, MaxWidthRange) {
    REQUIREMENT("PRMDPWRITER-004");
    Svc::PrmDpWriterTester tester;
    tester.testMaxWidthRange();
}

TEST(Nominal, EmptyRange) {
    REQUIREMENT("PRMDPWRITER-002");
    Svc::PrmDpWriterTester tester;
    tester.testEmptyRange();
}

TEST(Nominal, DefaultPriority) {
    REQUIREMENT("PRMDPWRITER-010");
    Svc::PrmDpWriterTester tester;
    tester.testDefaultPriority();
}

TEST(Nominal, CommandedPriority) {
    REQUIREMENT("PRMDPWRITER-010");
    Svc::PrmDpWriterTester tester;
    tester.testCommandedPriority();
}

TEST(Nominal, SliceBoundaries) {
    REQUIREMENT("PRMDPWRITER-013");
    Svc::PrmDpWriterTester tester;
    tester.testSliceBoundaries();
}

TEST(Nominal, PingServicedBetweenSlices) {
    REQUIREMENT("PRMDPWRITER-013");
    Svc::PrmDpWriterTester tester;
    tester.testPingServicedBetweenSlices();
}

TEST(OffNominal, RequestBusyDuringSnapshot) {
    REQUIREMENT("PRMDPWRITER-014");
    Svc::PrmDpWriterTester tester;
    tester.testRequestBusyDuringSnapshot();
}

TEST(OffNominal, ContinuationFailure) {
    REQUIREMENT("PRMDPWRITER-015");
    Svc::PrmDpWriterTester tester;
    tester.testContinuationFailure();
}

TEST(Nominal, Ping) {
    REQUIREMENT("PRMDPWRITER-012");
    Svc::PrmDpWriterTester tester;
    tester.testPing();
}

TEST(OffNominal, CommandsRejectedWhenQueueFull) {
    Svc::PrmDpWriterTester tester;
    tester.testCommandsRejectedWhenQueueFull();
}

TEST(OffNominal, InvalidRange) {
    REQUIREMENT("PRMDPWRITER-005");
    Svc::PrmDpWriterTester tester;
    tester.testInvalidRange();
}

TEST(OffNominal, RangeTooWide) {
    REQUIREMENT("PRMDPWRITER-004");
    Svc::PrmDpWriterTester tester;
    tester.testRangeTooWide();
}

TEST(OffNominal, WidestPossibleRange) {
    REQUIREMENT("PRMDPWRITER-004");
    Svc::PrmDpWriterTester tester;
    tester.testWidestPossibleRange();
}

TEST(Nominal, RangeAtTypeMaximum) {
    REQUIREMENT("PRMDPWRITER-001");
    Svc::PrmDpWriterTester tester;
    tester.testRangeAtTypeMaximum();
}

TEST(OffNominal, BufferFailure) {
    REQUIREMENT("PRMDPWRITER-006");
    Svc::PrmDpWriterTester tester;
    tester.testBufferFailure();
}

TEST(OffNominal, MidStreamBufferFailure) {
    REQUIREMENT("PRMDPWRITER-006");
    REQUIREMENT("PRMDPWRITER-011");
    Svc::PrmDpWriterTester tester;
    tester.testMidStreamBufferFailure();
}

TEST(OffNominal, RecordTooLarge) {
    REQUIREMENT("PRMDPWRITER-007");
    Svc::PrmDpWriterTester tester;
    tester.testRecordTooLarge();
}

TEST(OffNominal, RecordTooLargeThrottle) {
    REQUIREMENT("PRMDPWRITER-007");
    Svc::PrmDpWriterTester tester;
    tester.testRecordTooLargeThrottle();
}

TEST(Nominal, ClearEventThrottle) {
    REQUIREMENT("PRMDPWRITER-009");
    Svc::PrmDpWriterTester tester;
    tester.testClearEventThrottle();
}

TEST(OffNominal, NotConfigured) {
    REQUIREMENT("PRMDPWRITER-008");
    Svc::PrmDpWriterTester tester;
    tester.testNotConfigured();
}

TEST(OffNominal, NotConfiguredGetPrmUnconnected) {
    REQUIREMENT("PRMDPWRITER-008");
    // Leave getPrm unconnected
    Svc::PrmDpWriterTester tester(false, true, true);
    tester.testNotConfiguredGetPrmUnconnected();
}

TEST(OffNominal, NotConfiguredProductGetOutUnconnected) {
    REQUIREMENT("PRMDPWRITER-008");
    // Leave productGetOut unconnected
    Svc::PrmDpWriterTester tester(true, false, true);
    tester.testNotConfiguredProductGetOutUnconnected();
}

TEST(OffNominal, NotConfiguredProductSendOutUnconnected) {
    REQUIREMENT("PRMDPWRITER-008");
    // Leave productSendOut unconnected
    Svc::PrmDpWriterTester tester(true, true, false);
    tester.testNotConfiguredProductSendOutUnconnected();
}

TEST(OffNominal, NotConfiguredPrecedence) {
    REQUIREMENT("PRMDPWRITER-008");
    // Leave every port unconnected and never call configureDp(), so all four preconditions fail
    Svc::PrmDpWriterTester tester(false, false, false);
    tester.testNotConfiguredPrecedence();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
