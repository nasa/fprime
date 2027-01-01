#include <Fw/FPrimeBasicTypes.hpp>
#include <Fw/Types/Assert.hpp>
#include <Fw/Types/ConstExternalString.hpp>
#include <Fw/Types/ExternalString.hpp>
#include <Fw/Types/InternalInterfaceString.hpp>
#include <Fw/Types/MallocAllocator.hpp>
#include <Fw/Types/ObjectName.hpp>
#include <Fw/Types/PolyType.hpp>
#include <Fw/Types/Serializable.hpp>
#include <Fw/Types/String.hpp>
#include <Fw/Types/StringTemplate.hpp>
#include <Os/IntervalTimer.hpp>
//
// Created by mstarch on 12/7/20.
//
#include <Fw/Types/StringUtils.hpp>
#include <cstring>

#include <cstdio>
#include <cstring>
#include <iostream>

#include <iostream>

#include <iostream>

#define DEBUG_VERBOSE 0

#include <gtest/gtest.h>
#include "LinearBufferBaseTester.hpp"

class SerializeTestBuffer : public Fw::LinearBufferBase {
  public:
    SerializeTestBuffer() : Fw::LinearBufferBase(m_testBuff, sizeof(m_testBuff)) {}

  private:
    U8 m_testBuff[255];
};

TEST(SerializationTest, SerializeSizeLeftStartsAtCapacity) {
    SerializeTestBuffer buff;

    ASSERT_EQ(buff.getCapacity(), buff.getSerializeSizeLeft());

    const U8 value = 0xAB;
    const Fw::SerializeStatus status = buff.serializeFrom(value);

    ASSERT_EQ(Fw::FW_SERIALIZE_OK, status);
    ASSERT_EQ(buff.getCapacity() - sizeof(value), buff.getSerializeSizeLeft());
}

TEST(SerializationTest, Serialization1) {
    printf("Testing Serialization code\n");

    SerializeTestBuffer buff;

#if DEBUG_VERBOSE
    printf("U8 Test\n");
#endif

    U8 u8t1 = 0xAB;
    U8 u8t2 = 0;
    U8* ptr = buff.getBuffAddr();

    Fw::SerializeStatus stat1;
    Fw::SerializeStatus stat2;

    // Test chars
    buff.resetSer();
    Fw::LinearBufferBaseTester::assertResetState(buff);

    Fw::LinearBufferBaseTester::verifyU8Serialization(buff, u8t1);
    ASSERT_EQ(0xAB, ptr[0]);  // Verify the actual byte value in the buffer

    Fw::LinearBufferBaseTester::verifyU8Deserialization(buff, u8t2, u8t1);

    ASSERT_EQ(u8t2, u8t1);

#if DEBUG_VERBOSE
    printf("Val: in: %d out: %d stat1: %d stat2: %d\n", u8t1, u8t2, stat1, stat2);
    printf("I8 Test\n");
#endif

    buff.resetSer();
    Fw::LinearBufferBaseTester::assertResetState(buff);

    I8 i8t1 = static_cast<I8>(0xFF);
    I8 i8t2 = 0;

    // Use the tester to verify I8 serialization
    Fw::LinearBufferBaseTester::verifyI8Serialization(buff, i8t1);
    ASSERT_EQ(0xFF, ptr[0]);  // Verify the actual byte value in the buffer

    // Use the tester to verify I8 deserialization
    Fw::LinearBufferBaseTester::verifyI8Deserialization(buff, i8t2, i8t1);

    ASSERT_EQ(i8t1, i8t2);

    buff.resetSer();
    Fw::LinearBufferBaseTester::assertResetState(buff);

    // double check negative numbers
    i8t1 = -100;
    i8t2 = 0;

    // Use the tester to verify I8 serialization with negative number
    Fw::LinearBufferBaseTester::verifyI8Serialization(buff, i8t1);

    // Use the tester to verify I8 deserialization with negative number
    Fw::LinearBufferBaseTester::verifyI8Deserialization(buff, i8t2, i8t1);

    ASSERT_EQ(i8t1, i8t2);

#if DEBUG_VERBOSE
    printf("Val: in: %d out: %d stat1: %d stat2: %d\n", i8t1, i8t2, stat1, stat2);
    printf("U16 Test\n");
#endif

    U16 u16t1 = 0xABCD;
    U16 u16t2 = 0;

    // Test shorts

    buff.resetSer();
    stat1 = buff.serializeFrom(u16t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    Fw::LinearBufferBaseTester::verifySerLocEq(buff, 2);
    ASSERT_EQ(0xAB, ptr[0]);
    ASSERT_EQ(0xCD, ptr[1]);
    stat2 = buff.deserializeTo(u16t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(u16t1, u16t2);
    Fw::LinearBufferBaseTester::verifyDeserLocEq(buff, 2);

#if DEBUG_VERBOSE
    printf("Val: in: %d out: %d stat1: %d stat2: %d\n", i8t1, i8t2, stat1, stat2);
    printf("U16 Little-Endian Test\n");
#endif

    u16t1 = 0xABCD;
    u16t2 = 0;

    // Test shorts

    buff.resetSer();
    stat1 = buff.serializeFrom(u16t1, Fw::Endianness::LITTLE);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    Fw::LinearBufferBaseTester::verifySerLocEq(buff, 2);
    ASSERT_EQ(0xCD, ptr[0]);
    ASSERT_EQ(0xAB, ptr[1]);
    stat2 = buff.deserializeTo(u16t2, Fw::Endianness::LITTLE);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(u16t1, u16t2);
    Fw::LinearBufferBaseTester::verifyDeserLocEq(buff, 2);

#if DEBUG_VERBOSE
    printf("Val: in: %d out: %d stat1: %d stat2: %d\n", u16t1, u16t2, stat1, stat2);
    printf("I16 test\n");
#endif

    I16 i16t1 = static_cast<I16>(0xABCD);
    I16 i16t2 = 0;

    buff.resetSer();
    stat1 = buff.serializeFrom(i16t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    Fw::LinearBufferBaseTester::verifySerLocEq(buff, 2);
    // 2s complement
    ASSERT_EQ(0xAB, ptr[0]);
    ASSERT_EQ(0xCD, ptr[1]);
    stat2 = buff.deserializeTo(i16t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(i16t1, i16t2);
    Fw::LinearBufferBaseTester::verifyDeserLocEq(buff, 2);

    // double check negative number
    i16t1 = -1000;
    i16t2 = 0;

    buff.resetSer();
    stat1 = buff.serializeFrom(i16t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    Fw::LinearBufferBaseTester::verifySerLocEq(buff, 2);
    stat2 = buff.deserializeTo(i16t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(i16t1, i16t2);
    Fw::LinearBufferBaseTester::verifyDeserLocEq(buff, 2);

#if DEBUG_VERBOSE
    printf("Val: in: %d out: %d stat1: %d stat2: %d\n", u16t1, u16t2, stat1, stat2);
    printf("I16 Little-Endian test\n");
#endif

    i16t1 = static_cast<I16>(0xABCD);
    i16t2 = 0;

    buff.resetSer();
    stat1 = buff.serializeFrom(i16t1, Fw::Endianness::LITTLE);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    Fw::LinearBufferBaseTester::verifySerLocEq(buff, 2);
    // 2s complement
    ASSERT_EQ(0xCD, ptr[0]);
    ASSERT_EQ(0xAB, ptr[1]);
    stat2 = buff.deserializeTo(i16t2, Fw::Endianness::LITTLE);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(i16t1, i16t2);
    Fw::LinearBufferBaseTester::verifyDeserLocEq(buff, 2);

    // double check negative number
    i16t1 = -1000;
    i16t2 = 0;

    buff.resetSer();
    stat1 = buff.serializeFrom(i16t1, Fw::Endianness::LITTLE);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    Fw::LinearBufferBaseTester::verifySerLocEq(buff, 2);
    stat2 = buff.deserializeTo(i16t2, Fw::Endianness::LITTLE);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(i16t1, i16t2);
    Fw::LinearBufferBaseTester::verifyDeserLocEq(buff, 2);

#if DEBUG_VERBOSE
    printf("Val: in: %d out: %d stat1: %d stat2: %d\n", i16t1, i16t2, stat1, stat2);

    printf("U32 Test\n");
#endif

    U32 u32t1 = 0xABCDEF12;
    U32 u32t2 = 0;

    // Test ints

    buff.resetSer();
    stat1 = buff.serializeFrom(u32t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    Fw::LinearBufferBaseTester::verifySerLocEq(buff, 4);
    ASSERT_EQ(0xAB, ptr[0]);
    ASSERT_EQ(0xCD, ptr[1]);
    ASSERT_EQ(0xEF, ptr[2]);
    ASSERT_EQ(0x12, ptr[3]);
    stat2 = buff.deserializeTo(u32t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(u32t1, u32t2);
    Fw::LinearBufferBaseTester::verifyDeserLocEq(buff, 4);

#if DEBUG_VERBOSE
    printf("Val: in: %d out: %d stat1: %d stat2: %d\n", i16t1, i16t2, stat1, stat2);

    printf("U32 Little-Endian Test\n");
#endif

    u32t1 = 0xABCDEF12;
    u32t2 = 0;

    // Test ints

    buff.resetSer();
    stat1 = buff.serializeFrom(u32t1, Fw::Endianness::LITTLE);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    Fw::LinearBufferBaseTester::verifySerLocEq(buff, 4);
    ASSERT_EQ(0x12, ptr[0]);
    ASSERT_EQ(0xEF, ptr[1]);
    ASSERT_EQ(0xCD, ptr[2]);
    ASSERT_EQ(0xAB, ptr[3]);
    stat2 = buff.deserializeTo(u32t2, Fw::Endianness::LITTLE);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(u32t1, u32t2);
    Fw::LinearBufferBaseTester::verifyDeserLocEq(buff, 4);

#if DEBUG_VERBOSE
    printf("Val: in: %d out: %d stat1: %d stat2: %d\n", u32t1, u32t2, stat1, stat2);
    printf("I32 Test\n");
#endif

    I32 i32t1 = 0xABCDEF12;
    I32 i32t2 = 0;

    buff.resetSer();
    stat1 = buff.serializeFrom(i32t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    Fw::LinearBufferBaseTester::verifySerLocEq(buff, 4);
    ASSERT_EQ(0xAB, ptr[0]);
    ASSERT_EQ(0xCD, ptr[1]);
    ASSERT_EQ(0xEF, ptr[2]);
    ASSERT_EQ(0x12, ptr[3]);
    stat2 = buff.deserializeTo(i32t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    Fw::LinearBufferBaseTester::verifyDeserLocEq(buff, 4);
    ASSERT_EQ(i32t1, i32t2);

    // double check negative number
    i32t1 = -1000000;
    i32t2 = 0;

    buff.resetSer();
    stat1 = buff.serializeFrom(i32t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    Fw::LinearBufferBaseTester::verifySerLocEq(buff, 4);
    stat2 = buff.deserializeTo(i32t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    Fw::LinearBufferBaseTester::verifyDeserLocEq(buff, 4);
    ASSERT_EQ(i32t1, i32t2);

#if DEBUG_VERBOSE
    printf("Val: in: %d out: %d stat1: %d stat2: %d\n", u32t1, u32t2, stat1, stat2);
    printf("I32 Little-Endian Test\n");
#endif

    i32t1 = 0xABCDEF12;
    i32t2 = 0;

    buff.resetSer();
    stat1 = buff.serializeFrom(i32t1, Fw::Endianness::LITTLE);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    Fw::LinearBufferBaseTester::verifySerLocEq(buff, 4);
    ASSERT_EQ(0x12, ptr[0]);
    ASSERT_EQ(0xEF, ptr[1]);
    ASSERT_EQ(0xCD, ptr[2]);
    ASSERT_EQ(0xAB, ptr[3]);
    stat2 = buff.deserializeTo(i32t2, Fw::Endianness::LITTLE);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    Fw::LinearBufferBaseTester::verifyDeserLocEq(buff, 4);
    ASSERT_EQ(i32t1, i32t2);

    // double check negative number
    i32t1 = -1000000;
    i32t2 = 0;

    buff.resetSer();
    stat1 = buff.serializeFrom(i32t1, Fw::Endianness::LITTLE);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    Fw::LinearBufferBaseTester::verifySerLocEq(buff, 4);
    stat2 = buff.deserializeTo(i32t2, Fw::Endianness::LITTLE);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    Fw::LinearBufferBaseTester::verifyDeserLocEq(buff, 4);
    ASSERT_EQ(i32t1, i32t2);

#if DEBUG_VERBOSE
    printf("Val: in: %d out: %d stat1: %d stat2: %d\n", i32t1, i32t2, stat1, stat2);

    printf("U64 Test\n");
#endif

    U64 u64t1 = 0x0123456789ABCDEF;
    U64 u64t2 = 0;

    // Test ints

    buff.resetSer();
    stat1 = buff.serializeFrom(u64t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    Fw::LinearBufferBaseTester::verifySerLocEq(buff, 8);
    ASSERT_EQ(0x01, ptr[0]);
    ASSERT_EQ(0x23, ptr[1]);
    ASSERT_EQ(0x45, ptr[2]);
    ASSERT_EQ(0x67, ptr[3]);
    ASSERT_EQ(0x89, ptr[4]);
    ASSERT_EQ(0xAB, ptr[5]);
    ASSERT_EQ(0xCD, ptr[6]);
    ASSERT_EQ(0xEF, ptr[7]);
    stat2 = buff.deserializeTo(u64t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(u64t1, u64t2);
    Fw::LinearBufferBaseTester::verifyDeserLocEq(buff, 8);

#if DEBUG_VERBOSE
    printf("Val: in: %d out: %d stat1: %d stat2: %d\n", i32t1, i32t2, stat1, stat2);

    printf("U64 Little-Endian Test\n");
#endif

    u64t1 = 0x0123456789ABCDEF;
    u64t2 = 0;

    // Test ints

    buff.resetSer();
    ASSERT_EQ(0x23, ptr[1]);
    stat1 = buff.serializeFrom(u64t1, Fw::Endianness::LITTLE);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    Fw::LinearBufferBaseTester::verifySerLocEq(buff, 8);
    ASSERT_EQ(0xEF, ptr[0]);
    ASSERT_EQ(0xCD, ptr[1]);
    ASSERT_EQ(0xAB, ptr[2]);
    ASSERT_EQ(0x89, ptr[3]);
    ASSERT_EQ(0x67, ptr[4]);
    ASSERT_EQ(0x45, ptr[5]);
    ASSERT_EQ(0x23, ptr[6]);
    ASSERT_EQ(0x01, ptr[7]);
    stat2 = buff.deserializeTo(u64t2, Fw::Endianness::LITTLE);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(u64t1, u64t2);
    Fw::LinearBufferBaseTester::verifyDeserLocEq(buff, 8);

#if DEBUG_VERBOSE
    printf("Val: in: %lld out: %lld stat1: %d stat2: %d\n", u64t1, u64t2, stat1, stat2);
    printf("I64 Test\n");
#endif

    I64 i64t1 = 0x0123456789ABCDEF;
    I64 i64t2 = 0;

    buff.resetSer();
    stat1 = buff.serializeFrom(i64t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    Fw::LinearBufferBaseTester::verifySerLocEq(buff, 8);
    ASSERT_EQ(0x01, ptr[0]);
    ASSERT_EQ(0x23, ptr[1]);
    ASSERT_EQ(0x45, ptr[2]);
    ASSERT_EQ(0x67, ptr[3]);
    ASSERT_EQ(0x89, ptr[4]);
    ASSERT_EQ(0xAB, ptr[5]);
    ASSERT_EQ(0xCD, ptr[6]);
    ASSERT_EQ(0xEF, ptr[7]);
    stat2 = buff.deserializeTo(i64t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(i64t1, i64t2);
    Fw::LinearBufferBaseTester::verifyDeserLocEq(buff, 8);

    // double check negative number
    i64t1 = -1000000000000;
    i64t2 = 0;

    buff.resetSer();
    stat1 = buff.serializeFrom(i64t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    Fw::LinearBufferBaseTester::verifySerLocEq(buff, 8);
    stat2 = buff.deserializeTo(i64t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(i64t1, i64t2);
    Fw::LinearBufferBaseTester::verifyDeserLocEq(buff, 8);

#if DEBUG_VERBOSE
    printf("Val: in: %lld out: %lld stat1: %d stat2: %d\n", u64t1, u64t2, stat1, stat2);
    printf("I64 Little-Endian Test\n");
#endif

    i64t1 = 0x0123456789ABCDEF;
    i64t2 = 0;

    buff.resetSer();
    stat1 = buff.serializeFrom(i64t1, Fw::Endianness::LITTLE);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    Fw::LinearBufferBaseTester::verifySerLocEq(buff, 8);
    ASSERT_EQ(0xEF, ptr[0]);
    ASSERT_EQ(0xCD, ptr[1]);
    ASSERT_EQ(0xAB, ptr[2]);
    ASSERT_EQ(0x89, ptr[3]);
    ASSERT_EQ(0x67, ptr[4]);
    ASSERT_EQ(0x45, ptr[5]);
    ASSERT_EQ(0x23, ptr[6]);
    ASSERT_EQ(0x01, ptr[7]);
    stat2 = buff.deserializeTo(i64t2, Fw::Endianness::LITTLE);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(i64t1, i64t2);
    Fw::LinearBufferBaseTester::verifyDeserLocEq(buff, 8);

    // double check negative number
    i64t1 = -1000000000000;
    i64t2 = 0;

    buff.resetSer();
    stat1 = buff.serializeFrom(i64t1, Fw::Endianness::LITTLE);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    Fw::LinearBufferBaseTester::verifySerLocEq(buff, 8);
    stat2 = buff.deserializeTo(i64t2, Fw::Endianness::LITTLE);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(i64t1, i64t2);
    Fw::LinearBufferBaseTester::verifyDeserLocEq(buff, 8);

#if DEBUG_VERBOSE
    printf("Val: in: %lld out: %lld stat1: %d stat2: %d\n", i64t1, i64t2, stat1, stat2);

    printf("F32 Test\n");
#endif

    F32 f32t1 = -1.23;
    F32 f32t2 = 0;

    // Test ints

    buff.resetSer();
    stat1 = buff.serializeFrom(f32t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    Fw::LinearBufferBaseTester::verifySerLocEq(buff, 4);
    ASSERT_EQ(0xBF, ptr[0]);
    ASSERT_EQ(0x9D, ptr[1]);
    ASSERT_EQ(0x70, ptr[2]);
    ASSERT_EQ(0xA4, ptr[3]);
    stat2 = buff.deserializeTo(f32t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_FLOAT_EQ(f32t1, f32t2);
    Fw::LinearBufferBaseTester::verifyDeserLocEq(buff, 4);

#if DEBUG_VERBOSE
    printf("Val: in: %lld out: %lld stat1: %d stat2: %d\n", i64t1, i64t2, stat1, stat2);

    printf("F32 Little-Endian Test\n");
#endif

    f32t1 = -1.23;
    f32t2 = 0;

    // Test ints

    buff.resetSer();
    stat1 = buff.serializeFrom(f32t1, Fw::Endianness::LITTLE);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    Fw::LinearBufferBaseTester::verifySerLocEq(buff, 4);
    ASSERT_EQ(0xA4, ptr[0]);
    ASSERT_EQ(0x70, ptr[1]);
    ASSERT_EQ(0x9D, ptr[2]);
    ASSERT_EQ(0xBF, ptr[3]);
    stat2 = buff.deserializeTo(f32t2, Fw::Endianness::LITTLE);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_FLOAT_EQ(f32t1, f32t2);
    Fw::LinearBufferBaseTester::verifyDeserLocEq(buff, 4);

#if DEBUG_VERBOSE
    printf("Val: in: %f out: %f stat1: %d stat2: %d\n", f32t1, f32t2, stat1, stat2);
    printf("F64 Test\n");
#endif

    F64 f64t1 = 100.232145345346534;
    F64 f64t2 = 0;

    buff.resetSer();
    stat1 = buff.serializeFrom(f64t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    Fw::LinearBufferBaseTester::verifySerLocEq(buff, 8);
    ASSERT_EQ(0x40, ptr[0]);
    ASSERT_EQ(0x59, ptr[1]);
    ASSERT_EQ(0x0E, ptr[2]);
    ASSERT_EQ(0xDB, ptr[3]);
    ASSERT_EQ(0x78, ptr[4]);
    ASSERT_EQ(0x26, ptr[5]);
    ASSERT_EQ(0x8B, ptr[6]);
    ASSERT_EQ(0xA6, ptr[7]);
    stat2 = buff.deserializeTo(f64t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_DOUBLE_EQ(f64t1, f64t2);
    Fw::LinearBufferBaseTester::verifyDeserLocEq(buff, 8);

#if DEBUG_VERBOSE
    printf("Val: in: %f out: %f stat1: %d stat2: %d\n", f32t1, f32t2, stat1, stat2);
    printf("F64 Little-Endian Test\n");
#endif

    f64t1 = 100.232145345346534;
    f64t2 = 0;

    buff.resetSer();
    stat1 = buff.serializeFrom(f64t1, Fw::Endianness::LITTLE);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    Fw::LinearBufferBaseTester::verifySerLocEq(buff, 8);
    ASSERT_EQ(0xA6, ptr[0]);
    ASSERT_EQ(0x8B, ptr[1]);
    ASSERT_EQ(0x26, ptr[2]);
    ASSERT_EQ(0x78, ptr[3]);
    ASSERT_EQ(0xDB, ptr[4]);
    ASSERT_EQ(0x0E, ptr[5]);
    ASSERT_EQ(0x59, ptr[6]);
    ASSERT_EQ(0x40, ptr[7]);
    stat2 = buff.deserializeTo(f64t2, Fw::Endianness::LITTLE);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_DOUBLE_EQ(f64t1, f64t2);
    Fw::LinearBufferBaseTester::verifyDeserLocEq(buff, 8);

#if DEBUG_VERBOSE
    printf("Val: in: %lf out: %lf stat1: %d stat2: %d\n", f64t1, f64t2, stat1, stat2);
    printf("bool Test\n");
#endif

    bool boolt1 = true;
    bool boolt2 = false;

    buff.resetSer();
    stat1 = buff.serializeFrom(boolt1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    stat2 = buff.deserializeTo(boolt2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(boolt1, boolt2);

    buff.resetSer();
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buff.serializeFrom(true));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buff.serializeFrom(false));
    ASSERT_EQ(static_cast<U8>(FW_SERIALIZE_TRUE_VALUE), buff.getBuffAddr()[0]);
    ASSERT_EQ(static_cast<U8>(FW_SERIALIZE_FALSE_VALUE), buff.getBuffAddr()[1]);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buff.deserializeTo(boolt2));
    ASSERT_TRUE(boolt2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buff.deserializeTo(boolt2));
    ASSERT_FALSE(boolt2);

    // a malformed boolean byte is reported and left unconsumed
    buff.resetSer();
    const U8 badBool = 0x5A;
    ASSERT_NE(static_cast<U8>(FW_SERIALIZE_TRUE_VALUE), badBool);
    ASSERT_NE(static_cast<U8>(FW_SERIALIZE_FALSE_VALUE), badBool);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buff.serializeFrom(badBool));
    ASSERT_EQ(Fw::FW_DESERIALIZE_FORMAT_ERROR, buff.deserializeTo(boolt2));
    ASSERT_EQ(1, buff.getDeserializeSizeLeft());
    U8 rawBool = 0;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buff.deserializeTo(rawBool));
    ASSERT_EQ(badBool, rawBool);

#if DEBUG_VERBOSE
    printf("Val: in: %s out: %s stat1: %d stat2: %d\n", boolt1 ? "TRUE" : "FALSE", boolt2 ? "TRUE" : "FALSE", stat1,
           stat2);
    printf("Pointer Test\n");
#endif

    U32 u32Var = 0;
    void* ptrt1 = &u32Var;
    void* ptrt2 = nullptr;

    buff.resetSer();
    stat1 = buff.serializeFrom(ptrt1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    stat2 = buff.deserializeTo(ptrt2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(ptrt1, ptrt2);

    U8 small[sizeof(void*) - 1] = {};
    Fw::ExternalSerializeBuffer tight(small, sizeof(small));
    ASSERT_EQ(Fw::FW_SERIALIZE_NO_ROOM_LEFT, tight.serializeFrom(ptrt1));
    ASSERT_EQ(0, tight.getSize());
    tight.setExtBuffer(small, 0);
    ASSERT_EQ(Fw::FW_SERIALIZE_NO_ROOM_LEFT, tight.serializeFrom(true));

#if DEBUG_VERBOSE
    printf("Val: in: %s out: %s stat1: %d stat2: %d\n", boolt1 ? "TRUE" : "FALSE", boolt2 ? "TRUE" : "FALSE", stat1,
           stat2);
    printf("Pointer Little-Endian Test\n");
#endif

    u32Var = 0;
    ptrt1 = &u32Var;
    ptrt2 = nullptr;

    buff.resetSer();
    stat1 = buff.serializeFrom(ptrt1, Fw::Endianness::LITTLE);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    stat2 = buff.deserializeTo(ptrt2, Fw::Endianness::LITTLE);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(ptrt1, ptrt2);

#if DEBUG_VERBOSE
    printf("Val: in: %p out: %p stat1: %d stat2: %d\n", ptrt1, ptrt2, stat1, stat2);
    printf("Size Test\n");
#endif

    // Test sizes

    FwSizeType size1 = std::numeric_limits<FwSizeStoreType>::max();
    FwSizeType size2 = 0;

    buff.resetSer();
    stat1 = buff.serializeSize(size1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    stat2 = buff.deserializeSize(size2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(size1, size2);
    Fw::LinearBufferBaseTester::verifyDeserLocEq(buff, sizeof(FwSizeStoreType));

#if DEBUG_VERBOSE
    printf("Val: in: %p out: %p stat1: %d stat2: %d\n", ptrt1, ptrt2, stat1, stat2);
    printf("Size Little-Endian Test\n");
#endif

    // Test sizes

    size1 = std::numeric_limits<FwSizeStoreType>::max();
    size2 = 0;

    buff.resetSer();
    stat1 = buff.serializeSize(size1, Fw::Endianness::LITTLE);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    stat2 = buff.deserializeSize(size2, Fw::Endianness::LITTLE);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(size1, size2);
    Fw::LinearBufferBaseTester::verifyDeserLocEq(buff, sizeof(FwSizeStoreType));

#if DEBUG_VERBOSE
    printf("Val: in: %" PRI_FwSizeType " out: %" PRI_FwSizeType " stat1: %d stat2: %d\n", size1, size2, stat1, stat2);
    printf("Skip deserialization Tests\n");
#endif

    // Test skipping:

    buff.resetSer();
    stat1 = buff.serializeFrom(u32t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    stat2 = buff.serializeFrom(u32t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);

    // should fail:
    stat1 = buff.deserializeSkip(10);
    ASSERT_EQ(Fw::FW_DESERIALIZE_SIZE_MISMATCH, stat1);

    // skip everything:
    stat1 = buff.deserializeSkip(4);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    stat2 = buff.deserializeSkip(4);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);

    // should fail:
    stat1 = buff.deserializeSkip(4);
    ASSERT_EQ(Fw::FW_DESERIALIZE_BUFFER_EMPTY, stat1);

    // skip half/read half:
    buff.resetDeser();
    stat1 = buff.deserializeSkip(4);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    U32 u32val;
    stat2 = buff.deserializeTo(u32val);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(u32t2, u32val);

#if DEBUG_VERBOSE
    printf("\nDeserialization Tests\n");
#endif

    SerializeTestBuffer buff2;

    // Do a series of serializations
    u8t2 = 0;
    i8t2 = 0;
    u16t2 = 0;
    i16t2 = 0;
    u32t2 = 0;
    i32t2 = 0;
    u64t2 = 0;
    i64t2 = 0;
    f32t2 = 0.0;
    f64t2 = 0.0;
    boolt2 = false;
    ptrt2 = nullptr;

    buff.resetSer();
    stat1 = buff.serializeFrom(u8t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    stat1 = buff.serializeFrom(i8t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    stat1 = buff.serializeFrom(u16t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    stat1 = buff.serializeFrom(i16t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    stat1 = buff.serializeFrom(u32t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    stat1 = buff.serializeFrom(i32t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    stat1 = buff.serializeFrom(u64t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    stat1 = buff.serializeFrom(i64t1);
    printf("i64t1 in stat: %d\n", stat1);
    stat1 = buff.serializeFrom(f32t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    stat1 = buff.serializeFrom(f64t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    stat1 = buff.serializeFrom(boolt1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    stat1 = buff.serializeFrom(ptrt1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);

    // TKC - commented out due to fprime-util choking on output
    // std::cout << "Buffer contents: " << buff << std::endl;

    // Serialize second buffer and test for equality
    buff2.resetSer();
    stat1 = buff2.serializeFrom(u8t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    stat1 = buff2.serializeFrom(i8t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    stat1 = buff2.serializeFrom(u16t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    stat1 = buff2.serializeFrom(i16t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    stat1 = buff2.serializeFrom(u32t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    stat1 = buff2.serializeFrom(i32t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    stat1 = buff2.serializeFrom(u64t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    stat1 = buff2.serializeFrom(i64t1);
    printf("i64t1 in stat: %d\n", stat1);
    stat1 = buff2.serializeFrom(f32t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    stat1 = buff2.serializeFrom(f64t1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    stat1 = buff2.serializeFrom(boolt1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);
    stat1 = buff2.serializeFrom(ptrt1);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat1);

    ASSERT_EQ(buff, buff2);

    // deserialize

    stat2 = buff.deserializeTo(u8t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(u8t1, u8t2);
    stat2 = buff.deserializeTo(i8t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(i8t1, i8t2);
    stat2 = buff.deserializeTo(u16t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(u16t1, u16t2);
    stat2 = buff.deserializeTo(i16t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(i16t1, i16t2);
    stat2 = buff.deserializeTo(u32t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(u32t1, u32t2);
    stat2 = buff.deserializeTo(i32t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(i32t1, i32t2);
    stat2 = buff.deserializeTo(u64t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(u64t1, u64t2);
    stat2 = buff.deserializeTo(i64t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(i64t1, i64t2);
    stat2 = buff.deserializeTo(f32t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_FLOAT_EQ(f32t1, f32t2);
    stat2 = buff.deserializeTo(f64t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_DOUBLE_EQ(f64t1, f64t2);
    stat2 = buff.deserializeTo(boolt2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(boolt1, boolt2);
    stat2 = buff.deserializeTo(ptrt2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(ptrt1, ptrt2);

// reset and deserialize again
#if DEBUG_VERBOSE
    printf("\nReset and deserialize again.\n");
#endif

    buff.resetDeser();

    u8t2 = 0;
    i8t2 = 0;
    u16t2 = 0;
    i16t2 = 0;
    u32t2 = 0;
    i32t2 = 0;
    u64t2 = 0;
    i64t2 = 0;
    f32t2 = 0.0;
    f64t2 = 0.0;
    boolt2 = false;
    ptrt2 = nullptr;

    stat2 = buff.deserializeTo(u8t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(u8t1, u8t2);
    stat2 = buff.deserializeTo(i8t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(i8t1, i8t2);
    stat2 = buff.deserializeTo(u16t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(u16t1, u16t2);
    stat2 = buff.deserializeTo(i16t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(i16t1, i16t2);
    stat2 = buff.deserializeTo(u32t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(u32t1, u32t2);
    stat2 = buff.deserializeTo(i32t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(i32t1, i32t2);
    stat2 = buff.deserializeTo(u64t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(u64t1, u64t2);
    stat2 = buff.deserializeTo(i64t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(i64t1, i64t2);
    stat2 = buff.deserializeTo(f32t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_FLOAT_EQ(f32t1, f32t2);
    stat2 = buff.deserializeTo(f64t2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_DOUBLE_EQ(f64t1, f64t2);
    stat2 = buff.deserializeTo(boolt2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(boolt1, boolt2);
    stat2 = buff.deserializeTo(ptrt2);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat2);
    ASSERT_EQ(ptrt1, ptrt2);

    // serialize string
    Fw::String str1;
    Fw::String str2;

    str1 = "Foo";
    str2 = "BarBlat";
    buff.resetSer();
    str1.serializeTo(buff);
    str2.deserializeFrom(buff);
    ASSERT_EQ(str1, str2);

    // serialize string template
    Fw::StringTemplate<80> strTmpl1("Foo");
    Fw::StringTemplate<80> strTmpl2("Bar");
    buff.resetSer();
    strTmpl1.serializeTo(buff);
    strTmpl2.deserializeFrom(buff);
    ASSERT_EQ(strTmpl1, strTmpl2);
}

struct TestStruct {
    U32 m_u32;
    U16 m_u16;
    U8 m_u8;
    F32 m_f32;
    U8 m_buff[25];
};

class MySerializable : public Fw::Serializable {
  public:
    Fw::SerializeStatus serializeTo(Fw::SerialBufferBase& buffer,
                                    Fw::Endianness mode = Fw::Endianness::BIG) const override {
        buffer.serializeFrom(m_testStruct.m_u32, mode);
        buffer.serializeFrom(m_testStruct.m_u16, mode);
        buffer.serializeFrom(m_testStruct.m_u8, mode);
        buffer.serializeFrom(m_testStruct.m_f32, mode);
        buffer.serializeFrom(m_testStruct.m_buff, sizeof(m_testStruct.m_buff));
        return Fw::FW_SERIALIZE_OK;
    }

    Fw::SerializeStatus deserializeFrom(Fw::SerialBufferBase& buffer,
                                        Fw::Endianness mode = Fw::Endianness::BIG) override {
        buffer.serializeFrom(m_testStruct.m_buff, sizeof(m_testStruct.m_buff));
        buffer.serializeFrom(m_testStruct.m_f32, mode);
        buffer.serializeFrom(m_testStruct.m_u8, mode);
        buffer.serializeFrom(m_testStruct.m_u16, mode);
        buffer.serializeFrom(m_testStruct.m_u32, mode);
        return Fw::FW_SERIALIZE_OK;
    }

  private:
    TestStruct m_testStruct;
};

TEST(PerformanceTest, SerPerfTest) {
    Os::IntervalTimer timer;

    MySerializable in;
    MySerializable out;
    SerializeTestBuffer buff;

    timer.start();

    I32 iterations = 1000000;
    for (I32 iter = 0; iter < iterations; iter++) {
        in.serializeTo(buff);
        out.deserializeFrom(buff);
    }

    timer.stop();

    printf("%d iterations took %d us (%f each).\n", iterations, timer.getDiffUsec(),
           static_cast<F64>(timer.getDiffUsec()) / iterations);
}

TEST(PerformanceTest, StructCopyTest) {
    char buff[sizeof(TestStruct)];
    TestStruct ts;

    Os::IntervalTimer timer;

    timer.start();

    I32 iterations = 1000000;
    for (I32 iter = 0; iter < iterations; iter++) {
        // simulate the incoming MSL-style call by doing member assignments
        ts.m_u32 = 0;
        ts.m_u16 = 0;
        ts.m_u8 = 0;
        ts.m_f32 = 0.0;
        memcpy(ts.m_buff, "1234567890123456789012345", sizeof(ts.m_buff));

        memcpy(buff, &ts, sizeof(ts));
        memcpy(&ts, buff, sizeof(buff));
    }

    timer.stop();

    printf("%d iterations took %d us (%f each).\n", iterations, timer.getDiffUsec(),
           static_cast<F64>(timer.getDiffUsec()) / iterations);
}

TEST(PerformanceTest, ClassCopyTest) {
    char buff[sizeof(MySerializable)];
    MySerializable ms;

    Os::IntervalTimer timer;

    timer.start();

    I32 iterations = 1000000;
    for (I32 iter = 0; iter < iterations; iter++) {
        memcpy(buff, reinterpret_cast<void*>(&ms), sizeof(ms));
        memcpy(reinterpret_cast<void*>(&ms), buff, sizeof(buff));
    }

    timer.stop();

    printf("%d iterations took %d us (%f each).\n", iterations, timer.getDiffUsec(),
           static_cast<F64>(timer.getDiffUsec()) / iterations);
}

void printSizes() {
    printf("Sizeof TestStruct: %lu\n", sizeof(TestStruct));
    printf("Sizeof MySerializable: %lu\n", sizeof(MySerializable));
}

void AssertTest() {
    printf("Assert Tests\n");

    // Since native FW_ASSERT actually asserts,
    // manually test by setting arguments to
    // unequal values below one by one
    //    FW_ASSERT(0 == 1);
    //    FW_ASSERT(0 == 1, 1);
    //    FW_ASSERT(0 == 1, 1, 2);
    //    FW_ASSERT(0 == 1, 1, 2, 3);
    //    FW_ASSERT(0 == 1, 1, 2, 3, 4);
    //    FW_ASSERT(0 == 1, 1, 2, 3, 4, 5);
    //    FW_ASSERT(0 == 1, 1, 2, 3, 4, 5, 6);

    // Define an Assert handler
    class TestAssertHook : public Fw::AssertHook {
      public:
        TestAssertHook() {}
        virtual ~TestAssertHook() {}
        void reportAssert(FILE_NAME_ARG file,
                          FwSizeType lineNo,
                          FwSizeType numArgs,
                          FwAssertArgType arg1,
                          FwAssertArgType arg2,
                          FwAssertArgType arg3,
                          FwAssertArgType arg4,
                          FwAssertArgType arg5,
                          FwAssertArgType arg6) {
            this->m_file = file;
            this->m_lineNo = lineNo;
            this->m_numArgs = numArgs;
            this->m_arg1 = arg1;
            this->m_arg2 = arg2;
            this->m_arg3 = arg3;
            this->m_arg4 = arg4;
            this->m_arg5 = arg5;
            this->m_arg6 = arg6;
        };

        void doAssert() { this->m_asserted = true; }

        FILE_NAME_ARG getFile() { return this->m_file; }

        FwSizeType getLineNo() { return this->m_lineNo; }

        FwSizeType getNumArgs() { return this->m_numArgs; }

        FwAssertArgType getArg1() { return this->m_arg1; }

        FwAssertArgType getArg2() { return this->m_arg2; }

        FwAssertArgType getArg3() { return this->m_arg3; }

        FwAssertArgType getArg4() { return this->m_arg4; }

        FwAssertArgType getArg5() { return this->m_arg5; }

        FwAssertArgType getArg6() { return this->m_arg6; }

        bool asserted() {
            bool didAssert = this->m_asserted;
            this->m_asserted = false;
            return didAssert;
        }

      private:
#if FW_ASSERT_LEVEL == FW_FILEID_ASSERT
        FILE_NAME_ARG m_file = 0;
#else
        FILE_NAME_ARG m_file = nullptr;
#endif
        FwSizeType m_lineNo = 0;
        FwSizeType m_numArgs = 0;
        FwAssertArgType m_arg1 = 0;
        FwAssertArgType m_arg2 = 0;
        FwAssertArgType m_arg3 = 0;
        FwAssertArgType m_arg4 = 0;
        FwAssertArgType m_arg5 = 0;
        FwAssertArgType m_arg6 = 0;
        bool m_asserted = false;
    };

    // register the class
    TestAssertHook hook;
    hook.registerHook();

    // issue an assert
    FW_ASSERT(0);
#if FW_ASSERT_LEVEL != FW_NO_ASSERT
    // hook should have intercepted it
    ASSERT_TRUE(hook.asserted());
    ASSERT_EQ(0u, hook.getNumArgs());
#else
    // assert does not fire when asserts are off
    ASSERT_FALSE(hook.asserted());
#endif

    // issue an assert
    FW_ASSERT(0, 1);
#if FW_ASSERT_LEVEL != FW_NO_ASSERT
    // hook should have intercepted it
    ASSERT_TRUE(hook.asserted());
    ASSERT_EQ(1u, hook.getNumArgs());
    ASSERT_EQ(1u, hook.getArg1());
#else
    // assert does not fire when asserts are off
    ASSERT_FALSE(hook.asserted());
#endif

    // issue an assert
    FW_ASSERT(0, 1, 2);
#if FW_ASSERT_LEVEL != FW_NO_ASSERT
    // hook should have intercepted it
    ASSERT_TRUE(hook.asserted());
    ASSERT_EQ(2u, hook.getNumArgs());
    ASSERT_EQ(1u, hook.getArg1());
    ASSERT_EQ(2u, hook.getArg2());
#else
    // assert does not fire when asserts are off
    ASSERT_FALSE(hook.asserted());
#endif

    // issue an assert
    FW_ASSERT(0, 1, 2, 3);
#if FW_ASSERT_LEVEL != FW_NO_ASSERT
    // hook should have intercepted it
    ASSERT_TRUE(hook.asserted());
    ASSERT_EQ(3u, hook.getNumArgs());
    ASSERT_EQ(1u, hook.getArg1());
    ASSERT_EQ(2u, hook.getArg2());
    ASSERT_EQ(3u, hook.getArg3());
#else
    // assert does not fire when asserts are off
    ASSERT_FALSE(hook.asserted());
#endif

    // issue an assert
    FW_ASSERT(0, 1, 2, 3, 4);
#if FW_ASSERT_LEVEL != FW_NO_ASSERT
    // hook should have intercepted it
    ASSERT_TRUE(hook.asserted());
    ASSERT_EQ(4u, hook.getNumArgs());
    ASSERT_EQ(1u, hook.getArg1());
    ASSERT_EQ(2u, hook.getArg2());
    ASSERT_EQ(3u, hook.getArg3());
    ASSERT_EQ(4u, hook.getArg4());
#else
    // assert does not fire when asserts are off
    ASSERT_FALSE(hook.asserted());
#endif

    // issue an assert
    FW_ASSERT(0, 1, 2, 3, 4, 5);
#if FW_ASSERT_LEVEL != FW_NO_ASSERT
    // hook should have intercepted it
    ASSERT_TRUE(hook.asserted());
    ASSERT_EQ(5u, hook.getNumArgs());
    ASSERT_EQ(1u, hook.getArg1());
    ASSERT_EQ(2u, hook.getArg2());
    ASSERT_EQ(3u, hook.getArg3());
    ASSERT_EQ(4u, hook.getArg4());
    ASSERT_EQ(5u, hook.getArg5());
#else
    // assert does not fire when asserts are off
    ASSERT_FALSE(hook.asserted());
#endif

    // issue an assert
    FW_ASSERT(0, 1, 2, 3, 4, 5, 6);
#if FW_ASSERT_LEVEL != FW_NO_ASSERT
    // hook should have intercepted it
    ASSERT_TRUE(hook.asserted());
    ASSERT_EQ(6u, hook.getNumArgs());
    ASSERT_EQ(1u, hook.getArg1());
    ASSERT_EQ(2u, hook.getArg2());
    ASSERT_EQ(3u, hook.getArg3());
    ASSERT_EQ(4u, hook.getArg4());
    ASSERT_EQ(5u, hook.getArg5());
    ASSERT_EQ(6u, hook.getArg6());
#else
    // assert does not fire when asserts are off
    ASSERT_FALSE(hook.asserted());
#endif
}

TEST(TypesTest, CheckAssertTest) {
    AssertTest();
}

TEST(TypesTest, PolyTest) {
    Fw::String str;

    // U8 Type  ===============================================================
    U8 in8 = 13;
    U8 out8;

    Fw::PolyType pt(in8);

    out8 = static_cast<U8>(pt);
    ASSERT_EQ(in8, out8);

    // Test assigning to polytype and return type of assignment
    in8 = 218;
    // Can assign Polytype to U8 via overridden cast operator
    out8 = (pt = in8);
    ASSERT_EQ(static_cast<U8>(pt), 218u);
    ASSERT_EQ(static_cast<U8>(pt), in8);
    ASSERT_EQ(out8, in8);

#if FW_SERIALIZABLE_TO_STRING
    pt.toString(str);
    ASSERT_STREQ(str.toChar(), "218 ");
#endif

    // U16 Type  ==============================================================
    U16 inU16 = 34;
    U16 outU16;
    Fw::PolyType ptU16(inU16);

    outU16 = static_cast<U16>(ptU16);
    ASSERT_EQ(inU16, outU16);

    inU16 = 45000;
    outU16 = (ptU16 = inU16);
    ASSERT_EQ(static_cast<U16>(ptU16), inU16);
    ASSERT_EQ(outU16, inU16);

#if FW_SERIALIZABLE_TO_STRING
    ptU16.toString(str);
    ASSERT_STREQ(str.toChar(), "45000 ");
#endif

    // U32 Type  ==============================================================
    U32 inU32 = 89;
    U32 outU32;
    Fw::PolyType ptU32(inU32);

    outU32 = static_cast<U32>(ptU32);
    ASSERT_EQ(inU32, outU32);

    inU32 = 3222111000;
    outU32 = (ptU32 = inU32);
    ASSERT_EQ(static_cast<U32>(ptU32), inU32);
    ASSERT_EQ(outU32, inU32);

#if FW_SERIALIZABLE_TO_STRING
    ptU32.toString(str);
    ASSERT_STREQ(str.toChar(), "3222111000 ");
#endif

    // U64 Type  ==============================================================
    U64 inU64 = 233;
    U64 outU64;
    Fw::PolyType ptU64(inU64);

    outU64 = static_cast<U64>(ptU64);
    ASSERT_EQ(inU64, outU64);

    inU64 = 555444333222111;
    outU64 = (ptU64 = inU64);
    ASSERT_EQ(static_cast<U64>(ptU64), inU64);
    ASSERT_EQ(outU64, inU64);

#if FW_SERIALIZABLE_TO_STRING
    ptU64.toString(str);
    ASSERT_STREQ(str.toChar(), "555444333222111 ");
#endif

    // I8 Type  ===============================================================
    I8 inI8 = 2;
    I8 outI8;
    Fw::PolyType ptI8(inI8);

    outI8 = static_cast<I8>(ptI8);
    ASSERT_EQ(inI8, outI8);

    inI8 = -3;
    outI8 = (ptI8 = inI8);
    ASSERT_EQ(static_cast<I8>(ptI8), inI8);
    ASSERT_EQ(outI8, inI8);

#if FW_SERIALIZABLE_TO_STRING
    ptI8.toString(str);
    ASSERT_STREQ(str.toChar(), "-3 ");
#endif

    // I16 Type  ==============================================================
    I16 inI16 = 5;
    I16 outI16;
    Fw::PolyType ptI16(inI16);

    outI16 = static_cast<I16>(ptI16);
    ASSERT_EQ(inI16, outI16);

    inI16 = -7;
    outI16 = (ptI16 = inI16);
    ASSERT_EQ(static_cast<I16>(ptI16), inI16);
    ASSERT_EQ(outI16, inI16);

#if FW_SERIALIZABLE_TO_STRING
    ptI16.toString(str);
    ASSERT_STREQ(str.toChar(), "-7 ");
#endif

    // I32 Type  ==============================================================
    I32 inI32 = 11;
    I32 outI32;
    Fw::PolyType ptI32(inI32);

    outI32 = static_cast<I32>(ptI32);
    ASSERT_EQ(inI32, outI32);

    inI32 = -13;
    outI32 = (ptI32 = inI32);
    ASSERT_EQ(static_cast<I32>(ptI32), inI32);
    ASSERT_EQ(outI32, inI32);

#if FW_SERIALIZABLE_TO_STRING
    ptI32.toString(str);
    ASSERT_STREQ(str.toChar(), "-13 ");
#endif

    // I64 Type  ==============================================================
    I64 inI64 = 17;
    I64 outI64;
    Fw::PolyType ptI64(inI64);

    outI64 = static_cast<I64>(ptI64);
    ASSERT_EQ(inI64, outI64);

    inI64 = -19;
    outI64 = (ptI64 = inI64);
    ASSERT_EQ(static_cast<I64>(ptI64), inI64);
    ASSERT_EQ(outI64, inI64);

#if FW_SERIALIZABLE_TO_STRING
    ptI64.toString(str);
    ASSERT_STREQ(str.toChar(), "-19 ");
#endif

    // F32 Type  ==============================================================
    F32 inF32 = 23.32;
    F32 outF32;
    Fw::PolyType ptF32(inF32);

    outF32 = static_cast<F32>(ptF32);
    ASSERT_EQ(inF32, outF32);

    inF32 = 29.92;
    outF32 = (ptF32 = inF32);
    ASSERT_EQ(static_cast<F32>(ptF32), inF32);
    ASSERT_EQ(outF32, inF32);

    // F64 Type  ==============================================================
    F64 inF64 = 31.13;
    F64 outF64;
    Fw::PolyType ptF64(inF64);

    outF64 = static_cast<F64>(ptF64);
    ASSERT_EQ(inF64, outF64);

    inF64 = 37.73;
    outF64 = (ptF64 = inF64);
    ASSERT_EQ(static_cast<F64>(ptF64), inF64);
    ASSERT_EQ(outF64, inF64);

    // bool Type  =============================================================
    bool inbool = true;
    bool outbool;
    Fw::PolyType ptbool(inbool);

    outbool = static_cast<bool>(ptbool);
    ASSERT_EQ(inbool, outbool);

    inbool = false;
    outbool = (ptbool = inbool);
    ASSERT_EQ(static_cast<bool>(ptbool), inbool);
    ASSERT_EQ(outbool, inbool);

    // ptr Type  ==============================================================
    void* inPtr = &ptbool;
    void* outPtr;
    Fw::PolyType ptPtr(inPtr);

    outPtr = static_cast<void*>(ptPtr);
    ASSERT_EQ(inPtr, outPtr);

    inPtr = &ptF64;
    outPtr = (ptPtr = inPtr);
    ASSERT_EQ(static_cast<void*>(ptPtr), inPtr);
    ASSERT_EQ(outPtr, inPtr);
}

TEST(TypesTest, StringTest) {
    Fw::String str;
    str = "foo";
    Fw::String str2;
    str2 = "foo";
    ASSERT_EQ(str, str2);
    ASSERT_EQ(str, "foo");
    str2 = "doodie";
    ASSERT_NE(str, str2);

    Fw::String str3(str);
    str3 += str2;
    ASSERT_EQ(str3, "foodoodie");

    str3 += "hoo";
    ASSERT_EQ(str3, "foodoodiehoo");

    Fw::String copyStr("ASTRING");
    ASSERT_EQ(copyStr, "ASTRING");
    Fw::String copyStr2("ASTRING");
    ASSERT_EQ(copyStr2, "ASTRING");
    Fw::String copyStr3(copyStr2);
    ASSERT_EQ(copyStr3, "ASTRING");

    Fw::InternalInterfaceString ifstr("IfString");
    Fw::String if2(ifstr);

    ASSERT_EQ(ifstr, if2);
    ASSERT_EQ(if2, "IfString");

    std::cout << "Stream: " << str2 << std::endl;

    char buffer[Fw::String::STRING_SIZE];
    Fw::ExternalString es(buffer, sizeof buffer, "ExternalString");
    Fw::ObjectName es2(es);

    ASSERT_EQ(es, es2);
    ASSERT_EQ(es2, "ExternalString");
}

// Fill expected with a string length token in the given byte order followed by the characters
static void fillExpectedString(U8* expected, const CHAR* chars, FwSizeType length, Fw::Endianness mode) {
    const FwSizeType tokenSize = sizeof(FwSizeStoreType);
    memset(expected, 0, static_cast<size_t>(tokenSize));
    expected[(mode == Fw::Endianness::LITTLE) ? 0 : (tokenSize - 1)] = static_cast<U8>(length);
    memcpy(&expected[tokenSize], chars, static_cast<size_t>(length));
}

TEST(TypesTest, StringSerializeEndiannessTest) {
    const Fw::String str("abc");
    const FwSizeType fullLength = str.length();
    const FwSizeType truncLength = fullLength - 1;
    const FwSizeType tokenSize = sizeof(FwSizeStoreType);
    U8 expected[sizeof(FwSizeStoreType) + 3];
    U8 actual[sizeof(FwSizeStoreType) + 3];

    for (const Fw::Endianness mode : {Fw::Endianness::BIG, Fw::Endianness::LITTLE}) {
        // Full string
        fillExpectedString(expected, str.toChar(), fullLength, mode);
        Fw::ExternalSerializeBuffer fullBuff(actual, sizeof(actual));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, fullBuff.serializeFrom(str, mode));
        ASSERT_EQ(tokenSize + fullLength, fullBuff.getSize());
        ASSERT_EQ(0, memcmp(expected, actual, static_cast<size_t>(tokenSize + fullLength)));

        Fw::String fullOut;
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, fullBuff.deserializeTo(fullOut, mode));
        ASSERT_EQ(str, fullOut);

        // String truncated to maxLength
        fillExpectedString(expected, str.toChar(), truncLength, mode);
        Fw::ExternalSerializeBuffer truncBuff(actual, sizeof(actual));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, str.serializeTo(truncBuff, truncLength, mode));
        ASSERT_EQ(tokenSize + truncLength, truncBuff.getSize());
        ASSERT_EQ(0, memcmp(expected, actual, static_cast<size_t>(tokenSize + truncLength)));

        Fw::String truncOut;
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, truncBuff.deserializeTo(truncOut, mode));
        ASSERT_EQ(truncOut, "ab");
    }
}

TEST(TypesTest, StringDeserializeEndiannessTest) {
    const CHAR chars[] = "abc";
    const FwSizeType length = sizeof(chars) - 1;
    const FwSizeType size = sizeof(FwSizeStoreType) + length;
    U8 data[sizeof(FwSizeStoreType) + sizeof(chars) - 1];

    for (const Fw::Endianness mode : {Fw::Endianness::BIG, Fw::Endianness::LITTLE}) {
        fillExpectedString(data, chars, length, mode);
        Fw::ExternalSerializeBuffer buff(data, sizeof(data));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buff.setBuffLen(size));
        Fw::String out;
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buff.deserializeTo(out, mode));
        ASSERT_EQ(out, chars);
        ASSERT_EQ(0U, buff.getDeserializeSizeLeft());
    }
}

// A string read with the wrong byte order is rejected and the destination is left unmodified.
// A one-byte length token has no byte order, so both modes then read the same string.
TEST(TypesTest, StringDeserializeMismatchedEndiannessTest) {
    const bool hasByteOrder = sizeof(FwSizeStoreType) > 1;
    const Fw::SerializeStatus expectedStatus = hasByteOrder ? Fw::FW_DESERIALIZE_SIZE_MISMATCH : Fw::FW_SERIALIZE_OK;
    const CHAR chars[] = "abc";
    const FwSizeType length = sizeof(chars) - 1;
    const FwSizeType size = sizeof(FwSizeStoreType) + length;
    U8 data[sizeof(FwSizeStoreType) + sizeof(chars) - 1];

    for (const Fw::Endianness mode : {Fw::Endianness::BIG, Fw::Endianness::LITTLE}) {
        const Fw::Endianness otherMode =
            (mode == Fw::Endianness::LITTLE) ? Fw::Endianness::BIG : Fw::Endianness::LITTLE;
        fillExpectedString(data, chars, length, mode);
        Fw::ExternalSerializeBuffer buff(data, sizeof(data));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buff.setBuffLen(size));
        Fw::String out("previous");
        ASSERT_EQ(expectedStatus, buff.deserializeTo(out, otherMode));
        ASSERT_EQ(out, hasByteOrder ? "previous" : chars);
    }
}

// A string between two scalars, serialized in the order a struct serializes its members
TEST(TypesTest, StringMemberEndiannessTest) {
    const U32 first = 0x01020304;
    const Fw::String str("abc");
    const U32 last = 0x0A0B0C0D;
    const FwSizeType stringSize = sizeof(FwSizeStoreType) + str.length();
    U8 expectedString[sizeof(FwSizeStoreType) + 3];
    U8 actual[sizeof(U32) + sizeof(FwSizeStoreType) + 3 + sizeof(U32)];

    for (const Fw::Endianness mode : {Fw::Endianness::BIG, Fw::Endianness::LITTLE}) {
        Fw::ExternalSerializeBuffer buff(actual, sizeof(actual));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buff.serializeFrom(first, mode));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buff.serializeFrom(str, mode));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buff.serializeFrom(last, mode));
        ASSERT_EQ(sizeof(actual), buff.getSize());

        fillExpectedString(expectedString, str.toChar(), str.length(), mode);
        ASSERT_EQ(0, memcmp(expectedString, &actual[sizeof(U32)], static_cast<size_t>(stringSize)));

        U32 firstOut = 0;
        Fw::String strOut;
        U32 lastOut = 0;
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buff.deserializeTo(firstOut, mode));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buff.deserializeTo(strOut, mode));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buff.deserializeTo(lastOut, mode));
        ASSERT_EQ(first, firstOut);
        ASSERT_EQ(str, strOut);
        ASSERT_EQ(last, lastOut);
    }
}

TEST(TypesTest, ObjectNameTest) {
    Fw::ObjectName str;
    str = "foo";
    Fw::ObjectName str2;
    str2 = "foo";
    ASSERT_EQ(str, str2);
    ASSERT_EQ(str, "foo");
    str2 = "_bar";
    ASSERT_NE(str, str2);

    Fw::ObjectName str3(str);
    str3 += str2;
    ASSERT_EQ(str3, "foo_bar");

    str3 += "_foo";
    ASSERT_EQ(str3, "foo_bar_foo");

    Fw::ObjectName copyStr("ASTRING");
    ASSERT_EQ(copyStr, "ASTRING");
    Fw::ObjectName copyStr2(copyStr);
    ASSERT_EQ(copyStr2, "ASTRING");

    char buffer[Fw::ObjectName::STRING_SIZE];
    Fw::ExternalString es(buffer, sizeof buffer, "ExternalString");
    Fw::ObjectName es2(es);

    ASSERT_EQ(es, es2);
    ASSERT_EQ(es2, "ExternalString");
}

TEST(TypesTest, ConstExternalStringTest) {
    // Un-initialized string
    Fw::ConstExternalString strUninit;
    ASSERT_EQ(strUninit.toChar(), nullptr);
    ASSERT_EQ(strUninit.getCapacity(), 0);
    ASSERT_EQ(strUninit.length(), 0);
    ASSERT_EQ(strUninit.length(), strUninit.maxLength());

    // Empty string
    const char* strLiteralEmpty = "";  // capacity 1
    Fw::ConstExternalString strEmpty(strLiteralEmpty, 1);
    ASSERT_EQ(strEmpty.toChar(), strLiteralEmpty);
    ASSERT_EQ(strEmpty.getCapacity(), 1);
    ASSERT_EQ(strEmpty.length(), 0);
    ASSERT_EQ(strEmpty.length(), strEmpty.maxLength());
    ASSERT_TRUE(strEmpty == "");
    ASSERT_TRUE(strEmpty != strUninit);

    // Basic non-empty string
    const char* stLiteralFoo = "foo";  // capacity 4
    Fw::ConstExternalString strFoo(stLiteralFoo, 4);
    ASSERT_EQ(strFoo.toChar(), stLiteralFoo);
    ASSERT_EQ(strFoo.getCapacity(), 4);
    ASSERT_EQ(strFoo.length(), 3);
    ASSERT_EQ(strFoo.length(), strFoo.maxLength());
    ASSERT_TRUE(strFoo == "foo");

    std::cout << "Stream: " << strFoo << std::endl;

    // Equality with non-const string type
    Fw::ConstExternalString a("bar", 4);
    Fw::String b("bar");
    Fw::String c("foo");
    ASSERT_TRUE(a == b);
    ASSERT_TRUE(a != c);
}

TEST(TypesTest, StringFormatTest) {
    Fw::String str;
    str.format("Int %d String %s", 10, "foo");
    ASSERT_STREQ(str.toChar(), "Int 10 String foo");
}

TEST(TypesTest, FormatSpecifierTest) {
    Fw::String str;

    U8 numU8 = 10;
    str.format("U8: %" PRI_U8, numU8);
    ASSERT_STREQ(str.toChar(), "U8: 10");

    I8 numI8 = -10;
    str.format("I8: %" PRI_I8, numI8);
    ASSERT_STREQ(str.toChar(), "I8: -10");

#if FW_HAS_16_BIT
    U16 numU16 = 10;
    str.format("U16: %" PRI_U16, numU16);
    ASSERT_STREQ(str.toChar(), "U16: 10");

    I16 numI16 = -10;
    str.format("I16: %" PRI_I16, numI16);
    ASSERT_STREQ(str.toChar(), "I16: -10");
#endif

#if FW_HAS_32_BIT
    U32 numU32 = 10;
    str.format("U32: %" PRI_U32, numU32);
    ASSERT_STREQ(str.toChar(), "U32: 10");

    I32 numI32 = -10;
    str.format("I32: %" PRI_I32, numI32);
    ASSERT_STREQ(str.toChar(), "I32: -10");
#endif

#if FW_HAS_64_BIT
    U64 numU64 = 10;
    str.format("U64: %" PRI_U64, numU64);
    ASSERT_STREQ(str.toChar(), "U64: 10");

    I64 numI64 = -10;
    str.format("I64: %" PRI_I64, numI64);
    ASSERT_STREQ(str.toChar(), "I64: -10");
#endif

    F32 numF32 = 12.3456789;
    str.format("F32: %" PRI_F64, static_cast<double>(numF32));
    ASSERT_STREQ(str.toChar(), "F32: 12.345679");

    F64 numF64 = 12.3456789;
    str.format("F64: %" PRI_F64, numF64);
    ASSERT_STREQ(str.toChar(), "F64: 12.345679");

    char c = 'A';
    str.format("CHAR: %" PRI_CHAR, c);
    ASSERT_STREQ(str.toChar(), "CHAR: A");
}

namespace {
struct ArrayElementsHolder {
    U32 m_items[4];
    FwSizeType count() const {
        // Member array (this->member) in a constant expression. This is the case
        // a by-reference helper could not handle ("use of 'this' pointer ...
        // constexpr"); the sizeof form does not evaluate the argument.
        static_assert(FW_NUM_ARRAY_ELEMENTS(this->m_items) == 4, "member array count");
        return static_cast<FwSizeType>(FW_NUM_ARRAY_ELEMENTS(this->m_items));
    }
};
}  // namespace

TEST(TypesTest, NumArrayElements) {
    // FW_NUM_ARRAY_ELEMENTS reports the element count of a C-style array.
    U32 ids[7] = {0};
    ASSERT_EQ(FW_NUM_ARRAY_ELEMENTS(ids), static_cast<std::size_t>(7));

    // For a multi-dimensional array it returns the outer extent, matching the
    // old sizeof-based behavior.
    U8 grid[3][5] = {{0}};
    ASSERT_EQ(FW_NUM_ARRAY_ELEMENTS(grid), static_cast<std::size_t>(3));

    // Member array used through this-> in a constant expression.
    ArrayElementsHolder holder{};
    ASSERT_EQ(holder.count(), static_cast<FwSizeType>(4));
}

TEST(PerformanceTest, F64SerPerfTest) {
    SerializeTestBuffer buff;

#if DEBUG_VERBOSE
    printf("U8 Test\n");
#endif

    F64 in = 10000.0;
    F64 out = 0;

    FwSizeType iters = 1000000;

    Os::IntervalTimer timer;
    timer.start();

    for (FwSizeType iter = 0; iter < iters; iter++) {
        buff.resetSer();
        buff.serializeFrom(in);
        buff.deserializeTo(out);
    }

    timer.stop();

    printf("%" PRI_FwSizeType " iterations took %d us (%f us each).\n", iters, timer.getDiffUsec(),
           static_cast<F64>(timer.getDiffUsec()) / static_cast<F64>(iters));
}

TEST(AllocatorTest, MallocAllocatorTest) {
    // Since it is a wrapper around malloc, the test consists of requesting
    // memory and verifying a non-zero pointer, unchanged size, and not recoverable.
    Fw::MallocAllocator allocator;
    FwSizeType size = 100;  // one hundred bytes
    bool recoverable;
    void* ptr = allocator.allocate(10, size, recoverable);
    ASSERT_EQ(100, size);
    ASSERT_NE(ptr, nullptr);
    ASSERT_FALSE(recoverable);
    // deallocate memory
    allocator.deallocate(100, ptr);
}

TEST(AllocatorTest, MallocAllocatorTestNoRecoverable) {
    // Since it is a wrapper around malloc, the test consists of requesting
    // memory and verifying a non-zero pointer, unchanged size, and not recoverable.
    Fw::MallocAllocator allocator;
    Fw::MemAllocator& memAllocator = allocator;
    FwSizeType size = 100;  // one hundred bytes
    void* ptr = memAllocator.allocate(10, size);
    ASSERT_EQ(100, size);
    ASSERT_NE(ptr, nullptr);
    // deallocate memory
    allocator.deallocate(100, ptr);
}

TEST(AllocatorTest, MallocCheckedAllocate) {
    // Since it is a wrapper around malloc, the test consists of requesting
    // memory and verifying a non-zero pointer, unchanged size, and not recoverable.
    Fw::MallocAllocator allocator;
    FwSizeType size = 100;  // one hundred bytes
    bool recoverable;
    void* ptr = allocator.checkedAllocate(10, size, recoverable);
    ASSERT_EQ(100, size);
    ASSERT_NE(ptr, nullptr);
    ASSERT_FALSE(recoverable);
    // deallocate memory
    allocator.deallocate(100, ptr);
}

TEST(AllocatorTest, MallocCheckedAllocateNoRecoverable) {
    // Since it is a wrapper around malloc, the test consists of requesting
    // memory and verifying a non-zero pointer, unchanged size, and not recoverable.
    Fw::MallocAllocator allocator;
    FwSizeType size = 100;  // one hundred bytes
    void* ptr = allocator.checkedAllocate(10, size);
    ASSERT_EQ(100, size);
    ASSERT_NE(ptr, nullptr);
    // deallocate memory
    allocator.deallocate(100, ptr);
}

TEST(AllocatorTest, MallocCheckedAllocateTrapped) {
    // Since it is a wrapper around malloc, the test consists of requesting
    // memory and verifying a non-zero pointer, unchanged size, and not recoverable.
    Fw::MallocAllocator allocator;
    bool recoverable;
    FwSizeType size = std::numeric_limits<FwSizeType>::max();  // Impossible number of bytes
    ASSERT_DEATH(allocator.checkedAllocate(10, size, recoverable), ".*");
}

TEST(AllocatorTest, MallocCheckedAllocateNoRecoverableTrapped) {
    // Since it is a wrapper around malloc, the test consists of requesting
    // memory and verifying a non-zero pointer, unchanged size, and not recoverable.
    Fw::MallocAllocator allocator;
    FwSizeType size = std::numeric_limits<FwSizeType>::max();  // Impossible number of bytes
    ASSERT_DEATH(allocator.checkedAllocate(10, size), ".*");
}

TEST(Nominal, string_copy) {
    const char* copy_string = "abc123\n";  // Length of 7
    char buffer_out_test[10];
    char buffer_out_truth[10];

    char* out_truth = ::strncpy(buffer_out_truth, copy_string, static_cast<FwSizeType>(sizeof(buffer_out_truth)));
    char* out_test =
        Fw::StringUtils::string_copy(buffer_out_test, copy_string, static_cast<FwSizeType>(sizeof(buffer_out_test)));

    ASSERT_EQ(sizeof(buffer_out_truth), sizeof(buffer_out_test)) << "Buffer size mismatch";

    // Check the outputs, both should return the input buffer
    ASSERT_EQ(out_truth, buffer_out_truth) << "strncpy didn't return expected value";
    ASSERT_EQ(out_test, buffer_out_test) << "string_copy didn't return expected value";

    // Check string correct
    ASSERT_STREQ(out_test, copy_string) << "Strings not equal from strncpy";
    ASSERT_STREQ(out_test, out_truth) << "Copied strings differ from strncpy";

    // Should output 0s for the remaining buffer
    for (U32 i = ::strnlen(buffer_out_truth, sizeof(buffer_out_truth)); i < static_cast<U32>(sizeof(buffer_out_truth));
         i++) {
        ASSERT_EQ(buffer_out_truth[i], 0) << "strncpy didn't output 0 fill";
        ASSERT_EQ(buffer_out_test[i], 0) << "string_copy didn't output 0 fill";
    }
}

TEST(OffNominal, string_copy) {
    const char* copy_string = "abc123\n";  // Length of 7
    char buffer_out_test[sizeof(copy_string) - 1];
    char buffer_out_truth[sizeof(copy_string) - 1];

    char* out_truth = ::strncpy(buffer_out_truth, copy_string, static_cast<FwSizeType>(sizeof(buffer_out_truth)));
    char* out_test =
        Fw::StringUtils::string_copy(buffer_out_test, copy_string, static_cast<FwSizeType>(sizeof(buffer_out_test)));

    ASSERT_EQ(sizeof(buffer_out_truth), sizeof(buffer_out_test)) << "Buffer size mismatch";

    // Check the outputs, both should return the input buffer
    ASSERT_EQ(out_truth, buffer_out_truth) << "strncpy didn't return expected value";
    ASSERT_EQ(out_test, buffer_out_test) << "string_copy didn't return expected value";

    // Check string correct up to last digit
    U32 i = 0;
    ASSERT_STRNE(out_test, out_truth) << "Strings not equal";
    for (i = 0; i < static_cast<U32>(sizeof(copy_string)) - 2; i++) {
        ASSERT_EQ(out_test[i], out_truth[i]);
    }
    ASSERT_EQ(out_truth[i], '\n') << "strncpy did not error as expected";
    ASSERT_EQ(out_test[i], 0) << "string_copy didn't properly null terminate";
}

TEST(Nominal, string_len) {
    const char* test_string = "abc123";
    ASSERT_EQ(Fw::StringUtils::string_length(test_string, static_cast<FwSizeType>(50)), 6);
    ASSERT_EQ(Fw::StringUtils::string_length(test_string, static_cast<FwSizeType>(3)), 3);
}

TEST(OffNominal, string_len_zero) {
    const char* test_string = "abc123";
    ASSERT_EQ(Fw::StringUtils::string_length(test_string, static_cast<FwSizeType>(0)), 0);
}

TEST(Nominal, string_last_n) {
    char test_string[] = "abc123";
    const char* tail = Fw::StringUtils::string_last_n(test_string, 3, static_cast<FwSizeType>(sizeof(test_string)));
    ASSERT_EQ(tail, test_string + 3);
    ASSERT_STREQ(tail, "123");
}

TEST(OffNominal, string_last_n_n_equals_length) {
    char test_string[] = "abc123";
    const char* tail = Fw::StringUtils::string_last_n(test_string, 6, static_cast<FwSizeType>(sizeof(test_string)));
    ASSERT_EQ(tail, test_string);
    ASSERT_STREQ(tail, "abc123");
}

TEST(OffNominal, string_last_n_n_greater_than_length) {
    char test_string[] = "abc123";
    const char* tail = Fw::StringUtils::string_last_n(test_string, 50, static_cast<FwSizeType>(sizeof(test_string)));
    ASSERT_EQ(tail, test_string);
    ASSERT_STREQ(tail, "abc123");
}

TEST(OffNominal, string_last_n_zero_n) {
    char test_string[] = "abc123";
    const char* tail = Fw::StringUtils::string_last_n(test_string, 0, static_cast<FwSizeType>(sizeof(test_string)));
    ASSERT_EQ(tail, test_string + 6);
    ASSERT_STREQ(tail, "");
}

TEST(OffNominal, string_last_n_zero_buffer) {
    char test_string[] = "abc123";
    const char* tail = Fw::StringUtils::string_last_n(test_string, 3, static_cast<FwSizeType>(0));
    ASSERT_EQ(tail, test_string);
    ASSERT_STREQ(tail, "abc123");
}

TEST(OffNominal, string_last_n_bounded_non_null_terminated) {
    char test_string[] = {'a', 'b', 'c', 'd'};
    const char* tail = Fw::StringUtils::string_last_n(test_string, 2, static_cast<FwSizeType>(sizeof(test_string)));
    ASSERT_EQ(tail, test_string + 2);
    ASSERT_EQ(tail[0], 'c');
    ASSERT_EQ(tail[1], 'd');
}

TEST(OffNominal, sub_string_no_match) {
    const char* source_string = "abc123";
    const char* sub_string = "456";
    ASSERT_EQ(Fw::StringUtils::substring_find(source_string, 6, sub_string, 3), -1);
}

TEST(Nominal, sub_string_match_begin) {
    const char* source_string = "abc123";
    const char* sub_string = "abc";
    ASSERT_EQ(Fw::StringUtils::substring_find(source_string, 6, sub_string, 3), 0);
}

TEST(Nominal, sub_string_match_end) {
    const char* source_string = "abc123";
    const char* sub_string = "123";
    ASSERT_EQ(Fw::StringUtils::substring_find(source_string, 6, sub_string, 3), 3);
}

TEST(Nominal, sub_string_match_partway_1) {
    const char* source_string = "abc123";
    const char* sub_string = "c12";
    ASSERT_EQ(Fw::StringUtils::substring_find(source_string, 6, sub_string, 3), 2);
}

TEST(Nominal, sub_string_match_partway_first) {
    const char* source_string = "abc123c123";
    const char* sub_string = "c12";
    ASSERT_EQ(Fw::StringUtils::substring_find(source_string, 10, sub_string, 3), 2);
}

TEST(OffNominal, sub_string_partial_match_begin) {
    const char* source_string = "abc123";
    const char* sub_string = "ab1";
    ASSERT_EQ(Fw::StringUtils::substring_find(source_string, 6, sub_string, 3), -1);
}

TEST(OffNominal, sub_string_partial_match_middle) {
    const char* source_string = "abc123";
    const char* sub_string = "c13";
    ASSERT_EQ(Fw::StringUtils::substring_find(source_string, 6, sub_string, 3), -1);
}

TEST(OffNominal, sub_string_partial_match_end) {
    const char* source_string = "abc123";
    const char* sub_string = "234";
    ASSERT_EQ(Fw::StringUtils::substring_find(source_string, 6, sub_string, 3), -1);
}

TEST(Nominal, sub_string_exact_match) {
    const char* source_string = "abc123";
    const char* sub_string = "abc123";
    ASSERT_EQ(Fw::StringUtils::substring_find(source_string, 6, sub_string, 3), 0);
}

TEST(OffNominal, sub_string_source_zero_size) {
    const char* source_string = "";
    const char* sub_string = "234";
    ASSERT_EQ(Fw::StringUtils::substring_find(source_string, 0, sub_string, 3), -1);
}

TEST(OffNominal, sub_string_substring_zero_size) {
    const char* source_string = "abc123";
    const char* sub_string = "";
    ASSERT_EQ(Fw::StringUtils::substring_find(source_string, 6, sub_string, 0), 0);
}

TEST(OffNominal, sub_string_source_and_substring_zero_size) {
    const char* source_string = "";
    const char* sub_string = "";
    ASSERT_EQ(Fw::StringUtils::substring_find(source_string, 0, sub_string, 0), 0);
}

TEST(OffNominal, sub_string_last_no_match) {
    const char* source_string = "abc123";
    const char* sub_string_last = "456";
    ASSERT_EQ(Fw::StringUtils::substring_find_last(source_string, 6, sub_string_last, 3), -1);
}

TEST(Nominal, sub_string_last_match_begin) {
    const char* source_string = "abc123";
    const char* sub_string_last = "abc";
    ASSERT_EQ(Fw::StringUtils::substring_find_last(source_string, 6, sub_string_last, 3), 0);
}

TEST(Nominal, sub_string_last_match_end) {
    const char* source_string = "abc123";
    const char* sub_string_last = "123";
    ASSERT_EQ(Fw::StringUtils::substring_find_last(source_string, 6, sub_string_last, 3), 3);
}

TEST(Nominal, sub_string_last_match_partway_1) {
    const char* source_string = "abc123";
    const char* sub_string_last = "c12";
    ASSERT_EQ(Fw::StringUtils::substring_find_last(source_string, 6, sub_string_last, 3), 2);
}

TEST(Nominal, sub_string_last_match_partway_last) {
    const char* source_string = "abc123c123";
    const char* sub_string_last = "c12";
    ASSERT_EQ(Fw::StringUtils::substring_find_last(source_string, 10, sub_string_last, 3), 6);
}

TEST(OffNominal, sub_string_last_partial_match_begin) {
    const char* source_string = "abc123";
    const char* sub_string_last = "ab1";
    ASSERT_EQ(Fw::StringUtils::substring_find_last(source_string, 6, sub_string_last, 3), -1);
}

TEST(OffNominal, sub_string_last_partial_match_middle) {
    const char* source_string = "abc123";
    const char* sub_string_last = "c13";
    ASSERT_EQ(Fw::StringUtils::substring_find_last(source_string, 6, sub_string_last, 3), -1);
}

TEST(OffNominal, sub_string_last_partial_match_end) {
    const char* source_string = "abc123";
    const char* sub_string_last = "234";
    ASSERT_EQ(Fw::StringUtils::substring_find_last(source_string, 6, sub_string_last, 3), -1);
}

TEST(Nominal, sub_string_last_exact_match) {
    const char* source_string = "abc123";
    const char* sub_string_last = "abc123";
    ASSERT_EQ(Fw::StringUtils::substring_find_last(source_string, 6, sub_string_last, 3), 0);
}

TEST(OffNominal, sub_string_last_source_zero_size) {
    const char* source_string = "";
    const char* sub_string_last = "234";
    ASSERT_EQ(Fw::StringUtils::substring_find_last(source_string, 0, sub_string_last, 3), -1);
}

TEST(OffNominal, sub_string_last_substring_zero_size) {
    const char* source_string = "abc123";
    const char* sub_string_last = "";
    ASSERT_EQ(Fw::StringUtils::substring_find_last(source_string, 6, sub_string_last, 0), 5);
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
