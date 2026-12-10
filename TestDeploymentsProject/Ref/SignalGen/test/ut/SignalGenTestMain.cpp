// ----------------------------------------------------------------------
// TestMain.cpp
// ----------------------------------------------------------------------

#include "Fw/Test/UnitTest.hpp"
#include "SignalGenTester.hpp"

TEST(Nominal, TestStart) {
    REQUIREMENT("REF-SGN-001");
    REQUIREMENT("REF-SGN-002");
    Ref::SignalGenTester tester;
    tester.test_start();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
