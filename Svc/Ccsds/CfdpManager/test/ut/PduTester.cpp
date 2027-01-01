// ======================================================================
// \title  PduTester.cpp
// \author Brian Campuzano
// \brief  cpp file for PDU test implementations
//
// This file contains PDU test function implementations for CfdpManagerTester.
// The declarations remain in CfdpManagerTester.hpp.
// ======================================================================

#include <Fw/Com/ComPacket.hpp>
#include <Fw/Types/SerialBuffer.hpp>
#include <Os/File.hpp>
#include <Os/FileSystem.hpp>
#include <Svc/Ccsds/CfdpManager/Clist.hpp>
#include <Svc/Ccsds/CfdpManager/Engine.hpp>
#include <Svc/Ccsds/CfdpManager/Types/PduBase.hpp>
#include <Svc/Ccsds/CfdpManager/Utils.hpp>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iostream>
#include "CfdpManagerTester.hpp"

namespace Svc {
namespace Ccsds {
namespace Cfdp {

// ----------------------------------------------------------------------
// PDU Test Helper Implementations
// ----------------------------------------------------------------------

Transaction* CfdpManagerTester::setupTestTransaction(TxnState state,
                                                     U8 channelId,
                                                     const char* srcFilename,
                                                     const char* dstFilename,
                                                     U32 fileSize,
                                                     U32 sequenceId,
                                                     U32 peerId) {
    // For white box testing, directly use the first transaction for the specified channel
    Channel* chan = component.m_engine->m_channels[channelId];
    FW_ASSERT(chan != nullptr);

    Transaction* txn = chan->getTransaction(0);    // Use first transaction for channel
    Cfdp::History* history = chan->getHistory(0);  // Use first history for channel

    // Initialize transaction state
    txn->m_state = state;
    txn->m_fsize = fileSize;
    txn->m_chan_num = channelId;
    txn->m_cfdpManager = &this->component;
    txn->m_history = history;

    // Mark this as a live (in-use) transaction. This helper grabs a raw transaction
    // slot directly instead of going through Channel::findUnusedTransaction(), so it
    // must take the slot off the FREE list (where engine init parked it) and put it on
    // the queue the engine itself would use. Engine::finishTransaction() keys its
    // double-free guard off q_index == QueueId::FREE and requeues anything tagged TXA or
    // PEND to TXW, so the tag must match actual list membership:
    //  - RX transactions go on the RX queue, as Engine::startRxTransaction() does. They
    //    never pass through PEND, and leaving one there would make finishTransaction()
    //    misfile it on TXW.
    //  - TX transactions go on PEND, the queue every new downlink starts on.
    if (txn->m_flags.com.q_index == QueueId::FREE) {
        chan->dequeueTransaction(txn);
    }
    const bool isRx = (state == TxnState::TXN_STATE_R1) || (state == TxnState::TXN_STATE_R2);
    if (isRx) {
        txn->m_flags.com.q_index = QueueId::RX;
        chan->insertBackInQueue(QueueId::RX, &txn->m_cl_node);
    } else {
        chan->insertSortPrio(txn, QueueId::PEND);
    }

    // Set transaction class based on state
    // S2/R2 are Class 2, S1/R1 are Class 1
    if ((state == TxnState::TXN_STATE_S2) || (state == TxnState::TXN_STATE_R2)) {
        txn->m_txn_class = Cfdp::Class::CLASS_2;
    } else {
        txn->m_txn_class = Cfdp::Class::CLASS_1;
    }

    // Initialize history
    history->peer_eid = peerId;
    history->seq_num = sequenceId;
    history->fnames.src_filename = Fw::String(srcFilename);
    history->fnames.dst_filename = Fw::String(dstFilename);
    history->dir = Direction::DIRECTION_TX;

    return txn;
}

const Fw::Buffer& CfdpManagerTester::getSentPduBuffer(FwIndexType index) {
    // Retrieve PDU buffer from dataOut port history
    EXPECT_GT(this->fromPortHistory_dataOut->size(), index);
    static Fw::Buffer emptyBuffer;
    if (this->fromPortHistory_dataOut->size() <= static_cast<FwSizeType>(index)) {
        return emptyBuffer;
    }

    // Extract buffer from history entry
    const FromPortEntry_dataOut& entry = this->fromPortHistory_dataOut->at(static_cast<U32>(index));
    return entry.fwBuffer;
}

bool CfdpManagerTester::getPduData(const Fw::Buffer& buffer, const U8*& pduData, FwSizeType& pduSize) {
    const FwSizeType descriptorSize = sizeof(FwPacketDescriptorType);
    if (buffer.getSize() < descriptorSize) {
        return false;
    }
    pduData = buffer.getData() + descriptorSize;
    pduSize = buffer.getSize() - descriptorSize;
    return true;
}

// ----------------------------------------------------------------------
// PDU Verify Functions
// ----------------------------------------------------------------------

void CfdpManagerTester::verifyMetadataPdu(const Fw::Buffer& pduBuffer,
                                          U32 expectedSourceEid,
                                          U32 expectedDestEid,
                                          U32 expectedTransactionSeq,
                                          FileSize expectedFileSize,
                                          const char* expectedSourceFilename,
                                          const char* expectedDestFilename,
                                          Svc::Ccsds::Cfdp::Class::T expectedClass) {
    // Validate and strip packet descriptor
    ASSERT_GE(pduBuffer.getSize(), sizeof(FwPacketDescriptorType)) << "Buffer too small for packet descriptor";

    // Deserialize packet descriptor (big-endian U16)
    const U8* bufferData = pduBuffer.getData();
    FwPacketDescriptorType descriptor = static_cast<FwPacketDescriptorType>((bufferData[0] << 8) | bufferData[1]);
    EXPECT_EQ(Fw::ComPacketType::FW_PACKET_FILE, descriptor) << "Expected FW_PACKET_FILE descriptor";

    // Deserialize PDU after descriptor
    Cfdp::MetadataPdu metadataPdu;
    const FwSizeType descriptorSize = sizeof(FwPacketDescriptorType);
    const U8* pduStart = bufferData + descriptorSize;
    const FwSizeType pduSize = pduBuffer.getSize() - descriptorSize;

    Fw::SerialBuffer sb(const_cast<U8*>(pduStart), pduSize);
    sb.setBuffLen(pduSize);
    Fw::SerializeStatus status = metadataPdu.deserializeFrom(sb);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, status) << "Failed to deserialize Metadata PDU";

    // Validate header fields
    const Cfdp::PduHeader& header = metadataPdu.asHeader();
    EXPECT_EQ(Cfdp::PduTypeEnum::METADATA, header.getType()) << "Expected T_METADATA type";
    EXPECT_EQ(Cfdp::PduDirection::DIRECTION_TOWARD_RECEIVER, header.getDirection())
        << "Expected direction toward receiver";
    EXPECT_EQ(expectedClass, header.getTxmMode()) << "TX mode mismatch";
    EXPECT_EQ(expectedSourceEid, header.getSourceEid()) << "Source EID mismatch";
    EXPECT_EQ(expectedDestEid, header.getDestEid()) << "Destination EID mismatch";
    EXPECT_EQ(expectedTransactionSeq, header.getTransactionSeq()) << "Transaction sequence mismatch";

    // Validate metadata-specific fields
    EXPECT_EQ(expectedFileSize, metadataPdu.getFileSize()) << "File size mismatch";
    EXPECT_EQ(Cfdp::ChecksumType::CHECKSUM_TYPE_MODULAR, metadataPdu.getChecksumType())
        << "Expected modular checksum type";

    // Closure requested should be 0 for Class 1, 1 for Class 2
    // Closure is never requested, and the flag is 0 in acknowledged mode (CCSDS 727.0-B-5 table 5-9)
    const U8 expectedClosureRequested = 0;
    EXPECT_EQ(expectedClosureRequested, metadataPdu.getClosureRequested())
        << "Closure requested mismatch for class " << static_cast<int>(expectedClass);

    // Validate source filename
    const char* rxSrcFilename = metadataPdu.getSourceFilename().toChar();
    ASSERT_NE(nullptr, rxSrcFilename) << "Source filename is null";
    FwSizeType srcLen = strlen(expectedSourceFilename);
    EXPECT_EQ(0, memcmp(rxSrcFilename, expectedSourceFilename, srcLen)) << "Source filename mismatch";

    // Validate destination filename
    const char* rxDstFilename = metadataPdu.getDestFilename().toChar();
    ASSERT_NE(nullptr, rxDstFilename) << "Destination filename is null";
    FwSizeType dstLen = strlen(expectedDestFilename);
    EXPECT_EQ(0, memcmp(rxDstFilename, expectedDestFilename, dstLen)) << "Destination filename mismatch";
}

void CfdpManagerTester::verifyFileDataPdu(const Fw::Buffer& pduBuffer,
                                          U32 expectedSourceEid,
                                          U32 expectedDestEid,
                                          U32 expectedTransactionSeq,
                                          U32 expectedOffset,
                                          U16 expectedDataSize,
                                          const char* filename,
                                          Svc::Ccsds::Cfdp::Class::T expectedClass) {
    // Validate and strip packet descriptor
    ASSERT_GE(pduBuffer.getSize(), sizeof(FwPacketDescriptorType)) << "Buffer too small for packet descriptor";

    // Deserialize packet descriptor (big-endian U16)
    const U8* bufferData = pduBuffer.getData();
    FwPacketDescriptorType descriptor = static_cast<FwPacketDescriptorType>((bufferData[0] << 8) | bufferData[1]);
    EXPECT_EQ(Fw::ComPacketType::FW_PACKET_FILE, descriptor) << "Expected FW_PACKET_FILE descriptor";

    // Deserialize PDU after descriptor
    Cfdp::FileDataPdu fileDataPdu;
    const FwSizeType descriptorSize = sizeof(FwPacketDescriptorType);
    const U8* pduStart = bufferData + descriptorSize;
    const FwSizeType pduSize = pduBuffer.getSize() - descriptorSize;

    Fw::SerialBuffer sb(const_cast<U8*>(pduStart), pduSize);
    sb.setBuffLen(pduSize);
    Fw::SerializeStatus status = fileDataPdu.deserializeFrom(sb);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, status) << "Failed to deserialize File Data PDU";

    // Validate header fields
    const Cfdp::PduHeader& header = fileDataPdu.asHeader();
    EXPECT_EQ(Cfdp::PduTypeEnum::FILE_DATA, header.getType()) << "Expected T_FILE_DATA type";
    EXPECT_EQ(Cfdp::PduDirection::DIRECTION_TOWARD_RECEIVER, header.getDirection())
        << "Expected direction toward receiver";
    EXPECT_EQ(expectedClass, header.getTxmMode()) << "TX mode mismatch";
    EXPECT_EQ(expectedSourceEid, header.getSourceEid()) << "Source EID mismatch";
    EXPECT_EQ(expectedDestEid, header.getDestEid()) << "Destination EID mismatch";
    EXPECT_EQ(expectedTransactionSeq, header.getTransactionSeq()) << "Transaction sequence mismatch";

    // Validate file data fields
    U32 offset = fileDataPdu.getOffset();
    U16 dataSize = fileDataPdu.getDataSize();
    const U8* pduData = fileDataPdu.getData();

    EXPECT_EQ(expectedOffset, offset) << "File offset mismatch";
    EXPECT_EQ(expectedDataSize, dataSize) << "Data size mismatch";
    ASSERT_NE(nullptr, pduData) << "Data pointer is null";
    ASSERT_GT(dataSize, 0U) << "Data size is zero";

    // Read expected data from file at the offset specified in the PDU
    U8* expectedData = new U8[dataSize];
    Os::File file;

    Os::File::Status fileStatus = file.open(filename, Os::File::OPEN_READ, Os::File::NO_OVERWRITE);
    ASSERT_EQ(Os::File::OP_OK, fileStatus) << "Failed to open file: " << filename;

    fileStatus = file.seek(static_cast<FwSignedSizeType>(offset), Os::File::ABSOLUTE);
    ASSERT_EQ(Os::File::OP_OK, fileStatus) << "Failed to seek in file";

    FwSizeType bytesRead = dataSize;
    fileStatus = file.read(expectedData, bytesRead, Os::File::WAIT);
    file.close();
    ASSERT_EQ(Os::File::OP_OK, fileStatus) << "Failed to read from file";
    ASSERT_EQ(dataSize, bytesRead) << "Failed to read expected data from file";

    // Validate data content
    EXPECT_EQ(0, memcmp(expectedData, pduData, dataSize)) << "Data content mismatch at offset " << offset;

    delete[] expectedData;
}

void CfdpManagerTester::verifyEofPdu(const Fw::Buffer& pduBuffer,
                                     U32 expectedSourceEid,
                                     U32 expectedDestEid,
                                     U32 expectedTransactionSeq,
                                     Cfdp::ConditionCode expectedConditionCode,
                                     FileSize expectedFileSize,
                                     const char* sourceFilename) {
    // Validate and strip packet descriptor
    ASSERT_GE(pduBuffer.getSize(), sizeof(FwPacketDescriptorType)) << "Buffer too small for packet descriptor";

    // Deserialize packet descriptor (big-endian U16)
    const U8* bufferData = pduBuffer.getData();
    FwPacketDescriptorType descriptor = static_cast<FwPacketDescriptorType>((bufferData[0] << 8) | bufferData[1]);
    EXPECT_EQ(Fw::ComPacketType::FW_PACKET_FILE, descriptor) << "Expected FW_PACKET_FILE descriptor";

    // Deserialize PDU after descriptor
    Cfdp::EofPdu eofPdu;
    const FwSizeType descriptorSize = sizeof(FwPacketDescriptorType);
    const U8* pduStart = bufferData + descriptorSize;
    const FwSizeType pduSize = pduBuffer.getSize() - descriptorSize;

    Fw::SerialBuffer sb(const_cast<U8*>(pduStart), pduSize);
    sb.setBuffLen(pduSize);
    Fw::SerializeStatus status = eofPdu.deserializeFrom(sb);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, status) << "Failed to deserialize EOF PDU";

    // Validate header fields
    const Cfdp::PduHeader& header = eofPdu.asHeader();
    EXPECT_EQ(Cfdp::PduTypeEnum::END_OF_FILE, header.getType()) << "Expected T_EOF type";
    EXPECT_EQ(Cfdp::PduDirection::DIRECTION_TOWARD_RECEIVER, header.getDirection())
        << "Expected direction toward receiver";
    // Note: Can be either acknowledged or unacknowledged depending on class
    EXPECT_EQ(expectedSourceEid, header.getSourceEid()) << "Source EID mismatch";
    EXPECT_EQ(expectedDestEid, header.getDestEid()) << "Destination EID mismatch";
    EXPECT_EQ(expectedTransactionSeq, header.getTransactionSeq()) << "Transaction sequence mismatch";

    // Validate EOF-specific fields
    EXPECT_EQ(expectedConditionCode, eofPdu.getConditionCode()) << "Condition code mismatch";
    EXPECT_EQ(expectedFileSize, eofPdu.getFileSize()) << "File size mismatch";

    // For Class 1 (unacknowledged), checksum validation is optional
    // For Class 2 (acknowledged), validate checksum if non-zero
    U32 rxChecksum = eofPdu.getChecksum();
    if (rxChecksum != 0) {
        // Compute file CRC and validate against EOF PDU checksum
        // Open and read the source file to compute CRC
        Os::File file;
        Os::File::Status fileStatus = file.open(sourceFilename, Os::File::OPEN_READ, Os::File::NO_OVERWRITE);
        ASSERT_EQ(Os::File::OP_OK, fileStatus) << "Failed to open source file: " << sourceFilename;

        // Allocate buffer for file content
        U8* fileData = new U8[expectedFileSize];
        FwSizeType bytesRead = expectedFileSize;
        fileStatus = file.read(fileData, bytesRead, Os::File::WAIT);
        file.close();
        ASSERT_EQ(Os::File::OP_OK, fileStatus) << "Failed to read source file";
        ASSERT_EQ(expectedFileSize, bytesRead) << "Failed to read complete file";

        // Compute CRC using CFDP Checksum
        CFDP::Checksum computedChecksum;
        computedChecksum.update(fileData, 0, expectedFileSize);
        U32 expectedCrc = computedChecksum.getValue();

        delete[] fileData;

        // Validate checksum matches
        EXPECT_EQ(expectedCrc, rxChecksum) << "File CRC mismatch";
    }
}

void CfdpManagerTester::verifyFinPdu(const Fw::Buffer& pduBuffer,
                                     U32 expectedSourceEid,
                                     U32 expectedDestEid,
                                     U32 expectedTransactionSeq,
                                     Cfdp::ConditionCode expectedConditionCode,
                                     Cfdp::FinDeliveryCode expectedDeliveryCode,
                                     Cfdp::FinFileStatus expectedFileStatus) {
    // Validate and strip packet descriptor
    ASSERT_GE(pduBuffer.getSize(), sizeof(FwPacketDescriptorType)) << "Buffer too small for packet descriptor";

    // Deserialize packet descriptor (big-endian U16)
    const U8* bufferData = pduBuffer.getData();
    FwPacketDescriptorType descriptor = static_cast<FwPacketDescriptorType>((bufferData[0] << 8) | bufferData[1]);
    EXPECT_EQ(Fw::ComPacketType::FW_PACKET_FILE, descriptor) << "Expected FW_PACKET_FILE descriptor";

    // Deserialize PDU after descriptor
    Cfdp::FinPdu finPdu;
    const FwSizeType descriptorSize = sizeof(FwPacketDescriptorType);
    const U8* pduStart = bufferData + descriptorSize;
    const FwSizeType pduSize = pduBuffer.getSize() - descriptorSize;

    Fw::SerialBuffer sb(const_cast<U8*>(pduStart), pduSize);
    sb.setBuffLen(pduSize);
    Fw::SerializeStatus status = finPdu.deserializeFrom(sb);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, status) << "Failed to deserialize FIN PDU";

    // Validate header fields
    const Cfdp::PduHeader& header = finPdu.asHeader();
    EXPECT_EQ(Cfdp::PduTypeEnum::FINISHED, header.getType()) << "Expected T_FIN type";
    EXPECT_EQ(Cfdp::PduDirection::DIRECTION_TOWARD_SENDER, header.getDirection()) << "Expected direction toward sender";
    EXPECT_EQ(Cfdp::Class::CLASS_2, header.getTxmMode()) << "Expected acknowledged mode for class 2";
    EXPECT_EQ(expectedSourceEid, header.getSourceEid()) << "Source EID mismatch";
    EXPECT_EQ(expectedDestEid, header.getDestEid()) << "Destination EID mismatch";
    EXPECT_EQ(expectedTransactionSeq, header.getTransactionSeq()) << "Transaction sequence mismatch";

    // Validate FIN-specific fields
    EXPECT_EQ(expectedConditionCode, finPdu.getConditionCode()) << "Condition code mismatch";
    EXPECT_EQ(expectedDeliveryCode, finPdu.getDeliveryCode()) << "Delivery code mismatch";
    EXPECT_EQ(expectedFileStatus, finPdu.getFileStatus()) << "File status mismatch";
}

void CfdpManagerTester::verifyAckPdu(const Fw::Buffer& pduBuffer,
                                     U32 expectedSourceEid,
                                     U32 expectedDestEid,
                                     U32 expectedTransactionSeq,
                                     Cfdp::FileDirective expectedDirectiveCode,
                                     U8 expectedDirectiveSubtypeCode,
                                     Cfdp::ConditionCode expectedConditionCode,
                                     Cfdp::AckTxnStatus expectedTransactionStatus) {
    // Validate and strip packet descriptor
    ASSERT_GE(pduBuffer.getSize(), sizeof(FwPacketDescriptorType)) << "Buffer too small for packet descriptor";

    // Deserialize packet descriptor (big-endian U16)
    const U8* bufferData = pduBuffer.getData();
    FwPacketDescriptorType descriptor = static_cast<FwPacketDescriptorType>((bufferData[0] << 8) | bufferData[1]);
    EXPECT_EQ(Fw::ComPacketType::FW_PACKET_FILE, descriptor) << "Expected FW_PACKET_FILE descriptor";

    // Deserialize PDU after descriptor
    Cfdp::AckPdu ackPdu;
    const FwSizeType descriptorSize = sizeof(FwPacketDescriptorType);
    const U8* pduStart = bufferData + descriptorSize;
    const FwSizeType pduSize = pduBuffer.getSize() - descriptorSize;

    Fw::SerialBuffer sb(const_cast<U8*>(pduStart), pduSize);
    sb.setBuffLen(pduSize);
    Fw::SerializeStatus status = ackPdu.deserializeFrom(sb);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, status) << "Failed to deserialize ACK PDU";

    // Validate header fields
    const Cfdp::PduHeader& header = ackPdu.asHeader();
    EXPECT_EQ(Cfdp::PduTypeEnum::ACKNOWLEDGMENT, header.getType()) << "Expected T_ACK type";
    EXPECT_EQ(Cfdp::Class::CLASS_2, header.getTxmMode()) << "Expected acknowledged mode for class 2";
    EXPECT_EQ(expectedSourceEid, header.getSourceEid()) << "Source EID mismatch";
    EXPECT_EQ(expectedDestEid, header.getDestEid()) << "Destination EID mismatch";
    EXPECT_EQ(expectedTransactionSeq, header.getTransactionSeq()) << "Transaction sequence mismatch";

    // Validate ACK-specific fields
    EXPECT_EQ(expectedDirectiveCode, ackPdu.getDirectiveCode()) << "Directive code mismatch";
    EXPECT_EQ(expectedDirectiveSubtypeCode, ackPdu.getDirectiveSubtypeCode()) << "Directive subtype code mismatch";
    EXPECT_EQ(expectedConditionCode, ackPdu.getConditionCode()) << "Condition code mismatch";
    EXPECT_EQ(expectedTransactionStatus, ackPdu.getTransactionStatus()) << "Transaction status mismatch";
}

void CfdpManagerTester::verifyNakPdu(const Fw::Buffer& pduBuffer,
                                     U32 expectedSourceEid,
                                     U32 expectedDestEid,
                                     U32 expectedTransactionSeq,
                                     FileSize expectedScopeStart,
                                     FileSize expectedScopeEnd,
                                     U8 expectedNumSegments,
                                     const Cfdp::SegmentRequest* expectedSegments) {
    // Validate and strip packet descriptor
    ASSERT_GE(pduBuffer.getSize(), sizeof(FwPacketDescriptorType)) << "Buffer too small for packet descriptor";

    // Deserialize packet descriptor (big-endian U16)
    const U8* bufferData = pduBuffer.getData();
    FwPacketDescriptorType descriptor = static_cast<FwPacketDescriptorType>((bufferData[0] << 8) | bufferData[1]);
    EXPECT_EQ(Fw::ComPacketType::FW_PACKET_FILE, descriptor) << "Expected FW_PACKET_FILE descriptor";

    // Deserialize PDU after descriptor
    Cfdp::NakPdu nakPdu;
    const FwSizeType descriptorSize = sizeof(FwPacketDescriptorType);
    const U8* pduStart = bufferData + descriptorSize;
    const FwSizeType pduSize = pduBuffer.getSize() - descriptorSize;

    Fw::SerialBuffer sb(const_cast<U8*>(pduStart), pduSize);
    sb.setBuffLen(pduSize);
    Fw::SerializeStatus status = nakPdu.deserializeFrom(sb);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, status) << "Failed to deserialize NAK PDU";

    // Validate header fields
    const Cfdp::PduHeader& header = nakPdu.asHeader();
    EXPECT_EQ(Cfdp::PduTypeEnum::NEGATIVE_ACK, header.getType()) << "Expected T_NAK type";
    EXPECT_EQ(Cfdp::Class::CLASS_2, header.getTxmMode()) << "Expected acknowledged mode for class 2";
    EXPECT_EQ(expectedSourceEid, header.getSourceEid()) << "Source EID mismatch";
    EXPECT_EQ(expectedDestEid, header.getDestEid()) << "Destination EID mismatch";
    EXPECT_EQ(expectedTransactionSeq, header.getTransactionSeq()) << "Transaction sequence mismatch";

    // Validate NAK-specific fields
    EXPECT_EQ(expectedScopeStart, nakPdu.getScopeStart()) << "Scope start mismatch";
    EXPECT_EQ(expectedScopeEnd, nakPdu.getScopeEnd()) << "Scope end mismatch";

    // Validate segment requests if expectedNumSegments > 0
    if (expectedNumSegments > 0) {
        EXPECT_EQ(expectedNumSegments, nakPdu.getNumSegments())
            << "Expected " << static_cast<int>(expectedNumSegments) << " segment requests";

        // Validate each segment if expectedSegments array is provided
        if (expectedSegments != nullptr) {
            for (U8 i = 0; i < expectedNumSegments; i++) {
                EXPECT_EQ(expectedSegments[i].offsetStart, nakPdu.getSegment(i).offsetStart)
                    << "Segment " << static_cast<int>(i) << " start offset mismatch";
                EXPECT_EQ(expectedSegments[i].offsetEnd, nakPdu.getSegment(i).offsetEnd)
                    << "Segment " << static_cast<int>(i) << " end offset mismatch";
            }
        }
    }
}

// ----------------------------------------------------------------------
// PDU Uplink Helper Functions
// ----------------------------------------------------------------------

void CfdpManagerTester::sendMetadataPdu(U8 channelId,
                                        EntityId sourceEid,
                                        EntityId destEid,
                                        TransactionSeq transactionSeq,
                                        FileSize fileSize,
                                        const char* sourceFilename,
                                        const char* destFilename,
                                        Cfdp::Class::T txmMode,
                                        U8 closureRequested) {
    // Create and initialize Metadata PDU
    Cfdp::MetadataPdu metadataPdu;
    metadataPdu.initialize(Cfdp::PduDirection::DIRECTION_TOWARD_RECEIVER, txmMode, sourceEid, transactionSeq, destEid,
                           fileSize, sourceFilename, destFilename, Cfdp::ChecksumType::CHECKSUM_TYPE_MODULAR,
                           closureRequested);

    // Allocate buffer for PDU + packet descriptor
    const FwSizeType descriptorSize = sizeof(FwPacketDescriptorType);
    U32 pduSize = metadataPdu.getBufferSize();
    U32 totalSize = static_cast<U32>(descriptorSize) + pduSize;
    Fw::Buffer pduBuffer(m_internalDataBuffer, totalSize);

    // Write packet descriptor (big-endian U16)
    U8* bufferData = pduBuffer.getData();
    FwPacketDescriptorType descriptor = static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_FILE);
    bufferData[0] = static_cast<U8>((descriptor >> 8) & 0xFF);
    bufferData[1] = static_cast<U8>(descriptor & 0xFF);

    // Serialize PDU after descriptor
    Fw::SerialBuffer sb(bufferData + descriptorSize, pduSize);
    Fw::SerializeStatus status = metadataPdu.serializeTo(sb);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, status) << "Failed to serialize Metadata PDU";
    pduBuffer.setSize(descriptorSize + sb.getSize());

    // Send PDU to CfdpManager via dataIn port
    invoke_to_dataIn(channelId, pduBuffer);
}

void CfdpManagerTester::sendFileDataPdu(U8 channelId,
                                        EntityId sourceEid,
                                        EntityId destEid,
                                        TransactionSeq transactionSeq,
                                        FileSize offset,
                                        U16 dataSize,
                                        const U8* data,
                                        Cfdp::Class::T txmMode) {
    // Create and initialize File Data PDU
    Cfdp::FileDataPdu fileDataPdu;
    fileDataPdu.initialize(Cfdp::PduDirection::DIRECTION_TOWARD_RECEIVER, txmMode, sourceEid, transactionSeq, destEid,
                           offset, dataSize, data);

    // Allocate buffer for PDU + packet descriptor
    const FwSizeType descriptorSize = sizeof(FwPacketDescriptorType);
    U32 pduSize = fileDataPdu.getBufferSize();
    U32 totalSize = static_cast<U32>(descriptorSize) + pduSize;
    Fw::Buffer pduBuffer(m_internalDataBuffer, totalSize);

    // Write packet descriptor (big-endian U16)
    U8* bufferData = pduBuffer.getData();
    FwPacketDescriptorType descriptor = static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_FILE);
    bufferData[0] = static_cast<U8>((descriptor >> 8) & 0xFF);
    bufferData[1] = static_cast<U8>(descriptor & 0xFF);

    // Serialize PDU after descriptor
    Fw::SerialBuffer sb(bufferData + descriptorSize, pduSize);
    Fw::SerializeStatus status = fileDataPdu.serializeTo(sb);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, status) << "Failed to serialize File Data PDU";
    pduBuffer.setSize(descriptorSize + sb.getSize());

    // Send PDU to CfdpManager via dataIn port
    invoke_to_dataIn(channelId, pduBuffer);
}

void CfdpManagerTester::sendEofPdu(U8 channelId,
                                   EntityId sourceEid,
                                   EntityId destEid,
                                   TransactionSeq transactionSeq,
                                   Cfdp::ConditionCode conditionCode,
                                   U32 checksum,
                                   FileSize fileSize,
                                   Cfdp::Class::T txmMode,
                                   const EntityId* faultLocation) {
    // Create and initialize EOF PDU
    Cfdp::EofPdu eofPdu;
    eofPdu.initialize(Cfdp::PduDirection::DIRECTION_TOWARD_RECEIVER, txmMode, sourceEid, transactionSeq, destEid,
                      conditionCode, checksum, fileSize);
    if (faultLocation != nullptr) {
        Cfdp::Tlv tlv;
        tlv.initialize(*faultLocation);
        ASSERT_TRUE(eofPdu.appendTlv(tlv)) << "Failed to append the Fault Location TLV";
    }

    // Allocate buffer for PDU + packet descriptor
    const FwSizeType descriptorSize = sizeof(FwPacketDescriptorType);
    U32 pduSize = eofPdu.getBufferSize();
    U32 totalSize = static_cast<U32>(descriptorSize) + pduSize;
    Fw::Buffer pduBuffer(m_internalDataBuffer, totalSize);

    // Write packet descriptor (big-endian U16)
    U8* bufferData = pduBuffer.getData();
    FwPacketDescriptorType descriptor = static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_FILE);
    bufferData[0] = static_cast<U8>((descriptor >> 8) & 0xFF);
    bufferData[1] = static_cast<U8>(descriptor & 0xFF);

    // Serialize PDU after descriptor
    Fw::SerialBuffer sb(bufferData + descriptorSize, pduSize);
    Fw::SerializeStatus status = eofPdu.serializeTo(sb);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, status) << "Failed to serialize EOF PDU";
    pduBuffer.setSize(descriptorSize + sb.getSize());

    // Send PDU to CfdpManager via dataIn port
    invoke_to_dataIn(channelId, pduBuffer);
}

void CfdpManagerTester::sendFinPdu(U8 channelId,
                                   EntityId sourceEid,
                                   EntityId destEid,
                                   TransactionSeq transactionSeq,
                                   Cfdp::ConditionCode conditionCode,
                                   Cfdp::FinDeliveryCode deliveryCode,
                                   Cfdp::FinFileStatus fileStatus) {
    // Create and initialize FIN PDU
    Cfdp::FinPdu finPdu;
    finPdu.initialize(Cfdp::PduDirection::DIRECTION_TOWARD_SENDER,  // FIN is sent from receiver to sender
                      Cfdp::Class::CLASS_2,                         // FIN is only used in Class 2
                      sourceEid, transactionSeq, destEid, conditionCode, deliveryCode, fileStatus);

    // Allocate buffer for PDU + packet descriptor
    const FwSizeType descriptorSize = sizeof(FwPacketDescriptorType);
    U32 pduSize = finPdu.getBufferSize();
    U32 totalSize = static_cast<U32>(descriptorSize) + pduSize;
    Fw::Buffer pduBuffer(m_internalDataBuffer, totalSize);

    // Write packet descriptor (big-endian U16)
    U8* bufferData = pduBuffer.getData();
    FwPacketDescriptorType descriptor = static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_FILE);
    bufferData[0] = static_cast<U8>((descriptor >> 8) & 0xFF);
    bufferData[1] = static_cast<U8>(descriptor & 0xFF);

    // Serialize PDU after descriptor
    Fw::SerialBuffer sb(bufferData + descriptorSize, pduSize);
    Fw::SerializeStatus status = finPdu.serializeTo(sb);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, status) << "Failed to serialize FIN PDU";
    pduBuffer.setSize(descriptorSize + sb.getSize());

    // Send PDU to CfdpManager via dataIn port
    invoke_to_dataIn(channelId, pduBuffer);
}

void CfdpManagerTester::sendAckPdu(U8 channelId,
                                   EntityId sourceEid,
                                   EntityId destEid,
                                   TransactionSeq transactionSeq,
                                   Cfdp::FileDirective directiveCode,
                                   U8 directiveSubtypeCode,
                                   Cfdp::ConditionCode conditionCode,
                                   Cfdp::AckTxnStatus transactionStatus) {
    // Create and initialize ACK PDU
    Cfdp::AckPdu ackPdu;
    ackPdu.initialize(Cfdp::PduDirection::DIRECTION_TOWARD_SENDER,  // ACK is sent from receiver to sender
                      Cfdp::Class::CLASS_2,                         // ACK is only used in Class 2
                      sourceEid, transactionSeq, destEid, directiveCode, directiveSubtypeCode, conditionCode,
                      transactionStatus);

    // Allocate buffer for PDU + packet descriptor
    const FwSizeType descriptorSize = sizeof(FwPacketDescriptorType);
    U32 pduSize = ackPdu.getBufferSize();
    U32 totalSize = static_cast<U32>(descriptorSize) + pduSize;
    Fw::Buffer pduBuffer(m_internalDataBuffer, totalSize);

    // Write packet descriptor (big-endian U16)
    U8* bufferData = pduBuffer.getData();
    FwPacketDescriptorType descriptor = static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_FILE);
    bufferData[0] = static_cast<U8>((descriptor >> 8) & 0xFF);
    bufferData[1] = static_cast<U8>(descriptor & 0xFF);

    // Serialize PDU after descriptor
    Fw::SerialBuffer sb(bufferData + descriptorSize, pduSize);
    Fw::SerializeStatus status = ackPdu.serializeTo(sb);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, status) << "Failed to serialize ACK PDU";
    pduBuffer.setSize(descriptorSize + sb.getSize());

    // Send PDU to CfdpManager via dataIn port
    invoke_to_dataIn(channelId, pduBuffer);
}

void CfdpManagerTester::sendNakPdu(U8 channelId,
                                   EntityId sourceEid,
                                   EntityId destEid,
                                   TransactionSeq transactionSeq,
                                   FileSize scopeStart,
                                   FileSize scopeEnd,
                                   U8 numSegments,
                                   const Cfdp::SegmentRequest* segments) {
    // Create and initialize NAK PDU
    Cfdp::NakPdu nakPdu;
    nakPdu.initialize(Cfdp::PduDirection::DIRECTION_TOWARD_SENDER,  // NAK is sent from receiver to sender
                      Cfdp::Class::CLASS_2,                         // NAK is only used in Class 2
                      sourceEid, transactionSeq, destEid, scopeStart, scopeEnd);

    // Verify segment count does not exceed maximum
    ASSERT_LE(numSegments, NakMaxSegments) << "Number of segments exceeds NakMaxSegments";

    // Add segment requests if provided
    for (U8 i = 0; i < numSegments; i++) {
        bool success = nakPdu.addSegment(segments[i].offsetStart, segments[i].offsetEnd);
        ASSERT_TRUE(success) << "Failed to add segment " << static_cast<int>(i) << " to NAK PDU";
    }

    // Allocate buffer for PDU + packet descriptor
    const FwSizeType descriptorSize = sizeof(FwPacketDescriptorType);
    U32 pduSize = nakPdu.getBufferSize();
    U32 totalSize = static_cast<U32>(descriptorSize) + pduSize;
    Fw::Buffer pduBuffer(m_internalDataBuffer, totalSize);

    // Write packet descriptor (big-endian U16)
    U8* bufferData = pduBuffer.getData();
    FwPacketDescriptorType descriptor = static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_FILE);
    bufferData[0] = static_cast<U8>((descriptor >> 8) & 0xFF);
    bufferData[1] = static_cast<U8>(descriptor & 0xFF);

    // Serialize PDU after descriptor
    Fw::SerialBuffer sb(bufferData + descriptorSize, pduSize);
    Fw::SerializeStatus status = nakPdu.serializeTo(sb);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, status) << "Failed to serialize NAK PDU";
    pduBuffer.setSize(descriptorSize + sb.getSize());

    // Send PDU to CfdpManager via dataIn port
    invoke_to_dataIn(channelId, pduBuffer);
}

// ----------------------------------------------------------------------
// PDU Tests
// ----------------------------------------------------------------------

void CfdpManagerTester::testMetaDataPdu() {
    // Test pattern:
    // 1. Setup transaction
    // 2. Invoke Engine->sendMd()
    // 3. Capture PDU from dataOut
    // 4. Deserialize and validate

    // Configure transaction for Metadata PDU emission
    const char* srcFile = "/tmp/test_source.bin";
    const char* dstFile = "/tmp/test_dest.bin";
    const FileSize fileSize = 1024;
    const U8 channelId = 0;
    const U32 testSequenceId = 98;
    const U32 testPeerId = 100;

    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_S1,  // Sender, class 1
                                            channelId, srcFile, dstFile, fileSize, testSequenceId, testPeerId);
    ASSERT_NE(txn, nullptr) << "Failed to create test transaction";

    // Clear port history before test
    this->clearHistory();

    // Invoke sender to emit Metadata PDU using refactored API
    Cfdp::Status::T status = component.m_engine->sendMd(txn);
    ASSERT_EQ(status, Cfdp::Status::SUCCESS) << "sendMd failed";

    // Verify PDU was sent through dataOut port
    ASSERT_FROM_PORT_HISTORY_SIZE(1);

    // Get encoded PDU buffer
    const Fw::Buffer& pduBuffer = getSentPduBuffer(0);
    ASSERT_GT(pduBuffer.getSize(), 0) << "PDU size is zero";

    // Verify Metadata PDU
    verifyMetadataPdu(pduBuffer, component.getLocalEidParam(), testPeerId, testSequenceId, fileSize, srcFile, dstFile,
                      Cfdp::Class::CLASS_1);
}

void CfdpManagerTester::testFileDataPdu() {
    // Test pattern:
    // 1. Setup transaction
    // 2. Read test file and construct File Data PDU
    // 3. Invoke Engine->sendFd()
    // 4. Capture PDU from dataOut and validate

    // Test file configuration
    const char* testFilePath = "Types/test/ut/data/test_file.bin";
    const U32 fileOffset = 50;  // Read from offset 50
    const U16 readSize = 64;    // Read 64 bytes

    // Configure transaction for File Data PDU emission
    const char* srcFile = testFilePath;
    const char* dstFile = "/tmp/dest_file.bin";
    const U32 fileSize = 256;  // Approximate file size
    const U8 channelId = 0;
    const U32 testSequenceId = 42;
    const U32 testPeerId = 200;

    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_S1,  // Sender, class 1
                                            channelId, srcFile, dstFile, fileSize, testSequenceId, testPeerId);
    ASSERT_NE(txn, nullptr) << "Failed to create test transaction";

    // Clear port history before test
    this->clearHistory();

    // Read test data from file
    U8 testData[readSize];
    Os::File file;

    Os::File::Status fileStatus = file.open(testFilePath, Os::File::OPEN_READ, Os::File::NO_OVERWRITE);
    ASSERT_EQ(Os::File::OP_OK, fileStatus) << "Failed to open test file: " << testFilePath;

    fileStatus = file.seek(static_cast<FwSignedSizeType>(fileOffset), Os::File::ABSOLUTE);
    ASSERT_EQ(Os::File::OP_OK, fileStatus) << "Failed to seek in test file";

    FwSizeType bytesRead = readSize;
    fileStatus = file.read(testData, bytesRead, Os::File::WAIT);
    file.close();
    ASSERT_EQ(Os::File::OP_OK, fileStatus) << "Failed to read from test file";
    ASSERT_EQ(readSize, bytesRead) << "Failed to read test data from file";

    // Create File Data PDU with test data
    Cfdp::FileDataPdu fdPdu;
    Cfdp::PduDirection direction = Cfdp::PduDirection::DIRECTION_TOWARD_RECEIVER;

    fdPdu.initialize(direction,
                     Cfdp::Class::CLASS_1,          // transmission mode
                     component.getLocalEidParam(),  // source EID
                     testSequenceId,                // transaction sequence number
                     testPeerId,                    // destination EID
                     fileOffset,                    // file offset
                     readSize,                      // data size
                     testData                       // data pointer
    );

    // Invoke sendFd using refactored API
    Cfdp::Status::T status = component.m_engine->sendFd(txn, fdPdu);
    ASSERT_EQ(status, Cfdp::Status::SUCCESS) << "sendFd failed";

    // Verify PDU was sent through dataOut port
    ASSERT_FROM_PORT_HISTORY_SIZE(1);

    // Get encoded PDU buffer
    const Fw::Buffer& pduBuffer = getSentPduBuffer(0);
    ASSERT_GT(pduBuffer.getSize(), 0) << "PDU size is zero";

    // Verify File Data PDU
    verifyFileDataPdu(pduBuffer, component.getLocalEidParam(), testPeerId, testSequenceId, fileOffset, readSize,
                      testFilePath, Cfdp::Class::CLASS_1);
}

void CfdpManagerTester::testEofPdu() {
    // Test pattern:
    // 1. Setup transaction
    // 2. Invoke Engine->sendEof()
    // 3. Capture PDU from dataOut
    // 4. Deserialize and validate

    // Configure transaction for EOF PDU emission
    const char* srcFile = "Types/test/ut/data/test_file.bin";
    const char* dstFile = "/tmp/dest_eof.bin";
    const FileSize fileSize = 242;  // Actual size of test_file.bin
    const U8 channelId = 0;
    const U32 testSequenceId = 55;
    const U32 testPeerId = 150;

    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_S2,  // Sender, class 2 (acknowledged mode)
                                            channelId, srcFile, dstFile, fileSize, testSequenceId, testPeerId);
    ASSERT_NE(txn, nullptr) << "Failed to create test transaction";

    // Setup transaction to simulate file transfer complete
    const Cfdp::ConditionCode testConditionCode = Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR;
    txn->m_state_data.send.cached_pos = fileSize;  // Simulate file transfer complete

    // Read test file and compute CRC
    Os::File file;
    Os::File::Status fileStatus = file.open(srcFile, Os::File::OPEN_READ, Os::File::NO_OVERWRITE);
    ASSERT_EQ(Os::File::OP_OK, fileStatus) << "Failed to open test file: " << srcFile;

    U8* fileData = new U8[fileSize];
    FwSizeType bytesRead = fileSize;
    fileStatus = file.read(fileData, bytesRead, Os::File::WAIT);
    file.close();
    ASSERT_EQ(Os::File::OP_OK, fileStatus) << "Failed to read test file";
    ASSERT_EQ(fileSize, bytesRead) << "Failed to read complete test file";

    // Compute and set CRC in transaction (matches what sendEof expects)
    txn->m_crc.update(fileData, 0, fileSize);
    delete[] fileData;

    // Clear port history before test
    this->clearHistory();

    // Invoke sender to emit EOF PDU using refactored API
    Cfdp::Status::T status = component.m_engine->sendEof(txn);
    ASSERT_EQ(status, Cfdp::Status::SUCCESS) << "sendEof failed";

    // Verify PDU was sent through dataOut port
    ASSERT_FROM_PORT_HISTORY_SIZE(1);

    // Get encoded PDU buffer
    const Fw::Buffer& pduBuffer = getSentPduBuffer(0);
    ASSERT_GT(pduBuffer.getSize(), 0) << "PDU size is zero";

    // Verify EOF PDU
    verifyEofPdu(pduBuffer, component.getLocalEidParam(), testPeerId, testSequenceId, testConditionCode, fileSize,
                 srcFile);
}

void CfdpManagerTester::testFinPdu() {
    // Test pattern:
    // 1. Setup transaction
    // 2. Invoke Engine->sendFin()
    // 3. Capture PDU from dataOut
    // 4. Deserialize and validate

    // Configure transaction for FIN PDU emission
    const char* srcFile = "/tmp/test_fin.bin";
    const char* dstFile = "/tmp/dest_fin.bin";
    const FileSize fileSize = 8192;
    const U8 channelId = 0;
    const U32 testSequenceId = 77;
    const U32 testPeerId = 200;

    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_R2,  // Receiver, class 2 (acknowledged mode)
                                            channelId, srcFile, dstFile, fileSize, testSequenceId, testPeerId);
    ASSERT_NE(txn, nullptr) << "Failed to create test transaction";

    // Setup transaction to simulate file reception complete
    const ConditionCode testConditionCode = ConditionCode::CONDITION_CODE_NO_ERROR;
    const FinDeliveryCode testDeliveryCode = FinDeliveryCode::FIN_DELIVERY_CODE_COMPLETE;
    const FinFileStatus testFileStatus = FinFileStatus::FIN_FILE_STATUS_RETAINED;

    // Clear port history before test
    this->clearHistory();

    // Invoke receiver to emit FIN PDU using refactored API
    Cfdp::Status::T status = component.m_engine->sendFin(txn, testDeliveryCode, testFileStatus,
                                                         static_cast<Cfdp::ConditionCode>(testConditionCode));
    ASSERT_EQ(status, Cfdp::Status::SUCCESS) << "sendFin failed";

    // Verify PDU was sent through dataOut port
    ASSERT_FROM_PORT_HISTORY_SIZE(1);

    // Get encoded PDU buffer
    const Fw::Buffer& pduBuffer = getSentPduBuffer(0);
    ASSERT_GT(pduBuffer.getSize(), 0) << "PDU size is zero";

    // Verify FIN PDU
    // FIN PDU is sent from receiver (testPeerId) to sender (component.getLocalEidParam())
    // So source=testPeerId, dest=component.getLocalEidParam()
    verifyFinPdu(pduBuffer, testPeerId, component.getLocalEidParam(), testSequenceId,
                 static_cast<Cfdp::ConditionCode>(testConditionCode),
                 static_cast<Cfdp::FinDeliveryCode>(testDeliveryCode),
                 static_cast<Cfdp::FinFileStatus>(testFileStatus));
}

void CfdpManagerTester::testAckPdu() {
    // Test pattern:
    // 1. Setup transaction
    // 2. Invoke Engine->sendAck()
    // 3. Capture PDU from dataOut
    // 4. Deserialize and validate

    // Configure transaction for ACK PDU emission
    const char* srcFile = "/tmp/test_ack.bin";
    const char* dstFile = "/tmp/dest_ack.bin";
    const FileSize fileSize = 2048;
    const U8 channelId = 0;
    const U32 testSequenceId = 88;
    const U32 testPeerId = 175;

    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_R2,  // Receiver, class 2 (acknowledged mode)
                                            channelId, srcFile, dstFile, fileSize, testSequenceId, testPeerId);
    ASSERT_NE(txn, nullptr) << "Failed to create test transaction";

    // Setup test parameters for ACK PDU
    const Cfdp::AckTxnStatus testTransactionStatus = Cfdp::AckTxnStatus::ACK_TXN_STATUS_ACTIVE;
    const Cfdp::FileDirective testDirectiveCode = Cfdp::FileDirective::FILE_DIRECTIVE_END_OF_FILE;
    const Cfdp::ConditionCode testConditionCode = Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR;

    // Clear port history before test
    this->clearHistory();

    // Invoke sendAck using refactored API
    Cfdp::Status::T status = component.m_engine->sendAck(txn, testTransactionStatus, testDirectiveCode,
                                                         testConditionCode, testPeerId, testSequenceId);
    ASSERT_EQ(status, Cfdp::Status::SUCCESS) << "sendAck failed";

    // Verify PDU was sent through dataOut port
    ASSERT_FROM_PORT_HISTORY_SIZE(1);

    // Get encoded PDU buffer
    const Fw::Buffer& pduBuffer = getSentPduBuffer(0);
    ASSERT_GT(pduBuffer.getSize(), 0) << "PDU size is zero";

    // Verify ACK PDU
    // ACK PDU is sent from receiver (component.getLocalEidParam()) to sender (testPeerId)
    // acknowledging the EOF directive
    // Subtype code 0: the acknowledged directive is not a Finished PDU (CCSDS 727.0-B-5 table 5-8)
    const U8 expectedSubtypeCode = 0;
    verifyAckPdu(pduBuffer, component.getLocalEidParam(), testPeerId, testSequenceId,
                 static_cast<Cfdp::FileDirective>(testDirectiveCode), expectedSubtypeCode,
                 static_cast<Cfdp::ConditionCode>(testConditionCode),
                 static_cast<Cfdp::AckTxnStatus>(testTransactionStatus));
}

void CfdpManagerTester::testNakPduSegmentCountLimit() {
    // Parse-side boundary for the NAK segment request list. A peer may send more
    // segment requests than NakMaxSegments. The parsed count must clamp to the limit
    // for any input size, including counts of 256 and above that would wrap the U8
    // count field if it were narrowed before the limit check.
    const U32 counts[] = {0, 1, NakMaxSegments, NakMaxSegments + 1, 255, 256, 259, 512};

    for (U32 numSegs : counts) {
        // Use a zero-segment NAK to obtain a valid header, then write the body by hand
        // so the segment list can exceed what addSegment() allows.
        Cfdp::NakPdu source;
        source.initialize(Cfdp::PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2,
                          1,               // source EID
                          7,               // transaction sequence
                          2,               // destination EID
                          0,               // scope start
                          numSegs * 1024U  // scope end
        );
        Cfdp::PduHeader header = source.asHeader();

        const U32 segmentBytes = static_cast<U32>(2 * sizeof(FileSize));
        const U32 bodyLen = 1 + segmentBytes + numSegs * segmentBytes;  // directive + scope + segments
        const U32 bufLen = header.getBufferSize() + bodyLen;
        header.setPduDataLength(static_cast<U16>(bodyLen));

        static U8 raw[16384];
        ASSERT_LE(bufLen, sizeof(raw));
        Fw::SerialBuffer sb(raw, bufLen);

        ASSERT_EQ(Fw::FW_SERIALIZE_OK, header.toSerialBuffer(sb));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, sb.serializeFrom(static_cast<U8>(Cfdp::FileDirective::FILE_DIRECTIVE_NAK)));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, sb.serializeFrom(static_cast<FileSize>(0)));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, sb.serializeFrom(static_cast<FileSize>(numSegs * 1024U)));
        for (U32 i = 0; i < numSegs; i++) {
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, sb.serializeFrom(static_cast<FileSize>(i * 1024U)));
            ASSERT_EQ(Fw::FW_SERIALIZE_OK, sb.serializeFrom(static_cast<FileSize>((i + 1) * 1024U)));
        }

        Cfdp::NakPdu parsed;
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, parsed.deserializeFrom(sb)) << "segments in PDU: " << numSegs;

        const U32 expected = std::min<U32>(numSegs, NakMaxSegments);
        EXPECT_EQ(expected, static_cast<U32>(parsed.getNumSegments())) << "segments in PDU: " << numSegs;

        // The retained segments are the leading ones, in order
        for (U8 i = 0; i < parsed.getNumSegments(); i++) {
            EXPECT_EQ(static_cast<FileSize>(i * 1024U), parsed.getSegment(i).offsetStart)
                << "segments in PDU: " << numSegs << " index " << static_cast<int>(i);
            EXPECT_EQ(static_cast<FileSize>((i + 1) * 1024U), parsed.getSegment(i).offsetEnd)
                << "segments in PDU: " << numSegs << " index " << static_cast<int>(i);
        }
    }
}

void CfdpManagerTester::testNakPdu() {
    // Test pattern:
    // 1. Setup transaction
    // 2. Construct NAK PDU with scope_start and scope_end
    // 3. Invoke Engine->sendNak()
    // 4. Capture PDU from dataOut and validate

    // Configure transaction for NAK PDU emission
    const char* srcFile = "/tmp/test_nak.bin";
    const char* dstFile = "/tmp/dest_nak.bin";
    const FileSize fileSize = 4096;
    const U8 channelId = 0;
    const U32 testSequenceId = 99;
    const U32 testPeerId = 200;

    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_R2,  // Receiver, class 2 (acknowledged mode)
                                            channelId, srcFile, dstFile, fileSize, testSequenceId, testPeerId);
    ASSERT_NE(txn, nullptr) << "Failed to create test transaction";

    // Clear port history before test
    this->clearHistory();

    // Create and initialize NAK PDU
    Cfdp::NakPdu nakPdu;
    Cfdp::PduDirection direction = Cfdp::PduDirection::DIRECTION_TOWARD_SENDER;
    const FileSize testScopeStart = 0;       // Scope covers entire file
    const FileSize testScopeEnd = fileSize;  // Scope covers entire file

    // NAK PDU is sent from receiver (component.getLocalEidParam()) to sender (testPeerId)
    // requesting retransmission of missing data

    nakPdu.initialize(direction,
                      Cfdp::Class::CLASS_2,          // Class 2 (acknowledged mode)
                      component.getLocalEidParam(),  // source EID (receiver/local)
                      testSequenceId,                // transaction sequence number
                      testPeerId,                    // destination EID (sender/peer)
                      testScopeStart,                // scope start
                      testScopeEnd                   // scope end
    );

    // Add segment requests indicating specific missing data ranges
    // Simulates receiver requesting retransmission of 3 gaps

    // Gap 1: Missing data from 512-1024
    nakPdu.addSegment(512, 1024);

    // Gap 2: Missing data from 2048-2560
    nakPdu.addSegment(2048, 2560);

    // Gap 3: Missing data from 3584-4096
    nakPdu.addSegment(3584, 4096);

    // Invoke sendNak using refactored API
    Cfdp::Status::T status = component.m_engine->sendNak(txn, nakPdu);
    ASSERT_EQ(status, Cfdp::Status::SUCCESS) << "sendNak failed";

    // Verify PDU was sent through dataOut port
    ASSERT_FROM_PORT_HISTORY_SIZE(1);

    // Get encoded PDU buffer
    const Fw::Buffer& pduBuffer = getSentPduBuffer(0);
    ASSERT_GT(pduBuffer.getSize(), 0) << "PDU size is zero";

    // Verify NAK PDU

    // Define expected segment requests
    Cfdp::SegmentRequest expectedSegments[3];
    expectedSegments[0].offsetStart = 512;
    expectedSegments[0].offsetEnd = 1024;
    expectedSegments[1].offsetStart = 2048;
    expectedSegments[1].offsetEnd = 2560;
    expectedSegments[2].offsetStart = 3584;
    expectedSegments[2].offsetEnd = 4096;

    // Verify all fields including segments
    verifyNakPdu(pduBuffer, component.getLocalEidParam(), testPeerId, testSequenceId, testScopeStart, testScopeEnd, 3,
                 expectedSegments);
}

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc
