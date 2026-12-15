// ======================================================================
// \title  ActiveTextLoggerTestMain.cpp
// \author AlesKus
// \brief  cpp file for ActiveTextLogger component test main function
// ======================================================================

#include <Fw/Test/UnitTest.hpp>
#include "ActiveTextLoggerTester.hpp"
#include "STest/Random/Random.hpp"

TEST(Nominal, Logging) {
    REQUIREMENT("ISF-ATL-001");
    REQUIREMENT("ISF-ATL-002");
    REQUIREMENT("ISF-ATL-003");
    REQUIREMENT("ISF-ATL-005");
    Svc::ActiveTextLoggerTester tester;
    tester.runNominalTest();
}

TEST(Nominal, WorkstationTime) {
    REQUIREMENT("ISF-ATL-001");
    Svc::ActiveTextLoggerTester tester;
    tester.testWorkstationTimestamp();
}

TEST(OffNominal, FileHandling) {
    REQUIREMENT("ISF-ATL-002");
    REQUIREMENT("ISF-ATL-004");
    REQUIREMENT("ISF-ATL-005");
    REQUIREMENT("ISF-ATL-006");
    Svc::ActiveTextLoggerTester tester;
    tester.runOffNominalTest();
}

TEST(Filtering, SeverityFilter) {
    REQUIREMENT("ISF-ATL-007");
    REQUIREMENT("ISF-ATL-008");
    Svc::ActiveTextLoggerTester tester;
    tester.testSeverityFilter();
}

TEST(Filtering, DiagnosticDisabled) {
    REQUIREMENT("ISF-ATL-007");
    Svc::ActiveTextLoggerTester tester;
    tester.testSeverityFilterDiagnosticDisabled();
}

namespace Svc {

TEST(ActiveTextLoggerRules, Random) {
    REQUIREMENT("ISF-ATL-001");
    REQUIREMENT("ISF-ATL-003");
    REQUIREMENT("ISF-ATL-007");
    REQUIREMENT("ISF-ATL-008");
    STest::Random::seed();
    ActiveTextLoggerTester tester;
    tester.rulesSetUp();
    tester.runRandomScenario(20000);
}

}  // namespace Svc

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
