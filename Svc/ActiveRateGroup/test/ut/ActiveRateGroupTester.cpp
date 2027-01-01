/*
 * \author Tim Canham
 * \file
 * \brief
 *
 * This file is the test component for the active rate group unit test.
 *
 * Code Generated Source Code Header
 *
 *   Copyright 2014-2015, by the California Institute of Technology.
 *   ALL RIGHTS RESERVED. United States Government Sponsorship
 *   acknowledged.
 *
 */

#include <gtest/gtest.h>
#include <Fw/Test/UnitTest.hpp>
#include <Svc/ActiveRateGroup/test/ut/ActiveRateGroupTester.hpp>
#include <config/ActiveRateGroupCfg.hpp>

#include <cstdio>
#include <cstring>
#include <limits>

namespace Svc {
ActiveRateGroupTester::ActiveRateGroupTester(Svc::ActiveRateGroup& inst)
    : ActiveRateGroupGTestBase("testerbase", 100),
      m_impl(inst),
      m_causeOverrun(false),
      m_callOrder(0),
      m_tickRequested(false),
      m_tickDelivered(false),
      m_concurrent(false) {
    this->clearPortCalls();
}

void ActiveRateGroupTester::clearPortCalls() {
    memset(this->m_callLog, 0, sizeof(this->m_callLog));
    this->m_callOrder = 0;
}

ActiveRateGroupTester::~ActiveRateGroupTester() {
    this->m_impl.deinit();
}

void ActiveRateGroupTester::from_RateGroupMemberOut_handler(FwIndexType portNum, U32 context) {
    ASSERT_TRUE(portNum < static_cast<FwIndexType>(FW_NUM_ARRAY_ELEMENTS(m_impl.m_RateGroupMemberOut_OutputPort)));
    this->m_callLog[portNum].portCalled = true;
    this->m_callLog[portNum].contextVal = context;
    this->m_callLog[portNum].order = this->m_callOrder++;
    // we can cause an overrun by calling the cycle port in the middle of the rate
    // group execution
    if (this->m_causeOverrun) {
        this->invoke_to_CycleIn(0, this->m_overrunStart);
        this->m_causeOverrun = false;
    }
    // cross-thread variant: hand off to the caller task mid-cycle. Relaxed so the handshake
    // itself adds no happens-before edge between the caller's set and the handler's clear/check.
    if (this->m_concurrent && (portNum == 0)) {
        this->m_tickRequested.store(true, std::memory_order_relaxed);
        while (!this->m_tickDelivered.load(std::memory_order_relaxed)) {
        }
        this->m_concurrent = false;
    }
}

void ActiveRateGroupTester::cycleCallerTask(void* ptr) {
    ActiveRateGroupTester* tester = static_cast<ActiveRateGroupTester*>(ptr);
    while (!tester->m_tickRequested.load(std::memory_order_relaxed)) {
    }
    Os::RawTime zero;
    tester->invoke_to_CycleIn(0, zero);
    tester->m_tickDelivered.store(true, std::memory_order_relaxed);
}

void ActiveRateGroupTester::runConcurrentCycleSlip() {
    TEST_CASE(101.2.3, "Run cross-thread cycle slip scenario");
    this->clearEvents();
    this->clearTlm();
    this->clearPortCalls();
    ASSERT_FALSE(this->m_impl.m_cycleStarted.load());

    this->m_concurrent = true;
    Os::Task task;
    Os::Task::Arguments arguments(Fw::String("ArgCycleCaller"), ActiveRateGroupTester::cycleCallerTask, this);
    ASSERT_EQ(Os::Task::Status::OP_OK, task.start(arguments));

    // first tick from this thread; while its cycle runs, the caller task delivers the second tick
    Os::RawTime zero;
    this->invoke_to_CycleIn(0, zero);
    this->m_impl.doDispatch();
    ASSERT_EQ(Os::Task::Status::OP_OK, task.join());

    // the tick set on the caller thread was seen on the component thread
    REQUIREMENT("ARG-004");
    ASSERT_TRUE(this->m_impl.m_cycleStarted.load());
    ASSERT_EQ(this->m_impl.m_cycles, 1u);
    ASSERT_EQ(this->m_impl.m_cycleSlips, 1u);
    ASSERT_EVENTS_RateGroupCycleSlip_SIZE(1);
    ASSERT_EVENTS_RateGroupCycleSlip(0, 0u);
    ASSERT_TLM_RgCycleSlips_SIZE(1);
    ASSERT_TLM_RgCycleSlips(0, 1u);

    // the second tick is still queued and runs as a clean cycle
    this->clearEvents();
    this->clearTlm();
    this->m_impl.doDispatch();
    ASSERT_FALSE(this->m_impl.m_cycleStarted.load());
    ASSERT_EQ(this->m_impl.m_cycles, 2u);
    ASSERT_EQ(this->m_impl.m_cycleSlips, 1u);
    ASSERT_EVENTS_RateGroupCycleSlip_SIZE(0);
    ASSERT_TLM_RgCycleSlips_SIZE(0);
}

void ActiveRateGroupTester::runConcurrentCycleDrop() {
    TEST_CASE(101.3.2, "Run cross-thread dropped cycle scenario");
    REQUIREMENT("ARG-007");
    this->clearHistory();
    this->clearPortCalls();

    // The component queue holds one message. The member handler fills it from this thread, then
    // the caller task sends a tick to the full queue while the cycle is still running.
    this->m_causeOverrun = true;
    this->m_concurrent = true;
    Os::Task task;
    Os::Task::Arguments arguments(Fw::String("ArgCycleCaller"), ActiveRateGroupTester::cycleCallerTask, this);
    ASSERT_EQ(Os::Task::Status::OP_OK, task.start(arguments));

    ASSERT_EQ(Os::RawTime::OP_OK, this->m_overrunStart.now());
    this->invoke_to_CycleIn(0, this->m_overrunStart);
    this->m_impl.doDispatch();
    ASSERT_EQ(Os::Task::Status::OP_OK, task.join());

    // the drop counted on the caller thread was read on the component thread
    ASSERT_TLM_RgDroppedMessages_SIZE(1);
    ASSERT_TLM_RgDroppedMessages(0, 1u);
    ASSERT_TLM_RgQueuedMessages_SIZE(1);
    ASSERT_TLM_RgQueuedMessages(0, 1u);
}

void ActiveRateGroupTester ::from_PingOut_handler(const FwIndexType portNum, U32 key) {
    this->pushFromPortEntry_PingOut(key);
}

void ActiveRateGroupTester::runNominal(U32 contexts[], FwIndexType numContexts, FwEnumStoreType instance) {
    TEST_CASE(101.1.1, "Run nominal rate group execution");

    // clear events
    this->clearEvents();
    this->clearTlm();
    // call the preamble
    this->m_impl.preamble();
    // verify "task started" event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_RateGroupStarted_SIZE(1);

    Os::RawTime time;
    time.now();

    // clear port call log
    this->clearPortCalls();
    // verify cycle start flag is NOT set
    ASSERT_FALSE(this->m_impl.m_cycleStarted.load());
    // call active rate group with time val
    this->invoke_to_CycleIn(0, time);
    // verify cycle started flag is set
    ASSERT_TRUE(this->m_impl.m_cycleStarted.load());
    // call doDispatch() for ActiveRateGroup
    REQUIREMENT("ARG-001");
    this->m_impl.doDispatch();
    // verify cycle started flag is reset
    ASSERT_FALSE(this->m_impl.m_cycleStarted.load());
    // check calls
    REQUIREMENT("ARG-002");
    for (FwIndexType portNum = 0;
         portNum < static_cast<FwIndexType>(FW_NUM_ARRAY_ELEMENTS(this->m_impl.m_RateGroupMemberOut_OutputPort));
         portNum++) {
        ASSERT_TRUE(this->m_callLog[portNum].portCalled);
        ASSERT_EQ(this->m_callLog[portNum].contextVal, contexts[portNum]);
        ASSERT_EQ(this->m_callLog[portNum].order, portNum);
    }
    // Timer should be non-zero
    REQUIREMENT("ARG-003");

    // Should have gotten write of size
    ASSERT_TLM_SIZE(1);
    // Should not have slip
    ASSERT_EVENTS_RateGroupCycleSlip_SIZE(0);
    // Should not have increased cycle slip counter
    ASSERT_TLM_RgCycleSlips_SIZE(0);
    // A single on-time cycle has no interval, backlog or drops to report
    ASSERT_TLM_RgMaxCycleInterval_SIZE(0);
    ASSERT_TLM_RgQueuedMessages_SIZE(0);
    ASSERT_TLM_RgDroppedMessages_SIZE(0);
}

void ActiveRateGroupTester::runCycleOverrun(U32 contexts[], FwIndexType numContexts, FwEnumStoreType instance) {
    TEST_CASE(101.2.1, "Run cycle slip scenario");
    // call the preamble
    this->m_impl.preamble();
    // verify "task started" event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_RateGroupStarted_SIZE(1);

    // NOTE: The value of the timestamp is not relevant to this test ?
    Os::RawTime zero_time;

    // run some more cycles to verify that event is sent and telemetry is updated
    for (FwIndexType cycle = 0; cycle < ACTIVE_RATE_GROUP_OVERRUN_THROTTLE; cycle++) {
        // clear events
        this->clearEvents();
        // clear port call log
        this->clearPortCalls();
        // clear telemetry log
        this->clearTlm();
        // verify cycle start flag is NOT set on first cycle
        if (0 == cycle) {
            ASSERT_FALSE(this->m_impl.m_cycleStarted.load());
        } else {
            ASSERT_TRUE(this->m_impl.m_cycleStarted.load());
        }
        // set flag to cause overrun
        this->m_causeOverrun = true;
        // call active rate group with timer val
        this->invoke_to_CycleIn(0, zero_time);
        // verify cycle started flag is set
        ASSERT_TRUE(this->m_impl.m_cycleStarted.load());
        // call doDispatch() for ActiveRateGroup
        this->m_impl.doDispatch();
        // verify cycle started flag is still set
        ASSERT_TRUE(this->m_impl.m_cycleStarted.load());
        // verify cycle count
        ASSERT_EQ(this->m_impl.m_cycles, static_cast<U32>(cycle) + 1);

        // check calls
        for (FwIndexType portNum = 0;
             portNum < static_cast<FwIndexType>(FW_NUM_ARRAY_ELEMENTS(this->m_impl.m_RateGroupMemberOut_OutputPort));
             portNum++) {
            ASSERT_TRUE(this->m_callLog[portNum].portCalled == true);
        }
        REQUIREMENT("ARG-004");
        // verify overrun event
        ASSERT_EVENTS_RateGroupCycleSlip_SIZE(1);
        ASSERT_EVENTS_RateGroupCycleSlip(0, static_cast<U32>(cycle));

        // verify cycle slip counter is counting up
        ASSERT_EQ(this->m_impl.m_overrunThrottle, cycle + 1);

        // check to see if max time was put out
        if (this->tlmHistory_RgMaxTime->size() == 1) {
            ASSERT_TLM_SIZE(3);
        } else {
            ASSERT_TLM_SIZE(2);
        }
        ASSERT_TLM_RgCycleSlips_SIZE(1);
        ASSERT_TLM_RgCycleSlips(0, static_cast<U32>(cycle) + 1);
        // each slipped cycle leaves one more cycle message in the queue
        ASSERT_TLM_RgQueuedMessages_SIZE(1);
        ASSERT_TLM_RgQueuedMessages(0, static_cast<U32>(cycle) + 1);
    }

    // Running one more time should show event throttled

    // clear events
    this->clearEvents();
    // clear port call log
    this->clearPortCalls();
    // clear telemetry log
    this->clearTlm();
    // verify cycle start flag is NOT set on first cycle
    ASSERT_TRUE(this->m_impl.m_cycleStarted.load());
    // set flag to cause overrun
    this->m_causeOverrun = true;
    // call active rate group with timer val
    this->invoke_to_CycleIn(0, zero_time);
    // verify cycle started flag is set from previous cycle slip
    ASSERT_TRUE(this->m_impl.m_cycleStarted.load());
    // call doDispatch() for ActiveRateGroup
    this->m_impl.doDispatch();
    // verify cycle started flag is still set
    ASSERT_TRUE(this->m_impl.m_cycleStarted.load());
    // verify cycle count
    ASSERT_EQ(this->m_impl.m_cycles, static_cast<U32>(ACTIVE_RATE_GROUP_OVERRUN_THROTTLE) + 1);
    // check calls
    for (FwIndexType portNum = 0;
         portNum < static_cast<FwIndexType>(FW_NUM_ARRAY_ELEMENTS(this->m_impl.m_RateGroupMemberOut_OutputPort));
         portNum++) {
        ASSERT_TRUE(this->m_callLog[portNum].portCalled == true);
    }
    // verify overrun event is NOT sent since throttled
    ASSERT_EVENTS_SIZE(0);
    ASSERT_EVENTS_RateGroupCycleSlip_SIZE(0);

    // verify cycle slip counter is counting up
    ASSERT_EQ(this->m_impl.m_overrunThrottle, ACTIVE_RATE_GROUP_OVERRUN_THROTTLE);

    // verify channel updated
    // check to see if max time was put out
    if (this->tlmHistory_RgMaxTime->size() == 1) {
        ASSERT_TLM_SIZE(3);
    } else {
        ASSERT_TLM_SIZE(2);
    }
    ASSERT_TLM_RgCycleSlips_SIZE(1);
    ASSERT_TLM_RgCycleSlips(0, static_cast<U32>(ACTIVE_RATE_GROUP_OVERRUN_THROTTLE) + 1);
    ASSERT_TLM_RgQueuedMessages_SIZE(1);
    ASSERT_TLM_RgQueuedMessages(0, static_cast<U32>(ACTIVE_RATE_GROUP_OVERRUN_THROTTLE) + 1);

    // A good cycle should count down the throttle value

    // clear events
    this->clearEvents();
    // clear port call log
    this->clearPortCalls();
    // clear telemetry log
    this->clearTlm();
    // verify cycle start flag is NOT set on first cycle
    ASSERT_TRUE(this->m_impl.m_cycleStarted.load());
    // set flag to prevent overrun
    this->m_causeOverrun = false;
    // call active rate group with timer val
    this->invoke_to_CycleIn(0, zero_time);
    // verify cycle started flag is set from previous cycle slip
    ASSERT_TRUE(this->m_impl.m_cycleStarted.load());
    // call doDispatch() for ActiveRateGroup
    this->m_impl.doDispatch();
    // verify cycle started flag is not set
    ASSERT_FALSE(this->m_impl.m_cycleStarted.load());
    // verify cycle count
    ASSERT_EQ(this->m_impl.m_cycles, static_cast<U32>(ACTIVE_RATE_GROUP_OVERRUN_THROTTLE) + 2);
    // check calls
    for (FwIndexType portNum = 0;
         portNum < static_cast<FwIndexType>(FW_NUM_ARRAY_ELEMENTS(this->m_impl.m_RateGroupMemberOut_OutputPort));
         portNum++) {
        ASSERT_TRUE(this->m_callLog[portNum].portCalled == true);
    }

    // verify overrun event is NOT sent since good cycle
    ASSERT_EVENTS_SIZE(0);
    ASSERT_EVENTS_RateGroupCycleSlip_SIZE(0);
    // verify cycle slip counter is counting down
    ASSERT_EQ(this->m_impl.m_overrunThrottle, ACTIVE_RATE_GROUP_OVERRUN_THROTTLE - 1);

    // verify slip channel not updated; the cycles queued by the earlier slips are still reported
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_RgCycleSlips_SIZE(0);
    ASSERT_TLM_RgQueuedMessages_SIZE(1);
    ASSERT_TLM_RgQueuedMessages(0, static_cast<U32>(ACTIVE_RATE_GROUP_OVERRUN_THROTTLE) + 1);

    // Now one more slip to verify event is sent again

    // clear events
    this->clearEvents();
    // clear port call log
    this->clearPortCalls();
    // clear telemetry log
    this->clearTlm();
    // verify cycle start flag is set on cycle
    ASSERT_FALSE(this->m_impl.m_cycleStarted.load());
    // set flag to cause overrun
    this->m_causeOverrun = true;
    // call active rate group with timer val
    this->invoke_to_CycleIn(0, zero_time);
    // verify cycle started flag is set from port call
    ASSERT_TRUE(this->m_impl.m_cycleStarted.load());
    // call doDispatch() for ActiveRateGroup
    this->m_impl.doDispatch();
    // verify cycle started flag is still set
    ASSERT_TRUE(this->m_impl.m_cycleStarted.load());
    // verify cycle count
    ASSERT_EQ(this->m_impl.m_cycles, static_cast<U32>(ACTIVE_RATE_GROUP_OVERRUN_THROTTLE) + 3);
    // check calls
    for (FwIndexType portNum = 0;
         portNum < static_cast<FwIndexType>(FW_NUM_ARRAY_ELEMENTS(this->m_impl.m_RateGroupMemberOut_OutputPort));
         portNum++) {
        ASSERT_TRUE(this->m_callLog[portNum].portCalled == true);
    }
    // verify overrun event is sent
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_RateGroupCycleSlip_SIZE(1);
    // verify cycle slip counter is counting up
    ASSERT_EQ(this->m_impl.m_overrunThrottle, ACTIVE_RATE_GROUP_OVERRUN_THROTTLE);

    // verify channel updated
    // check to see if max time was put out
    if (this->tlmHistory_RgMaxTime->size() == 1) {
        ASSERT_TLM_SIZE(3);
    } else {
        ASSERT_TLM_SIZE(2);
    }
    ASSERT_TLM_RgCycleSlips_SIZE(1);
    ASSERT_TLM_RgCycleSlips(0, static_cast<U32>(ACTIVE_RATE_GROUP_OVERRUN_THROTTLE) + 2);
    ASSERT_TLM_RgQueuedMessages_SIZE(1);
    ASSERT_TLM_RgQueuedMessages(0, static_cast<U32>(ACTIVE_RATE_GROUP_OVERRUN_THROTTLE) + 2);
}

void ActiveRateGroupTester::runCycleDiagnostics(FwSizeType queueDepth) {
    TEST_CASE(101.3.1, "Run cycle interval, queued message and dropped message telemetry scenario");
    REQUIREMENT("ARG-005");
    REQUIREMENT("ARG-006");
    REQUIREMENT("ARG-007");

    // Three strictly increasing times t0 < t1 < t2
    static constexpr FwSizeType NUM_TIMES = 3;
    Os::RawTime times[NUM_TIMES];
    for (FwSizeType i = 0; i < NUM_TIMES; i++) {
        ASSERT_EQ(Os::RawTime::OP_OK, times[i].now());
        if (i > 0) {
            U32 stepUsec = 0;
            ASSERT_EQ(Os::RawTime::OP_OK, times[i].getDiffUsec(times[i - 1], stepUsec));
            ASSERT_GT(stepUsec, 0u);
        }
        ASSERT_EQ(Os::Task::Status::OP_OK, Os::Task::delay(Fw::TimeInterval(0, 1000)));
    }
    // Cycle starts t1, t2, t0, t1: the intervals are (t2 - t1), then the longer (t2 - t0), then the shorter (t1 - t0)
    static constexpr FwSizeType NUM_STARTS = 4;
    const Os::RawTime starts[NUM_STARTS] = {times[1], times[2], times[0], times[1]};
    U32 intervals[NUM_STARTS - 1] = {};
    for (FwSizeType i = 1; i < NUM_STARTS; i++) {
        ASSERT_EQ(Os::RawTime::OP_OK, starts[i].getDiffUsec(starts[i - 1], intervals[i - 1]));
    }
    ASSERT_GT(intervals[0], 0u);
    ASSERT_GT(intervals[1], intervals[0]);
    ASSERT_LT(intervals[2], intervals[1]);
    Os::RawTime start;

    // First cycle, alone in the queue: no previous cycle, no backlog, no drops
    this->clearHistory();
    start = starts[0];
    this->invoke_to_CycleIn(0, start);
    this->m_impl.doDispatch();
    ASSERT_TLM_RgMaxCycleInterval_SIZE(0);
    ASSERT_TLM_RgQueuedMessages_SIZE(0);
    ASSERT_TLM_RgDroppedMessages_SIZE(0);

    // Second cycle reports the first interval; a ping queued behind it is reported as backlog
    this->clearHistory();
    start = starts[1];
    this->invoke_to_CycleIn(0, start);
    this->invoke_to_PingIn(0, 0x456);
    this->m_impl.doDispatch();
    ASSERT_TLM_RgMaxCycleInterval_SIZE(1);
    ASSERT_TLM_RgMaxCycleInterval(0, intervals[0]);
    ASSERT_TLM_RgQueuedMessages_SIZE(1);
    ASSERT_TLM_RgQueuedMessages(0, 1u);
    ASSERT_TLM_RgDroppedMessages_SIZE(0);
    // A ping reports nothing
    this->clearHistory();
    this->m_impl.doDispatch();
    ASSERT_TLM_SIZE(0);

    // A longer interval raises the maximum
    this->clearHistory();
    start = starts[2];
    this->invoke_to_CycleIn(0, start);
    this->m_impl.doDispatch();
    ASSERT_TLM_RgMaxCycleInterval_SIZE(1);
    ASSERT_TLM_RgMaxCycleInterval(0, intervals[1]);
    // The backlog reported by the previous cycle has cleared: reported once as zero
    ASSERT_TLM_RgQueuedMessages_SIZE(1);
    ASSERT_TLM_RgQueuedMessages(0, 0u);

    // A shorter interval does not
    this->clearHistory();
    start = starts[3];
    this->invoke_to_CycleIn(0, start);
    this->m_impl.doDispatch();
    ASSERT_TLM_RgMaxCycleInterval_SIZE(0);
    ASSERT_TLM_RgQueuedMessages_SIZE(0);
    ASSERT_TLM_RgDroppedMessages_SIZE(0);

    // Fill the queue with cycles, then overflow it with one cycle and one ping
    this->clearHistory();
    for (FwSizeType i = 0; i < queueDepth; i++) {
        this->invoke_to_CycleIn(0, start);
    }
    this->invoke_to_CycleIn(0, start);
    this->invoke_to_PingIn(0, 0x789);
    ASSERT_TLM_SIZE(0);

    // Each queued cycle reports the remaining backlog; the drop count is reported once
    for (FwSizeType i = 0; i < queueDepth; i++) {
        this->clearHistory();
        this->m_impl.doDispatch();
        ASSERT_TLM_RgMaxCycleInterval_SIZE(0);
        // the last cycle reports the cleared backlog as zero
        const FwSizeType remaining = queueDepth - i - 1;
        ASSERT_TLM_RgQueuedMessages_SIZE(1);
        ASSERT_TLM_RgQueuedMessages(0, static_cast<U32>(remaining));
        if (i == 0) {
            ASSERT_TLM_RgDroppedMessages_SIZE(1);
            ASSERT_TLM_RgDroppedMessages(0, 2u);
        } else {
            ASSERT_TLM_RgDroppedMessages_SIZE(0);
        }
    }
    // The dropped ping was never answered
    ASSERT_from_PingOut_SIZE(0);

    // A cycle after the cleared backlog was reported writes nothing more
    this->clearHistory();
    this->invoke_to_CycleIn(0, start);
    this->m_impl.doDispatch();
    ASSERT_TLM_RgQueuedMessages_SIZE(0);

    // One more drop raises the count on the next cycle
    this->clearHistory();
    for (FwSizeType i = 0; i < queueDepth; i++) {
        this->invoke_to_PingIn(0, static_cast<U32>(i));
    }
    this->invoke_to_CycleIn(0, start);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.dispatchAvailableMessages());
    ASSERT_TLM_SIZE(0);
    this->invoke_to_CycleIn(0, start);
    this->m_impl.doDispatch();
    ASSERT_TLM_RgDroppedMessages_SIZE(1);
    ASSERT_TLM_RgDroppedMessages(0, 3u);

    // An interval too long for a U32 of microseconds saturates the channel. The raw time of this
    // platform serializes its seconds first, so a start two hours later is built through serialization.
    U8 storage[Os::RawTime::SERIALIZED_SIZE];
    Fw::ExternalSerializeBuffer buffer(storage, sizeof(storage));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, start.serializeTo(buffer));
    U32 seconds = 0;
    U32 nanoseconds = 0;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.deserializeTo(seconds));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.deserializeTo(nanoseconds));
    buffer.resetSer();
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(static_cast<U32>(seconds + 7200)));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(nanoseconds));
    Os::RawTime late;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, late.deserializeFrom(buffer));
    U32 lateInterval = 0;
    ASSERT_EQ(Os::RawTime::OP_OVERFLOW, late.getDiffUsec(start, lateInterval));
    this->clearHistory();
    this->invoke_to_CycleIn(0, late);
    this->m_impl.doDispatch();
    ASSERT_TLM_RgMaxCycleInterval_SIZE(1);
    ASSERT_TLM_RgMaxCycleInterval(0, std::numeric_limits<U32>::max());
}

void ActiveRateGroupTester::runPingTest() {
    // invoke ping port
    this->invoke_to_PingIn(0, 0x123);
    // dispatch message
    this->m_impl.doDispatch();
    // look for return port call
    ASSERT_FROM_PORT_HISTORY_SIZE(1);
    // look for key
    ASSERT_from_PingOut(0, 0x123);
}

}  // namespace Svc
