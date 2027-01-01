/**
 * Main.cpp:
 *
 * Setup the GTests for rules-based testing runs these tests.
 *
 *  Created on: May 23, 2019
 *      Author: mstarch
 */
#include <STest/Scenario/BoundedScenario.hpp>
#include <STest/Scenario/RandomScenario.hpp>
#include <STest/Scenario/Scenario.hpp>

#include <gtest/gtest.h>
#include <Fw/Test/UnitTest.hpp>
#include <Fw/Types/String.hpp>
#include <Utils/Types/test/ut/CircularBuffer/CircularRules.hpp>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>

#define STEP_COUNT 1000

/**
 * A random hopper for rules. Apply STEP_COUNT times.
 */
TEST(CircularBufferTests, RandomCircularTests) {
    F64 max_addr_mem = sizeof(FwSizeType) * 8.0;
    max_addr_mem = pow(2.0, max_addr_mem);
    // Ensure the maximum memory use is less that the max addressable memory
    F64 max_used_mem = static_cast<double>(STEP_COUNT) * static_cast<double>(MAX_BUFFER_SIZE);
    ASSERT_LT(max_used_mem, max_addr_mem);

    MockTypes::CircularState state;

    // Create rules, and assign them into the array
    Types::RandomizeRule randomize("Randomize");
    Types::SerializeOkRule serializeOk("SerializeOk");
    Types::SerializeOverflowRule serializeOverflow("serializeOverflow");
    Types::PeekOkRule peekOk("peekOk");
    Types::PeekBadRule peekBad("peekBad");
    Types::RotateOkRule rotateOk("rotateOk");
    Types::RotateBadRule rotateBad("rotateBad");
    Types::TrimOkRule trimOk("trimOk");
    Types::TrimBadRule trimBad("trimBad");

    // Setup a list of rules to choose from
    STest::Rule<MockTypes::CircularState>* rules[] = {
        &randomize, &serializeOk, &serializeOverflow, &peekOk, &peekBad, &rotateOk, &rotateBad, &trimOk, &trimBad};
    // Construct the random scenario and run it with the defined bounds
    STest::RandomScenario<MockTypes::CircularState> random("Random Rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));

    // Setup a bounded scenario to run rules a set number of times
    STest::BoundedScenario<MockTypes::CircularState> bounded("Bounded Random Rules Scenario", random, STEP_COUNT);
    // Run!
    const U32 numSteps = bounded.run(state);
    printf("Ran %u steps.\n", numSteps);
}

/**
 * Test that the most basic logging function works.
 */
TEST(CircularBufferTests, BasicSerializeTest) {
    // Setup and register state
    MockTypes::CircularState state;

    // Create rules, and assign them into the array
    Types::RandomizeRule randomGo("randomGo");
    Types::SerializeOkRule serializeOk("SerializeOk");
    randomGo.apply(state);
    serializeOk.apply(state);
}

/**
 * Test that the most basic circular overflow.
 */
TEST(CircularBufferTests, BasicOverflowTest) {
    // Setup state and fill it with garbage
    MockTypes::CircularState state;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, state.getTestBuffer().serialize(state.getBuffer(), state.getRandomSize()));
    state.setRemainingSize(0);

    // Create rules, and assign them into the array
    Types::RandomizeRule randomGo("randomGo", 1);
    Types::SerializeOverflowRule serializeOverflow("serializeOverflow");

    randomGo.apply(state);
    serializeOverflow.apply(state);
}

/**
 * Test that the most basic peeks work.
 */
TEST(CircularBufferTests, BasicPeekTest) {
    char peek_char = static_cast<char>(0x85);
    U8 peek_u8 = 0x95;
    U32 peek_u32 = 0xdeadc0de;
    U8 buffer[1024] = {};  // Clear out memory to appease valgrind
    // Setup all circular state
    MockTypes::CircularState state;
    state.addInfinite(reinterpret_cast<U8*>(&peek_char), sizeof(peek_char));
    state.getTestBuffer().serialize(reinterpret_cast<U8*>(&peek_char), sizeof(peek_char));
    state.addInfinite(&peek_u8, sizeof(peek_u8));
    state.getTestBuffer().serialize(&peek_u8, sizeof(peek_u8));
    for (FwSizeType i = sizeof(U32); i > 0; i--) {
        U8 byte = peek_u32 >> ((i - 1) * 8);
        state.addInfinite(&byte, sizeof(byte));
        state.getTestBuffer().serialize(&byte, sizeof(byte));
    }
    state.addInfinite(buffer, sizeof(buffer));
    state.getTestBuffer().serialize(buffer, sizeof(buffer));
    state.setRemainingSize(MAX_BUFFER_SIZE - 1030);
    // Run all peek variants
    Types::PeekOkRule peekOk("peekOk");
    state.setRandom(0, 0, 0);
    peekOk.apply(state);
    state.setRandom(0, 1, 1);
    peekOk.apply(state);
    state.setRandom(0, 2, 2);
    peekOk.apply(state);
    state.setRandom(sizeof(buffer), 3, 6);
    peekOk.apply(state);
}

/**
 * Test that the most basic bad-peeks work.
 */
TEST(CircularBufferTests, BasicPeekBadTest) {
    // Setup all circular state
    MockTypes::CircularState state;
    // Run all peek variants
    Types::PeekBadRule peekBad("peekBad");
    state.setRandom(0, 0, 0);
    peekBad.apply(state);
    state.setRandom(0, 1, 1);
    peekBad.apply(state);
    state.setRandom(0, 2, 2);
    peekBad.apply(state);
    state.setRandom(1024, 3, 6);
    peekBad.apply(state);
}

/**
 * Test that peeks are rejected when the size plus the offset exceeds the range of FwSizeType.
 */
TEST(CircularBufferTests, PeekOffsetOverflowTest) {
    const FwSizeType max_offset = std::numeric_limits<FwSizeType>::max();
    const U8 data[4] = {1, 2, 3, 4};
    U8 store[8];
    memset(store, 0xAA, sizeof(store));
    Types::CircularBuffer circular(store, sizeof(store));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, circular.serialize(data, sizeof(data)));

    char peek_char = 0x55;
    ASSERT_EQ(Fw::FW_DESERIALIZE_BUFFER_EMPTY, circular.peek(peek_char, max_offset));
    ASSERT_EQ(0x55, peek_char);

    U8 peek_u8 = 0x55;
    ASSERT_EQ(Fw::FW_DESERIALIZE_BUFFER_EMPTY, circular.peek(peek_u8, max_offset));
    ASSERT_EQ(0x55, peek_u8);

    U32 peek_u32 = 0x55555555;
    ASSERT_EQ(Fw::FW_DESERIALIZE_BUFFER_EMPTY, circular.peek(peek_u32, max_offset - (sizeof(U32) - 1)));
    ASSERT_EQ(0x55555555U, peek_u32);

    U8 peek_buffer[2] = {0x55, 0x55};
    ASSERT_EQ(Fw::FW_DESERIALIZE_BUFFER_EMPTY,
              circular.peek(peek_buffer, sizeof(peek_buffer), max_offset - (sizeof(peek_buffer) - 1)));
    ASSERT_EQ(0x55, peek_buffer[0]);
    ASSERT_EQ(0x55, peek_buffer[1]);

    U8 linear_store[2] = {0x55, 0x55};
    Fw::ExternalSerializeBuffer linear(linear_store, sizeof(linear_store));
    ASSERT_EQ(Fw::FW_DESERIALIZE_BUFFER_EMPTY,
              circular.peek(linear, sizeof(linear_store), max_offset - (sizeof(linear_store) - 1)));
    ASSERT_EQ(0x55, linear_store[0]);
    ASSERT_EQ(0x55, linear_store[1]);

    Fw::String peek_string("unchanged");
    ASSERT_EQ(Fw::FW_DESERIALIZE_BUFFER_EMPTY,
              circular.peek(static_cast<Fw::Serializable&>(peek_string), 2, max_offset - 1));
    ASSERT_STREQ("unchanged", peek_string.toChar());

    // The reference model rejects the same requests
    MockTypes::CircularState state;
    ASSERT_TRUE(state.addInfinite(data, sizeof(data)));
    U8* model_buffer = nullptr;
    ASSERT_FALSE(state.peek(model_buffer, sizeof(U8), max_offset));
    ASSERT_FALSE(state.peek(model_buffer, sizeof(peek_buffer), max_offset - (sizeof(peek_buffer) - 1)));
}

/**
 * Test the edges of the peek range check with a rotated head and data that wraps the store:
 * exact-fit peeks succeed, peeks one byte past the allocated data and wrapping offsets fail.
 */
TEST(CircularBufferTests, PeekRangeBoundaryTest) {
    const FwSizeType max_offset = std::numeric_limits<FwSizeType>::max();
    const U8 data[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    U8 store[8];
    memset(store, 0xAA, sizeof(store));
    Types::CircularBuffer circular(store, sizeof(store));
    // Head index 4, allocated size 6: logical bytes 5..10 wrap the end of the store
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, circular.serialize(data, 6));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, circular.rotate(4));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, circular.serialize(&data[6], 4));
    const FwSizeType allocated = circular.get_allocated_size();
    ASSERT_EQ(6U, allocated);

    char peek_char = 0x55;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, circular.peek(peek_char, allocated - 1));
    ASSERT_EQ(10, peek_char);
    ASSERT_EQ(Fw::FW_DESERIALIZE_BUFFER_EMPTY, circular.peek(peek_char, allocated));
    ASSERT_EQ(Fw::FW_DESERIALIZE_BUFFER_EMPTY, circular.peek(peek_char, max_offset));

    U8 peek_u8 = 0x55;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, circular.peek(peek_u8, allocated - 1));
    ASSERT_EQ(10, peek_u8);
    ASSERT_EQ(Fw::FW_DESERIALIZE_BUFFER_EMPTY, circular.peek(peek_u8, allocated));
    ASSERT_EQ(Fw::FW_DESERIALIZE_BUFFER_EMPTY, circular.peek(peek_u8, max_offset));

    U32 peek_u32 = 0x55555555;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, circular.peek(peek_u32, allocated - sizeof(U32)));
    ASSERT_EQ(0x0708090AU, peek_u32);
    ASSERT_EQ(Fw::FW_DESERIALIZE_BUFFER_EMPTY, circular.peek(peek_u32, allocated - sizeof(U32) + 1));
    ASSERT_EQ(Fw::FW_DESERIALIZE_BUFFER_EMPTY, circular.peek(peek_u32, max_offset - (sizeof(U32) - 1)));

    U8 peek_buffer[6] = {0x55, 0x55, 0x55, 0x55, 0x55, 0x55};
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, circular.peek(peek_buffer, allocated, 0));
    ASSERT_EQ(0, memcmp(peek_buffer, &data[4], sizeof(peek_buffer)));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, circular.peek(peek_buffer, 2, allocated - 2));
    ASSERT_EQ(9, peek_buffer[0]);
    ASSERT_EQ(10, peek_buffer[1]);
    ASSERT_EQ(Fw::FW_DESERIALIZE_BUFFER_EMPTY, circular.peek(peek_buffer, 2, allocated - 1));
    ASSERT_EQ(Fw::FW_DESERIALIZE_BUFFER_EMPTY, circular.peek(peek_buffer, allocated + 1, 0));
    ASSERT_EQ(Fw::FW_DESERIALIZE_BUFFER_EMPTY, circular.peek(peek_buffer, 2, max_offset - 1));
    // An empty peek at the end of the allocated data reads nothing and is accepted
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, circular.peek(peek_buffer, 0, allocated));
    ASSERT_EQ(Fw::FW_DESERIALIZE_BUFFER_EMPTY, circular.peek(peek_buffer, 0, allocated + 1));

    // The reference model agrees when its read position is not zero
    MockTypes::CircularState state;
    ASSERT_TRUE(state.addInfinite(data, sizeof(data)));
    ASSERT_TRUE(state.rotate(4));
    U8* model_buffer = nullptr;
    ASSERT_TRUE(state.peek(model_buffer, allocated, 0));
    ASSERT_EQ(5, model_buffer[0]);
    ASSERT_TRUE(state.peek(model_buffer, sizeof(U8), allocated - 1));
    ASSERT_EQ(10, model_buffer[0]);
    ASSERT_TRUE(state.peek(model_buffer, 0, allocated));
    ASSERT_FALSE(state.peek(model_buffer, sizeof(U8), allocated));
    ASSERT_FALSE(state.peek(model_buffer, 0, allocated + 1));
    ASSERT_FALSE(state.peek(model_buffer, 2, max_offset - 1));
}

/**
 * Test that the most basic rotate work.
 */
TEST(CircularBufferTests, BasicRotateTest) {
    // Setup and register state
    MockTypes::CircularState state;

    // Create rules, and assign them into the array
    Types::RandomizeRule randomGo("randomGo");
    Types::SerializeOkRule serializeOk("SerializeOk");
    Types::RotateOkRule rotateOk("rotateOk");
    randomGo.apply(state);
    serializeOk.apply(state);
    rotateOk.apply(state);
}

/**
 * Test that the most basic bad-rotate work.
 */
TEST(CircularBufferTests, BasicRotateBadTest) {
    // Setup all circular state
    MockTypes::CircularState state;
    // Run all peek variants
    Types::RotateBadRule rotateBad("rotateBad");
    rotateBad.apply(state);
}

/**
 * Test that the most basic trim work.
 */
TEST(CircularBufferTests, BasicTrimTest) {
    // Setup and register state
    MockTypes::CircularState state;

    // Create rules, and assign them into the array
    Types::RandomizeRule randomGo("randomGo");
    Types::SerializeOkRule serializeOk("SerializeOk");
    Types::TrimOkRule trimOk("trimOk");
    randomGo.apply(state);
    serializeOk.apply(state);
    trimOk.apply(state);
}

/**
 * Test that the most basic bad-trim work.
 */
TEST(CircularBufferTests, BasicTrimBadTest) {
    // Setup all circular state
    MockTypes::CircularState state;
    // Run trim bad rule
    Types::TrimBadRule trimBad("trimBad");
    trimBad.apply(state);
}

/**
 * Test boundary cases
 */
TEST(CircularBufferTests, BoundaryCases) {
    MockTypes::CircularState state;
    // Serialize an empty buffer
    state.setRandom(0, 0, 0);
    Types::SerializeOkRule serializeOk("serializeOk");
    serializeOk.apply(state);
    // Serialize a max size buffer
    state.setRandom(MAX_BUFFER_SIZE, 0, 0);
    serializeOk.apply(state);
}

int main(int argc, char* argv[]) {
    ::testing::InitGoogleTest(&argc, argv);
    STest::Random::seed();
    return RUN_ALL_TESTS();
}
