// ======================================================================
// \title  OsTimeTestMain.cpp
// \author kubiak
// \brief  cpp file for OsTime component test main function
// ======================================================================

#include "Fw/Test/UnitTest.hpp"
#include "OsTimeTester.hpp"

TEST(Nominal, ZeroEpochTest) {
    REQUIREMENT("SVC-OS-TIME-001");
    Svc::OsTimeTester tester;
    tester.zeroEpochTest();
}

TEST(Nominal, OffsetEpochTest) {
    REQUIREMENT("SVC-OS-TIME-001");
    Svc::OsTimeTester tester;
    tester.offsetEpochTest();
}

TEST(Nominal, NoEpochTest) {
    REQUIREMENT("SVC-OS-TIME-001");
    Svc::OsTimeTester tester;
    tester.noEpochTest();
}

TEST(Nominal, UpdateEpochTest) {
    REQUIREMENT("SVC-OS-TIME-001");
    Svc::OsTimeTester tester;
    tester.updateEpochTest();
}

TEST(Nominal, SetCurrentTimeTest) {
    REQUIREMENT("SVC-OS-TIME-001");
    Svc::OsTimeTester tester;
    tester.setCurrentTimeTest();
}

TEST(OffNominal, SetCurrentTimeErrorTest) {
    REQUIREMENT("SVC-OS-TIME-002");
    Svc::OsTimeTester tester;
    tester.setCurrentTimeErrorTest();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
