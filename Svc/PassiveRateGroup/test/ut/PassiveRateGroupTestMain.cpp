/*
 * \author Tim Canham
 * \file
 * \brief
 *
 * This file is the test driver for the active rate group unit test.
 *
 * Code Generated Source Code Header
 *
 *   Copyright 2014-2015, by the California Institute of Technology.
 *   ALL RIGHTS RESERVED. United States Government Sponsorship
 *   acknowledged.
 */
#include <config/FppConstantsAc.hpp>

#include <Fw/Obj/SimpleObjRegistry.hpp>
#include <Svc/PassiveRateGroup/PassiveRateGroup.hpp>
#include <Svc/PassiveRateGroup/test/ut/PassiveRateGroupTester.hpp>

#include <gtest/gtest.h>
#include "Fw/Test/UnitTest.hpp"
#include "STest/Random/Random.hpp"

// Test fixture for common setup/teardown
class PassiveRateGroupTestFixture : public ::testing::Test {
  protected:
    PassiveRateGroupTestFixture() : contexts(0) {}

    void SetUp() override {
        // Initialize contexts for all ports
        for (FwSizeType i = 0; i < Svc::PassiveRateGroup::CONNECTION_COUNT_MAX; i++) {
            contexts[i] = static_cast<U32>(i + 1);
        }
    }

    void configureAndConnect(Svc::PassiveRateGroup& impl,
                             Svc::PassiveRateGroupTester& tester,
                             FwEnumStoreType instance = 0,
                             Os::RawTimeSource rawTimeSource = Os::RAWTIME_DEFAULT,
                             bool configureAfterConnect = false,
                             FwIndexType connectEvery = 1) {
        // Configure with optional rawTimeSource
        if (!configureAfterConnect) {
            impl.configure(contexts, rawTimeSource);
        }

        // Initialize
        tester.init();
        impl.init(instance);

        // Connect ports
        tester.connect_to_CycleIn(0, impl.get_CycleIn_InputPort(0));

        for (FwIndexType portNum = 0;
             portNum < static_cast<FwIndexType>(Svc::PassiveRateGroupTester::getNumRateGroupMemberOutPorts());
             portNum = static_cast<FwIndexType>(portNum + connectEvery)) {
            impl.set_RateGroupMemberOut_OutputPort(portNum, tester.get_from_RateGroupMemberOut(portNum));
        }

        impl.set_Tlm_OutputPort(0, tester.get_from_Tlm(0));
        impl.set_Time_OutputPort(0, tester.get_from_Time(0));
        impl.set_CmdStatus_OutputPort(0, tester.get_from_CmdStatus(0));
        impl.set_CmdReg_OutputPort(0, tester.get_from_CmdReg(0));
        tester.connect_to_CmdDisp(0, impl.get_CmdDisp_InputPort(0));

        if (configureAfterConnect) {
            impl.configure(contexts, rawTimeSource);
        }
    }

    Svc::PassiveRateGroup::ContextArray contexts;
};

TEST_F(PassiveRateGroupTestFixture, NominalSchedule) {
    for (FwEnumStoreType inst = 0; inst < 3; inst++) {
        Svc::PassiveRateGroup impl("PassiveRateGroup");
        Svc::PassiveRateGroupTester tester(impl);

        configureAndConnect(impl, tester, inst);

        tester.runNominal(contexts.getElements(), Svc::PassiveRateGroup::CONNECTION_COUNT_MAX, inst);
    }
}

TEST_F(PassiveRateGroupTestFixture, PortCycleTimes) {
    Svc::PassiveRateGroup impl("PassiveRateGroup");
    Svc::PassiveRateGroupTester tester(impl);

    configureAndConnect(impl, tester);

    tester.runPortCycleTimeTest();
}

TEST_F(PassiveRateGroupTestFixture, ClearStatistics) {
    Svc::PassiveRateGroup impl("PassiveRateGroup");
    Svc::PassiveRateGroupTester tester(impl);

    configureAndConnect(impl, tester);

    tester.runClearStatisticsTest();
}

TEST_F(PassiveRateGroupTestFixture, RawTimeSourceConfiguration) {
    REQUIREMENT("FPRIME-PRG-003");
    Svc::PassiveRateGroup impl("PassiveRateGroup");
    Svc::PassiveRateGroupTester tester(impl);

    // Explicitly configure with rawTimeSource parameter to exercise the API
    configureAndConnect(impl, tester, 0, Os::RAWTIME_DEFAULT);

    tester.runRawTimeSourceTest();
}

TEST_F(PassiveRateGroupTestFixture, InitialTelemetry) {
    REQUIREMENT("FPRIME-PRG-003");
    Svc::PassiveRateGroup impl("PassiveRateGroup");
    Svc::PassiveRateGroupTester tester(impl);

    // Configure only after the ports are connected: update-on-change channels (MaxCycleTime,
    // PortCycleTimeHWM) emit only their first write, so an earlier unconnected configure() would consume it
    configureAndConnect(impl, tester, 0, Os::RAWTIME_DEFAULT, true);

    tester.runInitialTlmTest();
}

TEST_F(PassiveRateGroupTestFixture, RandomRulesAllConnected) {
    COMMENT("Random dispatch of the Group rules against a shadow model, every member port connected");
    REQUIREMENT("FPRIME-PRG-001");
    REQUIREMENT("FPRIME-PRG-002");
    REQUIREMENT("FPRIME-PRG-003");
    REQUIREMENT("FPRIME-PRG-004");
    REQUIREMENT("FPRIME-PRG-005");
    STest::Random::seed();
    Svc::PassiveRateGroup impl("PassiveRateGroup");
    Svc::PassiveRateGroupTester tester(impl);
    configureAndConnect(impl, tester, 0, Os::RAWTIME_DEFAULT, true);
    tester.runRandomRules(2000, 1);
}

TEST_F(PassiveRateGroupTestFixture, RandomRulesSparselyConnected) {
    COMMENT("Random dispatch of the Group rules with only every third member port connected");
    REQUIREMENT("FPRIME-PRG-001");
    REQUIREMENT("FPRIME-PRG-002");
    REQUIREMENT("FPRIME-PRG-003");
    REQUIREMENT("FPRIME-PRG-004");
    REQUIREMENT("FPRIME-PRG-005");
    STest::Random::seed();
    Svc::PassiveRateGroup impl("PassiveRateGroup");
    Svc::PassiveRateGroupTester tester(impl);
    configureAndConnect(impl, tester, 0, Os::RAWTIME_DEFAULT, true, 3);
    tester.runRandomRules(2000, 3);
}

TEST_F(PassiveRateGroupTestFixture, CycleSlips) {
    Svc::PassiveRateGroup impl("PassiveRateGroup");
    Svc::PassiveRateGroupTester tester(impl);

    configureAndConnect(impl, tester, 0, Os::RAWTIME_DEFAULT, true);

    tester.runCycleSlipTest();
}

TEST_F(PassiveRateGroupTestFixture, ContextCountLimit) {
    COMMENT("Configure with exactly one context per member port, with one more and with one fewer");
    Svc::PassiveRateGroup impl("PassiveRateGroup");
    Svc::PassiveRateGroupTester tester(impl);

    configureAndConnect(impl, tester);

    tester.runContextCountLimitTest();
}

int main(int argc, char* argv[]) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
