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

TEST(Nominal, Ping) {
    Svc::PrmDpWriterTester tester;
    tester.testPing();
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

TEST(OffNominal, BufferFailure) {
    REQUIREMENT("PRMDPWRITER-006");
    Svc::PrmDpWriterTester tester;
    tester.testBufferFailure();
}

TEST(OffNominal, MidStreamBufferFailure) {
    REQUIREMENT("PRMDPWRITER-006");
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

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
