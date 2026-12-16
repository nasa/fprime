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

TEST(Boundary, UndersizedAllocation) {
    COMMENT("An allocation one byte smaller than the incoming buffer is rejected, reported and returned.");
    REQUIREMENT("BUFFER_REPEATER_04");
    Svc::BufferRepeaterTester tester;
    tester.testUndersizedAllocation();
}

TEST(Boundary, EmptyBuffer) {
    COMMENT("A zero-size buffer is repeated to every output port, first through last.");
    REQUIREMENT("BUFFER_REPEATER_01");
    Svc::BufferRepeaterTester tester;
    tester.testEmptyBuffer();
}

TEST(Boundary, ResponsePastLimit) {
    COMMENT("A failure response of NUM_BUFFER_REPEATER_FAILURE_OPTIONS, one past the last valid option, asserts.");
    Svc::BufferRepeaterTester tester;
    tester.testResponsePastLimit();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
