// ======================================================================
// \title  MathUtilsTest.cpp
// \author lestarch-autobot
// \brief  cpp file for MathUtils unit tests
//
// \copyright
// Copyright (C) 2026 California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================

#include <gtest/gtest.h>
#include <Fw/FPrimeBasicTypes.hpp>
#include <Fw/Types/MathUtils.hpp>
#include <limits>

// Usable in constant expressions
static_assert(Fw::countLeadingZeros(static_cast<U32>(1)) == 31, "countLeadingZeros(U32) must be constexpr");
static_assert(Fw::countLeadingZeros(static_cast<U64>(1)) == 63, "countLeadingZeros(U64) must be constexpr");
static_assert(Fw::countLeadingZeros(static_cast<U8>(1)) == 7, "countLeadingZeros(U8) must be constexpr");
static_assert(Fw::Portable::countLeadingZeros<U32>(1) == 31, "Portable::countLeadingZeros must be constexpr");
static_assert(Fw::equalWithinEpsilon(1.0F, 1.0F), "equalWithinEpsilon(F32) must be constexpr");
static_assert(Fw::equalWithinEpsilon(1.0, 1.0), "equalWithinEpsilon(F64) must be constexpr");

TEST(MathUtilsTest, CountLeadingZerosU32Zero) {
    ASSERT_EQ(Fw::countLeadingZeros(static_cast<U32>(0)), 32U);
    ASSERT_EQ(Fw::Portable::countLeadingZeros<U32>(0), 32U);
}

TEST(MathUtilsTest, CountLeadingZerosU32EveryBit) {
    for (U32 bit = 0; bit < 32; ++bit) {
        const U32 single = static_cast<U32>(1) << bit;
        // Lower bits set below the most significant bit must not change the count
        const U32 filled = single | (single - 1);
        ASSERT_EQ(Fw::countLeadingZeros(single), 31 - bit) << "bit " << bit;
        ASSERT_EQ(Fw::countLeadingZeros(filled), 31 - bit) << "bit " << bit;
        ASSERT_EQ(Fw::Portable::countLeadingZeros<U32>(single), 31 - bit) << "bit " << bit;
        ASSERT_EQ(Fw::Portable::countLeadingZeros<U32>(filled), 31 - bit) << "bit " << bit;
    }
}

TEST(MathUtilsTest, CountLeadingZerosU64Zero) {
    ASSERT_EQ(Fw::countLeadingZeros(static_cast<U64>(0)), 64U);
    ASSERT_EQ(Fw::Portable::countLeadingZeros<U64>(0), 64U);
}

TEST(MathUtilsTest, CountLeadingZerosU64EveryBit) {
    for (U32 bit = 0; bit < 64; ++bit) {
        const U64 single = static_cast<U64>(1) << bit;
        const U64 filled = single | (single - 1);
        ASSERT_EQ(Fw::countLeadingZeros(single), 63 - bit) << "bit " << bit;
        ASSERT_EQ(Fw::countLeadingZeros(filled), 63 - bit) << "bit " << bit;
        ASSERT_EQ(Fw::Portable::countLeadingZeros<U64>(single), 63 - bit) << "bit " << bit;
        ASSERT_EQ(Fw::Portable::countLeadingZeros<U64>(filled), 63 - bit) << "bit " << bit;
    }
}

TEST(MathUtilsTest, CountLeadingZerosNarrowTypes) {
    ASSERT_EQ(Fw::countLeadingZeros(static_cast<U8>(0)), 8U);
    ASSERT_EQ(Fw::countLeadingZeros(static_cast<U8>(1)), 7U);
    ASSERT_EQ(Fw::countLeadingZeros(static_cast<U8>(0x80)), 0U);
    ASSERT_EQ(Fw::countLeadingZeros(static_cast<U16>(0)), 16U);
    ASSERT_EQ(Fw::countLeadingZeros(static_cast<U16>(0x0100)), 7U);
    ASSERT_EQ(Fw::countLeadingZeros(static_cast<U16>(0xFFFF)), 0U);
}

TEST(MathUtilsTest, CountLeadingZerosOtherUnsignedTypes) {
    const U32 longWidth = static_cast<U32>(std::numeric_limits<unsigned long>::digits);
    const U32 longLongWidth = static_cast<U32>(std::numeric_limits<unsigned long long>::digits);
    const U32 sizeWidth = static_cast<U32>(std::numeric_limits<FwSizeType>::digits);
    ASSERT_EQ(Fw::countLeadingZeros(0UL), longWidth);
    ASSERT_EQ(Fw::countLeadingZeros(1UL), longWidth - 1);
    ASSERT_EQ(Fw::countLeadingZeros(std::numeric_limits<unsigned long>::max()), 0U);
    ASSERT_EQ(Fw::countLeadingZeros(0ULL), longLongWidth);
    ASSERT_EQ(Fw::countLeadingZeros(1ULL), longLongWidth - 1);
    ASSERT_EQ(Fw::countLeadingZeros(std::numeric_limits<unsigned long long>::max()), 0U);
    ASSERT_EQ(Fw::countLeadingZeros(static_cast<FwSizeType>(0)), sizeWidth);
    ASSERT_EQ(Fw::countLeadingZeros(static_cast<FwSizeType>(1)), sizeWidth - 1);
}

TEST(MathUtilsTest, PortableCountLeadingZerosNarrowTypes) {
    ASSERT_EQ(Fw::Portable::countLeadingZeros<U8>(0), 8U);
    ASSERT_EQ(Fw::Portable::countLeadingZeros<U8>(1), 7U);
    ASSERT_EQ(Fw::Portable::countLeadingZeros<U8>(0x80), 0U);
    ASSERT_EQ(Fw::Portable::countLeadingZeros<U16>(0), 16U);
    ASSERT_EQ(Fw::Portable::countLeadingZeros<U16>(0x0100), 7U);
    ASSERT_EQ(Fw::Portable::countLeadingZeros<U16>(0xFFFF), 0U);
}

TEST(MathUtilsTest, EqualWithinEpsilonF32) {
    // Accumulated rounding error: not exactly equal, but equal within the default epsilon
    F32 sum = 0.0F;
    for (U32 i = 0; i < 10; ++i) {
        sum += 0.1F;
    }
    ASSERT_NE(sum, 1.0F);
    ASSERT_TRUE(Fw::equalWithinEpsilon(sum, 1.0F));
    ASSERT_TRUE(Fw::equalWithinEpsilon(1.0F, sum));

    // Explicit epsilon, both argument orders, boundary inclusive
    ASSERT_TRUE(Fw::equalWithinEpsilon(1.0F, 1.25F, 0.25F));
    ASSERT_TRUE(Fw::equalWithinEpsilon(1.25F, 1.0F, 0.25F));
    ASSERT_FALSE(Fw::equalWithinEpsilon(1.0F, 1.5F, 0.25F));
    ASSERT_FALSE(Fw::equalWithinEpsilon(1.5F, 1.0F, 0.25F));
    ASSERT_TRUE(Fw::equalWithinEpsilon(-0.125F, 0.125F, 0.25F));
    ASSERT_FALSE(Fw::equalWithinEpsilon(1.0F, 1.001F));

    // Zero and negative epsilon reduce to exact equality
    ASSERT_TRUE(Fw::equalWithinEpsilon(2.0F, 2.0F, 0.0F));
    ASSERT_FALSE(Fw::equalWithinEpsilon(sum, 1.0F, 0.0F));
    ASSERT_TRUE(Fw::equalWithinEpsilon(2.0F, 2.0F, -1.0F));
    ASSERT_FALSE(Fw::equalWithinEpsilon(2.0F, 2.5F, -1.0F));
    ASSERT_TRUE(Fw::equalWithinEpsilon(0.0F, -0.0F, 0.0F));
}

TEST(MathUtilsTest, EqualWithinEpsilonF32NonFinite) {
    const F32 nan = std::numeric_limits<F32>::quiet_NaN();
    const F32 inf = std::numeric_limits<F32>::infinity();
    const F32 max = std::numeric_limits<F32>::max();
    ASSERT_FALSE(Fw::equalWithinEpsilon(nan, nan));
    ASSERT_FALSE(Fw::equalWithinEpsilon(nan, 1.0F, inf));
    ASSERT_FALSE(Fw::equalWithinEpsilon(1.0F, nan, inf));
    ASSERT_FALSE(Fw::equalWithinEpsilon(1.0F, 1.5F, nan));
    ASSERT_TRUE(Fw::equalWithinEpsilon(1.0F, 1.0F, nan));
    ASSERT_TRUE(Fw::equalWithinEpsilon(inf, inf));
    ASSERT_TRUE(Fw::equalWithinEpsilon(-inf, -inf));
    ASSERT_FALSE(Fw::equalWithinEpsilon(inf, -inf, max));
    ASSERT_FALSE(Fw::equalWithinEpsilon(inf, max, max));
    // The difference overflows to infinity
    ASSERT_FALSE(Fw::equalWithinEpsilon(max, -max, max));
    // An infinite epsilon accepts every pair without a NaN
    ASSERT_TRUE(Fw::equalWithinEpsilon(max, -max, inf));
    ASSERT_TRUE(Fw::equalWithinEpsilon(inf, 1.0F, inf));
    ASSERT_TRUE(Fw::equalWithinEpsilon(inf, -inf, inf));
    ASSERT_FALSE(Fw::equalWithinEpsilon(nan, inf, inf));
}

TEST(MathUtilsTest, EqualWithinEpsilonF64) {
    const F64 sum = 0.1 + 0.2;
    ASSERT_NE(sum, 0.3);
    ASSERT_TRUE(Fw::equalWithinEpsilon(sum, 0.3));
    ASSERT_TRUE(Fw::equalWithinEpsilon(0.3, sum));

    ASSERT_TRUE(Fw::equalWithinEpsilon(1.0, 1.25, 0.25));
    ASSERT_TRUE(Fw::equalWithinEpsilon(1.25, 1.0, 0.25));
    ASSERT_FALSE(Fw::equalWithinEpsilon(1.0, 1.5, 0.25));
    ASSERT_FALSE(Fw::equalWithinEpsilon(1.5, 1.0, 0.25));
    // A difference an F32 epsilon would accept is rejected by the F64 default
    ASSERT_FALSE(Fw::equalWithinEpsilon(1.0, 1.0 + 1e-9));

    ASSERT_FALSE(Fw::equalWithinEpsilon(sum, 0.3, 0.0));
    ASSERT_TRUE(Fw::equalWithinEpsilon(2.0, 2.0, -1.0));
    ASSERT_FALSE(Fw::equalWithinEpsilon(2.0, 2.5, -1.0));
}

TEST(MathUtilsTest, EqualWithinEpsilonF64NonFinite) {
    const F64 nan = std::numeric_limits<F64>::quiet_NaN();
    const F64 inf = std::numeric_limits<F64>::infinity();
    const F64 max = std::numeric_limits<F64>::max();
    ASSERT_FALSE(Fw::equalWithinEpsilon(nan, nan));
    ASSERT_FALSE(Fw::equalWithinEpsilon(nan, 1.0, inf));
    ASSERT_FALSE(Fw::equalWithinEpsilon(1.0, 1.5, nan));
    ASSERT_TRUE(Fw::equalWithinEpsilon(inf, inf));
    ASSERT_FALSE(Fw::equalWithinEpsilon(inf, -inf, max));
    ASSERT_FALSE(Fw::equalWithinEpsilon(max, -max, max));
    // An infinite epsilon accepts every pair without a NaN
    ASSERT_TRUE(Fw::equalWithinEpsilon(max, -max, inf));
    ASSERT_TRUE(Fw::equalWithinEpsilon(inf, 1.0, inf));
    ASSERT_TRUE(Fw::equalWithinEpsilon(inf, -inf, inf));
    ASSERT_FALSE(Fw::equalWithinEpsilon(nan, inf, inf));
}
