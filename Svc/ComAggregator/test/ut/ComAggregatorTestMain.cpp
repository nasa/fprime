// ======================================================================
// \title  ComAggregatorTestMain.cpp
// \author lestarch
// \brief  cpp file for ComAggregator component test main function
// ======================================================================

#include "ComAggregatorTester.hpp"
#include "Fw/Test/UnitTest.hpp"
#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"

TEST(Nominal, Initial) {
    REQUIREMENT("Svc-ComAggregator-007");
    Svc::ComAggregatorTester tester;
    tester.test_initial();
}

TEST(Nominal, Fill) {
    REQUIREMENT("Svc-ComAggregator-001");
    Svc::ComAggregatorTester tester;
    tester.test_initial();
    tester.test_fill();
}

TEST(Nominal, MultiFill) {
    REQUIREMENT("Svc-ComAggregator-001");
    REQUIREMENT("Svc-ComAggregator-006");
    Svc::ComAggregatorTester tester;
    tester.test_initial();
    tester.test_fill_multi();
}

TEST(Nominal, Full) {
    REQUIREMENT("Svc-ComAggregator-002");
    REQUIREMENT("Svc-ComAggregator-003");
    Svc::ComAggregatorTester tester;
    tester.test_initial();
    tester.test_fill_multi();
    tester.test_full();
}

TEST(Nominal, ExactlyFull) {
    REQUIREMENT("Svc-ComAggregator-001");
    Svc::ComAggregatorTester tester;
    tester.test_initial();
    tester.test_fill_multi();
    tester.test_exactly_full();
}

TEST(Nominal, SmallResidualHolds) {
    REQUIREMENT("Svc-ComAggregator-002");
    REQUIREMENT("Svc-ComAggregator-012");
    Svc::ComAggregatorTester tester;
    tester.test_initial();
    tester.test_small_residual_holds();
    tester.test_fill_multi();
    tester.test_timeout();
}

TEST(Nominal, Timeout) {
    REQUIREMENT("Svc-ComAggregator-004");
    Svc::ComAggregatorTester tester;
    tester.test_initial();
    tester.test_fill_multi();
    tester.test_timeout();
}

TEST(OffNominal, TimeoutEmpty) {
    REQUIREMENT("Svc-ComAggregator-004");
    Svc::ComAggregatorTester tester;
    tester.test_initial();
    tester.test_timeout_zero();
    tester.test_fill_multi();
    tester.test_full();
}

TEST(OffNominal, TimeoutOverflowPrevention) {
    REQUIREMENT("Svc-ComAggregator-004");
    Svc::ComAggregatorTester tester;
    tester.test_initial();
    tester.test_fill_multi();
    tester.test_timeout_overflow_prevention();
    // Now ensure normal operation resumes
    tester.test_fill_multi();
    tester.test_timeout();
}

TEST(Nominal, HoldWhileWaiting) {
    REQUIREMENT("Svc-ComAggregator-002");
    Svc::ComAggregatorTester tester;
    tester.test_initial();
    tester.test_fill_multi();
    tester.test_hold_while_waiting();
}

TEST(Nominal, Clear) {
    REQUIREMENT("Svc-ComAggregator-005");
    Svc::ComAggregatorTester tester;
    tester.test_initial();
    tester.test_fill_multi();
    tester.test_full();
    tester.test_fill_multi();
    tester.test_timeout();
    tester.test_fill_multi();
    tester.test_full();
}

TEST(Spanning, SplitAcrossTwoFrames) {
    REQUIREMENT("Svc-ComAggregator-009");
    REQUIREMENT("Svc-ComAggregator-011");
    Svc::ComAggregatorTester tester(Svc::ComAggregatorTester::DEFAULT_AGGREGATION_SIZE, true);
    tester.test_spanning_split_two();
}

TEST(Spanning, SpanCompleteMiddleFrame) {
    REQUIREMENT("Svc-ComAggregator-010");
    REQUIREMENT("Svc-ComAggregator-011");
    Svc::ComAggregatorTester tester(Svc::ComAggregatorTester::DEFAULT_AGGREGATION_SIZE, true);
    tester.test_spanning_three_frames();
}

TEST(Spanning, IdlePacketSpansFrames) {
    REQUIREMENT("Svc-ComAggregator-012");
    Svc::ComAggregatorTester tester(Svc::ComAggregatorTester::DEFAULT_AGGREGATION_SIZE, true);
    tester.test_spanning_idle_span();
}

TEST(Assertions, ReconfigureWithoutCleanup) {
    REQUIREMENT("Svc-ComAggregator-013");
    Svc::ComAggregatorTester tester;
    tester.test_reconfigure_without_cleanup_asserts();
}

TEST(Assertions, ConfigureInvalidSize) {
    REQUIREMENT("Svc-ComAggregator-013");
    Svc::ComAggregatorTester tester;
    tester.test_configure_invalid_size_asserts();
}

TEST(Assertions, ConfigureAllocationFailure) {
    REQUIREMENT("Svc-ComAggregator-013");
    Svc::ComAggregatorTester tester;
    tester.test_configure_allocation_failure_asserts();
}

TEST(Lifecycle, Cleanup) {
    REQUIREMENT("Svc-ComAggregator-013");
    Svc::ComAggregatorTester tester;
    tester.test_cleanup();
}

TEST(Lifecycle, DataInAfterCleanup) {
    REQUIREMENT("Svc-ComAggregator-013");
    Svc::ComAggregatorTester tester;
    tester.test_datain_after_cleanup_asserts();
}

TEST(Lifecycle, CleanupWhileHeld) {
    REQUIREMENT("Svc-ComAggregator-013");
    Svc::ComAggregatorTester tester;
    tester.test_initial();
    tester.test_fill(false);
    tester.test_cleanup_while_held_asserts();
}

TEST(Lifecycle, CleanupDropsHeldPacket) {
    REQUIREMENT("Svc-ComAggregator-013");
    Svc::ComAggregatorTester tester;
    tester.test_initial();
    tester.test_cleanup_drops_held_packet();
}

// Per-instance aggregation size: the smallest size non-spanning supports
TEST(PerInstance, MinimumNonSpanningSize) {
    REQUIREMENT("Svc-ComAggregator-013");
    Svc::ComAggregatorTester tester(Svc::ComAggregator::MIN_NON_SPANNING_AGGREGATION_SIZE);
    tester.test_initial();
    tester.test_exactly_full();
    tester.test_small_residual_holds();
    tester.test_fill_multi();
    tester.test_timeout();
}

// Per-instance aggregation size: a random size at or above the non-spanning minimum, below the default
TEST(PerInstance, SmallAggregationSize) {
    REQUIREMENT("Svc-ComAggregator-013");
    const FwSizeType size =
        STest::Pick::lowerUpper(static_cast<U32>(Svc::ComAggregator::MIN_NON_SPANNING_AGGREGATION_SIZE),
                                static_cast<U32>(Svc::ComAggregatorTester::DEFAULT_AGGREGATION_SIZE - 1));
    Svc::ComAggregatorTester tester(size);
    tester.test_initial();
    tester.test_fill_multi();
    tester.test_full();
    tester.test_fill_multi();
    tester.test_timeout();
    tester.test_small_residual_holds();
    tester.test_fill_multi();
    tester.test_exactly_full();
}

// Per-instance aggregation size: the largest size spanning supports (TM First Header Pointer range)
TEST(PerInstance, LargestSpanningSize) {
    REQUIREMENT("Svc-ComAggregator-013");
    Svc::ComAggregatorTester tester(static_cast<FwSizeType>(Svc::Ccsds::TMSubfields::FHP_IDLE_DATA_ONLY), true);
    tester.test_spanning_split_two();
}

TEST(PerInstance, LargeNonSpanningSize) {
    REQUIREMENT("Svc-ComAggregator-013");
    Svc::ComAggregatorTester tester(4096);
    tester.test_initial();
    tester.test_fill_multi();
    tester.test_full();
    tester.test_fill_multi();
    tester.test_timeout();
}

TEST(Assertions, OversizeHoldWithoutSpanning) {
    REQUIREMENT("Svc-ComAggregator-008");
    Svc::ComAggregatorTester tester;
    tester.test_initial();
    tester.test_fill_multi();
    tester.test_oversize_hold_asserts();
}

TEST(Assertions, OversizeFillWithoutSpanning) {
    REQUIREMENT("Svc-ComAggregator-008");
    Svc::ComAggregatorTester tester;
    tester.test_oversize_fill_asserts();
}

TEST(Spanning, FailureDropsSplitRemainder) {
    REQUIREMENT("Svc-ComAggregator-007");
    REQUIREMENT("Svc-ComAggregator-009");
    Svc::ComAggregatorTester tester(Svc::ComAggregatorTester::DEFAULT_AGGREGATION_SIZE, true);
    tester.test_spanning_failure_drops_split_remainder();
}

// Randomized spanning: apply rules in a random sequence against the shadow byte-stream model
static void run_spanning_randomized(Svc::ComAggregatorTester& tester) {
    const U32 numRulesToApply = 10000;
    tester.spanning_rbt_start();
    Svc::ComAggregatorTester::Spanning__SendPacket ruleSendPacket;
    Svc::ComAggregatorTester::Spanning__SendPacketWhileWaiting ruleSendPacketWhileWaiting;
    Svc::ComAggregatorTester::Spanning__Timeout ruleTimeout;
    Svc::ComAggregatorTester::Spanning__StatusFailure ruleStatusFailure;
    Svc::ComAggregatorTester::Spanning__ReturnAndStatus ruleReturnAndStatus;

    STest::Rule<Svc::ComAggregatorTester>* rules[] = {
        &ruleSendPacket, &ruleSendPacketWhileWaiting, &ruleTimeout, &ruleStatusFailure, &ruleReturnAndStatus,
    };

    STest::RandomScenario<Svc::ComAggregatorTester> random("Random Rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
    STest::BoundedScenario<Svc::ComAggregatorTester> bounded("Bounded Random Rules Scenario", random, numRulesToApply);
    const U32 numSteps = bounded.run(tester);
    printf("Ran %u steps.\n", numSteps);
    tester.spanning_rbt_finish();
}

TEST(Spanning, RandomizedTesting) {
    REQUIREMENT("Svc-ComAggregator-001");
    REQUIREMENT("Svc-ComAggregator-002");
    REQUIREMENT("Svc-ComAggregator-003");
    REQUIREMENT("Svc-ComAggregator-004");
    REQUIREMENT("Svc-ComAggregator-005");
    REQUIREMENT("Svc-ComAggregator-006");
    REQUIREMENT("Svc-ComAggregator-009");
    REQUIREMENT("Svc-ComAggregator-010");
    REQUIREMENT("Svc-ComAggregator-011");
    REQUIREMENT("Svc-ComAggregator-012");
    Svc::ComAggregatorTester tester(Svc::ComAggregatorTester::DEFAULT_AGGREGATION_SIZE, true);
    run_spanning_randomized(tester);
}

// Randomized spanning with a per-instance aggregation size: small sizes make idle packets span often
TEST(PerInstance, RandomizedSpanningSmallSize) {
    REQUIREMENT("Svc-ComAggregator-009");
    REQUIREMENT("Svc-ComAggregator-010");
    REQUIREMENT("Svc-ComAggregator-013");
    const FwSizeType size = STest::Pick::lowerUpper(static_cast<U32>(Svc::Ccsds::Utils::IdlePacket::MIN_SIZE) + 1, 128);
    Svc::ComAggregatorTester tester(size, true);
    run_spanning_randomized(tester);
}

int main(int argc, char** argv) {
    STest::Random::seed();
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
