// ======================================================================
// \title  FileWorkerTestMain.cpp
// \author racheljt
// \brief  cpp file for FileWorker component test main function
// ======================================================================

#include "FileWorkerErrTester.hpp"
#include "Fw/Test/UnitTest.hpp"

TEST(Nominal, testReadErr) {
    REQUIREMENT("FileWorker-001");
    Svc::FileWorkerTester tester;
    tester.testReadErr();
}

TEST(Nominal, testReadErrStatusReported) {
    REQUIREMENT("FileWorker-001");
    Svc::FileWorkerTester tester;
    tester.testReadErrStatusReported();
}

TEST(Nominal, testVerifyErr) {
    Svc::FileWorkerTester tester;
    tester.testVerifyErr();
}

TEST(Nominal, testWriteErr) {
    REQUIREMENT("FileWorker-002");
    Svc::FileWorkerTester tester;
    tester.testWriteErr();
}

TEST(Nominal, testWriteErrStatusReported) {
    REQUIREMENT("FileWorker-002");
    Svc::FileWorkerTester tester;
    tester.testWriteErrStatusReported();
}

TEST(Nominal, testWriteHashErr) {
    REQUIREMENT("FileWorker-002");
    Svc::FileWorkerTester tester;
    tester.testWriteHashErr();
}

TEST(Nominal, testReadInvalidInput) {
    REQUIREMENT("FileWorker-005");
    Svc::FileWorkerTester tester;
    tester.testReadInvalidInput();
}

TEST(Nominal, testVerifyInvalidInput) {
    REQUIREMENT("FileWorker-005");
    Svc::FileWorkerTester tester;
    tester.testVerifyInvalidInput();
}

TEST(Nominal, testWriteInvalidInput) {
    REQUIREMENT("FileWorker-005");
    Svc::FileWorkerTester tester;
    tester.testWriteInvalidInput();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
