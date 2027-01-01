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
 *
 */

#include <Fw/Obj/SimpleObjRegistry.hpp>
#include <Svc/ActiveRateGroup/ActiveRateGroup.hpp>
#include <Svc/ActiveRateGroup/test/ut/ActiveRateGroupTester.hpp>

#include <gtest/gtest.h>
#include <Fw/Test/UnitTest.hpp>
#include "STest/Random/Random.hpp"

#if FW_OBJECT_REGISTRATION == 1
static Fw::SimpleObjRegistry simpleReg;
#endif

void connectPorts(Svc::ActiveRateGroup& impl, Svc::ActiveRateGroupTester& tester, FwIndexType connectEvery = 1) {
    tester.connect_to_CycleIn(0, impl.get_CycleIn_InputPort(0));

    for (FwIndexType portNum = 0; portNum < Svc::ActiveRateGroup::CONNECTION_COUNT_MAX;
         portNum = static_cast<FwIndexType>(portNum + connectEvery)) {
        impl.set_RateGroupMemberOut_OutputPort(portNum, tester.get_from_RateGroupMemberOut(portNum));
    }

    impl.set_Log_OutputPort(0, tester.get_from_Log(0));
    impl.set_LogText_OutputPort(0, tester.get_from_LogText(0));

    impl.set_Tlm_OutputPort(0, tester.get_from_Tlm(0));
    impl.set_Time_OutputPort(0, tester.get_from_Time(0));

    impl.set_PingOut_OutputPort(0, tester.get_from_PingOut(0));
    tester.connect_to_PingIn(0, impl.get_PingIn_InputPort(0));

#if FW_PORT_TRACING
    // Fw::PortBase::setTrace(true);
#endif

    // simpleReg.dump();
}

TEST(ActiveRateGroupTest, NominalSchedule) {
    for (FwEnumStoreType inst = 0; inst < 3; inst++) {
        Svc::ActiveRateGroup::ContextArray contexts;
        for (U32 i = 0; i < Svc::ActiveRateGroup::CONNECTION_COUNT_MAX; i++) {
            contexts[i] = i + 1;
        }

        Svc::ActiveRateGroup impl("ActiveRateGroup");
        impl.configure(contexts);

        Svc::ActiveRateGroupTester tester(impl);

        tester.init();
        impl.init(10, inst);

        // connect ports
        connectPorts(impl, tester);

        tester.runNominal(contexts.getElements(), Svc::ActiveRateGroup::CONNECTION_COUNT_MAX, inst);
    }
}

TEST(ActiveRateGroupTest, CycleOverrun) {
    for (FwEnumStoreType inst = 0; inst < 3; inst++) {
        Svc::ActiveRateGroup::ContextArray contexts;
        for (U32 i = 0; i < Svc::ActiveRateGroup::CONNECTION_COUNT_MAX; i++) {
            contexts[i] = i + 1;
        }

        Svc::ActiveRateGroup impl("ActiveRateGroup");
        impl.configure(contexts);

        Svc::ActiveRateGroupTester tester(impl);

        tester.init();
        impl.init(10, inst);

        // connect ports
        connectPorts(impl, tester);

        tester.runCycleOverrun(contexts.getElements(), Svc::ActiveRateGroup::CONNECTION_COUNT_MAX, inst);
    }
}

TEST(ActiveRateGroupTest, PingPort) {
    Svc::ActiveRateGroup::ContextArray contexts;
    for (FwIndexType i = 0; i < Svc::ActiveRateGroup::CONNECTION_COUNT_MAX; i++) {
        contexts[static_cast<FwSizeType>(i)] = static_cast<U32>(i + 1);
    }

    Svc::ActiveRateGroup impl("ActiveRateGroup");
    impl.configure(contexts);
    Svc::ActiveRateGroupTester tester(impl);

    tester.init();
    impl.init(10, 0);

    connectPorts(impl, tester);
    tester.runPingTest();
}

TEST(ActiveRateGroupTest, ConcurrentCycleSlip) {
    Svc::ActiveRateGroup::ContextArray contexts;
    for (FwIndexType i = 0; i < Svc::ActiveRateGroup::CONNECTION_COUNT_MAX; i++) {
        contexts[static_cast<FwSizeType>(i)] = static_cast<U32>(i + 1);
    }
    Svc::ActiveRateGroup impl("ActiveRateGroup");
    impl.configure(contexts);
    Svc::ActiveRateGroupTester tester(impl);
    tester.init();
    impl.init(10, 0);
    connectPorts(impl, tester);
    tester.runConcurrentCycleSlip();
}

TEST(ActiveRateGroupTest, ConcurrentCycleDrop) {
    Svc::ActiveRateGroup::ContextArray contexts;
    for (FwIndexType i = 0; i < Svc::ActiveRateGroup::CONNECTION_COUNT_MAX; i++) {
        contexts[static_cast<FwSizeType>(i)] = static_cast<U32>(i + 1);
    }
    Svc::ActiveRateGroup impl("ActiveRateGroup");
    impl.configure(contexts);
    Svc::ActiveRateGroupTester tester(impl);
    tester.init();
    impl.init(1, 0);
    connectPorts(impl, tester);
    tester.runConcurrentCycleDrop();
}

TEST(ActiveRateGroupTest, CycleDiagnostics) {
    static constexpr FwSizeType QUEUE_DEPTH = 10;
    Svc::ActiveRateGroup::ContextArray contexts;
    for (FwIndexType i = 0; i < Svc::ActiveRateGroup::CONNECTION_COUNT_MAX; i++) {
        contexts[static_cast<FwSizeType>(i)] = static_cast<U32>(i + 1);
    }
    Svc::ActiveRateGroup impl("ActiveRateGroup");
    impl.configure(contexts);
    Svc::ActiveRateGroupTester tester(impl);
    tester.init();
    impl.init(QUEUE_DEPTH, 0);
    connectPorts(impl, tester);
    tester.runCycleDiagnostics(QUEUE_DEPTH);
}

TEST(ActiveRateGroupRules, RandomAllConnected) {
    COMMENT("Random dispatch of the Group rules against a shadow model, every member port connected");
    REQUIREMENT("ARG-001");
    REQUIREMENT("ARG-002");
    REQUIREMENT("ARG-003");
    REQUIREMENT("ARG-004");
    STest::Random::seed();
    Svc::ActiveRateGroup impl("ActiveRateGroup");
    Svc::ActiveRateGroupTester tester(impl);
    tester.init();
    impl.init(Svc::ActiveRateGroupTester::RULES_QUEUE_DEPTH, 0);
    connectPorts(impl, tester);
    tester.runRandomRules(5000, 1);
}

TEST(ActiveRateGroupRules, RandomSparselyConnected) {
    COMMENT("Random dispatch of the Group rules with only every third member port connected");
    REQUIREMENT("ARG-001");
    REQUIREMENT("ARG-002");
    REQUIREMENT("ARG-003");
    REQUIREMENT("ARG-004");
    STest::Random::seed();
    Svc::ActiveRateGroup impl("ActiveRateGroup");
    Svc::ActiveRateGroupTester tester(impl);
    tester.init();
    impl.init(Svc::ActiveRateGroupTester::RULES_QUEUE_DEPTH, 0);
    connectPorts(impl, tester, 3);
    tester.runRandomRules(5000, 3);
}

int main(int argc, char* argv[]) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
