// ----------------------------------------------------------------------
// Main.cpp
// ----------------------------------------------------------------------

#include "FileDownlinkTester.hpp"
#include "Fw/Test/UnitTest.hpp"
#include "STest/Random/Random.hpp"

TEST(FileDownlink, Downlink) {
    REQUIREMENT("FD-002");
    Svc::FileDownlinkTester tester;
    tester.downlink();
}

TEST(FileDownlink, FileOpenError) {
    Svc::FileDownlinkTester tester;
    tester.fileOpenError();
}

TEST(FileDownlink, CancelDownlink) {
    REQUIREMENT("FD-002");
    Svc::FileDownlinkTester tester;
    tester.cancelDownlink();
}

TEST(FileDownlink, CancelInIdleMode) {
    Svc::FileDownlinkTester tester;
    tester.cancelInIdleMode();
}

TEST(FileDownlink, DownlinkPartial) {
    REQUIREMENT("FD-002");
    Svc::FileDownlinkTester tester;
    tester.downlinkPartial();
}

TEST(FileDownlink, DownlinkPartialOffsetLengthOverflow) {
    REQUIREMENT("FD-002");
    Svc::FileDownlinkTester tester;
    tester.downlinkPartialOffsetLengthOverflow();
}

TEST(FileDownlink, SendDataPacketRejectsExhaustedRange) {
    REQUIREMENT("FD-002");
    Svc::FileDownlinkTester tester;
    tester.sendDataPacketRejectsExhaustedRange();
}

TEST(FileDownlink, SendFilePort) {
    REQUIREMENT("FD-001");
    REQUIREMENT("FD-002");
    REQUIREMENT("FD-003");
    Svc::FileDownlinkTester tester;
    tester.sendFilePort();
}

TEST(FileDownlink, SourceOutOfSandbox) {
    Svc::FileDownlinkTester tester;
    tester.sourceOutOfSandbox();
}

TEST(FileDownlink, ZeroSizeFile) {
    REQUIREMENT("FD-004");
    Svc::FileDownlinkTester tester;
    tester.zeroSizeFile();
}

TEST(FileDownlink, ConfiguredPacketSize) {
    REQUIREMENT("FD-002");
    const U32 packetSize = 64;
    Svc::FileDownlinkTester tester(packetSize);
    tester.downlinkConfiguredPacketSize(packetSize);
}

TEST(FileDownlink, StartPacketTooLarge) {
    // Holds the start packet of short file names only
    const U32 packetSize = 32;
    Svc::FileDownlinkTester tester(packetSize);
    tester.startPacketTooLarge();
}

TEST(FileDownlink, StartPacketBoundary) {
    const U32 packetSize = Svc::FileDownlinkTester::startPacketSize("source.bin", "dest.bin");
    Svc::FileDownlinkTester tester(packetSize);
    tester.startPacketBoundary(packetSize);
}

TEST(FileDownlinkRules, Random) {
    COMMENT("Random dispatch of the Downlink rules against a shadow model");
    REQUIREMENT("FD-001");
    REQUIREMENT("FD-002");
    REQUIREMENT("FD-003");
    REQUIREMENT("FD-004");
    STest::Random::seed();
    Svc::FileDownlinkTester tester;
    tester.runRandomRules(20000);
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
