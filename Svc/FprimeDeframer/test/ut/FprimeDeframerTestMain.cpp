// ======================================================================
// \title  FprimeDeframerTestMain.cpp
// \author thomas-bc
// \brief  cpp file for FprimeDeframer component test main function
// ======================================================================

#include "FprimeDeframerTester.hpp"
#include "Fw/Test/UnitTest.hpp"
#include "STest/Random/Random.hpp"

TEST(FprimeDeframer, NominalFrame) {
    REQUIREMENT("SVC-DEFRAMER-001");
    Svc::FprimeDeframerTester tester;
    tester.testNominalFrame();
}

TEST(FprimeDeframer, NominalFrameApid) {
    REQUIREMENT("SVC-DEFRAMER-001");
    Svc::FprimeDeframerTester tester;
    tester.testNominalFrameApid();
}

TEST(FprimeDeframer, TruncatedFrame) {
    REQUIREMENT("SVC-DEFRAMER-002");
    Svc::FprimeDeframerTester tester;
    tester.testTruncatedFrame();
}

TEST(FprimeDeframer, ZeroSizeFrame) {
    REQUIREMENT("SVC-DEFRAMER-002");
    Svc::FprimeDeframerTester tester;
    tester.testZeroSizeFrame();
}

TEST(FprimeDeframer, testIncorrectLengthToken) {
    REQUIREMENT("SVC-DEFRAMER-002");
    Svc::FprimeDeframerTester tester;
    tester.testIncorrectLengthToken();
}

TEST(FprimeDeframer, testIncorrectStartWord) {
    REQUIREMENT("SVC-DEFRAMER-002");
    Svc::FprimeDeframerTester tester;
    tester.testIncorrectStartWord();
}

TEST(FprimeDeframer, testIncorrectCrc) {
    REQUIREMENT("SVC-DEFRAMER-002");
    Svc::FprimeDeframerTester tester;
    tester.testIncorrectCrc();
}

TEST(FprimeDeframer, testDataReturn) {
    Svc::FprimeDeframerTester tester;
    tester.testDataReturn();
}

int main(int argc, char** argv) {
    STest::Random::seed();
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
