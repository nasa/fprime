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
#include <atomic>
#include <chrono>
#include <csignal>
#include <limits>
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
    ASSERT_EQ(sigemptyset(&action.sa_mask), 0);
    ASSERT_EQ(::sigaction(SIGUSR1, &action, &previous), 0);

    // Keep the shared handler from quitting the timer on a tick this test does not expect
    this->m_numCalls = 100;
    this->m_ticks = 0;

    // An interval longer than the test window keeps real expirations out of the measurement
    std::thread timerThread([this]() { this->component.startTimer(Fw::TimeInterval(5, 0)); });

    // Interrupt repeatedly so that at least one signal lands while the timer thread is
    // blocked in the read
    for (U32 i = 0; i < 10; i++) {
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
        EXPECT_EQ(::pthread_kill(timerThread.native_handle(), SIGUSR1), 0);
    }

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

void LinuxTimerTester ::intervalSecondsLimitTest() {
#if !defined TGT_OS_TYPE_LINUX
    GTEST_SKIP() << "The interval-seconds limit is part of the Linux implementation only";
#else
    // Largest interval-seconds value the timer accepts: all of U32 unless time_t is narrower
    const U32 limit = static_cast<U32>(std::numeric_limits<time_t>::max());

    // One past the limit is only expressible in U32 where time_t is narrower, so not on 64-bit hosts
    if (limit < std::numeric_limits<U32>::max()) {
        ASSERT_DEATH_IF_SUPPORTED(this->component.startTimer(Fw::TimeInterval(limit + 1, 0)), "LinuxTimerFd.cpp");
    }

    struct sigaction action{};
    struct sigaction previous{};
    action.sa_handler = &discardSignal;
    action.sa_flags = 0;
    ASSERT_EQ(sigemptyset(&action.sa_mask), 0);
    ASSERT_EQ(::sigaction(SIGUSR1, &action, &previous), 0);

    this->m_numCalls = 100;
    this->m_ticks = 0;

    // At the limit: the timer is armed and waits, an interval this long never expiring within the test
    std::atomic<bool> returned(false);
    std::thread timerThread([this, limit, &returned]() {
        this->component.startTimer(Fw::TimeInterval(limit, 0));
        returned = true;
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    EXPECT_FALSE(returned) << "The timer stopped instead of waiting out the interval";

    // quit() is only observed once the blocked read returns, so interrupt the read until the timer stops
    this->component.quit();
    for (U32 attempt = 0; (attempt < 2000) && (!returned); attempt++) {
        EXPECT_EQ(::pthread_kill(timerThread.native_handle(), SIGUSR1), 0);
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    ASSERT_TRUE(returned) << "The timer did not stop after quit()";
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
