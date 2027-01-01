/*
 * \author Tim Canham
 * \file
 * \brief
 *
 * This file is the test component header for the active rate group unit test.
 *
 * Code Generated Source Code Header
 *
 *   Copyright 2014-2015, by the California Institute of Technology.
 *   ALL RIGHTS RESERVED. United States Government Sponsorship
 *   acknowledged.
 *
 */

#ifndef ACTIVERATEGROUP_TEST_UT_ACTIVERATEGROUPTESTER_HPP_
#define ACTIVERATEGROUP_TEST_UT_ACTIVERATEGROUPTESTER_HPP_

#include <ActiveRateGroupGTestBase.hpp>
#include <Os/Task.hpp>
#include <Svc/ActiveRateGroup/ActiveRateGroup.hpp>
#include <atomic>
#include <deque>
#include "TestUtils/RuleBasedTesting.hpp"

namespace Svc {

class ActiveRateGroupTester : public ActiveRateGroupGTestBase {
  public:
    ActiveRateGroupTester(Svc::ActiveRateGroup& inst);
    virtual ~ActiveRateGroupTester();

    void runNominal(U32 contexts[], FwIndexType numContexts, FwEnumStoreType instance);
    void runCycleOverrun(U32 contexts[], FwIndexType numContexts, FwEnumStoreType instance);
    void runPingTest();
    void runCycleDiagnostics(FwSizeType queueDepth);
    void runConcurrentCycleSlip();
    void runConcurrentCycleDrop();

    // ----------------------------------------------------------------------
    // Rules (group: Group)
    // ----------------------------------------------------------------------

    //! Queue a cycle
    FW_RBT_DEFINE_RULE(ActiveRateGroupTester, Group, QueueCycle);

    //! Queue a ping
    FW_RBT_DEFINE_RULE(ActiveRateGroupTester, Group, QueuePing);

    //! Dispatch the next queued message; a cycle completes on time
    FW_RBT_DEFINE_RULE(ActiveRateGroupTester, Group, Dispatch);

    //! Dispatch a cycle during which the next cycle arrives (cycle slip)
    FW_RBT_DEFINE_RULE(ActiveRateGroupTester, Group, DispatchSlip);

    //! Fill the queue until messages are dropped
    FW_RBT_DEFINE_RULE(ActiveRateGroupTester, Group, Overflow);

    //! Configure new contexts with the array interface
    FW_RBT_DEFINE_RULE(ActiveRateGroupTester, Group, Configure);

    //! Configure new contexts with the deprecated pointer interface
    FW_RBT_DEFINE_RULE(ActiveRateGroupTester, Group, ConfigureDeprecated);

    //! Queue depth the rules expect the component to be initialized with
    static constexpr FwSizeType RULES_QUEUE_DEPTH = 10;

    //! Configure the component with random contexts and apply the Group rules in a random order
    //! \param steps: number of rules to apply
    //! \param connectEvery: the test connected every Nth member port (1: all of them)
    void runRandomRules(U32 steps, FwIndexType connectEvery);

  private:
    void from_RateGroupMemberOut_handler(FwIndexType portNum, U32 context);

    //! Handler for from_PingOut
    //!
    void from_PingOut_handler(const FwIndexType portNum, /*!< The port number*/
                              U32 key                    /*!< Value to return to pinger*/
    );

    Svc::ActiveRateGroup& m_impl;

    void clearPortCalls();
    static void cycleCallerTask(void* ptr);

    struct {
        bool portCalled;
        U32 contextVal;
        FwIndexType order;
    } m_callLog[Svc::ActiveRateGroupComponentBase::NUM_RATEGROUPMEMBEROUT_OUTPUT_PORTS];

    bool m_causeOverrun;                //!< flag to cause an overrun during a rate group member port call
    Os::RawTime m_overrunStart;         //!< start time passed with the cycle that causes the overrun
    FwIndexType m_callOrder;            //!< tracks order of port call.
    std::atomic<bool> m_tickRequested;  //!< handler asks the caller task for a tick
    std::atomic<bool> m_tickDelivered;  //!< caller task delivered the tick
    bool m_concurrent;                  //!< hand off to the caller task on port 0

    // ----------------------------------------------------------------------
    // Rules helpers and shadow model. The rules check only what leaves the
    // component: member port calls, events, telemetry and ping responses.
    // ----------------------------------------------------------------------

    //! Number of member ports
    static constexpr FwIndexType RULES_NUM_PORTS = ActiveRateGroup::CONNECTION_COUNT_MAX;

    //! One message expected in the component queue
    struct RulesMessage {
        bool isCycle;       //!< Cycle (true) or ping (false)
        U32 key;            //!< Ping key
        Os::RawTime start;  //!< Cycle start time
    };

    //! Whether member port is connected
    bool rulesIsConnected(FwIndexType port) const;

    //! Pick new random contexts into the shadow model
    void rulesPickContexts();

    //! Send a cycle to the component and update the shadow queue
    void rulesSendCycle();

    //! Send a ping to the component and update the shadow queue
    void rulesSendPing();

    //! Dispatch the message at the head of the queue and check its outputs
    //! \param slip: for a cycle, deliver the next cycle while the members run
    void rulesDispatchHead(bool slip);

    FwIndexType m_rulesConnectEvery = 1;    //!< Every Nth member port is connected
    U32 m_rulesContexts[RULES_NUM_PORTS];   //!< Shadow contexts
    std::deque<RulesMessage> m_rulesQueue;  //!< Shadow of the component queue
    U32 m_rulesCycles = 0;                  //!< Cycles completed
    U32 m_rulesSlips = 0;                   //!< Expected cycle slips
    U32 m_rulesThrottle = 0;                //!< Expected slip-event throttle count
    U32 m_rulesMax = 0;                     //!< Expected maximum cycle time
    bool m_rulesMaxWritten = false;         //!< RgMaxTime has been written at least once
    Os::RawTime m_rulesLastStart;           //!< Start time of the last dispatched cycle
    bool m_rulesLastStartValid = false;     //!< A cycle has been dispatched
    U32 m_rulesMaxInterval = 0;             //!< Expected maximum time between cycle starts
    bool m_rulesQueuedReported = false;     //!< The last cycle reported a nonzero RgQueuedMessages
    U32 m_rulesDropped = 0;                 //!< Expected dropped messages
    U32 m_rulesDroppedReported = 0;         //!< Dropped messages last reported on RgDroppedMessages
};

} /* namespace Svc */

#endif /* ACTIVERATEGROUP_TEST_UT_ACTIVERATEGROUPTESTER_HPP_ */
