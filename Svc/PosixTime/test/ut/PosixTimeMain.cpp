// ----------------------------------------------------------------------
// Main.cpp
// ----------------------------------------------------------------------

#include <STest/Random/Random.hpp>

#include "Fw/Test/UnitTest.hpp"
#include "PosixTimeTester.hpp"

TEST(Test, GetTime) {
    REQUIREMENT("SVC-POSIX-TIME-001");
    Svc::PosixTimeTester tester("Tester");
    tester.getTime();
}

TEST(Test, GetTimeWithContext) {
    REQUIREMENT("SVC-POSIX-TIME-002");
    Svc::PosixTimeTester tester("Tester");
    tester.getTimeWithContext();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    STest::Random::seed();
    return RUN_ALL_TESTS();
}
