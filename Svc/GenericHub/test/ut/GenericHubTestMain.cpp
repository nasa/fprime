// ----------------------------------------------------------------------
// TestMain.cpp
// ----------------------------------------------------------------------

#include "Fw/Test/UnitTest.hpp"
#include "GenericHubTester.hpp"
#include "STest/Random/Random.hpp"

TEST(Nominal, TestIo) {
    REQUIREMENT("GENHUB-001");
    REQUIREMENT("GENHUB-002");
    REQUIREMENT("GENHUB-003");
    REQUIREMENT("GENHUB-004");
    Svc::GenericHubTester tester;
    tester.test_in_out();
}

TEST(Nominal, TestBufferIo) {
    REQUIREMENT("GENHUB-001");
    REQUIREMENT("GENHUB-002");
    REQUIREMENT("GENHUB-003");
    REQUIREMENT("GENHUB-004");
    Svc::GenericHubTester tester;
    tester.test_buffer_io();
}

TEST(Nominal, TestRandomIo) {
    REQUIREMENT("GENHUB-001");
    REQUIREMENT("GENHUB-002");
    REQUIREMENT("GENHUB-003");
    REQUIREMENT("GENHUB-004");
    Svc::GenericHubTester tester;
    tester.test_random_io();
}

TEST(Nominal, TestEvents) {
    REQUIREMENT("GENHUB-001");
    REQUIREMENT("GENHUB-002");
    REQUIREMENT("GENHUB-003");
    Svc::GenericHubTester tester;
    tester.test_events();
}

TEST(Nominal, TestTelemetry) {
    REQUIREMENT("GENHUB-001");
    REQUIREMENT("GENHUB-002");
    REQUIREMENT("GENHUB-003");
    Svc::GenericHubTester tester;
    tester.test_telemetry();
}

TEST(Nominal, TestEventsBoundarySizes) {
    REQUIREMENT("GENHUB-001");
    REQUIREMENT("GENHUB-002");
    REQUIREMENT("GENHUB-003");
    Svc::GenericHubTester tester;
    tester.test_events_size(0);
    tester.test_events_size(FW_LOG_BUFFER_MAX_SIZE);
}

TEST(Nominal, TestTelemetryBoundarySizes) {
    REQUIREMENT("GENHUB-001");
    REQUIREMENT("GENHUB-002");
    REQUIREMENT("GENHUB-003");
    Svc::GenericHubTester tester;
    tester.test_telemetry_size(0);
    tester.test_telemetry_size(FW_TLM_BUFFER_MAX_SIZE);
}

TEST(Nominal, TestCommands) {
    REQUIREMENT("GENHUB-005");
    Svc::GenericHubTester tester;
    tester.test_commands();
}

TEST(Nominal, TestCommandsNonZeroPort) {
    REQUIREMENT("GENHUB-005");
    Svc::GenericHubTester tester;
    tester.test_commands_nonzero_port();
}

TEST(Invalid, TestDeserializationGuards) {
    REQUIREMENT("GENHUB-003");
    Svc::GenericHubTester tester;
    tester.test_invalid_deserialization_paths();
}

TEST(OffNominal, TestAllocationEmpty) {
    Svc::GenericHubTester tester;
    tester.test_allocation_failure(Svc::GenericHubTester::AllocationMode::EMPTY);
}

TEST(OffNominal, TestAllocationUndersized) {
    Svc::GenericHubTester tester;
    tester.test_allocation_failure(Svc::GenericHubTester::AllocationMode::UNDERSIZED);
}

int main(int argc, char** argv) {
    STest::Random::seed();
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
