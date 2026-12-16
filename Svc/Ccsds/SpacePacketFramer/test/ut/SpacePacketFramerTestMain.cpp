// ======================================================================
// \title  SpacePacketFramerTestMain.cpp
// \author thomas-bc
// \brief  cpp file for SpacePacketFramer component test main function
// ======================================================================

#include "Fw/Test/UnitTest.hpp"
#include "STest/Random/Random.hpp"
#include "SpacePacketFramerTester.hpp"

TEST(SpacePacketFramer, testComStatusPassthrough) {
    REQUIREMENT("SPF-001");
    Svc::Ccsds::SpacePacketFramerTester tester;
    tester.testComStatusPassthrough();
}

TEST(SpacePacketFramer, testDataReturnPassthrough) {
    REQUIREMENT("SPF-006");
    Svc::Ccsds::SpacePacketFramerTester tester;
    tester.testDataReturnPassthrough();
}

TEST(SpacePacketFramer, testNominalFraming) {
    REQUIREMENT("SPF-002");
    REQUIREMENT("SPF-003");
    REQUIREMENT("SPF-004");
    REQUIREMENT("SPF-005");
    REQUIREMENT("SPF-007");
    REQUIREMENT("SPF-008");
    REQUIREMENT("SPF-009");
    REQUIREMENT("SPF-010");
    Svc::Ccsds::SpacePacketFramerTester tester;
    tester.testNominalFraming();
}

TEST(SpacePacketFramer, OversizedAllocatorBufferIsTrimmed) {
    REQUIREMENT("SPF-005");
    Svc::Ccsds::SpacePacketFramerTester tester;
    tester.testOversizedAllocatorBufferIsTrimmed();
}

TEST(SpacePacketFramer, InvalidAllocationEmitsComStatus) {
    REQUIREMENT("SPF-011");
    Svc::Ccsds::SpacePacketFramerTester tester;
    tester.testInvalidAllocationEmitsComStatus();
}

TEST(SpacePacketFramer, UndersizedAllocationEmitsComStatus) {
    REQUIREMENT("SPF-011");
    Svc::Ccsds::SpacePacketFramerTester tester;
    tester.testUndersizedAllocationEmitsComStatus();
}

TEST(SpacePacketFramer, DataSizeLimits) {
    COMMENT("Frame payloads of 1 byte and of 65535 bytes, the smallest and largest packet data fields.");
    REQUIREMENT("SPF-004");
    REQUIREMENT("SPF-010");
    Svc::Ccsds::SpacePacketFramerTester tester;
    tester.testDataSizeLimits();
}

TEST(SpacePacketFramer, DataSizePastLimits) {
    COMMENT("Framing a payload of 0 bytes or of 65536 bytes asserts.");
    Svc::Ccsds::SpacePacketFramerTester tester;
    tester.testDataSizePastLimits();
}

TEST(SpacePacketFramer, ApidLimits) {
    COMMENT("Frame with APID 0x7FF, the largest 11-bit APID; APID 0x800 asserts.");
    REQUIREMENT("SPF-004");
    Svc::Ccsds::SpacePacketFramerTester tester;
    tester.testApidLimits();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    STest::Random::seed();
    return RUN_ALL_TESTS();
}
