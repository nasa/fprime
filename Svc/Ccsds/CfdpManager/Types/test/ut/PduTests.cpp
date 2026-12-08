// ======================================================================
// \title  PduTests.cpp
// \author Brian Campuzano
// \brief  Unit tests for CFDP PDU classes
// ======================================================================

#include <gtest/gtest.h>
#include <Svc/Ccsds/CfdpManager/Types/PduBase.hpp>
#include <cstring>

using namespace Svc::Ccsds;
using namespace Svc::Ccsds::Cfdp;

// Test fixture for CFDP PDU tests
class PduTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // Common setup
    }

    void TearDown() override {
        // Common cleanup
    }
};

// ======================================================================
// Header Tests
// ======================================================================

TEST_F(PduTest, HeaderBufferSize) {
    PduHeader header;
    header.initialize(PduTypeEnum::METADATA, PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_2, 123, 456,
                      789);

    // Minimum header size with 1-byte EIDs and TSN
    // flags(1) + length(2) + eidTsnLengths(1) + sourceEid(1) + tsn(1) + destEid(1) = 7
    ASSERT_GE(header.getBufferSize(), 7U);
}

TEST_F(PduTest, HeaderRoundTrip) {
    // Arrange
    PduHeader txHeader;
    const PduDirection direction = PduDirection::DIRECTION_TOWARD_SENDER;
    const Cfdp::Class::T txmMode = Cfdp::Class::CLASS_2;
    const EntityId sourceEid = 10;
    const TransactionSeq transactionSeq = 20;
    const EntityId destEid = 30;
    const U16 pduDataLength = 100;

    txHeader.initialize(PduTypeEnum::METADATA, direction, txmMode, sourceEid, transactionSeq, destEid);
    txHeader.setPduDataLength(pduDataLength);

    U8 buffer[256];
    Fw::SerialBuffer serialBuffer(buffer, sizeof(buffer));

    // Act - Encode
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txHeader.toSerialBuffer(serialBuffer));

    // Act - Decode
    serialBuffer.resetSer();
    serialBuffer.fill();
    PduHeader rxHeader;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxHeader.fromSerialBuffer(serialBuffer));

    // Assert - Verify all fields
    ASSERT_EQ(direction, rxHeader.getDirection());
    ASSERT_EQ(txmMode, rxHeader.getTxmMode());
    ASSERT_EQ(sourceEid, rxHeader.getSourceEid());
    ASSERT_EQ(transactionSeq, rxHeader.getTransactionSeq());
    ASSERT_EQ(destEid, rxHeader.getDestEid());
    ASSERT_EQ(pduDataLength, rxHeader.getPduDataLength());
}

// Deserialize a hand-built header byte sequence
static Fw::SerializeStatus deserializeRawHeader(const U8* bytes, U32 size, PduHeader& header) {
    Fw::SerialBuffer serialBuffer(const_cast<U8*>(bytes), size);
    serialBuffer.setBuffLen(size);
    return header.fromSerialBuffer(serialBuffer);
}

// Flags byte: version 1, directive, toward receiver, class 2, no CRC, 32-bit file size
static const U8 VALID_FLAGS = 0x20;
// eidTsnLengths byte: 1-byte EIDs and 1-byte TSN
static const U8 ONE_BYTE_WIDTHS = 0x00;
// eidTsnLengths byte: 8-byte EIDs and 8-byte TSN
static const U8 EIGHT_BYTE_WIDTHS = 0x77;

TEST_F(PduTest, HeaderRejectsUnsupportedVersion) {
    const U8 bytes[] = {static_cast<U8>(0x02 << 5), 0x00, 0x10, ONE_BYTE_WIDTHS, 0x01, 0x02, 0x03};
    PduHeader header;
    ASSERT_EQ(Fw::FW_DESERIALIZE_FORMAT_ERROR, deserializeRawHeader(bytes, sizeof(bytes), header));
}

TEST_F(PduTest, HeaderRejectsCrcFlag) {
    const U8 bytes[] = {static_cast<U8>(VALID_FLAGS | 0x02), 0x00, 0x10, ONE_BYTE_WIDTHS, 0x01, 0x02, 0x03};
    PduHeader header;
    ASSERT_EQ(Fw::FW_DESERIALIZE_FORMAT_ERROR, deserializeRawHeader(bytes, sizeof(bytes), header));
}

TEST_F(PduTest, HeaderLargeFileFlagMatchesConfiguredFileSize) {
    // The 64-bit large-file flag is accepted only when FileSize is 64 bits wide
    const U8 bytes[] = {static_cast<U8>(VALID_FLAGS | 0x01), 0x00, 0x10, ONE_BYTE_WIDTHS, 0x01, 0x02, 0x03};
    PduHeader header;
    const Fw::SerializeStatus expected =
        (sizeof(FileSize) < sizeof(U64)) ? Fw::FW_DESERIALIZE_FORMAT_ERROR : Fw::FW_SERIALIZE_OK;
    ASSERT_EQ(expected, deserializeRawHeader(bytes, sizeof(bytes), header));
}

TEST_F(PduTest, HeaderAcceptsWideFieldsThatFit) {
    // 8-byte wire widths carrying values that fit the configured types
    const U8 bytes[] = {VALID_FLAGS, 0x00, 0x10, EIGHT_BYTE_WIDTHS,
                        0x00,        0x00, 0x00, 0x00,
                        0x00,        0x00, 0x00, 0x0A,  // source EID = 10
                        0x00,        0x00, 0x00, 0x00,
                        0x00,        0x00, 0x00, 0x14,  // TSN = 20
                        0x00,        0x00, 0x00, 0x00,
                        0x00,        0x00, 0x00, 0x1E};  // dest EID = 30
    PduHeader header;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, deserializeRawHeader(bytes, sizeof(bytes), header));
    EXPECT_EQ(10, header.getSourceEid());
    EXPECT_EQ(20, header.getTransactionSeq());
    EXPECT_EQ(30, header.getDestEid());
    EXPECT_EQ(0x0010, header.getPduDataLength());
}

// Write value big-endian into eight bytes starting at dest
static void encodeU64(U8* dest, U64 value) {
    for (U8 i = 0; i < 8; i++) {
        dest[i] = static_cast<U8>(value >> (8 * (7 - i)));
    }
}

// Deserialize a header whose 8-byte field at fieldOffset holds the largest value of a type of
// typeSize bytes plus one. When the configured type is narrower than 8 bytes the header must be
// rejected; when it is 8 bytes wide the test value wraps to zero and the header must be accepted.
static void checkFieldExceedingConfiguredType(FwSizeType fieldOffset, FwSizeType typeSize) {
    U8 bytes[4 + 8 + 8 + 8] = {VALID_FLAGS, 0x00, 0x10, EIGHT_BYTE_WIDTHS};
    const U64 largestPlusOne = (typeSize < sizeof(U64)) ? (static_cast<U64>(1) << (8 * typeSize)) : 0;
    encodeU64(&bytes[fieldOffset], largestPlusOne);
    const Fw::SerializeStatus expected =
        (typeSize < sizeof(U64)) ? Fw::FW_DESERIALIZE_FORMAT_ERROR : Fw::FW_SERIALIZE_OK;
    PduHeader header;
    ASSERT_EQ(expected, deserializeRawHeader(bytes, sizeof(bytes), header));
}

TEST_F(PduTest, HeaderRejectsSourceEntityIdExceedingConfiguredType) {
    checkFieldExceedingConfiguredType(4, sizeof(EntityId));
}

TEST_F(PduTest, HeaderRejectsTransactionSeqExceedingConfiguredType) {
    checkFieldExceedingConfiguredType(4 + 8, sizeof(TransactionSeq));
}

TEST_F(PduTest, HeaderRejectsDestEntityIdExceedingConfiguredType) {
    checkFieldExceedingConfiguredType(4 + 8 + 8, sizeof(EntityId));
}

// ======================================================================
// Metadata PDU Tests
// ======================================================================

TEST_F(PduTest, MetadataBufferSize) {
    MetadataPdu pdu;
    pdu.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_2, 1, 2, 3, 1024, "src.txt", "dst.txt",
                   ChecksumType::CHECKSUM_TYPE_MODULAR, 1);

    U32 size = pdu.getBufferSize();
    // Should include header + directive + segmentation + filesize + 2 LVs
    ASSERT_GT(size, 0U);
}

TEST_F(PduTest, MetadataRoundTrip) {
    // Arrange - Create and initialize transmit PDU
    MetadataPdu txPdu;
    const PduDirection direction = PduDirection::DIRECTION_TOWARD_SENDER;
    const Cfdp::Class::T txmMode = Cfdp::Class::CLASS_2;
    const EntityId sourceEid = 100;
    const TransactionSeq transactionSeq = 200;
    const EntityId destEid = 300;
    const FileSize fileSize = 2048;
    const char* sourceFilename = "source_file.bin";
    const char* destFilename = "dest_file.bin";
    const ChecksumType checksumType = ChecksumType::CHECKSUM_TYPE_MODULAR;
    const U8 closureRequested = 1;

    txPdu.initialize(direction, txmMode, sourceEid, transactionSeq, destEid, fileSize, sourceFilename, destFilename,
                     checksumType, closureRequested);

    // Serialize to first buffer
    U8 buffer1[512];
    Fw::Buffer txBuffer(buffer1, sizeof(buffer1));
    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());
    ASSERT_GT(txBuffer.getSize(), 0U);

    // Copy to second buffer
    U8 buffer2[512];
    memcpy(buffer2, buffer1, txBuffer.getSize());

    // Deserialize from second buffer using SerialBuffer to read header + body
    Fw::SerialBuffer serialBuffer(buffer2, txBuffer.getSize());
    serialBuffer.fill();

    // Read header
    PduHeader rxHeader;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxHeader.fromSerialBuffer(serialBuffer));

    // Verify header fields
    ASSERT_EQ(direction, rxHeader.getDirection());
    ASSERT_EQ(txmMode, rxHeader.getTxmMode());
    ASSERT_EQ(sourceEid, rxHeader.getSourceEid());
    ASSERT_EQ(transactionSeq, rxHeader.getTransactionSeq());
    ASSERT_EQ(destEid, rxHeader.getDestEid());

    // Read and verify directive code
    U8 directiveCode;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, serialBuffer.deserializeTo(directiveCode));
    ASSERT_EQ(static_cast<U8>(FileDirective::FILE_DIRECTIVE_METADATA), directiveCode);

    // Read segmentation control byte
    U8 segmentationControl;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, serialBuffer.deserializeTo(segmentationControl));
    U8 rxClosureRequested = (segmentationControl >> 6) & 0x01;
    U8 rxChecksumType = segmentationControl & 0x0F;
    ASSERT_EQ(closureRequested, rxClosureRequested);
    ASSERT_EQ(static_cast<U8>(checksumType), rxChecksumType);
    ASSERT_EQ(0x40 | static_cast<U8>(checksumType), segmentationControl);

    // Read file size
    U32 rxFileSize;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, serialBuffer.deserializeTo(rxFileSize));
    ASSERT_EQ(fileSize, rxFileSize);

    // Read source filename LV
    U8 srcFilenameLen;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, serialBuffer.deserializeTo(srcFilenameLen));
    ASSERT_EQ(strlen(sourceFilename), srcFilenameLen);
    U8 srcFilenameBuf[256];
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, serialBuffer.popBytes(srcFilenameBuf, srcFilenameLen));
    ASSERT_EQ(0, memcmp(sourceFilename, srcFilenameBuf, srcFilenameLen));

    // Read dest filename LV
    U8 dstFilenameLen;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, serialBuffer.deserializeTo(dstFilenameLen));
    ASSERT_EQ(strlen(destFilename), dstFilenameLen);
    U8 dstFilenameBuf[256];
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, serialBuffer.popBytes(dstFilenameBuf, dstFilenameLen));
    ASSERT_EQ(0, memcmp(destFilename, dstFilenameBuf, dstFilenameLen));
}

TEST_F(PduTest, MetadataEmptyFilenames) {
    MetadataPdu pdu;
    pdu.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_2, 1, 2, 3, 0, "", "",
                   ChecksumType::CHECKSUM_TYPE_NULL_CHECKSUM, 0);

    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));

    // Should encode successfully even with empty filenames
    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, pdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());
}

TEST_F(PduTest, MetadataLongFilenames) {
    MetadataPdu pdu;
    // Test with maximum allowed filename length (MaxFilePathSize = 200)
    const char* longSrc =
        "/very/long/path/to/source/file/"
        "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
        "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa.bin";
    const char* longDst =
        "/another/very/long/path/to/destination/"
        "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
        "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb.dat";

    pdu.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_2, 1, 2, 3, 4096, longSrc, longDst,
                   ChecksumType::CHECKSUM_TYPE_MODULAR, 1);

    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));

    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, pdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());
}

TEST_F(PduTest, MetadataDeserializeFrom) {
    // Test that MetadataPdu::deserializeFrom() works correctly
    MetadataPdu txPdu;
    const PduDirection direction = PduDirection::DIRECTION_TOWARD_RECEIVER;
    const Cfdp::Class::T txmMode = Cfdp::Class::CLASS_2;
    const EntityId sourceEid = 100;
    const TransactionSeq transactionSeq = 200;
    const EntityId destEid = 300;
    const FileSize fileSize = 2048;
    const char* sourceFilename = "/ground/test_source.bin";
    const char* destFilename = "test/ut/output/test_dest.bin";
    const U8 closureRequested = 1;

    txPdu.initialize(direction, txmMode, sourceEid, transactionSeq, destEid, fileSize, sourceFilename, destFilename,
                     ChecksumType::CHECKSUM_TYPE_MODULAR, closureRequested);

    // Serialize to buffer
    U8 buffer1[512];
    Fw::Buffer txBuffer(buffer1, sizeof(buffer1));
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());
    ASSERT_GT(txBuffer.getSize(), 0U);

    // Deserialize from buffer using deserializeFrom()
    MetadataPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer1, txBuffer.getSize());
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));

    // Verify header fields
    const PduHeader& header = rxPdu.asHeader();
    EXPECT_EQ(PduTypeEnum::METADATA, header.getType());
    EXPECT_EQ(direction, header.getDirection());
    EXPECT_EQ(txmMode, header.getTxmMode());
    EXPECT_EQ(sourceEid, header.getSourceEid());
    EXPECT_EQ(transactionSeq, header.getTransactionSeq());
    EXPECT_EQ(destEid, header.getDestEid());

    // Verify metadata fields
    EXPECT_EQ(fileSize, rxPdu.getFileSize());
    EXPECT_STREQ(sourceFilename, rxPdu.getSourceFilename().toChar());
    EXPECT_STREQ(destFilename, rxPdu.getDestFilename().toChar());
    EXPECT_EQ(closureRequested, rxPdu.getClosureRequested());
    EXPECT_EQ(ChecksumType::CHECKSUM_TYPE_MODULAR, rxPdu.getChecksumType());
}

// ======================================================================
// File Data PDU Tests
// ======================================================================

TEST_F(PduTest, FileDataBufferSize) {
    FileDataPdu pdu;
    const U8 testData[] = {0x01, 0x02, 0x03, 0x04, 0x05};
    pdu.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_2, 1, 2, 3, 100, sizeof(testData),
                   testData);

    U32 size = pdu.getBufferSize();
    // Should include header + offset(4) + data(5)
    ASSERT_GT(size, 0U);
    // Verify expected size
    U32 expectedSize = pdu.asHeader().getBufferSize() + 4 + static_cast<U32>(sizeof(testData));
    ASSERT_EQ(expectedSize, size);
}

TEST_F(PduTest, FileDataRoundTrip) {
    // Arrange - Create transmit PDU with test data
    FileDataPdu txPdu;
    const PduDirection direction = PduDirection::DIRECTION_TOWARD_RECEIVER;
    const Cfdp::Class::T txmMode = Cfdp::Class::CLASS_1;
    const EntityId sourceEid = 50;
    const TransactionSeq transactionSeq = 100;
    const EntityId destEid = 75;
    const U32 fileOffset = 1024;
    const U8 testData[] = {0xDE, 0xAD, 0xBE, 0xEF, 0xCA, 0xFE, 0xBA, 0xBE};
    const U16 dataSize = sizeof(testData);

    txPdu.initialize(direction, txmMode, sourceEid, transactionSeq, destEid, fileOffset, dataSize, testData);

    // Serialize to buffer
    U8 buffer1[512];
    Fw::Buffer txBuffer(buffer1, sizeof(buffer1));
    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());
    ASSERT_GT(txBuffer.getSize(), 0U);

    // Deserialize from buffer
    FileDataPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer1, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));

    // Verify header fields
    const PduHeader& header = rxPdu.asHeader();
    EXPECT_EQ(PduTypeEnum::FILE_DATA, header.getType());
    EXPECT_EQ(direction, header.getDirection());
    EXPECT_EQ(txmMode, header.getTxmMode());
    EXPECT_EQ(sourceEid, header.getSourceEid());
    EXPECT_EQ(transactionSeq, header.getTransactionSeq());
    EXPECT_EQ(destEid, header.getDestEid());

    // Verify file data fields
    EXPECT_EQ(fileOffset, rxPdu.getOffset());
    EXPECT_EQ(dataSize, rxPdu.getDataSize());
    ASSERT_NE(nullptr, rxPdu.getData());
    EXPECT_EQ(0, memcmp(testData, rxPdu.getData(), dataSize));
}

TEST_F(PduTest, FileDataEmptyPayload) {
    // Test with zero-length data
    FileDataPdu pdu;
    pdu.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_2, 1, 2, 3, 0, 0, nullptr);

    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));

    // Should encode successfully even with no data
    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, pdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());
    ASSERT_GT(txBuffer.getSize(), 0U);
}

TEST_F(PduTest, FileDataLargePayload) {
    // Test with maximum reasonable payload
    const U16 largeSize = 1024;
    U8 largeData[largeSize];
    for (U16 i = 0; i < largeSize; ++i) {
        largeData[i] = static_cast<U8>(i & 0xFF);
    }

    FileDataPdu pdu;
    pdu.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_2, 1, 2, 3, 999999, largeSize,
                   largeData);

    U8 buffer[2048];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));

    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, pdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());
    ASSERT_GT(txBuffer.getSize(), 0U);

    // Verify round-trip
    FileDataPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));
    EXPECT_EQ(largeSize, rxPdu.getDataSize());
    EXPECT_EQ(0, memcmp(largeData, rxPdu.getData(), largeSize));
}

// ======================================================================
// EOF PDU Tests
// ======================================================================

TEST_F(PduTest, EofBufferSize) {
    EofPdu pdu;
    pdu.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_2, 1, 2, 3,
                   ConditionCode::CONDITION_CODE_NO_ERROR, 0x12345678, 4096);

    U32 size = pdu.getBufferSize();
    // Should include header + directive(1) + condition(1) + checksum(4) + filesize(sizeof(FileSize))
    ASSERT_GT(size, 0U);
    U32 expectedSize = pdu.asHeader().getBufferSize() + static_cast<U32>(sizeof(U8)) + static_cast<U32>(sizeof(U8)) +
                       static_cast<U32>(sizeof(U32)) + static_cast<U32>(sizeof(FileSize));
    ASSERT_EQ(expectedSize, size);
}

TEST_F(PduTest, EofRoundTrip) {
    // Arrange - Create transmit PDU
    EofPdu txPdu;
    const PduDirection direction = PduDirection::DIRECTION_TOWARD_RECEIVER;
    const Cfdp::Class::T txmMode = Cfdp::Class::CLASS_1;
    const EntityId sourceEid = 50;
    const TransactionSeq transactionSeq = 100;
    const EntityId destEid = 75;
    const ConditionCode conditionCode = ConditionCode::CONDITION_CODE_NO_ERROR;
    const U32 checksum = 0xDEADBEEF;
    const FileSize fileSize = 65536;

    txPdu.initialize(direction, txmMode, sourceEid, transactionSeq, destEid, conditionCode, checksum, fileSize);

    // Serialize to buffer
    U8 buffer1[512];
    Fw::Buffer txBuffer(buffer1, sizeof(buffer1));
    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());
    ASSERT_GT(txBuffer.getSize(), 0U);

    // Deserialize from buffer
    EofPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer1, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));

    // Verify header fields
    const PduHeader& header = rxPdu.asHeader();
    EXPECT_EQ(PduTypeEnum::END_OF_FILE, header.getType());
    EXPECT_EQ(direction, header.getDirection());
    EXPECT_EQ(txmMode, header.getTxmMode());
    EXPECT_EQ(sourceEid, header.getSourceEid());
    EXPECT_EQ(transactionSeq, header.getTransactionSeq());
    EXPECT_EQ(destEid, header.getDestEid());

    // Verify EOF-specific fields
    EXPECT_EQ(conditionCode, rxPdu.getConditionCode());
    EXPECT_EQ(checksum, rxPdu.getChecksum());
    EXPECT_EQ(fileSize, rxPdu.getFileSize());
}

TEST_F(PduTest, EofWithError) {
    // Test with error condition code
    EofPdu txPdu;
    txPdu.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_2, 1, 2, 3,
                     ConditionCode::CONDITION_CODE_FILE_CHECKSUM_FAILURE, 0, 0);

    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));

    // Should encode successfully even with error condition
    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());
    ASSERT_GT(txBuffer.getSize(), 0U);

    // Verify round-trip
    EofPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));
    EXPECT_EQ(ConditionCode::CONDITION_CODE_FILE_CHECKSUM_FAILURE, rxPdu.getConditionCode());
}

TEST_F(PduTest, EofZeroValues) {
    // Test with all zero values
    EofPdu txPdu;
    txPdu.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_2, 1, 2, 3,
                     ConditionCode::CONDITION_CODE_NO_ERROR, 0, 0);

    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));

    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());
    ASSERT_GT(txBuffer.getSize(), 0U);

    // Verify round-trip
    EofPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));
    EXPECT_EQ(0U, rxPdu.getChecksum());
    EXPECT_EQ(0U, rxPdu.getFileSize());
}

TEST_F(PduTest, EofLargeValues) {
    // Test with maximum U32 values
    EofPdu txPdu;
    txPdu.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_2, 1, 2, 3,
                     ConditionCode::CONDITION_CODE_NO_ERROR, 0xFFFFFFFF, 0xFFFFFFFF);

    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));

    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());

    // Verify round-trip
    EofPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));
    EXPECT_EQ(0xFFFFFFFFU, rxPdu.getChecksum());
    EXPECT_EQ(0xFFFFFFFFU, rxPdu.getFileSize());
}

// ======================================================================
// FIN PDU Tests
// ======================================================================

TEST_F(PduTest, FinBufferSize) {
    FinPdu pdu;
    pdu.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, 1, 2, 3,
                   ConditionCode::CONDITION_CODE_NO_ERROR, FinDeliveryCode::FIN_DELIVERY_CODE_COMPLETE,
                   FinFileStatus::FIN_FILE_STATUS_RETAINED);

    U32 size = pdu.getBufferSize();
    // Should include header + directive(1) + flags(1) = header + 2
    ASSERT_GT(size, 0U);
    U32 expectedSize = pdu.asHeader().getBufferSize() + 2;
    ASSERT_EQ(expectedSize, size);
}

TEST_F(PduTest, FinRoundTrip) {
    // Arrange - Create transmit PDU
    FinPdu txPdu;
    const PduDirection direction = PduDirection::DIRECTION_TOWARD_SENDER;
    const Cfdp::Class::T txmMode = Cfdp::Class::CLASS_2;
    const EntityId sourceEid = 50;
    const TransactionSeq transactionSeq = 100;
    const EntityId destEid = 75;
    const ConditionCode conditionCode = ConditionCode::CONDITION_CODE_NO_ERROR;
    const FinDeliveryCode deliveryCode = FinDeliveryCode::FIN_DELIVERY_CODE_COMPLETE;
    const FinFileStatus fileStatus = FinFileStatus::FIN_FILE_STATUS_RETAINED;

    txPdu.initialize(direction, txmMode, sourceEid, transactionSeq, destEid, conditionCode, deliveryCode, fileStatus);

    // Serialize to buffer
    U8 buffer1[512];
    Fw::Buffer txBuffer(buffer1, sizeof(buffer1));
    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());
    ASSERT_GT(txBuffer.getSize(), 0U);

    // Deserialize from buffer
    FinPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer1, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));

    // Verify header fields
    const PduHeader& header = rxPdu.asHeader();
    EXPECT_EQ(PduTypeEnum::FINISHED, header.getType());
    EXPECT_EQ(direction, header.getDirection());
    EXPECT_EQ(txmMode, header.getTxmMode());
    EXPECT_EQ(sourceEid, header.getSourceEid());
    EXPECT_EQ(transactionSeq, header.getTransactionSeq());
    EXPECT_EQ(destEid, header.getDestEid());

    // Verify FIN-specific fields
    EXPECT_EQ(conditionCode, rxPdu.getConditionCode());
    EXPECT_EQ(deliveryCode, rxPdu.getDeliveryCode());
    EXPECT_EQ(fileStatus, rxPdu.getFileStatus());
}

TEST_F(PduTest, FinWithError) {
    // Test with error condition code
    FinPdu txPdu;
    txPdu.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, 1, 2, 3,
                     ConditionCode::CONDITION_CODE_FILE_CHECKSUM_FAILURE, FinDeliveryCode::FIN_DELIVERY_CODE_INCOMPLETE,
                     FinFileStatus::FIN_FILE_STATUS_DISCARDED);

    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));

    // Should encode successfully even with error condition
    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());
    ASSERT_GT(txBuffer.getSize(), 0U);

    // Verify round-trip
    FinPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));
    EXPECT_EQ(ConditionCode::CONDITION_CODE_FILE_CHECKSUM_FAILURE, rxPdu.getConditionCode());
    EXPECT_EQ(static_cast<U8>(FinDeliveryCode::FIN_DELIVERY_CODE_INCOMPLETE), static_cast<U8>(rxPdu.getDeliveryCode()));
    EXPECT_EQ(static_cast<U8>(FinFileStatus::FIN_FILE_STATUS_DISCARDED), static_cast<U8>(rxPdu.getFileStatus()));
}

TEST_F(PduTest, FinDeliveryIncomplete) {
    // Test with incomplete delivery
    FinPdu txPdu;
    txPdu.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, 1, 2, 3,
                     ConditionCode::CONDITION_CODE_NO_ERROR, FinDeliveryCode::FIN_DELIVERY_CODE_INCOMPLETE,
                     FinFileStatus::FIN_FILE_STATUS_RETAINED);

    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));

    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());
    ASSERT_GT(txBuffer.getSize(), 0U);

    // Verify round-trip
    FinPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));
    EXPECT_EQ(static_cast<U8>(FinDeliveryCode::FIN_DELIVERY_CODE_INCOMPLETE), static_cast<U8>(rxPdu.getDeliveryCode()));
    EXPECT_EQ(static_cast<U8>(FinFileStatus::FIN_FILE_STATUS_RETAINED), static_cast<U8>(rxPdu.getFileStatus()));
}

TEST_F(PduTest, FinFileStatusDiscarded) {
    // Test with file discarded
    FinPdu txPdu;
    txPdu.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, 1, 2, 3,
                     ConditionCode::CONDITION_CODE_NO_ERROR, FinDeliveryCode::FIN_DELIVERY_CODE_COMPLETE,
                     FinFileStatus::FIN_FILE_STATUS_DISCARDED);

    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));

    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());

    // Verify round-trip
    FinPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));
    EXPECT_EQ(static_cast<U8>(FinDeliveryCode::FIN_DELIVERY_CODE_COMPLETE), static_cast<U8>(rxPdu.getDeliveryCode()));
    EXPECT_EQ(static_cast<U8>(FinFileStatus::FIN_FILE_STATUS_DISCARDED), static_cast<U8>(rxPdu.getFileStatus()));
}

TEST_F(PduTest, FinFileStatusDiscardedFilestore) {
    // Test with file discarded by filestore
    FinPdu txPdu;
    txPdu.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, 1, 2, 3,
                     ConditionCode::CONDITION_CODE_FILESTORE_REJECTION, FinDeliveryCode::FIN_DELIVERY_CODE_COMPLETE,
                     FinFileStatus::FIN_FILE_STATUS_DISCARDED_FILESTORE);

    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));

    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());

    // Verify round-trip
    FinPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));
    EXPECT_EQ(ConditionCode::CONDITION_CODE_FILESTORE_REJECTION, rxPdu.getConditionCode());
    EXPECT_EQ(FinDeliveryCode::FIN_DELIVERY_CODE_COMPLETE, rxPdu.getDeliveryCode());
    EXPECT_EQ(static_cast<U8>(FinFileStatus::FIN_FILE_STATUS_DISCARDED_FILESTORE),
              static_cast<U8>(rxPdu.getFileStatus()));
}

TEST_F(PduTest, FinBitPackingValidation) {
    // Test all combinations to verify bit packing is correct
    const FinDeliveryCode deliveryCodes[] = {FinDeliveryCode::FIN_DELIVERY_CODE_COMPLETE,
                                             FinDeliveryCode::FIN_DELIVERY_CODE_INCOMPLETE};
    const FinFileStatus fileStatuses[] = {
        FinFileStatus::FIN_FILE_STATUS_DISCARDED, FinFileStatus::FIN_FILE_STATUS_DISCARDED_FILESTORE,
        FinFileStatus::FIN_FILE_STATUS_RETAINED, FinFileStatus::FIN_FILE_STATUS_UNREPORTED};

    for (const auto& deliveryCode : deliveryCodes) {
        for (const auto& fileStatus : fileStatuses) {
            FinPdu txPdu;
            txPdu.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, 1, 2, 3,
                             ConditionCode::CONDITION_CODE_NO_ERROR, deliveryCode, fileStatus);

            U8 buffer[512];
            Fw::Buffer txBuffer(buffer, sizeof(buffer));
            // Serialize using SerialBuffer wrapper
            Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
            txBuffer.setSize(sb_txBuffer.getSize());

            FinPdu rxPdu;
            const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
            // Deserialize using SerialBuffer wrapper
            Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
            sb_rxBuffer.setBuffLen(rxBuffer.getSize());
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));

            EXPECT_EQ(deliveryCode, rxPdu.getDeliveryCode())
                << "Delivery code mismatch for combination: delivery=" << static_cast<int>(deliveryCode)
                << " fileStatus=" << static_cast<int>(fileStatus);
            EXPECT_EQ(fileStatus, rxPdu.getFileStatus())
                << "File status mismatch for combination: delivery=" << static_cast<int>(deliveryCode)
                << " fileStatus=" << static_cast<int>(fileStatus);
        }
    }
}

// ======================================================================
// ACK PDU Tests
// ======================================================================

TEST_F(PduTest, AckBufferSize) {
    AckPdu pdu;
    pdu.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, 1, 2, 3,
                   FileDirective::FILE_DIRECTIVE_END_OF_FILE, 0, ConditionCode::CONDITION_CODE_NO_ERROR,
                   AckTxnStatus::ACK_TXN_STATUS_ACTIVE);

    U32 size = pdu.getBufferSize();
    // Should include header + directive(1) + directive_and_subtype(1) + cc_and_status(1) = header + 3
    ASSERT_GT(size, 0U);
    U32 expectedSize = pdu.asHeader().getBufferSize() + 3;
    ASSERT_EQ(expectedSize, size);
}

TEST_F(PduTest, AckRoundTrip) {
    // Arrange - Create transmit PDU
    AckPdu txPdu;
    const PduDirection direction = PduDirection::DIRECTION_TOWARD_SENDER;
    const Cfdp::Class::T txmMode = Cfdp::Class::CLASS_2;
    const EntityId sourceEid = 50;
    const TransactionSeq transactionSeq = 100;
    const EntityId destEid = 75;
    const FileDirective directiveCode = FileDirective::FILE_DIRECTIVE_END_OF_FILE;
    const U8 directiveSubtypeCode = 0;
    const ConditionCode conditionCode = ConditionCode::CONDITION_CODE_NO_ERROR;
    const AckTxnStatus transactionStatus = AckTxnStatus::ACK_TXN_STATUS_ACTIVE;

    txPdu.initialize(direction, txmMode, sourceEid, transactionSeq, destEid, directiveCode, directiveSubtypeCode,
                     conditionCode, transactionStatus);

    // Serialize to buffer
    U8 buffer1[512];
    Fw::Buffer txBuffer(buffer1, sizeof(buffer1));
    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());
    ASSERT_GT(txBuffer.getSize(), 0U);

    // Deserialize from buffer
    AckPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer1, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));

    // Verify header fields
    const PduHeader& header = rxPdu.asHeader();
    EXPECT_EQ(PduTypeEnum::ACKNOWLEDGMENT, header.getType());
    EXPECT_EQ(direction, header.getDirection());
    EXPECT_EQ(txmMode, header.getTxmMode());
    EXPECT_EQ(sourceEid, header.getSourceEid());
    EXPECT_EQ(transactionSeq, header.getTransactionSeq());
    EXPECT_EQ(destEid, header.getDestEid());

    // Verify ACK-specific fields
    EXPECT_EQ(directiveCode, rxPdu.getDirectiveCode());
    EXPECT_EQ(directiveSubtypeCode, rxPdu.getDirectiveSubtypeCode());
    EXPECT_EQ(conditionCode, rxPdu.getConditionCode());
    EXPECT_EQ(transactionStatus, rxPdu.getTransactionStatus());
}

TEST_F(PduTest, AckForEof) {
    // Test ACK for EOF directive
    AckPdu txPdu;
    txPdu.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, 1, 2, 3,
                     FileDirective::FILE_DIRECTIVE_END_OF_FILE, 0, ConditionCode::CONDITION_CODE_NO_ERROR,
                     AckTxnStatus::ACK_TXN_STATUS_ACTIVE);

    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));

    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());
    ASSERT_GT(txBuffer.getSize(), 0U);

    // Verify round-trip
    AckPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));
    EXPECT_EQ(FileDirective::FILE_DIRECTIVE_END_OF_FILE, rxPdu.getDirectiveCode());
    EXPECT_EQ(ConditionCode::CONDITION_CODE_NO_ERROR, rxPdu.getConditionCode());
    EXPECT_EQ(AckTxnStatus::ACK_TXN_STATUS_ACTIVE, rxPdu.getTransactionStatus());
}

TEST_F(PduTest, AckForFin) {
    // Test ACK for FIN directive
    AckPdu txPdu;
    txPdu.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_2, 1, 2, 3,
                     FileDirective::FILE_DIRECTIVE_FIN, 0, ConditionCode::CONDITION_CODE_NO_ERROR,
                     AckTxnStatus::ACK_TXN_STATUS_TERMINATED);

    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));

    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());
    ASSERT_GT(txBuffer.getSize(), 0U);

    // Verify round-trip
    AckPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));
    EXPECT_EQ(FileDirective::FILE_DIRECTIVE_FIN, rxPdu.getDirectiveCode());
    EXPECT_EQ(AckTxnStatus::ACK_TXN_STATUS_TERMINATED, rxPdu.getTransactionStatus());
}

TEST_F(PduTest, AckWithError) {
    // Test ACK with error condition code
    AckPdu txPdu;
    txPdu.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, 1, 2, 3,
                     FileDirective::FILE_DIRECTIVE_END_OF_FILE, 0, ConditionCode::CONDITION_CODE_FILE_CHECKSUM_FAILURE,
                     AckTxnStatus::ACK_TXN_STATUS_TERMINATED);

    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));

    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());
    ASSERT_GT(txBuffer.getSize(), 0U);

    // Verify round-trip
    AckPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));
    EXPECT_EQ(ConditionCode::CONDITION_CODE_FILE_CHECKSUM_FAILURE, rxPdu.getConditionCode());
    EXPECT_EQ(AckTxnStatus::ACK_TXN_STATUS_TERMINATED, rxPdu.getTransactionStatus());
}

TEST_F(PduTest, AckWithSubtype) {
    // Test ACK with non-zero subtype code
    AckPdu txPdu;
    const U8 subtypeCode = 5;
    txPdu.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, 1, 2, 3,
                     FileDirective::FILE_DIRECTIVE_FIN, subtypeCode, ConditionCode::CONDITION_CODE_NO_ERROR,
                     AckTxnStatus::ACK_TXN_STATUS_ACTIVE);

    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));

    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());

    // Verify round-trip
    AckPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));
    EXPECT_EQ(subtypeCode, rxPdu.getDirectiveSubtypeCode());
}

TEST_F(PduTest, AckBitPackingValidation) {
    // Test various combinations to verify bit packing is correct
    const FileDirective directives[] = {FileDirective::FILE_DIRECTIVE_END_OF_FILE, FileDirective::FILE_DIRECTIVE_FIN};
    const AckTxnStatus statuses[] = {AckTxnStatus::ACK_TXN_STATUS_UNDEFINED, AckTxnStatus::ACK_TXN_STATUS_ACTIVE,
                                     AckTxnStatus::ACK_TXN_STATUS_TERMINATED,
                                     AckTxnStatus::ACK_TXN_STATUS_UNRECOGNIZED};
    const ConditionCode conditions[] = {ConditionCode::CONDITION_CODE_NO_ERROR,
                                        ConditionCode::CONDITION_CODE_FILE_CHECKSUM_FAILURE};

    for (const auto& directive : directives) {
        for (const auto& status : statuses) {
            for (const auto& condition : conditions) {
                AckPdu txPdu;
                txPdu.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, 1, 2, 3, directive, 0,
                                 condition, status);

                U8 buffer[512];
                Fw::Buffer txBuffer(buffer, sizeof(buffer));
                // Serialize using SerialBuffer wrapper
                Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
                ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
                txBuffer.setSize(sb_txBuffer.getSize());

                AckPdu rxPdu;
                const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
                // Deserialize using SerialBuffer wrapper
                Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
                sb_rxBuffer.setBuffLen(rxBuffer.getSize());
                ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));

                EXPECT_EQ(directive, rxPdu.getDirectiveCode())
                    << "Directive mismatch for combination: dir=" << static_cast<int>(directive)
                    << " status=" << static_cast<int>(status) << " condition=" << static_cast<int>(condition);
                EXPECT_EQ(status, rxPdu.getTransactionStatus())
                    << "Status mismatch for combination: dir=" << static_cast<int>(directive)
                    << " status=" << static_cast<int>(status) << " condition=" << static_cast<int>(condition);
                EXPECT_EQ(condition, rxPdu.getConditionCode())
                    << "Condition mismatch for combination: dir=" << static_cast<int>(directive)
                    << " status=" << static_cast<int>(status) << " condition=" << static_cast<int>(condition);
            }
        }
    }
}

// ======================================================================
// NAK PDU Tests
// ======================================================================

TEST_F(PduTest, NakBufferSize) {
    NakPdu pdu;
    pdu.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, 1, 2, 3, 100, 500);

    U32 size = pdu.getBufferSize();
    // Should include header + directive(1) + scope_start(4) + scope_end(4) = header + 9
    ASSERT_GT(size, 0U);
    U32 expectedSize = pdu.asHeader().getBufferSize() + 9;
    ASSERT_EQ(expectedSize, size);
}

TEST_F(PduTest, NakRoundTrip) {
    // Arrange - Create transmit PDU
    NakPdu txPdu;
    const PduDirection direction = PduDirection::DIRECTION_TOWARD_SENDER;
    const Cfdp::Class::T txmMode = Cfdp::Class::CLASS_2;
    const EntityId sourceEid = 50;
    const TransactionSeq transactionSeq = 100;
    const EntityId destEid = 75;
    const FileSize scopeStart = 1024;
    const FileSize scopeEnd = 8192;

    txPdu.initialize(direction, txmMode, sourceEid, transactionSeq, destEid, scopeStart, scopeEnd);

    // Serialize to buffer
    U8 buffer1[512];
    Fw::Buffer txBuffer(buffer1, sizeof(buffer1));
    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());
    ASSERT_GT(txBuffer.getSize(), 0U);

    // Deserialize from buffer
    NakPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer1, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));

    // Verify header fields
    const PduHeader& header = rxPdu.asHeader();
    EXPECT_EQ(PduTypeEnum::NEGATIVE_ACK, header.getType());
    EXPECT_EQ(direction, header.getDirection());
    EXPECT_EQ(txmMode, header.getTxmMode());
    EXPECT_EQ(sourceEid, header.getSourceEid());
    EXPECT_EQ(transactionSeq, header.getTransactionSeq());
    EXPECT_EQ(destEid, header.getDestEid());

    // Verify NAK-specific fields
    EXPECT_EQ(scopeStart, rxPdu.getScopeStart());
    EXPECT_EQ(scopeEnd, rxPdu.getScopeEnd());
}

TEST_F(PduTest, NakZeroScope) {
    // Test NAK with zero scope (start of file)
    NakPdu txPdu;
    txPdu.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, 1, 2, 3, 0, 1024);

    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));

    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());
    ASSERT_GT(txBuffer.getSize(), 0U);

    // Verify round-trip
    NakPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));
    EXPECT_EQ(0U, rxPdu.getScopeStart());
    EXPECT_EQ(1024U, rxPdu.getScopeEnd());
}

TEST_F(PduTest, NakLargeScope) {
    // Test NAK with large file offsets
    NakPdu txPdu;
    const FileSize largeStart = 0xFFFF0000;
    const FileSize largeEnd = 0xFFFFFFFF;
    txPdu.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, 1, 2, 3, largeStart, largeEnd);

    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));

    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());
    ASSERT_GT(txBuffer.getSize(), 0U);

    // Verify round-trip
    NakPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));
    EXPECT_EQ(largeStart, rxPdu.getScopeStart());
    EXPECT_EQ(largeEnd, rxPdu.getScopeEnd());
}

TEST_F(PduTest, NakSingleByte) {
    // Test NAK for single byte gap
    NakPdu txPdu;
    txPdu.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, 1, 2, 3, 1000, 1001);

    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));

    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());

    // Verify round-trip
    NakPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));
    EXPECT_EQ(1000U, rxPdu.getScopeStart());
    EXPECT_EQ(1001U, rxPdu.getScopeEnd());
}

TEST_F(PduTest, NakMultipleCombinations) {
    // Test various scope combinations
    const FileSize testScopes[][2] = {
        {0, 100}, {512, 1024}, {4096, 8192}, {0x10000, 0x20000}, {0x80000000, 0x90000000}};

    for (const auto& scope : testScopes) {
        NakPdu txPdu;
        txPdu.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, 10, 20, 30, scope[0], scope[1]);

        U8 buffer[512];
        Fw::Buffer txBuffer(buffer, sizeof(buffer));
        // Serialize using SerialBuffer wrapper
        Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
        txBuffer.setSize(sb_txBuffer.getSize());

        NakPdu rxPdu;
        const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
        // Deserialize using SerialBuffer wrapper
        Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
        sb_rxBuffer.setBuffLen(rxBuffer.getSize());
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));

        EXPECT_EQ(scope[0], rxPdu.getScopeStart()) << "Scope start mismatch for range: " << scope[0] << "-" << scope[1];
        EXPECT_EQ(scope[1], rxPdu.getScopeEnd()) << "Scope end mismatch for range: " << scope[0] << "-" << scope[1];
    }
}

TEST_F(PduTest, NakWithSingleSegment) {
    // Test NAK PDU with one segment request
    NakPdu txPdu;
    const FileSize scopeStart = 0;
    const FileSize scopeEnd = 4096;
    const FileSize segStart = 1024;
    const FileSize segEnd = 2048;

    txPdu.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, 1, 2, 3, scopeStart, scopeEnd);

    ASSERT_TRUE(txPdu.addSegment(segStart, segEnd));
    EXPECT_EQ(1, txPdu.getNumSegments());

    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));
    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());

    // Verify round-trip
    NakPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));

    EXPECT_EQ(scopeStart, rxPdu.getScopeStart());
    EXPECT_EQ(scopeEnd, rxPdu.getScopeEnd());
    EXPECT_EQ(1, rxPdu.getNumSegments());
    EXPECT_EQ(segStart, rxPdu.getSegment(0).offsetStart);
    EXPECT_EQ(segEnd, rxPdu.getSegment(0).offsetEnd);
}

TEST_F(PduTest, NakWithMultipleSegments) {
    // Test NAK PDU with multiple segment requests
    NakPdu txPdu;
    const FileSize scopeStart = 0;
    const FileSize scopeEnd = 10000;

    txPdu.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, 1, 2, 3, scopeStart, scopeEnd);

    // Add 5 segments representing gaps in received data
    ASSERT_TRUE(txPdu.addSegment(100, 200));
    ASSERT_TRUE(txPdu.addSegment(500, 750));
    ASSERT_TRUE(txPdu.addSegment(1000, 1500));
    ASSERT_TRUE(txPdu.addSegment(3000, 4000));
    ASSERT_TRUE(txPdu.addSegment(8000, 9000));
    EXPECT_EQ(5, txPdu.getNumSegments());

    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));
    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());

    // Verify round-trip
    NakPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));

    EXPECT_EQ(scopeStart, rxPdu.getScopeStart());
    EXPECT_EQ(scopeEnd, rxPdu.getScopeEnd());
    EXPECT_EQ(5, rxPdu.getNumSegments());

    // Verify each segment
    EXPECT_EQ(100, rxPdu.getSegment(0).offsetStart);
    EXPECT_EQ(200, rxPdu.getSegment(0).offsetEnd);
    EXPECT_EQ(500, rxPdu.getSegment(1).offsetStart);
    EXPECT_EQ(750, rxPdu.getSegment(1).offsetEnd);
    EXPECT_EQ(1000, rxPdu.getSegment(2).offsetStart);
    EXPECT_EQ(1500, rxPdu.getSegment(2).offsetEnd);
    EXPECT_EQ(3000, rxPdu.getSegment(3).offsetStart);
    EXPECT_EQ(4000, rxPdu.getSegment(3).offsetEnd);
    EXPECT_EQ(8000, rxPdu.getSegment(4).offsetStart);
    EXPECT_EQ(9000, rxPdu.getSegment(4).offsetEnd);
}

TEST_F(PduTest, NakWithMaxSegments) {
    // Test NAK PDU with maximum number of segments (58)
    NakPdu txPdu;
    const FileSize scopeStart = 0;
    const FileSize scopeEnd = 100000;

    txPdu.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, 1, 2, 3, scopeStart, scopeEnd);

    // Add 58 segments (NakMaxSegments)
    for (U8 i = 0; i < 58; i++) {
        FileSize start = i * 1000;
        FileSize end = start + 500;
        ASSERT_TRUE(txPdu.addSegment(start, end)) << "Failed to add segment " << static_cast<int>(i);
    }
    EXPECT_EQ(58, txPdu.getNumSegments());

    // Try to add one more - should fail
    EXPECT_FALSE(txPdu.addSegment(60000, 61000));
    EXPECT_EQ(58, txPdu.getNumSegments());

    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));
    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());

    // Verify round-trip
    NakPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));

    EXPECT_EQ(scopeStart, rxPdu.getScopeStart());
    EXPECT_EQ(scopeEnd, rxPdu.getScopeEnd());
    EXPECT_EQ(58, rxPdu.getNumSegments());

    // Spot check a few segments
    EXPECT_EQ(0, rxPdu.getSegment(0).offsetStart);
    EXPECT_EQ(500, rxPdu.getSegment(0).offsetEnd);
    EXPECT_EQ(10000, rxPdu.getSegment(10).offsetStart);
    EXPECT_EQ(10500, rxPdu.getSegment(10).offsetEnd);
    EXPECT_EQ(57000, rxPdu.getSegment(57).offsetStart);
    EXPECT_EQ(57500, rxPdu.getSegment(57).offsetEnd);
}

TEST_F(PduTest, NakClearSegments) {
    // Test clearSegments() functionality
    NakPdu pdu;
    pdu.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, 1, 2, 3, 0, 4096);

    // Add segments
    ASSERT_TRUE(pdu.addSegment(100, 200));
    ASSERT_TRUE(pdu.addSegment(300, 400));
    EXPECT_EQ(2, pdu.getNumSegments());

    // Clear and verify
    pdu.clearSegments();
    EXPECT_EQ(0, pdu.getNumSegments());

    // Should be able to add new segments
    ASSERT_TRUE(pdu.addSegment(500, 600));
    EXPECT_EQ(1, pdu.getNumSegments());
}

TEST_F(PduTest, NakBufferSizeWithSegments) {
    // Test that bufferSize() correctly accounts for segments
    NakPdu pdu;
    pdu.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, 1, 2, 3, 0, 4096);

    U32 baseSizeNoSegments = pdu.getBufferSize();

    // Add one segment
    ASSERT_TRUE(pdu.addSegment(100, 200));
    U32 sizeWithOneSegment = pdu.getBufferSize();
    EXPECT_EQ(baseSizeNoSegments + 8, sizeWithOneSegment);  // 2 * sizeof(FileSize) = 8

    // Add another segment
    ASSERT_TRUE(pdu.addSegment(300, 400));
    U32 sizeWithTwoSegments = pdu.getBufferSize();
    EXPECT_EQ(baseSizeNoSegments + 16, sizeWithTwoSegments);  // 4 * sizeof(FileSize) = 16
}

// ======================================================================
// TLV Tests
// ======================================================================

TEST_F(PduTest, TlvCreateWithEntityId) {
    // Test creating TLV with entity ID
    Tlv tlv;
    const EntityId testEid = 42;

    tlv.initialize(testEid);

    EXPECT_EQ(TlvType::TLV_TYPE_ENTITY_ID, tlv.getType());
    EXPECT_EQ(sizeof(EntityId), tlv.getData().getLength());
    EXPECT_EQ(testEid, tlv.getData().getEntityId());
}

TEST_F(PduTest, TlvCreateWithRawData) {
    // Test creating TLV with raw data
    Tlv tlv;
    const U8 testData[] = {0x01, 0x02, 0x03, 0x04, 0x05};
    const U8 testDataLen = sizeof(testData);

    tlv.initialize(TlvType::TLV_TYPE_MESSAGE_TO_USER, testData, testDataLen);

    EXPECT_EQ(TlvType::TLV_TYPE_MESSAGE_TO_USER, tlv.getType());
    EXPECT_EQ(testDataLen, tlv.getData().getLength());
    EXPECT_EQ(0, memcmp(testData, tlv.getData().getData(), testDataLen));
}

TEST_F(PduTest, TlvEncodedSize) {
    // Test TLV encoded size calculation
    Tlv tlv;
    const U8 testData[] = {0xAA, 0xBB, 0xCC};

    tlv.initialize(TlvType::TLV_TYPE_FLOW_LABEL, testData, sizeof(testData));

    // Type(1) + Length(1) + Data(3) = 5
    EXPECT_EQ(5U, tlv.getEncodedSize());
}

TEST_F(PduTest, TlvEncodeDecodeEntityId) {
    // Test encoding and decoding entity ID TLV
    Tlv txTlv;
    const EntityId testEid = 123;
    txTlv.initialize(testEid);

    U8 buffer[256];
    Fw::SerialBuffer serialBuffer(buffer, sizeof(buffer));

    // Encode
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txTlv.toSerialBuffer(serialBuffer));

    // Decode
    serialBuffer.resetSer();
    serialBuffer.fill();
    Tlv rxTlv;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxTlv.fromSerialBuffer(serialBuffer));

    // Verify
    EXPECT_EQ(TlvType::TLV_TYPE_ENTITY_ID, rxTlv.getType());
    EXPECT_EQ(testEid, rxTlv.getData().getEntityId());
}

TEST_F(PduTest, TlvEncodeDecodeRawData) {
    // Test encoding and decoding raw data TLV
    Tlv txTlv;
    const U8 testData[] = {0xDE, 0xAD, 0xBE, 0xEF};
    txTlv.initialize(TlvType::TLV_TYPE_MESSAGE_TO_USER, testData, sizeof(testData));

    U8 buffer[256];
    Fw::SerialBuffer serialBuffer(buffer, sizeof(buffer));

    // Encode
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txTlv.toSerialBuffer(serialBuffer));

    // Decode
    serialBuffer.resetSer();
    serialBuffer.fill();
    Tlv rxTlv;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxTlv.fromSerialBuffer(serialBuffer));

    // Verify
    EXPECT_EQ(TlvType::TLV_TYPE_MESSAGE_TO_USER, rxTlv.getType());
    EXPECT_EQ(sizeof(testData), rxTlv.getData().getLength());
    EXPECT_EQ(0, memcmp(testData, rxTlv.getData().getData(), sizeof(testData)));
}

TEST_F(PduTest, TlvEncodeDecodeMaxData) {
    // Test TLV with maximum data length (255 bytes)
    Tlv txTlv;
    U8 testData[255];
    for (U16 i = 0; i < 255; i++) {
        testData[i] = static_cast<U8>(i);
    }
    txTlv.initialize(TlvType::TLV_TYPE_MESSAGE_TO_USER, testData, 255);

    U8 buffer[512];
    Fw::SerialBuffer serialBuffer(buffer, sizeof(buffer));

    // Encode
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txTlv.toSerialBuffer(serialBuffer));

    // Decode
    serialBuffer.resetSer();
    serialBuffer.fill();
    Tlv rxTlv;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxTlv.fromSerialBuffer(serialBuffer));

    // Verify
    EXPECT_EQ(255, rxTlv.getData().getLength());
    EXPECT_EQ(0, memcmp(testData, rxTlv.getData().getData(), 255));
}

// ======================================================================
// TlvList Tests
// ======================================================================

TEST_F(PduTest, TlvListAppendUpToMax) {
    // Test appending TLVs up to maximum (4)
    TlvList list;

    for (U8 i = 0; i < MaxTlv; i++) {
        Tlv tlv;
        tlv.initialize(static_cast<EntityId>(100 + i));
        ASSERT_TRUE(list.appendTlv(tlv)) << "Failed to append TLV " << static_cast<int>(i);
    }

    EXPECT_EQ(MaxTlv, list.getNumTlv());
}

TEST_F(PduTest, TlvListRejectWhenFull) {
    // Test that appending fails when list is full
    TlvList list;

    // Fill the list
    for (U8 i = 0; i < MaxTlv; i++) {
        Tlv tlv;
        tlv.initialize(static_cast<EntityId>(i));
        ASSERT_TRUE(list.appendTlv(tlv));
    }

    // Try to add one more - should fail
    Tlv extraTlv;
    extraTlv.initialize(999);
    EXPECT_FALSE(list.appendTlv(extraTlv));
    EXPECT_EQ(MaxTlv, list.getNumTlv());
}

TEST_F(PduTest, TlvListClear) {
    // Test clearing TLV list
    TlvList list;

    // Add some TLVs
    for (U8 i = 0; i < 3; i++) {
        Tlv tlv;
        tlv.initialize(static_cast<EntityId>(i));
        ASSERT_TRUE(list.appendTlv(tlv));
    }
    EXPECT_EQ(3, list.getNumTlv());

    // Clear and verify
    list.clear();
    EXPECT_EQ(0, list.getNumTlv());

    // Should be able to add new TLVs
    Tlv tlv;
    tlv.initialize(100);
    ASSERT_TRUE(list.appendTlv(tlv));
    EXPECT_EQ(1, list.getNumTlv());
}

TEST_F(PduTest, TlvListEncodedSize) {
    // Test TLV list encoded size calculation
    TlvList list;

    // Add TLVs of different sizes
    Tlv tlv1;
    tlv1.initialize(42);  // Entity ID TLV
    ASSERT_TRUE(list.appendTlv(tlv1));

    const U8 data[] = {0x01, 0x02, 0x03};
    Tlv tlv2;
    tlv2.initialize(TlvType::TLV_TYPE_MESSAGE_TO_USER, data, sizeof(data));
    ASSERT_TRUE(list.appendTlv(tlv2));

    U32 expectedSize = tlv1.getEncodedSize() + tlv2.getEncodedSize();
    EXPECT_EQ(expectedSize, list.getEncodedSize());
}

TEST_F(PduTest, TlvListEncodeDecode) {
    // Test encoding and decoding TLV list
    TlvList txList;

    // Add multiple TLVs
    Tlv tlv1;
    tlv1.initialize(123);
    ASSERT_TRUE(txList.appendTlv(tlv1));

    const U8 data2[] = {0xAA, 0xBB};
    Tlv tlv2;
    tlv2.initialize(TlvType::TLV_TYPE_MESSAGE_TO_USER, data2, sizeof(data2));
    ASSERT_TRUE(txList.appendTlv(tlv2));

    const U8 data3[] = {0xDE, 0xAD, 0xBE, 0xEF};
    Tlv tlv3;
    tlv3.initialize(TlvType::TLV_TYPE_FLOW_LABEL, data3, sizeof(data3));
    ASSERT_TRUE(txList.appendTlv(tlv3));

    U8 buffer[512];
    Fw::SerialBuffer serialBuffer(buffer, sizeof(buffer));

    // Encode
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txList.toSerialBuffer(serialBuffer));
    U32 encodedSize = static_cast<U32>(serialBuffer.getSize());

    // Decode
    Fw::SerialBuffer decodeBuffer(buffer, encodedSize);
    decodeBuffer.fill();
    TlvList rxList;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxList.fromSerialBuffer(decodeBuffer));

    // Verify
    EXPECT_EQ(3, rxList.getNumTlv());
    EXPECT_EQ(TlvType::TLV_TYPE_ENTITY_ID, rxList.getTlv(0).getType());
    EXPECT_EQ(123, rxList.getTlv(0).getData().getEntityId());
    EXPECT_EQ(TlvType::TLV_TYPE_MESSAGE_TO_USER, rxList.getTlv(1).getType());
    EXPECT_EQ(TlvType::TLV_TYPE_FLOW_LABEL, rxList.getTlv(2).getType());
}

// ======================================================================
// EOF PDU with TLV Tests
// ======================================================================

TEST_F(PduTest, EofWithNoTlvs) {
    // Verify existing EOF tests work with TLV support (backward compatible)
    EofPdu txPdu;
    txPdu.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_2, 1, 2, 3,
                     ConditionCode::CONDITION_CODE_NO_ERROR, 0x12345678, 4096);

    EXPECT_EQ(0, txPdu.getNumTlv());

    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));
    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());

    // Verify round-trip
    EofPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));
    EXPECT_EQ(0, rxPdu.getNumTlv());
}

TEST_F(PduTest, EofWithOneTlv) {
    // Test EOF PDU with one TLV
    EofPdu txPdu;
    txPdu.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_2, 1, 2, 3,
                     ConditionCode::CONDITION_CODE_FILE_CHECKSUM_FAILURE, 0, 0);

    // Add entity ID TLV
    Tlv tlv;
    tlv.initialize(42);
    ASSERT_TRUE(txPdu.appendTlv(tlv));
    EXPECT_EQ(1, txPdu.getNumTlv());

    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));
    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());

    // Verify round-trip
    EofPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));

    EXPECT_EQ(ConditionCode::CONDITION_CODE_FILE_CHECKSUM_FAILURE, rxPdu.getConditionCode());
    EXPECT_EQ(1, rxPdu.getNumTlv());
    EXPECT_EQ(TlvType::TLV_TYPE_ENTITY_ID, rxPdu.getTlvList().getTlv(0).getType());
    EXPECT_EQ(42, rxPdu.getTlvList().getTlv(0).getData().getEntityId());
}

TEST_F(PduTest, EofWithMultipleTlvs) {
    // Test EOF PDU with multiple TLVs
    EofPdu txPdu;
    txPdu.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_2, 1, 2, 3,
                     ConditionCode::CONDITION_CODE_FILESTORE_REJECTION, 0xABCDEF, 2048);

    // Add entity ID TLV
    Tlv tlv1;
    tlv1.initialize(123);
    ASSERT_TRUE(txPdu.appendTlv(tlv1));

    // Add message to user TLV
    const U8 message[] = "Error: File rejected";
    Tlv tlv2;
    tlv2.initialize(TlvType::TLV_TYPE_MESSAGE_TO_USER, message, sizeof(message) - 1);
    ASSERT_TRUE(txPdu.appendTlv(tlv2));

    EXPECT_EQ(2, txPdu.getNumTlv());

    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));
    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());

    // Verify round-trip
    EofPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));

    EXPECT_EQ(2, rxPdu.getNumTlv());
    EXPECT_EQ(TlvType::TLV_TYPE_ENTITY_ID, rxPdu.getTlvList().getTlv(0).getType());
    EXPECT_EQ(TlvType::TLV_TYPE_MESSAGE_TO_USER, rxPdu.getTlvList().getTlv(1).getType());
}

TEST_F(PduTest, EofTlvBufferSize) {
    // Verify buffer size calculation includes TLVs
    EofPdu pdu1, pdu2;
    pdu1.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_2, 1, 2, 3,
                    ConditionCode::CONDITION_CODE_NO_ERROR, 0, 0);
    pdu2.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_2, 1, 2, 3,
                    ConditionCode::CONDITION_CODE_NO_ERROR, 0, 0);

    U32 sizeWithoutTlv = pdu1.getBufferSize();

    // Add TLV to second PDU
    Tlv tlv;
    tlv.initialize(42);
    ASSERT_TRUE(pdu2.appendTlv(tlv));

    U32 sizeWithTlv = pdu2.getBufferSize();
    EXPECT_EQ(sizeWithoutTlv + tlv.getEncodedSize(), sizeWithTlv);
}

TEST_F(PduTest, EofTlvRoundTripComplete) {
    // Comprehensive round-trip test with TLVs
    EofPdu txPdu;
    const PduDirection direction = PduDirection::DIRECTION_TOWARD_RECEIVER;
    const Cfdp::Class::T txmMode = Cfdp::Class::CLASS_2;
    const EntityId sourceEid = 10;
    const TransactionSeq transactionSeq = 20;
    const EntityId destEid = 30;
    const ConditionCode conditionCode = ConditionCode::CONDITION_CODE_FILE_SIZE_ERROR;
    const U32 checksum = 0xDEADBEEF;
    const FileSize fileSize = 8192;

    txPdu.initialize(direction, txmMode, sourceEid, transactionSeq, destEid, conditionCode, checksum, fileSize);

    // Add TLVs
    Tlv tlv1;
    tlv1.initialize(sourceEid);
    ASSERT_TRUE(txPdu.appendTlv(tlv1));

    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));
    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());

    // Decode
    EofPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));

    // Verify header
    EXPECT_EQ(direction, rxPdu.asHeader().getDirection());
    EXPECT_EQ(txmMode, rxPdu.asHeader().getTxmMode());
    EXPECT_EQ(sourceEid, rxPdu.asHeader().getSourceEid());
    EXPECT_EQ(transactionSeq, rxPdu.asHeader().getTransactionSeq());
    EXPECT_EQ(destEid, rxPdu.asHeader().getDestEid());

    // Verify EOF fields
    EXPECT_EQ(conditionCode, rxPdu.getConditionCode());
    EXPECT_EQ(checksum, rxPdu.getChecksum());
    EXPECT_EQ(fileSize, rxPdu.getFileSize());

    // Verify TLVs
    EXPECT_EQ(1, rxPdu.getNumTlv());
    EXPECT_EQ(sourceEid, rxPdu.getTlvList().getTlv(0).getData().getEntityId());
}

// ======================================================================
// FIN PDU with TLV Tests
// ======================================================================

TEST_F(PduTest, FinWithNoTlvs) {
    // Verify existing FIN tests work with TLV support (backward compatible)
    FinPdu txPdu;
    txPdu.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, 1, 2, 3,
                     ConditionCode::CONDITION_CODE_NO_ERROR, FinDeliveryCode::FIN_DELIVERY_CODE_COMPLETE,
                     FinFileStatus::FIN_FILE_STATUS_RETAINED);

    EXPECT_EQ(0, txPdu.getNumTlv());

    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));
    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());

    // Verify round-trip
    FinPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));
    EXPECT_EQ(0, rxPdu.getNumTlv());
}

TEST_F(PduTest, FinWithOneTlv) {
    // Test FIN PDU with one TLV
    FinPdu txPdu;
    txPdu.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, 1, 2, 3,
                     ConditionCode::CONDITION_CODE_FILE_CHECKSUM_FAILURE, FinDeliveryCode::FIN_DELIVERY_CODE_INCOMPLETE,
                     FinFileStatus::FIN_FILE_STATUS_DISCARDED);

    // Add entity ID TLV
    Tlv tlv;
    tlv.initialize(99);
    ASSERT_TRUE(txPdu.appendTlv(tlv));
    EXPECT_EQ(1, txPdu.getNumTlv());

    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));
    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());

    // Verify round-trip
    FinPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));

    EXPECT_EQ(ConditionCode::CONDITION_CODE_FILE_CHECKSUM_FAILURE, rxPdu.getConditionCode());
    EXPECT_EQ(static_cast<U8>(FinDeliveryCode::FIN_DELIVERY_CODE_INCOMPLETE), static_cast<U8>(rxPdu.getDeliveryCode()));
    EXPECT_EQ(static_cast<U8>(FinFileStatus::FIN_FILE_STATUS_DISCARDED), static_cast<U8>(rxPdu.getFileStatus()));
    EXPECT_EQ(1, rxPdu.getNumTlv());
    EXPECT_EQ(TlvType::TLV_TYPE_ENTITY_ID, rxPdu.getTlvList().getTlv(0).getType());
    EXPECT_EQ(99, rxPdu.getTlvList().getTlv(0).getData().getEntityId());
}

TEST_F(PduTest, FinWithMultipleTlvs) {
    // Test FIN PDU with multiple TLVs
    FinPdu txPdu;
    txPdu.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, 1, 2, 3,
                     ConditionCode::CONDITION_CODE_FILESTORE_REJECTION, FinDeliveryCode::FIN_DELIVERY_CODE_COMPLETE,
                     FinFileStatus::FIN_FILE_STATUS_DISCARDED_FILESTORE);

    // Add entity ID TLV
    Tlv tlv1;
    tlv1.initialize(456);
    ASSERT_TRUE(txPdu.appendTlv(tlv1));

    // Add message to user TLV
    const U8 message[] = "Transaction failed";
    Tlv tlv2;
    tlv2.initialize(TlvType::TLV_TYPE_MESSAGE_TO_USER, message, sizeof(message) - 1);
    ASSERT_TRUE(txPdu.appendTlv(tlv2));

    // Add flow label TLV
    const U8 flowLabel[] = {0x01, 0x02};
    Tlv tlv3;
    tlv3.initialize(TlvType::TLV_TYPE_FLOW_LABEL, flowLabel, sizeof(flowLabel));
    ASSERT_TRUE(txPdu.appendTlv(tlv3));

    EXPECT_EQ(3, txPdu.getNumTlv());

    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));
    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());

    // Verify round-trip
    FinPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));

    EXPECT_EQ(3, rxPdu.getNumTlv());
    EXPECT_EQ(TlvType::TLV_TYPE_ENTITY_ID, rxPdu.getTlvList().getTlv(0).getType());
    EXPECT_EQ(TlvType::TLV_TYPE_MESSAGE_TO_USER, rxPdu.getTlvList().getTlv(1).getType());
    EXPECT_EQ(TlvType::TLV_TYPE_FLOW_LABEL, rxPdu.getTlvList().getTlv(2).getType());
}

TEST_F(PduTest, FinTlvBufferSize) {
    // Verify buffer size calculation includes TLVs
    FinPdu pdu1, pdu2;
    pdu1.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, 1, 2, 3,
                    ConditionCode::CONDITION_CODE_NO_ERROR, FinDeliveryCode::FIN_DELIVERY_CODE_COMPLETE,
                    FinFileStatus::FIN_FILE_STATUS_RETAINED);
    pdu2.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, 1, 2, 3,
                    ConditionCode::CONDITION_CODE_NO_ERROR, FinDeliveryCode::FIN_DELIVERY_CODE_COMPLETE,
                    FinFileStatus::FIN_FILE_STATUS_RETAINED);

    U32 sizeWithoutTlv = pdu1.getBufferSize();

    // Add TLV to second PDU
    Tlv tlv;
    tlv.initialize(789);
    ASSERT_TRUE(pdu2.appendTlv(tlv));

    U32 sizeWithTlv = pdu2.getBufferSize();
    EXPECT_EQ(sizeWithoutTlv + tlv.getEncodedSize(), sizeWithTlv);
}

TEST_F(PduTest, FinTlvRoundTripComplete) {
    // Comprehensive round-trip test with TLVs
    FinPdu txPdu;
    const PduDirection direction = PduDirection::DIRECTION_TOWARD_SENDER;
    const Cfdp::Class::T txmMode = Cfdp::Class::CLASS_2;
    const EntityId sourceEid = 50;
    const TransactionSeq transactionSeq = 100;
    const EntityId destEid = 75;
    const ConditionCode conditionCode = ConditionCode::CONDITION_CODE_INACTIVITY_DETECTED;
    const FinDeliveryCode deliveryCode = FinDeliveryCode::FIN_DELIVERY_CODE_INCOMPLETE;
    const FinFileStatus fileStatus = FinFileStatus::FIN_FILE_STATUS_RETAINED;

    txPdu.initialize(direction, txmMode, sourceEid, transactionSeq, destEid, conditionCode, deliveryCode, fileStatus);

    // Add TLVs
    Tlv tlv1;
    tlv1.initialize(destEid);
    ASSERT_TRUE(txPdu.appendTlv(tlv1));

    const U8 msg[] = "Timeout";
    Tlv tlv2;
    tlv2.initialize(TlvType::TLV_TYPE_MESSAGE_TO_USER, msg, sizeof(msg) - 1);
    ASSERT_TRUE(txPdu.appendTlv(tlv2));

    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));
    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());

    // Decode
    FinPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));

    // Verify header
    EXPECT_EQ(direction, rxPdu.asHeader().getDirection());
    EXPECT_EQ(txmMode, rxPdu.asHeader().getTxmMode());
    EXPECT_EQ(sourceEid, rxPdu.asHeader().getSourceEid());
    EXPECT_EQ(transactionSeq, rxPdu.asHeader().getTransactionSeq());
    EXPECT_EQ(destEid, rxPdu.asHeader().getDestEid());

    // Verify FIN fields
    EXPECT_EQ(conditionCode, rxPdu.getConditionCode());
    EXPECT_EQ(deliveryCode, rxPdu.getDeliveryCode());
    EXPECT_EQ(fileStatus, rxPdu.getFileStatus());

    // Verify TLVs
    EXPECT_EQ(2, rxPdu.getNumTlv());
    EXPECT_EQ(destEid, rxPdu.getTlvList().getTlv(0).getData().getEntityId());
    EXPECT_EQ(0, memcmp(msg, rxPdu.getTlvList().getTlv(1).getData().getData(), sizeof(msg) - 1));
}

TEST_F(PduTest, FinWithMaxTlvs) {
    // Test FIN PDU with maximum number of TLVs (4)
    FinPdu txPdu;
    txPdu.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, 1, 2, 3,
                     ConditionCode::CONDITION_CODE_NO_ERROR, FinDeliveryCode::FIN_DELIVERY_CODE_COMPLETE,
                     FinFileStatus::FIN_FILE_STATUS_RETAINED);

    // Add 4 TLVs
    for (U8 i = 0; i < MaxTlv; i++) {
        Tlv tlv;
        tlv.initialize(static_cast<EntityId>(100 + i));
        ASSERT_TRUE(txPdu.appendTlv(tlv)) << "Failed to append TLV " << static_cast<int>(i);
    }
    EXPECT_EQ(MaxTlv, txPdu.getNumTlv());

    // Try to add one more - should fail
    Tlv extraTlv;
    extraTlv.initialize(999);
    EXPECT_FALSE(txPdu.appendTlv(extraTlv));

    // Verify round-trip with 4 TLVs
    U8 buffer[512];
    Fw::Buffer txBuffer(buffer, sizeof(buffer));
    // Serialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_txBuffer(txBuffer.getData(), txBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, txPdu.serializeTo(sb_txBuffer));
    txBuffer.setSize(sb_txBuffer.getSize());

    FinPdu rxPdu;
    const Fw::Buffer rxBuffer(buffer, txBuffer.getSize());
    // Deserialize using SerialBuffer wrapper
    Fw::SerialBuffer sb_rxBuffer(const_cast<U8*>(rxBuffer.getData()), rxBuffer.getSize());
    sb_rxBuffer.setBuffLen(rxBuffer.getSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, rxPdu.deserializeFrom(sb_rxBuffer));

    EXPECT_EQ(MaxTlv, rxPdu.getNumTlv());
    for (U8 i = 0; i < MaxTlv; i++) {
        EXPECT_EQ(100 + i, rxPdu.getTlvList().getTlv(i).getData().getEntityId());
    }
}

// ======================================================================
// Malformed TLV Tests
// ======================================================================

namespace {

// A flow label TLV that declares 3 value bytes but carries only 1
const U8 TRUNCATED_TLV[] = {static_cast<U8>(TlvType::TLV_TYPE_FLOW_LABEL), 3, 0x99};

// Offset of the big-endian 16-bit PDU data length in the PDU header
constexpr FwSizeType PDU_DATA_LENGTH_OFFSET = 1;

FwSizeType encodeTlv(const Tlv& tlv, U8* out, FwSizeType capacity) {
    Fw::SerialBuffer serialBuffer(out, capacity);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, tlv.toSerialBuffer(serialBuffer));
    return serialBuffer.getSize();
}

template <class PduType>
FwSizeType encodePdu(const PduType& pdu, U8* out, FwSizeType capacity) {
    Fw::SerialBuffer serialBuffer(out, capacity);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, pdu.serializeTo(serialBuffer));
    return serialBuffer.getSize();
}

template <class PduType>
Fw::SerializeStatus decodePdu(PduType& pdu, U8* bytes, FwSizeType size) {
    Fw::SerialBuffer serialBuffer(bytes, size);
    serialBuffer.setBuffLen(size);
    return pdu.deserializeFrom(serialBuffer);
}

// Append raw bytes to an encoded PDU and grow its header data length to match
void appendToPdu(U8* pdu, FwSizeType& pduSize, const U8* bytes, FwSizeType count) {
    memcpy(pdu + pduSize, bytes, count);
    pduSize += count;
    const FwSizeType dataLength =
        (static_cast<FwSizeType>(pdu[PDU_DATA_LENGTH_OFFSET]) << 8) + pdu[PDU_DATA_LENGTH_OFFSET + 1] + count;
    pdu[PDU_DATA_LENGTH_OFFSET] = static_cast<U8>(dataLength >> 8);
    pdu[PDU_DATA_LENGTH_OFFSET + 1] = static_cast<U8>(dataLength);
}

FinPdu makeFinPdu(U8 numTlv) {
    FinPdu pdu;
    pdu.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, 1, 2, 3,
                   ConditionCode::CONDITION_CODE_NO_ERROR, FinDeliveryCode::FIN_DELIVERY_CODE_COMPLETE,
                   FinFileStatus::FIN_FILE_STATUS_RETAINED);
    for (U8 i = 0; i < numTlv; i++) {
        Tlv tlv;
        tlv.initialize(static_cast<EntityId>(100 + i));
        EXPECT_TRUE(pdu.appendTlv(tlv));
    }
    return pdu;
}

EofPdu makeEofPdu(U8 numTlv) {
    EofPdu pdu;
    pdu.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_2, 1, 2, 3,
                   ConditionCode::CONDITION_CODE_FILE_CHECKSUM_FAILURE, 0x12345678, 4096);
    for (U8 i = 0; i < numTlv; i++) {
        Tlv tlv;
        tlv.initialize(static_cast<EntityId>(100 + i));
        EXPECT_TRUE(pdu.appendTlv(tlv));
    }
    return pdu;
}

// Encode one TLV past the maximum the list holds
FwSizeType encodeExtraTlv(U8* out, FwSizeType capacity) {
    Tlv extra;
    extra.initialize(static_cast<EntityId>(999));
    return encodeTlv(extra, out, capacity);
}

}  // namespace

TEST_F(PduTest, TlvListRejectsTruncatedTlvAfterValidTlv) {
    U8 buffer[64];
    Tlv valid;
    valid.initialize(42);
    FwSizeType size = encodeTlv(valid, buffer, sizeof(buffer));
    memcpy(buffer + size, TRUNCATED_TLV, sizeof(TRUNCATED_TLV));
    size += sizeof(TRUNCATED_TLV);

    Fw::SerialBuffer serialBuffer(buffer, size);
    serialBuffer.setBuffLen(size);
    TlvList list;
    EXPECT_EQ(Fw::FW_DESERIALIZE_BUFFER_EMPTY, list.fromSerialBuffer(serialBuffer));
    EXPECT_EQ(0, list.getNumTlv());
}

TEST_F(PduTest, TlvListRejectsTlvBeyondMax) {
    U8 buffer[256];
    FwSizeType size = 0;
    for (U8 i = 0; i < MaxTlv; i++) {
        Tlv tlv;
        tlv.initialize(static_cast<EntityId>(100 + i));
        size += encodeTlv(tlv, buffer + size, sizeof(buffer) - size);
    }
    size += encodeExtraTlv(buffer + size, sizeof(buffer) - size);

    Fw::SerialBuffer serialBuffer(buffer, size);
    serialBuffer.setBuffLen(size);
    TlvList list;
    EXPECT_EQ(Fw::FW_DESERIALIZE_SIZE_MISMATCH, list.fromSerialBuffer(serialBuffer));
    EXPECT_EQ(0, list.getNumTlv());
}

TEST_F(PduTest, FinRejectsTruncatedTlvAfterValidTlv) {
    U8 buffer[512];
    FwSizeType size = encodePdu(makeFinPdu(1), buffer, sizeof(buffer));
    appendToPdu(buffer, size, TRUNCATED_TLV, sizeof(TRUNCATED_TLV));

    FinPdu rxPdu;
    EXPECT_EQ(Fw::FW_DESERIALIZE_BUFFER_EMPTY, decodePdu(rxPdu, buffer, size));
}

TEST_F(PduTest, FinRejectsTlvBeyondMax) {
    U8 buffer[512];
    U8 extra[32];
    FwSizeType size = encodePdu(makeFinPdu(MaxTlv), buffer, sizeof(buffer));
    appendToPdu(buffer, size, extra, encodeExtraTlv(extra, sizeof(extra)));

    FinPdu rxPdu;
    EXPECT_EQ(Fw::FW_DESERIALIZE_SIZE_MISMATCH, decodePdu(rxPdu, buffer, size));
}

TEST_F(PduTest, EofRejectsTruncatedTlvAfterValidTlv) {
    U8 buffer[512];
    FwSizeType size = encodePdu(makeEofPdu(1), buffer, sizeof(buffer));
    appendToPdu(buffer, size, TRUNCATED_TLV, sizeof(TRUNCATED_TLV));

    EofPdu rxPdu;
    EXPECT_EQ(Fw::FW_DESERIALIZE_BUFFER_EMPTY, decodePdu(rxPdu, buffer, size));
}

TEST_F(PduTest, EofRejectsTlvBeyondMax) {
    U8 buffer[512];
    U8 extra[32];
    FwSizeType size = encodePdu(makeEofPdu(MaxTlv), buffer, sizeof(buffer));
    appendToPdu(buffer, size, extra, encodeExtraTlv(extra, sizeof(extra)));

    EofPdu rxPdu;
    EXPECT_EQ(Fw::FW_DESERIALIZE_SIZE_MISMATCH, decodePdu(rxPdu, buffer, size));
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
