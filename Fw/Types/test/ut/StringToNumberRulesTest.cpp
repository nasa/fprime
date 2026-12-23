// ======================================================================
// \title  StringToNumberRulesTest.cpp
// \brief  Black-box, rules-based tests for Fw::StringUtils::string_to_number
//
// Each rule builds the text of a number it knows the value of, converts it
// with the public string_to_number overloads, and checks the status, the
// value and the "next" pointer against what the text was built from.
// ======================================================================

#include <gtest/gtest.h>
#include <Fw/Types/StringUtils.hpp>
#include <cctype>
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

using Status = Fw::StringUtils::StringToNumberStatus;

// Every integer type with a conversion: X(C++ type)
#define STRING_TO_NUMBER_INTEGERS(X) \
    X(U8)                            \
    X(I8)                            \
    X(U16)                           \
    X(I16)                           \
    X(U32)                           \
    X(I32)                           \
    X(U64)                           \
    X(I64)

//! Digits in order of value, for every base up to 36
const char DIGITS[] = "0123456789abcdefghijklmnopqrstuvwxyz";

//! Text of a magnitude in a base
std::string digitsOf(U64 magnitude, U8 base) {
    std::string text;
    do {
        char digit = DIGITS[magnitude % base];
        if (STest::Pick::lowerUpper(0, 1) == 1) {
            digit = static_cast<char>(toupper(digit));
        }
        text.insert(text.begin(), digit);
        magnitude /= base;
    } while (magnitude > 0);
    return text;
}

//! A random 64-bit magnitude with a random number of significant bits
U64 pickMagnitude() {
    const U64 bits = (static_cast<U64>(STest::Pick::any()) << 32) | STest::Pick::any();
    return bits >> STest::Pick::lowerUpper(0, 63);
}

//! Text that cannot continue a number in any base
std::string pickSuffix() {
    const char* const suffixes[] = {"", " ", "!", " 12", ",7", "\n"};
    return suffixes[STest::Pick::lowerUpper(0, FW_NUM_ARRAY_ELEMENTS(suffixes) - 1)];
}

//! Text that may come before a number
std::string pickLeadingSpace() {
    const char* const spaces[] = {"", "", " ", "\t ", "   "};
    return spaces[STest::Pick::lowerUpper(0, FW_NUM_ARRAY_ELEMENTS(spaces) - 1)];
}

class StringToNumberRulesTester {
  public:
    // ----------------------------------------------------------------------
    // Rules (group: Convert)
    // ----------------------------------------------------------------------

    //! Convert the text of an integer in an explicit base
    FW_RBT_DEFINE_RULE(StringToNumberRulesTester, Convert, Integer);

    //! Convert the text of an integer whose base comes from its prefix
    FW_RBT_DEFINE_RULE(StringToNumberRulesTester, Convert, IntegerPrefixedBase);

    //! Convert the text of an integer too large for any 64-bit type
    FW_RBT_DEFINE_RULE(StringToNumberRulesTester, Convert, IntegerHuge);

    //! Convert the text of a floating point number
    FW_RBT_DEFINE_RULE(StringToNumberRulesTester, Convert, Float);

    //! Convert the text of a floating point number that is out of range
    FW_RBT_DEFINE_RULE(StringToNumberRulesTester, Convert, FloatOutOfRange);

    //! Convert text that does not start with a number
    FW_RBT_DEFINE_RULE(StringToNumberRulesTester, Convert, NotANumber);

    //! Convert with arguments that are rejected before any conversion
    FW_RBT_DEFINE_RULE(StringToNumberRulesTester, Convert, RejectedInput);

  public:
    //! Apply the Convert rules in a random order
    void runRandomScenario(U32 steps) {
        Convert__Integer integer;
        Convert__IntegerPrefixedBase integerPrefixedBase;
        Convert__IntegerHuge integerHuge;
        Convert__Float floatRule;
        Convert__FloatOutOfRange floatOutOfRange;
        Convert__NotANumber notANumber;
        Convert__RejectedInput rejectedInput;
        STest::Rule<StringToNumberRulesTester>* rules[] = {&integer,     &integer,      &integerPrefixedBase,
                                                           &integerHuge, &floatRule,    &floatOutOfRange,
                                                           &notANumber,  &rejectedInput};
        STest::RandomScenario<StringToNumberRulesTester> random("Random Convert rules", rules,
                                                                FW_NUM_ARRAY_ELEMENTS(rules));
        STest::BoundedScenario<StringToNumberRulesTester> bounded("Bounded random Convert rules", random, steps);
        const U32 applied = bounded.run(*this);
        ASSERT_EQ(steps, applied);
    }

  private:
    //! Convert number text followed by a suffix into T and check the outcome.
    //! The number is (negative ? -magnitude : magnitude).
    template <typename T>
    void checkInteger(const std::string& number, const std::string& suffix, bool negative, U64 magnitude, U8 base) {
        const std::string text = number + suffix;
        const bool isSigned = std::numeric_limits<T>::is_signed;
        const U64 max = static_cast<U64>(std::numeric_limits<T>::max());
        // Magnitude of the most negative value of T
        const U64 minMagnitude = isSigned ? (max + 1) : 0;
        T expected = 0;
        Status expectedStatus = Fw::StringUtils::SUCCESSFUL_CONVERSION;
        if (!negative) {
            if (magnitude > max) {
                expected = std::numeric_limits<T>::max();
                expectedStatus = Fw::StringUtils::INVALID_RANGE;
            } else {
                expected = static_cast<T>(magnitude);
            }
        } else if (magnitude > minMagnitude) {
            expected = std::numeric_limits<T>::min();
            expectedStatus = Fw::StringUtils::INVALID_RANGE;
        } else if (magnitude == minMagnitude) {
            expected = std::numeric_limits<T>::min();
        } else {
            expected = static_cast<T>(-static_cast<I64>(magnitude));
        }
        T output = 0;
        char* next = nullptr;
        // Half of the calls do not ask for the next pointer
        const bool wantNext = (STest::Pick::lowerUpper(0, 1) == 1);
        const FwSizeType size = text.size() + 1 + STest::Pick::lowerUpper(0, 3);
        const Status status =
            Fw::StringUtils::string_to_number(text.c_str(), size, output, wantNext ? &next : nullptr, base);
        ASSERT_EQ(expectedStatus, status) << "text '" << text << "' base " << static_cast<U32>(base);
        ASSERT_EQ(expected, output) << "text '" << text << "' base " << static_cast<U32>(base);
        if (wantNext) {
            // Conversion stops at the first character after the number
            ASSERT_EQ(text.c_str() + number.size(), next) << "text '" << text << "'";
        }
    }

    //! Convert number text into every integer type the value's sign allows
    void checkIntegerAllTypes(const std::string& number, bool negative, U64 magnitude, U8 base) {
        const std::string suffix = pickSuffix();
#define X(TYPE)                                                              \
    if (std::numeric_limits<TYPE>::is_signed || !negative) {                 \
        this->checkInteger<TYPE>(number, suffix, negative, magnitude, base); \
    }
        STRING_TO_NUMBER_INTEGERS(X)
#undef X
    }

    //! Convert text that holds no number into every type and check that it is refused
    void checkRefused(const CHAR* text, FwSizeType size, U8 base) {
#define X(TYPE)                                                                          \
    {                                                                                    \
        TYPE output = 0;                                                                 \
        char* next = const_cast<char*>(DIGITS);                                          \
        ASSERT_NE(Fw::StringUtils::SUCCESSFUL_CONVERSION,                                \
                  Fw::StringUtils::string_to_number(text, size, output, &next, base));   \
        ASSERT_EQ(nullptr, next);                                                        \
        ASSERT_NE(Fw::StringUtils::SUCCESSFUL_CONVERSION,                                \
                  Fw::StringUtils::string_to_number(text, size, output, nullptr, base)); \
    }
        STRING_TO_NUMBER_INTEGERS(X)
#undef X
        if (base == 0) {
            F32 f32 = 0;
            F64 f64 = 0;
            char* next = const_cast<char*>(DIGITS);
            ASSERT_NE(Fw::StringUtils::SUCCESSFUL_CONVERSION,
                      Fw::StringUtils::string_to_number(text, size, f32, &next));
            ASSERT_EQ(nullptr, next);
            next = const_cast<char*>(DIGITS);
            ASSERT_NE(Fw::StringUtils::SUCCESSFUL_CONVERSION,
                      Fw::StringUtils::string_to_number(text, size, f64, &next));
            ASSERT_EQ(nullptr, next);
        }
    }
};

// ----------------------------------------------------------------------
// Rules
// ----------------------------------------------------------------------

bool StringToNumberRulesTester::Convert__Integer__precondition() const {
    return true;
}

void StringToNumberRulesTester::Convert__Integer__action() {
    const U8 base = static_cast<U8>(STest::Pick::lowerUpper(2, 36));
    const U64 magnitude = pickMagnitude();
    // Signed 64-bit conversion cannot represent a magnitude above 2^63
    const bool negative = (STest::Pick::lowerUpper(0, 1) == 1) && (magnitude <= (static_cast<U64>(1) << 63));
    const std::string sign = negative ? "-" : ((STest::Pick::lowerUpper(0, 3) == 0) ? "+" : "");
    this->checkIntegerAllTypes(pickLeadingSpace() + sign + digitsOf(magnitude, base), negative, magnitude, base);
}

bool StringToNumberRulesTester::Convert__IntegerPrefixedBase__precondition() const {
    return true;
}

void StringToNumberRulesTester::Convert__IntegerPrefixedBase__action() {
    const U64 magnitude = pickMagnitude();
    const bool negative = (STest::Pick::lowerUpper(0, 1) == 1) && (magnitude <= (static_cast<U64>(1) << 63));
    const std::string sign = negative ? "-" : "";
    std::string number;
    U8 base = 0;
    switch (STest::Pick::lowerUpper(0, 3)) {
        case 0:
            // Base 0: a leading 0x selects hexadecimal
            number = sign + "0x" + digitsOf(magnitude, 16);
            break;
        case 1:
            // Base 0: a leading 0 selects octal
            number = sign + "0" + digitsOf(magnitude, 8);
            break;
        case 2:
            // Base 0: anything else is decimal
            number = sign + digitsOf(magnitude, 10);
            break;
        default:
            // Base 16 accepts the 0x prefix as well
            number = sign + "0X" + digitsOf(magnitude, 16);
            base = 16;
            break;
    }
    this->checkIntegerAllTypes(pickLeadingSpace() + number, negative, magnitude, base);
}

bool StringToNumberRulesTester::Convert__IntegerHuge__precondition() const {
    return true;
}

void StringToNumberRulesTester::Convert__IntegerHuge__action() {
    // More digits than any 64-bit value has in this base
    const U8 base = static_cast<U8>(STest::Pick::lowerUpper(2, 36));
    const bool negative = (STest::Pick::lowerUpper(0, 1) == 1);
    const std::string number = std::string(negative ? "-" : "") + "1" + digitsOf(std::numeric_limits<U64>::max(), base);
    const std::string text = number + pickSuffix();
#define X(TYPE)                                                                                            \
    if (std::numeric_limits<TYPE>::is_signed || !negative) {                                               \
        TYPE output = 0;                                                                                   \
        char* next = nullptr;                                                                              \
        ASSERT_EQ(Fw::StringUtils::INVALID_RANGE,                                                          \
                  Fw::StringUtils::string_to_number(text.c_str(), text.size() + 1, output, &next, base));  \
        ASSERT_EQ(negative ? std::numeric_limits<TYPE>::min() : std::numeric_limits<TYPE>::max(), output); \
        ASSERT_EQ(text.c_str() + number.size(), next);                                                     \
    }
    STRING_TO_NUMBER_INTEGERS(X)
#undef X
}

bool StringToNumberRulesTester::Convert__Float__precondition() const {
    return true;
}

void StringToNumberRulesTester::Convert__Float__action() {
    const F64 sign = (STest::Pick::lowerUpper(0, 1) == 1) ? -1.0 : 1.0;
    const F64 value64 =
        sign * static_cast<F64>(STest::Pick::any()) / static_cast<F64>(STest::Pick::lowerUpper(1, 1000));
    const F32 value32 = static_cast<F32>(value64);
    const std::string suffix = pickSuffix();
    char number[64];
    char* next = nullptr;

    // 17 significant digits identify an F64 exactly
    (void)snprintf(number, sizeof number, "%.17g", value64);
    std::string text = std::string(number) + suffix;
    F64 output64 = 0;
    ASSERT_EQ(Fw::StringUtils::SUCCESSFUL_CONVERSION,
              Fw::StringUtils::string_to_number(text.c_str(), text.size() + 1, output64, &next));
    ASSERT_EQ(value64, output64) << "text '" << text << "'";
    ASSERT_EQ(text.c_str() + strlen(number), next);
    ASSERT_EQ(Fw::StringUtils::SUCCESSFUL_CONVERSION,
              Fw::StringUtils::string_to_number(text.c_str(), text.size() + 1, output64, nullptr));

    // 9 significant digits identify an F32 exactly
    (void)snprintf(number, sizeof number, "%.9g", static_cast<F64>(value32));
    text = std::string(number) + suffix;
    F32 output32 = 0;
    ASSERT_EQ(Fw::StringUtils::SUCCESSFUL_CONVERSION,
              Fw::StringUtils::string_to_number(text.c_str(), text.size() + 1, output32, &next));
    ASSERT_EQ(value32, output32) << "text '" << text << "'";
    ASSERT_EQ(text.c_str() + strlen(number), next);
    ASSERT_EQ(Fw::StringUtils::SUCCESSFUL_CONVERSION,
              Fw::StringUtils::string_to_number(text.c_str(), text.size() + 1, output32, nullptr));
}

bool StringToNumberRulesTester::Convert__FloatOutOfRange__precondition() const {
    return true;
}

void StringToNumberRulesTester::Convert__FloatOutOfRange__action() {
    // An exponent beyond the largest F64 exponent; a smaller one beyond only the largest F32 exponent
    const std::string mantissa = (STest::Pick::lowerUpper(0, 1) == 1) ? "-" : "";
    const std::string tooBigFor64 = mantissa + "1e" + std::to_string(STest::Pick::lowerUpper(400, 999));
    const std::string tooBigFor32 = mantissa + "1e" + std::to_string(STest::Pick::lowerUpper(40, 300));
    char* next = nullptr;
    F64 output64 = 0;
    F32 output32 = 0;
    ASSERT_EQ(Fw::StringUtils::INVALID_RANGE,
              Fw::StringUtils::string_to_number(tooBigFor64.c_str(), tooBigFor64.size() + 1, output64, &next));
    ASSERT_EQ(tooBigFor64.c_str() + tooBigFor64.size(), next);
    ASSERT_EQ(Fw::StringUtils::INVALID_RANGE,
              Fw::StringUtils::string_to_number(tooBigFor64.c_str(), tooBigFor64.size() + 1, output32, &next));
    ASSERT_EQ(Fw::StringUtils::INVALID_RANGE,
              Fw::StringUtils::string_to_number(tooBigFor32.c_str(), tooBigFor32.size() + 1, output32, &next));
    ASSERT_EQ(tooBigFor32.c_str() + tooBigFor32.size(), next);
    // The smaller exponent is still a valid F64
    ASSERT_EQ(Fw::StringUtils::SUCCESSFUL_CONVERSION,
              Fw::StringUtils::string_to_number(tooBigFor32.c_str(), tooBigFor32.size() + 1, output64, &next));
}

bool StringToNumberRulesTester::Convert__NotANumber__precondition() const {
    return true;
}

void StringToNumberRulesTester::Convert__NotANumber__action() {
    const char* const texts[] = {"", " ", "!", "-", "+", "--1", "- 1", "!12", ",", "\n"};
    const std::string text = texts[STest::Pick::lowerUpper(0, FW_NUM_ARRAY_ELEMENTS(texts) - 1)];
    const U8 base = (STest::Pick::lowerUpper(0, 1) == 1) ? 0 : static_cast<U8>(STest::Pick::lowerUpper(2, 36));
    const FwSizeType size = text.size() + 1;
#define X(TYPE)                                                                                \
    {                                                                                          \
        TYPE output = 0;                                                                       \
        char* next = const_cast<char*>(DIGITS);                                                \
        ASSERT_EQ(Fw::StringUtils::INVALID_NUMBER,                                             \
                  Fw::StringUtils::string_to_number(text.c_str(), size, output, &next, base)); \
        ASSERT_EQ(nullptr, next);                                                              \
    }
    STRING_TO_NUMBER_INTEGERS(X)
#undef X
    this->checkRefused(text.c_str(), size, base);
}

bool StringToNumberRulesTester::Convert__RejectedInput__precondition() const {
    return true;
}

void StringToNumberRulesTester::Convert__RejectedInput__action() {
    // Only "not successful, no next pointer" is asserted for a rejected argument
    const std::string text = digitsOf(pickMagnitude(), 10);
    switch (STest::Pick::lowerUpper(0, 2)) {
        case 0:
            // No text at all
            this->checkRefused(nullptr, STest::Pick::lowerUpper(0, 32), 0);
            break;
        case 1:
            // A base that is neither 0 nor 2 through 36
            this->checkRefused(
                text.c_str(), text.size() + 1,
                (STest::Pick::lowerUpper(0, 3) == 0) ? 1 : static_cast<U8>(STest::Pick::lowerUpper(37, 255)));
            break;
        default:
            // No terminator inside the stated size
            this->checkRefused(text.c_str(), STest::Pick::lowerUpper(0, static_cast<U32>(text.size())), 0);
            break;
    }
}

}  // namespace

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

TEST(StringToNumberRules, Random) {
    STest::Random::seed();
    StringToNumberRulesTester tester;
    tester.runRandomScenario(20000);
}

TEST(StringToNumberRules, Limits) {
    // The largest and smallest value of every type convert exactly; one past them does not
#define X(TYPE)                                                                                       \
    {                                                                                                 \
        TYPE output = 0;                                                                              \
        const std::string max = std::to_string(std::numeric_limits<TYPE>::max());                     \
        const std::string min = std::to_string(std::numeric_limits<TYPE>::min());                     \
        ASSERT_EQ(Fw::StringUtils::SUCCESSFUL_CONVERSION,                                             \
                  Fw::StringUtils::string_to_number(max.c_str(), max.size() + 1, output, nullptr));   \
        ASSERT_EQ(std::numeric_limits<TYPE>::max(), output);                                          \
        ASSERT_EQ(Fw::StringUtils::SUCCESSFUL_CONVERSION,                                             \
                  Fw::StringUtils::string_to_number(min.c_str(), min.size() + 1, output, nullptr));   \
        ASSERT_EQ(std::numeric_limits<TYPE>::min(), output);                                          \
        const std::string over = max + "0";                                                           \
        ASSERT_EQ(Fw::StringUtils::INVALID_RANGE,                                                     \
                  Fw::StringUtils::string_to_number(over.c_str(), over.size() + 1, output, nullptr)); \
        ASSERT_EQ(std::numeric_limits<TYPE>::max(), output);                                          \
    }
    STRING_TO_NUMBER_INTEGERS(X)
#undef X
}

// A negative number is below the range of every unsigned type
template <typename T>
void checkNegativeUnsigned() {
    // The last two wrap to 1 and overflow in strtoull
    const char* const texts[] = {"-1", " \t-1", "-0x1", "-18446744073709551615", "-99999999999999999999"};
    for (const char* const text : texts) {
        T output = 5;
        char* next = nullptr;
        EXPECT_EQ(Fw::StringUtils::INVALID_RANGE,
                  Fw::StringUtils::string_to_number(text, strlen(text) + 1, output, &next))
            << "text '" << text << "'";
        EXPECT_EQ(std::numeric_limits<T>::min(), output) << "text '" << text << "'";
        EXPECT_EQ(text + strlen(text), next) << "text '" << text << "'";
    }
    // Negative zero is zero, and a sign after the number is not part of it
    T output = 5;
    EXPECT_EQ(Fw::StringUtils::SUCCESSFUL_CONVERSION, Fw::StringUtils::string_to_number("-0", 3, output, nullptr));
    EXPECT_EQ(0U, output);
    EXPECT_EQ(Fw::StringUtils::SUCCESSFUL_CONVERSION, Fw::StringUtils::string_to_number("12-3", 5, output, nullptr));
    EXPECT_EQ(12U, output);
}

TEST(StringToNumberRules, NegativeUnsigned) {
    checkNegativeUnsigned<U8>();
    checkNegativeUnsigned<U16>();
    checkNegativeUnsigned<U32>();
    checkNegativeUnsigned<U64>();
}

// Each input error keeps its own status and clears the next pointer (nasa/fprime#6501)
template <typename T>
void checkInputErrorStatuses() {
    T output = 0;
    char* next = const_cast<char*>(DIGITS);
    ASSERT_EQ(Fw::StringUtils::NULL_INPUT, Fw::StringUtils::string_to_number(nullptr, 10, output, &next, 10));
    ASSERT_EQ(nullptr, next);
    next = const_cast<char*>(DIGITS);
    ASSERT_EQ(Fw::StringUtils::INVALID_BASE, Fw::StringUtils::string_to_number("12", 3, output, &next, 37));
    ASSERT_EQ(nullptr, next);
    next = const_cast<char*>(DIGITS);
    ASSERT_EQ(Fw::StringUtils::INVALID_BASE, Fw::StringUtils::string_to_number("12", 3, output, &next, 1));
    ASSERT_EQ(nullptr, next);
    next = const_cast<char*>(DIGITS);
    ASSERT_EQ(Fw::StringUtils::INVALID_STRING, Fw::StringUtils::string_to_number("123456", 3, output, &next, 10));
    ASSERT_EQ(nullptr, next);
}

TEST(StringToNumberRules, InputErrorStatuses) {
    checkInputErrorStatuses<U8>();
    checkInputErrorStatuses<I8>();
    checkInputErrorStatuses<U16>();
    checkInputErrorStatuses<I16>();
    checkInputErrorStatuses<U32>();
    checkInputErrorStatuses<I32>();
    checkInputErrorStatuses<U64>();
    checkInputErrorStatuses<I64>();
}
