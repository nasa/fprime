// ======================================================================
// \title  TcDeframerTestMain.cpp
// \author thomas-bc
// \brief  cpp file for TcDeframer component test main function
// ======================================================================

#include "Fw/Test/UnitTest.hpp"
#include "STest/Random/Random.hpp"
#include "TcDeframerTester.hpp"

TEST(TcDeframer, testDataReturn) {
    Svc::Ccsds::TcDeframerTester tester;
    tester.testDataReturn();
}

TEST(TcDeframer, testNominalDeframing) {
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-001");
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-002");
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-003");
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-004");
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-009");
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-011");
    Svc::Ccsds::TcDeframerTester tester;
    tester.testNominalDeframing();
}

TEST(TcDeframer, testInvalidScId) {
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-002");
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-005");
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-010");
    Svc::Ccsds::TcDeframerTester tester;
    tester.testInvalidScId();
}

TEST(TcDeframer, testInvalidVcId) {
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-004");
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-007");
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-010");
    Svc::Ccsds::TcDeframerTester tester;
    tester.testInvalidVcId();
}

TEST(TcDeframer, testInvalidLengthToken) {
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-002");
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-006");
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-010");
    Svc::Ccsds::TcDeframerTester tester;
    tester.testInvalidLengthToken();
}

TEST(TcDeframer, testFrameTooShort) {
    COMMENT("A buffer of header plus trailer size or less is dropped with InvalidPacket and an error notification.");
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-002");
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-010");
    Svc::Ccsds::TcDeframerTester tester;
    tester.testFrameTooShort();
}

TEST(TcDeframer, testInvalidCrc) {
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-002");
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-008");
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-010");
    Svc::Ccsds::TcDeframerTester tester;
    tester.testInvalidCrc();
}

TEST(TcDeframer, testInvalidTfvn) {
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-002");
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-010");
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-013");
    Svc::Ccsds::TcDeframerTester tester;
    tester.testInvalidTfvn();
}

TEST(TcDeframer, testControlCommandFrame) {
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-010");
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-014");
    Svc::Ccsds::TcDeframerTester tester;
    tester.testControlCommandFrame();
}

TEST(TcDeframer, testEmptyDataField) {
    COMMENT("A frame whose Frame Length leaves no data field is dropped with InvalidFrameLength.");
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-002");
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-006");
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-010");
    Svc::Ccsds::TcDeframerTester tester;
    tester.testEmptyDataField();
}

TEST(TcDeframer, testCheckPrecedence) {
    COMMENT("Version number is checked before spacecraft ID; VCID and CRC before the control command flag.");
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-002");
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-013");
    REQUIREMENT("SVC-CCSDS-TC-DEFRAMER-014");
    Svc::Ccsds::TcDeframerTester tester;
    tester.testCheckPrecedence();
}

int main(int argc, char** argv) {
    STest::Random::seed();
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
