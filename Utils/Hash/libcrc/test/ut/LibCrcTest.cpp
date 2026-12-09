// Copyright 2026 California Institute of Technology
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// SPDX-License-Identifier: Apache-2.0

// Unit tests for the libcrc lookup tables used by Svc::Ccsds::Utils::CRC16.
//
// The tables in lib_crc.c are compile-time constants. Upstream lib_crc built them lazily on
// first use behind an unsynchronized flag, which was a data race when two threads computed a
// CRC for the first time. These tests recompute every entry with the original generator loops
// and compare against the emitted constants, so the tables cannot silently drift from the
// polynomials they represent. They also pin known-answer vectors for each algorithm.

#include <gtest/gtest.h>
#include <cstring>

extern "C" {
#include "Utils/Hash/libcrc/lib_crc.h"
}

namespace {

// Polynomials as defined in lib_crc.c
constexpr unsigned short P_16 = 0xA001;
constexpr unsigned short P_CCITT = 0x1021;
constexpr unsigned short P_DNP = 0xA6BC;
constexpr unsigned short P_KERMIT = 0x8408;

// Recompute the reflected (LSB-first) table used by CRC-16, CRC-DNP and CRC-KERMIT
void generateReflected(unsigned short poly, unsigned short out[256]) {
    for (int i = 0; i < 256; i++) {
        unsigned short crc = 0;
        unsigned short c = static_cast<unsigned short>(i);
        for (int j = 0; j < 8; j++) {
            if ((crc ^ c) & 0x0001) {
                crc = static_cast<unsigned short>((crc >> 1) ^ poly);
            } else {
                crc = static_cast<unsigned short>(crc >> 1);
            }
            c = static_cast<unsigned short>(c >> 1);
        }
        out[i] = crc;
    }
}

// Recompute the forward (MSB-first) table used by CRC-CCITT
void generateCcitt(unsigned short poly, unsigned short out[256]) {
    for (int i = 0; i < 256; i++) {
        unsigned short crc = 0;
        unsigned short c = static_cast<unsigned short>(static_cast<unsigned short>(i) << 8);
        for (int j = 0; j < 8; j++) {
            if ((crc ^ c) & 0x8000) {
                crc = static_cast<unsigned short>(static_cast<unsigned short>(crc << 1) ^ poly);
            } else {
                crc = static_cast<unsigned short>(crc << 1);
            }
            c = static_cast<unsigned short>(c << 1);
        }
        out[i] = crc;
    }
}

// Drive one algorithm over a byte string, one byte at a time
unsigned short crcOf(const char* data, unsigned short initial, unsigned short (*update)(unsigned short, char)) {
    unsigned short crc = initial;
    for (size_t i = 0; i < std::strlen(data); i++) {
        crc = update(crc, data[i]);
    }
    return crc;
}

}  // namespace

// The table behind update_crc_16 must match a fresh evaluation of the CRC-16 polynomial
TEST(LibCrcTest, TableMatchesCrc16Generator) {
    unsigned short expected[256];
    generateReflected(P_16, expected);
    for (int i = 0; i < 256; i++) {
        // update_crc_16 with a zero initial value on a single byte exposes table[b] directly
        const unsigned short crc = update_crc_16(0, static_cast<char>(i));
        ASSERT_EQ(expected[i], crc) << "table entry mismatch at index " << i;
    }
}

// The table behind update_crc_ccitt must match a fresh evaluation of the CRC-CCITT polynomial
TEST(LibCrcTest, TableMatchesCcittGenerator) {
    unsigned short expected[256];
    generateCcitt(P_CCITT, expected);
    for (int i = 0; i < 256; i++) {
        // With crc = 0 the update reduces to crc_tabccitt[b]
        const unsigned short crc = update_crc_ccitt(0, static_cast<char>(i));
        ASSERT_EQ(expected[i], crc) << "table entry mismatch at index " << i;
    }
}

// The table behind update_crc_kermit must match a fresh evaluation of the KERMIT polynomial
TEST(LibCrcTest, TableMatchesKermitGenerator) {
    unsigned short expected[256];
    generateReflected(P_KERMIT, expected);
    for (int i = 0; i < 256; i++) {
        const unsigned short crc = update_crc_kermit(0, static_cast<char>(i));
        ASSERT_EQ(expected[i], crc) << "table entry mismatch at index " << i;
    }
}

// The table behind update_crc_dnp must match a fresh evaluation of the DNP polynomial
TEST(LibCrcTest, TableMatchesDnpGenerator) {
    unsigned short expected[256];
    generateReflected(P_DNP, expected);
    for (int i = 0; i < 256; i++) {
        const unsigned short crc = update_crc_dnp(0, static_cast<char>(i));
        ASSERT_EQ(expected[i], crc) << "table entry mismatch at index " << i;
    }
}

// Known-answer vectors: the check value every CRC catalogue publishes for "123456789"
TEST(LibCrcTest, KnownAnswers) {
    EXPECT_EQ(0x29B1, crcOf("123456789", 0xFFFF, update_crc_ccitt)) << "CRC-CCITT (init 0xFFFF)";
    EXPECT_EQ(0xBB3D, crcOf("123456789", 0x0000, update_crc_16)) << "CRC-16 (init 0x0000)";
    EXPECT_EQ(0x2189, crcOf("123456789", 0x0000, update_crc_kermit)) << "CRC-KERMIT (init 0x0000)";
}

// The same input must always produce the same CRC, whatever the call pattern
TEST(LibCrcTest, RepeatedComputationIsStable) {
    for (int i = 0; i < 1000; i++) {
        EXPECT_EQ(0x29B1, crcOf("123456789", 0xFFFF, update_crc_ccitt));
    }
}
