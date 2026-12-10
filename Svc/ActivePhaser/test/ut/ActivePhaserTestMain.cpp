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

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
