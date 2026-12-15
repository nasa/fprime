// ======================================================================
// \title  AsmFramerTestMain.cpp
// \author devin
// \brief  cpp file for AsmFramer component test main function
// ======================================================================

#include "Fw/Test/UnitTest.hpp"
#include "Svc/Ccsds/AsmFramer/test/ut/AsmFramerTester.hpp"

TEST(AsmFramer, testComStatusPassthrough) {
    REQUIREMENT("SVC-CCSDS-ASM-FRAMER-008");
    Svc::Ccsds::AsmFramerTester tester;
    tester.testComStatusPassthrough();
}

TEST(AsmFramer, testNominalFraming) {
    REQUIREMENT("SVC-CCSDS-ASM-FRAMER-001");
    REQUIREMENT("SVC-CCSDS-ASM-FRAMER-002");
    REQUIREMENT("SVC-CCSDS-ASM-FRAMER-003");
    REQUIREMENT("SVC-CCSDS-ASM-FRAMER-005");
    Svc::Ccsds::AsmFramerTester tester;
    tester.testNominalFraming();
}

TEST(AsmFramer, testConfiguredAsm) {
    REQUIREMENT("SVC-CCSDS-ASM-FRAMER-004");
    Svc::Ccsds::AsmFramerTester tester;
    tester.testConfiguredAsm();
}

TEST(AsmFramer, testDisabledAsm) {
    REQUIREMENT("SVC-CCSDS-ASM-FRAMER-010");
    Svc::Ccsds::AsmFramerTester tester;
    tester.testDisabledAsm();
}

TEST(AsmFramer, testConfigureInvalid) {
    REQUIREMENT("SVC-CCSDS-ASM-FRAMER-011");
    Svc::Ccsds::AsmFramerTester tester;
    tester.testConfigureInvalid();
}

TEST(AsmFramer, testFrameSizeBounds) {
    REQUIREMENT("SVC-CCSDS-ASM-FRAMER-009");
    Svc::Ccsds::AsmFramerTester tester;
    tester.testFrameSizeBounds();
}

TEST(AsmFramer, testDataReturn) {
    REQUIREMENT("SVC-CCSDS-ASM-FRAMER-006");
    Svc::Ccsds::AsmFramerTester tester;
    tester.testDataReturn();
}

TEST(AsmFramer, testBufferOwnershipState) {
    REQUIREMENT("SVC-CCSDS-ASM-FRAMER-007");
    Svc::Ccsds::AsmFramerTester tester;
    tester.testBufferOwnershipState();
}

TEST(AsmFramer, testReentrantReturn) {
    REQUIREMENT("SVC-CCSDS-ASM-FRAMER-006");
    REQUIREMENT("SVC-CCSDS-ASM-FRAMER-007");
    Svc::Ccsds::AsmFramerTester tester;
    tester.testReentrantReturn();
}

TEST(AsmFramer, testTmFrameChain) {
    REQUIREMENT("SVC-CCSDS-ASM-FRAMER-002");
    REQUIREMENT("SVC-CCSDS-ASM-FRAMER-005");
    Svc::Ccsds::AsmFramerTester tester;
    tester.testTmFrameChain();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
