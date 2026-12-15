#ifndef FW_TIME_CONSTANTS_HPP
#define FW_TIME_CONSTANTS_HPP

#include <Fw/FPrimeBasicTypes.hpp>

namespace Fw {
namespace TimeConstants {

//! Microseconds in one second
constexpr U32 USECONDS_PER_SECOND = 1000000;

//! Largest value of the microseconds field of a normalized time
constexpr U32 MAX_USECONDS = USECONDS_PER_SECOND - 1;

}  // namespace TimeConstants
}  // namespace Fw

#endif
