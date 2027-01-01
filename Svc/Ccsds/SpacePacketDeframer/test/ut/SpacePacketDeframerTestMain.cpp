// ======================================================================
// \title  SpacePacketDeframerTestMain.cpp
// \author thomas-bc
// \brief  cpp file for SpacePacketDeframer component test main function
// ======================================================================

#include "Fw/Test/UnitTest.hpp"
#include "STest/Random/Random.hpp"
#include "SpacePacketDeframerTester.hpp"

TEST(SpacePacketDeframer, testDataReturnPassthrough) {
    REQUIREMENT("SVC-CCSDS-SPD-006");
    Svc::Ccsds::SpacePacketDeframerTester tester;
    tester.testDataReturnPassthrough();
}

TEST(SpacePacketDeframer, testNominalDeframing) {
    REQUIREMENT("SVC-CCSDS-SPD-001");
    REQUIREMENT("SVC-CCSDS-SPD-002");
    REQUIREMENT("SVC-CCSDS-SPD-004");
    REQUIREMENT("SVC-CCSDS-SPD-005");
    REQUIREMENT("SVC-CCSDS-SPD-007");
    Svc::Ccsds::SpacePacketDeframerTester tester;
    tester.testNominalDeframing();
}

TEST(SpacePacketDeframer, testDeframingIncorrectLength) {
    REQUIREMENT("SVC-CCSDS-SPD-011");
    REQUIREMENT("SVC-CCSDS-SPD-003");
    REQUIREMENT("SVC-CCSDS-SPD-009");
    Svc::Ccsds::SpacePacketDeframerTester tester;
    tester.testDeframingIncorrectLength();
}

TEST(SpacePacketDeframer, testPacketDataLengthMaxU16Overflow) {
    REQUIREMENT("SVC-CCSDS-SPD-011");
    REQUIREMENT("SVC-CCSDS-SPD-003");
    REQUIREMENT("SVC-CCSDS-SPD-009");
    Svc::Ccsds::SpacePacketDeframerTester tester;
    tester.testPacketDataLengthMaxU16Overflow();
}

// ----------------------------------------------------------------------
// Tests for graceful handling of undersized buffers
// ----------------------------------------------------------------------

TEST(SpacePacketDeframer, testBufferExactlyHeaderSize) {
    REQUIREMENT("SVC-CCSDS-SPD-011");
    REQUIREMENT("SVC-CCSDS-SPD-003");
    Svc::Ccsds::SpacePacketDeframerTester tester;
    tester.testBufferExactlyHeaderSize();
}

TEST(SpacePacketDeframer, testBufferSmallerThanHeaderSize) {
    REQUIREMENT("SVC-CCSDS-SPD-011");
    REQUIREMENT("SVC-CCSDS-SPD-003");
    Svc::Ccsds::SpacePacketDeframerTester tester;
    tester.testBufferSmallerThanHeaderSize();
}

TEST(SpacePacketDeframer, testBufferSingleByte) {
    REQUIREMENT("SVC-CCSDS-SPD-011");
    REQUIREMENT("SVC-CCSDS-SPD-003");
    Svc::Ccsds::SpacePacketDeframerTester tester;
    tester.testBufferSingleByte();
}

TEST(SpacePacketDeframer, testInvalidPacketIdentificationControlFields) {
    REQUIREMENT("SVC-CCSDS-SPD-011");
    REQUIREMENT("SVC-CCSDS-SPD-010");
    Svc::Ccsds::SpacePacketDeframerTester tester;
    tester.testInvalidPacketIdentificationControlFields();
}

TEST(SpacePacketDeframer, testCommandPacketTypeAccepted) {
    REQUIREMENT("SVC-CCSDS-SPD-001");
    Svc::Ccsds::SpacePacketDeframerTester tester;
    tester.testCommandPacketTypeAccepted();
}

TEST(SpacePacketDeframer, testSecondaryHeaderFlagAccepted) {
    REQUIREMENT("SVC-CCSDS-SPD-001");
    Svc::Ccsds::SpacePacketDeframerTester tester;
    tester.testSecondaryHeaderFlagAccepted();
}

TEST(SpacePacketDeframer, testSequenceFlagsAccepted) {
    REQUIREMENT("SVC-CCSDS-SPD-001");
    Svc::Ccsds::SpacePacketDeframerTester tester;
    tester.testSequenceFlagsAccepted();
}

TEST(SpacePacketDeframer, testSeqCountValidationUnconnected) {
    COMMENT("Packets are deframed without sequence count validation when validateApidSeqCount is not connected");
    Svc::Ccsds::SpacePacketDeframerTester tester;
    tester.testSeqCountValidationUnconnected();
}

TEST(SpacePacketDeframer, testSeqCountValidationEachPacket) {
    REQUIREMENT("SVC-CCSDS-SPD-007");
    REQUIREMENT("SVC-CCSDS-SPD-008");
    Svc::Ccsds::SpacePacketDeframerTester tester;
    tester.testSeqCountValidationEachPacket();
}

TEST(SpacePacketDeframer, testIdlePacketDiscarded) {
    REQUIREMENT("SVC-CCSDS-SPD-012");
    Svc::Ccsds::SpacePacketDeframerTester tester;
    tester.testIdlePacketDiscarded();
}

TEST(SpacePacketDeframer, testIdlePacketInvalidLength) {
    COMMENT("An Idle Packet whose length does not fit in the buffer is reported as InvalidLength.");
    REQUIREMENT("SVC-CCSDS-SPD-009");
    REQUIREMENT("SVC-CCSDS-SPD-012");
    Svc::Ccsds::SpacePacketDeframerTester tester;
    tester.testIdlePacketInvalidLength();
}

int main(int argc, char** argv) {
    STest::Random::seed();
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
