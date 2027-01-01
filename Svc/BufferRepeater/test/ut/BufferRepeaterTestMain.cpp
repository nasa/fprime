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
    COMMENT("A zero-size buffer is dropped with a warning and returned; no allocation is requested.");
    REQUIREMENT("BUFFER_REPEATER_05");
    Svc::BufferRepeaterTester tester;
    tester.testEmptyBuffer(Svc::BufferRepeater::WARNING_ON_OUT_OF_MEMORY, false);
}

TEST(Boundary, EmptyBufferFatalResponse) {
    COMMENT("A zero-size buffer does not trip the FATAL out-of-memory response.");
    REQUIREMENT("BUFFER_REPEATER_05");
    Svc::BufferRepeaterTester tester;
    tester.testEmptyBuffer(Svc::BufferRepeater::FATAL_ON_OUT_OF_MEMORY, false);
}

TEST(Boundary, EmptyBufferNoResponse) {
    COMMENT("A zero-size buffer is dropped with a warning under NO_RESPONSE_ON_OUT_OF_MEMORY.");
    REQUIREMENT("BUFFER_REPEATER_05");
    Svc::BufferRepeaterTester tester;
    tester.testEmptyBuffer(Svc::BufferRepeater::NO_RESPONSE_ON_OUT_OF_MEMORY, false);
}

TEST(Boundary, EmptyBufferNullData) {
    COMMENT("A zero-size buffer with no data pointer is dropped with a warning and returned.");
    REQUIREMENT("BUFFER_REPEATER_05");
    Svc::BufferRepeaterTester tester;
    tester.testEmptyBuffer(Svc::BufferRepeater::WARNING_ON_OUT_OF_MEMORY, true);
}

TEST(Boundary, EmptyBufferThrottle) {
    COMMENT(
        "The zero-size buffer warning stops at its throttle limit and resumes after the interval; every buffer is "
        "still returned.");
    REQUIREMENT("BUFFER_REPEATER_05");
    Svc::BufferRepeaterTester tester;
    tester.testEmptyBufferThrottle();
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
