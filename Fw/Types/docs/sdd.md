# Fw::Type Classes and Types

## 1. Introduction

The `Fw::Types` module acts as a source of definition for types used in the architecture and in implementation code. 
It is meant to provide aliases to built-in types as well as a number of base classes and helper classes.

## 2. Type Descriptions

### 2.1 PolyType

The PolyType class is a polymorphic class that can hold a number of different built-in types. 
The user of the class can assign one of the types in `BasicTypes.hpp` to an instance of the class, and the value and an indication of the type will be stored.
If an attempt is made to retrieve a value type other than the one stored, an `Fw::Assert` will be called.
`Fw::PolyType` is a subtype of `Fw::Serializable,` so it can be passed via ports.

### 2.2 MathUtils

`Fw/Types/MathUtils.hpp` is a header-only set of `constexpr` numerical helpers. None of them assert.

| Function | Description |
| -------- | ----------- |
| `Fw::equalWithinEpsilon(a, b, epsilon)` | Returns `true` when `a == b` or `\|a - b\| <= epsilon`. Overloaded for `F32` and `F64`; `epsilon` defaults to `std::numeric_limits<T>::epsilon()` of the argument type. |
| `Fw::countLeadingZeros(value)` | Returns the number of zero bits above the most significant set bit. Overloaded for `U32` and `U64`; returns the bit width (32 or 64) when `value` is 0. |
| `Fw::Portable::countLeadingZeros<T>(value)` | Standard C++ implementation of the above for any unsigned integer type `T`. |

Use `Fw::equalWithinEpsilon` instead of testing floating point values with `==`. The comparison is absolute, not
relative: the default epsilon is the spacing of values near 1.0, so callers comparing larger magnitudes must pass an
epsilon scaled to their data. NaN is equal to nothing, and a negative or NaN `epsilon` reduces the check to exact
equality. With a finite `epsilon` an infinity is equal only to itself; an infinite `epsilon` accepts any two values
that are not NaN, including infinities of opposite sign.

`Fw::countLeadingZeros` is the F Prime equivalent of C++20 `std::countl_zero`. It uses the `__builtin_clz` family on
GCC and Clang and falls back to `Fw::Portable::countLeadingZeros` on other compilers. Pass a `U32` or `U64` (cast
other integer types) so the overload is unambiguous.

## 3. Change Log

Date | Description
---- | -----------
6/24/2015 |  Initial Version
12/31/2026 |  Added MathUtils
