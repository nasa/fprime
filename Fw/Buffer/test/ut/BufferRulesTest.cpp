// ======================================================================
// \title  BufferRulesTest.cpp
// \brief  Black-box, rules-based tests for Fw::Buffer and Drv::DataBuffer
//
// The buffers are driven only through their public interface. Expected
// values are the ones each rule put in.
// ======================================================================

#include <gtest/gtest.h>
#include <Drv/Ports/DataTypes/DataBuffer.hpp>
#include <Fw/Buffer/Buffer.hpp>
#include <Fw/Types/String.hpp>
#include <algorithm>
#include <cstdio>
#include <sstream>
#include <string>

#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "TestUtils/RuleBasedTesting.hpp"

// The deprecated getBuffCapacity() is still public interface, so it is still tested
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"

namespace {

constexpr FwSizeType STORAGE_SIZE = 64;

class BufferRulesTester {
  public:
    BufferRulesTester() : m_buffer(m_storage, STORAGE_SIZE), m_size(STORAGE_SIZE), m_context(Fw::Buffer::NO_CONTEXT) {}

    // ----------------------------------------------------------------------
    // Rules (group: Buffer)
    // ----------------------------------------------------------------------

    //! Point the buffer at a random part of the storage with a random context
    FW_RBT_DEFINE_RULE(BufferRulesTester, Buffer, Set);

    //! Serialize the buffer and deserialize it into another buffer
    FW_RBT_DEFINE_RULE(BufferRulesTester, Buffer, SerializeRoundTrip);

    //! Serialize the buffer into too little room
    FW_RBT_DEFINE_RULE(BufferRulesTester, Buffer, SerializeNoRoom);

    //! Deserialize the buffer from too few bytes
    FW_RBT_DEFINE_RULE(BufferRulesTester, Buffer, DeserializeTruncated);

    //! Describe the buffer as text
    FW_RBT_DEFINE_RULE(BufferRulesTester, Buffer, ToString);

    //! Copy raw bytes through a Drv::DataBuffer
    FW_RBT_DEFINE_RULE(BufferRulesTester, Buffer, DataBufferCopies);

  public:
    //! Apply the Buffer rules in a random order
    void runRandomScenario(U32 steps) {
        Buffer__Set set;
        Buffer__SerializeRoundTrip serializeRoundTrip;
        Buffer__SerializeNoRoom serializeNoRoom;
        Buffer__DeserializeTruncated deserializeTruncated;
        Buffer__ToString toString;
        Buffer__DataBufferCopies dataBufferCopies;
        STest::Rule<BufferRulesTester>* rules[] = {
            &set, &serializeRoundTrip, &serializeNoRoom, &deserializeTruncated, &toString, &dataBufferCopies};
        STest::RandomScenario<BufferRulesTester> random("Random Buffer rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
        STest::BoundedScenario<BufferRulesTester> bounded("Bounded random Buffer rules", random, steps);
        const U32 applied = bounded.run(*this);
        ASSERT_EQ(steps, applied);
    }

  private:
    //! Check the buffer against what the last Set rule put in
    void check(const Fw::Buffer& buffer) const {
        ASSERT_EQ(this->m_data, buffer.getData());
        ASSERT_EQ(this->m_size, buffer.getSize());
        ASSERT_EQ(this->m_context, buffer.getContext());
    }

  private:
    U8 m_storage[STORAGE_SIZE];  //!< Memory the buffer points into
    Fw::Buffer m_buffer;         //!< Buffer under test
    U8* m_data = m_storage;      //!< Expected data pointer
    FwSizeType m_size;           //!< Expected size
    U32 m_context;               //!< Expected context
};

bool BufferRulesTester::Buffer__Set__precondition() const {
    return true;
}

void BufferRulesTester::Buffer__Set__action() {
    const FwSizeType offset = STest::Pick::lowerUpper(0, STORAGE_SIZE - 1);
    this->m_data = &this->m_storage[offset];
    this->m_size = STest::Pick::lowerUpper(1, static_cast<U32>(STORAGE_SIZE - offset));
    if (STest::Pick::lowerUpper(0, 1) == 1) {
        this->m_context = STest::Pick::any();
        this->m_buffer.set(this->m_data, this->m_size, this->m_context);
    } else {
        // Without a context argument the buffer has no context
        this->m_context = Fw::Buffer::NO_CONTEXT;
        this->m_buffer.set(this->m_data, this->m_size);
    }
    this->check(this->m_buffer);
}

bool BufferRulesTester::Buffer__SerializeRoundTrip__precondition() const {
    return true;
}

void BufferRulesTester::Buffer__SerializeRoundTrip__action() {
    const Fw::Endianness mode = (STest::Pick::lowerUpper(0, 1) == 1) ? Fw::Endianness::BIG : Fw::Endianness::LITTLE;
    U8 bytes[Fw::Buffer::SERIALIZED_SIZE];
    Fw::ExternalSerializeBuffer serialized(bytes, sizeof bytes);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, serialized.serializeFrom(this->m_buffer, mode));
    ASSERT_EQ(static_cast<FwSizeType>(Fw::Buffer::SERIALIZED_SIZE), serialized.getSize());
    Fw::Buffer copy;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, serialized.deserializeTo(copy, mode));
    this->check(copy);
    ASSERT_TRUE(copy == this->m_buffer);
}

bool BufferRulesTester::Buffer__SerializeNoRoom__precondition() const {
    return true;
}

void BufferRulesTester::Buffer__SerializeNoRoom__action() {
    // Any room short of the serialized size fails, whichever field runs out of room
    U8 bytes[Fw::Buffer::SERIALIZED_SIZE];
    const FwSizeType room = STest::Pick::lowerUpper(1, Fw::Buffer::SERIALIZED_SIZE - 1);
    Fw::ExternalSerializeBuffer serialized(bytes, room);
    ASSERT_EQ(Fw::FW_SERIALIZE_NO_ROOM_LEFT, serialized.serializeFrom(this->m_buffer));
    this->check(this->m_buffer);
}

bool BufferRulesTester::Buffer__DeserializeTruncated__precondition() const {
    return true;
}

void BufferRulesTester::Buffer__DeserializeTruncated__action() {
    U8 bytes[Fw::Buffer::SERIALIZED_SIZE];
    Fw::ExternalSerializeBuffer serialized(bytes, sizeof bytes);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, serialized.serializeFrom(this->m_buffer));
    // Any length short of the serialized size fails, whichever field is cut
    const FwSizeType length = STest::Pick::lowerUpper(0, Fw::Buffer::SERIALIZED_SIZE - 1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, serialized.setBuffLen(length));
    Fw::Buffer copy;
    ASSERT_NE(Fw::FW_SERIALIZE_OK, serialized.deserializeTo(copy));
}

bool BufferRulesTester::Buffer__ToString__precondition() const {
    return true;
}

void BufferRulesTester::Buffer__ToString__action() {
    Fw::String text;
    this->m_buffer.toString(text);
    std::ostringstream stream;
    stream << this->m_buffer;
    // Both forms give the same text, which names the data pointer and the context
    ASSERT_EQ(std::string(text.toChar()), stream.str());
    char expected[64];
    (void)snprintf(expected, sizeof expected, "(data = %p, size = ", static_cast<void*>(this->m_data));
    ASSERT_EQ(0U, stream.str().find(expected)) << stream.str();
    ASSERT_NE(std::string::npos, stream.str().find("context = " + std::to_string(this->m_context) + ","))
        << stream.str();
}

bool BufferRulesTester::Buffer__DataBufferCopies__precondition() const {
    return true;
}

void BufferRulesTester::Buffer__DataBufferCopies__action() {
    U8 bytes[Drv::DataBuffer::DATA_BUFFER_SIZE];
    const FwSizeType size = STest::Pick::lowerUpper(0, sizeof bytes);
    for (U8& byte : bytes) {
        byte = static_cast<U8>(STest::Pick::any());
    }
    // A data buffer starts empty with a fixed capacity
    Drv::DataBuffer empty;
    ASSERT_EQ(0U, empty.getSize());
    ASSERT_EQ(static_cast<FwSizeType>(Drv::DataBuffer::DATA_BUFFER_SIZE), empty.getCapacity());
    ASSERT_EQ(static_cast<FwSizeType>(Drv::DataBuffer::DATA_BUFFER_SIZE), empty.getBuffCapacity());

    // Construction, copy construction and assignment all carry the bytes
    Drv::DataBuffer original(bytes, size);
    Drv::DataBuffer copied(original);
    Drv::DataBuffer assigned;
    assigned = original;
    Drv::DataBuffer& self = assigned;
    assigned = self;
    for (const Drv::DataBuffer* buffer : {&original, &copied, &assigned}) {
        ASSERT_EQ(size, buffer->getSize());
        ASSERT_TRUE(std::equal(bytes, bytes + size, buffer->getBuffAddr()));
        // Each buffer owns its storage
        ASSERT_NE(static_cast<const U8*>(bytes), buffer->getBuffAddr());
    }
    ASSERT_NE(original.getBuffAddr(), copied.getBuffAddr());
    ASSERT_NE(original.getBuffAddr(), assigned.getBuffAddr());
}

}  // namespace

TEST(BufferRules, Random) {
    STest::Random::seed();
    BufferRulesTester tester;
    tester.runRandomScenario(20000);
}

TEST(BufferRules, InvalidBufferHasNoSerializers) {
    // A buffer without data gives serializers with no capacity
    Fw::Buffer buffer;
    ASSERT_FALSE(buffer.isValid());
    ASSERT_EQ(0U, buffer.getSerializer().getCapacity());
    ASSERT_EQ(0U, buffer.getDeserializer().getCapacity());
}
