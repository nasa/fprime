// ======================================================================
// \title  TlmPacketRulesTest.cpp
// \brief  Black-box, rules-based tests for Fw::TlmPacket
//
// The packet is driven only through its public interface. Expected
// contents are kept in a shadow list of entries.
// ======================================================================

#include <gtest/gtest.h>
#include <Fw/Com/ComBuffer.hpp>
#include <Fw/Com/ComPacket.hpp>
#include <Fw/Time/Time.hpp>
#include <Fw/Tlm/TlmBuffer.hpp>
#include <Fw/Tlm/TlmPacket.hpp>
#include <algorithm>
#include <vector>

#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "TestUtils/RuleBasedTesting.hpp"

namespace {

//! Bytes of an entry apart from its value
constexpr FwSizeType ENTRY_OVERHEAD = sizeof(FwChanIdType) + Fw::Time::SERIALIZED_SIZE;

//! One channel value in the packet
struct Entry {
    FwChanIdType id;
    Fw::Time time;
    std::vector<U8> value;
};

class TlmPacketRulesTester {
  public:
    TlmPacketRulesTester() { this->reset(); }

    // ----------------------------------------------------------------------
    // Rules (group: Packet)
    // ----------------------------------------------------------------------

    //! Start a new packet
    FW_RBT_DEFINE_RULE(TlmPacketRulesTester, Packet, Reset);

    //! Add a value that fits
    FW_RBT_DEFINE_RULE(TlmPacketRulesTester, Packet, AddValue);

    //! Add a value that does not fit: the packet is unchanged
    FW_RBT_DEFINE_RULE(TlmPacketRulesTester, Packet, AddValueNoRoom);

    //! Extract every value from a copy of the packet, then one too many
    FW_RBT_DEFINE_RULE(TlmPacketRulesTester, Packet, ExtractAll);

    //! Extract from a packet cut off inside its last entry
    FW_RBT_DEFINE_RULE(TlmPacketRulesTester, Packet, ExtractTruncated);

    //! Serialize the packet and deserialize it into another packet
    FW_RBT_DEFINE_RULE(TlmPacketRulesTester, Packet, SerializeRoundTrip);

    //! Serialize into too little room and deserialize from bad input
    FW_RBT_DEFINE_RULE(TlmPacketRulesTester, Packet, SerializeErrors);

    //! Read a buffer that is not a telemetry packet
    FW_RBT_DEFINE_RULE(TlmPacketRulesTester, Packet, NotTelemetry);

  public:
    //! Apply the Packet rules in a random order
    void runRandomScenario(U32 steps) {
        Packet__Reset reset;
        Packet__AddValue addValue;
        Packet__AddValueNoRoom addValueNoRoom;
        Packet__ExtractAll extractAll;
        Packet__ExtractTruncated extractTruncated;
        Packet__SerializeRoundTrip serializeRoundTrip;
        Packet__SerializeErrors serializeErrors;
        Packet__NotTelemetry notTelemetry;
        STest::Rule<TlmPacketRulesTester>* rules[] = {
            &reset,      &addValue,         &addValue,           &addValue,        &addValueNoRoom,
            &extractAll, &extractTruncated, &serializeRoundTrip, &serializeErrors, &notTelemetry};
        STest::RandomScenario<TlmPacketRulesTester> random("Random Packet rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
        STest::BoundedScenario<TlmPacketRulesTester> bounded("Bounded random Packet rules", random, steps);
        const U32 applied = bounded.run(*this);
        ASSERT_EQ(steps, applied);
    }

  private:
    //! Start a new packet and clear the model
    void reset() {
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, this->m_packet.resetPktSer());
        this->m_entries.clear();
        // A new packet holds only the packet descriptor
        ASSERT_EQ(sizeof(FwPacketDescriptorType), this->m_packet.getBuffer().getSize());
        ASSERT_EQ(0U, this->m_packet.getNumEntries());
    }

    //! Room left in the packet
    FwSizeType room() { return this->m_packet.getBuffer().getCapacity() - this->m_packet.getBuffer().getSize(); }

    //! Extract every expected entry from a packet, in order
    void extractAll(Fw::TlmPacket& packet) const {
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, packet.resetPktDeser());
        for (const Entry& entry : this->m_entries) {
            FwChanIdType id = 0;
            Fw::Time time;
            Fw::TlmBuffer value;
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, packet.extractValue(id, time, value, entry.value.size()));
            ASSERT_EQ(entry.id, id);
            ASSERT_EQ(entry.time, time);
            ASSERT_EQ(entry.value.size(), value.getSize());
            ASSERT_TRUE(std::equal(entry.value.begin(), entry.value.end(), value.getBuffAddr()));
        }
    }

  private:
    Fw::TlmPacket m_packet;        //!< Packet under test
    std::vector<Entry> m_entries;  //!< Entries the packet is expected to hold
};

bool TlmPacketRulesTester::Packet__Reset__precondition() const {
    return true;
}

void TlmPacketRulesTester::Packet__Reset__action() {
    this->reset();
}

bool TlmPacketRulesTester::Packet__AddValue__precondition() const {
    return true;
}

void TlmPacketRulesTester::Packet__AddValue__action() {
    const FwSizeType room = this->room();
    if (room < ENTRY_OVERHEAD) {
        // Full: start a new packet instead
        this->reset();
        return;
    }
    // Any size up to exactly the room left fits
    const FwSizeType limit = FW_MIN(room - ENTRY_OVERHEAD, 40);
    Entry entry;
    entry.id = static_cast<FwChanIdType>(STest::Pick::any());
    entry.time = Fw::Time(STest::Pick::any(), STest::Pick::lowerUpper(0, 999999));
    entry.value.resize((STest::Pick::lowerUpper(0, 3) == 0) ? limit
                                                            : STest::Pick::lowerUpper(0, static_cast<U32>(limit)));
    Fw::TlmBuffer value;
    for (U8& byte : entry.value) {
        byte = static_cast<U8>(STest::Pick::any());
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, value.serializeFrom(byte));
    }
    const FwSizeType before = this->m_packet.getBuffer().getSize();
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, this->m_packet.addValue(entry.id, entry.time, value));
    this->m_entries.push_back(entry);
    ASSERT_EQ(before + ENTRY_OVERHEAD + entry.value.size(), this->m_packet.getBuffer().getSize());
    ASSERT_EQ(this->m_entries.size(), this->m_packet.getNumEntries());
}

bool TlmPacketRulesTester::Packet__AddValueNoRoom__precondition() const {
    return true;
}

void TlmPacketRulesTester::Packet__AddValueNoRoom__action() {
    const FwSizeType room = this->room();
    // The smallest value that does not fit, or anything larger
    const FwSizeType smallest = (room >= ENTRY_OVERHEAD) ? (room - ENTRY_OVERHEAD + 1) : 0;
    Fw::TlmBuffer value;
    if (smallest > value.getCapacity()) {
        // No value is too large for this packet yet
        return;
    }
    const FwSizeType size = STest::Pick::lowerUpper(static_cast<U32>(smallest), static_cast<U32>(value.getCapacity()));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, value.setBuffLen(size));
    Fw::Time time;
    const FwSizeType before = this->m_packet.getBuffer().getSize();
    ASSERT_EQ(Fw::FW_SERIALIZE_NO_ROOM_LEFT, this->m_packet.addValue(1, time, value));
    ASSERT_EQ(before, this->m_packet.getBuffer().getSize());
    ASSERT_EQ(this->m_entries.size(), this->m_packet.getNumEntries());
}

bool TlmPacketRulesTester::Packet__ExtractAll__precondition() const {
    return true;
}

void TlmPacketRulesTester::Packet__ExtractAll__action() {
    // A packet received as a com buffer gives back the values that were added
    Fw::TlmPacket received;
    received.setBuffer(this->m_packet.getBuffer());
    this->extractAll(received);
    // There is nothing after the last value
    FwChanIdType id = 0;
    Fw::Time time;
    Fw::TlmBuffer value;
    ASSERT_NE(Fw::FW_SERIALIZE_OK, received.extractValue(id, time, value, 0));
}

bool TlmPacketRulesTester::Packet__ExtractTruncated__precondition() const {
    return !this->m_entries.empty();
}

void TlmPacketRulesTester::Packet__ExtractTruncated__action() {
    // Cut the packet anywhere inside its last entry: in the id, the time or the value
    const Entry last = this->m_entries.back();
    const FwSizeType entrySize = ENTRY_OVERHEAD + last.value.size();
    const FwSizeType cut = STest::Pick::lowerUpper(1, static_cast<U32>(entrySize));
    Fw::ComBuffer buffer = this->m_packet.getBuffer();
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.setBuffLen(buffer.getSize() - cut));
    Fw::TlmPacket received;
    received.setBuffer(buffer);
    this->m_entries.pop_back();
    this->extractAll(received);
    this->m_entries.push_back(last);
    FwChanIdType id = 0;
    Fw::Time time;
    Fw::TlmBuffer value;
    ASSERT_NE(Fw::FW_SERIALIZE_OK, received.extractValue(id, time, value, last.value.size()));
}

bool TlmPacketRulesTester::Packet__SerializeRoundTrip__precondition() const {
    return true;
}

void TlmPacketRulesTester::Packet__SerializeRoundTrip__action() {
    const Fw::Endianness mode = (STest::Pick::lowerUpper(0, 1) == 1) ? Fw::Endianness::BIG : Fw::Endianness::LITTLE;
    U8 bytes[FW_COM_BUFFER_MAX_SIZE + sizeof(FwSizeType)];
    Fw::ExternalSerializeBuffer serialized(bytes, sizeof bytes);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, serialized.serializeFrom(this->m_packet, mode));
    Fw::TlmPacket copy;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, serialized.deserializeTo(copy, mode));
    ASSERT_EQ(this->m_entries.size(), copy.getNumEntries());
    ASSERT_TRUE(copy.getBuffer() == this->m_packet.getBuffer());
    this->extractAll(copy);
}

bool TlmPacketRulesTester::Packet__SerializeErrors__precondition() const {
    return true;
}

void TlmPacketRulesTester::Packet__SerializeErrors__action() {
    U8 bytes[2 * FW_COM_BUFFER_MAX_SIZE];
    Fw::ExternalSerializeBuffer full(bytes, sizeof bytes);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, full.serializeFrom(this->m_packet));
    const FwSizeType size = full.getSize();
    Fw::TlmPacket copy;
    switch (STest::Pick::lowerUpper(0, 2)) {
        case 0: {
            // Any room short of the serialized size fails
            Fw::ExternalSerializeBuffer small(bytes, STest::Pick::lowerUpper(1, static_cast<U32>(size) - 1));
            ASSERT_EQ(Fw::FW_SERIALIZE_NO_ROOM_LEFT, small.serializeFrom(this->m_packet));
            break;
        }
        case 1: {
            // Input too short to hold the entry count fails
            const FwSizeType count = size - this->m_packet.getBuffer().getSize();
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, full.setBuffLen(STest::Pick::lowerUpper(0, static_cast<U32>(count) - 1)));
            ASSERT_NE(Fw::FW_SERIALIZE_OK, full.deserializeTo(copy));
            break;
        }
        default: {
            // Input with more entry bytes than a packet can hold fails
            const FwSizeType count = size - this->m_packet.getBuffer().getSize();
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, full.setBuffLen(count + this->m_packet.getBuffer().getCapacity() +
                                                           STest::Pick::lowerUpper(1, 100)));
            ASSERT_EQ(Fw::FW_DESERIALIZE_SIZE_MISMATCH, full.deserializeTo(copy));
            break;
        }
    }
}

bool TlmPacketRulesTester::Packet__NotTelemetry__precondition() const {
    return true;
}

void TlmPacketRulesTester::Packet__NotTelemetry__action() {
    Fw::ComBuffer buffer;
    Fw::TlmPacket received;
    if (STest::Pick::lowerUpper(0, 1) == 1) {
        // A buffer with another packet descriptor is a type mismatch.
        // Only defined packet types are used: the packet converts the descriptor
        // to the packet type enumeration before it checks it.
        const Fw::ComPacketType others[] = {
            Fw::ComPacketType::FW_PACKET_COMMAND, Fw::ComPacketType::FW_PACKET_LOG,
            Fw::ComPacketType::FW_PACKET_FILE,    Fw::ComPacketType::FW_PACKET_PACKETIZED_TLM,
            Fw::ComPacketType::FW_PACKET_DP,      Fw::ComPacketType::FW_PACKET_IDLE,
            Fw::ComPacketType::FW_PACKET_PARAM,   Fw::ComPacketType::FW_PACKET_HAND,
            Fw::ComPacketType::FW_PACKET_UNKNOWN};
        const FwPacketDescriptorType descriptor =
            static_cast<FwPacketDescriptorType>(others[STest::Pick::lowerUpper(0, FW_NUM_ARRAY_ELEMENTS(others) - 1)]);
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(descriptor));
        received.setBuffer(buffer);
        ASSERT_EQ(Fw::FW_DESERIALIZE_TYPE_MISMATCH, received.resetPktDeser());
    } else {
        // A buffer too short to hold a descriptor cannot be read
        ASSERT_EQ(Fw::FW_SERIALIZE_OK,
                  buffer.setBuffLen(STest::Pick::lowerUpper(0, sizeof(FwPacketDescriptorType) - 1)));
        received.setBuffer(buffer);
        ASSERT_NE(Fw::FW_SERIALIZE_OK, received.resetPktDeser());
    }
}

}  // namespace

TEST(TlmPacketRules, Random) {
    STest::Random::seed();
    TlmPacketRulesTester tester;
    tester.runRandomScenario(20000);
}
