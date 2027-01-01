/*
 * PrmDbTester.cpp
 *
 *  Created on: Mar 18, 2015
 *      Author: tcanham
 */

#include <Fw/Obj/SimpleObjRegistry.hpp>
#include <Svc/PrmDb/PrmDbImpl.hpp>
#include <Svc/PrmDb/test/ut/PrmDbTester.hpp>

#include <gtest/gtest.h>

#include <Fw/Test/UnitTest.hpp>
#include "STest/Random/Random.hpp"

#if FW_OBJECT_REGISTRATION == 1
static Fw::SimpleObjRegistry simpleReg;
#endif

void connectPorts(Svc::PrmDbImpl& impl, Svc::PrmDbTester& tester) {
    // command ports
    tester.connect_to_CmdDisp(0, impl.get_CmdDisp_InputPort(0));
    impl.set_CmdStatus_OutputPort(0, tester.get_from_CmdStatus(0));

    // telemetry ports
    impl.set_Time_OutputPort(0, tester.get_from_Time(0));
    impl.set_Log_OutputPort(0, tester.get_from_Log(0));
    impl.set_LogText_OutputPort(0, tester.get_from_LogText(0));
    impl.set_Tlm_OutputPort(0, tester.get_from_Tlm(0));

    // parameter ports
    tester.connect_to_getPrm(0, impl.get_getPrm_InputPort(0));
    tester.connect_to_setPrm(0, impl.get_setPrm_InputPort(0));

    // ping ports
    tester.connect_to_pingIn(0, impl.get_pingIn_InputPort(0));
    impl.set_pingOut_OutputPort(0, tester.get_from_pingOut(0));

#if FW_PORT_TRACING
    // Fw::PortBase::setTrace(true);
#endif

    // simpleReg.dump();
}

TEST(ParameterDbTest, NominalPopulateTest) {
    TEST_CASE(105.1.1, "Nominal populate test");
    COMMENT("Write values to the parameter database and verify that they were written correctly");

    Svc::PrmDbImpl impl("PrmDbImpl");

    impl.init(10, 0);
    impl.configure("/prm/TestFile.prm");
    impl.configureSandbox("/prm");
    Svc::PrmDbTester tester(impl);

    tester.init();

    // connect ports
    connectPorts(impl, tester);

    // run nominal tests
    tester.runNominalPopulate();
}

TEST(ParameterDbTest, NominalFileSaveTest) {
    TEST_CASE(105.1.2, "Nominal file save test");
    COMMENT("Write values to the parameter database and save them to a file.");

    Svc::PrmDbImpl impl("PrmDbImpl");

    impl.init(10, 0);
    impl.configure("/prm/TestFile.prm");
    impl.configureSandbox("/prm");

    Svc::PrmDbTester tester(impl);

    tester.init();

    // connect ports
    connectPorts(impl, tester);

    // run nominal save file tests
    tester.runNominalSaveFile();
}

TEST(ParameterDbTest, NominalFileLoadTest) {
    TEST_CASE(105.1.3, "Nominal file load test");
    COMMENT("Read values from the created file and verify they are correct.");

    Svc::PrmDbImpl impl("PrmDbImpl");

    impl.init(10, 0);
    impl.configure("/prm/TestFile.prm");
    impl.configureSandbox("/prm");

    Svc::PrmDbTester tester(impl);

    tester.init();

    // connect ports
    connectPorts(impl, tester);

    // run nominal load file tests
    tester.runNominalLoadFile();
}

TEST(ParameterDbTest, PrmMissingExtraParamsTest) {
    REQUIREMENT("PRMDB-002");
    TEST_CASE(105.2.1, "Missing and too many parameters test");
    COMMENT("Attempt to read a nonexistent parameter and write too many parameters");

    Svc::PrmDbImpl impl("PrmDbImpl");

    impl.init(10, 0);
    impl.configure("/prm/TestFile.prm");
    impl.configureSandbox("/prm");

    Svc::PrmDbTester tester(impl);

    tester.init();

    // connect ports
    connectPorts(impl, tester);

    // run test with file errors
    tester.runMissingExtraParams();
}

TEST(ParameterDbTest, PrmFileReadError) {
    REQUIREMENT("PRMDB-001");
    TEST_CASE(105.2.2, "File read errors");
    COMMENT("Induce errors at various stages of reading the file");

    Svc::PrmDbImpl impl("PrmDbImpl");

    impl.init(10, 0);
    impl.configure("/prm/TestFile.prm");
    impl.configureSandbox("/prm");

    Svc::PrmDbTester tester(impl);

    tester.init();

    // connect ports
    connectPorts(impl, tester);

    // run test with file errors
    tester.runFileReadError();
}

TEST(ParameterDbTest, PrmFileWriteError) {
    REQUIREMENT("PRMDB-004");
    TEST_CASE(105.2.3, "File write errors");
    COMMENT("Induce errors at various stages of writing the file");

    Svc::PrmDbImpl impl("PrmDbImpl");

    impl.init(10, 0);
    impl.configure("/prm/TestFile.prm");
    impl.configureSandbox("/prm");

    Svc::PrmDbTester tester(impl);

    tester.init();

    // connect ports
    connectPorts(impl, tester);

    // run test with file errors
    tester.runFileWriteError();
}

TEST(ParameterDbTest, PrmDbEqualTest) {
    Svc::PrmDbImpl impl("PrmDbImpl");

    impl.init(10, 0);
    impl.configure("/prm/TestFile.prm");
    impl.configureSandbox("/prm");

    Svc::PrmDbTester tester(impl);

    tester.init();

    // connect ports
    connectPorts(impl, tester);

    tester.runDbEqualTest();
}

TEST(ParameterDbTest, PrmDbCopyTest) {
    Svc::PrmDbImpl impl("PrmDbImpl");

    impl.init(10, 0);
    impl.configure("/prm/TestFile.prm");
    impl.configureSandbox("/prm");

    Svc::PrmDbTester tester(impl);

    tester.init();

    // connect ports
    connectPorts(impl, tester);

    tester.runDbCopyTest();
}

TEST(ParameterDbTest, PrmDbCommitTest) {
    Svc::PrmDbImpl impl("PrmDbImpl");

    impl.init(10, 0);
    impl.configure("/prm/TestFile.prm");
    impl.configureSandbox("/prm");

    Svc::PrmDbTester tester(impl);

    tester.init();

    // connect ports
    connectPorts(impl, tester);

    tester.runDbCommitTest();
}

TEST(ParameterDbTest, PrmDbFileLoadNominal) {
    REQUIREMENT("PRMDB-001");
    Svc::PrmDbImpl impl("PrmDbImpl");

    impl.init(10, 0);
    impl.configure("/prm/TestFile.prm");
    impl.configureSandbox("/prm");

    Svc::PrmDbTester tester(impl);

    tester.init();

    // connect ports
    connectPorts(impl, tester);

    tester.runPrmFileLoadNominal();
}

TEST(ParameterDbTest, PrmDbFileLoadWithErrors) {
    REQUIREMENT("PRMDB-001");
    Svc::PrmDbImpl impl("PrmDbImpl");

    impl.init(10, 0);
    impl.configure("/prm/TestFile.prm");
    impl.configureSandbox("/prm");

    Svc::PrmDbTester tester(impl);

    tester.init();

    // connect ports
    connectPorts(impl, tester);

    tester.runPrmFileLoadWithErrors();
}

TEST(ParameterDbTest, PrmFileLoadIllegalActions) {
    REQUIREMENT("PRMDB-001");
    Svc::PrmDbImpl impl("PrmDbImpl");

    impl.init(10, 0);
    impl.configure("/prm/TestFile.prm");
    impl.configureSandbox("/prm");

    Svc::PrmDbTester tester(impl);

    tester.init();

    // connect ports
    connectPorts(impl, tester);

    tester.runPrmFileLoadIllegal();
}

TEST(ParameterDbTest, PrmFileLoadEmptyFileName) {
    REQUIREMENT("PRMDB-005");
    Svc::PrmDbImpl impl("PrmDbImpl");

    impl.init(10, 0);
    impl.configure("/prm/TestFile.prm");
    impl.configureSandbox("/prm");

    Svc::PrmDbTester tester(impl);

    tester.init();

    // connect ports
    connectPorts(impl, tester);

    tester.runPrmFileLoadEmptyFileName();
}

TEST(ParameterDbTest, PrmFileLoadSandboxViolation) {
    REQUIREMENT("PRMDB-001");
    Svc::PrmDbImpl impl("PrmDbImpl");

    impl.init(10, 0);
    impl.configure("/prm/TestFile.prm");

    Svc::PrmDbTester tester(impl);

    tester.init();

    // connect ports
    connectPorts(impl, tester);

    tester.runPrmFileLoadSandboxViolation();
}

TEST(ParameterDbTest, PrmShorterSaveDoesNotCorrupt) {
    REQUIREMENT("PRMDB-004");
    Svc::PrmDbImpl impl("PrmDbImpl");

    impl.init(10, 0);
    impl.configure("/prm/TestFile.prm");
    impl.configureSandbox("/prm");

    Svc::PrmDbTester tester(impl);

    tester.init();

    // connect ports
    connectPorts(impl, tester);

    tester.runShorterSaveDoesNotCorrupt();
}

TEST(ParameterDbTest, PrmSaveReplacesFile) {
    COMMENT("A save leaves only what it wrote in the file, and a save that fails leaves the file as it was");
    REQUIREMENT("PRMDB-004");
    Svc::PrmDbImpl impl("PrmDbImpl");

    impl.init(10, 0);
    impl.configure("/prm/TestFile.prm");
    impl.configureSandbox("/prm");

    Svc::PrmDbTester tester(impl);

    tester.init();

    // connect ports
    connectPorts(impl, tester);

    tester.runSaveReplacesFile();
}

TEST(ParameterDbTest, PrmFileLoadTooManyRecords) {
    REQUIREMENT("PRMDB-001");
    Svc::PrmDbImpl impl("PrmDbImpl");

    impl.init(10, 0);
    impl.configure("/prm/TestFile.prm");
    impl.configureSandbox("/prm");

    Svc::PrmDbTester tester(impl);

    tester.init();

    // connect ports
    connectPorts(impl, tester);

    tester.runPrmFileLoadTooManyRecords();
}

TEST(ParameterDbTest, PrmIdNotFoundThrottleClear) {
    REQUIREMENT("PRMDB-002");
    Svc::PrmDbImpl impl("PrmDbImpl");

    impl.init(10, 0);
    impl.configure("/prm/TestFile.prm");
    impl.configureSandbox("/prm");

    Svc::PrmDbTester tester(impl);

    tester.init();

    // connect ports
    connectPorts(impl, tester);

    tester.runPrmIdNotFoundThrottleClear();
}

TEST(ParameterDbRules, Random) {
    COMMENT("Random dispatch of the Prm rules against a shadow model of the databases and of the file");
    REQUIREMENT("PRMDB-001");
    REQUIREMENT("PRMDB-002");
    REQUIREMENT("PRMDB-003");
    REQUIREMENT("PRMDB-004");
    REQUIREMENT("PRMDB-005");
    STest::Random::seed();
    Svc::PrmDbImpl impl("PrmDbImpl");

    impl.init(10, 0);
    impl.configure("/prm/TestFile.prm");
    impl.configureSandbox("/prm");

    Svc::PrmDbTester tester(impl);

    tester.init();

    // connect ports
    connectPorts(impl, tester);

    tester.runRandomRules(20000);
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
