// ======================================================================
// \title  TmFramerTestMain.cpp
// \author thomas-bc
// \brief  cpp file for TmFramer component test main function
// ======================================================================

#include "Fw/Test/UnitTest.hpp"
#include "TmFramerTester.hpp"

TEST(TmFramer, testComStatusPassthrough) {
    REQUIREMENT("SVC-Ccsds-TM-FRAMER-007");
    Svc::Ccsds::TmFramerTester tester;
    tester.testComStatusPassthrough();
}

TEST(TmFramer, testDataReturn) {
    REQUIREMENT("SVC-Ccsds-TM-FRAMER-005");
    REQUIREMENT("SVC-Ccsds-TM-FRAMER-006");
    Svc::Ccsds::TmFramerTester tester;
    tester.testDataReturn();
}

TEST(TmFramer, testNominalFraming) {
    REQUIREMENT("SVC-Ccsds-TM-FRAMER-001");
    REQUIREMENT("SVC-Ccsds-TM-FRAMER-002");
    REQUIREMENT("SVC-Ccsds-TM-FRAMER-004");
    REQUIREMENT("SVC-Ccsds-TM-FRAMER-009");
    REQUIREMENT("SVC-Ccsds-TM-FRAMER-010");
    REQUIREMENT("SVC-Ccsds-TM-FRAMER-012");
    REQUIREMENT("SVC-Ccsds-TM-FRAMER-013");
    REQUIREMENT("SVC-Ccsds-TM-FRAMER-017");
    Svc::Ccsds::TmFramerTester tester;
    tester.testNominalFraming();
}

TEST(TmFramer, testSeqCountWrapAround) {
    REQUIREMENT("SVC-Ccsds-TM-FRAMER-012");
    Svc::Ccsds::TmFramerTester tester;
    tester.testSeqCountWrapAround();
}

TEST(TmFramer, testInputBufferTooLarge) {
    REQUIREMENT("SVC-Ccsds-TM-FRAMER-003");
    REQUIREMENT("SVC-Ccsds-TM-FRAMER-014");
    Svc::Ccsds::TmFramerTester tester;
    tester.testInputBufferTooLarge();
}

TEST(TmFramer, testBufferOwnershipState) {
    REQUIREMENT("SVC-Ccsds-TM-FRAMER-006");
    Svc::Ccsds::TmFramerTester tester;
    tester.testBufferOwnershipState();
}

TEST(TmFramer, testFirstHeaderPointerFromContext) {
    REQUIREMENT("SVC-Ccsds-TM-FRAMER-009");
    REQUIREMENT("SVC-Ccsds-TM-FRAMER-015");
    Svc::Ccsds::TmFramerTester tester;
    tester.testFirstHeaderPointerFromContext();
}

TEST(TmFramer, testPartialDataFieldAsserts) {
    REQUIREMENT("SVC-Ccsds-TM-FRAMER-003");
    REQUIREMENT("SVC-Ccsds-TM-FRAMER-014");
    Svc::Ccsds::TmFramerTester tester;
    tester.testPartialDataFieldAsserts();
}

TEST(TmFramer, testVirtualChannelIdFromContext) {
    REQUIREMENT("SVC-Ccsds-TM-FRAMER-011");
    Svc::Ccsds::TmFramerTester tester;
    tester.testVirtualChannelIdFromContext();
}

TEST(TmFramer, testSingleVirtualChannel) {
    COMMENT("\"Exactly one Virtual Channel\" is read as one Virtual Channel Frame Count shared by every VCID");
    REQUIREMENT("SVC-Ccsds-TM-FRAMER-008");
    REQUIREMENT("SVC-Ccsds-TM-FRAMER-012");
    Svc::Ccsds::TmFramerTester tester;
    tester.testSingleVirtualChannel();
}

TEST(TmFramer, testVirtualChannelIdMaskedWithoutAssert) {
    REQUIREMENT("SVC-Ccsds-TM-FRAMER-011");
    REQUIREMENT("SVC-Ccsds-TM-FRAMER-016");
    Svc::Ccsds::TmFramerTester tester;
    tester.testVirtualChannelIdMaskedWithoutAssert();
}

TEST(TmFramer, testConfiguredSpacecraftId) {
    REQUIREMENT("SVC-Ccsds-TM-FRAMER-010");
    Svc::Ccsds::TmFramerTester tester;
    tester.testConfiguredSpacecraftId();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
