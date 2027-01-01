// ======================================================================
// \title  Group.cpp
// \brief  Rule implementations for the Group rule group
//
// The rules drive ActiveRateGroup through its input ports and public
// configure calls and check only what leaves the component (member port
// calls, events, telemetry, ping responses). Queued messages are
// dispatched one at a time on the test thread; a cycle slip is produced
// the way it happens in flight, by a new CycleIn arriving while the
// members of the current cycle are running.
// ======================================================================

#include <Fw/Test/UnitTest.hpp>
#include <Os/RawTime.hpp>
#include <config/ActiveRateGroupCfg.hpp>
#include "STest/Pick/Pick.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "Svc/ActiveRateGroup/test/ut/ActiveRateGroupTester.hpp"

namespace Svc {

constexpr FwIndexType ActiveRateGroupTester::RULES_NUM_PORTS;
constexpr FwSizeType ActiveRateGroupTester::RULES_QUEUE_DEPTH;

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------

bool ActiveRateGroupTester::rulesIsConnected(FwIndexType port) const {
    return (port % this->m_rulesConnectEvery) == 0;
}

void ActiveRateGroupTester::rulesPickContexts() {
    for (FwIndexType port = 0; port < RULES_NUM_PORTS; port++) {
        this->m_rulesContexts[port] = STest::Pick::any();
    }
}

void ActiveRateGroupTester::rulesSendCycle() {
    Os::RawTime cycleStart;
    ASSERT_EQ(Os::RawTime::OP_OK, cycleStart.now());
    this->invoke_to_CycleIn(0, cycleStart);
    // CycleIn is declared "drop": a cycle sent to a full queue is discarded
    if (this->m_rulesQueue.size() < RULES_QUEUE_DEPTH) {
        this->m_rulesQueue.push_back({true, 0, cycleStart});
    } else {
        this->m_rulesDropped++;
    }
}

void ActiveRateGroupTester::rulesSendPing() {
    const U32 key = STest::Pick::any();
    this->invoke_to_PingIn(0, key);
    // PingIn is declared "drop": a ping sent to a full queue is discarded
    if (this->m_rulesQueue.size() < RULES_QUEUE_DEPTH) {
        this->m_rulesQueue.push_back({false, key, Os::RawTime()});
    } else {
        this->m_rulesDropped++;
    }
}

void ActiveRateGroupTester::rulesDispatchHead(bool slip) {
    ASSERT_FALSE(this->m_rulesQueue.empty());
    const RulesMessage message = this->m_rulesQueue.front();
    this->m_rulesQueue.pop_front();
    this->clearHistory();
    this->clearPortCalls();
    // The existing member handler delivers the next cycle from inside the first member call
    this->m_causeOverrun = slip && message.isCycle;
    ASSERT_EQ(Os::RawTime::OP_OK, this->m_overrunStart.now());
    this->m_impl.doDispatch();
    const bool slipDelivered = slip && message.isCycle && !this->m_causeOverrun;
    this->m_causeOverrun = false;
    if (slipDelivered) {
        this->m_rulesQueue.push_back({true, 0, this->m_overrunStart});
    }

    if (!message.isCycle) {
        ASSERT_from_PingOut_SIZE(1);
        ASSERT_from_PingOut(0, message.key);
        ASSERT_EQ(0, this->m_callOrder);
        ASSERT_EVENTS_SIZE(0);
        ASSERT_TLM_SIZE(0);
        return;
    }

    // Every connected member is called once, in port order, with its context
    FwIndexType called = 0;
    for (FwIndexType port = 0; port < RULES_NUM_PORTS; port++) {
        ASSERT_EQ(this->rulesIsConnected(port), this->m_callLog[port].portCalled);
        if (this->rulesIsConnected(port)) {
            ASSERT_EQ(called, this->m_callLog[port].order);
            ASSERT_EQ(this->m_rulesContexts[port], this->m_callLog[port].contextVal);
            called++;
        }
    }
    ASSERT_EQ(called, this->m_callOrder);
    ASSERT_from_PingOut_SIZE(0);

    // RgMaxTime is "update on change": it never decreases and repeats are suppressed
    if (this->tlmHistory_RgMaxTime->size() > 0) {
        ASSERT_TLM_RgMaxTime_SIZE(1);
        const U32 reported = this->tlmHistory_RgMaxTime->at(0).arg;
        if (this->m_rulesMaxWritten) {
            ASSERT_GT(reported, this->m_rulesMax);
        }
        this->m_rulesMax = reported;
        this->m_rulesMaxWritten = true;
    } else {
        ASSERT_TRUE(this->m_rulesMaxWritten);
    }

    // RgMaxCycleInterval is written only when the time since the previous cycle start sets a new maximum
    if (this->m_rulesLastStartValid) {
        U32 interval = 0;
        (void)message.start.getDiffUsec(this->m_rulesLastStart, interval);
        if (interval > this->m_rulesMaxInterval) {
            this->m_rulesMaxInterval = interval;
            ASSERT_TLM_RgMaxCycleInterval_SIZE(1);
            ASSERT_TLM_RgMaxCycleInterval(0, interval);
        } else {
            ASSERT_TLM_RgMaxCycleInterval_SIZE(0);
        }
    } else {
        ASSERT_TLM_RgMaxCycleInterval_SIZE(0);
    }
    this->m_rulesLastStart = message.start;
    this->m_rulesLastStartValid = true;

    // RgQueuedMessages reports the messages left behind this cycle when there are any, and zero once after that
    if (this->m_rulesQueue.empty() && !this->m_rulesQueuedReported) {
        ASSERT_TLM_RgQueuedMessages_SIZE(0);
    } else {
        ASSERT_TLM_RgQueuedMessages_SIZE(1);
        ASSERT_TLM_RgQueuedMessages(0, static_cast<U32>(this->m_rulesQueue.size()));
    }
    this->m_rulesQueuedReported = !this->m_rulesQueue.empty();

    // RgDroppedMessages is "update on change" and is never written as zero
    if (this->m_rulesDropped != this->m_rulesDroppedReported) {
        ASSERT_TLM_RgDroppedMessages_SIZE(1);
        ASSERT_TLM_RgDroppedMessages(0, this->m_rulesDropped);
        this->m_rulesDroppedReported = this->m_rulesDropped;
    } else {
        ASSERT_TLM_RgDroppedMessages_SIZE(0);
    }

    ASSERT_EQ(slip, slipDelivered);
    if (slip) {
        // A slip is counted every time, but its event is throttled
        this->m_rulesSlips++;
        ASSERT_TLM_RgCycleSlips_SIZE(1);
        ASSERT_TLM_RgCycleSlips(0, this->m_rulesSlips);
        if (this->m_rulesThrottle < ACTIVE_RATE_GROUP_OVERRUN_THROTTLE) {
            ASSERT_EVENTS_SIZE(1);
            ASSERT_EVENTS_RateGroupCycleSlip_SIZE(1);
            ASSERT_EVENTS_RateGroupCycleSlip(0, this->m_rulesCycles);
            this->m_rulesThrottle++;
        } else {
            ASSERT_EVENTS_SIZE(0);
        }
    } else {
        // Each on-time cycle relaxes the throttle by one
        ASSERT_TLM_RgCycleSlips_SIZE(0);
        ASSERT_EVENTS_SIZE(0);
        if (this->m_rulesThrottle > 0) {
            this->m_rulesThrottle--;
        }
    }
    this->m_rulesCycles++;
}

void ActiveRateGroupTester::runRandomRules(U32 steps, FwIndexType connectEvery) {
    this->m_rulesConnectEvery = connectEvery;
    // The component must be configured before its first cycle
    this->rulesPickContexts();
    ActiveRateGroup::ContextArray contexts;
    for (FwIndexType port = 0; port < RULES_NUM_PORTS; port++) {
        contexts[static_cast<FwSizeType>(port)] = this->m_rulesContexts[port];
    }
    this->m_impl.configure(contexts);
    Group__QueueCycle queueCycle;
    Group__QueuePing queuePing;
    Group__Dispatch dispatch;
    Group__DispatchSlip dispatchSlip;
    Group__Overflow overflow;
    Group__Configure configure;
    Group__ConfigureDeprecated configureDeprecated;
    STest::Rule<ActiveRateGroupTester>* rules[] = {&queueCycle, &queuePing, &dispatch,           &dispatchSlip,
                                                   &overflow,   &configure, &configureDeprecated};
    STest::RandomScenario<ActiveRateGroupTester> random("Random Group rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
    STest::BoundedScenario<ActiveRateGroupTester> bounded("Bounded random Group rules", random, steps);
    const U32 applied = bounded.run(*this);
    ASSERT_EQ(steps, applied);
}

// ----------------------------------------------------------------------
// QueueCycle / QueuePing: nothing leaves the component until dispatch
// ----------------------------------------------------------------------

bool ActiveRateGroupTester::Group__QueueCycle__precondition() const {
    return this->m_rulesQueue.size() < RULES_QUEUE_DEPTH;
}

void ActiveRateGroupTester::Group__QueueCycle__action() {
    this->clearHistory();
    this->clearPortCalls();
    this->rulesSendCycle();
    ASSERT_EQ(0, this->m_callOrder);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(0);
}

bool ActiveRateGroupTester::Group__QueuePing__precondition() const {
    return this->m_rulesQueue.size() < RULES_QUEUE_DEPTH;
}

void ActiveRateGroupTester::Group__QueuePing__action() {
    this->clearHistory();
    this->clearPortCalls();
    this->rulesSendPing();
    ASSERT_from_PingOut_SIZE(0);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(0);
}

// ----------------------------------------------------------------------
// Dispatch: messages leave the queue in arrival order
// ----------------------------------------------------------------------

bool ActiveRateGroupTester::Group__Dispatch__precondition() const {
    return !this->m_rulesQueue.empty();
}

void ActiveRateGroupTester::Group__Dispatch__action() {
    this->rulesDispatchHead(false);
}

// ----------------------------------------------------------------------
// DispatchSlip: the next cycle arrives before the current one finishes
// ----------------------------------------------------------------------

bool ActiveRateGroupTester::Group__DispatchSlip__precondition() const {
    return !this->m_rulesQueue.empty() && this->m_rulesQueue.front().isCycle;
}

void ActiveRateGroupTester::Group__DispatchSlip__action() {
    this->rulesDispatchHead(true);
}

// ----------------------------------------------------------------------
// Overflow: messages sent to a full queue are dropped without effect
// ----------------------------------------------------------------------

bool ActiveRateGroupTester::Group__Overflow__precondition() const {
    return true;
}

void ActiveRateGroupTester::Group__Overflow__action() {
    this->clearHistory();
    this->clearPortCalls();
    while (this->m_rulesQueue.size() < RULES_QUEUE_DEPTH) {
        this->rulesSendPing();
    }
    this->rulesSendCycle();
    this->rulesSendPing();
    ASSERT_EQ(RULES_QUEUE_DEPTH, this->m_rulesQueue.size());
    // Drain: exactly the messages that fit come out, in order, and no cycle slips
    while (!this->m_rulesQueue.empty()) {
        this->rulesDispatchHead(false);
    }
}

// ----------------------------------------------------------------------
// Configure / ConfigureDeprecated: later cycles use the new contexts
// ----------------------------------------------------------------------

bool ActiveRateGroupTester::Group__Configure__precondition() const {
    return true;
}

void ActiveRateGroupTester::Group__Configure__action() {
    this->clearHistory();
    this->clearPortCalls();
    this->rulesPickContexts();
    ActiveRateGroup::ContextArray contexts;
    for (FwIndexType port = 0; port < RULES_NUM_PORTS; port++) {
        contexts[static_cast<FwSizeType>(port)] = this->m_rulesContexts[port];
    }
    this->m_impl.configure(contexts);
    ASSERT_EQ(0, this->m_callOrder);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(0);
}

bool ActiveRateGroupTester::Group__ConfigureDeprecated__precondition() const {
    return true;
}

void ActiveRateGroupTester::Group__ConfigureDeprecated__action() {
    this->clearHistory();
    this->clearPortCalls();
    this->rulesPickContexts();
// The pointer interface is deprecated but still part of the public interface, so it is still tested
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
    this->m_impl.configure(this->m_rulesContexts, RULES_NUM_PORTS);
#pragma GCC diagnostic pop
    ASSERT_EQ(0, this->m_callOrder);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(0);
}

}  // namespace Svc
