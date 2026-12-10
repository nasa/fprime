// ----------------------------------------------------------------------
// TestMain.cpp
// ----------------------------------------------------------------------

#include "BufferRepeaterTester.hpp"
#include "Fw/Test/UnitTest.hpp"

TEST(Nominal, TestRepeater) {
    REQUIREMENT("BUFFER_REPEATER_01");
    REQUIREMENT("BUFFER_REPEATER_02");
    REQUIREMENT("BUFFER_REPEATER_03");
    Svc::BufferRepeaterTester tester;
    tester.testRepeater();
}

TEST(OffNominal, NoMemoryResponse) {
    REQUIREMENT("BUFFER_REPEATER_04");
    Svc::BufferRepeaterTester tester;
    tester.testFailure(Svc::BufferRepeater::NO_RESPONSE_ON_OUT_OF_MEMORY);
}

TEST(OffNominal, WarningMemoryResponse) {
    REQUIREMENT("BUFFER_REPEATER_04");
    Svc::BufferRepeaterTester tester;
    tester.testFailure(Svc::BufferRepeater::WARNING_ON_OUT_OF_MEMORY);
}

TEST(OffNominal, FatalMemoryResponse) {
    REQUIREMENT("BUFFER_REPEATER_04");
    Svc::BufferRepeaterTester tester;
    tester.testFailure(Svc::BufferRepeater::FATAL_ON_OUT_OF_MEMORY);
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
