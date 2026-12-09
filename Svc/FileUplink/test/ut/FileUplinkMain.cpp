// ----------------------------------------------------------------------
// Main.cpp
// ----------------------------------------------------------------------

#include "FileUplinkTester.hpp"

TEST(FileUplink, SendFile) {
    Svc::FileUplinkTester tester;
    tester.sendFile();
}

TEST(FileUplink, BadChecksum) {
    Svc::FileUplinkTester tester;
    tester.badChecksum();
}

TEST(FileUplink, FileOpenError) {
    Svc::FileUplinkTester tester;
    tester.fileOpenError();
}

TEST(FileUplink, PacketOffsetBeyondSignedRange) {
    Svc::FileUplinkTester tester;
    tester.packetOffsetBeyondSignedRange();
}

TEST(FileUplink, FileWriteError) {
    Svc::FileUplinkTester tester;
    tester.fileWriteError();
}

TEST(FileUplink, StartPacketInDataMode) {
    Svc::FileUplinkTester tester;
    tester.startPacketInDataMode();
}

TEST(FileUplink, DataPacketInStartMode) {
    Svc::FileUplinkTester tester;
    tester.dataPacketInStartMode();
}

TEST(FileUplink, EndPacketInStartMode) {
    Svc::FileUplinkTester tester;
    tester.endPacketInStartMode();
}

TEST(FileUplink, PacketOutOfBounds) {
    Svc::FileUplinkTester tester;
    tester.packetOutOfBounds();
}

TEST(FileUplink, PacketOutOfOrder) {
    Svc::FileUplinkTester tester;
    tester.packetOutOfOrder();
}

TEST(FileUplink, PacketDuplicated) {
    Svc::FileUplinkTester tester;
    tester.packetDuplicated();
}

TEST(FileUplink, CancelPacketInStartMode) {
    Svc::FileUplinkTester tester;
    tester.cancelPacketInStartMode();
}

TEST(FileUplink, CancelPacketInDataMode) {
    Svc::FileUplinkTester tester;
    tester.cancelPacketInDataMode();
}

TEST(FileUplink, TooShortPacket) {
    Svc::FileUplinkTester tester;
    tester.tooShortPacket();
}

TEST(FileUplink, DescriptorOnlyPacket) {
    Svc::FileUplinkTester tester;
    tester.descriptorOnlyPacket();
}

TEST(FileUplink, TruncatedBodyPacket) {
    Svc::FileUplinkTester tester;
    tester.truncatedBodyPacket();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
