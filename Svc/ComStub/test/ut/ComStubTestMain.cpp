// ----------------------------------------------------------------------
// TestMain.cpp
// ----------------------------------------------------------------------

#include "ComStubTester.hpp"
#include "Fw/Test/UnitTest.hpp"
#include "STest/Random/Random.hpp"

TEST(Common, Initial) {
    REQUIREMENT("SVC-COMSTUB-006");
    Svc::ComStubTester tester(Svc::ComStubTester::TestMode::UNSPECIFIED);
    tester.test_initial();
}

TEST(Sync, BasicIo) {
    REQUIREMENT("SVC-COMSTUB-001");
    REQUIREMENT("SVC-COMSTUB-002");
    REQUIREMENT("SVC-COMSTUB-005");
    Svc::ComStubTester tester(Svc::ComStubTester::TestMode::SYNC);
    tester.test_basic();
}

TEST(Async, BasicIo) {
    REQUIREMENT("SVC-COMSTUB-001");
    REQUIREMENT("SVC-COMSTUB-002");
    REQUIREMENT("SVC-COMSTUB-005");
    Svc::ComStubTester tester(Svc::ComStubTester::TestMode::ASYNC);
    tester.test_basic();
}

TEST(Sync, Fail) {
    REQUIREMENT("SVC-COMSTUB-003");
    Svc::ComStubTester tester(Svc::ComStubTester::TestMode::SYNC);
    tester.test_fail();
}
TEST(Async, Fail) {
    REQUIREMENT("SVC-COMSTUB-003");
    Svc::ComStubTester tester(Svc::ComStubTester::TestMode::ASYNC);
    tester.test_fail();
}

TEST(Nominal, BufferReturn) {
    Svc::ComStubTester tester(Svc::ComStubTester::TestMode::UNSPECIFIED);
    tester.test_buffer_return();
}

TEST(Sync, Retry) {
    REQUIREMENT("SVC-COMSTUB-004");
    Svc::ComStubTester tester(Svc::ComStubTester::TestMode::SYNC);
    tester.test_retry_sync();
}

TEST(Sync, RetryReset) {
    REQUIREMENT("SVC-COMSTUB-004");
    Svc::ComStubTester tester(Svc::ComStubTester::TestMode::SYNC);
    tester.test_retry_reset_sync();
}

TEST(Async, Retry) {
    REQUIREMENT("SVC-COMSTUB-004");
    Svc::ComStubTester tester(Svc::ComStubTester::TestMode::ASYNC);
    tester.test_retry_async();
}

TEST(Async, RetryReset) {
    REQUIREMENT("SVC-COMSTUB-004");
    Svc::ComStubTester tester(Svc::ComStubTester::TestMode::ASYNC);
    tester.test_retry_reset_async();
}

int main(int argc, char** argv) {
    STest::Random::seed();
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
