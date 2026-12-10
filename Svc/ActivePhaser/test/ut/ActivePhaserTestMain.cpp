// ======================================================================
// \title  ActivePhaserTestMain.cpp
// \author lestarch
// \brief  cpp file for ActivePhaser component test main function
// ======================================================================

#include "ActivePhaserTester.hpp"
#include "Fw/Test/UnitTest.hpp"
#include "gtest/gtest-death-test.h"
#include "gtest/gtest.h"

TEST(Nominal, SingleChild) {
    REQUIREMENT("AP-001");
    REQUIREMENT("AP-002");
    Svc::ActivePhaserTester tester;
    tester.test_nominal_child();
}

TEST(Nominal, MultipleChildren) {
    REQUIREMENT("AP-001");
    REQUIREMENT("AP-002");
    Svc::ActivePhaserTester tester;
    tester.test_nominal_children();
}

TEST(Nominal, UnrulyChildren) {
    REQUIREMENT("AP-001");
    REQUIREMENT("AP-002");
    Svc::ActivePhaserTester tester;
    tester.test_unruly_children();
}

TEST(Lethargic, SingleChild) {
    REQUIREMENT("AP-001");
    REQUIREMENT("AP-003");
    Svc::ActivePhaserTester tester;
    tester.test_lethargic_child();
}

TEST(Lethargic, MultipleChildren) {
    REQUIREMENT("AP-001");
    REQUIREMENT("AP-003");
    Svc::ActivePhaserTester tester;
    tester.test_lethargic_children();
}

TEST(Lethargic, MultipleNonInitialChildren) {
    REQUIREMENT("AP-001");
    REQUIREMENT("AP-003");
    Svc::ActivePhaserTester tester;
    tester.test_lethargic_children(true);
}

TEST(Stress, YiWan) {
    REQUIREMENT("AP-003");
    REQUIREMENT("AP-001");
    REQUIREMENT("AP-002");
    Svc::ActivePhaserTester tester;
    tester.test_lethargic_children(false, 10000llu);
}

TEST(Stress, Rollover) {
    REQUIREMENT("AP-001");
    REQUIREMENT("AP-002");
    Svc::ActivePhaserTester tester;
    tester.test_rollover();
}

TEST(Boundary, LengthAtCycle) {
    COMMENT("A child whose length equals the cycle is registered and called every cycle without a missed deadline.");
    REQUIREMENT("AP-002");
    Svc::ActivePhaserTester tester;
    tester.test_length_at_cycle();
}

TEST(Boundary, LengthPastCycle) {
    COMMENT("Registering a child whose length is cycle + 1 asserts.");
    Svc::ActivePhaserTester tester;
    tester.test_length_past_cycle();
}

TEST(Boundary, PortAtLimit) {
    COMMENT("Children on output ports 0 and N-1 are both called in registration order.");
    REQUIREMENT("AP-002");
    Svc::ActivePhaserTester tester;
    tester.test_port_at_limit();
}

TEST(Boundary, PortPastLimit) {
    COMMENT("Registering a child on output port N asserts.");
    Svc::ActivePhaserTester tester;
    tester.test_port_past_limit();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
