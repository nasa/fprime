// ======================================================================
// \title  CfdpManagerRxDisposalTests.cpp
// \brief  Tests that a reception that does not complete is reported failed and its file is
//         retained or removed per ChannelConfig.rx_keep_incomplete
// ======================================================================

#include <Fw/Com/ComPacket.hpp>
#include <Fw/Types/SerialBuffer.hpp>
#include <Os/File.hpp>
#include <Os/FileSystem.hpp>
#include <Svc/Ccsds/CfdpManager/test/ut/CfdpManagerTester.hpp>

#include <sys/stat.h>
#include <unistd.h>
#include <cstring>

namespace Svc {
namespace Ccsds {
namespace Cfdp {

namespace {

constexpr U16 RX_DISPOSAL_DATA_SIZE = 16;

bool fileExists(const char* path) {
    return Os::FileSystem::exists(path);
}

void fillData(U8* data, U16 size) {
    for (U16 i = 0; i < size; ++i) {
        data[i] = static_cast<U8>(i + 1);
    }
}

U32 checksumOf(const U8* data, U16 size) {
    CFDP::Checksum crc;
    crc.update(data, 0, size);
    return crc.getValue();
}

//! True if anything (file, directory, or dangling symlink) is at path
bool pathEntryExists(const char* path) {
    struct stat entry;
    return ::lstat(path, &entry) == 0;
}

//! Replace whatever is at path with a symlink that cannot be opened, even for creation
void replaceWithUnopenableLink(const char* path) {
    ASSERT_EQ(0, ::unlink(path)) << path;
    ASSERT_EQ(0, ::symlink("/nonexistent_dir/unopenable", path)) << path;
}

//! Path of an existing file a failed reception must never touch
const char* const RX_DISPOSAL_VICTIM = "test/ut/output/test_rx_disposal_victim.bin";
const U8 RX_DISPOSAL_VICTIM_DATA[4] = {0xCA, 0xFE, 0xF0, 0x0D};

void createVictimFile() {
    Os::File file;
    ASSERT_EQ(Os::File::OP_OK, file.open(RX_DISPOSAL_VICTIM, Os::File::OPEN_CREATE, Os::File::OVERWRITE));
    FwSizeType size = sizeof(RX_DISPOSAL_VICTIM_DATA);
    ASSERT_EQ(Os::File::OP_OK, file.write(RX_DISPOSAL_VICTIM_DATA, size));
    file.close();
}

}  // namespace

void CfdpManagerTester::setRxKeepIncomplete(U8 channelId, Cfdp::Keep::T keep) {
    Fw::ParamValid valid;
    ChannelArrayParams config = this->component.paramGet_ChannelConfig(valid);
    config[channelId].set_rx_keep_incomplete(keep);
    this->paramSet_ChannelConfig(config, Fw::ParamValid::VALID);
    this->paramSend_ChannelConfig(0, 0);
    ASSERT_EQ(keep, this->component.getRxKeepIncompleteParam(channelId));
}

void CfdpManagerTester::runRxUntilRecycled(U8 channelId, TransactionSeq transactionSeq, U32 maxCycles) {
    for (U32 cycle = 0; cycle < maxCycles; ++cycle) {
        if (this->findTransaction(channelId, transactionSeq) == nullptr) {
            return;
        }
        this->invoke_to_run1Hz(0, 0);
        this->component.doDispatch();
    }
    ASSERT_EQ(nullptr, this->findTransaction(channelId, transactionSeq))
        << "transaction " << transactionSeq << " was never recycled";
}

U32 CfdpManagerTester::rxRecycleCycleBudget(U8 channelId) {
    // Inactivity timer and post-inactivity retries, plus the full class 2 ACK/NAK retry schedule
    const U32 ackBudget = static_cast<U32>(this->component.getAckTimerParam(channelId)) *
                          (static_cast<U32>(this->component.getAckLimitParam(channelId)) +
                           static_cast<U32>(this->component.getNackLimitParam(channelId)) + 2);
    return this->component.getInactivityTimerParam(channelId) + this->component.getPostInactivitySendRetriesParam() +
           ackBudget + 10;
}

void CfdpManagerTester::expectRxFailedAndRemoved(TxnStatus expectedStatus, const char* path) {
    ASSERT_EVENTS_RxFileTransferCompleted_SIZE(0);
    ASSERT_EVENTS_RxFileTransferFailed_SIZE(1);
    if (this->eventHistory_RxFileTransferFailed->size() == 1) {
        EXPECT_EQ(static_cast<U8>(expectedStatus), this->eventHistory_RxFileTransferFailed->at(0).conditionCode);
    }
    ASSERT_EVENTS_DanglingFileHandleClosed_SIZE(0);
    ASSERT_EVENTS_FileRemoveFailed_SIZE(0);
    EXPECT_FALSE(fileExists(path)) << path << " should have been removed";
}

void CfdpManagerTester::expectRxFailedAndRetained(TxnStatus expectedStatus, const char* path) {
    ASSERT_EVENTS_RxFileTransferCompleted_SIZE(0);
    ASSERT_EVENTS_RxFileTransferFailed_SIZE(1);
    if (this->eventHistory_RxFileTransferFailed->size() == 1) {
        EXPECT_EQ(static_cast<U8>(expectedStatus), this->eventHistory_RxFileTransferFailed->at(0).conditionCode);
    }
    ASSERT_EVENTS_DanglingFileHandleClosed_SIZE(0);
    ASSERT_EVENTS_FileRemoveFailed_SIZE(0);
    EXPECT_TRUE(pathEntryExists(path)) << path << " should have been retained";
}

void CfdpManagerTester::expectRxFailedAndDisposed(Cfdp::Keep::T keep, TxnStatus expectedStatus, const char* path) {
    if (keep == Cfdp::Keep::KEEP) {
        expectRxFailedAndRetained(expectedStatus, path);
    } else {
        expectRxFailedAndRemoved(expectedStatus, path);
        EXPECT_FALSE(pathEntryExists(path)) << path << " should have been removed";
    }
}

void CfdpManagerTester::testClass1RxChecksumMismatchRemovesFile() {
    const U8 channelId = 0;
    const TransactionSeq transactionSeq = 520;
    const char* srcFile = "/ground/test_rx_disposal_crc_source.bin";
    const char* dstFile = "test/ut/output/test_rx_disposal_crc_received.bin";
    U8 data[RX_DISPOSAL_DATA_SIZE];
    fillData(data, sizeof(data));

    cleanupTestFile(dstFile);
    setRxKeepIncomplete(channelId, Cfdp::Keep::DELETE);
    this->clearHistory();

    TransactionSetup setup;
    setupRxTransaction(srcFile, dstFile, channelId, TEST_GROUND_EID, Cfdp::Class::CLASS_1, sizeof(data), transactionSeq,
                       TxnState::TXN_STATE_R1, setup);
    sendFileDataPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq, 0, sizeof(data), data,
                    Cfdp::Class::CLASS_1);
    component.doDispatch();
    ASSERT_TRUE(fileExists(dstFile));

    sendEofPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
               Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, checksumOf(data, sizeof(data)) + 1, sizeof(data),
               Cfdp::Class::CLASS_1);
    component.doDispatch();

    ASSERT_EVENTS_RxCrcMismatch_SIZE(1);
    expectRxFailedAndRemoved(TxnStatus::TXN_STATUS_FILE_CHECKSUM_FAILURE, dstFile);
    cleanupTestFile(dstFile);
}

void CfdpManagerTester::testClass1RxSizeMismatchRemovesFile() {
    const U8 channelId = 0;
    const TransactionSeq transactionSeq = 521;
    const char* srcFile = "/ground/test_rx_disposal_size_source.bin";
    const char* dstFile = "test/ut/output/test_rx_disposal_size_received.bin";
    U8 data[RX_DISPOSAL_DATA_SIZE];
    fillData(data, sizeof(data));

    cleanupTestFile(dstFile);
    setRxKeepIncomplete(channelId, Cfdp::Keep::DELETE);
    this->clearHistory();

    TransactionSetup setup;
    setupRxTransaction(srcFile, dstFile, channelId, TEST_GROUND_EID, Cfdp::Class::CLASS_1, sizeof(data), transactionSeq,
                       TxnState::TXN_STATE_R1, setup);
    sendFileDataPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq, 0, sizeof(data), data,
                    Cfdp::Class::CLASS_1);
    component.doDispatch();
    ASSERT_TRUE(fileExists(dstFile));

    // Correct checksum, but the EOF declares a different size than the metadata
    sendEofPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
               Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, checksumOf(data, sizeof(data)), sizeof(data) + 4,
               Cfdp::Class::CLASS_1);
    component.doDispatch();

    ASSERT_EVENTS_RxFileSizeMismatch_SIZE(1);
    expectRxFailedAndRemoved(TxnStatus::TXN_STATUS_FILE_SIZE_ERROR, dstFile);
    cleanupTestFile(dstFile);
}

void CfdpManagerTester::testClass2RxChecksumMismatchRemovesFile() {
    const U8 channelId = 0;
    const TransactionSeq transactionSeq = 522;
    const char* srcFile = "/ground/test_rx_disposal_crc2_source.bin";
    const char* dstFile = "test/ut/output/test_rx_disposal_crc2_received.bin";
    U8 data[RX_DISPOSAL_DATA_SIZE];
    fillData(data, sizeof(data));

    cleanupTestFile(dstFile);
    setRxKeepIncomplete(channelId, Cfdp::Keep::DELETE);
    this->clearHistory();

    TransactionSetup setup;
    setupRxTransaction(srcFile, dstFile, channelId, TEST_GROUND_EID, Cfdp::Class::CLASS_2, sizeof(data), transactionSeq,
                       TxnState::TXN_STATE_R2, setup);
    sendFileDataPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq, 0, sizeof(data), data,
                    Cfdp::Class::CLASS_2);
    component.doDispatch();
    sendEofPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
               Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, checksumOf(data, sizeof(data)) + 1, sizeof(data),
               Cfdp::Class::CLASS_2);
    component.doDispatch();
    ASSERT_TRUE(fileExists(dstFile));

    // The sender never acknowledges the FIN, so the transaction ends on its retry limits
    runRxUntilRecycled(channelId, transactionSeq, rxRecycleCycleBudget(channelId));

    ASSERT_EVENTS_RxCrcMismatch_SIZE(1);
    expectRxFailedAndRemoved(TxnStatus::TXN_STATUS_FILE_CHECKSUM_FAILURE, dstFile);
    // The FIN reports the removal, and this entity as the one that declared the fault
    expectLastFin(Cfdp::FinFileStatus::FIN_FILE_STATUS_DISCARDED, component.getLocalEidParam());
    cleanupTestFile(dstFile);
}

void CfdpManagerTester::runRxInactivityCase(Cfdp::Class::T cfdpClass,
                                            TransactionSeq transactionSeq,
                                            Cfdp::Keep::T keep) {
    const U8 channelId = 0;
    const char* srcFile = "/ground/test_rx_disposal_timeout_source.bin";
    const char* dstFile = "test/ut/output/test_rx_disposal_timeout_received.bin";
    U8 data[RX_DISPOSAL_DATA_SIZE];
    fillData(data, sizeof(data));

    cleanupTestFile(dstFile);
    setRxKeepIncomplete(channelId, keep);
    this->clearHistory();

    // The sender declares more data than it sends, then goes quiet
    TransactionSetup setup;
    setupRxTransaction(srcFile, dstFile, channelId, TEST_GROUND_EID, cfdpClass, 10 * sizeof(data), transactionSeq,
                       (cfdpClass == Cfdp::Class::CLASS_1) ? TxnState::TXN_STATE_R1 : TxnState::TXN_STATE_R2, setup);
    sendFileDataPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq, 0, sizeof(data), data,
                    cfdpClass);
    component.doDispatch();
    ASSERT_TRUE(fileExists(dstFile));

    runRxUntilRecycled(channelId, transactionSeq, rxRecycleCycleBudget(channelId));

    if (cfdpClass == Cfdp::Class::CLASS_1) {
        // Class 1 has no retries: the inactivity timer ends it and recycles the slot directly
        ASSERT_EVENTS_RxInactivityTimeout_SIZE(1);
        expectRxFailedAndDisposed(keep, TxnStatus::TXN_STATUS_INACTIVITY_DETECTED, dstFile);
    } else {
        // Class 2 keeps NAKing the missing data and gives up on the NAK limit first
        ASSERT_EVENTS_RxNakLimitReached_SIZE(1);
        expectRxFailedAndDisposed(keep, TxnStatus::TXN_STATUS_NAK_LIMIT_REACHED, dstFile);
    }
    cleanupTestFile(dstFile);
}

void CfdpManagerTester::testClass1RxInactivityRemovesFile() {
    runRxInactivityCase(Cfdp::Class::CLASS_1, 523, Cfdp::Keep::DELETE);
}

void CfdpManagerTester::testClass2RxStalledRemovesFile() {
    runRxInactivityCase(Cfdp::Class::CLASS_2, 524, Cfdp::Keep::DELETE);
}

void CfdpManagerTester::testClass2RxWithoutMetadataRemovesTempFile() {
    runRxWithoutMetadataCase(525, Cfdp::Keep::DELETE);
}

void CfdpManagerTester::runRxWithoutMetadataCase(TransactionSeq transactionSeq, Cfdp::Keep::T keep) {
    const U8 channelId = 0;
    U8 data[RX_DISPOSAL_DATA_SIZE];
    fillData(data, sizeof(data));

    setRxKeepIncomplete(channelId, keep);
    this->clearHistory();

    // File data with no metadata: the reception is staged in a temporary file
    sendFileDataPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq, 0, sizeof(data), data,
                    Cfdp::Class::CLASS_2);
    component.doDispatch();
    ASSERT_EVENTS_RxTempFileCreated_SIZE(1);
    const Fw::String tmpFile = this->eventHistory_RxTempFileCreated->at(0).filename;
    ASSERT_TRUE(fileExists(tmpFile.toChar())) << tmpFile.toChar();

    runRxUntilRecycled(channelId, transactionSeq, rxRecycleCycleBudget(channelId));

    ASSERT_EVENTS_RxFileTransferCompleted_SIZE(0);
    ASSERT_EVENTS_RxFileTransferFailed_SIZE(1);
    ASSERT_EVENTS_DanglingFileHandleClosed_SIZE(0);
    ASSERT_EVENTS_FileRemoveFailed_SIZE(0);
    EXPECT_EQ(keep == Cfdp::Keep::KEEP, fileExists(tmpFile.toChar())) << tmpFile.toChar();
    cleanupTestFile(tmpFile.toChar());
}

// ----------------------------------------------------------------------
// ChannelConfig.rx_keep_incomplete = KEEP (the default): the file is retained
// ----------------------------------------------------------------------

void CfdpManagerTester::testClass1RxChecksumMismatchRetainsFile() {
    const U8 channelId = 0;
    const TransactionSeq transactionSeq = 530;
    const char* srcFile = "/ground/test_rx_retain_crc_source.bin";
    const char* dstFile = "test/ut/output/test_rx_retain_crc_received.bin";
    U8 data[RX_DISPOSAL_DATA_SIZE];
    fillData(data, sizeof(data));

    cleanupTestFile(dstFile);
    this->clearHistory();

    // The parameter is left untouched: retain is the default
    ASSERT_EQ(Cfdp::Keep::KEEP, this->component.getRxKeepIncompleteParam(channelId));

    TransactionSetup setup;
    setupRxTransaction(srcFile, dstFile, channelId, TEST_GROUND_EID, Cfdp::Class::CLASS_1, sizeof(data), transactionSeq,
                       TxnState::TXN_STATE_R1, setup);
    sendFileDataPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq, 0, sizeof(data), data,
                    Cfdp::Class::CLASS_1);
    component.doDispatch();
    sendEofPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
               Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, checksumOf(data, sizeof(data)) + 1, sizeof(data),
               Cfdp::Class::CLASS_1);
    component.doDispatch();

    // Reported failed exactly as in discard mode; only the file differs
    ASSERT_EVENTS_RxCrcMismatch_SIZE(1);
    expectRxFailedAndRetained(TxnStatus::TXN_STATUS_FILE_CHECKSUM_FAILURE, dstFile);
    verifyReceivedFile(dstFile, data, sizeof(data));
    cleanupTestFile(dstFile);
}

void CfdpManagerTester::testClass1RxInactivityRetainsFile() {
    runRxInactivityCase(Cfdp::Class::CLASS_1, 531, Cfdp::Keep::KEEP);
}

void CfdpManagerTester::testClass2RxStalledRetainsFile() {
    runRxInactivityCase(Cfdp::Class::CLASS_2, 532, Cfdp::Keep::KEEP);
}

void CfdpManagerTester::testClass2RxWithoutMetadataRetainsTempFile() {
    runRxWithoutMetadataCase(533, Cfdp::Keep::KEEP);
}

void CfdpManagerTester::testClass1RxVerifiedFileKeptWhenDiscarding() {
    // DELETE governs only receptions that do not complete: a verified file is always kept
    const U8 channelId = 0;
    const TransactionSeq transactionSeq = 534;
    const char* srcFile = "/ground/test_rx_discard_ok_source.bin";
    const char* dstFile = "test/ut/output/test_rx_discard_ok_received.bin";
    U8 data[RX_DISPOSAL_DATA_SIZE];
    fillData(data, sizeof(data));

    cleanupTestFile(dstFile);
    setRxKeepIncomplete(channelId, Cfdp::Keep::DELETE);
    this->clearHistory();

    TransactionSetup setup;
    setupRxTransaction(srcFile, dstFile, channelId, TEST_GROUND_EID, Cfdp::Class::CLASS_1, sizeof(data), transactionSeq,
                       TxnState::TXN_STATE_R1, setup);
    sendFileDataPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq, 0, sizeof(data), data,
                    Cfdp::Class::CLASS_1);
    component.doDispatch();
    sendEofPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
               Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, checksumOf(data, sizeof(data)), sizeof(data),
               Cfdp::Class::CLASS_1);
    component.doDispatch();

    ASSERT_EVENTS_RxFileTransferCompleted_SIZE(1);
    ASSERT_EVENTS_RxFileTransferFailed_SIZE(0);
    verifyReceivedFile(dstFile, data, sizeof(data));
    cleanupTestFile(dstFile);
}

void CfdpManagerTester::testClass1RxFileCreateFailureReportsFailed() {
    // The destination cannot be created: reported failed, and there is no file to dispose of
    const U8 channelId = 0;
    const TransactionSeq transactionSeq = 535;

    setRxKeepIncomplete(channelId, Cfdp::Keep::DELETE);
    this->clearHistory();

    sendMetadataPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq, RX_DISPOSAL_DATA_SIZE,
                    "/ground/test_rx_disposal_nocreate.bin", "/nonexistent_dir/test_rx_disposal_nocreate.bin",
                    Cfdp::Class::CLASS_1, 0);
    component.doDispatch();

    ASSERT_EVENTS_RxFileTransferCompleted_SIZE(0);
    ASSERT_EVENTS_RxFileTransferFailed_SIZE(1);
    EXPECT_EQ(static_cast<U8>(TxnStatus::TXN_STATUS_FILESTORE_REJECTION),
              this->eventHistory_RxFileTransferFailed->at(0).conditionCode);
    ASSERT_EVENTS_FileRemoveFailed_SIZE(0);
}

// ----------------------------------------------------------------------
// Class 1 PDUs that fail to deserialize
// ----------------------------------------------------------------------

void CfdpManagerTester::runClass1RxMalformedPduCase(bool malformedEof,
                                                    TransactionSeq transactionSeq,
                                                    Cfdp::Keep::T keep) {
    const U8 channelId = 0;
    const char* srcFile = "/ground/test_rx_disposal_malformed_source.bin";
    const char* dstFile = "test/ut/output/test_rx_disposal_malformed_received.bin";
    const EntityId localEid = component.getLocalEidParam();
    U8 data[RX_DISPOSAL_DATA_SIZE];
    fillData(data, sizeof(data));

    cleanupTestFile(dstFile);
    setRxKeepIncomplete(channelId, keep);
    this->clearHistory();

    TransactionSetup setup;
    setupRxTransaction(srcFile, dstFile, channelId, TEST_GROUND_EID, Cfdp::Class::CLASS_1, 2 * sizeof(data),
                       transactionSeq, TxnState::TXN_STATE_R1, setup);
    sendFileDataPdu(channelId, TEST_GROUND_EID, localEid, transactionSeq, 0, sizeof(data), data, Cfdp::Class::CLASS_1);
    component.doDispatch();
    ASSERT_TRUE(fileExists(dstFile));

    // Serialize a valid PDU behind the packet descriptor, then cut its body short
    const FwSizeType descriptorSize = sizeof(FwPacketDescriptorType);
    U8 raw[300];
    const FwPacketDescriptorType descriptor = static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_FILE);
    raw[0] = static_cast<U8>((descriptor >> 8) & 0xFF);
    raw[1] = static_cast<U8>(descriptor & 0xFF);
    Fw::SerialBuffer sb(raw + descriptorSize, sizeof(raw) - descriptorSize);
    if (malformedEof) {
        Cfdp::EofPdu eofPdu;
        eofPdu.initialize(Cfdp::PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_1, TEST_GROUND_EID,
                          transactionSeq, localEid, Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR,
                          checksumOf(data, sizeof(data)), sizeof(data));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, eofPdu.serializeTo(sb));
    } else {
        Cfdp::FileDataPdu fileDataPdu;
        fileDataPdu.initialize(Cfdp::PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_1, TEST_GROUND_EID,
                               transactionSeq, localEid, sizeof(data), sizeof(data), data);
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, fileDataPdu.serializeTo(sb));
    }
    Fw::Buffer pduBuffer(raw, descriptorSize + sb.getSize() - (malformedEof ? 5 : (sizeof(data) + 2)));
    this->invoke_to_dataIn(channelId, pduBuffer);
    component.doDispatch();

    if (malformedEof) {
        ASSERT_EVENTS_FailEofPduDeserialization_SIZE(1);
    } else {
        ASSERT_EVENTS_FailFileDataPduDeserialization_SIZE(1);
    }
    expectRxFailedAndDisposed(keep, TxnStatus::TXN_STATUS_PROTOCOL_ERROR, dstFile);
    cleanupTestFile(dstFile);
}

void CfdpManagerTester::testClass1RxMalformedFileDataRemovesFile() {
    runClass1RxMalformedPduCase(false, 540, Cfdp::Keep::DELETE);
}

void CfdpManagerTester::testClass1RxMalformedFileDataRetainsFile() {
    runClass1RxMalformedPduCase(false, 541, Cfdp::Keep::KEEP);
}

void CfdpManagerTester::testClass1RxMalformedEofRemovesFile() {
    runClass1RxMalformedPduCase(true, 542, Cfdp::Keep::DELETE);
}

void CfdpManagerTester::testClass1RxMalformedEofRetainsFile() {
    runClass1RxMalformedPduCase(true, 543, Cfdp::Keep::KEEP);
}

// ----------------------------------------------------------------------
// Class 2 failures while the data is still in the temporary file
// ----------------------------------------------------------------------

void CfdpManagerTester::runClass2RxLateMetadataCase(LateMetadataFailure failure,
                                                    TransactionSeq transactionSeq,
                                                    Cfdp::Keep::T keep) {
    const U8 channelId = 0;
    const EntityId localEid = component.getLocalEidParam();
    const char* srcFile = "/ground/test_rx_disposal_late_md_source.bin";
    U8 data[RX_DISPOSAL_DATA_SIZE];
    fillData(data, sizeof(data));

    // A file already on board, at the destination the sender will name
    createVictimFile();
    setRxKeepIncomplete(channelId, keep);
    this->clearHistory();

    // File data with no metadata: the reception is staged in a temporary file
    sendFileDataPdu(channelId, TEST_GROUND_EID, localEid, transactionSeq, 0, sizeof(data), data, Cfdp::Class::CLASS_2);
    component.doDispatch();
    ASSERT_EVENTS_RxTempFileCreated_SIZE(1);
    const Fw::String tmpFile = this->eventHistory_RxTempFileCreated->at(0).filename;
    ASSERT_TRUE(fileExists(tmpFile.toChar())) << tmpFile.toChar();

    TxnStatus expectedStatus = TxnStatus::TXN_STATUS_FILE_SIZE_ERROR;
    const char* dstFile = RX_DISPOSAL_VICTIM;
    FileSize mdSize = sizeof(data);
    switch (failure) {
        case LateMetadataFailure::EOF_SIZE_MISMATCH:
            // The EOF arrives first and declares a different size than the Metadata PDU will
            sendEofPdu(channelId, TEST_GROUND_EID, localEid, transactionSeq,
                       Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, checksumOf(data, sizeof(data)), sizeof(data),
                       Cfdp::Class::CLASS_2);
            component.doDispatch();
            mdSize = 2 * sizeof(data);
            break;
        case LateMetadataFailure::DATA_PAST_SIZE:
            // The Metadata PDU declares a file smaller than the data already received
            mdSize = sizeof(data) / 2;
            break;
        case LateMetadataFailure::MOVE_FAILED:
            // The temporary file cannot be moved to the destination
            dstFile = "/nonexistent_dir/test_rx_disposal_late_md.bin";
            expectedStatus = TxnStatus::TXN_STATUS_FILESTORE_REJECTION;
            break;
        default:
            FAIL() << "unknown case";
    }
    sendMetadataPdu(channelId, TEST_GROUND_EID, localEid, transactionSeq, mdSize, srcFile, dstFile,
                    Cfdp::Class::CLASS_2, 1);
    component.doDispatch();

    switch (failure) {
        case LateMetadataFailure::EOF_SIZE_MISMATCH:
            ASSERT_EVENTS_RxEofMdSizeMismatch_SIZE(1);
            break;
        case LateMetadataFailure::DATA_PAST_SIZE:
            ASSERT_EVENTS_RxDataPastMdSize_SIZE(1);
            break;
        default:
            ASSERT_EVENTS_RxFileRenameFailed_SIZE(1);
            break;
    }

    // The sender never acknowledges the FIN, so the transaction ends on its retry limits
    runRxUntilRecycled(channelId, transactionSeq, rxRecycleCycleBudget(channelId));

    // Only the temporary file is disposed of; the file at the sender-named destination is untouched
    expectRxFailedAndDisposed(keep, expectedStatus, tmpFile.toChar());
    // The FIN file status follows the disposal, except that a filestore rejection is reported as such
    Cfdp::FinFileStatus expectedFileStatus = (keep == Cfdp::Keep::KEEP)
                                                 ? Cfdp::FinFileStatus::FIN_FILE_STATUS_RETAINED
                                                 : Cfdp::FinFileStatus::FIN_FILE_STATUS_DISCARDED;
    if (failure == LateMetadataFailure::MOVE_FAILED) {
        expectedFileStatus = Cfdp::FinFileStatus::FIN_FILE_STATUS_DISCARDED_FILESTORE;
    }
    expectLastFin(expectedFileStatus, localEid);
    verifyReceivedFile(RX_DISPOSAL_VICTIM, RX_DISPOSAL_VICTIM_DATA, sizeof(RX_DISPOSAL_VICTIM_DATA));
    cleanupTestFile(tmpFile.toChar());
    cleanupTestFile(RX_DISPOSAL_VICTIM);
}

void CfdpManagerTester::testClass2RxLateMetadataEofSizeMismatchRemovesOnlyTempFile() {
    runClass2RxLateMetadataCase(LateMetadataFailure::EOF_SIZE_MISMATCH, 550, Cfdp::Keep::DELETE);
}

void CfdpManagerTester::testClass2RxLateMetadataEofSizeMismatchRetainsTempFile() {
    runClass2RxLateMetadataCase(LateMetadataFailure::EOF_SIZE_MISMATCH, 551, Cfdp::Keep::KEEP);
}

void CfdpManagerTester::testClass2RxLateMetadataDataPastSizeRemovesOnlyTempFile() {
    runClass2RxLateMetadataCase(LateMetadataFailure::DATA_PAST_SIZE, 552, Cfdp::Keep::DELETE);
}

void CfdpManagerTester::testClass2RxMoveFailedRemovesTempFile() {
    runClass2RxLateMetadataCase(LateMetadataFailure::MOVE_FAILED, 553, Cfdp::Keep::DELETE);
}

void CfdpManagerTester::testClass2RxMoveFailedRetainsTempFile() {
    runClass2RxLateMetadataCase(LateMetadataFailure::MOVE_FAILED, 554, Cfdp::Keep::KEEP);
}

// ----------------------------------------------------------------------
// Class 2 failures after the reception closed its file
// ----------------------------------------------------------------------

void CfdpManagerTester::runClass2RxReopenAfterMoveFailedCase(TransactionSeq transactionSeq, Cfdp::Keep::T keep) {
    const U8 channelId = 0;
    const EntityId localEid = component.getLocalEidParam();
    const char* dstFile = "test/ut/output/test_rx_disposal_reopen_received.bin";
    U8 data[RX_DISPOSAL_DATA_SIZE];
    fillData(data, sizeof(data));

    (void)::unlink(dstFile);
    setRxKeepIncomplete(channelId, keep);
    // Keep the temp file on the destination's filesystem so the move is a rename, never a copy
    Fw::ParamValid valid;
    ChannelArrayParams config = this->component.paramGet_ChannelConfig(valid);
    config[channelId].set_tmp_dir(Fw::String("test/ut/output"));
    this->paramSet_ChannelConfig(config, Fw::ParamValid::VALID);
    this->paramSend_ChannelConfig(0, 0);
    this->clearHistory();

    sendFileDataPdu(channelId, TEST_GROUND_EID, localEid, transactionSeq, 0, sizeof(data), data, Cfdp::Class::CLASS_2);
    component.doDispatch();
    ASSERT_EVENTS_RxTempFileCreated_SIZE(1);
    const Fw::String tmpFile = this->eventHistory_RxTempFileCreated->at(0).filename;

    // The move to the destination will succeed, and reopening the moved entry will fail
    replaceWithUnopenableLink(tmpFile.toChar());

    sendMetadataPdu(channelId, TEST_GROUND_EID, localEid, transactionSeq, sizeof(data),
                    "/ground/test_rx_disposal_reopen_source.bin", dstFile, Cfdp::Class::CLASS_2, 1);
    component.doDispatch();
    ASSERT_EVENTS_RxFileRenameFailed_SIZE(0);
    ASSERT_EVENTS_RxFileReopenFailed_SIZE(1);
    ASSERT_FALSE(pathEntryExists(tmpFile.toChar()));
    ASSERT_TRUE(pathEntryExists(dstFile));

    runRxUntilRecycled(channelId, transactionSeq, rxRecycleCycleBudget(channelId));

    expectRxFailedAndDisposed(keep, TxnStatus::TXN_STATUS_FILESTORE_REJECTION, dstFile);
    (void)::unlink(dstFile);
}

void CfdpManagerTester::testClass2RxReopenAfterMoveFailedRemovesFile() {
    runClass2RxReopenAfterMoveFailedCase(560, Cfdp::Keep::DELETE);
}

void CfdpManagerTester::testClass2RxReopenAfterMoveFailedRetainsFile() {
    runClass2RxReopenAfterMoveFailedCase(561, Cfdp::Keep::KEEP);
}

void CfdpManagerTester::runClass2RxCrcReopenFailedCase(TransactionSeq transactionSeq, Cfdp::Keep::T keep) {
    const U8 channelId = 0;
    const EntityId localEid = component.getLocalEidParam();
    const char* dstFile = "test/ut/output/test_rx_disposal_crc_reopen_received.bin";
    U8 data[RX_DISPOSAL_DATA_SIZE];
    fillData(data, sizeof(data));

    (void)::unlink(dstFile);
    setRxKeepIncomplete(channelId, keep);
    this->clearHistory();

    TransactionSetup setup;
    setupRxTransaction("/ground/test_rx_disposal_crc_reopen_source.bin", dstFile, channelId, TEST_GROUND_EID,
                       Cfdp::Class::CLASS_2, sizeof(data), transactionSeq, TxnState::TXN_STATE_R2, setup);
    sendFileDataPdu(channelId, TEST_GROUND_EID, localEid, transactionSeq, 0, sizeof(data), data, Cfdp::Class::CLASS_2);
    component.doDispatch();

    // The file is closed and reopened for reading to verify its checksum; that reopen will fail
    replaceWithUnopenableLink(dstFile);

    sendEofPdu(channelId, TEST_GROUND_EID, localEid, transactionSeq, Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR,
               checksumOf(data, sizeof(data)), sizeof(data), Cfdp::Class::CLASS_2);
    component.doDispatch();

    runRxUntilRecycled(channelId, transactionSeq, rxRecycleCycleBudget(channelId));

    expectRxFailedAndDisposed(keep, TxnStatus::TXN_STATUS_FILE_SIZE_ERROR, dstFile);
    (void)::unlink(dstFile);
}

void CfdpManagerTester::testClass2RxCrcReopenFailedRemovesFile() {
    runClass2RxCrcReopenFailedCase(562, Cfdp::Keep::DELETE);
}

void CfdpManagerTester::testClass2RxCrcReopenFailedRetainsFile() {
    runClass2RxCrcReopenFailedCase(563, Cfdp::Keep::KEEP);
}

// ----------------------------------------------------------------------
// AbandonTransaction on a reception in progress
// ----------------------------------------------------------------------

void CfdpManagerTester::runRxAbandonCase(Cfdp::Class::T cfdpClass, TransactionSeq transactionSeq, Cfdp::Keep::T keep) {
    const U8 channelId = 0;
    const char* dstFile = "test/ut/output/test_rx_disposal_abandon_received.bin";
    U8 data[RX_DISPOSAL_DATA_SIZE];
    fillData(data, sizeof(data));

    cleanupTestFile(dstFile);
    setRxKeepIncomplete(channelId, keep);
    this->clearHistory();

    TransactionSetup setup;
    setupRxTransaction("/ground/test_rx_disposal_abandon_source.bin", dstFile, channelId, TEST_GROUND_EID, cfdpClass,
                       10 * sizeof(data), transactionSeq,
                       (cfdpClass == Cfdp::Class::CLASS_1) ? TxnState::TXN_STATE_R1 : TxnState::TXN_STATE_R2, setup);
    sendFileDataPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq, 0, sizeof(data), data,
                    cfdpClass);
    component.doDispatch();
    ASSERT_TRUE(fileExists(dstFile));

    this->sendCmd_AbandonTransaction(0, 0, channelId, transactionSeq, TEST_GROUND_EID);
    component.doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_ABANDONTRANSACTION, 0, Fw::CmdResponse::OK);
    ASSERT_EVENTS_TransactionAbandoned_SIZE(1);

    // An abandoned reception did not complete: failed, never completed, in both settings
    expectRxFailedAndDisposed(keep, TxnStatus::TXN_STATUS_CANCEL_REQUEST_RECEIVED, dstFile);
    cleanupTestFile(dstFile);
}

void CfdpManagerTester::testClass1RxAbandonRemovesFile() {
    runRxAbandonCase(Cfdp::Class::CLASS_1, 570, Cfdp::Keep::DELETE);
}

void CfdpManagerTester::testClass2RxAbandonRemovesFile() {
    runRxAbandonCase(Cfdp::Class::CLASS_2, 571, Cfdp::Keep::DELETE);
}

void CfdpManagerTester::testClass2RxAbandonRetainsFile() {
    runRxAbandonCase(Cfdp::Class::CLASS_2, 572, Cfdp::Keep::KEEP);
}

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc
