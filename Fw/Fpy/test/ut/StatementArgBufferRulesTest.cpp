// ======================================================================
// \title  StatementArgBufferRulesTest.cpp
// \brief  Black-box, rules-based tests for Fw::StatementArgBuffer
//
// The buffer is driven only through its public interface. Expected
// contents are kept in a shadow vector.
// ======================================================================

#include <gtest/gtest.h>
#include <Fw/Fpy/StatementArgBuffer.hpp>
#include <Fw/Types/String.hpp>
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "STest/Pick/Pick.hpp"
#include "STest/Random/Random.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "TestUtils/RuleBasedTesting.hpp"

// The deprecated getBuffCapacity() is still public interface, so it is still tested
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"

namespace {

class StatementArgBufferRulesTester {
  public:
    // ----------------------------------------------------------------------
    // Rules (group: Args)
    // ----------------------------------------------------------------------

    //! Replace the buffer with one constructed from random bytes
    FW_RBT_DEFINE_RULE(StatementArgBufferRulesTester, Args, Construct);

    //! Copy-construct and assign the buffer: copies are equal and independent
    FW_RBT_DEFINE_RULE(StatementArgBufferRulesTester, Args, Copy);

    //! Compare against a buffer that differs in one byte or in length
    FW_RBT_DEFINE_RULE(StatementArgBufferRulesTester, Args, CompareDifferent);

    //! Describe the buffer as text
    FW_RBT_DEFINE_RULE(StatementArgBufferRulesTester, Args, ToString);

  public:
    //! Apply the Args rules in a random order
    void runRandomScenario(U32 steps) {
        Args__Construct construct;
        Args__Copy copy;
        Args__CompareDifferent compareDifferent;
        Args__ToString toString;
        STest::Rule<StatementArgBufferRulesTester>* rules[] = {&construct, &copy, &compareDifferent, &toString};
        STest::RandomScenario<StatementArgBufferRulesTester> random("Random Args rules", rules,
                                                                    FW_NUM_ARRAY_ELEMENTS(rules));
        STest::BoundedScenario<StatementArgBufferRulesTester> bounded("Bounded random Args rules", random, steps);
        const U32 applied = bounded.run(*this);
        ASSERT_EQ(steps, applied);
    }

  private:
    //! Check a buffer against the expected bytes
    void check(const Fw::StatementArgBuffer& buffer) const {
        ASSERT_EQ(this->m_expected.size(), buffer.getSize());
        ASSERT_TRUE(std::equal(this->m_expected.begin(), this->m_expected.end(), buffer.getBuffAddr()));
        ASSERT_EQ(static_cast<FwSizeType>(FW_STATEMENT_ARG_BUFFER_MAX_SIZE), buffer.getCapacity());
        ASSERT_EQ(static_cast<FwSizeType>(FW_STATEMENT_ARG_BUFFER_MAX_SIZE), buffer.getBuffCapacity());
    }

  private:
    Fw::StatementArgBuffer m_buffer;  //!< Buffer under test; starts empty
    std::vector<U8> m_expected;       //!< Bytes the buffer is expected to hold
};

bool StatementArgBufferRulesTester::Args__Construct__precondition() const {
    return true;
}

void StatementArgBufferRulesTester::Args__Construct__action() {
    U8 bytes[FW_STATEMENT_ARG_BUFFER_MAX_SIZE];
    const FwSizeType size = STest::Pick::lowerUpper(0, sizeof bytes);
    for (U8& byte : bytes) {
        byte = static_cast<U8>(STest::Pick::any());
    }
    this->m_expected.assign(bytes, bytes + size);
    this->m_buffer = Fw::StatementArgBuffer(bytes, size);
    this->check(this->m_buffer);
}

bool StatementArgBufferRulesTester::Args__Copy__precondition() const {
    return true;
}

void StatementArgBufferRulesTester::Args__Copy__action() {
    Fw::StatementArgBuffer copied(this->m_buffer);
    Fw::StatementArgBuffer assigned;
    ASSERT_EQ(0U, assigned.getSize());
    assigned = this->m_buffer;
    // Assigning a buffer to itself changes nothing
    Fw::StatementArgBuffer& self = this->m_buffer;
    this->m_buffer = self;
    for (const Fw::StatementArgBuffer* buffer : {&copied, &assigned, &this->m_buffer}) {
        this->check(*buffer);
        ASSERT_TRUE(*buffer == this->m_buffer);
    }
    // Each buffer owns its storage
    ASSERT_NE(copied.getBuffAddr(), this->m_buffer.getBuffAddr());
    ASSERT_NE(assigned.getBuffAddr(), this->m_buffer.getBuffAddr());
}

bool StatementArgBufferRulesTester::Args__CompareDifferent__precondition() const {
    return true;
}

void StatementArgBufferRulesTester::Args__CompareDifferent__action() {
    std::vector<U8> bytes = this->m_expected;
    if (!bytes.empty() && (STest::Pick::lowerUpper(0, 1) == 1)) {
        // Same length, one byte different
        const std::size_t index = STest::Pick::lowerUpper(0, static_cast<U32>(bytes.size()) - 1);
        bytes[index] = static_cast<U8>(bytes[index] + STest::Pick::lowerUpper(1, 255));
    } else if (bytes.size() < FW_STATEMENT_ARG_BUFFER_MAX_SIZE) {
        // One byte longer
        bytes.push_back(0);
    } else {
        // One byte shorter
        bytes.pop_back();
    }
    U8 none = 0;
    const Fw::StatementArgBuffer other(bytes.empty() ? &none : bytes.data(), bytes.size());
    ASSERT_FALSE(other == this->m_buffer);
    ASSERT_FALSE(this->m_buffer == other);
}

bool StatementArgBufferRulesTester::Args__ToString__precondition() const {
    return true;
}

void StatementArgBufferRulesTester::Args__ToString__action() {
    Fw::String text;
    this->m_buffer.toString(text);
    // The text names the storage and the size
    char expected[64];
    (void)snprintf(expected, sizeof expected, "(data = %p, size = %zu)",
                   static_cast<const void*>(this->m_buffer.getBuffAddr()), this->m_expected.size());
    ASSERT_STREQ(expected, text.toChar());
}

}  // namespace

TEST(StatementArgBufferRules, Random) {
    STest::Random::seed();
    StatementArgBufferRulesTester tester;
    tester.runRandomScenario(20000);
}
