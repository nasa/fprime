// ======================================================================
// \title  SerialBufferRulesTest.cpp
// \brief  Black-box, rules-based tests for the linear serialization buffer
//
// An Fw::ExternalSerializeBuffer is driven only through its public
// interface and compared against a shadow model: the ordered list of
// items that were serialized and the index of the next item to read.
// The test never reads the private members of the buffer.
// ======================================================================

#include <gtest/gtest.h>
#include <Fw/Types/Serializable.hpp>
#include <Fw/Types/String.hpp>
#include <algorithm>
#include <cstring>
#include <limits>
#include <sstream>
#include <vector>

#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "TestUtils/RuleBasedTesting.hpp"

// The deprecated serialize()/deserialize() names are still public interface, so they are still tested
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"

namespace {

using Size = Fw::Serializable::SizeType;

//! Capacity of the buffer under test
constexpr Size CAPACITY = 96;

//! Largest byte block serialized by the rules
constexpr Size MAX_BLOCK = 12;

//! Bytes used by a length prefix
constexpr Size LENGTH_SIZE = sizeof(FwSizeStoreType);

// Every primitive type the buffer stores: X(name, C++ type)
#define SERIAL_PRIMITIVES(X) \
    X(U8, U8)                \
    X(I8, I8)                \
    X(U16, U16)              \
    X(I16, I16)              \
    X(U32, U32)              \
    X(I32, I32)              \
    X(U64, U64)              \
    X(I64, I64)              \
    X(F32, F32)              \
    X(F64, F64)              \
    X(BOOL, bool)

enum class Kind {
#define X(NAME, TYPE) NAME,
    SERIAL_PRIMITIVES(X)
#undef X
        PRIMITIVE_COUNT,
    POINTER = PRIMITIVE_COUNT,  //!< Pointer value
    BLOCK,                      //!< Byte block with a length prefix
    RAW_BLOCK,                  //!< Byte block without a length prefix
    BUFFER,                     //!< Another serial buffer (always has a length prefix)
    SIZE,                       //!< Size value
    SKIP                        //!< Skipped bytes
};

//! One serialized item expected in the buffer
struct Item {
    Kind kind;
    Fw::Endianness mode;
    U64 bits;               //!< Value of a primitive, pointer or size item
    std::vector<U8> block;  //!< Contents of a block or buffer item, or the bytes skipped
    Size size;              //!< Bytes the item occupies
};

template <typename T>
U64 bitsOf(const T& value) {
    U64 bits = 0;
    (void)memcpy(&bits, &value, sizeof value);
    return bits;
}

void pick(bool& value) {
    value = (STest::Pick::lowerUpper(0, 1) == 1);
}
void pick(F32& value) {
    value = static_cast<F32>(STest::Pick::any()) / 7.0f;
}
void pick(F64& value) {
    value = static_cast<F64>(STest::Pick::any()) / 7.0;
}
template <typename T>
void pick(T& value) {
    value = static_cast<T>((static_cast<U64>(STest::Pick::any()) << 32) | STest::Pick::any());
}

Fw::Endianness pickMode() {
    return (STest::Pick::lowerUpper(0, 1) == 1) ? Fw::Endianness::BIG : Fw::Endianness::LITTLE;
}

bool pickBool() {
    return STest::Pick::lowerUpper(0, 1) == 1;
}

std::vector<U8> pickBlock(Size maxSize) {
    std::vector<U8> block(STest::Pick::lowerUpper(0, static_cast<U32>(maxSize)));
    for (U8& byte : block) {
        byte = static_cast<U8>(STest::Pick::any());
    }
    return block;
}

//! A serializable that keeps the default string representation
class PlainSerializable : public Fw::Serializable {
  public:
    Fw::SerializeStatus serializeTo(Fw::SerialBufferBase& buffer, Fw::Endianness mode) const override {
        return buffer.serializeFrom(this->m_value, mode);
    }
    Fw::SerializeStatus deserializeFrom(Fw::SerialBufferBase& buffer, Fw::Endianness mode) override {
        return buffer.deserializeTo(this->m_value, mode);
    }
    U32 m_value = 0;
};

class SerialBufferRulesTester {
  public:
    SerialBufferRulesTester() : m_buffer(m_bytes, CAPACITY), m_next(0) {}

    // ----------------------------------------------------------------------
    // Rules (group: Buffer)
    // ----------------------------------------------------------------------

    //! Serialize a primitive value
    FW_RBT_DEFINE_RULE(SerialBufferRulesTester, Buffer, SerializePrimitive);

    //! Serialize a pointer value
    FW_RBT_DEFINE_RULE(SerialBufferRulesTester, Buffer, SerializePointer);

    //! Serialize a byte block, with or without a length prefix
    FW_RBT_DEFINE_RULE(SerialBufferRulesTester, Buffer, SerializeBlock);

    //! Serialize another serial buffer
    FW_RBT_DEFINE_RULE(SerialBufferRulesTester, Buffer, SerializeBuffer);

    //! Serialize a size value
    FW_RBT_DEFINE_RULE(SerialBufferRulesTester, Buffer, SerializeSize);

    //! Skip bytes while serializing
    FW_RBT_DEFINE_RULE(SerialBufferRulesTester, Buffer, SerializeSkip);

    //! Deserialize the next item
    FW_RBT_DEFINE_RULE(SerialBufferRulesTester, Buffer, DeserializeNext);

    //! Deserialize when nothing is left
    FW_RBT_DEFINE_RULE(SerialBufferRulesTester, Buffer, DeserializeEmpty);

    //! Deserialize something larger than what is left
    FW_RBT_DEFINE_RULE(SerialBufferRulesTester, Buffer, DeserializeTooMuch);

    //! Deserialize a block or buffer into a destination that is too small
    FW_RBT_DEFINE_RULE(SerialBufferRulesTester, Buffer, DeserializeIntoTooSmall);

    //! Copy the bytes left to deserialize into another buffer
    FW_RBT_DEFINE_RULE(SerialBufferRulesTester, Buffer, CopyRaw);

    //! Copy the whole buffer and compare the copy
    FW_RBT_DEFINE_RULE(SerialBufferRulesTester, Buffer, CopyAndCompare);

    //! Start reading again from the first item
    FW_RBT_DEFINE_RULE(SerialBufferRulesTester, Buffer, ResetDeser);

    //! Empty the buffer
    FW_RBT_DEFINE_RULE(SerialBufferRulesTester, Buffer, ResetSer);

  public:
    //! Apply the Buffer rules in a random order
    void runRandomScenario(U32 steps) {
        Buffer__SerializePrimitive serializePrimitive;
        Buffer__SerializePointer serializePointer;
        Buffer__SerializeBlock serializeBlock;
        Buffer__SerializeBuffer serializeBuffer;
        Buffer__SerializeSize serializeSize;
        Buffer__SerializeSkip serializeSkip;
        Buffer__DeserializeNext deserializeNext;
        Buffer__DeserializeEmpty deserializeEmpty;
        Buffer__DeserializeTooMuch deserializeTooMuch;
        Buffer__DeserializeIntoTooSmall deserializeIntoTooSmall;
        Buffer__CopyRaw copyRaw;
        Buffer__CopyAndCompare copyAndCompare;
        Buffer__ResetDeser resetDeser;
        Buffer__ResetSer resetSer;
        // DeserializeNext appears three times so that reads keep up with writes
        STest::Rule<SerialBufferRulesTester>* rules[] = {&serializePrimitive,
                                                         &serializePointer,
                                                         &serializeBlock,
                                                         &serializeBuffer,
                                                         &serializeSize,
                                                         &serializeSkip,
                                                         &deserializeNext,
                                                         &deserializeNext,
                                                         &deserializeNext,
                                                         &deserializeEmpty,
                                                         &deserializeTooMuch,
                                                         &deserializeIntoTooSmall,
                                                         &copyRaw,
                                                         &copyAndCompare,
                                                         &resetDeser,
                                                         &resetSer};
        STest::RandomScenario<SerialBufferRulesTester> random("Random Buffer rules", rules,
                                                              FW_NUM_ARRAY_ELEMENTS(rules));
        STest::BoundedScenario<SerialBufferRulesTester> bounded("Bounded random Buffer rules", random, steps);
        const U32 applied = bounded.run(*this);
        ASSERT_EQ(steps, applied);
    }

  private:
    //! Bytes the model expects in the buffer
    Size modelSize() const {
        Size size = 0;
        for (const Item& item : this->m_items) {
            size += item.size;
        }
        return size;
    }

    //! Bytes the model expects to be left to deserialize
    Size modelLeft() const {
        Size size = 0;
        for (std::size_t index = this->m_next; index < this->m_items.size(); index++) {
            size += this->m_items[index].size;
        }
        return size;
    }

    //! Check the sizes the buffer reports against the model
    void checkSizes() {
        ASSERT_EQ(CAPACITY, this->m_buffer.getCapacity());
        ASSERT_EQ(this->modelSize(), this->m_buffer.getSize());
        ASSERT_EQ(this->modelSize(), this->m_buffer.getBuffLength());
        ASSERT_EQ(CAPACITY - this->modelSize(), this->m_buffer.getSerializeSizeLeft());
        ASSERT_EQ(this->modelLeft(), this->m_buffer.getDeserializeSizeLeft());
        ASSERT_EQ(this->modelLeft(), this->m_buffer.getBuffLeft());
        ASSERT_EQ(&this->m_bytes[this->modelSize()], this->m_buffer.getBuffAddrSer());
        ASSERT_EQ(&this->m_bytes[this->modelSize() - this->modelLeft()], this->m_buffer.getBuffAddrLeft());
    }

    //! Record the outcome of a serialization that needs `size` bytes
    void recordSerialize(Fw::SerializeStatus status, Size sizeBefore, const Item& item) {
        if (item.size <= CAPACITY - sizeBefore) {
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, status);
            this->m_items.push_back(item);
            // Reading restarts from the first item after a write
            this->m_buffer.resetDeser();
            this->m_next = 0;
        } else {
            // Without room nothing is written
            ASSERT_EQ(Fw::FW_SERIALIZE_NO_ROOM_LEFT, status);
        }
        this->checkSizes();
    }

    //! After a failed read the read position is unspecified: restart from the first item
    void restartReading() {
        this->m_buffer.resetDeser();
        this->m_next = 0;
        this->checkSizes();
    }

    template <typename T>
    void serializePrimitive(Kind kind) {
        T value = {};
        pick(value);
        const Size before = this->m_buffer.getSize();
        const bool legacy = pickBool();
        const Fw::Endianness mode = legacy ? Fw::Endianness::BIG : pickMode();
        const Fw::SerializeStatus status =
            legacy ? this->m_buffer.serialize(value) : this->m_buffer.serializeFrom(value, mode);
        this->recordSerialize(status, before, {kind, mode, bitsOf(value), {}, sizeof(T)});
    }

    template <typename T>
    void deserializePrimitive(const Item& item) {
        T value = {};
        const bool legacy = (item.mode == Fw::Endianness::BIG) && pickBool();
        const Fw::SerializeStatus status =
            legacy ? this->m_buffer.deserialize(value) : this->m_buffer.deserializeTo(value, item.mode);
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, status);
        ASSERT_EQ(item.bits, bitsOf(value));
    }

  private:
    U8 m_bytes[CAPACITY + 1];              //!< Storage (one spare byte so the end address is valid)
    Fw::ExternalSerializeBuffer m_buffer;  //!< Buffer under test
    std::vector<Item> m_items;             //!< Items expected in the buffer
    std::size_t m_next;                    //!< Index of the next item to deserialize
};

// ----------------------------------------------------------------------
// Serialization rules
// ----------------------------------------------------------------------

bool SerialBufferRulesTester::Buffer__SerializePrimitive__precondition() const {
    return true;
}

void SerialBufferRulesTester::Buffer__SerializePrimitive__action() {
    const Kind kind = static_cast<Kind>(STest::Pick::lowerUpper(0, static_cast<U32>(Kind::PRIMITIVE_COUNT) - 1));
    switch (kind) {
#define X(NAME, TYPE)                         \
    case Kind::NAME:                          \
        this->serializePrimitive<TYPE>(kind); \
        break;
        SERIAL_PRIMITIVES(X)
#undef X
        default:
            FAIL() << "unexpected kind";
    }
}

bool SerialBufferRulesTester::Buffer__SerializePointer__precondition() const {
    return true;
}

void SerialBufferRulesTester::Buffer__SerializePointer__action() {
    const void* const value = &this->m_bytes[STest::Pick::lowerUpper(0, CAPACITY)];
    const Size before = this->m_buffer.getSize();
    const bool legacy = pickBool();
    const Fw::Endianness mode = legacy ? Fw::Endianness::BIG : pickMode();
    const Fw::SerializeStatus status =
        legacy ? this->m_buffer.serialize(value) : this->m_buffer.serializeFrom(value, mode);
    this->recordSerialize(status, before, {Kind::POINTER, mode, bitsOf(value), {}, sizeof(PlatformPointerCastType)});
}

bool SerialBufferRulesTester::Buffer__SerializeBlock__precondition() const {
    return true;
}

void SerialBufferRulesTester::Buffer__SerializeBlock__action() {
    const std::vector<U8> block = pickBlock(MAX_BLOCK);
    U8 source[MAX_BLOCK + 1] = {};
    if (!block.empty()) {
        (void)memcpy(source, block.data(), block.size());
    }
    const Size before = this->m_buffer.getSize();
    const Size room = CAPACITY - before;
    // A block with a length prefix is not tried when the prefix fits and the bytes do not
    const bool prefixOnlyFits = (room >= LENGTH_SIZE) && (room < static_cast<Size>(block.size()) + LENGTH_SIZE);
    const bool withLength = pickBool() && (not prefixOnlyFits);
    const Fw::Serialization::t lengthMode =
        withLength ? Fw::Serialization::INCLUDE_LENGTH : Fw::Serialization::OMIT_LENGTH;
    Fw::Endianness mode = Fw::Endianness::BIG;
    Fw::SerializeStatus status = Fw::FW_SERIALIZE_OK;
    // Every public spelling of "serialize these bytes"
    switch (STest::Pick::lowerUpper(0, 4)) {
        case 0:
            mode = pickMode();
            status = this->m_buffer.serializeFrom(source, block.size(), lengthMode, mode);
            break;
        case 1:
            status = this->m_buffer.serialize(source, block.size(), lengthMode);
            break;
        case 2:
            status = this->m_buffer.serialize(source, block.size(), !withLength);
            break;
        case 3:
            if (withLength) {
                mode = pickMode();
                status = this->m_buffer.serializeFrom(source, block.size(), mode);
            } else {
                status = this->m_buffer.serializeFrom(source, block.size(), lengthMode);
            }
            break;
        default:
            if (withLength) {
                status = this->m_buffer.serialize(source, block.size());
            } else {
                status = this->m_buffer.serialize(source, block.size(), lengthMode);
            }
            break;
    }
    const Size size = static_cast<Size>(block.size()) + (withLength ? LENGTH_SIZE : 0);
    this->recordSerialize(status, before, {withLength ? Kind::BLOCK : Kind::RAW_BLOCK, mode, 0, block, size});
}

bool SerialBufferRulesTester::Buffer__SerializeBuffer__precondition() const {
    return true;
}

void SerialBufferRulesTester::Buffer__SerializeBuffer__action() {
    const std::vector<U8> block = pickBlock(MAX_BLOCK);
    U8 source[MAX_BLOCK + 1] = {};
    if (!block.empty()) {
        (void)memcpy(source, block.data(), block.size());
    }
    Fw::ExternalSerializeBuffer other(source, MAX_BLOCK);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, other.setBuffLen(block.size()));
    const Size before = this->m_buffer.getSize();
    const bool legacy = pickBool();
    const Fw::Endianness mode = legacy ? Fw::Endianness::BIG : pickMode();
    const Fw::SerializeStatus status =
        legacy ? this->m_buffer.serialize(other) : this->m_buffer.serializeFrom(other, mode);
    const Size size = static_cast<Size>(block.size()) + LENGTH_SIZE;
    this->recordSerialize(status, before, {Kind::BUFFER, mode, 0, block, size});
}

bool SerialBufferRulesTester::Buffer__SerializeSize__precondition() const {
    return true;
}

void SerialBufferRulesTester::Buffer__SerializeSize__action() {
    FwSizeType value = 0;
    pick(value);
    const Size before = this->m_buffer.getSize();
    const Fw::Endianness mode = pickMode();
    if (value > std::numeric_limits<FwSizeStoreType>::max()) {
        // A size that its stored type cannot hold is rejected (only possible when the stored type is narrower)
        ASSERT_EQ(Fw::FW_SERIALIZE_FORMAT_ERROR, this->m_buffer.serializeSize(value, mode));
        this->checkSizes();
    } else {
        const Fw::SerializeStatus status = this->m_buffer.serializeSize(value, mode);
        this->recordSerialize(status, before, {Kind::SIZE, mode, static_cast<U64>(value), {}, LENGTH_SIZE});
    }
}

bool SerialBufferRulesTester::Buffer__SerializeSkip__precondition() const {
    return true;
}

void SerialBufferRulesTester::Buffer__SerializeSkip__action() {
    const Size count = STest::Pick::lowerUpper(0, MAX_BLOCK);
    const Size before = this->m_buffer.getSize();
    const Fw::SerializeStatus status = this->m_buffer.serializeSkip(count);
    // The skipped bytes keep whatever the storage held
    const std::vector<U8> skipped(&this->m_bytes[before],
                                  &this->m_bytes[before] + ((count <= CAPACITY - before) ? count : 0));
    this->recordSerialize(status, before, {Kind::SKIP, Fw::Endianness::BIG, 0, skipped, count});
}

// ----------------------------------------------------------------------
// Deserialization rules
// ----------------------------------------------------------------------

bool SerialBufferRulesTester::Buffer__DeserializeNext__precondition() const {
    return this->m_next < this->m_items.size();
}

void SerialBufferRulesTester::Buffer__DeserializeNext__action() {
    const Item& item = this->m_items[this->m_next];
    U8 destination[MAX_BLOCK + 1] = {};
    switch (item.kind) {
#define X(NAME, TYPE)                           \
    case Kind::NAME:                            \
        this->deserializePrimitive<TYPE>(item); \
        break;
        SERIAL_PRIMITIVES(X)
#undef X
        case Kind::POINTER: {
            void* value = nullptr;
            const bool legacy = (item.mode == Fw::Endianness::BIG) && pickBool();
            ASSERT_EQ(Fw::FW_SERIALIZE_OK,
                      legacy ? this->m_buffer.deserialize(value) : this->m_buffer.deserializeTo(value, item.mode));
            ASSERT_EQ(item.bits, bitsOf(value));
            break;
        }
        case Kind::BLOCK: {
            // The destination may be larger than the stored block: the stored length is returned
            FwSizeType length = MAX_BLOCK;
            Fw::SerializeStatus status = Fw::FW_SERIALIZE_OK;
            const U32 spelling = (item.mode == Fw::Endianness::BIG) ? STest::Pick::lowerUpper(0, 4) : 0;
            switch (spelling) {
                case 0:
                    status =
                        this->m_buffer.deserializeTo(destination, length, Fw::Serialization::INCLUDE_LENGTH, item.mode);
                    break;
                case 1:
                    status = this->m_buffer.deserializeTo(destination, length);
                    break;
                case 2:
                    status = this->m_buffer.deserialize(destination, length);
                    break;
                case 3:
                    status = this->m_buffer.deserialize(destination, length, false);
                    break;
                default:
                    status = this->m_buffer.deserialize(destination, length, Fw::Serialization::INCLUDE_LENGTH);
                    break;
            }
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, status);
            ASSERT_EQ(item.block.size(), length);
            ASSERT_TRUE(std::equal(item.block.begin(), item.block.end(), destination));
            break;
        }
        case Kind::RAW_BLOCK:
        case Kind::SKIP: {
            // Without a length prefix exactly the requested number of bytes is read
            FwSizeType length = item.block.size();
            if ((item.size == 0) && (this->modelLeft() == 0)) {
                // Zero bytes at the end of the buffer are not read
                break;
            }
            Fw::SerializeStatus status = Fw::FW_SERIALIZE_OK;
            if (item.kind == Kind::SKIP) {
                status = this->m_buffer.deserializeSkip(length);
            } else {
                switch (STest::Pick::lowerUpper(0, 2)) {
                    case 0:
                        status = this->m_buffer.deserializeTo(destination, length, Fw::Serialization::OMIT_LENGTH);
                        break;
                    case 1:
                        status = this->m_buffer.deserialize(destination, length, true);
                        break;
                    default:
                        status = this->m_buffer.deserialize(destination, length, Fw::Serialization::OMIT_LENGTH);
                        break;
                }
                ASSERT_EQ(item.block.size(), length);
                ASSERT_TRUE(std::equal(item.block.begin(), item.block.end(), destination));
            }
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, status);
            break;
        }
        case Kind::BUFFER: {
            Fw::ExternalSerializeBuffer other(destination, MAX_BLOCK);
            const bool legacy = (item.mode == Fw::Endianness::BIG) && pickBool();
            ASSERT_EQ(Fw::FW_SERIALIZE_OK,
                      legacy ? this->m_buffer.deserialize(other) : this->m_buffer.deserializeTo(other, item.mode));
            ASSERT_EQ(item.block.size(), other.getSize());
            ASSERT_TRUE(std::equal(item.block.begin(), item.block.end(), destination));
            break;
        }
        case Kind::SIZE: {
            FwSizeType value = 0;
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, this->m_buffer.deserializeSize(value, item.mode));
            ASSERT_EQ(item.bits, static_cast<U64>(value));
            break;
        }
        default:
            FAIL() << "unexpected kind";
    }
    this->m_next++;
    this->checkSizes();
}

bool SerialBufferRulesTester::Buffer__DeserializeEmpty__precondition() const {
    return this->modelLeft() == 0;
}

void SerialBufferRulesTester::Buffer__DeserializeEmpty__action() {
    U8 destination[MAX_BLOCK + 1] = {};
    FwSizeType length = MAX_BLOCK;
    Fw::ExternalSerializeBuffer other(destination, MAX_BLOCK);
    PlainSerializable plain;
    switch (STest::Pick::lowerUpper(0, 4)) {
        case 0: {
            U32 value = 0;
            ASSERT_EQ(Fw::FW_DESERIALIZE_BUFFER_EMPTY, this->m_buffer.deserializeTo(value));
            break;
        }
        case 1:
            ASSERT_EQ(Fw::FW_DESERIALIZE_BUFFER_EMPTY, this->m_buffer.deserializeTo(destination, length));
            break;
        case 2:
            ASSERT_EQ(Fw::FW_DESERIALIZE_BUFFER_EMPTY, this->m_buffer.deserializeTo(other));
            break;
        case 3:
            ASSERT_EQ(Fw::FW_DESERIALIZE_BUFFER_EMPTY, this->m_buffer.deserialize(plain));
            break;
        default:
            ASSERT_NE(Fw::FW_SERIALIZE_OK, this->m_buffer.deserializeSkip(1));
            break;
    }
    this->checkSizes();
}

bool SerialBufferRulesTester::Buffer__DeserializeTooMuch__precondition() const {
    return this->modelLeft() > 0;
}

void SerialBufferRulesTester::Buffer__DeserializeTooMuch__action() {
    // Leave fewer than eight bytes, then read something that needs more
    const Size left = this->modelLeft();
    const Size keep = STest::Pick::lowerUpper(1, (left < 7) ? left : 7);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, this->m_buffer.deserializeSkip(left - keep));
    ASSERT_EQ(keep, this->m_buffer.getDeserializeSizeLeft());
    U8 destination[CAPACITY] = {};
    Fw::ExternalSerializeBuffer other(destination, CAPACITY);
    switch (STest::Pick::lowerUpper(0, 4)) {
        case 0: {
            U64 value = 0;
            ASSERT_EQ(Fw::FW_DESERIALIZE_SIZE_MISMATCH, this->m_buffer.deserializeTo(value));
            break;
        }
        case 1: {
            F64 value = 0;
            ASSERT_EQ(Fw::FW_DESERIALIZE_SIZE_MISMATCH, this->m_buffer.deserializeTo(value));
            break;
        }
        case 2: {
            FwSizeType length = keep + 1;
            ASSERT_EQ(Fw::FW_DESERIALIZE_SIZE_MISMATCH,
                      this->m_buffer.deserializeTo(destination, length, Fw::Serialization::OMIT_LENGTH));
            break;
        }
        case 3:
            ASSERT_EQ(Fw::FW_DESERIALIZE_SIZE_MISMATCH, this->m_buffer.copyRaw(other, keep + 1));
            break;
        default:
            ASSERT_EQ(Fw::FW_DESERIALIZE_SIZE_MISMATCH, this->m_buffer.copyRawOffset(other, keep + 1));
            break;
    }
    this->restartReading();
}

bool SerialBufferRulesTester::Buffer__DeserializeIntoTooSmall__precondition() const {
    if (this->m_next >= this->m_items.size()) {
        return false;
    }
    const Item& item = this->m_items[this->m_next];
    return ((item.kind == Kind::BLOCK) || (item.kind == Kind::BUFFER)) && (item.block.size() > 0);
}

void SerialBufferRulesTester::Buffer__DeserializeIntoTooSmall__action() {
    const Item& item = this->m_items[this->m_next];
    U8 destination[MAX_BLOCK + 1] = {};
    const Size room = STest::Pick::lowerUpper(0, static_cast<U32>(item.block.size()) - 1);
    if (item.kind == Kind::BLOCK) {
        FwSizeType length = room;
        ASSERT_EQ(Fw::FW_DESERIALIZE_SIZE_MISMATCH,
                  this->m_buffer.deserializeTo(destination, length, Fw::Serialization::INCLUDE_LENGTH, item.mode));
    } else {
        Fw::ExternalSerializeBuffer other(destination, room);
        ASSERT_EQ(Fw::FW_DESERIALIZE_SIZE_MISMATCH, this->m_buffer.deserializeTo(other, item.mode));
    }
    this->restartReading();
}

// ----------------------------------------------------------------------
// Copy rules
// ----------------------------------------------------------------------

bool SerialBufferRulesTester::Buffer__CopyRaw__precondition() const {
    return true;
}

void SerialBufferRulesTester::Buffer__CopyRaw__action() {
    const Size left = this->modelLeft();
    const U8* const start = this->m_buffer.getBuffAddrLeft();
    U8 destination[CAPACITY + 1] = {};
    const Size prefix = STest::Pick::lowerUpper(0, 4);
    if (pickBool()) {
        // copyRaw replaces the destination contents
        Fw::ExternalSerializeBuffer tooSmall(destination, left);
        ASSERT_EQ(Fw::FW_SERIALIZE_NO_ROOM_LEFT, this->m_buffer.copyRaw(tooSmall, left + 1));
        Fw::ExternalSerializeBuffer other(destination, CAPACITY);
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, other.serializeSkip(prefix));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, this->m_buffer.copyRaw(other, left));
        ASSERT_EQ(left, other.getSize());
        ASSERT_EQ(0, memcmp(start, destination, left));
    } else {
        // copyRawOffset appends to the destination contents
        Fw::ExternalSerializeBuffer tooSmall(destination, left + prefix);
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, tooSmall.serializeSkip(prefix));
        ASSERT_EQ(Fw::FW_SERIALIZE_NO_ROOM_LEFT, this->m_buffer.copyRawOffset(tooSmall, left + 1));
        Fw::ExternalSerializeBuffer other(destination, CAPACITY);
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, other.serializeSkip(prefix));
        if (left + prefix <= CAPACITY) {
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, this->m_buffer.copyRawOffset(other, left));
            ASSERT_EQ(left + prefix, other.getSize());
            ASSERT_EQ(0, memcmp(start, &destination[prefix], left));
        } else {
            ASSERT_EQ(Fw::FW_SERIALIZE_NO_ROOM_LEFT, this->m_buffer.copyRawOffset(other, left));
            this->restartReading();
            return;
        }
    }
    // Everything that was left has been consumed
    this->m_next = this->m_items.size();
    this->checkSizes();
}

bool SerialBufferRulesTester::Buffer__CopyAndCompare__precondition() const {
    return true;
}

void SerialBufferRulesTester::Buffer__CopyAndCompare__action() {
    const Size size = this->modelSize();
    U8 storage[CAPACITY + 1] = {};
    Fw::ExternalSerializeBufferWithDataCopy copy(storage, CAPACITY);
    copy = this->m_buffer;
    // The copy has the same contents and the same read position
    ASSERT_EQ(size, copy.getSize());
    ASSERT_EQ(this->modelLeft(), copy.getDeserializeSizeLeft());
    ASSERT_EQ(0, memcmp(this->m_bytes, storage, size));
    ASSERT_TRUE(copy == this->m_buffer);
    ASSERT_TRUE(this->m_buffer == copy);

    // A different byte or a different length makes the buffers differ
    if (size > 0) {
        const Size changed = STest::Pick::lowerUpper(0, size - 1);
        storage[changed] = static_cast<U8>(storage[changed] + 1);
        ASSERT_FALSE(copy == this->m_buffer);
        storage[changed] = static_cast<U8>(storage[changed] - 1);
        ASSERT_TRUE(copy == this->m_buffer);
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, copy.setBuffLen(size - 1));
        ASSERT_FALSE(copy == this->m_buffer);
    }
    this->checkSizes();
}

// ----------------------------------------------------------------------
// Reset rules
// ----------------------------------------------------------------------

bool SerialBufferRulesTester::Buffer__ResetDeser__precondition() const {
    return true;
}

void SerialBufferRulesTester::Buffer__ResetDeser__action() {
    this->restartReading();
}

bool SerialBufferRulesTester::Buffer__ResetSer__precondition() const {
    return true;
}

void SerialBufferRulesTester::Buffer__ResetSer__action() {
    this->m_buffer.resetSer();
    this->m_items.clear();
    this->m_next = 0;
    this->checkSizes();
}

}  // namespace

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

TEST(SerialBufferRules, Random) {
    STest::Random::seed();
    SerialBufferRulesTester tester;
    tester.runRandomScenario(50000);
}

TEST(SerialBufferRules, SerializableDefaults) {
    // A serializable that does not override toString reports that no representation is specified
    PlainSerializable plain;
    Fw::String text("previous contents");
    plain.toString(text);
    ASSERT_STREQ("NOSPEC", text.toChar());
    std::ostringstream stream;
    stream << plain;
    ASSERT_EQ("NOSPEC", stream.str());

    // It serializes through the buffer interface in both spellings
    U8 bytes[2 * sizeof(U32)];
    Fw::ExternalSerializeBuffer buffer(bytes, sizeof bytes);
    plain.m_value = STest::Pick::any();
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(plain));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serialize(plain));
    ASSERT_EQ(Fw::FW_SERIALIZE_NO_ROOM_LEFT, buffer.serializeFrom(plain));
    PlainSerializable out;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.deserializeTo(out));
    ASSERT_EQ(plain.m_value, out.m_value);
    out.m_value = 0;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.deserialize(out));
    ASSERT_EQ(plain.m_value, out.m_value);
}

TEST(SerialBufferRules, PositioningAndExternalStorage) {
    STest::Random::seed();
    constexpr Size SIZE = 32;
    U8 bytes[SIZE] = {};
    U8 source[SIZE + 1] = {};
    for (U8& byte : source) {
        byte = static_cast<U8>(STest::Pick::any());
    }

    // A buffer without storage has no capacity until storage is attached
    Fw::ExternalSerializeBuffer buffer;
    ASSERT_EQ(0U, buffer.getCapacity());
    ASSERT_EQ(0U, buffer.getBuffCapacity());
    buffer.setExtBuffer(bytes, SIZE);
    ASSERT_EQ(SIZE, buffer.getCapacity());
    ASSERT_EQ(SIZE, buffer.getBuffCapacity());
    ASSERT_EQ(0U, buffer.getSize());

    for (U32 iteration = 0; iteration < 1000; iteration++) {
        // Contents are replaced only when they fit
        const Size length = STest::Pick::lowerUpper(0, SIZE);
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.setBuff(source, length));
        ASSERT_EQ(length, buffer.getSize());
        ASSERT_TRUE(std::equal(source, source + length, bytes));
        ASSERT_EQ(Fw::FW_SERIALIZE_NO_ROOM_LEFT, buffer.setBuff(source, SIZE + 1));
        ASSERT_EQ(Fw::FW_SERIALIZE_NO_ROOM_LEFT, buffer.setBuffLen(SIZE + 1));
        ASSERT_EQ(length, buffer.getSize());

        // The read position moves to any offset inside the contents
        const Size readOffset = STest::Pick::lowerUpper(0, SIZE);
        if (length == 0) {
            // An empty buffer has no offset past its start; offset zero is not tried
            if (readOffset > 0) {
                ASSERT_NE(Fw::FW_SERIALIZE_OK, buffer.moveDeserToOffset(readOffset));
            }
        } else if (readOffset <= length) {
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.moveDeserToOffset(readOffset));
            ASSERT_EQ(length - readOffset, buffer.getDeserializeSizeLeft());
            ASSERT_EQ(&bytes[readOffset], buffer.getBuffAddrLeft());
        } else {
            ASSERT_NE(Fw::FW_SERIALIZE_OK, buffer.moveDeserToOffset(readOffset));
        }

        // The write position moves to any offset inside the capacity
        const Size writeOffset = STest::Pick::lowerUpper(0, SIZE + 1);
        if (writeOffset <= SIZE) {
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.moveSerToOffset(writeOffset));
            ASSERT_EQ(writeOffset, buffer.getSize());
        } else {
            ASSERT_EQ(Fw::FW_SERIALIZE_NO_ROOM_LEFT, buffer.moveSerToOffset(writeOffset));
        }
    }

    // Detaching the storage returns the buffer to no capacity
    buffer.clear();
    ASSERT_EQ(0U, buffer.getCapacity());
}

TEST(SerialBufferRules, LengthPrefixedFailureLeavesBufferUnchanged) {
    // Bytes with a length prefix that do not fit leave nothing behind (nasa/fprime#6501)
    const U8 data[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    for (FwSizeType room = 0; room < sizeof(FwSizeStoreType) + sizeof data; room++) {
        U8 store[sizeof(U32) + sizeof(FwSizeStoreType) + sizeof data];
        Fw::ExternalSerializeBuffer buffer(store, static_cast<Fw::Serializable::SizeType>(sizeof(U32) + room));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(static_cast<U32>(0xA5A5A5A5)));
        ASSERT_EQ(Fw::FW_SERIALIZE_NO_ROOM_LEFT,
                  buffer.serializeFrom(data, static_cast<FwSizeType>(sizeof data), Fw::Serialization::INCLUDE_LENGTH));
        ASSERT_EQ(sizeof(U32), buffer.getSize());
    }
    // With exactly enough room the prefix and the bytes are both written
    U8 store[sizeof(FwSizeStoreType) + sizeof data];
    Fw::ExternalSerializeBuffer buffer(store, sizeof store);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK,
              buffer.serializeFrom(data, static_cast<FwSizeType>(sizeof data), Fw::Serialization::INCLUDE_LENGTH));
    ASSERT_EQ(sizeof store, buffer.getSize());
}

TEST(SerialBufferRules, SkipZeroBytes) {
    // Skipping no bytes succeeds when nothing is left to read (nasa/fprime#6501)
    U8 store[6];
    Fw::ExternalSerializeBuffer buffer(store, sizeof store);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.deserializeSkip(0));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.moveDeserToOffset(0));
    ASSERT_EQ(Fw::FW_DESERIALIZE_BUFFER_EMPTY, buffer.deserializeSkip(1));
    // The same holds once the contents have all been read
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(static_cast<U16>(0x1234)));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.deserializeSkip(sizeof(U16)));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.deserializeSkip(0));
    ASSERT_EQ(0U, buffer.getDeserializeSizeLeft());
}

TEST(SerialBufferRules, StreamPrintsBytesAsHex) {
    // Each byte prints as two hex digits, not as a character (nasa/fprime#6501)
    U8 store[4];
    Fw::ExternalSerializeBuffer buffer(store, sizeof store);
    for (const U8 byte : {static_cast<U8>(0x00), static_cast<U8>(0x0A), static_cast<U8>(0x41), static_cast<U8>(0xFF)}) {
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(byte));
    }
    std::ostringstream stream;
    stream << buffer;
    ASSERT_EQ("[00][0a][41][ff]", stream.str());
}
