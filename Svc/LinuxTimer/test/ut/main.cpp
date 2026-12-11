// ----------------------------------------------------------------------
// Main.cpp
// ----------------------------------------------------------------------

#include <Fw/Test/UnitTest.hpp>
#include "LinuxTimerTester.hpp"

TEST(Nominal, InitTest) {
    REQUIREMENT("SVC-LINUXTIMER-001");
    REQUIREMENT("SVC-LINUXTIMER-002");
    REQUIREMENT("SVC-LINUXTIMER-003");
    REQUIREMENT("SVC-LINUXTIMER-004");
    TEST_CASE(103.1.1, "Cycle Test");
    Svc::LinuxTimerTester tester;
    tester.runCycles();
}

TEST(Nominal, InterruptedReadTest) {
    REQUIREMENT("SVC-LINUXTIMER-002");
    TEST_CASE(103.1.2, "Interrupted Timer Read");
    Svc::LinuxTimerTester tester;
    tester.interruptedReadTest();
}

TEST(Limits, IntervalSeconds) {
    REQUIREMENT("SVC-LINUXTIMER-002");
    REQUIREMENT("SVC-LINUXTIMER-004");
    COMMENT("Start the timer with the largest interval-seconds value accepted, and with one second more");
    Svc::LinuxTimerTester tester;
    tester.intervalSecondsLimitTest();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
