// ======================================================================
// \title Os/test/ut/rawtime/RawTimeRules.cpp
// \brief rule implementations for common testing of RawTime
// ======================================================================

#include "RawTimeRules.hpp"
#include "Fw/Buffer/Buffer.hpp"
#include "RulesHeaders.hpp"
#include "STest/Pick/Pick.hpp"

// ------------------------------------------------------------------------------------------------------
// Rule SelfDiffIsZero
// ------------------------------------------------------------------------------------------------------
Os::Test::RawTime::Tester::SelfDiffIsZero::SelfDiffIsZero()
    : STest::Rule<Os::Test::RawTime::Tester>("SelfDiffIsZero") {}

bool Os::Test::RawTime::Tester::SelfDiffIsZero::precondition(const Os::Test::RawTime::Tester& state) {
    return true;
}

void Os::Test::RawTime::Tester::SelfDiffIsZero::action(Os::Test::RawTime::Tester& state) {
    U32 result;
    FwIndexType index = state.pick_random_index();
    Os::Test::RawTimeUnderTest& raw_time = state.m_times[index];
    Os::Test::RawTimeUnderTest::Status status = raw_time.getDiffUsec(raw_time, result);
    ASSERT_EQ(status, Os::Test::RawTimeUnderTest::Status::OP_OK);
    ASSERT_EQ(result, 0);
}

// ------------------------------------------------------------------------------------------------------
// Rule Now
// ------------------------------------------------------------------------------------------------------
Os::Test::RawTime::Tester::Now::Now() : STest::Rule<Os::Test::RawTime::Tester>("Now") {}

bool Os::Test::RawTime::Tester::Now::precondition(const Os::Test::RawTime::Tester& state) {
    return true;
}

void Os::Test::RawTime::Tester::Now::action(Os::Test::RawTime::Tester& state) {
    FwIndexType index = state.pick_random_index();
    Os::Test::RawTimeUnderTest& raw_time_under_test = state.m_times[index];

    auto lower_time = std::chrono::system_clock::now();
    Os::Test::RawTimeUnderTest::Status status = raw_time_under_test.now();
    auto upper_time = std::chrono::system_clock::now();
    ASSERT_EQ(status, Os::Test::RawTimeUnderTest::Status::OP_OK);
    // Assert that the RawTime now() call returned a time between lower_time and upper_time,
    // and update the shadow time accordingly. This helper is platform-specific and must be implemented
    // by the OSAL implementor.
    Os::Test::RawTime::assert_and_update_now(raw_time_under_test, lower_time, upper_time, state.m_shadow_times[index]);
}

// ------------------------------------------------------------------------------------------------------
// Rule GetTimeDiffU32
// ------------------------------------------------------------------------------------------------------
Os::Test::RawTime::Tester::GetTimeDiffU32::GetTimeDiffU32()
    : STest::Rule<Os::Test::RawTime::Tester>("GetTimeDiffU32") {}

bool Os::Test::RawTime::Tester::GetTimeDiffU32::precondition(const Os::Test::RawTime::Tester& state) {
    return true;
}

void Os::Test::RawTime::Tester::GetTimeDiffU32::action(Os::Test::RawTime::Tester& state) {
    U32 result;
    FwIndexType index1 = state.pick_random_index();
    FwIndexType index2 = state.pick_random_index();

    Os::Test::RawTimeUnderTest::Status status = state.m_times[index1].getDiffUsec(state.m_times[index2], result);
    U32 shadow_result = state.shadow_getDiffUsec(state.m_shadow_times[index1], state.m_shadow_times[index2]);
    ASSERT_EQ(status, Os::Test::RawTimeUnderTest::Status::OP_OK);

    U32 result_diff = result - shadow_result;
    ASSERT_TRUE(result_diff == 0) << "Difference between results: " << result_diff << " microseconds";
}

// ------------------------------------------------------------------------------------------------------
// Rule GetTimeInterval
// ------------------------------------------------------------------------------------------------------
Os::Test::RawTime::Tester::GetTimeInterval::GetTimeInterval()
    : STest::Rule<Os::Test::RawTime::Tester>("GetTimeInterval") {}

bool Os::Test::RawTime::Tester::GetTimeInterval::precondition(const Os::Test::RawTime::Tester& state) {
    return true;
}

void Os::Test::RawTime::Tester::GetTimeInterval::action(Os::Test::RawTime::Tester& state) {
    Fw::TimeInterval measured_interval;
    FwIndexType index1 = state.pick_random_index();
    FwIndexType index2 = state.pick_random_index();

    Os::Test::RawTimeUnderTest::Status status =
        state.m_times[index1].getTimeInterval(state.m_times[index2], measured_interval);
    ASSERT_EQ(status, Os::Test::RawTimeUnderTest::Status::OP_OK);

    // Get shadow interval and validate
    Fw::TimeInterval shadow_interval;
    state.shadow_getTimeInterval(index1, index2, shadow_interval);
    Fw::TimeInterval result = Fw::TimeInterval::sub(shadow_interval, measured_interval);
    ASSERT_TRUE(result == Fw::TimeInterval(0, 0)) << "Interval difference: " << result;
}

// ------------------------------------------------------------------------------------------------------
// Rule Serialization
// ------------------------------------------------------------------------------------------------------
Os::Test::RawTime::Tester::Serialization::Serialization() : STest::Rule<Os::Test::RawTime::Tester>("Serialization") {}

bool Os::Test::RawTime::Tester::Serialization::precondition(const Os::Test::RawTime::Tester& state) {
    return true;
}

void Os::Test::RawTime::Tester::Serialization::action(Os::Test::RawTime::Tester& state) {
    // In this test, we:
    //    1. Serialize a RawTime object in a buffer
    //    2. Deserialize the buffer into a new (stack-allocated) RawTime object
    //    3. Compare the deserialized RawTime object with the original RawTime object
    U8 data[Os::Test::RawTimeUnderTest::SERIALIZED_SIZE] = {0};
    Fw::Buffer buffer(data, sizeof(data));

    FwIndexType index = state.pick_random_index();

    auto serializer = buffer.getSerializer();

    state.m_times[index].serializeTo(serializer);

    auto deserializer = buffer.getDeserializer();

    Os::Test::RawTimeUnderTest raw_time;
    raw_time.deserializeFrom(deserializer);

    // We make sure that serialization and deserialization are successful by deserializing
    // into a new Os::Test::RawTimeUnderTest object and comparing the difference between the original RawTime
    // test and the deserialized RawTime
    U32 result = 1;  // initialize to non-zero value to ensure result is set by getDiffUsec
    Os::Test::RawTimeUnderTest::Status status = state.m_times[index].getDiffUsec(raw_time, result);
    ASSERT_EQ(status, Os::Test::RawTimeUnderTest::Status::OP_OK);
    // We expect the result to be 0 since the deserialized RawTime should be the same as the original
    ASSERT_EQ(result, 0) << "Serialization test failed";
}

// ------------------------------------------------------------------------------------------------------
// Rule DiffU32Overflow
// ------------------------------------------------------------------------------------------------------
Os::Test::RawTime::Tester::DiffU32Overflow::DiffU32Overflow()
    : STest::Rule<Os::Test::RawTime::Tester>("DiffU32Overflow") {}

bool Os::Test::RawTime::Tester::DiffU32Overflow::precondition(const Os::Test::RawTime::Tester& state) {
    return true;
}

void Os::Test::RawTime::Tester::DiffU32Overflow::action(Os::Test::RawTime::Tester& state) {
    U32 result;
    Os::Test::RawTimeUnderTest zero_time;  // uninitialized time object is zero

    FwIndexType index = state.pick_random_index();
    Os::Test::RawTimeUnderTest& now_time = state.m_times[index];

    Os::Test::RawTimeUnderTest::Status status = zero_time.getDiffUsec(now_time, result);
    ASSERT_EQ(status, Os::Test::RawTimeUnderTest::Status::OP_OVERFLOW);
}

// ------------------------------------------------------------------------------------------------------
// Rule Operators: test equality and assignment operators of RawTime
// ------------------------------------------------------------------------------------------------------
Os::Test::RawTime::Tester::Operators::Operators() : STest::Rule<Os::Test::RawTime::Tester>("Operators") {}

bool Os::Test::RawTime::Tester::Operators::precondition(const Os::Test::RawTime::Tester& state) {
    return true;
}

void Os::Test::RawTime::Tester::Operators::action(Os::Test::RawTime::Tester& state) {
    Os::Test::RawTimeUnderTest lhs_time;  // uninitialized time object is zero

    FwIndexType index = state.pick_random_index();
    Os::Test::RawTimeUnderTest& rhs_time = state.m_times[index];

    // All state.m_times are set at constructions so should be non-zero
    ASSERT_FALSE(lhs_time == rhs_time);

    lhs_time = rhs_time;  // test copy assignment operator

    ASSERT_TRUE(lhs_time == rhs_time) << "Copy assignment operator failed";
}
