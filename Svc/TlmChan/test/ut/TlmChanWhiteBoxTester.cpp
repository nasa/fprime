// ======================================================================
// \title  TlmChanWhiteBoxTester.cpp
// \brief  Dedicated WHITE-BOX coverage tests for TlmChan
//
// WHITE-BOX: every test in this file reads or writes private TlmChan state
// (through the TlmChanTester friend declaration). They exist only because the
// code they cover cannot be reached through the component's ports:
//
// - doHash() selects its algorithm from sizeof(FwChanIdType), fixed at compile
//   time, so only one of its three branches is reachable in any one build.
// - The hash seed is private and random, so a caller cannot choose a channel
//   ID that lands in an empty hash slot once the bucket pool is exhausted.
// - An inactive-buffer entry only keeps its updated flag when Run defers it,
//   which requires TLMCHAN_MAX_ENTRIES_PER_RUN < TLMCHAN_HASH_BUCKETS; the
//   default configuration sets them equal.
//
// A change to TlmChan internals may legitimately break these tests. The
// black-box tests live in Rules/.
// ======================================================================

#include <Fw/Test/UnitTest.hpp>
#include <config/TlmChanImplCfg.hpp>
#include <limits>
#include "TlmChanTester.hpp"

namespace Svc {

void TlmChanTester::runWhiteBoxNarrowHashWidths() {
    // WHITE-BOX: overrides the private m_chanIdSize and calls the private doHash()
    const U32 deployedSize = this->component.m_chanIdSize;

    // 16-bit channel IDs
    this->component.m_chanIdSize = 2;
    for (U32 id = 0; id <= std::numeric_limits<U16>::max(); id++) {
        const FwChanIdType slot = this->component.doHash(static_cast<FwChanIdType>(id));
        ASSERT_LT(slot, static_cast<FwChanIdType>(TLMCHAN_NUM_TLM_HASH_SLOTS));
        ASSERT_EQ(slot, this->component.doHash(static_cast<FwChanIdType>(id)));
    }

    // Channel IDs narrower than 16 bits
    this->component.m_chanIdSize = 1;
    for (U32 id = 0; id <= std::numeric_limits<U8>::max(); id++) {
        const FwChanIdType slot = this->component.doHash(static_cast<FwChanIdType>(id));
        ASSERT_LT(slot, static_cast<FwChanIdType>(TLMCHAN_NUM_TLM_HASH_SLOTS));
        ASSERT_EQ(slot, this->component.doHash(static_cast<FwChanIdType>(id)));
    }

    this->component.m_chanIdSize = deployedSize;
}

void TlmChanTester::runWhiteBoxEmptySlotExhaustion() {
    // WHITE-BOX: calls the private doHash() to keep one hash slot empty
    if (TLMCHAN_NUM_TLM_HASH_SLOTS < 2) {
        printf("SKIP: needs at least two hash slots\n");
        return;
    }
    const FwChanIdType emptySlotId = 0;
    const FwChanIdType emptySlot = this->component.doHash(emptySlotId);
    Fw::Time timeTag;
    Fw::TlmBuffer buff;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buff.serializeFrom(static_cast<U32>(1)));

    // Fill every bucket with channels that hash to the other slots
    U32 stored = 0;
    for (FwChanIdType id = 1; stored < TLMCHAN_HASH_BUCKETS; id++) {
        if (this->component.doHash(id) != emptySlot) {
            this->invoke_to_TlmRecv(0, id, timeTag, buff);
            stored++;
        }
    }
    ASSERT_EVENTS_SIZE(0);

    // A new channel for the empty slot finds no free bucket and is dropped
    this->invoke_to_TlmRecv(0, emptySlotId, timeTag, buff);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TlmChanBucketPoolExhausted_SIZE(1);
    ASSERT_EVENTS_TlmChanBucketPoolExhausted(0, emptySlotId);
    ASSERT_EQ(Fw::TlmValid::INVALID, this->invoke_to_TlmGet(0, emptySlotId, timeTag, buff));
    ASSERT_EQ(0U, buff.getSize());
}

void TlmChanTester::runWhiteBoxIncomparableInactiveUpdated() {
    // WHITE-BOX: sets the private updated flag of an inactive-buffer entry
    const FwChanIdType id = 0x42;
    const U32 firstValue = 0x11111111;
    const U32 secondValue = 0x22222222;
    Fw::Time firstTime(TimeBase::TB_PROC_TIME, 10, 0);
    Fw::Time secondTime(TimeBase::TB_WORKSTATION_TIME, 20, 0);
    Fw::TlmBuffer buff;

    // First value is stored, then Run makes its buffer the inactive one
    this->clearBuffs();
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buff.serializeFrom(firstValue));
    this->invoke_to_TlmRecv(0, id, firstTime, buff);
    this->doRun(true);

    // Second value has an incomparable time tag and is stored in the active buffer
    buff.resetSer();
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buff.serializeFrom(secondValue));
    this->invoke_to_TlmRecv(0, id, secondTime, buff);

    // Mark the inactive copy as still pending, as a deferred entry would be
    TlmChan::TlmSet& inactive = this->component.m_tlmEntries[1 - static_cast<U8>(this->component.m_activeBuffer)];
    bool found = false;
    for (U32 entry = 0; entry < TLMCHAN_HASH_BUCKETS; entry++) {
        if (inactive.buckets[entry].used && (inactive.buckets[entry].id == id)) {
            inactive.buckets[entry].updated = true;
            found = true;
        }
    }
    ASSERT_TRUE(found);

    // The pending inactive copy is returned in preference to the active copy
    Fw::Time readTime;
    Fw::TlmBuffer readBack;
    ASSERT_EQ(Fw::TlmValid::VALID, this->invoke_to_TlmGet(0, id, readTime, readBack));
    U32 readValue = 0;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, readBack.deserializeTo(readValue));
    ASSERT_EQ(firstValue, readValue);
    ASSERT_EQ(firstTime.getTimeBase(), readTime.getTimeBase());
    ASSERT_EQ(firstTime.getSeconds(), readTime.getSeconds());
}

}  // namespace Svc
