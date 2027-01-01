// ======================================================================
// \title  PolyTypeRulesTest.cpp
// \brief  Black-box, rules-based tests for Fw::PolyType
//
// Two PolyType objects are driven only through the public interface of
// the class and compared against a shadow model after every rule. The
// test never reads the private members of PolyType. Accessors that
// assert on a type mismatch are only called for the stored type.
// ======================================================================

#include <gtest/gtest.h>
#include <Fw/Types/PolyType.hpp>
#include <Fw/Types/Serializable.hpp>
#include <Fw/Types/String.hpp>
#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <limits>
#include <string>

#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "TestUtils/RuleBasedTesting.hpp"

namespace {

// Every type PolyType stores: X(name, C++ type, type checker, printf format, printed value)
#define POLY_TYPE_KINDS(X)                         \
    X(U8, U8, isU8, "%" PRIu8 " ", v)              \
    X(I8, I8, isI8, "%" PRId8 " ", v)              \
    X(U16, U16, isU16, "%" PRIu16 " ", v)          \
    X(I16, I16, isI16, "%" PRId16 " ", v)          \
    X(U32, U32, isU32, "%" PRIu32 " ", v)          \
    X(I32, I32, isI32, "%" PRId32 " ", v)          \
    X(U64, U64, isU64, "%" PRIu64 " ", v)          \
    X(I64, I64, isI64, "%" PRId64 " ", v)          \
    X(F32, F32, isF32, "%g ", static_cast<F64>(v)) \
    X(F64, F64, isF64, "%g ", v)                   \
    X(BOOL, bool, isBool, "%s ", v ? "T" : "F")    \
    X(PTR, void*, isPtr, "%p ", v)

//! The type the model expects a PolyType to hold
enum class Kind {
    NONE,
#define X(NAME, TYPE, IS, FORMAT, PRINTED) NAME,
    POLY_TYPE_KINDS(X)
#undef X
        COUNT
};

//! Shadow model of one PolyType
struct Model {
    Kind kind = Kind::NONE;
#define X(NAME, TYPE, IS, FORMAT, PRINTED) TYPE v##NAME = {};
    POLY_TYPE_KINDS(X)
#undef X
};

//! Longest string representation PolyType produces
constexpr std::string::size_type MAX_STRING_LENGTH = 20;

//! Targets for pointer values
U8 g_pointees[4];

//! Pick a value. Half of the picks come from a small set so that equal values are common.
void pick(void*& value) {
    value = &g_pointees[STest::Pick::lowerUpper(0, 3)];
}
void pick(bool& value) {
    value = (STest::Pick::lowerUpper(0, 1) == 1);
}
void pick(F32& value) {
    value = static_cast<F32>(STest::Pick::lowerUpper(0, 3)) * 0.5f - 0.5f;
}
void pick(F64& value) {
    value = static_cast<F64>(STest::Pick::lowerUpper(0, 3)) * 0.5 - 0.5;
}
template <typename T>
void pick(T& value) {
    if (STest::Pick::lowerUpper(0, 1) == 1) {
        value = static_cast<T>(STest::Pick::lowerUpper(0, 3));
    } else {
        const U64 wide = (static_cast<U64>(STest::Pick::any()) << 32) | STest::Pick::any();
        value = static_cast<T>(wide);
    }
}

Kind pickKind() {
    return static_cast<Kind>(STest::Pick::lowerUpper(1, static_cast<U32>(Kind::COUNT) - 1));
}

//! Expected operator==: types match and the type is compared (floats and "no type" never compare equal)
bool modelEqual(const Model& a, const Model& b) {
    if (a.kind != b.kind) {
        return false;
    }
    if ((a.kind == Kind::NONE) || (a.kind == Kind::F32) || (a.kind == Kind::F64)) {
        return false;
    }
    switch (a.kind) {
#define X(NAME, TYPE, IS, FORMAT, PRINTED) \
    case Kind::NAME:                       \
        return a.v##NAME == b.v##NAME;
        POLY_TYPE_KINDS(X)
#undef X
        default:
            break;
    }
    return false;
}

//! Expected operator<: types match and the type is ordered (bool and "no type" are not)
bool modelLess(const Model& a, const Model& b) {
    if (a.kind != b.kind) {
        return false;
    }
    if ((a.kind == Kind::NONE) || (a.kind == Kind::BOOL)) {
        return false;
    }
    switch (a.kind) {
#define X(NAME, TYPE, IS, FORMAT, PRINTED) \
    case Kind::NAME:                       \
        return a.v##NAME < b.v##NAME;
        POLY_TYPE_KINDS(X)
#undef X
        default:
            break;
    }
    return false;
}

//! Expected string representation
std::string modelString(const Model& m) {
    char text[64] = "NT ";
    switch (m.kind) {
#define X(NAME, TYPE, IS, FORMAT, PRINTED)                  \
    case Kind::NAME: {                                      \
        const TYPE v = m.v##NAME;                           \
        (void)snprintf(text, sizeof text, FORMAT, PRINTED); \
        break;                                              \
    }
        POLY_TYPE_KINDS(X)
#undef X
        default:
            break;
    }
    return std::string(text);
}

class PolyTypeRulesTester {
  public:
    // ----------------------------------------------------------------------
    // Rules (group: Poly)
    // ----------------------------------------------------------------------

    //! Assign a typed value to A
    FW_RBT_DEFINE_RULE(PolyTypeRulesTester, Poly, Assign);

    //! Replace A with a PolyType constructed from a typed value
    FW_RBT_DEFINE_RULE(PolyTypeRulesTester, Poly, Construct);

    //! Replace A with a default-constructed PolyType
    FW_RBT_DEFINE_RULE(PolyTypeRulesTester, Poly, Reset);

    //! Copy A to B
    FW_RBT_DEFINE_RULE(PolyTypeRulesTester, Poly, Copy);

    //! Exchange A and B
    FW_RBT_DEFINE_RULE(PolyTypeRulesTester, Poly, Swap);

    //! Compare A and B with every comparison operator
    FW_RBT_DEFINE_RULE(PolyTypeRulesTester, Poly, Compare);

    //! Serialize A and deserialize it again, in a random byte order
    FW_RBT_DEFINE_RULE(PolyTypeRulesTester, Poly, SerializeRoundTrip);

    //! Serialize A to a buffer that is too small, and deserialize from too few bytes
    FW_RBT_DEFINE_RULE(PolyTypeRulesTester, Poly, SerializeTruncated);

    //! Deserialize a type code that names no type
    FW_RBT_DEFINE_RULE(PolyTypeRulesTester, Poly, DeserializeUnknownType);

    //! Convert A to a string
    FW_RBT_DEFINE_RULE(PolyTypeRulesTester, Poly, ToString);

  public:
    //! Apply the Poly rules in a random order
    void runRandomScenario(U32 steps) {
        Poly__Assign assign;
        Poly__Construct construct;
        Poly__Reset reset;
        Poly__Copy copy;
        Poly__Swap swap;
        Poly__Compare compare;
        Poly__SerializeRoundTrip roundTrip;
        Poly__SerializeTruncated truncated;
        Poly__DeserializeUnknownType unknownType;
        Poly__ToString toString;
        // Assign appears twice so that A and B hold values more often than not
        STest::Rule<PolyTypeRulesTester>* rules[] = {&assign,  &assign,    &construct, &reset,       &copy,    &swap,
                                                     &compare, &roundTrip, &truncated, &unknownType, &toString};
        STest::RandomScenario<PolyTypeRulesTester> random("Random Poly rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
        STest::BoundedScenario<PolyTypeRulesTester> bounded("Bounded random Poly rules", random, steps);
        const U32 applied = bounded.run(*this);
        ASSERT_EQ(steps, applied);
    }

  private:
    //! Check a PolyType against its model: type checkers, accessor and cast operator
    static void check(const Fw::PolyType& poly, const Model& model) {
#define X(NAME, TYPE, IS, FORMAT, PRINTED)                 \
    ASSERT_EQ(model.kind == Kind::NAME, poly.IS());        \
    if (model.kind == Kind::NAME) {                        \
        TYPE got = {};                                     \
        poly.get(got);                                     \
        ASSERT_EQ(model.v##NAME, got);                     \
        ASSERT_EQ(model.v##NAME, static_cast<TYPE>(poly)); \
    }
        POLY_TYPE_KINDS(X)
#undef X
    }

    void checkBoth() const {
        check(this->m_a, this->m_modelA);
        check(this->m_b, this->m_modelB);
    }

    //! Serialize A into a buffer large enough for any PolyType
    //! \return the number of bytes used
    Fw::Serializable::SizeType serializeA(U8* bytes, Fw::Serializable::SizeType capacity, Fw::Endianness mode) const {
        Fw::ExternalSerializeBuffer buffer(bytes, capacity);
        EXPECT_EQ(Fw::FW_SERIALIZE_OK, this->m_a.serializeTo(buffer, mode));
        // The declared serialized size bounds every stored type
        EXPECT_LE(buffer.getSize(), static_cast<Fw::Serializable::SizeType>(Fw::PolyType::SERIALIZED_SIZE));
        return buffer.getSize();
    }

    static Fw::Endianness pickMode() {
        return (STest::Pick::lowerUpper(0, 1) == 1) ? Fw::Endianness::BIG : Fw::Endianness::LITTLE;
    }

  private:
    Fw::PolyType m_a;  //!< First object under test
    Fw::PolyType m_b;  //!< Second object under test
    Model m_modelA;    //!< Model of A
    Model m_modelB;    //!< Model of B
};

// ----------------------------------------------------------------------
// Assign / Construct / Reset
// ----------------------------------------------------------------------

bool PolyTypeRulesTester::Poly__Assign__precondition() const {
    return true;
}

void PolyTypeRulesTester::Poly__Assign__action() {
    const Kind kind = pickKind();
    this->m_modelA.kind = kind;
    switch (kind) {
#define X(NAME, TYPE, IS, FORMAT, PRINTED)                           \
    case Kind::NAME: {                                               \
        pick(this->m_modelA.v##NAME);                                \
        Fw::PolyType& result = (this->m_a = this->m_modelA.v##NAME); \
        ASSERT_EQ(&this->m_a, &result);                              \
        break;                                                       \
    }
        POLY_TYPE_KINDS(X)
#undef X
        default:
            FAIL() << "unexpected kind";
    }
    this->checkBoth();
}

bool PolyTypeRulesTester::Poly__Construct__precondition() const {
    return true;
}

void PolyTypeRulesTester::Poly__Construct__action() {
    const Kind kind = pickKind();
    this->m_modelA.kind = kind;
    switch (kind) {
#define X(NAME, TYPE, IS, FORMAT, PRINTED)               \
    case Kind::NAME: {                                   \
        pick(this->m_modelA.v##NAME);                    \
        const Fw::PolyType made(this->m_modelA.v##NAME); \
        check(made, this->m_modelA);                     \
        this->m_a = made;                                \
        break;                                           \
    }
        POLY_TYPE_KINDS(X)
#undef X
        default:
            FAIL() << "unexpected kind";
    }
    this->checkBoth();
}

bool PolyTypeRulesTester::Poly__Reset__precondition() const {
    return true;
}

void PolyTypeRulesTester::Poly__Reset__action() {
    const Fw::PolyType empty;
    this->m_a = empty;
    this->m_modelA.kind = Kind::NONE;
    this->checkBoth();
}

// ----------------------------------------------------------------------
// Copy / Swap
// ----------------------------------------------------------------------

bool PolyTypeRulesTester::Poly__Copy__precondition() const {
    return true;
}

void PolyTypeRulesTester::Poly__Copy__action() {
    Fw::PolyType& result = (this->m_b = this->m_a);
    ASSERT_EQ(&this->m_b, &result);
    this->m_modelB = this->m_modelA;
    this->checkBoth();
}

bool PolyTypeRulesTester::Poly__Swap__precondition() const {
    return true;
}

void PolyTypeRulesTester::Poly__Swap__action() {
    const Fw::PolyType copy(this->m_a);
    check(copy, this->m_modelA);
    this->m_a = this->m_b;
    this->m_b = copy;
    const Model model = this->m_modelA;
    this->m_modelA = this->m_modelB;
    this->m_modelB = model;
    this->checkBoth();
}

// ----------------------------------------------------------------------
// Compare
// ----------------------------------------------------------------------

bool PolyTypeRulesTester::Poly__Compare__precondition() const {
    return true;
}

void PolyTypeRulesTester::Poly__Compare__action() {
    const Fw::PolyType* polys[] = {&this->m_a, &this->m_b};
    const Model* models[] = {&this->m_modelA, &this->m_modelB};
    for (U32 left = 0; left < 2; left++) {
        for (U32 right = 0; right < 2; right++) {
            const Fw::PolyType& l = *polys[left];
            const Fw::PolyType& r = *polys[right];
            const bool equal = modelEqual(*models[left], *models[right]);
            const bool less = modelLess(*models[left], *models[right]);
            const bool greater = modelLess(*models[right], *models[left]);
            ASSERT_EQ(equal, l == r);
            ASSERT_EQ(!equal, l != r);
            ASSERT_EQ(less, l < r);
            ASSERT_EQ(greater, l > r);
            ASSERT_EQ(less || equal, l <= r);
            ASSERT_EQ(greater || equal, l >= r);
        }
    }
    this->checkBoth();
}

// ----------------------------------------------------------------------
// Serialization
// ----------------------------------------------------------------------

bool PolyTypeRulesTester::Poly__SerializeRoundTrip__precondition() const {
    return true;
}

void PolyTypeRulesTester::Poly__SerializeRoundTrip__action() {
    U8 bytes[Fw::PolyType::SERIALIZED_SIZE];
    const Fw::Endianness mode = pickMode();
    Fw::ExternalSerializeBuffer buffer(bytes, sizeof bytes);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, this->m_a.serializeTo(buffer, mode));
    if (this->m_modelA.kind == Kind::NONE) {
        // A PolyType that holds nothing serializes as its type code alone
        ASSERT_EQ(buffer.getSize(), sizeof(FwEnumStoreType));
    } else {
        ASSERT_GT(buffer.getSize(), sizeof(FwEnumStoreType));
    }
    // Deserialization replaces whatever the object held
    Fw::PolyType out(static_cast<U8>(3));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, out.deserializeFrom(buffer, mode));
    check(out, this->m_modelA);
    // Everything that was written was read back
    ASSERT_EQ(0U, buffer.getDeserializeSizeLeft());
    this->checkBoth();
}

bool PolyTypeRulesTester::Poly__SerializeTruncated__precondition() const {
    return true;
}

void PolyTypeRulesTester::Poly__SerializeTruncated__action() {
    U8 bytes[Fw::PolyType::SERIALIZED_SIZE];
    const Fw::Endianness mode = pickMode();
    const Fw::Serializable::SizeType needed = this->serializeA(bytes, sizeof bytes, mode);
    ASSERT_GT(needed, 0U);
    const Fw::Serializable::SizeType available = STest::Pick::lowerUpper(0, static_cast<U32>(needed) - 1);

    // Too little room to serialize: an error, in the type code or in the value
    U8 small[Fw::PolyType::SERIALIZED_SIZE];
    Fw::ExternalSerializeBuffer smallBuffer(small, available);
    ASSERT_NE(Fw::FW_SERIALIZE_OK, this->m_a.serializeTo(smallBuffer, mode));

    // Too few bytes to deserialize: an error, in the type code or in the value
    Fw::ExternalSerializeBuffer shortBuffer(bytes, sizeof bytes);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, shortBuffer.setBuffLen(available));
    Fw::PolyType out;
    ASSERT_NE(Fw::FW_SERIALIZE_OK, out.deserializeFrom(shortBuffer, mode));
    this->checkBoth();
}

bool PolyTypeRulesTester::Poly__DeserializeUnknownType__precondition() const {
    return true;
}

void PolyTypeRulesTester::Poly__DeserializeUnknownType__action() {
    // Type codes count up from zero, one per storable type, so these codes name no type
    const FwEnumStoreType unknown =
        static_cast<FwEnumStoreType>(STest::Pick::lowerUpper(static_cast<U32>(Kind::COUNT), 15));
    U8 bytes[Fw::PolyType::SERIALIZED_SIZE] = {};
    const Fw::Endianness mode = pickMode();
    Fw::ExternalSerializeBuffer buffer(bytes, sizeof bytes);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(unknown, mode));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.setBuffLen(sizeof bytes));
    Fw::PolyType out;
    ASSERT_EQ(Fw::FW_DESERIALIZE_FORMAT_ERROR, out.deserializeFrom(buffer, mode));
    this->checkBoth();
}

// ----------------------------------------------------------------------
// ToString
// ----------------------------------------------------------------------

bool PolyTypeRulesTester::Poly__ToString__precondition() const {
    // Values whose representation is longer than 20 characters are left out
    return modelString(this->m_modelA).size() <= MAX_STRING_LENGTH;
}

void PolyTypeRulesTester::Poly__ToString__action() {
    const std::string expected = modelString(this->m_modelA);
    Fw::String text("previous contents");
    this->m_a.toString(text);
    ASSERT_STREQ(expected.c_str(), text.toChar());
    // Without append the destination is replaced, with append it is extended
    this->m_a.toString(text, false);
    ASSERT_STREQ(expected.c_str(), text.toChar());
    this->m_a.toString(text, true);
    ASSERT_STREQ((expected + expected).c_str(), text.toChar());
    this->checkBoth();
}

}  // namespace

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

TEST(PolyTypeRules, Random) {
    STest::Random::seed();
    PolyTypeRulesTester tester;
    tester.runRandomScenario(20000);
}

TEST(PolyTypeRules, ToStringKeepsSeparator) {
    // A value of 20 characters keeps its trailing separator, as a shorter value does (nasa/fprime#6501)
    Fw::String text;
    Fw::PolyType(static_cast<U64>(1)).toString(text);
    ASSERT_STREQ("1 ", text.toChar());
    Fw::PolyType(std::numeric_limits<U64>::max()).toString(text);
    ASSERT_STREQ("18446744073709551615 ", text.toChar());
    Fw::PolyType(std::numeric_limits<I64>::min()).toString(text);
    ASSERT_STREQ("-9223372036854775808 ", text.toChar());
    // Appended values stay apart
    Fw::PolyType(std::numeric_limits<U64>::max()).toString(text, true);
    ASSERT_STREQ("-9223372036854775808 18446744073709551615 ", text.toChar());
}

TEST(PolyTypeRules, DeserializeRejectsInvalidType) {
    // A stored type outside the enumeration is refused (nasa/fprime#6501)
    const FwEnumStoreType invalid[] = {-1, 0x7777, std::numeric_limits<FwEnumStoreType>::min(),
                                       std::numeric_limits<FwEnumStoreType>::max()};
    for (const FwEnumStoreType type : invalid) {
        U8 store[32];
        Fw::ExternalSerializeBuffer buffer(store, sizeof store);
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(type));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(static_cast<U64>(0)));
        Fw::PolyType poly(static_cast<U8>(3));
        ASSERT_EQ(Fw::FW_DESERIALIZE_FORMAT_ERROR, poly.deserializeFrom(buffer));
        // The refused type is not stored: the value held before is still there
        ASSERT_TRUE(poly.isU8());
        ASSERT_EQ(3, static_cast<U8>(poly));
    }
}

TEST(PolyTypeRules, SerializeNoType) {
    // A PolyType that holds nothing round-trips as its type code alone (nasa/fprime#6596)
    U8 store[Fw::PolyType::SERIALIZED_SIZE];
    Fw::ExternalSerializeBuffer buffer(store, sizeof store);
    const Fw::PolyType empty;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, empty.serializeTo(buffer));
    ASSERT_EQ(sizeof(FwEnumStoreType), buffer.getSize());
    // The type code of "no type" is zero
    for (FwSizeType i = 0; i < sizeof(FwEnumStoreType); i++) {
        ASSERT_EQ(0, store[i]);
    }
    Fw::PolyType poly(static_cast<U8>(3));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, poly.deserializeFrom(buffer));
    ASSERT_FALSE(poly.isU8());
    Fw::String text;
    poly.toString(text);
    ASSERT_STREQ("NT ", text.toChar());
    ASSERT_EQ(0U, buffer.getDeserializeSizeLeft());
}
