// ======================================================================
// \title  TlmChan/test/ut/Tester.hpp
// \author tcanham
// \brief  hpp file for TlmChan test harness implementation class
// ======================================================================

#ifndef TESTER_HPP
#define TESTER_HPP

#include <Os/CountingSemaphore.hpp>
#include <map>
#include <vector>
#include "Svc/TlmChan/TlmChan.hpp"
#include "TestUtils/RuleBasedTesting.hpp"
#include "TlmChanGTestBase.hpp"

namespace Svc {

class TlmChanTester : public TlmChanGTestBase {
    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

  public:
    //! Construct object TlmChanTester
    //! \param connectPktSend: when false the PktSend output port is left unconnected
    explicit TlmChanTester(bool connectPktSend = true);

    //! Destroy object TlmChanTester
    //!
    ~TlmChanTester();

  public:
    // ----------------------------------------------------------------------
    // Functional tests
    // ----------------------------------------------------------------------

    void runNominalChannel();
    void runMultiChannel();
    void runOffNominal();
    void runUpdatedFlagClearGuarded();

    //! Verify that Run_handler's CPU processing guard fires correctly when the
    //! number of updated telemetry entries exceeds TLMCHAN_MAX_ENTRIES_PER_RUN.
    //! Checks that deferred entries are counted, that a TlmChanEpochProcessingCapReached
    //! WARNING_HI event is emitted with the deferred count (and that no extra
    //! guard packet is injected into the downlink stream), that
    //! m_procCapCount increments cumulatively across successive capped invocations,
    //! and that the event stops at its throttle until CLEAR_EVENT_THROTTLE.
    void runProcGuard();
    void runProcCapLimits();

    //! Verify that exhausting the hash-bucket pool drops the new channel with a
    //! TlmChanBucketPoolExhausted WARNING_HI event instead of asserting.
    void runBucketPoolExhaustion();

    //! Verify that the TlmChanBucketPoolExhausted warning stops at its throttle and that
    //! CLEAR_EVENT_THROTTLE lets it be emitted again.
    void runBucketPoolExhaustionThrottleClear();

    //! Verify that Run drops a value that does not fit in an empty packet with a
    //! TlmChanValueTooLarge WARNING_HI event, still downlinks the other channels, and
    //! downlinks a value of the largest size that fits.
    void runValueTooLarge();

    //! Verify that a dropped value counts toward TLMCHAN_MAX_ENTRIES_PER_RUN: with one oversized
    //! channel among one update more than the cap, one other channel is deferred.
    void runValueTooLargeWithCap();

    // ----------------------------------------------------------------------
    // doHash() cyber-security tests
    //
    // The original hash  doHash(id) = (id % MOD) % SLOTS  was a linear
    // transformation that let an attacker pre-compute channel IDs that all
    // map to the same slot, fill the free-bucket pool with junk, and shadow
    // legitimate telemetry channels (DoS + channel-shadowing attack).
    //
    // The replacement uses a seeded Murmur3 (≥32-bit IDs), Wang (16-bit), or
    // XOR-then-modulo (<16-bit) hash so that the slot mapping is
    // unpredictable without the per-boot seed.  The five tests below verify
    // each security property independently.
    // ----------------------------------------------------------------------

    //! Identify which hash width-branch is compiled in and verify that every
    //! output is within [0, TLMCHAN_NUM_TLM_HASH_SLOTS).  Prints a one-line
    //! note to stdout so the test log records the active code path.
    void runHashSizeIdentification();

    //! Confirm that repeated calls to doHash() with the same ID always return
    //! the same slot within a single session.  Determinism is required for
    //! correct table lookups; non-determinism here would be a regression.
    void runHashDeterminism();

    //! Confirm that two independently constructed TlmChan instances receive
    //! different random seeds, so an attacker cannot pre-compute a collision
    //! list for a target instance without capturing its seed at boot.
    //! Also verifies that the different seeds produce different slot mappings
    //! for the same set of channel IDs.
    void runHashSeedDiversity();

    //! Avalanche-effect test: flipping a single bit in a channel ID must
    //! change the hash output for a statistically significant fraction of
    //! cases.  A linear (or near-linear) hash fails this test, confirming the
    //! old vulnerability is gone.
    void runHashAvalanche();

    //! Direct regression against the original attack vector.
    //!
    //! Old exploit: channel IDs that are multiples of TLMCHAN_NUM_TLM_HASH_SLOTS
    //! all mapped to slot 0 under the linear hash, letting an attacker fill the
    //! free-bucket pool without any secret knowledge.
    //!
    //! This test generates exactly those IDs and verifies that the seeded hash
    //! scatters them across slots so that no single slot accumulates enough
    //! collisions to exhaust TLMCHAN_HASH_BUCKETS.
    void runCollisionHardening();

    //! Statistical uniformity test: hash a large population of sequential IDs
    //! and confirm that the slot occupancy counts fall within a reasonable
    //! band around the expected value.  Hot-spot slots weaken collision
    //! resistance and degrade lookup performance.
    void runHashDistribution();

    // ----------------------------------------------------------------------
    // Rules (group: Chan)
    // ----------------------------------------------------------------------

    //! Write a channel that has never been written
    FW_RBT_DEFINE_RULE(TlmChanTester, Chan, RecvNew);

    //! Write a channel that has been written before
    FW_RBT_DEFINE_RULE(TlmChanTester, Chan, RecvExisting);

    //! Read back a channel that has been written before
    FW_RBT_DEFINE_RULE(TlmChanTester, Chan, GetKnown);

    //! Read back a channel that has never been stored
    FW_RBT_DEFINE_RULE(TlmChanTester, Chan, GetUnknown);

    //! Invoke Run and check the downlinked packets
    FW_RBT_DEFINE_RULE(TlmChanTester, Chan, Run);

    //! Ping the component
    FW_RBT_DEFINE_RULE(TlmChanTester, Chan, Ping);

    //! Fill the active store to capacity so the next new channel is dropped
    FW_RBT_DEFINE_RULE(TlmChanTester, Chan, FillStore);

    //! Apply the Chan rules in a random order
    void runRandomRules(U32 steps);

    // ----------------------------------------------------------------------
    // Dedicated WHITE-BOX coverage tests (see TlmChanWhiteBoxTester.cpp)
    //
    // These tests read or write TlmChan private state because the code they
    // cover cannot be reached through the component's ports. They are kept
    // apart from the black-box rules-based tests (Rules/).
    // ----------------------------------------------------------------------

    //! WHITE-BOX: exercise the 16-bit and sub-16-bit doHash() branches by overriding m_chanIdSize
    void runWhiteBoxNarrowHashWidths();

    //! WHITE-BOX: exhaust the bucket pool, then write a channel whose hash slot is still empty
    void runWhiteBoxEmptySlotExhaustion();

    //! WHITE-BOX: read a channel whose inactive copy is still flagged updated and has an incomparable time tag
    void runWhiteBoxIncomparableInactiveUpdated();

  private:
    // ----------------------------------------------------------------------
    // Handlers for typed from ports
    // ----------------------------------------------------------------------

    //! Handler for from_PktSend
    //!
    void from_PktSend_handler(const FwIndexType portNum,  //!< The port number
                              Fw::ComBuffer& data,        //!< Buffer containing packet data
                              U32 context                 //!< Call context value; meaning chosen by user
    );

    //! Handler for from_pingOut
    //!
    void from_pingOut_handler(const FwIndexType portNum,  //!< The port number
                              U32 key                     //!< Value to return to pinger
    );

  private:
    // ----------------------------------------------------------------------
    // Helper methods
    // ----------------------------------------------------------------------

    //! Connect ports
    //!
    void connectPorts();

    //! Initialize components
    //!
    void initComponents();

    static void runTask(void* argument);

    void sendBuff(FwChanIdType id, U32 val);
    bool doRun(bool check);
    void checkBuff(FwChanIdType chanNum, FwChanIdType totalChan, FwChanIdType id, U32 val);

    void clearBuffs();

    //! Verify the ProcCapReached event emitted by Run_handler when the
    //! processing cap was reached.  Asserts that exactly one event was
    //! emitted for the current run and that its parameters match.
    //!
    void checkGuardEvent(U32 expectedDeferred, U32 expectedCapCount);

    // dump functions
    void dumpHash();
    static void dumpTlmEntry(TlmChan::TlmEntry* entry);

  private:
    // ----------------------------------------------------------------------
    // Variables
    // ----------------------------------------------------------------------

    //! The component under test
    //!
    TlmChan component;
    // Keep a history
    FwChanIdType m_numBuffs;
    Fw::ComBuffer m_rcvdBuffer[TLMCHAN_HASH_BUCKETS];
    bool m_bufferRecv;

    Os::CountingSemaphore m_packetSendGateArmed;
    Os::CountingSemaphore m_packetSendEntered;
    Os::CountingSemaphore m_packetSendReleased;
    Os::CountingSemaphore m_runComplete;

    // ----------------------------------------------------------------------
    // Rules helpers and shadow model. The rules check only what leaves the
    // component: TlmGet results, packets, events and ping responses.
    // ----------------------------------------------------------------------

    //! One stored channel value
    struct RulesValue {
        Fw::Time time;
        std::vector<U8> data;
        bool updated;
    };

    //! One of the two telemetry stores
    struct RulesStore {
        std::map<FwChanIdType, RulesValue> values;  //!< Stored channels
        std::vector<FwChanIdType> order;            //!< Channel IDs in order of first write
    };

    // ----------------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------------

    //! Pick a time tag from a small space so equal, older, newer and incomparable tags all occur
    static Fw::Time rulesPickTime();

    //! Pick a channel ID that has never been written to either store
    FwChanIdType rulesPickUnknownId() const;

    //! Send a random value for a channel through TlmRecv and check the result against the model
    void rulesRecv(FwChanIdType id);

    //! Read a channel through TlmGet and check the result against the model
    void rulesGet(FwChanIdType id);

    //! Check the packets captured from PktSend against the expected channel sequence
    void rulesCheckPackets(const std::vector<FwChanIdType>& expectedIds, const RulesStore& source);

    const bool m_pktSendConnected;           //!< Whether PktSend is connected
    RulesStore m_rulesStores[2];             //!< Shadow stores
    U8 m_rulesActive = 0;                    //!< Index of the shadow store receiving writes
    std::vector<FwChanIdType> m_rulesKnown;  //!< Every channel ID stored so far
    U32 m_rulesCapCount = 0;                 //!< Expected number of capped Run invocations
    U32 m_rulesDropCount = 0;                //!< Number of channels dropped because the store was full
};

}  // end namespace Svc

#endif
