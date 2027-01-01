// ======================================================================
// \title  Crc16Test.cpp
// \brief  Unit tests for the CRC-16/CCITT-FALSE implementation
// ======================================================================
#include <Utils/Hash/Crc16/Crc16.hpp>
#include "STest/Pick/Pick.hpp"
#include "gtest/gtest.h"

namespace {

//! Bit-by-bit reference implementation, independent of the lookup table
U16 referenceCrc16(const U8* data, FwSizeType length, U16 crc) {
    for (FwSizeType i = 0; i < length; i++) {
        crc = static_cast<U16>(crc ^ (static_cast<U16>(data[i]) << 8));
        for (U32 bit = 0; bit < 8; bit++) {
            const bool carry = (crc & 0x8000) != 0;
            crc = static_cast<U16>(crc << 1);
            if (carry) {
                crc = static_cast<U16>(crc ^ 0x1021);
            }
        }
    }
    return crc;
}

}  // namespace

TEST(Crc16Test, testEmptyInput) {
    const U8 input[1] = {0};
    EXPECT_EQ(Utils::crc16_ccitt_false_update(input, 0, Utils::CRC16_CCITT_FALSE_INITIAL),
              Utils::CRC16_CCITT_FALSE_INITIAL);
    EXPECT_EQ(Utils::crc16_ccitt_false_update(input, 0, 0x1234), 0x1234);
}

// Published check value of CRC-16/IBM-3740 (CCITT-FALSE)
TEST(Crc16Test, testCheckValue) {
    const U8 input[] = "123456789";
    EXPECT_EQ(Utils::crc16_ccitt_false_update(input, sizeof(input) - 1, Utils::CRC16_CCITT_FALSE_INITIAL), 0x29B1);
}

// Exercises every lookup table entry from every high-byte state
TEST(Crc16Test, testEveryTableEntry) {
    for (U32 state = 0; state < 0x100; state++) {
        for (U32 value = 0; value < 0x100; value++) {
            const U8 input = static_cast<U8>(value);
            const U16 crc = static_cast<U16>((state << 8) | (0xFF - state));
            ASSERT_EQ(Utils::crc16_ccitt_false_update(&input, 1, crc), referenceCrc16(&input, 1, crc))
                << "state " << state << " value " << value;
        }
    }
}

TEST(Crc16Test, testRandomBuffers) {
    U8 input[1024] = {};
    for (U32 iteration = 0; iteration < 1000; iteration++) {
        const U32 length = STest::Pick::lowerUpper(0, sizeof(input));
        for (U32 i = 0; i < length; i++) {
            input[i] = static_cast<U8>(STest::Pick::lowerUpper(0, 0xFF));
        }
        const U16 expected = referenceCrc16(input, length, Utils::CRC16_CCITT_FALSE_INITIAL);
        ASSERT_EQ(Utils::crc16_ccitt_false_update(input, length, Utils::CRC16_CCITT_FALSE_INITIAL), expected);

        // Splitting the buffer at any point must not change the result
        const U32 split = STest::Pick::lowerUpper(0, length);
        const U16 first = Utils::crc16_ccitt_false_update(input, split, Utils::CRC16_CCITT_FALSE_INITIAL);
        ASSERT_EQ(Utils::crc16_ccitt_false_update(input + split, length - split, first), expected);
    }
}

// A frame followed by its big-endian CRC has a CRC of zero, as CCSDS receivers rely on
TEST(Crc16Test, testAppendedCrcYieldsZero) {
    U8 frame[66] = {};
    for (U32 i = 0; i < sizeof(frame) - 2; i++) {
        frame[i] = static_cast<U8>(i * 7 + 3);
    }
    const U16 crc = Utils::crc16_ccitt_false_update(frame, sizeof(frame) - 2, Utils::CRC16_CCITT_FALSE_INITIAL);
    frame[sizeof(frame) - 2] = static_cast<U8>(crc >> 8);
    frame[sizeof(frame) - 1] = static_cast<U8>(crc & 0xFF);
    EXPECT_EQ(Utils::crc16_ccitt_false_update(frame, sizeof(frame), Utils::CRC16_CCITT_FALSE_INITIAL), 0);
}

TEST(Crc16Test, testNullDataAsserts) {
    ASSERT_DEATH_IF_SUPPORTED(Utils::crc16_ccitt_false_update(nullptr, 1, Utils::CRC16_CCITT_FALSE_INITIAL), "");
}
