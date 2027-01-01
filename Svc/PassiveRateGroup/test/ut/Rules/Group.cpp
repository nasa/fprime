// ======================================================================
// \title  Group.cpp
// \brief  Rule implementations for the Group rule group
//
// The rules drive PassiveRateGroup through its input ports, command and
// public configure calls and check only what leaves the component
// (member port calls, telemetry, command responses).
// ======================================================================

#include <Fw/Test/UnitTest.hpp>
#include <Os/RawTime.hpp>
#include <algorithm>
#include "STest/Pick/Pick.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "Svc/PassiveRateGroup/test/ut/PassiveRateGroupTester.hpp"

namespace Svc {

constexpr FwIndexType PassiveRateGroupTester::RULES_NUM_PORTS;

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------

bool PassiveRateGroupTester::rulesIsConnected(FwIndexType port) const {
    return (port % this->m_rulesConnectEvery) == 0;
}

void PassiveRateGroupTester::rulesPickContexts() {
    for (FwIndexType port = 0; port < RULES_NUM_PORTS; port++) {
        this->m_rulesContexts[port] = STest::Pick::any();
    }
}

void PassiveRateGroupTester::rulesCheckConfigureTelemetry() {
    // configure writes every channel so each has a value before the first cycle.
    // MaxCycleTime and PortCycleTimeHWM are "update on change" and may be suppressed when unchanged.
    ASSERT_TLM_CycleTime_SIZE(1);
    ASSERT_TLM_CycleTime(0, 0);
    ASSERT_TLM_CycleCount_SIZE(1);
    ASSERT_TLM_CycleCount(0, this->m_rulesCycles);
    ASSERT_TLM_PortCycleTime_SIZE(1);
    ASSERT_TLM_PortCycleTime(0, PassiveRateGroup_CycleTime());
    ASSERT_EQ(0, this->m_callOrder);
    // When the maxima are written they must carry the values expected since the last clear
    if (this->tlmHistory_MaxCycleTime->size() > 0) {
        ASSERT_TLM_MaxCycleTime_SIZE(1);
        ASSERT_TLM_MaxCycleTime(0, this->m_rulesMax);
        this->m_rulesMaxReported = this->m_rulesMax;
    } else {
        ASSERT_EQ(this->m_rulesMaxReported, this->m_rulesMax);
    }
    PassiveRateGroup_CycleTime expectedHwm;
    for (FwIndexType port = 0; port < RULES_NUM_PORTS; port++) {
        expectedHwm[static_cast<FwSizeType>(port)] = this->m_rulesPortHwm[port];
    }
    if (this->tlmHistory_PortCycleTimeHWM->size() > 0) {
        ASSERT_TLM_PortCycleTimeHWM_SIZE(1);
        ASSERT_TLM_PortCycleTimeHWM(0, expectedHwm);
        this->m_rulesPortHwmReported = expectedHwm;
    } else {
        ASSERT_EQ(this->m_rulesPortHwmReported, expectedHwm);
    }
    this->clearHistory();
    this->clearPortCalls();
}

void PassiveRateGroupTester::runRandomRules(U32 steps, FwIndexType connectEvery) {
    this->m_rulesConnectEvery = connectEvery;
    // Start from known contexts and a checked telemetry baseline
    this->clearHistory();
    this->clearPortCalls();
    this->clearPortCalls();
    this->rulesPickContexts();
    PassiveRateGroup::ContextArray contexts;
    for (FwIndexType port = 0; port < RULES_NUM_PORTS; port++) {
        contexts[static_cast<FwSizeType>(port)] = this->m_rulesContexts[port];
    }
    this->m_impl.configure(contexts);
    this->rulesCheckConfigureTelemetry();
    Group__Cycle cycle;
    Group__ClearStatistics clearStatistics;
    Group__Configure configure;
    Group__ConfigureDeprecated configureDeprecated;
    STest::Rule<PassiveRateGroupTester>* rules[] = {&cycle, &clearStatistics, &configure, &configureDeprecated};
    STest::RandomScenario<PassiveRateGroupTester> random("Random Group rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
    STest::BoundedScenario<PassiveRateGroupTester> bounded("Bounded random Group rules", random, steps);
    const U32 applied = bounded.run(*this);
    ASSERT_EQ(steps, applied);
}

// ----------------------------------------------------------------------
// Cycle: every connected member is called once, in port order, with its
// context, and the cycle statistics are reported
// ----------------------------------------------------------------------

bool PassiveRateGroupTester::Group__Cycle__precondition() const {
    return true;
}

void PassiveRateGroupTester::Group__Cycle__action() {
    this->clearHistory();
    this->clearPortCalls();
    Os::RawTime cycleStart;
    ASSERT_EQ(Os::RawTime::OP_OK, cycleStart.now());
    this->invoke_to_CycleIn(0, cycleStart);
    this->m_rulesCycles++;

    // Member calls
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

    // Cycle count and cycle time are written every cycle
    ASSERT_TLM_CycleCount_SIZE(1);
    ASSERT_TLM_CycleCount(0, this->m_rulesCycles);
    ASSERT_TLM_CycleTime_SIZE(1);
    const U32 cycleTime = this->tlmHistory_CycleTime->at(0).arg;

    // The maximum is written only when it changes
    this->m_rulesMax = std::max(this->m_rulesMax, cycleTime);
    if (this->m_rulesMax != this->m_rulesMaxReported) {
        ASSERT_TLM_MaxCycleTime_SIZE(1);
        ASSERT_TLM_MaxCycleTime(0, this->m_rulesMax);
        this->m_rulesMaxReported = this->m_rulesMax;
    } else {
        ASSERT_TLM_MaxCycleTime_SIZE(0);
    }

    // Per-port times: unconnected ports report zero and the whole cycle bounds each port
    ASSERT_TLM_PortCycleTime_SIZE(1);
    const PassiveRateGroup_CycleTime portTimes = this->tlmHistory_PortCycleTime->at(0).arg;
    PassiveRateGroup_CycleTime expectedHwm;
    for (FwIndexType port = 0; port < RULES_NUM_PORTS; port++) {
        const U32 portTime = portTimes[static_cast<FwSizeType>(port)];
        if (!this->rulesIsConnected(port)) {
            ASSERT_EQ(0U, portTime);
        }
        ASSERT_LE(portTime, cycleTime);
        this->m_rulesPortHwm[port] = std::max(this->m_rulesPortHwm[port], portTime);
        expectedHwm[static_cast<FwSizeType>(port)] = this->m_rulesPortHwm[port];
    }
    if (expectedHwm != this->m_rulesPortHwmReported) {
        ASSERT_TLM_PortCycleTimeHWM_SIZE(1);
        ASSERT_TLM_PortCycleTimeHWM(0, expectedHwm);
        this->m_rulesPortHwmReported = expectedHwm;
    } else {
        ASSERT_TLM_PortCycleTimeHWM_SIZE(0);
    }
    ASSERT_CMD_RESPONSE_SIZE(0);
}

// ----------------------------------------------------------------------
// ClearStatistics: maxima restart from zero, the cycle count keeps running
// ----------------------------------------------------------------------

bool PassiveRateGroupTester::Group__ClearStatistics__precondition() const {
    return true;
}

void PassiveRateGroupTester::Group__ClearStatistics__action() {
    this->clearHistory();
    this->clearPortCalls();
    const U32 cmdSeq = this->m_rulesNextCmdSeq++;
    this->sendCmd_CLEAR_STATISTICS(0, cmdSeq);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PassiveRateGroup::OPCODE_CLEAR_STATISTICS, cmdSeq, Fw::CmdResponse::OK);
    ASSERT_TLM_SIZE(0);
    ASSERT_EQ(0, this->m_callOrder);
    this->m_rulesMax = 0;
    std::fill(this->m_rulesPortHwm, this->m_rulesPortHwm + RULES_NUM_PORTS, 0);
}

// ----------------------------------------------------------------------
// Configure / ConfigureDeprecated: later cycles use the new contexts
// ----------------------------------------------------------------------

bool PassiveRateGroupTester::Group__Configure__precondition() const {
    return true;
}

void PassiveRateGroupTester::Group__Configure__action() {
    this->clearHistory();
    this->clearPortCalls();
    this->rulesPickContexts();
    PassiveRateGroup::ContextArray contexts;
    for (FwIndexType port = 0; port < RULES_NUM_PORTS; port++) {
        contexts[static_cast<FwSizeType>(port)] = this->m_rulesContexts[port];
    }
    this->m_impl.configure(contexts);
    this->rulesCheckConfigureTelemetry();
}

bool PassiveRateGroupTester::Group__ConfigureDeprecated__precondition() const {
    return true;
}

void PassiveRateGroupTester::Group__ConfigureDeprecated__action() {
    this->clearHistory();
    this->clearPortCalls();
    this->rulesPickContexts();
// The pointer interface is deprecated but still part of the public interface, so it is still tested
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
    this->m_impl.configure(this->m_rulesContexts, RULES_NUM_PORTS);
#pragma GCC diagnostic pop
    this->rulesCheckConfigureTelemetry();
}

}  // namespace Svc
