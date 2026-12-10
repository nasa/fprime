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
int main(int argc, char* argv[]) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
