// ======================================================================
// \title  ComRetryTestMain.cpp
// \author valdaarhun
// \brief  cpp file for ComRetry test main function
// ======================================================================

#include "ComRetryTester.hpp"
#include "Fw/Test/UnitTest.hpp"

TEST(Nominal, NullBuffer) {
    REQUIREMENT("SVC-COMRETRY-005");
    Svc::ComRetryTester tester;
    tester.testNullBuffer();
}

TEST(Nominal, Send) {
    REQUIREMENT("SVC-COMRETRY-001");
    REQUIREMENT("SVC-COMRETRY-002");
    REQUIREMENT("SVC-COMRETRY-007");
    REQUIREMENT("SVC-COMRETRY-008");
    Svc::ComRetryTester tester;
    tester.testBufferSend();
}

TEST(Nominal, Retry) {
    REQUIREMENT("SVC-COMRETRY-003");
    REQUIREMENT("SVC-COMRETRY-004");
    REQUIREMENT("SVC-COMRETRY-006");
    Svc::ComRetryTester tester;
    tester.testBufferRetry();
}

TEST(Nominal, RetryTillFailure) {
    REQUIREMENT("SVC-COMRETRY-004");
    REQUIREMENT("SVC-COMRETRY-006");
    REQUIREMENT("SVC-COMRETRY-007");
    REQUIREMENT("SVC-COMRETRY-008");
    Svc::ComRetryTester tester;
    tester.testBufferRetryTillFailure();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
