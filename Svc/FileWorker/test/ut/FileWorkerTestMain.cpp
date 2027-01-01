// ======================================================================
// \title  FileWorkerTestMain.cpp
// \author racheljt
// \brief  cpp file for FileWorker component test main function
// ======================================================================

#include <Fw/Test/UnitTest.hpp>
#include "FileWorkerTester.hpp"
#include "STest/Random/Random.hpp"

TEST(Nominal, testReadFile) {
    REQUIREMENT("FileWorker-001");
    Svc::FileWorkerTester tester;
    tester.testReadFile();
}

TEST(WhiteBox, testReadNotIdle) {
    COMMENT("White-box: sets the state member, since the component is idle whenever a handler starts.");
    REQUIREMENT("FileWorker-003");
    Svc::FileWorkerTester tester;
    tester.testReadNotIdle();
}

TEST(Nominal, testCancel) {
    REQUIREMENT("FileWorker-004");
    Svc::FileWorkerTester tester;
    tester.testCancel();
}

TEST(Nominal, testFileError) {
    REQUIREMENT("FileWorker-001");
    Svc::FileWorkerTester tester;
    tester.testFileError();
}

TEST(Nominal, testVerify) {
    Svc::FileWorkerTester tester;
    tester.testVerify();
}

TEST(Nominal, testTransfer) {
    REQUIREMENT("FileWorker-001");
    REQUIREMENT("FileWorker-002");
    Svc::FileWorkerTester tester;
    tester.testTransfer();
}

TEST(Nominal, testWriting) {
    REQUIREMENT("FileWorker-002");
    Svc::FileWorkerTester tester;
    tester.testWriting();
}

TEST(Nominal, testWritingOffset) {
    REQUIREMENT("FileWorker-002");
    Svc::FileWorkerTester tester;
    tester.testWritingOffset();
}

TEST(Nominal, testWriteZeroLength) {
    REQUIREMENT("FileWorker-002");
    Svc::FileWorkerTester tester;
    tester.testWriteZeroLength();
}

TEST(Nominal, testAppending) {
    REQUIREMENT("FileWorker-002");
    Svc::FileWorkerTester tester;
    tester.testAppending();
}

TEST(Nominal, testWriteReadRoundTrip) {
    REQUIREMENT("FileWorker-001");
    REQUIREMENT("FileWorker-002");
    Svc::FileWorkerTester tester;
    tester.testWriteReadRoundTrip();
}

TEST(Nominal, testWriteTruncatesExisting) {
    REQUIREMENT("FileWorker-002");
    Svc::FileWorkerTester tester;
    tester.testWriteTruncatesExisting();
}

TEST(Nominal, testTimeout) {
    REQUIREMENT("FileWorker-001");
    Svc::FileWorkerTester tester;
    tester.testTimeout();
}

TEST(Nominal, testPathTooLong) {
    REQUIREMENT("FileWorker-005");
    Svc::FileWorkerTester tester;
    tester.testPathTooLong();
}

namespace Svc {

TEST(FileWorkerRules, Random) {
    REQUIREMENT("FileWorker-001");
    REQUIREMENT("FileWorker-002");
    REQUIREMENT("FileWorker-004");
    REQUIREMENT("FileWorker-005");
    STest::Random::seed();
    FileWorkerTester tester;
    tester.rulesSetUp();
    tester.runRandomScenario(20000);
}

TEST(FileWorkerClock, testClockStepsBack) {
    REQUIREMENT("FileWorker-001");
    REQUIREMENT("FileWorker-002");
    FileWorkerTester tester;
    tester.rulesSetUp();
    tester.testClockStepsBack();
}

TEST(FileWorkerClock, testClockChangesBase) {
    REQUIREMENT("FileWorker-001");
    REQUIREMENT("FileWorker-002");
    FileWorkerTester tester;
    tester.rulesSetUp();
    tester.testClockChangesBase();
}

TEST(FileWorkerClock, testElapsedBeyond32Bits) {
    REQUIREMENT("FileWorker-001");
    REQUIREMENT("FileWorker-002");
    FileWorkerTester tester;
    tester.rulesSetUp();
    tester.testElapsedBeyond32Bits();
}

TEST(FileWorkerChecksum, testWriteChecksumFailure) {
    REQUIREMENT("FileWorker-002");
    FileWorkerTester tester;
    tester.rulesSetUp();
    tester.testWriteChecksumFailure();
}

}  // namespace Svc

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
