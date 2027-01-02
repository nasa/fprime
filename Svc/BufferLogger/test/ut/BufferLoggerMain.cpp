// ----------------------------------------------------------------------
// Main.cpp
// ----------------------------------------------------------------------

#include "BufferLoggerTester.hpp"
#include "Errors.hpp"
#include "Fw/Test/UnitTest.hpp"
#include "Health.hpp"
#include "Logging.hpp"

TEST(Test, LogNoInit) {
    REQUIREMENT("SVC-BUFFERLOGGER-008");
    Svc::BufferLoggerTester tester(false);  // don't call initLog for the user
    tester.LogNoInit();
}

// ----------------------------------------------------------------------
// Test Errors
// ----------------------------------------------------------------------

TEST(TestErrors, LogFileOpen) {
    REQUIREMENT("SVC-BUFFERLOGGER-008");
    Svc::Errors::BufferLoggerTester tester;
    tester.LogFileOpen();
}

TEST(TestErrors, LogFileWrite) {
    REQUIREMENT("SVC-BUFFERLOGGER-008");
    Svc::Errors::BufferLoggerTester tester;
    tester.LogFileWrite();
}

TEST(TestErrors, LogFileValidation) {
    REQUIREMENT("SVC-BUFFERLOGGER-007");
    REQUIREMENT("SVC-BUFFERLOGGER-008");
    Svc::Errors::BufferLoggerTester tester;
    tester.LogFileValidation();
}

TEST(TestErrors, PathTraversalAndInvalidBuffer) {
    REQUIREMENT("SVC-BUFFERLOGGER-001");
    REQUIREMENT("SVC-BUFFERLOGGER-003");
    REQUIREMENT("SVC-BUFFERLOGGER-006");
    REQUIREMENT("SVC-BUFFERLOGGER-008");
    Svc::Errors::BufferLoggerTester tester(false);
    tester.PathTraversalAndInvalidBuffer();
}

TEST(TestErrors, LogFileNameTooLong) {
    REQUIREMENT("SVC-BUFFERLOGGER-006");
    REQUIREMENT("SVC-BUFFERLOGGER-007");
    REQUIREMENT("SVC-BUFFERLOGGER-008");
    Svc::Errors::BufferLoggerTester tester(false);
    tester.LogFileNameTooLong();
}

// ----------------------------------------------------------------------
// Test Logging
// ----------------------------------------------------------------------

TEST(TestLogging, BufferSendIn) {
    REQUIREMENT("SVC-BUFFERLOGGER-001");
    REQUIREMENT("SVC-BUFFERLOGGER-003");
    REQUIREMENT("SVC-BUFFERLOGGER-004");
    Svc::Logging::BufferLoggerTester tester;
    tester.BufferSendIn();
}

TEST(TestLogging, CloseFile) {
    REQUIREMENT("SVC-BUFFERLOGGER-006");
    REQUIREMENT("SVC-BUFFERLOGGER-007");
    Svc::Logging::BufferLoggerTester tester;
    tester.CloseFile();
}

TEST(TestLogging, FlushFile) {
    REQUIREMENT("SVC-BUFFERLOGGER-006");
    Svc::Logging::BufferLoggerTester tester;
    tester.FlushFile();
}

TEST(TestLogging, ComIn) {
    REQUIREMENT("SVC-BUFFERLOGGER-002");
    REQUIREMENT("SVC-BUFFERLOGGER-004");
    Svc::Logging::BufferLoggerTester tester;
    tester.ComIn();
}

TEST(TestLogging, OnOff) {
    REQUIREMENT("SVC-BUFFERLOGGER-003");
    REQUIREMENT("SVC-BUFFERLOGGER-006");
    Svc::Logging::BufferLoggerTester tester;
    tester.OnOff();
}

TEST(TestLogging, Truncate) {
    REQUIREMENT("SVC-BUFFERLOGGER-005");
    Svc::Logging::BufferLoggerTester tester;
    tester.Truncate();
}

// ----------------------------------------------------------------------
// Test Health
// ----------------------------------------------------------------------

TEST(TestHealth, Ping) {
    Svc::Health::BufferLoggerTester tester;
    tester.Ping();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
