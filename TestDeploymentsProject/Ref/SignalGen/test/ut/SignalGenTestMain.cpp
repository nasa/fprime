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

TEST(Boundary, SettingsFrequencyBounds) {
    REQUIREMENT("REF-SGN-001");
    Ref::SignalGenTester tester;
    tester.test_settings_frequency_bounds();
}

TEST(Nominal, Waveforms) {
    REQUIREMENT("REF-SGN-001");
    Ref::SignalGenTester tester;
    tester.test_waveforms();
}

TEST(Nominal, SkipAndToggle) {
    REQUIREMENT("REF-SGN-001");
    Ref::SignalGenTester tester;
    tester.test_skip_and_toggle();
}

TEST(Boundary, DpRecordBounds) {
    REQUIREMENT("REF-SGN-002");
    Ref::SignalGenTester tester;
    tester.test_dp_record_bounds();
}

TEST(OffNominal, DpMemoryFail) {
    REQUIREMENT("REF-SGN-002");
    Ref::SignalGenTester tester;
    tester.test_dp_memory_fail();
}

TEST(Nominal, DpAsync) {
    REQUIREMENT("REF-SGN-002");
    Ref::SignalGenTester tester;
    tester.test_dp_async();
}

TEST(OffNominal, DpBusyImmediate) {
    REQUIREMENT("REF-SGN-009");
    Ref::SignalGenTester tester;
    tester.test_dp_busy_immediate();
}

TEST(OffNominal, DpBusyAsync) {
    REQUIREMENT("REF-SGN-009");
    Ref::SignalGenTester tester;
    tester.test_dp_busy_async();
}

TEST(OffNominal, DpRecordFull) {
    REQUIREMENT("REF-SGN-002");
    Ref::SignalGenTester tester;
    tester.test_dp_record_full();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
