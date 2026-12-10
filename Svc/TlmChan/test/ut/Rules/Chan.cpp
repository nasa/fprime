// ======================================================================
// \title  Chan.cpp
// \brief  Rule implementations for the Chan rule group
//
// The rules drive TlmChan through its input ports and check only what
// leaves the component (TlmGet results, downlinked packets, events and
// ping responses).
// ======================================================================

#include <Fw/Com/ComPacket.hpp>
#include <Fw/Test/UnitTest.hpp>
#include <config/TlmChanImplCfg.hpp>
#include "STest/Pick/Pick.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "Svc/TlmChan/test/ut/TlmChanTester.hpp"

namespace Svc {

namespace {
// Largest channel value used by the rules, in bytes
constexpr U32 RULES_MAX_VALUE_SIZE = 12;
// Throttle of the TlmChanBucketPoolExhausted event, as declared in TlmChan.fpp
constexpr U32 RULES_POOL_EXHAUSTED_THROTTLE = 10;

// Throttle of the TlmChanEpochProcessingCapReached event, as declared in TlmChan.fpp
constexpr U32 RULES_CAP_REACHED_THROTTLE = 5;
}  // namespace

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------

Fw::Time TlmChanTester::rulesPickTime() {
    static const TimeBase bases[] = {TimeBase::TB_NONE, TimeBase::TB_PROC_TIME, TimeBase::TB_WORKSTATION_TIME};
    // Mostly one base so ordered comparisons dominate; other bases make tags incomparable
    const TimeBase base = (STest::Pick::lowerUpper(0, 3) == 0) ? bases[STest::Pick::lowerUpper(1, 2)] : bases[0];
    return Fw::Time(base, STest::Pick::lowerUpper(0, 3), STest::Pick::lowerUpper(0, 2));
}

FwChanIdType TlmChanTester::rulesPickUnknownId() const {
    FwChanIdType id = static_cast<FwChanIdType>(STest::Pick::any());
    while (this->m_rulesStores[0].values.count(id) || this->m_rulesStores[1].values.count(id)) {
        id = static_cast<FwChanIdType>(id + 1);
    }
    return id;
}

void TlmChanTester::rulesRecv(FwChanIdType id) {
    this->clearHistory();
    Fw::Time time = rulesPickTime();
    std::vector<U8> data(STest::Pick::lowerUpper(1, RULES_MAX_VALUE_SIZE));
    for (U8& byte : data) {
        byte = static_cast<U8>(STest::Pick::any());
    }
    Fw::TlmBuffer buffer;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(data.data(), data.size(), Fw::Serialization::OMIT_LENGTH));

    RulesStore& store = this->m_rulesStores[this->m_rulesActive];
    const bool isNew = (store.values.count(id) == 0);
    const bool dropped = isNew && (store.order.size() >= TLMCHAN_HASH_BUCKETS);

    this->invoke_to_TlmRecv(0, id, time, buffer);

    if (dropped) {
        // A channel that does not fit is dropped and reported, until the event throttle is reached
        if (this->m_rulesDropCount < RULES_POOL_EXHAUSTED_THROTTLE) {
            ASSERT_EVENTS_SIZE(1);
            ASSERT_EVENTS_TlmChanBucketPoolExhausted_SIZE(1);
            ASSERT_EVENTS_TlmChanBucketPoolExhausted(0, id);
        } else {
            ASSERT_EVENTS_SIZE(0);
        }
        this->m_rulesDropCount++;
    } else {
        ASSERT_EVENTS_SIZE(0);
        if (isNew) {
            store.order.push_back(id);
            if ((this->m_rulesStores[0].values.count(id) + this->m_rulesStores[1].values.count(id)) == 0) {
                this->m_rulesKnown.push_back(id);
            }
        }
        RulesValue& value = store.values[id];
        value.time = time;
        value.data = data;
        value.updated = true;
    }
    ASSERT_from_PktSend_SIZE(0);
    // The stored value must be observable regardless of the outcome
    this->rulesGet(id);
}

void TlmChanTester::rulesGet(FwChanIdType id) {
    const RulesStore& active = this->m_rulesStores[this->m_rulesActive];
    const RulesStore& inactive = this->m_rulesStores[1 - this->m_rulesActive];
    const auto activeIt = active.values.find(id);
    const auto inactiveIt = inactive.values.find(id);
    const RulesValue* expected = nullptr;
    if ((activeIt != active.values.end()) && (inactiveIt != inactive.values.end())) {
        // Stored in both: the newer time tag wins; ties and older tags yield the most recently written store
        const Fw::TimeComparison comparison = Fw::Time::compare(inactiveIt->second.time, activeIt->second.time);
        if (comparison == Fw::TimeComparison::GT) {
            expected = &inactiveIt->second;
        } else if (comparison != Fw::TimeComparison::INCOMPARABLE) {
            expected = &activeIt->second;
        } else {
            expected = inactiveIt->second.updated ? &inactiveIt->second : &activeIt->second;
        }
    } else if (activeIt != active.values.end()) {
        expected = &activeIt->second;
    } else if (inactiveIt != inactive.values.end()) {
        expected = &inactiveIt->second;
    }

    // Pre-load the outputs with junk so a missing write is detected
    Fw::Time time(TimeBase::TB_SC_TIME, 0xA5A5, 0x5A);
    Fw::TlmBuffer buffer;
    const U32 junk = 0xDEADBEEF;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(junk));

    const Fw::TlmValid valid = this->invoke_to_TlmGet(0, id, time, buffer);

    if (expected == nullptr) {
        ASSERT_EQ(Fw::TlmValid::INVALID, valid);
        ASSERT_EQ(0U, buffer.getSize());
    } else {
        ASSERT_EQ(Fw::TlmValid::VALID, valid);
        ASSERT_EQ(expected->time.getTimeBase(), time.getTimeBase());
        ASSERT_EQ(expected->time.getSeconds(), time.getSeconds());
        ASSERT_EQ(expected->time.getUSeconds(), time.getUSeconds());
        ASSERT_EQ(expected->data.size(), buffer.getSize());
        for (FwSizeType i = 0; i < expected->data.size(); i++) {
            ASSERT_EQ(expected->data[i], buffer.getBuffAddr()[i]) << "RulesValue mismatch at byte " << i;
        }
    }
}

void TlmChanTester::rulesCheckPackets(const std::vector<FwChanIdType>& expectedIds, const RulesStore& source) {
    FwSizeType next = 0;
    for (FwChanIdType n = 0; n < this->m_numBuffs; n++) {
        Fw::ComBuffer& packet = this->m_rcvdBuffer[n];
        packet.resetDeser();
        FwPacketDescriptorType descriptor = 0;
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, packet.deserializeTo(descriptor));
        ASSERT_EQ(static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_TELEM), descriptor);
        // No empty packets
        ASSERT_GT(packet.getDeserializeSizeLeft(), 0U);
        while (packet.getDeserializeSizeLeft() > 0) {
            ASSERT_LT(next, expectedIds.size()) << "More channels downlinked than were updated";
            const RulesValue& expected = source.values.at(expectedIds[next]);
            FwChanIdType id = 0;
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, packet.deserializeTo(id));
            ASSERT_EQ(expectedIds[next], id);
            Fw::Time time;
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, packet.deserializeTo(time));
            ASSERT_EQ(expected.time.getTimeBase(), time.getTimeBase());
            ASSERT_EQ(expected.time.getSeconds(), time.getSeconds());
            ASSERT_EQ(expected.time.getUSeconds(), time.getUSeconds());
            U8 data[RULES_MAX_VALUE_SIZE];
            FwSizeType size = expected.data.size();
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, packet.deserializeTo(data, size, Fw::Serialization::OMIT_LENGTH));
            ASSERT_EQ(expected.data.size(), size);
            for (FwSizeType i = 0; i < size; i++) {
                ASSERT_EQ(expected.data[i], data[i]) << "RulesValue mismatch at byte " << i;
            }
            next++;
        }
    }
    ASSERT_EQ(expectedIds.size(), next) << "Fewer channels downlinked than were updated";
}

void TlmChanTester::runRandomRules(U32 steps) {
    Chan__RecvNew recvNew;
    Chan__RecvExisting recvExisting;
    Chan__GetKnown getKnown;
    Chan__GetUnknown getUnknown;
    Chan__Run run;
    Chan__Ping ping;
    Chan__FillStore fillStore;
    STest::Rule<TlmChanTester>* rules[] = {
        &recvNew, &recvExisting, &getKnown, &getUnknown, &run, &ping, &fillStore,
    };
    STest::RandomScenario<TlmChanTester> random("Random Chan rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
    STest::BoundedScenario<TlmChanTester> bounded("Bounded random Chan rules", random, steps);
    const U32 applied = bounded.run(*this);
    ASSERT_EQ(steps, applied);
}

// ----------------------------------------------------------------------
// RecvNew: write a channel that has never been written
// ----------------------------------------------------------------------

bool TlmChanTester::Chan__RecvNew__precondition() const {
    return true;
}

void TlmChanTester::Chan__RecvNew__action() {
    this->rulesRecv(this->rulesPickUnknownId());
}

// ----------------------------------------------------------------------
// RecvExisting: write a channel that has been written before
// ----------------------------------------------------------------------

bool TlmChanTester::Chan__RecvExisting__precondition() const {
    return !this->m_rulesKnown.empty();
}

void TlmChanTester::Chan__RecvExisting__action() {
    const U32 index = STest::Pick::startLength(0, static_cast<U32>(this->m_rulesKnown.size()));
    this->rulesRecv(this->m_rulesKnown[index]);
}

// ----------------------------------------------------------------------
// GetKnown: read back a channel that has been written before
// ----------------------------------------------------------------------

bool TlmChanTester::Chan__GetKnown__precondition() const {
    return !this->m_rulesKnown.empty();
}

void TlmChanTester::Chan__GetKnown__action() {
    this->clearHistory();
    const U32 index = STest::Pick::startLength(0, static_cast<U32>(this->m_rulesKnown.size()));
    this->rulesGet(this->m_rulesKnown[index]);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_from_PktSend_SIZE(0);
}

// ----------------------------------------------------------------------
// GetUnknown: read back a channel that has never been stored
// ----------------------------------------------------------------------

bool TlmChanTester::Chan__GetUnknown__precondition() const {
    return true;
}

void TlmChanTester::Chan__GetUnknown__action() {
    this->clearHistory();
    this->rulesGet(this->rulesPickUnknownId());
    ASSERT_EVENTS_SIZE(0);
    ASSERT_from_PktSend_SIZE(0);
}

// ----------------------------------------------------------------------
// Run: downlink every channel updated since the previous Run
// ----------------------------------------------------------------------

bool TlmChanTester::Chan__Run__precondition() const {
    return true;
}

void TlmChanTester::Chan__Run__action() {
    this->clearHistory();
    this->clearBuffs();
    this->invoke_to_Run(0, STest::Pick::any());
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->component.doDispatch());

    if (!this->m_pktSendConnected) {
        // Without a packet consumer, Run does nothing: values stay readable and pending
        ASSERT_from_PktSend_SIZE(0);
        ASSERT_EVENTS_SIZE(0);
        return;
    }

    // Writes now go to the other store, which starts the cycle with nothing pending
    RulesStore& source = this->m_rulesStores[this->m_rulesActive];
    this->m_rulesActive = static_cast<U8>(1 - this->m_rulesActive);
    for (auto& entry : this->m_rulesStores[this->m_rulesActive].values) {
        entry.second.updated = false;
    }

    // Updated channels are downlinked in order of first write, up to the per-Run cap
    std::vector<FwChanIdType> expectedIds;
    U32 deferred = 0;
    for (const FwChanIdType id : source.order) {
        RulesValue& value = source.values.at(id);
        if (!value.updated) {
            continue;
        }
        if (expectedIds.size() >= TLMCHAN_MAX_ENTRIES_PER_RUN) {
            deferred++;
            continue;
        }
        expectedIds.push_back(id);
        value.updated = false;
    }

    ASSERT_from_PktSend_SIZE(static_cast<U32>(this->m_numBuffs));
    this->rulesCheckPackets(expectedIds, source);

    if ((deferred > 0) && (this->m_rulesCapCount >= RULES_CAP_REACHED_THROTTLE)) {
        // The cap is still counted once the event throttle is reached
        this->m_rulesCapCount++;
        ASSERT_EVENTS_SIZE(0);
    } else if (deferred > 0) {
        this->m_rulesCapCount++;
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_TlmChanEpochProcessingCapReached_SIZE(1);
        ASSERT_EVENTS_TlmChanEpochProcessingCapReached(0, deferred, this->m_rulesCapCount);
    } else {
        ASSERT_EVENTS_SIZE(0);
    }
}

// ----------------------------------------------------------------------
// Ping: the key is echoed
// ----------------------------------------------------------------------

bool TlmChanTester::Chan__Ping__precondition() const {
    return true;
}

void TlmChanTester::Chan__Ping__action() {
    this->clearHistory();
    const U32 key = STest::Pick::any();
    this->invoke_to_pingIn(0, key);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->component.doDispatch());
    ASSERT_from_pingOut_SIZE(1);
    ASSERT_from_pingOut(0, key);
    ASSERT_from_PktSend_SIZE(0);
    ASSERT_EVENTS_SIZE(0);
}

// ----------------------------------------------------------------------
// FillStore: fill the store receiving writes, then overflow it
// ----------------------------------------------------------------------

bool TlmChanTester::Chan__FillStore__precondition() const {
    // Rare: only chosen when the store is already at least half full
    return this->m_rulesStores[this->m_rulesActive].order.size() >= (TLMCHAN_HASH_BUCKETS / 2);
}

void TlmChanTester::Chan__FillStore__action() {
    while (this->m_rulesStores[this->m_rulesActive].order.size() < TLMCHAN_HASH_BUCKETS) {
        this->rulesRecv(this->rulesPickUnknownId());
    }
    // The store is full: one more new channel is dropped with a warning
    const U32 dropsBefore = this->m_rulesDropCount;
    this->rulesRecv(this->rulesPickUnknownId());
    ASSERT_EQ(dropsBefore + 1, this->m_rulesDropCount);
}

}  // namespace Svc
