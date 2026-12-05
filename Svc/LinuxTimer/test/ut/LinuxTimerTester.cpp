// ======================================================================
// \title  LinuxTimer.hpp
// \author tim
// \brief  cpp file for LinuxTimer test harness implementation class
//
// \copyright
// Copyright 2009-2015, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================

#include "LinuxTimerTester.hpp"

#include <pthread.h>
#include <chrono>
#include <csignal>
#include <thread>

#define INSTANCE 0
#define MAX_HISTORY_SIZE 10

#if defined TGT_OS_TYPE_LINUX
namespace {

//! Handler that does nothing, installed without SA_RESTART so that a blocking read is
//! interrupted and returns EINTR instead of being restarted
//!
void discardSignal(int) {}

}  // end anonymous namespace
#endif

namespace Svc {

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

LinuxTimerTester ::LinuxTimerTester()
    : LinuxTimerGTestBase("Tester", MAX_HISTORY_SIZE), component("LinuxTimer"), m_numCalls(0), m_ticks(0) {
    this->initComponents();
    this->connectPorts();
}

LinuxTimerTester ::~LinuxTimerTester() {}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void LinuxTimerTester ::runCycles() {
    this->m_numCalls = 5;
    this->component.startTimer(Fw::TimeInterval(1, 0));
}

void LinuxTimerTester ::interruptedReadTest() {
#if !defined TGT_OS_TYPE_LINUX
    GTEST_SKIP() << "The timerfd read path is part of the Linux implementation only";
#else
    // Direct SIGUSR1 at the timer thread while it is blocked in the timerfd read. The read
    // returns EINTR having consumed no expiration, so no tick is due.
    struct sigaction action{};
    struct sigaction previous{};
    action.sa_handler = &discardSignal;
    action.sa_flags = 0;
    const bool installed = (sigemptyset(&action.sa_mask) == 0) && (::sigaction(SIGUSR1, &action, &previous) == 0);
    if (!installed) {
        GTEST_SKIP() << "Could not install a SIGUSR1 handler";
    }

    // Keep the shared handler from quitting the timer on a tick this test does not expect
    this->m_numCalls = 100;
    this->m_ticks = 0;

    // An interval longer than the test window keeps real expirations out of the measurement
    std::thread timerThread([this]() { this->component.startTimer(Fw::TimeInterval(5, 0)); });

    // Let the timer thread reach the blocking read, then interrupt it
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    EXPECT_EQ(::pthread_kill(timerThread.native_handle(), SIGUSR1), 0);

    // Allow a spurious tick time to reach the handler
    std::this_thread::sleep_for(std::chrono::milliseconds(250));

    // quit() sets a flag that the loop only reads once the read returns, so interrupt the
    // blocked read again instead of waiting out the interval
    this->component.quit();
    EXPECT_EQ(::pthread_kill(timerThread.native_handle(), SIGUSR1), 0);
    timerThread.join();

    EXPECT_EQ(::sigaction(SIGUSR1, &previous, nullptr), 0);
    EXPECT_EQ(this->m_ticks, static_cast<U32>(0));
#endif
}

// ----------------------------------------------------------------------
// Handlers for typed from ports
// ----------------------------------------------------------------------

void LinuxTimerTester ::from_CycleOut_handler(const FwIndexType portNum, Os::RawTime& cycleStart) {
    printf("TICK\n");
    this->m_ticks++;

    if (--this->m_numCalls == 0) {
        this->component.quit();
    }
}

// ----------------------------------------------------------------------
// Helper methods
// ----------------------------------------------------------------------

void LinuxTimerTester ::connectPorts() {
    // CycleOut
    this->component.set_CycleOut_OutputPort(0, this->get_from_CycleOut(0));
}

void LinuxTimerTester ::initComponents() {
    this->init();
    this->component.init(INSTANCE);
}

}  // end namespace Svc
