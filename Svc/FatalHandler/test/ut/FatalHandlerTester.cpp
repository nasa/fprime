// ======================================================================
// \title  FatalHandlerTester.cpp
// \brief  cpp file for FatalHandler test harness implementation class
// ======================================================================

#include "FatalHandlerTester.hpp"

#include <csignal>
#include <cstdio>
#include <string>

namespace Svc {

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

FatalHandlerTester ::FatalHandlerTester()
    : FatalHandlerGTestBase("FatalHandlerTester", MAX_HISTORY_SIZE), component("FatalHandler") {
    this->initComponents();
    this->connectPorts();
}

FatalHandlerTester ::~FatalHandlerTester() {}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void FatalHandlerTester ::testAbort(FwEventIdType id) {
    ASSERT_EXIT(this->sendFatal(id, false), ::testing::KilledBySignal(SIGABRT), logPattern(id));
}

void FatalHandlerTester ::testExitWhenAbortIgnored() {
    const FwEventIdType id = 0x1234;
    ASSERT_EXIT(this->sendFatal(id, true), ::testing::ExitedWithCode(1), logPattern(id));
}

// ----------------------------------------------------------------------
// Helper functions
// ----------------------------------------------------------------------

void FatalHandlerTester ::sendFatal(FwEventIdType id, bool ignoreAbort) {
    // Runs in the death test child process only
    Fw::Logger::registerLogger(&this->m_logger);
    if (ignoreAbort) {
        (void)signal(SIGABRT, SIG_IGN);
    }
    this->invoke_to_FatalReceive(0, id);
}

std::string FatalHandlerTester ::logPattern(FwEventIdType id) {
    return "FATAL " + std::to_string(id) + " handled\\.\nExiting with abort signal and core dump file\\.";
}

void FatalHandlerTester::StderrLogger ::writeMessage(const Fw::ConstStringBase& message) {
    (void)fputs(message.toChar(), stderr);
}

}  // namespace Svc
