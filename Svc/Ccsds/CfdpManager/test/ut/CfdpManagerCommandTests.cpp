// ======================================================================
// \title  CfdpManagerCommandTests.cpp
// \author Brian Campuzano
// \brief  cpp file for CfdpManager component command unit tests
//
// ======================================================================

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <Fw/Com/ComPacket.hpp>
#include <Fw/Types/StringUtils.hpp>
#include <Os/File.hpp>
#include <Os/FileSystem.hpp>
#include <Svc/Ccsds/CfdpManager/Utils.hpp>
#include <limits>
#include "CfdpManagerTester.hpp"

namespace Svc {
namespace Ccsds {
namespace Cfdp {

namespace {

//! Create a sparse file with the given logical size. Only the first byte is written, so the
//! file occupies almost no physical storage however large its reported size is.
void createSparseFile(const char* path, FwSizeType size) {
    const int fd = ::open(path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    ASSERT_GE(fd, 0) << "Should create sparse test file " << path;
    const U8 firstByte = 0x5A;
    ASSERT_EQ(1, ::write(fd, &firstByte, 1));
    ASSERT_EQ(0, ::ftruncate(fd, static_cast<off_t>(size)));
    ASSERT_EQ(0, ::close(fd));
}

//! True when a file can be larger than the configured Cfdp::FileSize can represent
bool fileSizeCanExceedCfdpFileSize() {
    return (sizeof(FwSizeType) > sizeof(FileSize)) && (sizeof(off_t) > sizeof(FileSize));
}

}  // namespace

// ----------------------------------------------------------------------
// SendFile Command Tests
// ----------------------------------------------------------------------

void CfdpManagerTester::startDeleteSend(const char* srcFile,
                                        FwSizeType fileSize,
                                        Cfdp::Class::T cfdpClass,
                                        TransactionSetup& setup) {
    FwSizeType actualSize = 0;
    createAndVerifyTestFile(srcFile, fileSize, actualSize);
    this->clearHistory();
    this->m_pduCopyCount = 0;

    const U32 initialSeqNum = component.m_engine->m_seqNum;
    this->sendCmd_SendFile(0, 0, TEST_CHANNEL_ID_0, TEST_GROUND_EID, cfdpClass, Cfdp::Keep::DELETE, TEST_PRIORITY,
                           Fw::CmdStringArg(srcFile), Fw::CmdStringArg("/ground/tx_completion_dst.bin"));
    this->component.doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManager::OPCODE_SENDFILE, 0, Fw::CmdResponse::OK);

    setup.expectedSeqNum = initialSeqNum + 1;
    setup.txn = findTransaction(TEST_CHANNEL_ID_0, setup.expectedSeqNum);
    ASSERT_NE(nullptr, setup.txn) << "Transaction should exist";
}

void CfdpManagerTester::expectTxFailedAndSourceKept(const char* srcFile) {
    ASSERT_EVENTS_TxFileTransferCompleted_SIZE(0);
    ASSERT_EVENTS_TxFileTransferFailed_SIZE(1);
    ASSERT_TRUE(Os::FileSystem::exists(srcFile)) << "Source of a failed send must be kept";
    cleanupTestFile(srcFile);
}

void CfdpManagerTester::testSendFileZeroLength(Cfdp::Class::T cfdpClass) {
    // A zero-length file is sent as Metadata (size 0) and EOF, with no File Data PDU
    const char* srcFile = "test/ut/output/zero_length_file.bin";
    TransactionSetup setup;
    startDeleteSend(srcFile, 0, cfdpClass, setup);

    // First cycle sends Metadata, second cycle sends EOF
    this->runOneCycle();
    this->runOneCycle();
    ASSERT_FROM_PORT_HISTORY_SIZE(2);
    ASSERT_TRUE(isSentPduType(0, Cfdp::PduTypeEnum::METADATA));
    ASSERT_TRUE(isSentPduType(1, Cfdp::PduTypeEnum::END_OF_FILE));
    verifyEofPdu(this->getSentPduBuffer(1), component.getLocalEidParam(), TEST_GROUND_EID, setup.expectedSeqNum,
                 Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, 0, srcFile);

    if (cfdpClass == Cfdp::Class::CLASS_2) {
        ASSERT_EVENTS_TxFileTransferCompleted_SIZE(0);
        completeClass2Handshake(TEST_CHANNEL_ID_0, TEST_GROUND_EID, setup.expectedSeqNum, setup.txn);
    }

    ASSERT_EVENTS_TxFileTransferFailed_SIZE(0);
    ASSERT_EVENTS_TxFileTransferCompleted_SIZE(1);
    ASSERT_EVENTS_TxFileTransferCompleted(0, cfdpClass, setup.expectedSeqNum, component.getLocalEidParam(), srcFile,
                                          TEST_GROUND_EID, "/ground/tx_completion_dst.bin", 0);
    ASSERT_FALSE(Os::FileSystem::exists(srcFile)) << "DELETE source should be removed after completion";
}

void CfdpManagerTester::testClass1TxCompletesAfterEof() {
    // A Class 1 DELETE send is completed, and its source removed, only once the EOF is sent
    const char* srcFile = "test/ut/output/c1_eof_completion.bin";
    TransactionSetup setup;
    startDeleteSend(srcFile, 100, Cfdp::Class::CLASS_1, setup);

    // First cycle: Metadata and File Data are sent, the EOF is still pending
    this->runOneCycle();
    ASSERT_FROM_PORT_HISTORY_SIZE(2);
    ASSERT_EVENTS_TxFileTransferCompleted_SIZE(0);
    ASSERT_TRUE(Os::FileSystem::exists(srcFile)) << "Source must be kept until the EOF is sent";

    // Second cycle: the EOF goes out and the send completes
    this->runOneCycle();
    ASSERT_FROM_PORT_HISTORY_SIZE(3);
    ASSERT_TRUE(isSentPduType(2, Cfdp::PduTypeEnum::END_OF_FILE));
    ASSERT_EVENTS_TxFileTransferCompleted_SIZE(1);
    ASSERT_EVENTS_TxFileTransferFailed_SIZE(0);
    ASSERT_FALSE(Os::FileSystem::exists(srcFile)) << "DELETE source should be removed after the EOF";
}

void CfdpManagerTester::testClass1TxEofNeverSentFails() {
    // A Class 1 DELETE send whose EOF can never be sent ends as failed and keeps its source
    const char* srcFile = "test/ut/output/class1_eof_blocked.bin";
    TransactionSetup setup;
    startDeleteSend(srcFile, 100, Cfdp::Class::CLASS_1, setup);

    this->runOneCycle();
    ASSERT_FROM_PORT_HISTORY_SIZE(2);

    // No buffer from now on: the EOF cannot be sent
    this->setFailBufferAllocation(true);
    const U32 maxCycles = this->component.getInactivityTimerParam(TEST_CHANNEL_ID_0) +
                          this->component.getPostInactivitySendRetriesParam() + 2;
    for (U32 i = 0; (i < maxCycles) && (findTransaction(TEST_CHANNEL_ID_0, setup.expectedSeqNum) != nullptr); ++i) {
        this->runOneCycle();
    }
    this->setFailBufferAllocation(false);

    ASSERT_EQ(nullptr, findTransaction(TEST_CHANNEL_ID_0, setup.expectedSeqNum)) << "Transaction should be recycled";
    ASSERT_FROM_PORT_HISTORY_SIZE(2);
    ASSERT_EVENTS_TxInactivityTimeout_SIZE(1);
    ASSERT_EQ(static_cast<U8>(TxnStatus::TXN_STATUS_INACTIVITY_DETECTED),
              this->eventHistory_TxFileTransferFailed->at(0).conditionCode);
    expectTxFailedAndSourceKept(srcFile);
}

void CfdpManagerTester::testClass2TxFinNotDeliveredKeepsSource() {
    // A FIN with no error but delivery incomplete / file discarded must not complete a DELETE send
    const char* srcFile = "test/ut/output/c2_fin_undelivered.bin";
    TransactionSetup setup;
    startDeleteSend(srcFile, 100, Cfdp::Class::CLASS_2, setup);

    // Metadata and File Data, then EOF
    this->runOneCycle();
    this->runOneCycle();
    ASSERT_EQ(TxSubState::TX_SUB_STATE_CLOSEOUT_SYNC, setup.txn->m_state_data.send.sub_state);

    this->sendFinPdu(TEST_CHANNEL_ID_0, component.getLocalEidParam(), TEST_GROUND_EID, setup.expectedSeqNum,
                     Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, Cfdp::FinDeliveryCode::FIN_DELIVERY_CODE_INCOMPLETE,
                     Cfdp::FinFileStatus::FIN_FILE_STATUS_DISCARDED);
    this->component.doDispatch();

    ASSERT_EQ(TxnState::TXN_STATE_HOLD, setup.txn->m_state);
    ASSERT_EQ(static_cast<U8>(TxnStatus::TXN_STATUS_PROTOCOL_ERROR),
              this->eventHistory_TxFileTransferFailed->at(0).conditionCode);
    expectTxFailedAndSourceKept(srcFile);
}

void CfdpManagerTester::testAbandonTxInProgressKeepsSource() {
    // Abandoning a DELETE send while File Data is being sent reports it failed and keeps the source
    const char* srcFile = "test/ut/output/abandon_tx_active.bin";
    TransactionSetup setup;
    startDeleteSend(srcFile, 200000, Cfdp::Class::CLASS_1, setup);

    this->runOneCycle();
    ASSERT_EQ(TxSubState::TX_SUB_STATE_FILEDATA, setup.txn->m_state_data.send.sub_state)
        << "Send should still be in progress";

    this->sendCmd_AbandonTransaction(0, 0, TEST_CHANNEL_ID_0, setup.expectedSeqNum, component.getLocalEidParam());
    this->component.doDispatch();
    ASSERT_CMD_RESPONSE(1, CfdpManager::OPCODE_ABANDONTRANSACTION, 0, Fw::CmdResponse::OK);

    ASSERT_EQ(static_cast<U8>(TxnStatus::TXN_STATUS_CANCEL_REQUEST_RECEIVED),
              this->eventHistory_TxFileTransferFailed->at(0).conditionCode);
    expectTxFailedAndSourceKept(srcFile);
}

void CfdpManagerTester::testAbandonPortTxReportsError() {
    // An abandoned fileIn send is reported with STATUS_ERROR on fileDoneOut
    const char* srcFile = "test/ut/output/abandon_port_tx.bin";
    FwSizeType actualSize = 0;
    createAndVerifyTestFile(srcFile, 200000, actualSize);
    this->clearHistory();

    const U32 seqNum = component.m_engine->m_seqNum + 1;
    Svc::SendFileResponse response = invokeSendFilePort(srcFile, "/ground/abandon_port_dst.bin");
    ASSERT_EQ(Svc::SendFileStatus::STATUS_OK, response.get_status());
    this->component.drainFileInQueue();
    this->runOneCycle();

    this->sendCmd_AbandonTransaction(0, 0, TEST_CHANNEL_ID_0, seqNum, component.getLocalEidParam());
    this->component.doDispatch();

    ASSERT_from_fileDoneOut_SIZE(1);
    ASSERT_EQ(Svc::SendFileStatus::STATUS_ERROR, this->fromPortHistory_fileDoneOut->at(0).resp.get_status());
    expectTxFailedAndSourceKept(srcFile);
}

void CfdpManagerTester::testFailedCommandedSendWithoutDirectoryKeepsSource() {
    // The source of a failed commanded DELETE send given without a directory part is not
    // taken for a polled file: it is neither moved to fail_dir nor deleted
    const char* srcFile = "cfdp_no_dir_source.bin";
    const char* failDirPath = "test/ut/output/no_dir_fail_dir";
    const char* movedFile = "test/ut/output/no_dir_fail_dir/cfdp_no_dir_source.bin";
    (void)Os::FileSystem::removeFile(movedFile);
    (void)Os::FileSystem::removeDirectory(failDirPath);
    ASSERT_EQ(Os::FileSystem::OP_OK, Os::FileSystem::createDirectory(failDirPath));
    this->setKeepDirectoryParams(TEST_CHANNEL_ID_0, "", failDirPath);

    TransactionSetup setup;
    startDeleteSend(srcFile, 200000, Cfdp::Class::CLASS_1, setup);
    this->runOneCycle();

    this->sendCmd_CancelTransaction(0, 0, TEST_CHANNEL_ID_0, setup.expectedSeqNum, component.getLocalEidParam());
    this->component.doDispatch();
    // Cancel EOF is queued, then sent
    this->runOneCycle();
    this->runOneCycle();

    ASSERT_EVENTS_FailPollFileMove_SIZE(0);
    ASSERT_FALSE(Os::FileSystem::exists(movedFile)) << "Source must not be moved to fail_dir";
    (void)Os::FileSystem::removeDirectory(failDirPath);
    expectTxFailedAndSourceKept(srcFile);
}

void CfdpManagerTester::testFailedPlaybackFile(bool failDirSet) {
    // A file sent by a PlaybackDirectory command (DELETE) whose transfer fails is moved to
    // fail_dir; with no fail_dir it is left in place. It is never deleted.
    const char* srcDir = "test/ut/output/playback_fail_src";
    const char* srcFile = "test/ut/output/playback_fail_src/playback_fail.bin";
    const char* failDirPath = "test/ut/output/playback_fail_dir";
    const char* movedFile = "test/ut/output/playback_fail_dir/playback_fail.bin";
    (void)Os::FileSystem::removeFile(movedFile);
    (void)Os::FileSystem::removeDirectory(failDirPath);
    (void)Os::FileSystem::removeFile(srcFile);
    (void)Os::FileSystem::removeDirectory(srcDir);
    ASSERT_EQ(Os::FileSystem::OP_OK, Os::FileSystem::createDirectory(failDirPath));
    ASSERT_EQ(Os::FileSystem::OP_OK, Os::FileSystem::createDirectory(srcDir));
    this->setKeepDirectoryParams(TEST_CHANNEL_ID_0, "", failDirSet ? failDirPath : "");

    FwSizeType actualSize = 0;
    createAndVerifyTestFile(srcFile, 200000, actualSize);
    this->clearHistory();

    const U32 seqNum = component.m_engine->m_seqNum + 1;
    this->sendCmd_PlaybackDirectory(0, 0, TEST_CHANNEL_ID_0, TEST_GROUND_EID, Cfdp::Class::CLASS_1, Cfdp::Keep::DELETE,
                                    TEST_PRIORITY, Fw::CmdStringArg(srcDir), Fw::CmdStringArg("/ground"));
    this->component.doDispatch();
    ASSERT_CMD_RESPONSE(0, CfdpManager::OPCODE_PLAYBACKDIRECTORY, 0, Fw::CmdResponse::OK);

    // Run until the playback has started the send of the file, which is then still in progress
    Transaction* txn = nullptr;
    for (U32 i = 0; (i < 5) && ((txn == nullptr) || !txn->m_fd.isOpen()); ++i) {
        this->runOneCycle();
        txn = findTransaction(TEST_CHANNEL_ID_0, seqNum);
    }
    ASSERT_NE(nullptr, txn) << "Playback should have started a transaction";
    ASSERT_NE(nullptr, txn->m_pb) << "Transaction should belong to the playback";
    ASSERT_EQ(TxnState::TXN_STATE_S1, txn->m_state) << "Send should still be in progress";
    ASSERT_EQ(TxSubState::TX_SUB_STATE_FILEDATA, txn->m_state_data.send.sub_state)
        << "Send should still be in progress";

    this->sendCmd_AbandonTransaction(0, 0, TEST_CHANNEL_ID_0, seqNum, component.getLocalEidParam());
    this->component.doDispatch();

    ASSERT_EVENTS_TxFileTransferCompleted_SIZE(0);
    ASSERT_EVENTS_TxFileTransferFailed_SIZE(1);
    ASSERT_EVENTS_FailPollFileMove_SIZE(0);
    ASSERT_EVENTS_FileRemoveFailed_SIZE(0);
    if (failDirSet) {
        ASSERT_FALSE(Os::FileSystem::exists(srcFile)) << "Failed playback file should leave the source directory";
        ASSERT_TRUE(Os::FileSystem::exists(movedFile)) << "Failed playback file should be moved to fail_dir";
    } else {
        ASSERT_TRUE(Os::FileSystem::exists(srcFile)) << "Failed playback file must be kept when there is no fail_dir";
        ASSERT_FALSE(Os::FileSystem::exists(movedFile));
    }

    (void)Os::FileSystem::removeFile(movedFile);
    (void)Os::FileSystem::removeDirectory(failDirPath);
    (void)Os::FileSystem::removeFile(srcFile);
    (void)Os::FileSystem::removeDirectory(srcDir);
}

void CfdpManagerTester::testSendFileNonExistent() {
    // Test that attempting to send a nonexistent file is accepted
    // but will fail later when the transaction tries to open the file

    const char* nonExistentFile = "test/ut/output/does_not_exist.bin";
    const char* dstFile = "test/ut/output/dst_file.bin";

    U8 channelId = 0;
    EntityId destEid = 2;
    Fw::String srcFilename(nonExistentFile);
    Fw::String dstFilename(dstFile);

    // Clear any previous events
    this->clearHistory();

    // Send command to transfer nonexistent file
    this->sendCmd_SendFile(0,  // Instance
                           0,  // cmdSeq
                           channelId, destEid, Cfdp::Class::CLASS_1, Cfdp::Keep::KEEP,
                           0,  // priority
                           srcFilename, dstFilename);

    this->component.doDispatch();

    // Command is accepted - file validation happens during transaction execution
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_SENDFILE, 0, Fw::CmdResponse::OK);

    // Run component cycles to allow transaction to attempt file open
    for (U32 i = 0; i < 10; i++) {
        this->invoke_to_run1Hz(0, 0);
        this->component.doDispatch();
    }

    // Transaction should emit TxFileOpenFailed event when it tries to open nonexistent file
    // This demonstrates graceful error handling - command accepted, transaction fails with event
    // Total event count intentionally not pinned: running run1Hz cycles drives the
    // transaction state machine, which emits additional state-dependent events.
    ASSERT_EVENTS_TxFileOpenFailed_SIZE(1);
    ASSERT_EVENTS_TxFileOpenFailed(0, Cfdp::Class::CLASS_1, this->component.getLocalEidParam(), 1, nonExistentFile,
                                   Os::File::DOESNT_EXIST);
}

void CfdpManagerTester::testSendFileTooLarge() {
    // A source larger than the configured Cfdp::FileSize can represent must be rejected before
    // any PDU is sent. Before the fix the size was narrowed with a static_cast, so a source of
    // FileSize max + 2 bytes was sent as a one-byte file, reported as completed, and - with
    // DELETE retention - removed.
    if (!fileSizeCanExceedCfdpFileSize()) {
        GTEST_SKIP() << "Files cannot exceed Cfdp::FileSize on this platform/configuration";
    }

    const char* srcFile = "test/ut/output/too_large_src.bin";
    const char* dstFile = "test/ut/output/too_large_dst.bin";
    const FwSizeType maxSize = static_cast<FwSizeType>(std::numeric_limits<FileSize>::max());
    // max + 2 narrows to 1: a non-zero size, so the zero-length check cannot catch it
    const FwSizeType actualSize = maxSize + 2;
    createSparseFile(srcFile, actualSize);

    FwSizeType observedSize = 0;
    ASSERT_EQ(Os::FileSystem::OP_OK, Os::FileSystem::getFileSize(srcFile, observedSize));
    ASSERT_EQ(actualSize, observedSize) << "Test file should report its full logical size";

    U8 channelId = 0;
    EntityId destEid = 2;
    Fw::String srcFilename(srcFile);
    Fw::String dstFilename(dstFile);
    const U32 faultsBefore = this->component.getChannelTelemetryRef(channelId).get_faultFileSizeMismatch();

    this->clearHistory();

    // DELETE retention: the destructive case
    this->sendCmd_SendFile(0,  // Instance
                           0,  // cmdSeq
                           channelId, destEid, Cfdp::Class::CLASS_1, Cfdp::Keep::DELETE,
                           0,  // priority
                           srcFilename, dstFilename);

    for (U32 i = 0; i < 10; i++) {
        this->invoke_to_run1Hz(0, 0);
        this->component.doDispatch();
    }

    // The command is accepted; the size is checked when the transaction opens the file
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_SENDFILE, 0, Fw::CmdResponse::OK);

    // The transfer is refused with the real size and the configured maximum
    ASSERT_EVENTS_TxFileTooLarge_SIZE(1);
    ASSERT_EVENTS_TxFileTooLarge(0, Cfdp::Class::CLASS_1, this->component.getLocalEidParam(), 1, srcFile,
                                 static_cast<U64>(actualSize), static_cast<U64>(maxSize));
    ASSERT_EQ(faultsBefore + 1, this->component.getChannelTelemetryRef(channelId).get_faultFileSizeMismatch());

    // Nothing was started, sent, or reported complete
    ASSERT_EVENTS_TxFileTransferStarted_SIZE(0);
    ASSERT_EVENTS_TxFileTransferCompleted_SIZE(0);
    ASSERT_from_dataOut_SIZE(0);

    // DELETE retention was not applied: the complete source is still there
    observedSize = 0;
    ASSERT_EQ(Os::FileSystem::OP_OK, Os::FileSystem::getFileSize(srcFile, observedSize))
        << "Oversized source must not be removed";
    ASSERT_EQ(actualSize, observedSize);

    ASSERT_EQ(Os::FileSystem::OP_OK, Os::FileSystem::removeFile(srcFile));
}

void CfdpManagerTester::testSendFileMaxRepresentableSize() {
    // Boundary: a source of exactly FileSize max bytes is representable and must still be
    // accepted. Only the start of the transfer is checked; the file is sparse and the
    // transfer is not run to completion.
    if (!fileSizeCanExceedCfdpFileSize()) {
        GTEST_SKIP() << "Files cannot exceed Cfdp::FileSize on this platform/configuration";
    }

    const char* srcFile = "test/ut/output/max_size_src.bin";
    const char* dstFile = "test/ut/output/max_size_dst.bin";
    const FwSizeType maxSize = static_cast<FwSizeType>(std::numeric_limits<FileSize>::max());
    createSparseFile(srcFile, maxSize);

    U8 channelId = 0;
    EntityId destEid = 2;
    Fw::String srcFilename(srcFile);
    Fw::String dstFilename(dstFile);
    const U32 initialSeq = this->component.m_engine->m_seqNum;

    this->clearHistory();

    this->sendCmd_SendFile(0,  // Instance
                           0,  // cmdSeq
                           channelId, destEid, Cfdp::Class::CLASS_1, Cfdp::Keep::KEEP,
                           0,  // priority
                           srcFilename, dstFilename);
    this->component.doDispatch();
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_SENDFILE, 0, Fw::CmdResponse::OK);

    Transaction* txn = findTransaction(channelId, initialSeq + 1);
    ASSERT_NE(nullptr, txn);

    this->invoke_to_run1Hz(0, 0);
    this->component.doDispatch();

    ASSERT_EVENTS_TxFileTooLarge_SIZE(0);
    ASSERT_EVENTS_TxFileTransferStarted_SIZE(1);
    ASSERT_EQ(std::numeric_limits<FileSize>::max(), txn->m_fsize);

    // Abandon the in-progress transfer and clean up
    this->component.m_engine->finishTransaction(txn, false);
    ASSERT_EQ(Os::FileSystem::OP_OK, Os::FileSystem::removeFile(srcFile));
}

void CfdpManagerTester::testPollDirectoryFileTooLarge() {
    // A polled file is sent with DELETE retention, and a failed polled file is moved to
    // fail_dir or, when fail_dir is empty or the move fails, deleted. An oversized polled file
    // must be exempt from that: it is refused and left in place, since removing it would
    // destroy the only complete copy of a file that was never transferred.
    if (!fileSizeCanExceedCfdpFileSize()) {
        GTEST_SKIP() << "Files cannot exceed Cfdp::FileSize on this platform/configuration";
    }

    U8 channelId = 0;
    U8 pollId = 0;
    EntityId destEid = 2;
    U32 interval = 1;
    U8 priority = 0;
    Fw::String srcDir("test/ut/output/poll_too_large_src");
    Fw::String dstDir("test/ut/output/poll_too_large_dst");

    Os::FileSystem::Status dirStatus = Os::FileSystem::createDirectory(srcDir.toChar());
    ASSERT_TRUE(dirStatus == Os::FileSystem::OP_OK || dirStatus == Os::FileSystem::ALREADY_EXISTS);

    Fw::String testFilePath(srcDir);
    testFilePath += "/too_large.bin";
    const FwSizeType actualSize = static_cast<FwSizeType>(std::numeric_limits<FileSize>::max()) + 2;
    createSparseFile(testFilePath.toChar(), actualSize);

    this->clearHistory();

    this->sendCmd_PollDirectory(0,  // Instance
                                0,  // cmdSeq
                                channelId, pollId, destEid, Cfdp::Class::CLASS_1, priority, interval, srcDir, dstDir);
    this->component.doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_POLLDIRECTORY, 0, Fw::CmdResponse::OK);

    // Cycle until the poll has fired and the transaction has opened the file
    for (U32 i = 0; i < 20 && this->eventHistory_TxFileTooLarge->size() == 0; i++) {
        this->invoke_to_run1Hz(0, 0);
        this->component.doDispatch();
    }
    ASSERT_GE(this->eventHistory_TxFileTooLarge->size(), 1U) << "Poll should have picked up the oversized file";
    ASSERT_STREQ(testFilePath.toChar(), this->eventHistory_TxFileTooLarge->at(0).filename.toChar());
    ASSERT_EQ(static_cast<U64>(actualSize), this->eventHistory_TxFileTooLarge->at(0).fileSize);

    // The file stays in the directory, so later poll cycles find and refuse it again
    for (U32 i = 0; i < 20 && this->eventHistory_TxFileTooLarge->size() < 2; i++) {
        this->invoke_to_run1Hz(0, 0);
        this->component.doDispatch();
    }
    ASSERT_GE(this->eventHistory_TxFileTooLarge->size(), 2U) << "Oversized file should be reported on each poll";

    // Stop the poll before checking the file so no later cycle can touch it
    this->sendCmd_StopPollDirectory(0, 0, channelId, pollId);
    this->component.doDispatch();

    ASSERT_EVENTS_TxFileTransferCompleted_SIZE(0);
    ASSERT_from_dataOut_SIZE(0);

    // The oversized file is still in the polled directory, complete
    FwSizeType observedSize = 0;
    ASSERT_EQ(Os::FileSystem::OP_OK, Os::FileSystem::getFileSize(testFilePath.toChar(), observedSize))
        << "Oversized polled file must not be removed";
    ASSERT_EQ(actualSize, observedSize);

    Os::FileSystem::removeFile(testFilePath.toChar());
    Os::FileSystem::removeDirectory(srcDir.toChar());
}

// ----------------------------------------------------------------------
// StopPollDirectory Command Tests
// ----------------------------------------------------------------------

void CfdpManagerTester::testStopPollDirNotActive() {
    // Test that attempting to stop an inactive polling directory is accepted

    U8 channelId = 0;
    U8 pollId = 0;

    // Clear any previous events
    this->clearHistory();

    // Attempt to stop a poll directory that was never started
    this->sendCmd_StopPollDirectory(0,  // Instance
                                    0,  // cmdSeq
                                    channelId, pollId);

    this->component.doDispatch();

    // Command is accepted even though poll directory wasn't active
    // Command should succeed even though the polling directory is not active
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_STOPPOLLDIRECTORY, 0, Fw::CmdResponse::OK);

    // PollDirNotActive event should have been emitted
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PollDirNotActive_SIZE(1);
    ASSERT_EVENTS_PollDirNotActive(0, channelId, pollId);
}

void CfdpManagerTester::testStopPollDirActive() {
    // Test that stopping an active polling directory succeeds
    // This test demonstrates the fix for the inverted condition bug
    // Before fix: active directories returned ERROR (condition was inverted)
    // After fix: active directories are properly stopped

    U8 channelId = 0;
    U8 pollId = 0;
    EntityId destEid = 2;
    U32 interval = 60;
    U8 priority = 0;
    Fw::String srcDir("test/ut/output/poll_src");
    Fw::String dstDir("test/ut/output/poll_dst");

    // Create source directory
    Os::FileSystem::Status dirStatus = Os::FileSystem::createDirectory(srcDir.toChar());
    ASSERT_TRUE(dirStatus == Os::FileSystem::OP_OK || dirStatus == Os::FileSystem::ALREADY_EXISTS);

    // Clear events
    this->clearHistory();

    // Start a polling directory
    this->sendCmd_PollDirectory(0,  // Instance
                                0,  // cmdSeq
                                channelId, pollId, destEid, Cfdp::Class::CLASS_1, priority, interval, srcDir, dstDir);

    this->component.doDispatch();

    // Verify start succeeded
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_POLLDIRECTORY, 0, Fw::CmdResponse::OK);

    // Clear for stop command
    this->clearHistory();

    // Now stop the polling directory - this tests the fix
    this->sendCmd_StopPollDirectory(0,  // Instance
                                    0,  // cmdSeq
                                    channelId, pollId);

    this->component.doDispatch();

    // With the fix, stopping an ENABLED directory now succeeds
    // Before fix: would have returned ERROR with "not active" message
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_STOPPOLLDIRECTORY, 0, Fw::CmdResponse::OK);

    // Verify PollDirStopped event was emitted
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PollDirStopped_SIZE(1);
    ASSERT_EVENTS_PollDirStopped(0, channelId, pollId);

    // Clean up
    Os::FileSystem::Status removeStatus = Os::FileSystem::removeDirectory(srcDir.toChar());
    ASSERT_EQ(Os::FileSystem::OP_OK, removeStatus);
}

void CfdpManagerTester::testSendFileInvalidChannel() {
    // Test that attempting to send file with invalid channel ID returns VALIDATION_ERROR
    // and emits InvalidChannel event
    // Note: Channel validation happens BEFORE file validation, so we don't need a real file
    //
    // Event coverage: InvalidChannel

    const char* srcFile = "dummy_file.bin";
    const char* dstFile = "dummy_dst.bin";

    // Clear any previous events
    this->clearHistory();

    // Send command with invalid channel ID (>= NumChannels)
    U8 invalidChannelId = Cfdp::NumChannels;  // First invalid channel
    EntityId destEid = 2;
    Fw::String srcFilename(srcFile);
    Fw::String dstFilename(dstFile);

    this->sendCmd_SendFile(0,  // Instance
                           0,  // cmdSeq
                           invalidChannelId, destEid, Cfdp::Class::CLASS_1, Cfdp::Keep::KEEP,
                           0,  // priority
                           srcFilename, dstFilename);

    this->component.doDispatch();

    // Verify VALIDATION_ERROR response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_SENDFILE, 0, Fw::CmdResponse::VALIDATION_ERROR);

    // Verify InvalidChannel event was emitted with correct parameters
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_InvalidChannel_SIZE(1);
    ASSERT_EVENTS_InvalidChannel(0, invalidChannelId, Cfdp::NumChannels);
}

// ----------------------------------------------------------------------
// PlaybackDirectory Command Tests
// ----------------------------------------------------------------------

void CfdpManagerTester::testPlaybackDirectoryNominal() {
    // Test that PlaybackDirectory command with valid directory succeeds
    //
    // Event coverage: PlaybackInitiated

    const char* srcDir = "test/ut/output/playback_src";
    const char* dstDir = "test/ut/output/playback_dst";

    // Create source directory with a test file
    Os::FileSystem::Status dirStatus = Os::FileSystem::createDirectory(srcDir);
    ASSERT_TRUE(dirStatus == Os::FileSystem::OP_OK || dirStatus == Os::FileSystem::ALREADY_EXISTS);

    // Create a test file in the directory
    Fw::String testFilePath(srcDir);
    testFilePath += "/test.bin";
    Os::File file;
    Os::File::Status fileStatus = file.open(testFilePath.toChar(), Os::File::OPEN_CREATE, Os::File::OVERWRITE);
    ASSERT_EQ(Os::File::OP_OK, fileStatus);
    U8 testData[100] = {0};
    FwSizeType bytesToWrite = sizeof(testData);
    fileStatus = file.write(testData, bytesToWrite);
    ASSERT_EQ(Os::File::OP_OK, fileStatus);
    file.close();

    // Clear events
    this->clearHistory();

    // Send PlaybackDirectory command
    U8 channelId = 0;
    EntityId destEid = 2;
    Fw::String srcDirStr(srcDir);
    Fw::String dstDirStr(dstDir);

    this->sendCmd_PlaybackDirectory(0,  // Instance
                                    0,  // cmdSeq
                                    channelId, destEid, Cfdp::Class::CLASS_1, Cfdp::Keep::KEEP,
                                    0,  // priority
                                    srcDirStr, dstDirStr);

    this->component.doDispatch();

    // Verify command accepted
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_PLAYBACKDIRECTORY, 0, Fw::CmdResponse::OK);

    // Verify PlaybackInitiated event was emitted
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PlaybackInitiated_SIZE(1);
    ASSERT_EVENTS_PlaybackInitiated(0, srcDir);

    // Clean up
    Os::FileSystem::removeFile(testFilePath.toChar());
    Os::FileSystem::removeDirectory(srcDir);
}

void CfdpManagerTester::testPlaybackDirectoryInvalidChannel() {
    // Test that PlaybackDirectory command with invalid channel returns VALIDATION_ERROR
    //
    // Event coverage: InvalidChannel

    const char* srcDir = "test/ut/output/playback_src";
    const char* dstDir = "test/ut/output/playback_dst";

    // Clear events
    this->clearHistory();

    // Send command with invalid channel ID
    U8 invalidChannelId = Cfdp::NumChannels;
    EntityId destEid = 2;
    Fw::String srcDirStr(srcDir);
    Fw::String dstDirStr(dstDir);

    this->sendCmd_PlaybackDirectory(0,  // Instance
                                    0,  // cmdSeq
                                    invalidChannelId, destEid, Cfdp::Class::CLASS_1, Cfdp::Keep::KEEP,
                                    0,  // priority
                                    srcDirStr, dstDirStr);

    this->component.doDispatch();

    // Verify VALIDATION_ERROR response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_PLAYBACKDIRECTORY, 0, Fw::CmdResponse::VALIDATION_ERROR);

    // Verify InvalidChannel event was emitted
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_InvalidChannel_SIZE(1);
    ASSERT_EVENTS_InvalidChannel(0, invalidChannelId, Cfdp::NumChannels);
}

void CfdpManagerTester::testPlaybackDirectoryOpenFailed() {
    // Test that PlaybackDirectory command with nonexistent directory is accepted
    // but emits PlaybackDirOpenFailed event when directory open is attempted
    //
    // Event coverage: PlaybackDirOpenFailed

    const char* nonexistentDir = "test/ut/output/does_not_exist_playback";
    const char* dstDir = "test/ut/output/playback_dst";

    // Ensure directory doesn't exist
    Os::FileSystem::removeDirectory(nonexistentDir);

    // Clear events
    this->clearHistory();

    // Send command with nonexistent directory
    U8 channelId = 0;
    EntityId destEid = 2;
    Fw::String srcDirStr(nonexistentDir);
    Fw::String dstDirStr(dstDir);

    this->sendCmd_PlaybackDirectory(0,  // Instance
                                    0,  // cmdSeq
                                    channelId, destEid, Cfdp::Class::CLASS_1, Cfdp::Keep::KEEP,
                                    0,  // priority
                                    srcDirStr, dstDirStr);

    this->component.doDispatch();

    // Command is rejected with EXECUTION_ERROR because directory open fails immediately
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_PLAYBACKDIRECTORY, 0, Fw::CmdResponse::EXECUTION_ERROR);

    // Verify PlaybackDirOpenFailed event was emitted
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PlaybackDirOpenFailed_SIZE(1);
}

// ----------------------------------------------------------------------
// PollDirectory Command Tests
// ----------------------------------------------------------------------

void CfdpManagerTester::testPollDirectoryNominal() {
    // Test that PollDirectory command with valid directory succeeds
    //
    // Event coverage: PollDirInitiated

    U8 channelId = 0;
    U8 pollId = 0;
    EntityId destEid = 2;
    U32 interval = 60;  // seconds
    U8 priority = 0;
    Fw::String srcDir("test/ut/output/poll_src");
    Fw::String dstDir("test/ut/output/poll_dst");

    // Create source directory
    Os::FileSystem::Status dirStatus = Os::FileSystem::createDirectory(srcDir.toChar());
    ASSERT_TRUE(dirStatus == Os::FileSystem::OP_OK || dirStatus == Os::FileSystem::ALREADY_EXISTS);

    // Clear events
    this->clearHistory();

    // Send PollDirectory command
    this->sendCmd_PollDirectory(0,  // Instance
                                0,  // cmdSeq
                                channelId, pollId, destEid, Cfdp::Class::CLASS_1, priority, interval, srcDir, dstDir);

    this->component.doDispatch();

    // Verify command accepted
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_POLLDIRECTORY, 0, Fw::CmdResponse::OK);

    // Verify PollDirInitiated event was emitted
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PollDirInitiated_SIZE(1);
    ASSERT_EVENTS_PollDirInitiated(0, srcDir.toChar(), pollId);

    // Clean up - stop the poll
    this->clearHistory();
    this->sendCmd_StopPollDirectory(0, 0, channelId, pollId);
    this->component.doDispatch();

    // Clean up directory
    Os::FileSystem::removeDirectory(srcDir.toChar());
}

void CfdpManagerTester::testPollDirectoryInvalidChannel() {
    // Test that PollDirectory command with invalid channel returns VALIDATION_ERROR
    //
    // Event coverage: (uses existing InvalidChannel event)

    U8 invalidChannelId = Cfdp::NumChannels;
    U8 pollId = 0;
    EntityId destEid = 2;
    U32 interval = 60;
    U8 priority = 0;
    Fw::String srcDir("test/ut/output/poll_src");
    Fw::String dstDir("test/ut/output/poll_dst");

    // Clear events
    this->clearHistory();

    // Send command with invalid channel ID
    this->sendCmd_PollDirectory(0,  // Instance
                                0,  // cmdSeq
                                invalidChannelId, pollId, destEid, Cfdp::Class::CLASS_1, priority, interval, srcDir,
                                dstDir);

    this->component.doDispatch();

    // Verify VALIDATION_ERROR response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_POLLDIRECTORY, 0, Fw::CmdResponse::VALIDATION_ERROR);

    // InvalidChannel event should be emitted for invalid channel
    // (or poll-specific invalid channel event if one exists)
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_InvalidChannel_SIZE(1);
    ASSERT_EVENTS_InvalidChannel(0, invalidChannelId, Cfdp::NumChannels);
}

void CfdpManagerTester::testPollDirectoryBusy() {
    // Test that attempting to start a poll on a slot already in use emits PollDirBusy event
    //
    // Event coverage: PollDirBusy

    U8 channelId = 0;
    U8 pollId = 0;
    EntityId destEid = 2;
    U32 interval = 60;
    U8 priority = 0;
    Fw::String srcDir("test/ut/output/poll_busy_src");
    Fw::String dstDir("test/ut/output/poll_busy_dst");

    // Create source directory
    Os::FileSystem::Status dirStatus = Os::FileSystem::createDirectory(srcDir.toChar());
    ASSERT_TRUE(dirStatus == Os::FileSystem::OP_OK || dirStatus == Os::FileSystem::ALREADY_EXISTS);

    // Clear events
    this->clearHistory();

    // Start first poll on channel 0, pollId 0
    this->sendCmd_PollDirectory(0,  // Instance
                                0,  // cmdSeq
                                channelId, pollId, destEid, Cfdp::Class::CLASS_1, priority, interval, srcDir, dstDir);

    this->component.doDispatch();

    // Verify first command accepted
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_POLLDIRECTORY, 0, Fw::CmdResponse::OK);

    // Clear for second attempt
    this->clearHistory();

    // Attempt to start another poll on the same channel 0, pollId 0
    this->sendCmd_PollDirectory(0,  // Instance
                                0,  // cmdSeq
                                channelId, pollId, destEid, Cfdp::Class::CLASS_1, priority, interval, srcDir, dstDir);

    this->component.doDispatch();

    // Command may be accepted or rejected depending on implementation
    // But PollDirBusy event should be emitted
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PollDirBusy_SIZE(1);
    ASSERT_EVENTS_PollDirBusy(0, channelId, pollId);

    // Clean up - stop the first poll
    this->clearHistory();
    this->sendCmd_StopPollDirectory(0, 0, channelId, pollId);
    this->component.doDispatch();

    // Clean up directory
    Os::FileSystem::removeDirectory(srcDir.toChar());
}

void CfdpManagerTester::testPollDirectoryInvalidInterval() {
    // Test that PollDirectory command with a zero interval is rejected with
    // VALIDATION_ERROR and emits the InvalidPollInterval event.
    //
    // A zero interval would arm the poll timer with no time remaining, which is
    // not a valid polling configuration.
    //
    // Event coverage: InvalidPollInterval

    U8 channelId = 0;
    U8 pollId = 0;
    EntityId destEid = 2;
    U32 interval = 0;  // invalid - must be non-zero
    U8 priority = 0;
    Fw::String srcDir("test/ut/output/poll_src");
    Fw::String dstDir("test/ut/output/poll_dst");

    // Clear events
    this->clearHistory();

    // Send PollDirectory command with a zero interval
    this->sendCmd_PollDirectory(0,  // Instance
                                0,  // cmdSeq
                                channelId, pollId, destEid, Cfdp::Class::CLASS_1, priority, interval, srcDir, dstDir);

    this->component.doDispatch();

    // Verify VALIDATION_ERROR response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_POLLDIRECTORY, 0, Fw::CmdResponse::VALIDATION_ERROR);

    // Verify InvalidPollInterval event was emitted with the requested interval
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_InvalidPollInterval_SIZE(1);
    ASSERT_EVENTS_InvalidPollInterval(0, interval);
}

void CfdpManagerTester::testPollDirectoryTimerExpiry() {
    // Test that a polling directory actually fires once its interval timer
    // expires.
    //
    // Observable behavior: the poll timer is armed for `interval` seconds when
    // the poll is started, and each 1 Hz cycle decrements it by one second.
    // On the cycle after it reaches zero (EXPIRED) the poll opens the source
    // directory for playback, which sets the playback state busy. Before the
    // fix that expired branch was unreachable, so the playback never became
    // busy no matter how many cycles ran.

    U8 channelId = 0;
    U8 pollId = 0;
    EntityId destEid = 2;
    U32 interval = 3;  // seconds; small so the test only needs a few cycles
    U8 priority = 0;
    Fw::String srcDir("test/ut/output/poll_timer_src");
    Fw::String dstDir("test/ut/output/poll_timer_dst");

    // Create source directory with a single file to be picked up by the poll
    Os::FileSystem::Status dirStatus = Os::FileSystem::createDirectory(srcDir.toChar());
    ASSERT_TRUE(dirStatus == Os::FileSystem::OP_OK || dirStatus == Os::FileSystem::ALREADY_EXISTS);

    Fw::String testFilePath(srcDir);
    testFilePath += "/poll_file.bin";
    Os::File file;
    Os::File::Status fileStatus = file.open(testFilePath.toChar(), Os::File::OPEN_CREATE, Os::File::OVERWRITE);
    ASSERT_EQ(Os::File::OP_OK, fileStatus);
    U8 testData[64] = {0};
    FwSizeType bytesToWrite = sizeof(testData);
    fileStatus = file.write(testData, bytesToWrite);
    ASSERT_EQ(Os::File::OP_OK, fileStatus);
    file.close();

    // Clear events
    this->clearHistory();

    // Start the polling directory
    this->sendCmd_PollDirectory(0,  // Instance
                                0,  // cmdSeq
                                channelId, pollId, destEid, Cfdp::Class::CLASS_1, priority, interval, srcDir, dstDir);

    this->component.doDispatch();

    // Verify start succeeded
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_POLLDIRECTORY, 0, Fw::CmdResponse::OK);

    // Reach into the engine to observe the poll directory's playback state
    // (CfdpManagerTester is a friend of Channel/Engine).
    CfdpPollDir* pollDir = this->component.m_engine->m_channels[channelId]->getPollDir(pollId);

    // The playback is idle while the timer is counting down.
    ASSERT_FALSE(pollDir->pb.busy) << "Poll playback should be idle before the timer expires";

    // Cycle the engine while the timer counts down. After `interval` cycles the
    // timer has just reached EXPIRED but the poll has not fired yet.
    for (U32 i = 0; i < interval; i++) {
        this->invoke_to_run1Hz(0, 0);
        this->component.doDispatch();
    }
    ASSERT_FALSE(pollDir->pb.busy) << "Poll playback should not fire before the interval elapses";

    // One more cycle: the timer is now EXPIRED, so the poll initiates a
    // directory playback and the playback state becomes busy.
    this->invoke_to_run1Hz(0, 0);
    this->component.doDispatch();
    ASSERT_TRUE(pollDir->pb.busy) << "Poll should initiate a directory playback once the timer expires";

    // Clean up - stop the poll
    this->clearHistory();
    this->sendCmd_StopPollDirectory(0, 0, channelId, pollId);
    this->component.doDispatch();

    // Clean up files/directory
    Os::FileSystem::removeFile(testFilePath.toChar());
    Os::FileSystem::removeDirectory(srcDir.toChar());
}

// ----------------------------------------------------------------------
// SetChannelFlow Command Tests
// ----------------------------------------------------------------------

void CfdpManagerTester::testSetChannelFlowNominal() {
    // Test that SetChannelFlow command with valid channel succeeds
    //
    // Event coverage: SetFlowState

    U8 channelId = 0;
    Cfdp::Flow flowState = Cfdp::Flow::FROZEN;

    // Clear events
    this->clearHistory();

    // Send SetChannelFlow command
    this->sendCmd_SetChannelFlow(0,  // Instance
                                 0,  // cmdSeq
                                 channelId, flowState);

    this->component.doDispatch();

    // Verify command accepted
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_SETCHANNELFLOW, 0, Fw::CmdResponse::OK);

    // Verify SetFlowState event was emitted
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_SetFlowState_SIZE(1);
    ASSERT_EVENTS_SetFlowState(0, channelId, flowState);
}

void CfdpManagerTester::testSetChannelFlowInvalidChannel() {
    // Test that SetChannelFlow command with invalid channel returns validation error
    //
    // Event coverage: InvalidChannel

    U8 invalidChannelId = Cfdp::NumChannels;
    Cfdp::Flow flowState = Cfdp::Flow::FROZEN;

    // Clear events
    this->clearHistory();

    // Send command with invalid channel ID
    this->sendCmd_SetChannelFlow(0,  // Instance
                                 0,  // cmdSeq
                                 invalidChannelId, flowState);

    this->component.doDispatch();

    // Verify VALIDATION_ERROR response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_SETCHANNELFLOW, 0, Fw::CmdResponse::VALIDATION_ERROR);

    // Verify InvalidChannel event was emitted
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_InvalidChannel_SIZE(1);
    ASSERT_EVENTS_InvalidChannel(0, invalidChannelId, Cfdp::NumChannels);
}

// ----------------------------------------------------------------------
// SuspendResumeTransaction Command Tests
// ----------------------------------------------------------------------

void CfdpManagerTester::testSuspendResumeTransactionNominal() {
    // Test that SuspendResumeTransaction command can suspend and resume a transaction
    //
    // Event coverage: TransactionSuspended, TransactionResumed

    const char* srcFile = "test/ut/output/suspend_resume_test.bin";
    const char* destFile = "/dest/suspend_resume.bin";
    U8 channelId = 0;
    EntityId destEid = TEST_GROUND_EID;

    // Create source file for transaction
    Os::File file;
    file.open(srcFile, Os::File::OPEN_CREATE, Os::File::OVERWRITE);
    U8 testData[100];
    for (U8 i = 0; i < 100; i++) {
        testData[i] = i;
    }
    FwSizeType sizeToWrite = 100;
    file.write(testData, sizeToWrite);
    file.close();

    this->clearHistory();

    // Start a file transfer to create an active transaction
    Fw::String srcFileStr(srcFile);
    Fw::String destFileStr(destFile);
    this->sendCmd_SendFile(0, 0, channelId, destEid, Cfdp::Class::CLASS_2, Cfdp::Keep::DELETE, 0, srcFileStr,
                           destFileStr);
    this->component.doDispatch();

    // Run cycles to start transaction (but not complete it)
    for (U32 i = 0; i < 3; i++) {
        this->invoke_to_run1Hz(0, 0);
        this->component.doDispatch();
    }

    // Get the transaction sequence number from the component's local entity ID
    Cfdp::EntityId localEid = this->component.getLocalEidParam();
    Cfdp::TransactionSeq transactionSeq = 1;  // First transaction

    // Clear events before suspend command
    this->clearHistory();

    // Suspend the active transaction
    this->sendCmd_SuspendResumeTransaction(0,  // Instance
                                           0,  // cmdSeq
                                           channelId, transactionSeq, localEid, Cfdp::SuspendResume::SUSPEND);

    this->component.doDispatch();

    // Command should succeed
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_SUSPENDRESUMETRANSACTION, 0, Fw::CmdResponse::OK);

    // TransactionSuspended event emitted
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TransactionSuspended_SIZE(1);

    // Clear for resume test
    this->clearHistory();

    // Resume the suspended transaction
    this->sendCmd_SuspendResumeTransaction(0,  // Instance
                                           0,  // cmdSeq
                                           channelId, transactionSeq, localEid, Cfdp::SuspendResume::RESUME);

    this->component.doDispatch();

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_SUSPENDRESUMETRANSACTION, 0, Fw::CmdResponse::OK);

    // TransactionResumed event emitted
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TransactionResumed_SIZE(1);

    // Clean up test file
    Os::FileSystem::removeFile(srcFile);
}

void CfdpManagerTester::testSuspendResumeTransactionInvalidChannel() {
    // Test that SuspendResumeTransaction command with invalid channel returns validation error
    //
    // Event coverage: InvalidChannel

    U8 invalidChannelId = Cfdp::NumChannels;
    Cfdp::TransactionSeq transactionSeq = 1;
    Cfdp::EntityId entityId = 100;

    // Clear events
    this->clearHistory();

    // Send command with invalid channel ID
    this->sendCmd_SuspendResumeTransaction(0,  // Instance
                                           0,  // cmdSeq
                                           invalidChannelId, transactionSeq, entityId, Cfdp::SuspendResume::SUSPEND);

    this->component.doDispatch();

    // Verify VALIDATION_ERROR response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_SUSPENDRESUMETRANSACTION, 0,
                        Fw::CmdResponse::VALIDATION_ERROR);

    // Verify InvalidChannel event was emitted
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_InvalidChannel_SIZE(1);
    ASSERT_EVENTS_InvalidChannel(0, invalidChannelId, Cfdp::NumChannels);
}

void CfdpManagerTester::testSuspendResumeTransactionNotFound() {
    // Test that attempting to suspend/resume a nonexistent transaction is handled gracefully
    // This test documents the expected behavior when transaction is not found
    //
    // Event coverage: TransactionNotFound

    U8 channelId = 0;
    Cfdp::TransactionSeq transactionSeq = 999;  // Nonexistent transaction
    Cfdp::EntityId entityId = 100;

    // Clear events
    this->clearHistory();

    // Attempt to suspend nonexistent transaction
    this->sendCmd_SuspendResumeTransaction(0,  // Instance
                                           0,  // cmdSeq
                                           channelId, transactionSeq, entityId, Cfdp::SuspendResume::SUSPEND);

    this->component.doDispatch();

    // Command returns EXECUTION_ERROR (transaction not found)
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_SUSPENDRESUMETRANSACTION, 0,
                        Fw::CmdResponse::EXECUTION_ERROR);

    // TransactionNotFound event should be emitted
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TransactionNotFound_SIZE(1);
    ASSERT_EVENTS_TransactionNotFound(0, transactionSeq, entityId);
}

// ----------------------------------------------------------------------
// CancelTransaction Command Tests
// ----------------------------------------------------------------------

void CfdpManagerTester::testCancelTransactionNominal() {
    // Test that CancelTransaction command cancels an active transaction
    //
    // Event coverage: TransactionCanceled

    const char* srcFile = "test/ut/output/cancel_test.bin";
    const char* destFile = "/dest/cancel.bin";
    U8 channelId = 0;
    EntityId destEid = TEST_GROUND_EID;

    // Create source file for transaction
    Os::File file;
    file.open(srcFile, Os::File::OPEN_CREATE, Os::File::OVERWRITE);
    U8 testData[100];
    for (U8 i = 0; i < 100; i++) {
        testData[i] = i;
    }
    FwSizeType sizeToWrite = 100;
    file.write(testData, sizeToWrite);
    file.close();

    this->clearHistory();

    // Start a file transfer to create an active transaction
    Fw::String srcFileStr(srcFile);
    Fw::String destFileStr(destFile);
    this->sendCmd_SendFile(0, 0, channelId, destEid, Cfdp::Class::CLASS_2, Cfdp::Keep::DELETE, 0, srcFileStr,
                           destFileStr);
    this->component.doDispatch();

    // Run cycles to start transaction
    for (U32 i = 0; i < 3; i++) {
        this->invoke_to_run1Hz(0, 0);
        this->component.doDispatch();
    }

    // Get transaction information
    Cfdp::EntityId localEid = this->component.getLocalEidParam();
    Cfdp::TransactionSeq transactionSeq = 1;

    // Clear events before cancel command
    this->clearHistory();

    // Cancel the active transaction
    this->sendCmd_CancelTransaction(0,  // Instance
                                    0,  // cmdSeq
                                    channelId, transactionSeq, localEid);

    this->component.doDispatch();

    // Command should succeed
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_CANCELTRANSACTION, 0, Fw::CmdResponse::OK);

    // TransactionCanceled event emitted
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TransactionCanceled_SIZE(1);

    // Clean up test file
    Os::FileSystem::removeFile(srcFile);
}

void CfdpManagerTester::testCancelTransactionInvalidChannel() {
    // Test that CancelTransaction command with invalid channel returns validation error
    //
    // Event coverage: InvalidChannel

    U8 invalidChannelId = Cfdp::NumChannels;
    Cfdp::TransactionSeq transactionSeq = 1;
    Cfdp::EntityId entityId = 100;

    // Clear events
    this->clearHistory();

    // Send command with invalid channel ID
    this->sendCmd_CancelTransaction(0,  // Instance
                                    0,  // cmdSeq
                                    invalidChannelId, transactionSeq, entityId);

    this->component.doDispatch();

    // Verify VALIDATION_ERROR response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_CANCELTRANSACTION, 0, Fw::CmdResponse::VALIDATION_ERROR);

    // Verify InvalidChannel event was emitted
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_InvalidChannel_SIZE(1);
    ASSERT_EVENTS_InvalidChannel(0, invalidChannelId, Cfdp::NumChannels);
}

// ----------------------------------------------------------------------
// AbandonTransaction Command Tests
// ----------------------------------------------------------------------

void CfdpManagerTester::testAbandonTransactionNominal() {
    // Test that AbandonTransaction command abandons an active transaction
    //
    // Event coverage: TransactionAbandoned

    const char* srcFile = "test/ut/output/abandon_test.bin";
    const char* destFile = "/dest/abandon.bin";
    U8 channelId = 0;
    EntityId destEid = TEST_GROUND_EID;

    // Create source file for transaction
    Os::File file;
    file.open(srcFile, Os::File::OPEN_CREATE, Os::File::OVERWRITE);
    U8 testData[100];
    for (U8 i = 0; i < 100; i++) {
        testData[i] = i;
    }
    FwSizeType sizeToWrite = 100;
    file.write(testData, sizeToWrite);
    file.close();

    this->clearHistory();

    // Start a file transfer to create an active transaction
    Fw::String srcFileStr(srcFile);
    Fw::String destFileStr(destFile);
    this->sendCmd_SendFile(0, 0, channelId, destEid, Cfdp::Class::CLASS_2, Cfdp::Keep::DELETE, 0, srcFileStr,
                           destFileStr);
    this->component.doDispatch();

    // Run cycles to start transaction
    for (U32 i = 0; i < 3; i++) {
        this->invoke_to_run1Hz(0, 0);
        this->component.doDispatch();
    }

    // Get transaction information
    Cfdp::EntityId localEid = this->component.getLocalEidParam();
    Cfdp::TransactionSeq transactionSeq = 1;

    // Clear events before abandon command
    this->clearHistory();

    // Abandon the active transaction
    this->sendCmd_AbandonTransaction(0,  // Instance
                                     0,  // cmdSeq
                                     channelId, transactionSeq, localEid);

    this->component.doDispatch();

    // Command should succeed
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_ABANDONTRANSACTION, 0, Fw::CmdResponse::OK);

    // TransactionAbandoned event emitted
    // Total event count intentionally not pinned: abandoning an active transaction
    // cascades additional state-dependent transaction lifecycle events.
    ASSERT_EVENTS_TransactionAbandoned_SIZE(1);

    // Clean up test file
    Os::FileSystem::removeFile(srcFile);
}

void CfdpManagerTester::abandonFinishedTransaction(U8 channelId, TransactionSeq transactionSeq) {
    // A finished transaction stays findable in HOLD until it is recycled. Abandoning it must be
    // rejected without finishing it a second time.
    Transaction* txn = findTransaction(channelId, transactionSeq);
    ASSERT_NE(nullptr, txn);
    ASSERT_EQ(TxnState::TXN_STATE_HOLD, txn->m_state) << "Transaction should already be finished";
    const U32 numCmdTx = this->component.m_engine->m_channels[channelId]->getNumCmdTx();
    const U16 numPbTs = (txn->m_pb != nullptr) ? txn->m_pb->num_ts : 0;

    this->clearHistory();
    this->sendCmd_AbandonTransaction(0, 0, channelId, transactionSeq, this->component.getLocalEidParam());
    this->component.doDispatch();

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_ABANDONTRANSACTION, 0, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_TransactionNotFound_SIZE(1);
    ASSERT_EVENTS_TransactionAbandoned_SIZE(0);
    ASSERT_EVENTS_TxFileTransferCompleted_SIZE(0);
    ASSERT_EVENTS_TxFileTransferFailed_SIZE(0);
    EXPECT_EQ(numCmdTx, this->component.m_engine->m_channels[channelId]->getNumCmdTx());
    if (txn->m_pb != nullptr) {
        EXPECT_EQ(numPbTs, txn->m_pb->num_ts);
    }

    // Finishing it again directly is also a no-op.
    this->component.m_engine->finishTransaction(txn, true);
    ASSERT_EVENTS_TxFileTransferCompleted_SIZE(0);
    ASSERT_EVENTS_TxFileTransferFailed_SIZE(0);
    EXPECT_EQ(numCmdTx, this->component.m_engine->m_channels[channelId]->getNumCmdTx());

    // The transaction is still recycled normally.
    waitForTransactionRecycle(channelId, transactionSeq);
}

void CfdpManagerTester::testAbandonTransactionTwice() {
    // Regression test: a second AbandonTransaction for the same transaction used to finish it
    // again and fail the commanded-TX counter assert in Channel::decrementCmdTxCounter.
    const char* srcFile = "test/ut/output/abandon_twice.bin";
    const U8 channelId = TEST_CHANNEL_ID_0;

    FwSizeType fileSize;
    createAndVerifyTestFile(srcFile, 100, fileSize);
    TransactionSetup setup;
    setupTxTransaction(srcFile, "/dest/abandon_twice.bin", channelId, TEST_GROUND_EID, Cfdp::Class::CLASS_2,
                       TEST_PRIORITY, TxnState::TXN_STATE_S2, setup);
    this->invoke_to_run1Hz(0, 0);
    this->component.doDispatch();

    this->clearHistory();
    this->sendCmd_AbandonTransaction(0, 0, channelId, setup.expectedSeqNum, this->component.getLocalEidParam());
    this->component.doDispatch();
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_ABANDONTRANSACTION, 0, Fw::CmdResponse::OK);
    EXPECT_EQ(0U, this->component.m_engine->m_channels[channelId]->getNumCmdTx());

    abandonFinishedTransaction(channelId, setup.expectedSeqNum);

    cleanupTestFile(srcFile);
}

void CfdpManagerTester::testAbandonTransactionAfterCompletion() {
    // Regression test: abandoning a commanded downlink that already completed normally used to
    // finish it a second time and fail the commanded-TX counter assert.
    const char* srcFile = "test/ut/output/abandon_done.bin";
    const U8 channelId = TEST_CHANNEL_ID_0;

    FwSizeType fileSize;
    createAndVerifyTestFile(srcFile, 100, fileSize);
    TransactionSetup setup;
    setupTxTransaction(srcFile, "/dest/abandon_done.bin", channelId, TEST_GROUND_EID, Cfdp::Class::CLASS_1,
                       TEST_PRIORITY, TxnState::TXN_STATE_S1, setup);

    // A one-PDU Class 1 downlink completes within a few cycles.
    for (U32 i = 0; (i < 5) && (setup.txn->m_state != TxnState::TXN_STATE_HOLD); ++i) {
        this->invoke_to_run1Hz(0, 0);
        this->component.doDispatch();
    }
    EXPECT_EQ(0U, this->component.m_engine->m_channels[channelId]->getNumCmdTx());

    abandonFinishedTransaction(channelId, setup.expectedSeqNum);

    cleanupTestFile(srcFile);
}

void CfdpManagerTester::testAbandonPlaybackTransactionAfterCompletion() {
    // Regression test: abandoning a completed playback child used to finish it a second time
    // and fail the playback transaction-count assert in Engine::finishTransaction.
    const char* srcDir = "test/ut/output/abandon_pb_src";
    const char* dstDir = "test/ut/output/abandon_pb_dst";
    const U8 channelId = TEST_CHANNEL_ID_0;

    Os::FileSystem::Status dirStatus = Os::FileSystem::createDirectory(srcDir);
    ASSERT_TRUE(dirStatus == Os::FileSystem::OP_OK || dirStatus == Os::FileSystem::ALREADY_EXISTS);
    Fw::String testFilePath(srcDir);
    testFilePath += "/test.bin";
    FwSizeType fileSize;
    createAndVerifyTestFile(testFilePath.toChar(), 100, fileSize);

    const U32 initialSeqNum = this->component.m_engine->m_seqNum;
    this->sendCmd_PlaybackDirectory(0, 0, channelId, TEST_GROUND_EID, Cfdp::Class::CLASS_1, Cfdp::Keep::KEEP,
                                    TEST_PRIORITY, Fw::CmdStringArg(srcDir), Fw::CmdStringArg(dstDir));
    this->component.doDispatch();
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_PLAYBACKDIRECTORY, 0, Fw::CmdResponse::OK);

    // The playback starts one child transaction, which completes within a few cycles.
    Transaction* txn = nullptr;
    for (U32 i = 0; i < 5; ++i) {
        this->invoke_to_run1Hz(0, 0);
        this->component.doDispatch();
        txn = findTransaction(channelId, initialSeqNum + 1);
        if ((txn != nullptr) && (txn->m_state == TxnState::TXN_STATE_HOLD)) {
            break;
        }
    }
    ASSERT_NE(nullptr, txn) << "Playback child transaction should exist";
    ASSERT_NE(nullptr, txn->m_pb) << "Child should belong to the playback";
    EXPECT_FALSE(txn->m_flags.tx.cmd_tx);

    abandonFinishedTransaction(channelId, initialSeqNum + 1);

    cleanupTestFile(testFilePath.toChar());
    Os::FileSystem::removeDirectory(srcDir);
}

void CfdpManagerTester::testAbandonTransactionInvalidChannel() {
    // Test that AbandonTransaction command with invalid channel returns validation error
    //
    // Event coverage: InvalidChannel

    U8 invalidChannelId = Cfdp::NumChannels;
    Cfdp::TransactionSeq transactionSeq = 1;
    Cfdp::EntityId entityId = 100;

    // Clear events
    this->clearHistory();

    // Send command with invalid channel ID
    this->sendCmd_AbandonTransaction(0,  // Instance
                                     0,  // cmdSeq
                                     invalidChannelId, transactionSeq, entityId);

    this->component.doDispatch();

    // Verify VALIDATION_ERROR response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_ABANDONTRANSACTION, 0, Fw::CmdResponse::VALIDATION_ERROR);

    // Verify InvalidChannel event was emitted
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_InvalidChannel_SIZE(1);
    ASSERT_EVENTS_InvalidChannel(0, invalidChannelId, Cfdp::NumChannels);
}

// ----------------------------------------------------------------------
// ResetCounters Command Tests
// ----------------------------------------------------------------------

void CfdpManagerTester::testResetCountersSingleChannel() {
    // Test that ResetCounters command resets counters for a specific channel
    //
    // Event coverage: ResetCounters

    U8 channelId = 0;

    // Clear events
    this->clearHistory();

    // Send ResetCounters command for specific channel
    this->sendCmd_ResetCounters(0,  // Instance
                                0,  // cmdSeq
                                channelId);

    this->component.doDispatch();

    // Command accepted
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_RESETCOUNTERS, 0, Fw::CmdResponse::OK);

    // ResetCounters event emitted
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_ResetCounters_SIZE(1);
    ASSERT_EVENTS_ResetCounters(0, channelId);
}

void CfdpManagerTester::testResetCountersAllChannels() {
    // Test that ResetCounters command resets counters for all channels
    //
    // Event coverage: ResetCounters

    U8 allChannelsId = 0xFF;  // Special value for "all channels"

    // Clear events
    this->clearHistory();

    // Send ResetCounters command for all channels
    this->sendCmd_ResetCounters(0,  // Instance
                                0,  // cmdSeq
                                allChannelsId);

    this->component.doDispatch();

    // Command accepted
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_RESETCOUNTERS, 0, Fw::CmdResponse::OK);

    // ResetCounters event emitted with 0xFF
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_ResetCounters_SIZE(1);
    ASSERT_EVENTS_ResetCounters(0, allChannelsId);
}

// ----------------------------------------------------------------------
// Port Tests
// ----------------------------------------------------------------------

void CfdpManagerTester::testDataReturnInChannel0() {
    // Test that dataReturnIn port can be invoked on channel 0
    // Note: This is a basic test that the port is wired correctly.

    this->clearHistory();

    // Create a buffer to return
    U8 testData[100] = {0};
    Fw::Buffer testBuffer(testData, sizeof(testData));

    // Invoke dataReturnIn port on channel 0
    this->invoke_to_dataReturnIn(0, testBuffer);
    this->component.doDispatch();

    // dataReturnIn_handler unconditionally forwards the buffer to
    // bufferDeallocate exactly once, on the matching channel port.
    ASSERT_from_bufferDeallocate_SIZE(1);
    ASSERT_from_bufferDeallocate(0, testBuffer);
    ASSERT_EVENTS_SIZE(0);
}

void CfdpManagerTester::testDataReturnInChannel1() {
    // Test that dataReturnIn port can be invoked on channel 1
    // This verifies multi-channel port array indexing works correctly

    this->clearHistory();

    // Create a buffer to return
    U8 testData[100] = {0};
    Fw::Buffer testBuffer(testData, sizeof(testData));

    // Invoke dataReturnIn port on channel 1
    this->invoke_to_dataReturnIn(1, testBuffer);
    this->component.doDispatch();

    // dataReturnIn_handler unconditionally forwards the buffer to
    // bufferDeallocate exactly once, on the matching channel port.
    ASSERT_from_bufferDeallocate_SIZE(1);
    ASSERT_from_bufferDeallocate(0, testBuffer);
    ASSERT_EVENTS_SIZE(0);
}

// ----------------------------------------------------------------------
// Coverage Tests
// ----------------------------------------------------------------------

void CfdpManagerTester::testDataInBufferTooSmall() {
    // dataIn_handler early-return: buffer smaller than the 2-byte packet descriptor.
    // The buffer is returned via dataInReturn and the engine is never invoked.

    this->clearHistory();

    U8 tinyData[1] = {0x00};
    Fw::Buffer tinyBuffer(tinyData, sizeof(tinyData));

    this->invoke_to_dataIn(0, tinyBuffer);
    this->component.doDispatch();

    // Buffer returned to the sender, no PDU processed, no events emitted
    ASSERT_from_dataInReturn_SIZE(1);
    ASSERT_EVENTS_SIZE(0);
}

void CfdpManagerTester::testDataInWrongDescriptor() {
    // dataIn_handler early-return: valid-size buffer whose leading descriptor is
    // not FW_PACKET_FILE. The buffer is returned and the engine is never invoked.

    this->clearHistory();

    // First two bytes are a packet descriptor != FW_PACKET_FILE
    const FwPacketDescriptorType wrongDescriptor =
        static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_COMMAND);
    U8 data[8];
    data[0] = static_cast<U8>((wrongDescriptor >> 8) & 0xFF);
    data[1] = static_cast<U8>(wrongDescriptor & 0xFF);
    memset(&data[2], 0, sizeof(data) - 2);
    Fw::Buffer buffer(data, sizeof(data));

    this->invoke_to_dataIn(0, buffer);
    this->component.doDispatch();

    ASSERT_from_dataInReturn_SIZE(1);
    ASSERT_EVENTS_SIZE(0);
}

void CfdpManagerTester::testDataInDescriptorOnly() {
    // dataIn_handler early-return: buffer holding exactly the 2-byte FW_PACKET_FILE
    // descriptor and no PDU bytes. Before the fix this reached Engine::receivePdu with a
    // zero-length buffer and tripped the LinearBufferBase constructor assertion.

    this->clearHistory();

    const FwPacketDescriptorType descriptor = static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_FILE);
    U8 data[sizeof(FwPacketDescriptorType)];
    data[0] = static_cast<U8>((descriptor >> 8) & 0xFF);
    data[1] = static_cast<U8>(descriptor & 0xFF);
    Fw::Buffer buffer(data, sizeof(data));

    this->invoke_to_dataIn(0, buffer);
    this->component.doDispatch();

    // Buffer returned to the sender, engine never invoked, no events emitted
    ASSERT_from_dataInReturn_SIZE(1);
    ASSERT_EVENTS_SIZE(0);
}

void CfdpManagerTester::testDataInDescriptorPlusOneByte() {
    // Control: descriptor plus a single PDU byte reaches the engine, which rejects the
    // truncated header with an event rather than an assertion.

    this->clearHistory();

    const FwPacketDescriptorType descriptor = static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_FILE);
    U8 data[sizeof(FwPacketDescriptorType) + 1];
    data[0] = static_cast<U8>((descriptor >> 8) & 0xFF);
    data[1] = static_cast<U8>(descriptor & 0xFF);
    data[2] = 0x00;
    Fw::Buffer buffer(data, sizeof(data));

    this->invoke_to_dataIn(0, buffer);
    this->component.doDispatch();

    ASSERT_from_dataInReturn_SIZE(1);
    ASSERT_EVENTS_FailPduHeaderDeserialization_SIZE(1);
}

void CfdpManagerTester::testGetPduBufferMaxOutgoing() {
    // getPduBuffer: when the channel's outgoing PDU counter has reached the
    // per-cycle maximum, no buffer is allocated and SEND_PDU_NO_BUF_AVAIL_ERROR
    // is returned.

    this->clearHistory();

    Channel* chan = this->component.m_engine->m_channels[0];
    ASSERT_NE(nullptr, chan);

    // Drive the outgoing counter up to the configured per-cycle maximum
    U32 maxPdus = this->component.getMaxOutgoingPdusPerCycleParam(0);
    while (chan->getOutgoingCounter() < maxPdus) {
        chan->incrementOutgoingCounter();
    }

    this->clearHistory();

    Fw::Buffer buffer;
    Status::T status = this->component.getPduBuffer(buffer, *chan, 64);

    EXPECT_EQ(Status::SEND_PDU_NO_BUF_AVAIL_ERROR, status);
    EXPECT_EQ(0U, buffer.getSize());
    // No allocation should have been attempted
    ASSERT_from_bufferAllocate_SIZE(0);
}

void CfdpManagerTester::testCancelTransactionNotFound() {
    // CancelTransaction on a nonexistent transaction returns EXECUTION_ERROR and
    // emits TransactionNotFound.

    U8 channelId = 0;
    Cfdp::TransactionSeq transactionSeq = 999;  // Nonexistent transaction
    Cfdp::EntityId entityId = 100;

    this->clearHistory();

    this->sendCmd_CancelTransaction(0,  // Instance
                                    0,  // cmdSeq
                                    channelId, transactionSeq, entityId);
    this->component.doDispatch();

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_CANCELTRANSACTION, 0, Fw::CmdResponse::EXECUTION_ERROR);

    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TransactionNotFound_SIZE(1);
    ASSERT_EVENTS_TransactionNotFound(0, transactionSeq, entityId);
}

void CfdpManagerTester::testAbandonTransactionNotFound() {
    // AbandonTransaction on a nonexistent transaction returns EXECUTION_ERROR and
    // emits TransactionNotFound.

    U8 channelId = 0;
    Cfdp::TransactionSeq transactionSeq = 999;  // Nonexistent transaction
    Cfdp::EntityId entityId = 100;

    this->clearHistory();

    this->sendCmd_AbandonTransaction(0,  // Instance
                                     0,  // cmdSeq
                                     channelId, transactionSeq, entityId);
    this->component.doDispatch();

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_ABANDONTRANSACTION, 0, Fw::CmdResponse::EXECUTION_ERROR);

    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TransactionNotFound_SIZE(1);
    ASSERT_EVENTS_TransactionNotFound(0, transactionSeq, entityId);
}

void CfdpManagerTester::testResetCountersInvalidChannel() {
    // ResetCounters with a channel that is neither 0xFF (all) nor in range returns
    // VALIDATION_ERROR and emits InvalidChannel (early return, no telemetry write).

    U8 invalidChannelId = Cfdp::NumChannels;  // First out-of-range channel

    this->clearHistory();

    this->sendCmd_ResetCounters(0,  // Instance
                                0,  // cmdSeq
                                invalidChannelId);
    this->component.doDispatch();

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_RESETCOUNTERS, 0, Fw::CmdResponse::VALIDATION_ERROR);

    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_InvalidChannel_SIZE(1);
    ASSERT_EVENTS_InvalidChannel(0, invalidChannelId, Cfdp::NumChannels - 1);
}

void CfdpManagerTester::testIncrementRecvDropped() {
    // Telemetry helper coverage: incrementRecvDropped bumps the per-channel counter.
    Cfdp::ChannelTelemetry& tlm = this->component.getChannelTelemetryRef(0);
    U32 before = tlm.get_recvDropped();

    this->component.incrementRecvDropped(0);

    EXPECT_EQ(before + 1, this->component.getChannelTelemetryRef(0).get_recvDropped());
}

void CfdpManagerTester::testIncrementSentEofCanceled() {
    // Telemetry helper coverage: incrementSentEofCanceled bumps the per-channel counter.
    Cfdp::ChannelTelemetry& tlm = this->component.getChannelTelemetryRef(0);
    U32 before = tlm.get_sentEofCanceled();

    this->component.incrementSentEofCanceled(0);

    EXPECT_EQ(before + 1, this->component.getChannelTelemetryRef(0).get_sentEofCanceled());
}

void CfdpManagerTester::testGetTxnStatusStates() {
    // GetTxnStatus maps transaction state to ACK transaction status.
    Transaction* txn = this->setupTestTransaction(TxnState::TXN_STATE_S2, 0, "src.bin", "dst.bin", 100, 1, 100);
    ASSERT_NE(nullptr, txn);

    // Active states
    const TxnState activeStates[] = {TxnState::TXN_STATE_S1, TxnState::TXN_STATE_R1, TxnState::TXN_STATE_S2,
                                     TxnState::TXN_STATE_R2};
    for (const auto& state : activeStates) {
        txn->m_state = state;
        EXPECT_EQ(AckTxnStatus::ACK_TXN_STATUS_ACTIVE, GetTxnStatus(txn))
            << "Expected ACTIVE for state " << static_cast<int>(state);
    }

    // Terminated states
    txn->m_state = TxnState::TXN_STATE_DROP;
    EXPECT_EQ(AckTxnStatus::ACK_TXN_STATUS_TERMINATED, GetTxnStatus(txn));
    txn->m_state = TxnState::TXN_STATE_HOLD;
    EXPECT_EQ(AckTxnStatus::ACK_TXN_STATUS_TERMINATED, GetTxnStatus(txn));

    // Any other state is INVALID (default arm)
    txn->m_state = TxnState::TXN_STATE_INIT;
    EXPECT_EQ(AckTxnStatus::ACK_TXN_STATUS_INVALID, GetTxnStatus(txn));
}

void CfdpManagerTester::testFindBySequenceNumberCallback() {
    // Transaction::findBySequenceNumberCallback matches on (src_eid, seq_num).
    Transaction* txn = this->setupTestTransaction(TxnState::TXN_STATE_S2, 0, "src.bin", "dst.bin", 100, 42, 100);
    ASSERT_NE(nullptr, txn);
    txn->m_history->src_eid = 5;
    txn->m_history->seq_num = 42;

    // Matching search terminates traversal (EXIT) and sets the output pointer
    CfdpTraverseTransSeqArg matchArg;
    matchArg.transaction_sequence_number = 42;
    matchArg.src_eid = 5;
    matchArg.txn = nullptr;
    EXPECT_EQ(CLIST_TRAVERSE_EXIT, Transaction::findBySequenceNumberCallback(&txn->m_cl_node, &matchArg));
    EXPECT_EQ(txn, matchArg.txn);

    // Non-matching search continues traversal and leaves the output pointer unchanged
    CfdpTraverseTransSeqArg missArg;
    missArg.transaction_sequence_number = 7;
    missArg.src_eid = 5;
    missArg.txn = nullptr;
    EXPECT_EQ(CLIST_TRAVERSE_CONTINUE, Transaction::findBySequenceNumberCallback(&txn->m_cl_node, &missArg));
    EXPECT_EQ(nullptr, missArg.txn);
}

void CfdpManagerTester::testPrioritySearchCallback() {
    // Transaction::prioritySearchCallback finds the first transaction whose priority
    // is <= the sought priority.
    Transaction* txn = this->setupTestTransaction(TxnState::TXN_STATE_S2, 0, "src.bin", "dst.bin", 100, 1, 100);
    ASSERT_NE(nullptr, txn);
    txn->m_priority = 3;

    // txn priority (3) <= sought (5): found -> EXIT
    CfdpTraversePriorityArg hitArg;
    hitArg.txn = nullptr;
    hitArg.priority = 5;
    EXPECT_EQ(CLIST_TRAVERSE_EXIT, Transaction::prioritySearchCallback(&txn->m_cl_node, &hitArg));
    EXPECT_EQ(txn, hitArg.txn);

    // txn priority (3) > sought (1): not found -> CONTINUE
    CfdpTraversePriorityArg missArg;
    missArg.txn = nullptr;
    missArg.priority = 1;
    EXPECT_EQ(CLIST_TRAVERSE_CONTINUE, Transaction::prioritySearchCallback(&txn->m_cl_node, &missArg));
    EXPECT_EQ(nullptr, missArg.txn);
}

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc
