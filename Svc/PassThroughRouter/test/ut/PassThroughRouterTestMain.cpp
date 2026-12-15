// ======================================================================
// \title  PassThroughRouterTestMain.cpp
// \author kessler
// \brief  cpp file for PassThroughRouter component test main function
// ======================================================================

#include "PassThroughRouterTester.hpp"

#include <Fw/Test/UnitTest.hpp>

TEST(PassThroughRouter, TestRouteAPacket) {
    REQUIREMENT("SVC-PASS_THROUGH_ROUTER-001");
    COMMENT("Route a packet");
    Svc::PassThroughRouterTester tester;
    tester.testRouteAPacket();
}

TEST(PassThroughRouter, TestAllPacketsReturn) {
    REQUIREMENT("SVC-PASS_THROUGH_ROUTER-002");
    COMMENT("Test returning a packet");
    Svc::PassThroughRouterTester tester;
    tester.testAllPacketsReturn();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
