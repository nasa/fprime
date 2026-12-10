// ----------------------------------------------------------------------
// Main.cpp
// ----------------------------------------------------------------------

#include <iostream>

#include "ComLoggerTester.hpp"
#include "Fw/Test/UnitTest.hpp"

TEST(Test, testLogging) {
    REQUIREMENT("SVC-COMLOGGER-001");
    REQUIREMENT("SVC-COMLOGGER-002");
    REQUIREMENT("SVC-COMLOGGER-003");
    REQUIREMENT("SVC-COMLOGGER-004");
    REQUIREMENT("SVC-COMLOGGER-005");
    Svc::ComLoggerTester tester("Tester");
    tester.testLogging();
}

TEST(Test, testLoggingNoLength) {
    REQUIREMENT("SVC-COMLOGGER-001");
    REQUIREMENT("SVC-COMLOGGER-002");
    Svc::ComLoggerTester tester("Tester");
    tester.testLoggingNoLength();
}

TEST(Test, openError) {
    REQUIREMENT("SVC-COMLOGGER-007");
    Svc::ComLoggerTester tester("Tester");
    tester.openError();
}

TEST(Test, writeError) {
    REQUIREMENT("SVC-COMLOGGER-007");
    Svc::ComLoggerTester tester("Tester");
    tester.writeError();
}

TEST(Test, closeFileCommand) {
    REQUIREMENT("SVC-COMLOGGER-005");
    REQUIREMENT("SVC-COMLOGGER-006");
    Svc::ComLoggerTester tester("Tester");
    tester.closeFileCommand();
}

TEST(Test, testLoggingWithInit) {
    REQUIREMENT("SVC-COMLOGGER-001");
    REQUIREMENT("SVC-COMLOGGER-004");
    Svc::ComLoggerTester tester("Tester", true);
    tester.testLoggingWithInit();
}

TEST(Test, noInitError) {
    REQUIREMENT("SVC-COMLOGGER-007");
    Svc::ComLoggerTester tester("Tester", true);
    tester.noInitError();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
