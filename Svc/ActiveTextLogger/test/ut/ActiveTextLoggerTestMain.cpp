// ======================================================================
// \title  ActiveTextLoggerTestMain.cpp
// \author AlesKus
// \brief  cpp file for ActiveTextLogger component test main function
// ======================================================================

#include <Fw/Test/UnitTest.hpp>
#include "ActiveTextLoggerTester.hpp"
#include "STest/Random/Random.hpp"

TEST(Nominal, Logging) {
    Svc::ActiveTextLoggerTester tester;
    tester.runNominalTest();
}

TEST(Nominal, WorkstationTime) {
    Svc::ActiveTextLoggerTester tester;
    tester.testWorkstationTimestamp();
}

TEST(OffNominal, FileHandling) {
    Svc::ActiveTextLoggerTester tester;
    tester.runOffNominalTest();
}

TEST(Filtering, SeverityFilter) {
    Svc::ActiveTextLoggerTester tester;
    tester.testSeverityFilter();
}

TEST(Filtering, DiagnosticDisabled) {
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
