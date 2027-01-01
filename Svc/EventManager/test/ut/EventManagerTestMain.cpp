/*
 * EventManagerTesterMain.cpp
 *
 *  Created on: Mar 18, 2015
 *      Author: tcanham
 */

#include <Fw/Obj/SimpleObjRegistry.hpp>
#include <Fw/Test/UnitTest.hpp>
#include <Svc/EventManager/EventManager.hpp>
#include <Svc/EventManager/test/ut/EventManagerTester.hpp>

#include <gtest/gtest.h>
#include "STest/Random/Random.hpp"

#if FW_OBJECT_REGISTRATION == 1
static Fw::SimpleObjRegistry simpleReg;
#endif

void connectPorts(Svc::EventManager& impl, Svc::EventManagerTester& tester) {
    tester.connect_to_CmdDisp(0, impl.get_CmdDisp_InputPort(0));
    impl.set_CmdStatus_OutputPort(0, tester.get_from_CmdStatus(0));
    impl.set_FatalAnnounce_OutputPort(0, tester.get_from_FatalAnnounce(0));

    tester.connect_to_LogRecv(0, impl.get_LogRecv_InputPort(0));

    impl.set_Log_OutputPort(0, tester.get_from_Log(0));
    impl.set_LogText_OutputPort(0, tester.get_from_LogText(0));

    impl.set_PktSend_OutputPort(0, tester.get_from_PktSend(0));

    impl.set_Time_OutputPort(0, tester.get_from_Time(0));
    impl.set_Tlm_OutputPort(0, tester.get_from_Tlm(0));

    tester.connect_to_run(0, impl.get_run_InputPort(0));

#if FW_PORT_TRACING
    // Fw::PortBase::setTrace(true);
#endif

    // simpleReg.dump();
}

TEST(EventManagerTest, NominalEventSend) {
    TEST_CASE(100.1.1, "Nominal Event Logging");

    Svc::EventManager impl("EventManager");

    impl.init(10, 0);

    Svc::EventManagerTester tester(impl);

    tester.init();

    // connect ports
    connectPorts(impl, tester);

    tester.runEventNominal();
}

TEST(EventManagerTest, FilteredEventSend) {
    REQUIREMENT("AL-002");
    TEST_CASE(100.1.2, "Nominal Event Filtering");

    Svc::EventManager impl("EventManager");

    impl.init(10, 0);

    Svc::EventManagerTester tester(impl);

    tester.init();

    // connect ports
    connectPorts(impl, tester);

    tester.runFilterEventNominal();
}

TEST(EventManagerTest, FilterIdTest) {
    TEST_CASE(100.1.3, "Filter events by ID");

    Svc::EventManager impl("EventManager");

    impl.init(10, 0);

    Svc::EventManagerTester tester(impl);

    tester.init();

    // connect ports
    connectPorts(impl, tester);

    tester.runFilterIdNominal();
}

TEST(EventManagerTest, FilterDumpTest) {
    REQUIREMENT("AL-003");
    TEST_CASE(100.1.3, "Dump filter values");

    Svc::EventManager impl("EventManager");

    impl.init(10, 0);

    Svc::EventManagerTester tester(impl);

    tester.init();

    // connect ports
    connectPorts(impl, tester);

    tester.runFilterDump();
}

TEST(EventManagerTest, InvalidCommands) {
    REQUIREMENT("AL-002");
    REQUIREMENT("AL-003");
    TEST_CASE(100.2.1, "Off-Nominal Invalid Commands");

    Svc::EventManager impl("EventManager");

    impl.init(10, 0);

    Svc::EventManagerTester tester(impl);

    tester.init();

    // connect ports
    connectPorts(impl, tester);

    tester.runFilterInvalidCommands();
}

TEST(EventManagerTest, InvalidSeverity) {
    REQUIREMENT("AL-001");
    TEST_CASE(100.2.2, "Off-Nominal event with a severity outside the enumeration");

    Svc::EventManager impl("EventManager");

    impl.init(10, 0);

    Svc::EventManagerTester tester(impl);

    tester.init();

    // connect ports
    connectPorts(impl, tester);

    tester.runInvalidSeverity();
}

TEST(EventManagerTest, DroppedTelemetry) {
    TEST_CASE(100.3.1, "Dropped event telemetry via rate group");

    Svc::EventManager impl("EventManager");

    impl.init(10, 0);

    Svc::EventManagerTester tester(impl);

    tester.init();

    // connect ports
    connectPorts(impl, tester);

    tester.runDroppedTelemetry();
}

TEST(EventManagerTest, FatalTesting) {
    TEST_CASE(100.2.2, "Off-Nominal FATAL processing");

    Svc::EventManager impl("EventManager");

    impl.init(10, 0);

    Svc::EventManagerTester tester(impl);

    tester.init();

    // connect ports
    connectPorts(impl, tester);

    tester.runEventFatal(false);
}

TEST(EventManagerTest, FatalWithArgsTesting) {
    TEST_CASE(100.2.3, "Off-Nominal FATAL processing with event arguments");

    Svc::EventManager impl("EventManager");

    impl.init(10, 0);

    Svc::EventManagerTester tester(impl);

    tester.init();

    // connect ports
    connectPorts(impl, tester);
    impl.set_FatalAnnounceWithArgs_OutputPort(0, tester.get_from_FatalAnnounceWithArgs(0));

    tester.runEventFatal(true);
}

//! Set up the component for the Events rules
//! \param connectOutputs: when false, PktSend and FatalAnnounce are left unconnected
void connectRulesPorts(Svc::EventManager& impl, Svc::EventManagerTester& tester, bool connectOutputs) {
    tester.connect_to_CmdDisp(0, impl.get_CmdDisp_InputPort(0));
    tester.connect_to_LogRecv(0, impl.get_LogRecv_InputPort(0));
    tester.connect_to_run(0, impl.get_run_InputPort(0));
    tester.connect_to_pingIn(0, impl.get_pingIn_InputPort(0));
    impl.set_CmdReg_OutputPort(0, tester.get_from_CmdReg(0));
    impl.set_CmdStatus_OutputPort(0, tester.get_from_CmdStatus(0));
    impl.set_Log_OutputPort(0, tester.get_from_Log(0));
    impl.set_LogText_OutputPort(0, tester.get_from_LogText(0));
    impl.set_Tlm_OutputPort(0, tester.get_from_Tlm(0));
    impl.set_Time_OutputPort(0, tester.get_from_Time(0));
    impl.set_pingOut_OutputPort(0, tester.get_from_pingOut(0));
    if (connectOutputs) {
        impl.set_PktSend_OutputPort(0, tester.get_from_PktSend(0));
        impl.set_FatalAnnounce_OutputPort(0, tester.get_from_FatalAnnounce(0));
    }
}

TEST(EventManagerRules, RandomConnected) {
    COMMENT("Random dispatch of the Events rules against a shadow model, all outputs connected");
    REQUIREMENT("AL-001");
    REQUIREMENT("AL-002");
    REQUIREMENT("AL-003");
    REQUIREMENT("AL-004");
    STest::Random::seed();
    Svc::EventManager impl("EventManager");
    impl.init(Svc::EventManagerTester::RULES_QUEUE_DEPTH, 0);
    Svc::EventManagerTester tester(impl);
    tester.init();
    connectRulesPorts(impl, tester, true);
    tester.runRandomRules(5000, true);
}

TEST(EventManagerRules, RandomOutputsDisconnected) {
    COMMENT("Random dispatch of the Events rules with PktSend and FatalAnnounce unconnected");
    REQUIREMENT("AL-002");
    REQUIREMENT("AL-003");
    STest::Random::seed();
    Svc::EventManager impl("EventManager");
    impl.init(Svc::EventManagerTester::RULES_QUEUE_DEPTH, 0);
    Svc::EventManagerTester tester(impl);
    tester.init();
    connectRulesPorts(impl, tester, false);
    tester.runRandomRules(5000, false);
}

int main(int argc, char* argv[]) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
