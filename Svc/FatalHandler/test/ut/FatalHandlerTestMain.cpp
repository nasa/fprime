// ======================================================================
// \title  FatalHandlerTestMain.cpp
// \brief  cpp file for FatalHandler component test main function
// ======================================================================

#include <limits>

#include "FatalHandlerTester.hpp"
#include "Fw/Test/UnitTest.hpp"

TEST(Limits, AbortOnLowestEventId) {
    REQUIREMENT("FH-001");
    REQUIREMENT("FH-002");
    COMMENT("A FATAL with event id 0 is logged and the process is killed by SIGABRT");
    Svc::FatalHandlerTester tester;
    tester.testAbort(0);
}

TEST(Limits, AbortOnHighestEventId) {
    REQUIREMENT("FH-001");
    REQUIREMENT("FH-002");
    COMMENT("A FATAL with the highest event id is logged and the process is killed by SIGABRT");
    Svc::FatalHandlerTester tester;
    tester.testAbort(std::numeric_limits<FwEventIdType>::max());
}

TEST(OffNominal, ExitWhenAbortIgnored) {
    REQUIREMENT("FH-002");
    COMMENT("When SIGABRT is ignored the process still exits, with status 1");
    Svc::FatalHandlerTester tester;
    tester.testExitWhenAbortIgnored();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
