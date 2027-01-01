#include "AssertFatalAdapterTester.hpp"
#include "Fw/Test/UnitTest.hpp"

TEST(Nominal, NominalInit) {
    REQUIREMENT("AF-001");
    Svc::AssertFatalAdapterTester tester;
    tester.testAsserts();
}
TEST(Nominal, FilePathTruncation) {
    REQUIREMENT("AF-001");
    Svc::AssertFatalAdapterTester tester;
    tester.testTruncation();
}
TEST(Nominal, FileIdFormat) {
    REQUIREMENT("AF-006");
    Svc::AssertFatalAdapterTester tester;
    tester.testFileIdFormat();
}
TEST(Boundary, AssertCountLimit) {
    COMMENT("FW_ASSERT_COUNT_MAX asserts in progress are reported; one more calls the C assert.");
    REQUIREMENT("AF-007");
    Svc::AssertFatalAdapterTester tester;
    tester.testAssertCountLimit();
}
TEST(OffNominal, UnconnectedLog) {
    COMMENT("An assert while Log is not connected calls the C assert.");
    REQUIREMENT("AF-007");
    Svc::AssertFatalAdapterTester tester;
    tester.testUnconnectedLog();
}
TEST(OffNominal, UnregisteredAdapter) {
    COMMENT("An assert while the adapter has no component to report to calls the C assert.");
    Svc::AssertFatalAdapterTester tester;
    tester.testUnregisteredAdapter();
}
int main(int argc, char* argv[]) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
