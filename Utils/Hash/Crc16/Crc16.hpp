// ======================================================================
// \title  Crc16.hpp
// \brief  CRC-16/CCITT-FALSE computed with a precomputed lookup table
// ======================================================================
#ifndef UTILS_HASH_CRC16_CRC16_HPP
#define UTILS_HASH_CRC16_CRC16_HPP

#include "Fw/FPrimeBasicTypes.hpp"

namespace Utils {

//! Initial value of a CRC-16/CCITT-FALSE calculation
constexpr U16 CRC16_CCITT_FALSE_INITIAL = 0xFFFF;

//! \brief update a CRC-16/CCITT-FALSE (also known as CRC-16/IBM-3740) with a buffer of data
//!
//! Polynomial 0x1021, most significant bit first, no final XOR. Start a calculation by passing
//! CRC16_CCITT_FALSE_INITIAL as crc; the returned value is both the running state and the
//! finished CRC. This is the Frame Error Control Field algorithm of the CCSDS data link protocols.
//!
//! \param data: data to add to the calculation; must not be nullptr
//! \param length: number of bytes in data
//! \param crc: CRC of the data processed so far
//! \return CRC updated with data
U16 crc16_ccitt_false_update(const U8* data, FwSizeType length, U16 crc);

}  // namespace Utils

#endif
