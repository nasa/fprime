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
 */

#ifndef PASSIVERATEGROUP_TEST_UT_PASSIVERATEGROUPIMPLTESTER_HPP_
#define PASSIVERATEGROUP_TEST_UT_PASSIVERATEGROUPIMPLTESTER_HPP_

#include <PassiveRateGroupGTestBase.hpp>
#include <Svc/PassiveRateGroup/PassiveRateGroup.hpp>
#include "TestUtils/RuleBasedTesting.hpp"

namespace Svc {

class PassiveRateGroupTester : public PassiveRateGroupGTestBase {
  public:
    PassiveRateGroupTester(Svc::PassiveRateGroup& inst);
    virtual ~PassiveRateGroupTester();

    void runNominal(U32 contexts[], FwIndexType numContexts, FwEnumStoreType instance);
    void runPortCycleTimeTest();
    void runClearStatisticsTest();
    void runRawTimeSourceTest();
    void runInitialTlmTest();
    void runCycleSlipTest();
    void runContextCountLimitTest();

    // ----------------------------------------------------------------------
    // Rules (group: Group)
    // ----------------------------------------------------------------------

    //! Run one cycle
    FW_RBT_DEFINE_RULE(PassiveRateGroupTester, Group, Cycle);

    //! CLEAR_STATISTICS command
    FW_RBT_DEFINE_RULE(PassiveRateGroupTester, Group, ClearStatistics);

    //! Configure new contexts with the array interface
    FW_RBT_DEFINE_RULE(PassiveRateGroupTester, Group, Configure);

    //! Configure new contexts with the deprecated pointer interface
    FW_RBT_DEFINE_RULE(PassiveRateGroupTester, Group, ConfigureDeprecated);

    //! Configure the component with random contexts and apply the Group rules in a random order
    //! \param steps: number of rules to apply
    //! \param connectEvery: the test connected every Nth member port (1: all of them)
    void runRandomRules(U32 steps, FwIndexType connectEvery);

    static FwSizeType getNumRateGroupMemberOutPorts() {
        return Svc::PassiveRateGroupComponentBase::NUM_RATEGROUPMEMBEROUT_OUTPUT_PORTS;
    }

  private:
    void from_RateGroupMemberOut_handler(FwIndexType portNum, U32 context);

    Svc::PassiveRateGroup& m_impl;

    void clearPortCalls();

    struct {
        bool portCalled;
        U32 contextVal;
        FwIndexType order;
    } m_callLog[Svc::PassiveRateGroupComponentBase::NUM_RATEGROUPMEMBEROUT_OUTPUT_PORTS];

    FwIndexType m_callOrder;  //!< tracks order of port call.

    // ----------------------------------------------------------------------
    // Rules helpers and shadow model. The rules check only what leaves the
    // component: member port calls, telemetry and command responses.
    // ----------------------------------------------------------------------

    //! Number of member ports
    static constexpr FwIndexType RULES_NUM_PORTS = PassiveRateGroup::CONNECTION_COUNT_MAX;

    //! Whether member port is connected
    bool rulesIsConnected(FwIndexType port) const;

    //! Pick new random contexts into the shadow model
    void rulesPickContexts();

    //! Check the telemetry written by configure and reset the reported values
    void rulesCheckConfigureTelemetry();

    FwIndexType m_rulesConnectEvery = 1;                //!< Every Nth member port is connected
    U32 m_rulesContexts[RULES_NUM_PORTS] = {};          //!< Shadow contexts
    U32 m_rulesCycles = 0;                              //!< Expected cycle count
    U32 m_rulesMax = 0;                                 //!< Expected maximum cycle time since the last clear
    U32 m_rulesMaxReported = 0;                         //!< Last MaxCycleTime written to telemetry
    U32 m_rulesPortHwm[RULES_NUM_PORTS] = {};           //!< Expected per-port high water marks since the last clear
    PassiveRateGroup_CycleTime m_rulesPortHwmReported;  //!< Last PortCycleTimeHWM written to telemetry
    U32 m_rulesNextCmdSeq = 0;                          //!< Command sequence number generator

    bool m_reenterCycle;  //!< when set, the next member port call re-invokes CycleIn once
};

} /* namespace Svc */

#endif /* PASSIVERATEGROUP_TEST_UT_PASSIVERATEGROUPIMPLTESTER_HPP_ */
