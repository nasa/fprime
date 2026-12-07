// ----------------------------------------------------------------------
// Main.cpp
// ----------------------------------------------------------------------

#include <Fw/Test/UnitTest.hpp>
#include "LinuxTimerTester.hpp"

TEST(Nominal, InitTest) {
    TEST_CASE(103.1.1, "Cycle Test");
    Svc::LinuxTimerTester tester;
    tester.runCycles();
}

TEST(Nominal, InterruptedReadTest) {
    TEST_CASE(103.1.2, "Interrupted Timer Read");
    Svc::LinuxTimerTester tester;
    tester.interruptedReadTest();
}

TEST(Nominal, RealExpirationTest) {
    TEST_CASE(103.1.3, "Real Expiration After Interrupts");
    Svc::LinuxTimerTester tester;
    tester.realExpirationTest();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
