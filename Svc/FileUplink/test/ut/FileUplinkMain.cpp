// ----------------------------------------------------------------------
// Main.cpp
// ----------------------------------------------------------------------

#include "FileUplinkTester.hpp"
#include "Fw/Test/UnitTest.hpp"
#include "STest/Random/Random.hpp"

TEST(FileUplink, SendFile) {
    REQUIREMENT("FPRIME-FU-001");
    REQUIREMENT("FPRIME-FU-002");
    Svc::FileUplinkTester tester;
    tester.sendFile();
}

TEST(FileUplink, BadChecksum) {
    REQUIREMENT("FPRIME-FU-001");
    Svc::FileUplinkTester tester;
    tester.badChecksum();
}

TEST(FileUplink, FileIncomplete) {
    REQUIREMENT("FPRIME-FU-001");
    REQUIREMENT("FPRIME-FU-003");
    Svc::FileUplinkTester tester;
    tester.fileIncomplete();
}

TEST(FileUplink, PacketsReversedAndRepeated) {
    REQUIREMENT("FPRIME-FU-001");
    REQUIREMENT("FPRIME-FU-003");
    Svc::FileUplinkTester tester;
    tester.packetsReversedAndRepeated();
}

TEST(FileUplink, TooManyRanges) {
    REQUIREMENT("FPRIME-FU-001");
    REQUIREMENT("FPRIME-FU-003");
    Svc::FileUplinkTester tester;
    tester.tooManyRanges();
}

TEST(FileUplink, PacketOffsetAboveI32Range) {
    REQUIREMENT("FPRIME-FU-001");
    Svc::FileUplinkTester tester;
    tester.packetOffsetAboveI32Range();
}

TEST(FileUplink, FileOpenError) {
    REQUIREMENT("FPRIME-FU-001");
    Svc::FileUplinkTester tester;
    tester.fileOpenError();
}

TEST(FileUplink, FileWriteError) {
    REQUIREMENT("FPRIME-FU-001");
    Svc::FileUplinkTester tester;
    tester.fileWriteError();
}

TEST(FileUplink, StartPacketInDataMode) {
    REQUIREMENT("FPRIME-FU-001");
    Svc::FileUplinkTester tester;
    tester.startPacketInDataMode();
}

TEST(FileUplink, DataPacketInStartMode) {
    REQUIREMENT("FPRIME-FU-001");
    Svc::FileUplinkTester tester;
    tester.dataPacketInStartMode();
}

TEST(FileUplink, EndPacketInStartMode) {
    REQUIREMENT("FPRIME-FU-001");
    Svc::FileUplinkTester tester;
    tester.endPacketInStartMode();
}

TEST(FileUplink, PacketOutOfBounds) {
    REQUIREMENT("FPRIME-FU-001");
    Svc::FileUplinkTester tester;
    tester.packetOutOfBounds();
}

TEST(FileUplink, PacketOutOfOrder) {
    REQUIREMENT("FPRIME-FU-001");
    Svc::FileUplinkTester tester;
    tester.packetOutOfOrder();
}

TEST(FileUplink, PacketDuplicated) {
    REQUIREMENT("FPRIME-FU-001");
    Svc::FileUplinkTester tester;
    tester.packetDuplicated();
}

TEST(FileUplink, PacketDuplicateThrottleCleared) {
    REQUIREMENT("FPRIME-FU-001");
    Svc::FileUplinkTester tester;
    tester.packetDuplicateThrottleCleared();
}

TEST(FileUplink, CancelPacketInStartMode) {
    REQUIREMENT("FPRIME-FU-001");
    Svc::FileUplinkTester tester;
    tester.cancelPacketInStartMode();
}

TEST(FileUplink, CancelPacketInDataMode) {
    REQUIREMENT("FPRIME-FU-001");
    Svc::FileUplinkTester tester;
    tester.cancelPacketInDataMode();
}

TEST(FileUplink, TooShortPacket) {
    REQUIREMENT("FPRIME-FU-001");
    Svc::FileUplinkTester tester;
    tester.tooShortPacket();
}

TEST(FileUplink, DescriptorOnlyPacket) {
    REQUIREMENT("FPRIME-FU-001");
    Svc::FileUplinkTester tester;
    tester.descriptorOnlyPacket();
}

TEST(FileUplink, TruncatedBodyPacket) {
    REQUIREMENT("FPRIME-FU-001");
    Svc::FileUplinkTester tester;
    tester.truncatedBodyPacket();
}

TEST(FileUplinkRules, Random) {
    COMMENT("Random dispatch of the Uplink rules against a shadow model of the receive mode and of the file");
    REQUIREMENT("FPRIME-FU-001");
    REQUIREMENT("FPRIME-FU-002");
    REQUIREMENT("FPRIME-FU-003");
    STest::Random::seed();
    Svc::FileUplinkTester tester;
    tester.runRandomRules(20000);
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
