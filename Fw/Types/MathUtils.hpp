// ======================================================================
// \title  MathUtils.hpp
// \author lestarch-autobot
// \brief  hpp file for general-purpose numerical helper functions
//
// \description
//   Floating point comparison within an epsilon, and count-leading-zeros
//   helpers for C++14 environments where std::countl_zero (C++20) is not
//   available.
//
// \copyright
// Copyright (C) 2026 California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================

#ifndef Fw_MathUtils_HPP
#define Fw_MathUtils_HPP

#include <Fw/Types/BasicTypes.hpp>
#include <limits>

namespace Fw {

namespace Portable {

//! \brief Count leading zero bits using standard C++ only
//!
//! Used by Fw::countLeadingZeros when no compiler builtin is available.
//!
//! \tparam T unsigned integer type
//! \param value value to inspect
//! \return number of zero bits above the most significant set bit; the bit width of T when value is 0
template <typename T>
constexpr U32 countLeadingZeros(T value) {
    static_assert(std::numeric_limits<T>::is_integer && !std::numeric_limits<T>::is_signed,
                  "countLeadingZeros requires an unsigned integer type");
    const U32 width = static_cast<U32>(std::numeric_limits<T>::digits);
    U32 count = 0;
    for (T mask = static_cast<T>(static_cast<T>(1) << (width - 1)); (count < width) && ((value & mask) == 0);
         mask = static_cast<T>(mask >> 1)) {
        ++count;
    }
    return count;
}

}  // namespace Portable

//! \brief Count the leading zero bits of an unsigned integer
//!
//! Uses the compiler builtin where available and Fw::Portable::countLeadingZeros otherwise.
//!
//! \tparam T unsigned integer type (deduced from the argument)
//! \param value value to inspect
//! \return number of zero bits above the most significant set bit; the bit width of T when value is 0
template <typename T>
constexpr U32 countLeadingZeros(T value) {
    static_assert(std::numeric_limits<T>::is_integer && !std::numeric_limits<T>::is_signed,
                  "countLeadingZeros requires an unsigned integer type");
#if defined(__GNUC__) || defined(__clang__)
    const U32 width = static_cast<U32>(std::numeric_limits<T>::digits);
    const U32 longWidth = static_cast<U32>(std::numeric_limits<unsigned long>::digits);
    const U32 longLongWidth = static_cast<U32>(std::numeric_limits<unsigned long long>::digits);
    static_assert(std::numeric_limits<T>::digits <= std::numeric_limits<unsigned long long>::digits,
                  "countLeadingZeros supports types no wider than unsigned long long");
    // The builtins are undefined for 0 and count within their own width, which may exceed that of T
    if (value == 0) {
        return width;
    }
    if (width <= longWidth) {
        return static_cast<U32>(__builtin_clzl(static_cast<unsigned long>(value))) - (longWidth - width);
    }
    return static_cast<U32>(__builtin_clzll(static_cast<unsigned long long>(value))) - (longLongWidth - width);
#else
    return Portable::countLeadingZeros<T>(value);
#endif
}

//! \brief Check that two F32 values are equal within an epsilon
//!
//! The comparison is absolute: the values are equal when they compare equal or when |a - b| <= epsilon.
//! NaN is equal to nothing. A negative or NaN epsilon reduces the check to exact equality.
//! An infinite epsilon accepts any two values that are not NaN, including infinities of opposite sign.
//!
//! \param a first value
//! \param b second value
//! \param epsilon largest accepted absolute difference (default: std::numeric_limits<F32>::epsilon())
//! \return true when a and b are equal within epsilon, false otherwise
constexpr bool equalWithinEpsilon(F32 a, F32 b, F32 epsilon = std::numeric_limits<F32>::epsilon()) {
    return (a == b) || (((a > b) ? (a - b) : (b - a)) <= epsilon);
}

//! \brief Check that two F64 values are equal within an epsilon
//!
//! The comparison is absolute: the values are equal when they compare equal or when |a - b| <= epsilon.
//! NaN is equal to nothing. A negative or NaN epsilon reduces the check to exact equality.
//! An infinite epsilon accepts any two values that are not NaN, including infinities of opposite sign.
//!
//! \param a first value
//! \param b second value
//! \param epsilon largest accepted absolute difference (default: std::numeric_limits<F64>::epsilon())
//! \return true when a and b are equal within epsilon, false otherwise
constexpr bool equalWithinEpsilon(F64 a, F64 b, F64 epsilon = std::numeric_limits<F64>::epsilon()) {
    return (a == b) || (((a > b) ? (a - b) : (b - a)) <= epsilon);
}

}  // namespace Fw

#endif
