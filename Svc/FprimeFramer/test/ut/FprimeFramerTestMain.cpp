// ======================================================================
// \title  FprimeFramerTestMain.cpp
// \author thomas-bc
// \brief  cpp file for FprimeFramer component test main function
// ======================================================================

#include "FprimeFramerTester.hpp"
#include "Fw/Test/UnitTest.hpp"

TEST(Nominal, testComStatusPassThrough) {
    REQUIREMENT("SVC-FPRIME_FRAMER-004");
    Svc::FprimeFramerTester tester;
    tester.testComStatusPassThrough();
}

TEST(Nominal, testFrameDeallocation) {
    Svc::FprimeFramerTester tester;
    tester.testFrameDeallocation();
}

TEST(Nominal, testNominalFraming) {
    REQUIREMENT("SVC-FPRIME_FRAMER-001");
    REQUIREMENT("SVC-FPRIME_FRAMER-002");
    REQUIREMENT("SVC-FPRIME_FRAMER-003");
    Svc::FprimeFramerTester tester;
    tester.testNominalFraming();
}

TEST(OffNominal, OversizedAllocatorBufferIsTrimmed) {
    REQUIREMENT("SVC-FPRIME_FRAMER-003");
    Svc::FprimeFramerTester tester;
    tester.testOversizedAllocatorBufferIsTrimmed();
}

TEST(OffNominal, InvalidAllocationEmitsComStatus) {
    REQUIREMENT("SVC-FPRIME_FRAMER-005");
    Svc::FprimeFramerTester tester;
    tester.testInvalidAllocationEmitsComStatus();
}

TEST(OffNominal, UndersizedAllocationEmitsComStatus) {
    REQUIREMENT("SVC-FPRIME_FRAMER-005");
    Svc::FprimeFramerTester tester;
    tester.testUndersizedAllocationEmitsComStatus();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
