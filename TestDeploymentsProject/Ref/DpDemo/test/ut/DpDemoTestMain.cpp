// ======================================================================
// \title  DpDemoTestMain.cpp
// \brief  cpp file for DpDemo component test main function
// ======================================================================

#include <limits>
#include "DpDemoTester.hpp"
#include "Fw/Test/UnitTest.hpp"

#include "STest/Random/Random.hpp"

TEST(Nominal, SelectColor) {
    COMMENT("SelectColor reports the color and the next product carries it");
    Ref::DpDemoTester tester;
    tester.testSelectColor();
}

TEST(Nominal, RunIdle) {
    COMMENT("A cycle with no product in progress writes nothing");
    Ref::DpDemoTester tester;
    tester.testRunIdle();
}

TEST(Limits, ImmediateDefaultPriority) {
    COMMENT("Priority 0 keeps the container default priority");
    Ref::DpDemoTester tester;
    tester.testImmediate(0, Ref::DpDemoTester::DEFAULT_PRIORITY);
}

TEST(Limits, ImmediateLowestOverridePriority) {
    COMMENT("Priority 1 is the lowest value that overrides the default");
    Ref::DpDemoTester tester;
    tester.testImmediate(1, 1);
}

TEST(Limits, ImmediateMaximumPriority) {
    COMMENT("The maximum U32 priority is stored unchanged");
    Ref::DpDemoTester tester;
    tester.testImmediate(std::numeric_limits<U32>::max(), std::numeric_limits<FwDpPriorityType>::max());
}

TEST(OffNominal, ImmediateMemoryFail) {
    COMMENT("An immediate request that gets no buffer fails and writes no product");
    Ref::DpDemoTester tester;
    tester.testImmediateMemoryFail();
}

TEST(Limits, AsyncDefaultPriority) {
    COMMENT("An asynchronous request with priority 0 keeps the container default priority");
    Ref::DpDemoTester tester;
    tester.testAsync(0, Ref::DpDemoTester::DEFAULT_PRIORITY);
}

TEST(Limits, AsyncLowestOverridePriority) {
    COMMENT("An asynchronous request with priority 1 overrides the default");
    Ref::DpDemoTester tester;
    tester.testAsync(1, 1);
}

TEST(OffNominal, AsyncMemoryFail) {
    COMMENT("An asynchronous request whose buffer request fails responds with an error");
    Ref::DpDemoTester tester;
    tester.testAsyncMemoryFail();
}

TEST(OffNominal, BusyImmediate) {
    COMMENT("A request while a product is in progress is refused and the product is kept");
    Ref::DpDemoTester tester;
    tester.testBusyImmediate();
}

TEST(OffNominal, BusyAsync) {
    COMMENT("A request while a container request is outstanding is refused");
    Ref::DpDemoTester tester;
    tester.testBusyAsync();
}

TEST(OffNominal, NotConnected) {
    COMMENT("A request with unconnected data product ports is refused");
    Ref::DpDemoTester tester(false);
    tester.testNotConnected();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    STest::Random::seed();
    return RUN_ALL_TESTS();
}
