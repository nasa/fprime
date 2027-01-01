// ======================================================================
// \title  FilePacketRulesTest.cpp
// \brief  Black-box, rules-based tests for Fw::FilePacket
//
// Packets are built, written to a buffer and read back only through the
// public interface. Expected values are the ones each rule put in.
// ======================================================================

#include <gtest/gtest.h>
#include <CFDP/Checksum/Checksum.hpp>
#include <Fw/Buffer/Buffer.hpp>
#include <Fw/FilePacket/FilePacket.hpp>
#include <algorithm>
#include <string>
#include <vector>

#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "TestUtils/RuleBasedTesting.hpp"

namespace {

class FilePacketRulesTester {
  public:
    // ----------------------------------------------------------------------
    // Rules (group: Packet)
    // ----------------------------------------------------------------------

    //! Write a start packet and read it back
    FW_RBT_DEFINE_RULE(FilePacketRulesTester, Packet, Start);

    //! Write a data packet and read it back
    FW_RBT_DEFINE_RULE(FilePacketRulesTester, Packet, Data);

    //! Write an end packet and read it back
    FW_RBT_DEFINE_RULE(FilePacketRulesTester, Packet, End);

    //! Write a cancel packet and read it back
    FW_RBT_DEFINE_RULE(FilePacketRulesTester, Packet, Cancel);

    //! Read the last packet written with bytes missing from its end
    FW_RBT_DEFINE_RULE(FilePacketRulesTester, Packet, Truncated);

    //! Read the last packet written with its type replaced by one that is not a packet type
    FW_RBT_DEFINE_RULE(FilePacketRulesTester, Packet, BadType);

    //! Read the last packet written with extra bytes after its end
    FW_RBT_DEFINE_RULE(FilePacketRulesTester, Packet, Extended);

    //! Write the last packet read into a buffer that is too small
    FW_RBT_DEFINE_RULE(FilePacketRulesTester, Packet, WriteNoRoom);

  public:
    //! Apply the Packet rules in a random order
    void runRandomScenario(U32 steps) {
        Packet__Start start;
        Packet__Data data;
        Packet__End end;
        Packet__Cancel cancel;
        Packet__Truncated truncated;
        Packet__BadType badType;
        Packet__Extended extended;
        Packet__WriteNoRoom writeNoRoom;
        STest::Rule<FilePacketRulesTester>* rules[] = {&start,     &data,    &end,      &cancel,
                                                       &truncated, &badType, &extended, &writeNoRoom};
        STest::RandomScenario<FilePacketRulesTester> random("Random Packet rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
        STest::BoundedScenario<FilePacketRulesTester> bounded("Bounded random Packet rules", random, steps);
        const U32 applied = bounded.run(*this);
        ASSERT_EQ(steps, applied);
    }

  private:
    //! Write a packet into the byte store and read it back into m_read
    void writeAndRead(const Fw::FilePacket& packet, Fw::FilePacket::Type type, U32 sequenceIndex) {
        this->m_bytes.assign(packet.bufferSize(), 0);
        Fw::Buffer buffer(this->m_bytes.data(), this->m_bytes.size());
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, packet.toBuffer(buffer));
        // The packet starts with its type
        ASSERT_EQ(static_cast<U8>(type), this->m_bytes[0]);
        this->m_read = Fw::FilePacket();
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, this->m_read.fromBuffer(buffer));
        ASSERT_EQ(type, this->m_read.asHeader().getType());
        ASSERT_EQ(sequenceIndex, this->m_read.asHeader().getSequenceIndex());
        ASSERT_EQ(this->m_bytes.size(), this->m_read.bufferSize());
    }

    //! A random path
    static std::string pickPath() {
        std::string path(STest::Pick::lowerUpper(0, 100), 'a');
        for (char& character : path) {
            character = static_cast<char>(STest::Pick::lowerUpper('a', 'z'));
        }
        return path;
    }

  private:
    std::vector<U8> m_bytes;  //!< The last packet written
    Fw::FilePacket m_read;    //!< The last packet read
};

bool FilePacketRulesTester::Packet__Start__precondition() const {
    return true;
}

void FilePacketRulesTester::Packet__Start__action() {
    const U32 fileSize = STest::Pick::any();
    const std::string source = pickPath();
    const std::string destination = pickPath();
    Fw::FilePacket::StartPacket start;
    start.initialize(fileSize, source.c_str(), destination.c_str());
    Fw::FilePacket packet;
    packet.fromStartPacket(start);
    // A start packet always has sequence index 0
    this->writeAndRead(packet, Fw::FilePacket::T_START, 0);
    const Fw::FilePacket::StartPacket& read = this->m_read.asStartPacket();
    ASSERT_EQ(fileSize, read.getFileSize());
    // Paths are not null terminated in the packet
    ASSERT_EQ(source, std::string(read.getSourcePath().getValue(), read.getSourcePath().getLength()));
    ASSERT_EQ(destination, std::string(read.getDestinationPath().getValue(), read.getDestinationPath().getLength()));
    ASSERT_EQ(this->m_bytes.size(), read.bufferSize());
}

bool FilePacketRulesTester::Packet__Data__precondition() const {
    return true;
}

void FilePacketRulesTester::Packet__Data__action() {
    const U32 sequenceIndex = STest::Pick::any();
    const U32 byteOffset = STest::Pick::any();
    std::vector<U8> bytes(STest::Pick::lowerUpper(1, 300));
    for (U8& byte : bytes) {
        byte = static_cast<U8>(STest::Pick::any());
    }
    Fw::FilePacket::DataPacket data;
    data.initialize(sequenceIndex, byteOffset, static_cast<U16>(bytes.size()), bytes.data());
    Fw::FilePacket packet;
    packet.fromDataPacket(data);
    this->writeAndRead(packet, Fw::FilePacket::T_DATA, sequenceIndex);
    const Fw::FilePacket::DataPacket& read = this->m_read.asDataPacket();
    ASSERT_EQ(byteOffset, read.getByteOffset());
    ASSERT_EQ(bytes.size(), read.getDataSize());
    ASSERT_TRUE(std::equal(bytes.begin(), bytes.end(), read.getData()));
    ASSERT_EQ(Fw::FilePacket::DataPacket::HEADERSIZE + bytes.size(), this->m_bytes.size());
}

bool FilePacketRulesTester::Packet__End__precondition() const {
    return true;
}

void FilePacketRulesTester::Packet__End__action() {
    const U32 sequenceIndex = STest::Pick::any();
    const CFDP::Checksum checksum(STest::Pick::any());
    Fw::FilePacket::EndPacket end;
    end.initialize(sequenceIndex, checksum);
    Fw::FilePacket packet;
    packet.fromEndPacket(end);
    this->writeAndRead(packet, Fw::FilePacket::T_END, sequenceIndex);
    CFDP::Checksum read;
    this->m_read.asEndPacket().getChecksum(read);
    ASSERT_EQ(checksum.getValue(), read.getValue());
}

bool FilePacketRulesTester::Packet__Cancel__precondition() const {
    return true;
}

void FilePacketRulesTester::Packet__Cancel__action() {
    const U32 sequenceIndex = STest::Pick::any();
    Fw::FilePacket::CancelPacket cancel;
    cancel.initialize(sequenceIndex);
    Fw::FilePacket packet;
    packet.fromCancelPacket(cancel);
    this->writeAndRead(packet, Fw::FilePacket::T_CANCEL, sequenceIndex);
    ASSERT_EQ(sequenceIndex, this->m_read.asCancelPacket().asHeader().getSequenceIndex());
    ASSERT_EQ(static_cast<std::size_t>(Fw::FilePacket::Header::HEADERSIZE), this->m_bytes.size());
}

bool FilePacketRulesTester::Packet__Truncated__precondition() const {
    return !this->m_bytes.empty();
}

void FilePacketRulesTester::Packet__Truncated__action() {
    // Every packet type states or fixes its own length, so any shorter buffer is rejected
    const FwSizeType size = STest::Pick::lowerUpper(1, static_cast<U32>(this->m_bytes.size()) - 1);
    const Fw::Buffer buffer(this->m_bytes.data(), size);
    Fw::FilePacket packet;
    ASSERT_NE(Fw::FW_SERIALIZE_OK, packet.fromBuffer(buffer));
}

bool FilePacketRulesTester::Packet__BadType__precondition() const {
    return !this->m_bytes.empty();
}

void FilePacketRulesTester::Packet__BadType__action() {
    std::vector<U8> bytes = this->m_bytes;
    const Fw::Buffer buffer(bytes.data(), bytes.size());
    Fw::FilePacket packet;
    if (STest::Pick::lowerUpper(0, 1) == 1) {
        // The "no packet" type cannot be read from a buffer
        bytes[0] = static_cast<U8>(Fw::FilePacket::T_NONE);
        ASSERT_EQ(Fw::FW_DESERIALIZE_TYPE_MISMATCH, packet.fromBuffer(buffer));
    } else {
        // Neither can a type that is not defined
        bytes[0] = static_cast<U8>(STest::Pick::lowerUpper(Fw::FilePacket::T_CANCEL + 1, Fw::FilePacket::T_NONE - 1));
        ASSERT_EQ(Fw::FW_DESERIALIZE_INVALID_DATA, packet.fromBuffer(buffer));
    }
}

bool FilePacketRulesTester::Packet__Extended__precondition() const {
    return !this->m_bytes.empty();
}

void FilePacketRulesTester::Packet__Extended__action() {
    // A packet must fill its buffer exactly
    std::vector<U8> bytes = this->m_bytes;
    bytes.resize(bytes.size() + STest::Pick::lowerUpper(1, 10), 0);
    const Fw::Buffer buffer(bytes.data(), bytes.size());
    Fw::FilePacket packet;
    ASSERT_EQ(Fw::FW_DESERIALIZE_SIZE_MISMATCH, packet.fromBuffer(buffer));
}

bool FilePacketRulesTester::Packet__WriteNoRoom__precondition() const {
    return !this->m_bytes.empty();
}

void FilePacketRulesTester::Packet__WriteNoRoom__action() {
    // Any buffer shorter than the packet is refused, whichever field runs out of room
    std::vector<U8> bytes(this->m_bytes.size(), 0);
    Fw::Buffer buffer(bytes.data(), STest::Pick::lowerUpper(1, static_cast<U32>(bytes.size()) - 1));
    ASSERT_EQ(Fw::FW_SERIALIZE_NO_ROOM_LEFT, this->m_read.toBuffer(buffer));
}

}  // namespace

TEST(FilePacketRules, Random) {
    STest::Random::seed();
    FilePacketRulesTester tester;
    tester.runRandomScenario(20000);
}

TEST(FilePacketRules, NoPacket) {
    // A file packet that was never given a packet has no type and no size
    const Fw::FilePacket packet;
    ASSERT_EQ(Fw::FilePacket::T_NONE, packet.asHeader().getType());
    ASSERT_EQ(0U, packet.bufferSize());
}
