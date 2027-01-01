// ----------------------------------------------------------------------
// TestMain.cpp
// ----------------------------------------------------------------------

#include <Fw/Test/UnitTest.hpp>
#include "STest/Random/Random.hpp"
#include "SeqDispatcherTester.hpp"

TEST(Nominal, testDispatch) {
    Svc::SeqDispatcherTester tester;
    tester.testDispatch();
}

TEST(Nominal, testLogStatus) {
    Svc::SeqDispatcherTester tester;
    tester.testLogStatus();
}

TEST(RunArgs, testRunArgsWithValidArguments) {
    Svc::SeqDispatcherTester tester;
    tester.testRunArgsWithValidArguments();
}

TEST(RunArgs, testRunArgsWithMaxSizedArguments) {
    Svc::SeqDispatcherTester tester;
    tester.testRunArgsWithMaxSizedArguments();
}

TEST(RunArgs, testRunArgsOnePastMaxSize) {
    Svc::SeqDispatcherTester tester;
    tester.testRunArgsOnePastMaxSize();
}

TEST(RunArgs, testRunArgsNoSequencersAvailable) {
    Svc::SeqDispatcherTester tester;
    tester.testRunArgsNoSequencersAvailable();
}

TEST(RunArgs, testRunArgsBlockingVsNonBlocking) {
    Svc::SeqDispatcherTester tester;
    tester.testRunArgsBlockingVsNonBlocking();
}

TEST(CancelName, testCancelName) {
    Svc::SeqDispatcherTester tester;
    tester.testCancelName();
}

TEST(CancelName, testCancelNameNotFound) {
    Svc::SeqDispatcherTester tester;
    tester.testCancelNameNotFound();
}

TEST(CancelAll, testCancelAll) {
    Svc::SeqDispatcherTester tester;
    tester.testCancelAll();
}

TEST(CancelAll, testCancelAllNoneRunning) {
    Svc::SeqDispatcherTester tester;
    tester.testCancelAllNoneRunning();
}

TEST(Health, testPing) {
    Svc::SeqDispatcherTester tester;
    tester.testPing();
}

TEST(Health, testPingQueueFull) {
    Svc::SeqDispatcherTester tester;
    tester.testPingQueueFull();
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

namespace {
constexpr U32 RANDOM_STEPS = 5000;
}

TEST(SeqDispatcherRules, RandomAllConnected) {
    COMMENT("Random dispatch of the Dispatch rules against a shadow model, every sequencer connected");
    STest::Random::seed();
    Svc::SeqDispatcherTester tester;
    tester.rulesSetUp();
    tester.runRandomScenario(RANDOM_STEPS);
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
