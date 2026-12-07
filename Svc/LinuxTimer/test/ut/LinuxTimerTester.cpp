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
    this->m_ticks = 0;
    this->component.startTimer(Fw::TimeInterval(1, 0));
    // startTimer() returns once the handler has quit the timer on the fifth tick
    ASSERT_EQ(this->m_ticks, static_cast<U32>(5));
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
    // A failed installation is a broken test setup, not an unsupported platform
    ASSERT_EQ(sigemptyset(&action.sa_mask), 0);
    ASSERT_EQ(::sigaction(SIGUSR1, &action, &previous), 0);

    // Keep the shared handler from quitting the timer on a tick this test does not expect
    this->m_numCalls = 100;
    this->m_ticks = 0;

    // An interval longer than the test window keeps real expirations out of the measurement
    std::thread timerThread([this]() { this->component.startTimer(Fw::TimeInterval(5, 0)); });

    // Interrupt repeatedly so that at least one signal lands while the timer thread is blocked
    // in the read, even on a runner slow enough to delay the thread's first read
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

void LinuxTimerTester ::realExpirationTest() {
    // Positive control for interruptedReadTest: interrupts before the first expiration must not
    // tick, and the real expiration that follows must produce exactly one tick.
    this->m_numCalls = 1;
    this->m_ticks = 0;

#if defined TGT_OS_TYPE_LINUX
    struct sigaction action{};
    struct sigaction previous{};
    action.sa_handler = &discardSignal;
    action.sa_flags = 0;
    ASSERT_EQ(sigemptyset(&action.sa_mask), 0);
    ASSERT_EQ(::sigaction(SIGUSR1, &action, &previous), 0);
#endif

    // A two second interval leaves a ten-fold margin over the ~200 ms interrupt window below, so a
    // heavily loaded or ThreadSanitizer-slowed runner cannot let a real expiration into it
    std::thread timerThread([this]() { this->component.startTimer(Fw::TimeInterval(2, 0)); });

#if defined TGT_OS_TYPE_LINUX
    // Every signal here lands before the first expiration, so the timer thread is still blocked
    // in the read and none of these interrupts may produce a tick
    for (U32 i = 0; i < 8; i++) {
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
        EXPECT_EQ(::pthread_kill(timerThread.native_handle(), SIGUSR1), 0);
    }
#endif

    // The first expiration is still over a second away, so any tick counted here came from an
    // interrupt. Without this check the test would pass on the pre-fix loop too: the first EINTR
    // would tick once, the handler (m_numCalls = 1) would quit, and the next EINTR would end the
    // loop, for the same final count of one.
    EXPECT_EQ(this->m_ticks, static_cast<U32>(0));

    // The first real expiration ticks and the handler quits the timer; the loop then returns at
    // the following iteration, so the join does not need another interrupt
    timerThread.join();

#if defined TGT_OS_TYPE_LINUX
    EXPECT_EQ(::sigaction(SIGUSR1, &previous, nullptr), 0);
#endif
    EXPECT_EQ(this->m_ticks, static_cast<U32>(1));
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
