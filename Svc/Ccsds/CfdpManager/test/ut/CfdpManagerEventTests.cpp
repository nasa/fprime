// ======================================================================
// \title  CfdpManagerEventTests.cpp
// \author Auto-generated
// \brief  cpp file for CfdpManager component event coverage tests
//
// ======================================================================

// If this is compiled for unix, include unistd to check user id
#if defined(__linux__) || defined(__unix__) || defined(__APPLE__)
#include <unistd.h>
#endif

#include <cstring>

#include "CfdpManagerTester.hpp"
#include "Fw/Com/ComPacket.hpp"
#include "Fw/Types/SerialBuffer.hpp"
#include "Fw/Types/StringUtils.hpp"
#include "Os/File.hpp"
#include "Os/FilePathUtils.hpp"
#include "Os/FileSystem.hpp"

namespace Svc {
namespace Ccsds {
namespace Cfdp {

namespace {

// Test helper: PDU that reports incorrect buffer size to trigger serialization failure
class OversizedTestPdu : public Cfdp::PduBase {
  private:
    U32 m_reportedSize;  // What getBufferSize() returns
    U32 m_actualSize;    // What serializeTo() actually tries to write

  public:
    OversizedTestPdu(U32 reportedSize, U32 actualSize) : m_reportedSize(reportedSize), m_actualSize(actualSize) {
        // Initialize with dummy header - we just need a valid PDU type
        this->m_header.initialize(Cfdp::PduTypeEnum::ACKNOWLEDGMENT, Cfdp::PduDirection::DIRECTION_TOWARD_SENDER,
                                  Cfdp::Class::CLASS_2,
                                  1,  // sourceEid
                                  1,  // transactionSeq
                                  1   // destEid
        );
    }

    U32 getBufferSize() const override {
        return m_reportedSize;  // Lie about size
    }

    Fw::SerializeStatus serializeTo(Fw::SerialBufferBase& buffer,
                                    Fw::Endianness mode = Fw::Endianness::BIG) const override {
        // First serialize the header (this should succeed)
        Fw::SerializeStatus status = this->m_header.toSerialBuffer(buffer);
        if (status != Fw::FW_SERIALIZE_OK) {
            return status;
        }

        // Now try to write more data than the buffer has space for
        // This will fail with FW_SERIALIZE_NO_ROOM_LEFT
        for (U32 i = this->m_header.getBufferSize(); i < m_actualSize; i++) {
            U8 dummyByte = static_cast<U8>(i);
            status = buffer.serializeFrom(dummyByte);
            if (status != Fw::FW_SERIALIZE_OK) {
                return status;  // Expected failure
            }
        }

        return Fw::FW_SERIALIZE_OK;
    }

    Fw::SerializeStatus deserializeFrom(Fw::SerialBufferBase& buffer,
                                        Fw::Endianness mode = Fw::Endianness::BIG) override {
        // Not used in this test
        return Fw::FW_SERIALIZE_FORMAT_ERROR;
    }
};

// Test engine that forces the metadata-send failure branch. sSubstateSendMetadata()
// emits TxSendMetadataFailed only when sendMd() returns ERROR, which is unreachable for
// a well-formed MetadataPdu. Overriding sendMd() to return ERROR is
// the minimal seam to cover that guard; setTxnStatus()/finishTransaction() (called on
// the failure tail) fall through to the real Engine implementations.
class SendMdFailEngine : public Engine {
  public:
    explicit SendMdFailEngine(CfdpManager* mgr) : Engine(mgr) {}
    Status::T sendMd(Transaction*) override { return Cfdp::Status::ERROR; }
};

}  // anonymous namespace

// ----------------------------------------------------------------------
// Event Coverage Tests
// ----------------------------------------------------------------------
// These tests focus on triggering and verifying events not covered by
// command tests. Many events require specific failure conditions.

// ----------------------------------------------------------------------
// Transaction Activity Events
// ----------------------------------------------------------------------

void CfdpManagerTester::testTxFileQueuedEvent() {
    // TxFileQueued event emitted when file is queued for transmission

    const char* srcFile = "test/ut/output/tx_queued_test.bin";
    const char* destFile = "/dest/tx_queued.bin";

    // Create source file
    Os::File file;
    file.open(srcFile, Os::File::OPEN_CREATE, Os::File::OVERWRITE);
    U8 testData[10] = {1, 2, 3};
    FwSizeType sizeToWrite = 3;
    file.write(testData, sizeToWrite);
    file.close();

    this->clearHistory();

    // Queue file for transfer
    Fw::String srcFileStr(srcFile);
    Fw::String destFileStr(destFile);
    this->sendCmd_SendFile(0, 0, 0, TEST_GROUND_EID, Cfdp::Class::CLASS_1, Cfdp::Keep::DELETE, 0, srcFileStr,
                           destFileStr);
    this->component.doDispatch();

    // Verify exact event count and TxFileQueued event with its arguments.
    // The transaction sequence number is engine-assigned (m_seqNum is pre-incremented
    // from 0), so the first queued transaction in this fresh component gets seq 1.
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TxFileQueued_SIZE(1);
    ASSERT_EVENTS_TxFileQueued(0,        // index
                               srcFile,  // source file queued
                               1         // engine-assigned transaction sequence number
    );

    // Clean up test file
    Os::FileSystem::removeFile(srcFile);
}

void CfdpManagerTester::testTxFileTransferStartedEvent() {
    // TxFileTransferStarted emitted when file transfer begins

    const char* srcFile = "test/ut/output/tx_started_test.bin";
    const char* destFile = "/dest/tx_started.bin";

    // Create source file
    Os::File file;
    file.open(srcFile, Os::File::OPEN_CREATE);
    U8 testData[10] = {1, 2, 3};
    FwSizeType sizeToWrite = 3;
    file.write(testData, sizeToWrite);
    file.close();

    this->clearHistory();

    // Initiate transfer
    Fw::String srcFileStr(srcFile);
    Fw::String destFileStr(destFile);
    this->sendCmd_SendFile(0, 0, 0, TEST_GROUND_EID, Cfdp::Class::CLASS_1, Cfdp::Keep::DELETE, 0, srcFileStr,
                           destFileStr);
    this->component.doDispatch();

    // Run cycles to start transfer
    for (U32 i = 0; i < 5; i++) {
        this->invoke_to_run1Hz(0, 0);
        this->component.doDispatch();
    }

    // Verify TxFileTransferStarted event and its arguments.
    // Note: Multiple events emitted (TxFileQueued, TxFileTransferStarted, and potentially others),
    // so only the specific _SIZE guard is used. The source EID is the local EID (TX sender),
    // the destination EID is the commanded peer, the file size is the 3 bytes written above,
    // and the sequence number is engine-assigned (first transaction -> seq 1).
    ASSERT_EVENTS_TxFileTransferStarted_SIZE(1);
    ASSERT_EVENTS_TxFileTransferStarted(0,                                   // index
                                        Cfdp::Class::CLASS_1,                // cfdpClass
                                        1,                                   // seqNum (engine-assigned)
                                        this->component.getLocalEidParam(),  // srcEid (local sender)
                                        srcFile,                             // srcFile
                                        TEST_GROUND_EID,                     // destEid (commanded peer)
                                        destFile,                            // destFile
                                        3                                    // fileSize (bytes written)
    );

    // Cleanup
    Os::FileSystem::removeFile(srcFile);
}

void CfdpManagerTester::testMetadataReceivedEvent() {
    // MetadataReceived emitted when metadata PDU arrives

    U8 channelId = 0;
    Cfdp::EntityId sourceEid = TEST_GROUND_EID;
    Cfdp::EntityId destEid = this->component.getLocalEidParam();
    Cfdp::TransactionSeq transactionSeq = 500;
    const char* srcFile = "/ground/metadata_test.bin";
    const char* dstFile = "test/ut/output/metadata_test_rx.bin";
    Cfdp::FileSize fileSize = 100;

    this->clearHistory();

    // Send Metadata PDU
    this->sendMetadataPdu(channelId, sourceEid, destEid, transactionSeq, fileSize, srcFile, dstFile,
                          Cfdp::Class::CLASS_1, 0);
    this->component.doDispatch();

    // Verify exact event count and MetadataReceived event with its arguments
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_MetadataReceived_SIZE(1);
    ASSERT_EVENTS_MetadataReceived(0,              // index
                                   srcFile,        // srcFile from metadata
                                   dstFile,        // destFile from metadata
                                   transactionSeq  // transaction sequence number
    );
}

// ----------------------------------------------------------------------
// Receive directory (rx_dir)
// ----------------------------------------------------------------------

void CfdpManagerTester::setChannel0RxDir(const char* rxDir) {
    // Channel 0 gets rxDir; every other channel gets the same sane values with rx_dir empty
    // (unrestricted), so tests can show the confinement is per channel.
    Cfdp::ChannelArrayParams channelConfig;
    for (FwSizeType chan = 0; chan < Cfdp::NumChannels; chan++) {
        Cfdp::ChannelParams& params = channelConfig[chan];
        params.set_ack_limit(2);
        params.set_nack_limit(3);
        params.set_ack_timer(5);
        params.set_inactivity_timer(30);
        params.set_dequeue_enabled(Fw::Enabled::ENABLED);
        params.set_move_dir(Fw::String(""));
        params.set_max_outgoing_pdus_per_cycle(10);
        params.set_tmp_dir(Fw::String("test/ut/output"));
        params.set_fail_dir(Fw::String("test/ut/output"));
        params.set_rx_dir(Fw::String((chan == 0) ? rxDir : ""));
    }
    this->paramSet_ChannelConfig(channelConfig, Fw::ParamValid::VALID);
    this->paramSend_ChannelConfig(0, 0);
}

U32 CfdpManagerTester::latestFaultFileOpen(U8 channelId) {
    // Telemetry is emitted from the 1 Hz cycle; the last emission carries cumulative counts
    this->invoke_to_run1Hz(0, 0);
    this->component.doDispatch();
    EXPECT_GE(this->tlmHistory_ChannelTelemetry->size(), 1u);
    const U32 tlmIndex = static_cast<U32>(this->tlmHistory_ChannelTelemetry->size() - 1);
    Cfdp::ChannelTelemetryArray tlm = this->tlmHistory_ChannelTelemetry->at(tlmIndex).arg;
    return tlm[channelId].get_faultFileOpen();
}

void CfdpManagerTester::testRxDestPathRejectedEvent() {
    // A Metadata PDU whose destination resolves outside rx_dir must be rejected before any
    // file operation touches it.
    const U8 channelId = 0;
    const Cfdp::TransactionSeq transactionSeq = 7001;
    const char* rxDir = "test/ut/output/rxbox";
    const char* srcFile = "/ground/outside.bin";
    // Relative paths resolve against rx_dir, so a leading '..' resolves outside it
    const char* dstFile = "../../../outside_rx_dir.bin";
    const char* outsidePath = "test/outside_rx_dir.bin";

    (void)Os::FileSystem::createDirectory(rxDir);
    (void)Os::FileSystem::removeFile(outsidePath);
    this->setChannel0RxDir(rxDir);
    this->clearHistory();

    this->sendMetadataPdu(channelId, TEST_GROUND_EID, this->component.getLocalEidParam(), transactionSeq, 100, srcFile,
                          dstFile, Cfdp::Class::CLASS_1, 0);
    this->component.doDispatch();

    // Rejection event carries every argument (channel, source EID, sequence, path, directory);
    // no MetadataReceived, and the refused transfer is reported as failed, never as completed
    ASSERT_EVENTS_RxDestPathRejected_SIZE(1);
    ASSERT_EVENTS_RxDestPathRejected(0, channelId, TEST_GROUND_EID, transactionSeq, dstFile, rxDir,
                                     Cfdp::RxDestPathRejectReason::OUTSIDE_RX_DIR);
    ASSERT_EVENTS_MetadataReceived_SIZE(0);
    ASSERT_EVENTS_RxFileCreateFailed_SIZE(0);
    ASSERT_EVENTS_RxFileTransferCompleted_SIZE(0);
    ASSERT_EVENTS_RxFileTransferFailed_SIZE(1);
    EXPECT_EQ(static_cast<U8>(TxnStatus::TXN_STATUS_FILESTORE_REJECTION),
              this->eventHistory_RxFileTransferFailed->at(0).conditionCode)
        << "the failure must be reported to the ground as a filestore rejection";

    // The transaction never entered R1/R2: it was finished straight from INIT into HOLD (the
    // inactivity timer recycles it) with no file ever opened; nothing exists outside rx_dir.
    // Nothing from the rejected PDU was committed: no destination, no source name, no file size.
    Transaction* txn = this->findTransaction(channelId, transactionSeq);
    ASSERT_NE(nullptr, txn);
    EXPECT_EQ(TxnState::TXN_STATE_HOLD, txn->m_state);
    EXPECT_EQ(TxnStatus::TXN_STATUS_FILESTORE_REJECTION, txn->m_history->txn_stat);
    EXPECT_FALSE(txn->m_flags.rx.md_recv);
    EXPECT_FALSE(txn->m_fd.isOpen());
    EXPECT_STREQ("", txn->m_history->fnames.dst_filename.toChar()) << "rejected path must not be retained";
    EXPECT_STREQ("", txn->m_history->fnames.src_filename.toChar()) << "rejected PDU must not be committed";
    EXPECT_EQ(0u, txn->m_fsize) << "rejected PDU must not be committed";
    ASSERT_FALSE(Os::FileSystem::exists(outsidePath)) << "file must not be created outside rx_dir";

    // The rejection is visible in telemetry as a file-open fault
    EXPECT_EQ(1u, this->latestFaultFileOpen(channelId));

    // An absolute path outside rx_dir is rejected too
    this->clearEvents();
    this->sendMetadataPdu(channelId, TEST_GROUND_EID, this->component.getLocalEidParam(), transactionSeq + 1, 100,
                          srcFile, "/other/dir/outside.bin", Cfdp::Class::CLASS_2, 1);
    this->component.doDispatch();
    ASSERT_EVENTS_RxDestPathRejected_SIZE(1);
    ASSERT_STREQ("/other/dir/outside.bin", this->eventHistory_RxDestPathRejected->at(0).filename.toChar());
    EXPECT_EQ(Cfdp::RxDestPathRejectReason::OUTSIDE_RX_DIR, this->eventHistory_RxDestPathRejected->at(0).reason.e);
    txn = this->findTransaction(channelId, transactionSeq + 1);
    ASSERT_NE(nullptr, txn);
    EXPECT_EQ(TxnState::TXN_STATE_HOLD, txn->m_state);
    EXPECT_FALSE(txn->m_fd.isOpen());
    EXPECT_STREQ("", txn->m_history->fnames.dst_filename.toChar());

    // A destination at the PDU length limit cannot even be resolved against rx_dir (the joined
    // path exceeds the resolver's buffer): rejected as PATH_UNRESOLVABLE, same counter
    char longDst[Cfdp::MaxFilePathSize + 1];
    (void)memset(longDst, 'a', sizeof(longDst) - 1);
    longDst[sizeof(longDst) - 1] = '\0';
    this->clearEvents();
    this->sendMetadataPdu(channelId, TEST_GROUND_EID, this->component.getLocalEidParam(), transactionSeq + 2, 100,
                          srcFile, longDst, Cfdp::Class::CLASS_1, 0);
    this->component.doDispatch();
    ASSERT_EVENTS_RxDestPathRejected_SIZE(1);
    EXPECT_EQ(Cfdp::RxDestPathRejectReason::PATH_UNRESOLVABLE, this->eventHistory_RxDestPathRejected->at(0).reason.e);
    ASSERT_EVENTS_MetadataReceived_SIZE(0);
    txn = this->findTransaction(channelId, transactionSeq + 2);
    ASSERT_NE(nullptr, txn);
    EXPECT_FALSE(txn->m_fd.isOpen());
    EXPECT_STREQ("", txn->m_history->fnames.dst_filename.toChar());
    EXPECT_EQ(3u, this->latestFaultFileOpen(channelId));

    // A name sized so that the canonical path resolves and is contained but comes out exactly one
    // byte over MaxFilePathSize is rejected by the length bound itself: TOO_LONG
    char root[Os::FilePathUtils::MAX_PATH_LENGTH];
    ASSERT_EQ(Os::FilePathUtils::VALID, Os::FilePathUtils::resolveDirectoryFromCwd(rxDir, root, sizeof(root)));
    const FwSizeType rootLen = Fw::StringUtils::string_length(root, sizeof(root));
    if (rootLen + 1 > Cfdp::MaxFilePathSize) {
        GTEST_SKIP() << "resolved rx_dir (" << rootLen
                     << " chars) leaves no room for a TOO_LONG name under MaxFilePathSize";
    }
    const FwSizeType overLen = Cfdp::MaxFilePathSize + 1 - rootLen;
    char overDst[Cfdp::MaxFilePathSize + 1];
    (void)memset(overDst, 'b', overLen);
    overDst[overLen] = '\0';
    this->clearEvents();
    this->sendMetadataPdu(channelId, TEST_GROUND_EID, this->component.getLocalEidParam(), transactionSeq + 3, 100,
                          srcFile, overDst, Cfdp::Class::CLASS_1, 0);
    this->component.doDispatch();
    ASSERT_EVENTS_RxDestPathRejected_SIZE(1);
    EXPECT_EQ(Cfdp::RxDestPathRejectReason::TOO_LONG, this->eventHistory_RxDestPathRejected->at(0).reason.e);
    ASSERT_EVENTS_MetadataReceived_SIZE(0);
    txn = this->findTransaction(channelId, transactionSeq + 3);
    ASSERT_NE(nullptr, txn);
    EXPECT_FALSE(txn->m_fd.isOpen());
    EXPECT_STREQ("", txn->m_history->fnames.dst_filename.toChar());
    EXPECT_EQ(4u, this->latestFaultFileOpen(channelId));
}

void CfdpManagerTester::testRxDirUnresolvable() {
    // A configured rx_dir that cannot be resolved rejects every reception on the channel. A relative
    // rx_dir at the parameter's length limit is such a directory: joined with the working directory
    // it exceeds Os::FilePathUtils::MAX_PATH_LENGTH, so resolveDirectoryFromCwd fails before the
    // received path is even looked at.
    const U8 channelId = 0;
    const Cfdp::TransactionSeq transactionSeq = 7005;
    char longRxDir[Cfdp::MaxFilePathSize];
    (void)memset(longRxDir, 'r', sizeof(longRxDir) - 1);
    longRxDir[sizeof(longRxDir) - 1] = '\0';

    char root[Os::FilePathUtils::MAX_PATH_LENGTH];
    if (Os::FilePathUtils::resolveDirectoryFromCwd(longRxDir, root, sizeof(root)) == Os::FilePathUtils::VALID) {
        GTEST_SKIP() << "working directory is short enough that a " << (sizeof(longRxDir) - 1)
                     << "-char relative rx_dir still resolves";
    }

    this->setChannel0RxDir(longRxDir);
    this->clearHistory();

    this->sendMetadataPdu(channelId, TEST_GROUND_EID, this->component.getLocalEidParam(), transactionSeq, 100,
                          "/ground/unresolvable.bin", "inside.bin", Cfdp::Class::CLASS_1, 0);
    this->component.doDispatch();

    ASSERT_EVENTS_RxDestPathRejected_SIZE(1);
    ASSERT_EVENTS_RxDestPathRejected(0, channelId, TEST_GROUND_EID, transactionSeq, "inside.bin", longRxDir,
                                     Cfdp::RxDestPathRejectReason::RX_DIR_UNRESOLVABLE);
    ASSERT_EVENTS_MetadataReceived_SIZE(0);
    ASSERT_EVENTS_RxFileTransferCompleted_SIZE(0);
    ASSERT_EVENTS_RxFileTransferFailed_SIZE(1);
    EXPECT_EQ(static_cast<U8>(TxnStatus::TXN_STATUS_FILESTORE_REJECTION),
              this->eventHistory_RxFileTransferFailed->at(0).conditionCode);
    Transaction* txn = this->findTransaction(channelId, transactionSeq);
    ASSERT_NE(nullptr, txn);
    EXPECT_EQ(TxnState::TXN_STATE_HOLD, txn->m_state);
    EXPECT_EQ(TxnStatus::TXN_STATUS_FILESTORE_REJECTION, txn->m_history->txn_stat);
    EXPECT_FALSE(txn->m_fd.isOpen());
    EXPECT_STREQ("", txn->m_history->fnames.dst_filename.toChar());
    EXPECT_EQ(1u, this->latestFaultFileOpen(channelId));
}

void CfdpManagerTester::testRxDirPerChannel() {
    // rx_dir is a per-channel parameter: the same destination is refused on the confined channel
    // and accepted unchanged on a channel whose rx_dir is empty (the unrestricted default).
    const Cfdp::TransactionSeq transactionSeq = 7004;
    const char* rxDir = "test/ut/output/rxbox";
    // A relative destination would be resolved against rx_dir and land inside it, so use an
    // absolute path under the test output directory: outside rx_dir, harmless when accepted
    char cwd[Os::FilePathUtils::MAX_PATH_LENGTH];
    ASSERT_EQ(Os::FileSystem::OP_OK, Os::FileSystem::getWorkingDirectory(cwd, sizeof(cwd)));
    Fw::String dstPath;
    dstPath.format("%s/test/ut/output/unrestricted_channel.bin", cwd);
    const char* dstFile = dstPath.toChar();

    (void)Os::FileSystem::createDirectory(rxDir);
    (void)Os::FileSystem::removeFile(dstFile);
    this->setChannel0RxDir(rxDir);
    this->clearHistory();

    // Channel 0 (confined): the path is outside rx_dir, so it is rejected
    this->sendMetadataPdu(TEST_CHANNEL_ID_0, TEST_GROUND_EID, this->component.getLocalEidParam(), transactionSeq, 100,
                          "/ground/per_channel.bin", dstFile, Cfdp::Class::CLASS_1, 0);
    this->component.doDispatch();
    ASSERT_EVENTS_RxDestPathRejected_SIZE(1);
    ASSERT_EVENTS_RxDestPathRejected(0, TEST_CHANNEL_ID_0, TEST_GROUND_EID, transactionSeq, dstFile, rxDir,
                                     Cfdp::RxDestPathRejectReason::OUTSIDE_RX_DIR);
    ASSERT_EVENTS_MetadataReceived_SIZE(0);
    ASSERT_FALSE(Os::FileSystem::exists(dstFile));

    // Channel 1 (unrestricted): the same path is accepted as-is and the file is opened
    this->clearEvents();
    this->sendMetadataPdu(TEST_CHANNEL_ID_1, TEST_GROUND_EID, this->component.getLocalEidParam(), transactionSeq, 100,
                          "/ground/per_channel.bin", dstFile, Cfdp::Class::CLASS_1, 0);
    this->component.doDispatch();
    ASSERT_EVENTS_RxDestPathRejected_SIZE(0);
    ASSERT_EVENTS_MetadataReceived_SIZE(1);
    Transaction* txn = this->findTransaction(TEST_CHANNEL_ID_1, transactionSeq);
    ASSERT_NE(nullptr, txn);
    EXPECT_EQ(TxnState::TXN_STATE_R1, txn->m_state);
    EXPECT_STREQ(dstFile, txn->m_history->fnames.dst_filename.toChar()) << "unrestricted channel stores the path as-is";
    EXPECT_TRUE(txn->m_fd.isOpen());
    (void)Os::FileSystem::removeFile(dstFile);
}

void CfdpManagerTester::testRxDestPathContained() {
    // With rx_dir set, a relative destination is resolved inside rx_dir and the transfer proceeds.
    const U8 channelId = 0;
    const Cfdp::TransactionSeq transactionSeq = 7002;
    const char* rxDir = "test/ut/output/rxbox";
    const char* dstFile = "sub/../inside.bin";  // '..' that stays inside is fine

    (void)Os::FileSystem::createDirectory(rxDir);
    this->setChannel0RxDir(rxDir);
    this->clearHistory();

    this->sendMetadataPdu(channelId, TEST_GROUND_EID, this->component.getLocalEidParam(), transactionSeq, 100,
                          "/ground/inside.bin", dstFile, Cfdp::Class::CLASS_1, 0);
    this->component.doDispatch();

    ASSERT_EVENTS_RxDestPathRejected_SIZE(0);
    ASSERT_EVENTS_MetadataReceived_SIZE(1);
    Transaction* txn = this->findTransaction(channelId, transactionSeq);
    ASSERT_NE(nullptr, txn);
    EXPECT_EQ(TxnState::TXN_STATE_R1, txn->m_state);

    // Stored destination is canonical, absolute, and inside the resolved rx_dir
    char cwd[Os::FilePathUtils::MAX_PATH_LENGTH];
    ASSERT_EQ(Os::FileSystem::OP_OK, Os::FileSystem::getWorkingDirectory(cwd, sizeof(cwd)));
    Fw::String expected;
    expected.format("%s/%s/inside.bin", cwd, rxDir);
    EXPECT_STREQ(expected.toChar(), txn->m_history->fnames.dst_filename.toChar());
    EXPECT_STREQ(expected.toChar(), this->eventHistory_MetadataReceived->at(0).destFile.toChar());
    EXPECT_TRUE(txn->m_fd.isOpen()) << "file inside rx_dir should have been created";
}

void CfdpManagerTester::testRxDestPathRejectedLateMetadata() {
    // Class 2: File Data arrives first (temp file opened under tmp_dir), then Metadata with an
    // destination outside rx_dir. The temp file must not be renamed onto the rejected path.
    const U8 channelId = 0;
    const Cfdp::TransactionSeq transactionSeq = 7003;
    const char* rxDir = "test/ut/output/rxbox";
    const char* outsidePath = "test/outside_rx_dir_late.bin";
    const char* dstFile = "../../../outside_rx_dir_late.bin";

    (void)Os::FileSystem::createDirectory(rxDir);
    (void)Os::FileSystem::removeFile(outsidePath);
    this->setChannel0RxDir(rxDir);
    this->clearHistory();

    U8 data[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    this->sendFileDataPdu(channelId, TEST_GROUND_EID, this->component.getLocalEidParam(), transactionSeq, 0,
                          static_cast<U16>(sizeof(data)), data, Cfdp::Class::CLASS_2);
    this->component.doDispatch();
    Transaction* txn = this->findTransaction(channelId, transactionSeq);
    ASSERT_NE(nullptr, txn);
    ASSERT_EVENTS_RxTempFileCreated_SIZE(1);
    Fw::String tempPath = txn->m_history->fnames.dst_filename;

    this->clearEvents();
    this->sendMetadataPdu(channelId, TEST_GROUND_EID, this->component.getLocalEidParam(), transactionSeq, sizeof(data),
                          "/ground/late.bin", dstFile, Cfdp::Class::CLASS_2, 1);
    this->component.doDispatch();

    ASSERT_EVENTS_RxDestPathRejected_SIZE(1);
    EXPECT_EQ(Cfdp::RxDestPathRejectReason::OUTSIDE_RX_DIR, this->eventHistory_RxDestPathRejected->at(0).reason.e);
    ASSERT_EVENTS_RxFileRenameFailed_SIZE(0);
    ASSERT_EVENTS_RxFileTransferCompleted_SIZE(0);
    EXPECT_STREQ(tempPath.toChar(), txn->m_history->fnames.dst_filename.toChar())
        << "destination must stay the temp path: nothing from the rejected PDU is committed";
    EXPECT_EQ(TxnStatus::TXN_STATUS_FILESTORE_REJECTION, txn->m_history->txn_stat);
    ASSERT_FALSE(Os::FileSystem::exists(outsidePath)) << "file must not be created outside rx_dir";
}

// ----------------------------------------------------------------------
// Buffer Management Events
// ----------------------------------------------------------------------

void CfdpManagerTester::testBuffersExhaustedEvent() {
    // BuffersExhausted emitted when buffer allocation fails
    // Test by mocking buffer allocation failure and calling getPduBuffer

    // Setup a minimal transaction to get a valid channel reference
    (void)setupTestTransaction(TxnState::TXN_STATE_S1,  // Sender, class 1
                               TEST_CHANNEL_ID_0,       // Channel 0
                               "/test/source.txt",      // Source file
                               "/test/dest.txt",        // Dest file
                               1024,                    // File size
                               1,                       // Sequence ID
                               TEST_GROUND_EID);        // Peer entity ID

    // Get the channel directly from the engine
    Channel* chan = component.m_engine->m_channels[TEST_CHANNEL_ID_0];
    FW_ASSERT(chan != nullptr);

    // Clear event history before test
    this->clearHistory();

    // Set flag to simulate buffer allocation failure
    this->setFailBufferAllocation(true);

    // Attempt to allocate a buffer - should fail and emit BuffersExhausted event
    Fw::Buffer buffer;
    Status::T status = component.getPduBuffer(buffer, *chan, 100);

    // Verify allocation failed
    ASSERT_EQ(Status::SEND_PDU_NO_BUF_AVAIL_ERROR, status);

    // Verify BuffersExhausted event was emitted
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_BuffersExhausted_SIZE(1);

    // Reset flag for subsequent tests
    this->setFailBufferAllocation(false);
}

void CfdpManagerTester::testBuffersExhaustedThrottle() {
    // BuffersExhausted stops at its throttle while allocation keeps failing, and a successful
    // allocation clears the throttle (nasa/fprime#6501)
    // White-box, as testBuffersExhaustedEvent is: it calls getPduBuffer on the component directly
    const U32 throttle = CfdpManagerComponentBase::EVENTID_BUFFERSEXHAUSTED_THROTTLE;

    // Setup a minimal transaction to get a valid channel reference
    (void)setupTestTransaction(TxnState::TXN_STATE_S1, TEST_CHANNEL_ID_0, "/test/source.txt", "/test/dest.txt", 1024, 1,
                               TEST_GROUND_EID);
    Channel* chan = component.m_engine->m_channels[TEST_CHANNEL_ID_0];
    FW_ASSERT(chan != nullptr);

    for (U32 pass = 0; pass < 2; pass++) {
        // Failed allocations report the warning up to the throttle only
        this->clearHistory();
        this->setFailBufferAllocation(true);
        for (U32 attempt = 0; attempt < throttle + 3; attempt++) {
            Fw::Buffer buffer;
            ASSERT_EQ(Status::SEND_PDU_NO_BUF_AVAIL_ERROR, component.getPduBuffer(buffer, *chan, 100));
        }
        ASSERT_EVENTS_SIZE(throttle);
        ASSERT_EVENTS_BuffersExhausted_SIZE(throttle);

        // A successful allocation clears the throttle for the next pass
        this->clearHistory();
        this->setFailBufferAllocation(false);
        Fw::Buffer buffer;
        ASSERT_EQ(Status::SUCCESS, component.getPduBuffer(buffer, *chan, 100));
        ASSERT_EVENTS_SIZE(0);
        component.returnPduBuffer(*chan, buffer);
    }
}

// ----------------------------------------------------------------------
// PDU Deserialization Failure Events
// ----------------------------------------------------------------------

void CfdpManagerTester::testFailPduHeaderDeserializationEvent() {
    // FailPduHeaderDeserialization emitted for malformed PDU header
    // Create a buffer with packet descriptor but truncated PDU header
    // Minimum PDU header is 7 bytes (MIN_HEADERSIZE), so use fewer bytes

    const FwSizeType descriptorSize = sizeof(FwPacketDescriptorType);
    U8 truncatedData[10];  // descriptor (2) + partial header (4)
    Fw::Buffer truncatedBuffer(truncatedData, descriptorSize + 4);

    // Write packet descriptor (2 bytes)
    FwPacketDescriptorType descriptor = static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_FILE);
    truncatedData[0] = static_cast<U8>((descriptor >> 8) & 0xFF);
    truncatedData[1] = static_cast<U8>(descriptor & 0xFF);

    // Write partial PDU header (only 4 bytes - too short for MIN_HEADERSIZE of 7)
    truncatedData[2] = 0x20;  // Flags byte
    truncatedData[3] = 0x00;  // PDU length MSB
    truncatedData[4] = 0x00;  // PDU length LSB
    truncatedData[5] = 0x00;  // eidTsnLengths byte

    this->clearHistory();

    // Send truncated PDU on channel 0 - should fail header deserialization
    this->invoke_to_dataIn(0, truncatedBuffer);

    // Dispatch the message
    this->component.doDispatch();

    // Verify FailPduHeaderDeserialization event was emitted
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_FailPduHeaderDeserialization_SIZE(1);
    ASSERT_EVENTS_FailPduHeaderDeserialization(0,                                                 // index
                                               0,                                                 // channelId
                                               static_cast<I32>(Fw::FW_DESERIALIZE_BUFFER_EMPTY)  // status
    );
}

void CfdpManagerTester::testFailPduHeaderDeserializationUnsupportedVersionEvent() {
    // FailPduHeaderDeserialization emitted for a complete header announcing CFDP version 2
    const FwSizeType descriptorSize = sizeof(FwPacketDescriptorType);
    U8 pduData[2 + 7];
    Fw::Buffer pduBuffer(pduData, descriptorSize + 7);

    FwPacketDescriptorType descriptor = static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_FILE);
    pduData[0] = static_cast<U8>((descriptor >> 8) & 0xFF);
    pduData[1] = static_cast<U8>(descriptor & 0xFF);

    pduData[2] = 0x40;  // Flags byte: version 2
    pduData[3] = 0x00;  // PDU length MSB
    pduData[4] = 0x00;  // PDU length LSB
    pduData[5] = 0x00;  // eidTsnLengths byte: 1-byte EIDs and TSN
    pduData[6] = 0x01;  // source EID
    pduData[7] = 0x02;  // TSN
    pduData[8] = 0x03;  // dest EID

    this->clearHistory();

    this->invoke_to_dataIn(0, pduBuffer);
    this->component.doDispatch();

    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_FailPduHeaderDeserialization_SIZE(1);
    ASSERT_EVENTS_FailPduHeaderDeserialization(0,                                                 // index
                                               0,                                                 // channelId
                                               static_cast<I32>(Fw::FW_DESERIALIZE_FORMAT_ERROR)  // status
    );
}

void CfdpManagerTester::testFailMetadataPduDeserializationEvent() {
    // FailMetadataPduDeserialization for malformed metadata PDU
    // Strategy: Send a valid metadata PDU but with truncated body

    U8 channelId = 0;
    Cfdp::EntityId sourceEid = TEST_GROUND_EID;
    Cfdp::EntityId destEid = this->component.getLocalEidParam();
    Cfdp::TransactionSeq transactionSeq = 1500;
    const char* srcFile = "/ground/metadata_deser_test.bin";
    const char* dstFile = "test/ut/output/metadata_deser_test.bin";
    Cfdp::FileSize fileSize = 100;

    this->clearHistory();

    // Create a Metadata PDU using the helper
    Cfdp::MetadataPdu metadataPdu;
    metadataPdu.initialize(Cfdp::PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_1, sourceEid,
                           transactionSeq, destEid, fileSize, srcFile, dstFile,
                           Cfdp::ChecksumType::CHECKSUM_TYPE_MODULAR, 0);

    // Serialize to a buffer
    const FwSizeType descriptorSize = sizeof(FwPacketDescriptorType);
    U32 pduSize = metadataPdu.getBufferSize();
    U32 totalSize = static_cast<U32>(descriptorSize) + pduSize;

    U8 tempBuffer[300];
    Fw::Buffer pduBuffer(tempBuffer, totalSize);

    // Write packet descriptor
    U8* bufferData = pduBuffer.getData();
    FwPacketDescriptorType descriptor = static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_FILE);
    bufferData[0] = static_cast<U8>((descriptor >> 8) & 0xFF);
    bufferData[1] = static_cast<U8>(descriptor & 0xFF);

    // Serialize PDU
    Fw::SerialBuffer sb(bufferData + descriptorSize, pduSize);
    metadataPdu.serializeTo(sb);

    // Now TRUNCATE the buffer to cause deserialization failure
    // Remove last 30 bytes so it can't read the filenames
    FwSizeType truncatedSize = (descriptorSize + sb.getSize()) - 30;
    pduBuffer.setSize(truncatedSize);

    // Send the truncated PDU
    this->invoke_to_dataIn(channelId, pduBuffer);
    this->component.doDispatch();

    // Verify FailMetadataPduDeserialization event and its arguments. The status is the
    // deserialize error code from parsing the truncated body. No transfer started, so no
    // completion event fires and the transaction slot is released.
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_FailMetadataPduDeserialization_SIZE(1);
    ASSERT_EVENTS_RxFileTransferCompleted_SIZE(0);
    ASSERT_EQ(0u, this->component.m_engine->m_channels[channelId]->getNumRx());
    ASSERT_EVENTS_FailMetadataPduDeserialization(0,                                                  // index
                                                 channelId,                                          // channelId
                                                 static_cast<I32>(Fw::FW_DESERIALIZE_SIZE_MISMATCH)  // status
    );
}

void CfdpManagerTester::testFailFileDataPduDeserializationEvent() {
    // FailFileDataPduDeserialization emitted when FileData PDU body is malformed
    // Strategy: Send FileData PDU with valid header but truncated body

    U8 channelId = 0;
    Cfdp::EntityId sourceEid = TEST_GROUND_EID;
    Cfdp::EntityId destEid = this->component.getLocalEidParam();
    Cfdp::TransactionSeq transactionSeq = 2100;
    const char* srcFile = "/ground/filedata_deser.bin";
    const char* dstFile = "test/ut/output/filedata_deser.bin";
    Cfdp::FileSize fileSize = 100;

    this->clearHistory();

    // First establish transaction with Metadata
    this->sendMetadataPdu(channelId, sourceEid, destEid, transactionSeq, fileSize, srcFile, dstFile,
                          Cfdp::Class::CLASS_1, 0);
    this->component.doDispatch();

    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    // Create a valid FileData PDU
    Cfdp::FileDataPdu fileDataPdu;
    U8 testData[20] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    fileDataPdu.initialize(Cfdp::PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_1, sourceEid,
                           transactionSeq, destEid, 0, 10, testData);  // offset, dataSize, data

    // Serialize to buffer with descriptor
    const FwSizeType descriptorSize = sizeof(FwPacketDescriptorType);
    U32 pduSize = fileDataPdu.getBufferSize();
    U32 totalSize = static_cast<U32>(descriptorSize) + pduSize;

    U8 tempBuffer[300];
    Fw::Buffer pduBuffer(tempBuffer, totalSize);

    // Write packet descriptor
    U8* bufferData = pduBuffer.getData();
    FwPacketDescriptorType descriptor = static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_FILE);
    bufferData[0] = static_cast<U8>((descriptor >> 8) & 0xFF);
    bufferData[1] = static_cast<U8>(descriptor & 0xFF);

    // Serialize PDU
    Fw::SerialBuffer sb(bufferData + descriptorSize, pduSize);
    fileDataPdu.serializeTo(sb);

    // Truncate just the file data payload (not the entire PDU header)
    // This ensures we fail at FileData body parsing, not header parsing
    FwSizeType truncatedSize = (descriptorSize + sb.getSize()) - 5;
    pduBuffer.setSize(truncatedSize);

    // Send truncated PDU
    this->invoke_to_dataIn(channelId, pduBuffer);
    this->component.doDispatch();

    // Verify FailFileDataPduDeserialization event and its arguments.
    // Note: Other events may be emitted during error recovery (e.g., transaction state changes),
    // so only the specific _SIZE guard is used. The status is the deserialize error code from
    // parsing the truncated body.
    ASSERT_EVENTS_FailFileDataPduDeserialization_SIZE(1);
    ASSERT_EVENTS_FailFileDataPduDeserialization(0,                                                  // index
                                                 channelId,                                          // channelId
                                                 static_cast<I32>(Fw::FW_DESERIALIZE_SIZE_MISMATCH)  // status
    );
}

void CfdpManagerTester::testFailEofPduDeserializationEvent() {
    // FailEofPduDeserialization emitted when EOF PDU is malformed
    // Strategy: Establish proper RX transaction context, then send truncated EOF

    U8 channelId = 0;
    Cfdp::EntityId sourceEid = TEST_GROUND_EID;
    Cfdp::EntityId destEid = this->component.getLocalEidParam();
    Cfdp::TransactionSeq transactionSeq = 2200;
    const char* srcFile = "/ground/eof_deser.bin";
    const char* dstFile = "test/ut/output/eof_deser.bin";
    Cfdp::FileSize fileSize = 50;

    this->clearHistory();

    // Step 1: Establish RX transaction with Metadata PDU
    this->sendMetadataPdu(channelId, sourceEid, destEid, transactionSeq, fileSize, srcFile, dstFile,
                          Cfdp::Class::CLASS_1, 0);
    this->component.doDispatch();

    // Step 2: Send some FileData to advance transaction state
    U8 testData[50];
    for (U32 i = 0; i < 50; i++) {
        testData[i] = static_cast<U8>(i);
    }
    this->sendFileDataPdu(channelId, sourceEid, destEid, transactionSeq, 0, 50, testData, Cfdp::Class::CLASS_1);
    this->component.doDispatch();

    // Now transaction is expecting EOF
    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    // Step 3: Create a valid EOF PDU
    Cfdp::EofPdu eofPdu;
    eofPdu.initialize(Cfdp::PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_1, sourceEid, transactionSeq,
                      destEid, Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR,
                      0x12345678,  // checksum
                      fileSize);

    // Step 4: Serialize to buffer with descriptor
    const FwSizeType descriptorSize = sizeof(FwPacketDescriptorType);
    U32 pduSize = eofPdu.getBufferSize();
    U32 totalSize = static_cast<U32>(descriptorSize) + pduSize;

    U8 tempBuffer[300];
    Fw::Buffer pduBuffer(tempBuffer, totalSize);

    // Write packet descriptor
    U8* bufferData = pduBuffer.getData();
    FwPacketDescriptorType descriptor = static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_FILE);
    bufferData[0] = static_cast<U8>((descriptor >> 8) & 0xFF);
    bufferData[1] = static_cast<U8>(descriptor & 0xFF);

    // Serialize PDU
    Fw::SerialBuffer sb(bufferData + descriptorSize, pduSize);
    eofPdu.serializeTo(sb);

    // Step 5: Truncate EOF body (not header)
    // Remove just enough to cause EOF body parsing failure
    FwSizeType truncatedSize = (descriptorSize + sb.getSize()) - 4;
    pduBuffer.setSize(truncatedSize);

    // Step 6: Send truncated EOF PDU
    this->invoke_to_dataIn(channelId, pduBuffer);
    this->component.doDispatch();

    // Run cycles to process
    for (U32 i = 0; i < 3; i++) {
        this->invoke_to_run1Hz(0, 0);
        this->component.doDispatch();
    }

    // Verify FailEofPduDeserialization event and its arguments.
    // Note: Other events may be emitted during error recovery, so only the specific _SIZE guard
    // is used. The status is the deserialize error code from parsing the truncated body.
    ASSERT_EVENTS_FailEofPduDeserialization_SIZE(1);
    ASSERT_EVENTS_FailEofPduDeserialization(0,                                                 // index
                                            channelId,                                         // channelId
                                            static_cast<I32>(Fw::FW_DESERIALIZE_BUFFER_EMPTY)  // status
    );

    // Cleanup
    Os::FileSystem::removeFile(dstFile);
}

void CfdpManagerTester::testFailAckPduDeserializationEvent() {
    // FailAckPduDeserialization emitted when ACK PDU deserialization fails

    // Set up minimal Class 2 TX transaction
    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_S2,  // Class 2 sender
                                            0,                       // channelId
                                            "dummy_src.txt",         // srcFilename
                                            "dummy_dst.txt",         // dstFilename
                                            100,                     // fileSize
                                            1,                       // sequenceId
                                            TEST_GROUND_EID          // peerId
    );

    // Create malformed buffer (too short for valid ACK PDU)
    U8 malformedData[5] = {0x20, 0x01, 0x02, 0x03, 0x04};  // valid flags byte, then truncated
    Fw::Buffer malformedBuffer(malformedData, sizeof(malformedData));

    this->clearHistory();

    // Directly call s2EofAck with malformed buffer
    txn->s2EofAck(malformedBuffer);

    // Verify event and its arguments (the transaction was set up on channel 0). The status is
    // the deserialize error code from parsing the malformed buffer.
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_FailAckPduDeserialization_SIZE(1);
    ASSERT_EVENTS_FailAckPduDeserialization(0,                                                 // index
                                            0,                                                 // channelId
                                            static_cast<I32>(Fw::FW_DESERIALIZE_BUFFER_EMPTY)  // status
    );
}

void CfdpManagerTester::testFailFinPduDeserializationEvent() {
    // FailFinPduDeserialization emitted when FIN PDU deserialization fails

    // Set up minimal Class 2 TX transaction
    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_S2,  // Class 2 sender
                                            0,                       // channelId
                                            "dummy_src.txt",         // srcFilename
                                            "dummy_dst.txt",         // dstFilename
                                            100,                     // fileSize
                                            1,                       // sequenceId
                                            TEST_GROUND_EID          // peerId
    );

    // Create malformed buffer (too short for valid FIN PDU)
    U8 malformedData[5] = {0x20, 0x01, 0x02, 0x03, 0x04};  // valid flags byte, then truncated
    Fw::Buffer malformedBuffer(malformedData, sizeof(malformedData));

    this->clearHistory();

    // Directly call s2Fin with malformed buffer
    txn->s2Fin(malformedBuffer);

    // Verify event and its arguments (the transaction was set up on channel 0). The status is
    // the deserialize error code from parsing the malformed buffer.
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_FailFinPduDeserialization_SIZE(1);
    ASSERT_EVENTS_FailFinPduDeserialization(0,                                                 // index
                                            0,                                                 // channelId
                                            static_cast<I32>(Fw::FW_DESERIALIZE_BUFFER_EMPTY)  // status
    );
}

void CfdpManagerTester::testFailNakPduDeserializationEvent() {
    // FailNakPduDeserialization emitted when NAK PDU deserialization fails

    // Set up minimal Class 2 TX transaction
    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_S2,  // Class 2 sender
                                            0,                       // channelId
                                            "dummy_src.txt",         // srcFilename
                                            "dummy_dst.txt",         // dstFilename
                                            100,                     // fileSize
                                            1,                       // sequenceId
                                            TEST_GROUND_EID          // peerId
    );

    // Create malformed buffer (too short for valid NAK PDU)
    U8 malformedData[5] = {0x20, 0x01, 0x02, 0x03, 0x04};  // valid flags byte, then truncated
    Fw::Buffer malformedBuffer(malformedData, sizeof(malformedData));

    this->clearHistory();

    // Directly call s2Nak with malformed buffer
    txn->s2Nak(malformedBuffer);

    // Verify event and its arguments (the transaction was set up on channel 0). The status is
    // the deserialize error code from parsing the malformed buffer.
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_FailNakPduDeserialization_SIZE(1);
    ASSERT_EVENTS_FailNakPduDeserialization(0,                                                 // index
                                            0,                                                 // channelId
                                            static_cast<I32>(Fw::FW_DESERIALIZE_BUFFER_EMPTY)  // status
    );
}

// ----------------------------------------------------------------------
// RX Error Events
// ----------------------------------------------------------------------

void CfdpManagerTester::testRxFileCreateFailedEvent() {
    // RxFileCreateFailed emitted when destination file creation fails

    U8 channelId = 0;
    Cfdp::EntityId sourceEid = TEST_GROUND_EID;
    Cfdp::EntityId destEid = this->component.getLocalEidParam();
    Cfdp::TransactionSeq transactionSeq = 700;

    // Use invalid destination path (directory doesn't exist)
    const char* srcFile = "/ground/test.bin";
    const char* dstFile = "/nonexistent_dir/subdir/file.bin";
    Cfdp::FileSize fileSize = 10;

    this->clearHistory();

    // Send Metadata PDU with invalid destination
    this->sendMetadataPdu(channelId, sourceEid, destEid, transactionSeq, fileSize, srcFile, dstFile,
                          Cfdp::Class::CLASS_1, 0);
    this->component.doDispatch();

    // Send file data (triggers file creation attempt)
    U8 testData[10] = {1, 2, 3};
    this->sendFileDataPdu(channelId, sourceEid, destEid, transactionSeq, 0, 3, testData, Cfdp::Class::CLASS_1);
    this->component.doDispatch();

    // Run cycles to process
    for (U32 i = 0; i < 5; i++) {
        this->invoke_to_run1Hz(0, 0);
        this->component.doDispatch();
    }

    // Verify RxFileCreateFailed event and its deterministic arguments.
    // Note: Multiple events emitted during RX transaction setup and failure, so only the
    // specific _SIZE guard is used. The status field is an OS-dependent file-op code; assert
    // class/srcEid/seqNum/filename only.
    ASSERT_EVENTS_RxFileCreateFailed_SIZE(1);
    ASSERT_EQ(Cfdp::Class::CLASS_1, this->eventHistory_RxFileCreateFailed->at(0).cfdpClass);
    ASSERT_EQ(sourceEid, this->eventHistory_RxFileCreateFailed->at(0).srcEid);
    ASSERT_EQ(transactionSeq, this->eventHistory_RxFileCreateFailed->at(0).seqNum);
    ASSERT_STREQ(dstFile, this->eventHistory_RxFileCreateFailed->at(0).filename.toChar());
}

void CfdpManagerTester::testRxCrcMismatchEvent() {
    // RxCrcMismatch emitted when received file CRC doesn't match EOF CRC

    U8 channelId = 0;
    Cfdp::EntityId sourceEid = TEST_GROUND_EID;
    Cfdp::EntityId destEid = this->component.getLocalEidParam();
    Cfdp::TransactionSeq transactionSeq = 800;
    const char* srcFile = "/ground/crc_test.bin";
    const char* dstFile = "test/ut/output/crc_mismatch_rx.bin";

    U8 testData[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    Cfdp::FileSize fileSize = sizeof(testData);

    this->clearHistory();

    // Send Metadata PDU
    this->sendMetadataPdu(channelId, sourceEid, destEid, transactionSeq, fileSize, srcFile, dstFile,
                          Cfdp::Class::CLASS_2, 1);  // Class 2 for CRC checking
    this->component.doDispatch();

    // Send File Data PDU
    this->sendFileDataPdu(channelId, sourceEid, destEid, transactionSeq, 0, static_cast<U16>(fileSize), testData,
                          Cfdp::Class::CLASS_2);
    this->component.doDispatch();

    // Send EOF with WRONG checksum (should cause mismatch)
    U32 wrongChecksum = 0xDEADBEEF;  // Intentionally wrong
    this->sendEofPdu(channelId, sourceEid, destEid, transactionSeq, Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR,
                     wrongChecksum, fileSize, Cfdp::Class::CLASS_2);
    this->component.doDispatch();

    // Run cycles to complete CRC calculation and verification
    for (U32 i = 0; i < 20; i++) {
        this->invoke_to_run1Hz(0, 0);
        this->component.doDispatch();
    }

    // Verify RxCrcMismatch event and its deterministic arguments.
    // Note: Multiple events emitted during RX transaction (Metadata, potential completion events),
    // so only the specific _SIZE guard is used. The "expected" field is the EOF-provided checksum
    // (wrongChecksum); the "actual" field is the internally-computed CRC, which is an
    // implementation-specific value, so it is intentionally not asserted.
    ASSERT_EVENTS_RxCrcMismatch_SIZE(1);
    ASSERT_EQ(Cfdp::Class::CLASS_2, this->eventHistory_RxCrcMismatch->at(0).cfdpClass);
    ASSERT_EQ(sourceEid, this->eventHistory_RxCrcMismatch->at(0).srcEid);
    ASSERT_EQ(transactionSeq, this->eventHistory_RxCrcMismatch->at(0).seqNum);
    ASSERT_EQ(wrongChecksum, this->eventHistory_RxCrcMismatch->at(0).expected);

    // Note: RxFileTransferFailed may not be emitted immediately after CRC mismatch
    // It requires the transaction to fully complete/finalize which may need additional cycles
    // or specific PDU sequencing. Consider testing in a more complete transaction scenario.
}

void CfdpManagerTester::testRxFileSizeMismatchEvent() {
    // RxFileSizeMismatch emitted when metadata size != EOF size

    U8 channelId = 0;
    Cfdp::EntityId sourceEid = TEST_GROUND_EID;
    Cfdp::EntityId destEid = this->component.getLocalEidParam();
    Cfdp::TransactionSeq transactionSeq = 900;
    const char* srcFile = "/ground/size_test.bin";
    const char* dstFile = "test/ut/output/size_mismatch_rx.bin";

    Cfdp::FileSize metadataSize = 1000;
    Cfdp::FileSize eofSize = 500;  // Different!

    this->clearHistory();

    // Send Metadata PDU claiming file is 1000 bytes
    this->sendMetadataPdu(channelId, sourceEid, destEid, transactionSeq, metadataSize, srcFile, dstFile,
                          Cfdp::Class::CLASS_1, 0);
    this->component.doDispatch();

    // Send EOF claiming file is 500 bytes (mismatch!)
    U32 checksum = 0;
    this->sendEofPdu(channelId, sourceEid, destEid, transactionSeq, Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR,
                     checksum, eofSize, Cfdp::Class::CLASS_1);
    this->component.doDispatch();

    // Run cycles
    for (U32 i = 0; i < 5; i++) {
        this->invoke_to_run1Hz(0, 0);
        this->component.doDispatch();
    }

    // Verify RxFileSizeMismatch event and its arguments.
    // Note: Multiple events emitted (MetadataReceived, size mismatch detection, etc.),
    // so only the specific _SIZE guard is used. "expected" is the metadata-claimed size,
    // "actual" is the EOF-claimed size.
    ASSERT_EVENTS_RxFileSizeMismatch_SIZE(1);
    ASSERT_EVENTS_RxFileSizeMismatch(0,                     // index
                                     Cfdp::Class::CLASS_1,  // cfdpClass
                                     sourceEid,             // srcEid
                                     transactionSeq,        // seqNum
                                     metadataSize,          // expected (from metadata)
                                     eofSize                // actual (from EOF)
    );
}

void CfdpManagerTester::testRxFileDataOutOfBoundsEvent() {
    // RxFileDataOutOfBounds emitted when a FileData PDU's offset/size exceeds the
    // metadata-declared file size (guards against remote disk exhaustion).

    U8 channelId = 0;
    Cfdp::EntityId sourceEid = TEST_GROUND_EID;
    Cfdp::EntityId destEid = this->component.getLocalEidParam();
    Cfdp::TransactionSeq transactionSeq = 950;
    const char* srcFile = "/ground/oob_test.bin";
    const char* dstFile = "test/ut/output/oob_rx.bin";

    U8 testData[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    Cfdp::FileSize metadataSize = 10;  // Declared file size
    Cfdp::FileSize badOffset = 8;      // offset + dataSize (8 + 10 = 18) exceeds the 10-byte file

    this->clearHistory();

    // Send Metadata PDU declaring a 10-byte file
    this->sendMetadataPdu(channelId, sourceEid, destEid, transactionSeq, metadataSize, srcFile, dstFile,
                          Cfdp::Class::CLASS_1, 0);
    this->component.doDispatch();

    Transaction* txn = findTransaction(channelId, transactionSeq);
    ASSERT_NE(nullptr, txn) << "RX transaction should exist after Metadata PDU";

    // Send a FileData PDU whose end (offset + dataSize) runs past the declared file size
    this->sendFileDataPdu(channelId, sourceEid, destEid, transactionSeq, badOffset, static_cast<U16>(sizeof(testData)),
                          testData, Cfdp::Class::CLASS_1);
    this->component.doDispatch();

    // The out-of-bounds FileData PDU must be rejected with the expected event and arguments
    ASSERT_EVENTS_RxFileDataOutOfBounds_SIZE(1);
    ASSERT_EVENTS_RxFileDataOutOfBounds(0,                     // index
                                        Cfdp::Class::CLASS_1,  // cfdpClass
                                        sourceEid,             // srcEid
                                        transactionSeq,        // seqNum
                                        badOffset,             // offset
                                        sizeof(testData),      // dataSize
                                        metadataSize           // fileSize (declared)
    );

    // The rejection must flag the transaction as a file-size error
    EXPECT_EQ(TxnStatus::TXN_STATUS_FILE_SIZE_ERROR, txn->m_history->txn_stat)
        << "Out-of-bounds FileData should set the file-size-error status";
}

void CfdpManagerTester::testRxEofCancelReceivedEvent() {
    // RxEofCancelReceived emitted when EOF has CANCEL condition code

    U8 channelId = 0;
    Cfdp::EntityId sourceEid = TEST_GROUND_EID;
    Cfdp::EntityId destEid = this->component.getLocalEidParam();
    Cfdp::TransactionSeq transactionSeq = 1000;
    const char* srcFile = "/ground/cancel_test.bin";
    const char* dstFile = "test/ut/output/cancel_rx.bin";
    Cfdp::FileSize fileSize = 100;

    this->clearHistory();

    // Send Metadata PDU
    this->sendMetadataPdu(channelId, sourceEid, destEid, transactionSeq, fileSize, srcFile, dstFile,
                          Cfdp::Class::CLASS_1, 0);
    this->component.doDispatch();

    // Send EOF with CANCEL_REQUEST_RECEIVED condition code
    U32 checksum = 0;
    this->sendEofPdu(channelId, sourceEid, destEid, transactionSeq,
                     Cfdp::ConditionCode::CONDITION_CODE_CANCEL_REQUEST_RECEIVED, checksum, fileSize,
                     Cfdp::Class::CLASS_1);
    this->component.doDispatch();

    // Run cycles
    for (U32 i = 0; i < 5; i++) {
        this->invoke_to_run1Hz(0, 0);
        this->component.doDispatch();
    }

    // Verify RxEofCancelReceived event and its arguments.
    // Note: Multiple events emitted (MetadataReceived, RxEofCancelReceived, potentially
    // RxFileTransferFailed), so only the specific _SIZE guard is used.
    ASSERT_EVENTS_RxEofCancelReceived_SIZE(1);
    ASSERT_EVENTS_RxEofCancelReceived(0,                     // index
                                      Cfdp::Class::CLASS_1,  // cfdpClass
                                      sourceEid,             // srcEid
                                      transactionSeq         // seqNum
    );
}

void CfdpManagerTester::testRxEofWithErrorEvent() {
    // RxEofWithError emitted when EOF has non-zero condition code (not CANCEL)

    U8 channelId = 0;
    Cfdp::EntityId sourceEid = TEST_GROUND_EID;
    Cfdp::EntityId destEid = this->component.getLocalEidParam();
    Cfdp::TransactionSeq transactionSeq = 1700;
    const char* srcFile = "/ground/eof_error_test.bin";
    const char* dstFile = "test/ut/output/eof_error_test.bin";
    Cfdp::FileSize fileSize = 50;

    this->clearHistory();

    // Send Metadata PDU
    this->sendMetadataPdu(channelId, sourceEid, destEid, transactionSeq, fileSize, srcFile, dstFile,
                          Cfdp::Class::CLASS_1, 0);
    this->component.doDispatch();

    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    // Send EOF with CHECK_LIMIT_REACHED error condition
    U32 checksum = 0;
    this->sendEofPdu(channelId, sourceEid, destEid, transactionSeq,
                     Cfdp::ConditionCode::CONDITION_CODE_CHECK_LIMIT_REACHED, checksum, fileSize, Cfdp::Class::CLASS_1);
    this->component.doDispatch();

    // Run cycles
    for (U32 i = 0; i < 5; i++) {
        this->invoke_to_run1Hz(0, 0);
        this->component.doDispatch();
    }

    // Verify RxEofWithError event and its arguments (a second event also fires during EOF handling)
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_RxEofWithError_SIZE(1);
    ASSERT_EVENTS_RxEofWithError(
        0,                                                                        // index
        Cfdp::Class::CLASS_1,                                                     // cfdpClass
        sourceEid,                                                                // srcEid
        transactionSeq,                                                           // seqNum
        static_cast<U8>(Cfdp::ConditionCode::CONDITION_CODE_CHECK_LIMIT_REACHED)  // conditionCode
    );
}

void CfdpManagerTester::testRxEofMdSizeMismatchEvent() {
    // RxEofMdSizeMismatch emitted when metadata file size != EOF file size
    // Strategy: Set up R2 transaction with EOF already received, then send
    // metadata with different file size

    // Set up Class 2 receiver transaction
    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_R2,  // Class 2 receiver
                                            0,                       // channelId
                                            "test_src.dat",          // srcFilename
                                            "test_dst.dat",          // dstFilename
                                            1000,                    // fileSize (metadata will claim this)
                                            1,                       // sequenceId
                                            TEST_GROUND_EID          // peerId
    );

    // Simulate EOF already received with DIFFERENT size
    txn->m_flags.rx.eof_recv = true;
    txn->m_flags.rx.md_recv = false;               // Metadata not yet received
    txn->m_state_data.receive.r2.eof_size = 2000;  // Mismatch: 2000 != 1000

    // Ensure engine is set (should already be set from setupTestTransaction)
    txn->m_engine = this->component.m_engine;

    // Create Metadata PDU with file size = 1000
    Cfdp::MetadataPdu metadataPdu;
    metadataPdu.initialize(Cfdp::PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_2,
                           TEST_GROUND_EID,                     // sourceEid
                           1,                                   // transactionSeq
                           this->component.getLocalEidParam(),  // destEid
                           1000,                                // fileSize (different from eof_size)
                           "test_src.dat", "test_dst.dat", Cfdp::ChecksumType::CHECKSUM_TYPE_MODULAR,
                           1  // closureRequested for Class 2
    );

    // Serialize PDU to buffer
    U8 tempBuffer[300];
    Fw::SerialBuffer sb(tempBuffer, sizeof(tempBuffer));
    metadataPdu.serializeTo(sb);

    Fw::Buffer pduBuffer(tempBuffer, sb.getSize());

    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    // Directly call r2RecvMd
    txn->r2RecvMd(pduBuffer);

    // Verify events emitted:
    // 1. MetadataReceived (from Engine::recvMd)
    // 2. RxEofMdSizeMismatch (from size mismatch check)
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_MetadataReceived_SIZE(1);
    ASSERT_EVENTS_MetadataReceived(0,               // index
                                   "test_src.dat",  // srcFile from metadata
                                   "test_dst.dat",  // destFile from metadata
                                   1                // transaction sequence number
    );
    ASSERT_EVENTS_RxEofMdSizeMismatch_SIZE(1);
    // src_eid is not populated by the white-box setupTestTransaction/r2RecvMd path, so use
    // the transaction's actual src_eid for that field (mdSize=1000 from metadata, eofSize=2000).
    ASSERT_EVENTS_RxEofMdSizeMismatch(0,                        // index
                                      Cfdp::Class::CLASS_2,     // cfdpClass
                                      txn->m_history->src_eid,  // srcEid (as populated by the txn)
                                      1,                        // seqNum
                                      1000,                     // mdSize (from metadata)
                                      2000                      // eofSize (simulated EOF size)
    );
}

void CfdpManagerTester::testRxTransactionLimitReachedEvent() {
    // RxTransactionLimitReached emitted when the receive cap is reached
    // Strategy: Fill MaxSimultaneousRx receive slots, then send one more Metadata PDU
    //
    // Note: CFDP_NUM_TRANSACTIONS_PER_CHANNEL is the total pool size shared by TX and RX,
    // of which MaxSimultaneousRx are intended for receive. From CfdpCfg.hpp:
    //   = MaxCommandedPlaybackFilesPerChan (10)
    //   + MaxSimultaneousRx (5)
    //   + (MaxPollingDirPerChan + MaxCommandedPlaybackDirectoriesPerChan) *
    //   NumTransactionsPerPlayback = 10 + 5 + (5 + 2) * 5 = 50

    U8 channelId = 0;
    Cfdp::EntityId sourceEid = TEST_GROUND_EID;
    Cfdp::EntityId destEid = this->component.getLocalEidParam();
    const char* srcFile = "/ground/rx_limit.bin";
    const char* dstFile = "test/ut/output/rx_limit_test.bin";
    Cfdp::FileSize fileSize = 100;

    this->clearHistory();

    // Fill every receive slot permitted by the cap
    for (U32 i = 0; i < MaxSimultaneousRx; i++) {
        this->sendMetadataPdu(channelId, sourceEid, destEid,
                              1000 + i,  // Unique transaction sequence
                              fileSize, srcFile, dstFile, Cfdp::Class::CLASS_1, 1);
        this->component.doDispatch();
    }
    ASSERT_EQ(static_cast<U32>(MaxSimultaneousRx), this->component.m_engine->m_channels[channelId]->getNumRx());

    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    // Send one more PDU - this should trigger RxTransactionLimitReached
    // because the receive cap is reached
    this->sendMetadataPdu(channelId, sourceEid, destEid,
                          9999,  // Different transaction sequence
                          fileSize, srcFile, dstFile, Cfdp::Class::CLASS_1, 1);
    this->component.doDispatch();

    // Verify the event was emitted with its arguments
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_RxTransactionLimitReached_SIZE(1);
    ASSERT_EVENTS_RxTransactionLimitReached(0,          // index
                                            sourceEid,  // srcEid of the dropped packet
                                            9999        // transaction sequence of the dropped packet
    );

    // Cleanup
    Os::FileSystem::removeFile(dstFile);
}

void CfdpManagerTester::testOrphanPdusDoNotHoldSlots() {
    // A PDU with an unknown transaction ID that cannot start a transaction (here, an EOF
    // with no prior Metadata) must not hold a transaction slot or report a completed
    // transfer. Send more of them than the whole pool holds and confirm the channel is
    // untouched afterward.
    const U8 channelId = 0;
    const EntityId sourceEid = TEST_GROUND_EID;
    const EntityId destEid = this->component.getLocalEidParam();
    const TransactionSeq firstOrphanSeq = 25000;
    const TransactionSeq victimSeq = 26000;
    const U32 orphanCount = 2 * CFDP_NUM_TRANSACTIONS_PER_CHANNEL;
    Channel* chan = this->component.m_engine->m_channels[channelId];

    this->clearHistory();

    for (U32 i = 0; i < orphanCount; ++i) {
        const TransactionSeq seq = firstOrphanSeq + i;
        // Alternate classes: EOF is unexpected as a first PDU in either class
        const Cfdp::Class::T txmMode = (i % 2 == 0) ? Cfdp::Class::CLASS_1 : Cfdp::Class::CLASS_2;
        this->sendEofPdu(channelId, sourceEid, destEid, seq, Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, 0, 0,
                         txmMode);
        this->component.doDispatch();
        ASSERT_EQ(nullptr, this->findTransaction(channelId, seq)) << "Orphan EOF " << i << " held a slot";
        ASSERT_EQ(0u, chan->getNumRx()) << "Orphan EOF " << i << " left the RX count raised";
    }

    // Every orphan was reported, none was reported as a completed transfer, none was refused
    ASSERT_EVENTS_UnhandledPduInIdleState_SIZE(orphanCount);
    ASSERT_EVENTS_RxFileTransferCompleted_SIZE(0);
    ASSERT_EVENTS_RxTransactionLimitReached_SIZE(0);

    // The whole pool is back on the FREE queue
    U32 freeCount = 0;
    for (U32 i = 0; i < CFDP_NUM_TRANSACTIONS_PER_CHANNEL; ++i) {
        if (chan->m_transactions[i].m_flags.com.q_index == QueueId::FREE) {
            ++freeCount;
        }
    }
    ASSERT_EQ(static_cast<U32>(CFDP_NUM_TRANSACTIONS_PER_CHANNEL), freeCount);

    // A legitimate transfer can still start
    this->clearEvents();
    this->sendMetadataPdu(channelId, sourceEid, destEid, victimSeq, 1, "/ground/valid.bin",
                          "test/ut/output/victim_valid.bin", Cfdp::Class::CLASS_1, 1);
    this->component.doDispatch();

    Transaction* txn = this->findTransaction(channelId, victimSeq);
    ASSERT_NE(nullptr, txn);
    ASSERT_EQ(TxnState::TXN_STATE_R1, txn->m_state);
    ASSERT_EQ(1u, chan->getNumRx());
    ASSERT_EVENTS_RxTransactionLimitReached_SIZE(0);

    Os::FileSystem::removeFile("test/ut/output/victim_valid.bin");
}

void CfdpManagerTester::testRxCapReservesTxCapacity() {
    // With every receive slot in use, a commanded transmit must still find a slot
    const U8 channelId = 0;
    const EntityId sourceEid = TEST_GROUND_EID;
    const EntityId destEid = this->component.getLocalEidParam();
    const char* rxDstFile = "test/ut/output/rx_cap_dst.bin";
    const char* txSrcFile = "test/ut/output/rx_cap_tx_src.bin";
    const char* txDstFile = "/ground/rx_cap_tx_dst.bin";
    Channel* chan = this->component.m_engine->m_channels[channelId];

    // A small source file for the commanded transmit
    {
        Os::File file;
        ASSERT_EQ(Os::File::OP_OK, file.open(txSrcFile, Os::File::OPEN_CREATE, Os::File::OVERWRITE));
        U8 payload[16] = {0};
        FwSizeType size = sizeof(payload);
        ASSERT_EQ(Os::File::OP_OK, file.write(payload, size));
        file.close();
    }

    this->clearHistory();

    // Fill the receive cap with real transactions
    for (U32 i = 0; i < MaxSimultaneousRx; ++i) {
        this->sendMetadataPdu(channelId, sourceEid, destEid, 3000 + i, 100, "/ground/rx_cap.bin", rxDstFile,
                              Cfdp::Class::CLASS_1, 1);
        this->component.doDispatch();
    }
    ASSERT_EQ(static_cast<U32>(MaxSimultaneousRx), chan->getNumRx());
    ASSERT_EVENTS_RxTransactionLimitReached_SIZE(0);

    // One more receive is refused at the cap
    this->clearEvents();
    this->sendMetadataPdu(channelId, sourceEid, destEid, 3999, 100, "/ground/rx_cap.bin", rxDstFile,
                          Cfdp::Class::CLASS_1, 1);
    this->component.doDispatch();
    ASSERT_EVENTS_RxTransactionLimitReached_SIZE(1);
    ASSERT_EQ(nullptr, this->findTransaction(channelId, 3999));

    // A commanded transmit still gets a slot
    this->clearEvents();
    Fw::String srcFilename(txSrcFile);
    Fw::String dstFilename(txDstFile);
    this->sendCmd_SendFile(0, 0, channelId, 2, Cfdp::Class::CLASS_1, Cfdp::Keep::KEEP, 0, srcFilename, dstFilename);
    this->component.doDispatch();
    ASSERT_EVENTS_MaxTxTransactionsReached_SIZE(0);
    ASSERT_EQ(1u, chan->getNumCmdTx());

    Os::FileSystem::removeFile(rxDstFile);
    Os::FileSystem::removeFile(txSrcFile);
}

void CfdpManagerTester::testRxInvalidDirectiveCodeEvent() {
    // RxInvalidDirectiveCode emitted when a directive PDU carries a directive code
    // >= FILE_DIRECTIVE_INVALID_MAX (13). peekPduType() returns NONE for such a PDU, but
    // rDispatchRecv() routes every non-file-data buffer through its directive-parsing branch,
    // so the invalid code reaches the validation logic and the event is emitted.

    const U32 testSequenceId = 55;
    const U32 testSrcEid = TEST_GROUND_EID;
    const U8 invalidDirectiveCode = 0x0D;  // 13, outside the mapped directive range

    // Set up a Class 2 RX transaction
    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_R2,  // Class 2 receiver
                                            0,                       // channelId
                                            "test_src.txt",          // srcFilename
                                            "test_dst.txt",          // dstFilename
                                            1000,                    // fileSize
                                            testSequenceId,          // sequenceId
                                            testSrcEid               // peerId
    );
    ASSERT_NE(txn, nullptr);

    // setupTestTransaction doesn't initialize src_eid or the receive substate; set them
    // so the emitted event arguments are deterministic.
    txn->m_history->src_eid = testSrcEid;
    txn->m_state_data.receive.sub_state = RxSubState::RX_SUB_STATE_FILEDATA;

    // Build a directive PDU: valid header (directive type) + an unrecognized directive code byte.
    Cfdp::PduHeader header;
    header.initialize(Cfdp::PduTypeEnum::END_OF_FILE,  // any directive type -> directive PDU header
                      Cfdp::PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_2, testSrcEid, testSequenceId,
                      this->component.getLocalEidParam());

    U8 pduBuffer[64];
    Fw::SerialBuffer sb(pduBuffer, sizeof(pduBuffer));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, header.toSerialBuffer(sb));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, sb.serializeFrom(invalidDirectiveCode));
    Fw::Buffer directiveBuffer(pduBuffer, sb.getSize());

    this->clearHistory();

    // Dispatch directly (no handler table needed to reach the invalid-code check)
    txn->rDispatchRecv(directiveBuffer, nullptr, nullptr);

    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_RxInvalidDirectiveCode_SIZE(1);
    ASSERT_EVENTS_RxInvalidDirectiveCode(0,                                                  // index
                                         Cfdp::Class::CLASS_2,                               // cfdpClass
                                         testSrcEid,                                         // srcEid
                                         testSequenceId,                                     // seqNum
                                         invalidDirectiveCode,                               // directiveCode
                                         static_cast<U8>(RxSubState::RX_SUB_STATE_FILEDATA)  // substate
    );
}

void CfdpManagerTester::testRxInactivityTimeoutEvent() {
    // RxInactivityTimeout emitted when RX transaction sits idle too long
    // Strategy: Establish RX transaction, then directly call rSendInactivityEvent()

    U8 channelId = 0;
    Cfdp::EntityId sourceEid = TEST_GROUND_EID;
    Cfdp::EntityId destEid = this->component.getLocalEidParam();
    Cfdp::TransactionSeq transactionSeq = 2400;
    const char* srcFile = "/ground/rx_timeout.bin";
    const char* dstFile = "test/ut/output/rx_timeout.bin";
    Cfdp::FileSize fileSize = 100;

    this->clearHistory();

    // Establish RX transaction with metadata
    this->sendMetadataPdu(channelId, sourceEid, destEid, transactionSeq, fileSize, srcFile, dstFile,
                          Cfdp::Class::CLASS_2, 1);
    this->component.doDispatch();

    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    // Find the transaction
    Transaction* txn = this->findTransaction(channelId, transactionSeq);
    ASSERT_TRUE(txn != nullptr) << "Transaction should exist";

    // Directly trigger inactivity timeout event
    txn->rSendInactivityEvent();

    // Verify event and its arguments. The transaction was established through the real
    // receivePdu path, so src_eid is the sender (sourceEid).
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_RxInactivityTimeout_SIZE(1);
    ASSERT_EVENTS_RxInactivityTimeout(0,                     // index
                                      Cfdp::Class::CLASS_2,  // cfdpClass
                                      sourceEid,             // srcEid
                                      transactionSeq         // seqNum
    );

    // Cleanup
    Os::FileSystem::removeFile(dstFile);
}

void CfdpManagerTester::testRxAckLimitReachedEvent() {
    // RxAckLimitReached emitted when ACK retry limit exceeded
    // Strategy: Create Class 2 RX transaction, set state to CLOSEOUT_SYNC with
    // acknak_count at limit-1, expire timer, then call rAckTimerTick() to trigger event

    U8 channelId = 0;
    Cfdp::EntityId sourceEid = TEST_GROUND_EID;
    Cfdp::EntityId destEid = this->component.getLocalEidParam();
    Cfdp::TransactionSeq transactionSeq = 2500;
    const char* srcFile = "/ground/ack_limit.bin";
    const char* dstFile = "test/ut/output/ack_limit.bin";
    Cfdp::FileSize fileSize = 100;

    this->clearHistory();

    // Establish Class 2 RX transaction with metadata
    this->sendMetadataPdu(channelId, sourceEid, destEid, transactionSeq, fileSize, srcFile, dstFile,
                          Cfdp::Class::CLASS_2, 1);
    this->component.doDispatch();

    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    // Find the transaction
    Transaction* txn = this->findTransaction(channelId, transactionSeq);
    ASSERT_TRUE(txn != nullptr) << "Transaction should exist";

    // Set up state for ACK limit scenario:
    // - Transaction must be in CLOSEOUT_SYNC (waiting for FIN-ACK)
    // - Transaction must be complete
    // - ACK timer must be armed
    // - acknak_count must be at limit-1 (so next tick triggers the event)
    txn->m_state_data.receive.sub_state = RxSubState::RX_SUB_STATE_CLOSEOUT_SYNC;
    txn->m_flags.rx.complete = true;
    txn->m_flags.com.ack_timer_armed = true;

    // Set acknak_count to one less than the limit
    U8 ack_limit = this->component.getAckLimitParam(channelId);
    txn->m_state_data.receive.r2.acknak_count = static_cast<U8>(ack_limit - 1);

    // Arm the timer and make it expire
    txn->m_ack_timer.setTimer(1);
    txn->m_ack_timer.run();  // Expires the timer (secondsRemaining goes to 0)
    ASSERT_EQ(txn->m_ack_timer.getStatus(), Timer::EXPIRED) << "Timer should be expired";

    // Call the timer tick function - this will increment acknak_count to the limit
    // and emit the RxAckLimitReached event, followed by RxFileTransferFailed
    // when finishTransaction is called
    txn->rAckTimerTick();

    // Verify events: should get RxAckLimitReached + RxFileTransferFailed.
    // The transaction was established through the real receivePdu path, so src_eid is the
    // sender (sourceEid).
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_RxAckLimitReached_SIZE(1);
    ASSERT_EVENTS_RxAckLimitReached(0,                     // index
                                    Cfdp::Class::CLASS_2,  // cfdpClass
                                    sourceEid,             // srcEid
                                    transactionSeq         // seqNum
    );
    ASSERT_EVENTS_RxFileTransferFailed_SIZE(1);

    // Cleanup
    Os::FileSystem::removeFile(dstFile);
}

void CfdpManagerTester::testRxNakLimitReachedEvent() {
    // RxNakLimitReached emitted when NAK retry limit exceeded
    // Strategy: Create Class 2 RX transaction with file data gaps, set acknak_count
    // to limit-1, then call r2Complete() to trigger the event

    U8 channelId = 0;
    Cfdp::EntityId sourceEid = TEST_GROUND_EID;
    Cfdp::EntityId destEid = this->component.getLocalEidParam();
    Cfdp::TransactionSeq transactionSeq = 2600;
    const char* srcFile = "/ground/nak_limit.bin";
    const char* dstFile = "test/ut/output/nak_limit.bin";
    Cfdp::FileSize fileSize = 1000;

    this->clearHistory();

    // Establish Class 2 RX transaction with metadata
    this->sendMetadataPdu(channelId, sourceEid, destEid, transactionSeq, fileSize, srcFile, dstFile,
                          Cfdp::Class::CLASS_2, 1);
    this->component.doDispatch();

    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    // Find the transaction
    Transaction* txn = this->findTransaction(channelId, transactionSeq);
    ASSERT_TRUE(txn != nullptr) << "Transaction should exist";

    // Set up state for NAK limit scenario:
    // - Metadata has been received
    // - File has gaps (partial data received, not EOF yet)
    // - acknak_count must be at limit-1 (so next r2Complete triggers the event)
    txn->m_flags.rx.md_recv = true;
    txn->m_flags.rx.eof_recv = false;  // No EOF yet, so gaps remain

    // Send partial file data to create gaps
    // Send data for offset 0-99, leaving gaps at 100-999
    U8 testData[100];
    memset(testData, 0xAB, sizeof(testData));
    this->sendFileDataPdu(channelId, sourceEid, destEid, transactionSeq, 0, 100, testData, Cfdp::Class::CLASS_2);
    this->component.doDispatch();

    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    // Set acknak_count to one less than the limit
    U8 nak_limit = this->component.getNackLimitParam(channelId);
    txn->m_state_data.receive.r2.acknak_count = static_cast<U8>(nak_limit - 1);

    // Call r2Complete - this will detect gaps, increment acknak_count to the limit,
    // and emit the RxNakLimitReached event
    txn->r2Complete(true);

    // Verify event and its arguments. The transaction was established through the real
    // receivePdu path, so src_eid is the sender (sourceEid).
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_RxNakLimitReached_SIZE(1);
    ASSERT_EVENTS_RxNakLimitReached(0,                     // index
                                    Cfdp::Class::CLASS_2,  // cfdpClass
                                    sourceEid,             // srcEid
                                    transactionSeq         // seqNum
    );

    // Cleanup
    Os::FileSystem::removeFile(dstFile);
}

void CfdpManagerTester::testUnhandledPduInIdleStateEvent() {
    // UnhandledPduInIdleState emitted when PDU received with no matching transaction
    // Send an EOF PDU without first establishing a transaction (no Metadata sent)

    U8 channelId = 0;
    Cfdp::EntityId sourceEid = TEST_GROUND_EID;
    Cfdp::EntityId destEid = this->component.getLocalEidParam();
    Cfdp::TransactionSeq transactionSeq = 1200;
    Cfdp::ConditionCode conditionCode = Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR;
    U32 checksum = 0x12345678;
    Cfdp::FileSize fileSize = 100;

    this->clearHistory();

    // Send EOF PDU with no prior Metadata PDU (no active transaction)
    // This is an unexpected PDU type in INIT state
    this->sendEofPdu(channelId, sourceEid, destEid, transactionSeq, conditionCode, checksum, fileSize,
                     Cfdp::Class::CLASS_1);
    this->component.doDispatch();

    // Verify UnhandledPduInIdleState is the only event. No transfer happened, so no
    // completion event is emitted, and the slot is released rather than held.
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_UnhandledPduInIdleState_SIZE(1);
    ASSERT_EVENTS_RxFileTransferCompleted_SIZE(0);
    ASSERT_EQ(nullptr, this->findTransaction(channelId, transactionSeq));
    ASSERT_EQ(0u, this->component.m_engine->m_channels[channelId]->getNumRx());
}

void CfdpManagerTester::testInvalidDestinationEidEvent() {
    // InvalidDestinationEid emitted when PDU destination doesn't match LocalEid

    U8 channelId = 0;
    Cfdp::EntityId sourceEid = TEST_GROUND_EID;
    Cfdp::EntityId wrongDestEid = 999;  // Wrong destination!
    Cfdp::TransactionSeq transactionSeq = 1100;
    const char* srcFile = "/ground/wrong_dest.bin";
    const char* dstFile = "test/ut/output/wrong_dest.bin";
    Cfdp::FileSize fileSize = 50;

    this->clearHistory();

    // Send Metadata PDU with wrong destination EID
    this->sendMetadataPdu(channelId, sourceEid, wrongDestEid, transactionSeq, fileSize, srcFile, dstFile,
                          Cfdp::Class::CLASS_1, 0);
    this->component.doDispatch();

    // Verify exact event count and InvalidDestinationEid event with its argument
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_InvalidDestinationEid_SIZE(1);
    ASSERT_EVENTS_InvalidDestinationEid(0,            // index
                                        wrongDestEid  // invalid destination EID
    );
}

// ----------------------------------------------------------------------
// TX Error Events
// ----------------------------------------------------------------------

void CfdpManagerTester::testTxInvalidDirectiveCodeEvent() {
    // TxInvalidDirectiveCode emitted when a directive PDU received during TX carries a
    // directive code >= FILE_DIRECTIVE_INVALID_MAX (13). peekPduType() returns NONE for such a
    // PDU, but sDispatchRecv() routes every non-file-data buffer through its directive-parsing
    // branch, so the invalid code reaches the validation logic and the event is emitted.

    const U32 testSequenceId = 56;
    const U32 testSrcEid = this->component.getLocalEidParam();
    const U8 invalidDirectiveCode = 0x0D;  // 13, outside the mapped directive range

    // Set up a Class 2 TX transaction
    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_S2,  // Class 2 sender
                                            0,                       // channelId
                                            "test_src.txt",          // srcFilename
                                            "test_dst.txt",          // dstFilename
                                            1000,                    // fileSize
                                            testSequenceId,          // sequenceId
                                            TEST_GROUND_EID          // peerId
    );
    ASSERT_NE(txn, nullptr);

    // setupTestTransaction doesn't initialize src_eid or the send substate; set them so the
    // emitted event arguments are deterministic.
    txn->m_history->src_eid = testSrcEid;
    txn->m_state_data.send.sub_state = TxSubState::TX_SUB_STATE_EOF;

    // Build a directive PDU: valid header (directive type) + an unrecognized directive code byte.
    Cfdp::PduHeader header;
    header.initialize(Cfdp::PduTypeEnum::FINISHED,  // any directive type -> directive PDU header
                      Cfdp::PduDirection::DIRECTION_TOWARD_SENDER, Cfdp::Class::CLASS_2, TEST_GROUND_EID,
                      testSequenceId, testSrcEid);

    U8 pduBuffer[64];
    Fw::SerialBuffer sb(pduBuffer, sizeof(pduBuffer));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, header.toSerialBuffer(sb));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, sb.serializeFrom(invalidDirectiveCode));
    Fw::Buffer directiveBuffer(pduBuffer, sb.getSize());

    this->clearHistory();

    // Dispatch directly (no handler table needed to reach the invalid-code check)
    txn->sDispatchRecv(directiveBuffer, nullptr);

    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TxInvalidDirectiveCode_SIZE(1);
    ASSERT_EVENTS_TxInvalidDirectiveCode(0,                                             // index
                                         Cfdp::Class::CLASS_2,                          // cfdpClass
                                         testSrcEid,                                    // srcEid
                                         testSequenceId,                                // seqNum
                                         invalidDirectiveCode,                          // directiveCode
                                         static_cast<U8>(TxSubState::TX_SUB_STATE_EOF)  // substate
    );
}

void CfdpManagerTester::testTxEarlyFinReceivedEvent() {
    // TxEarlyFinReceived emitted when FIN arrives before EOF sent

    // Set up Class 2 TX transaction
    const U32 testSequenceId = 42;
    const U32 testSrcEid = component.getLocalEidParam();
    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_S2,  // Class 2 sender
                                            0,                       // channelId
                                            "test_src.txt",          // srcFilename
                                            "test_dst.txt",          // dstFilename
                                            1000,                    // fileSize
                                            testSequenceId,          // sequenceId
                                            TEST_GROUND_EID          // peerId
    );
    ASSERT_NE(txn, nullptr);

    // Set source entity ID in history (setupTestTransaction doesn't initialize this)
    txn->m_history->src_eid = testSrcEid;

    // Create valid FIN PDU buffer
    Cfdp::FinPdu finPdu;
    finPdu.initialize(Cfdp::PduDirection::DIRECTION_TOWARD_SENDER,        // FIN is sent from receiver to sender
                      Cfdp::Class::CLASS_2,                               // FIN is only used in Class 2
                      TEST_GROUND_EID,                                    // sourceEid (from receiver)
                      testSequenceId,                                     // transactionSeq
                      testSrcEid,                                         // destEid (to sender)
                      Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR,       // conditionCode
                      Cfdp::FinDeliveryCode::FIN_DELIVERY_CODE_COMPLETE,  // deliveryCode
                      Cfdp::FinFileStatus::FIN_FILE_STATUS_RETAINED       // fileStatus
    );

    // Serialize FIN PDU to buffer
    U8 finPduBuffer[256];
    Fw::SerialBuffer sb(finPduBuffer, sizeof(finPduBuffer));
    Fw::SerializeStatus status = finPdu.serializeTo(sb);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, status);
    Fw::Buffer finBuffer(finPduBuffer, sb.getSize());

    this->clearHistory();

    // Directly call s2EarlyFin with valid FIN PDU buffer
    txn->s2EarlyFin(finBuffer);

    // Verify TxEarlyFinReceived event was emitted
    // Note: s2EarlyFin calls s2Fin which may emit additional events, so we only check for our event
    ASSERT_EVENTS_TxEarlyFinReceived_SIZE(1);
    ASSERT_EVENTS_TxEarlyFinReceived(0, Cfdp::Class::CLASS_2, testSrcEid, testSequenceId);
}

void CfdpManagerTester::testTxNonFileDirectivePduReceivedEvent() {
    // TxNonFileDirectivePduReceived emitted when file data PDU sent to TX transaction

    // 1. Set up Class 2 TX transaction
    const U32 testSequenceId = 42;
    const U32 testSrcEid = component.getLocalEidParam();
    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_S2,  // Class 2 sender
                                            0,                       // channelId
                                            "test_src.txt",          // srcFilename
                                            "test_dst.txt",          // dstFilename
                                            1000,                    // fileSize
                                            testSequenceId,          // sequenceId
                                            TEST_GROUND_EID          // peerId
    );
    ASSERT_NE(txn, nullptr);

    // 2. Set source entity ID in history (setupTestTransaction doesn't initialize this)
    txn->m_history->src_eid = testSrcEid;

    // 3. Create File Data PDU (protocol violation - file data to sender!)
    U8 testData[] = {0x01, 0x02, 0x03, 0x04};  // Dummy file data
    Cfdp::FileDataPdu fileDataPdu;
    fileDataPdu.initialize(Cfdp::PduDirection::DIRECTION_TOWARD_SENDER,  // Going to sender (TX)
                           Cfdp::Class::CLASS_2,                         // Class 2
                           TEST_GROUND_EID,                              // sourceEid (from receiver)
                           testSequenceId,                               // transactionSeq
                           testSrcEid,                                   // destEid (to sender)
                           0,                                            // offset
                           sizeof(testData),                             // dataSize
                           testData                                      // data
    );

    // 4. Serialize File Data PDU to buffer
    U8 pduBuffer[256];
    Fw::SerialBuffer sb(pduBuffer, sizeof(pduBuffer));
    Fw::SerializeStatus status = fileDataPdu.serializeTo(sb);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, status);
    Fw::Buffer fdBuffer(pduBuffer, sb.getSize());

    this->clearHistory();

    // 5. Call sDispatchRecv directly (bypasses routing, triggers event check)
    txn->sDispatchRecv(fdBuffer, nullptr);

    // 6. Verify TxNonFileDirectivePduReceived event was emitted
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TxNonFileDirectivePduReceived_SIZE(1);
    ASSERT_EVENTS_TxNonFileDirectivePduReceived(0,                     // index
                                                Cfdp::Class::CLASS_2,  // cfdpClass
                                                testSrcEid,            // srcEid
                                                testSequenceId         // seqNum
    );
}

void CfdpManagerTester::testTxInvalidNakPduEvent() {
    // TxInvalidNakPdu emitted when NAK with zero segments received during Class 2 TX

    // 1. Set up Class 2 TX transaction
    const U32 testSequenceId = 42;
    const U32 testSrcEid = component.getLocalEidParam();
    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_S2,  // Class 2 sender
                                            0,                       // channelId
                                            "test_src.txt",          // srcFilename
                                            "test_dst.txt",          // dstFilename
                                            1000,                    // fileSize
                                            testSequenceId,          // sequenceId
                                            TEST_GROUND_EID          // peerId
    );
    ASSERT_NE(txn, nullptr);

    // 2. Set source entity ID in history (setupTestTransaction doesn't initialize this)
    txn->m_history->src_eid = testSrcEid;

    // 3. Ensure engine is set (required for recvNak call)
    txn->m_engine = this->component.m_engine;

    // 4. Create NAK PDU with zero segments (invalid condition)
    Cfdp::NakPdu nakPdu;
    nakPdu.initialize(Cfdp::PduDirection::DIRECTION_TOWARD_SENDER,  // NAK goes from receiver to sender
                      Cfdp::Class::CLASS_2,                         // NAK only used in Class 2
                      TEST_GROUND_EID,                              // sourceEid (from receiver)
                      testSequenceId,                               // transactionSeq
                      testSrcEid,                                   // destEid (to sender)
                      0,                                            // scopeStart
                      1000                                          // scopeEnd (file size)
    );
    // DO NOT call nakPdu.addSegment() - leave segments at 0 (this is the invalid condition)

    // 5. Serialize NAK PDU to buffer
    U8 nakPduBuffer[256];
    Fw::SerialBuffer sb(nakPduBuffer, sizeof(nakPduBuffer));
    Fw::SerializeStatus status = nakPdu.serializeTo(sb);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, status);
    Fw::Buffer nakBuffer(nakPduBuffer, sb.getSize());

    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    // 6. Directly call s2Nak with NAK PDU containing zero segments
    txn->s2Nak(nakBuffer);

    // 7. Verify TxInvalidNakPdu event was emitted
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TxInvalidNakPdu_SIZE(1);
    ASSERT_EVENTS_TxInvalidNakPdu(0,                     // index
                                  Cfdp::Class::CLASS_2,  // cfdpClass
                                  testSrcEid,            // srcEid
                                  testSequenceId         // seqNum
    );
}

void CfdpManagerTester::testTxInvalidSegmentRequestsEvent() {
    // TxInvalidSegmentRequests emitted when NAK has invalid segment ranges

    // 1. Set up Class 2 TX transaction
    const U32 testSequenceId = 43;
    const U32 testSrcEid = component.getLocalEidParam();
    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_S2,  // Class 2 sender
                                            0,                       // channelId
                                            "test_src.txt",          // srcFilename
                                            "test_dst.txt",          // dstFilename
                                            1000,                    // fileSize (used for overflow validation)
                                            testSequenceId,          // sequenceId
                                            TEST_GROUND_EID          // peerId
    );
    ASSERT_NE(txn, nullptr);

    // 2. Set source entity ID in history (setupTestTransaction doesn't initialize this)
    txn->m_history->src_eid = testSrcEid;

    // 3. Ensure engine is set (required for recvNak call)
    txn->m_engine = this->component.m_engine;

    // 4. Initialize chunks (required for NAK processing)
    Channel* chan = this->component.m_engine->m_channels[0];
    ASSERT_NE(chan, nullptr);
    txn->m_chunks = chan->findUnusedChunks(Direction::DIRECTION_TX);

    // 5. Create NAK PDU with mix of valid and invalid segments
    Cfdp::NakPdu nakPdu;
    nakPdu.initialize(Cfdp::PduDirection::DIRECTION_TOWARD_SENDER,  // NAK goes from receiver to sender
                      Cfdp::Class::CLASS_2,                         // NAK only used in Class 2
                      TEST_GROUND_EID,                              // sourceEid (from receiver)
                      testSequenceId,                               // transactionSeq
                      testSrcEid,                                   // destEid (to sender)
                      0,                                            // scopeStart
                      1000                                          // scopeEnd (file size)
    );

    // Add segments: mix of valid and invalid
    // Valid: (0, 0) - triggers metadata resend
    nakPdu.addSegment(0, 0);

    // Valid: normal gap
    nakPdu.addSegment(100, 200);

    // INVALID: reversed range (end < start)
    nakPdu.addSegment(500, 100);

    // INVALID: overflow (end > fileSize of 1000)
    nakPdu.addSegment(800, 2000);

    // Valid: normal gap
    nakPdu.addSegment(600, 700);

    // 6. Serialize NAK PDU to buffer
    U8 nakPduBuffer[256];
    Fw::SerialBuffer sb(nakPduBuffer, sizeof(nakPduBuffer));
    Fw::SerializeStatus status = nakPdu.serializeTo(sb);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, status);
    Fw::Buffer nakBuffer(nakPduBuffer, sb.getSize());

    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    // 7. Directly call s2Nak with NAK PDU containing invalid segments
    txn->s2Nak(nakBuffer);

    // 8. Verify TxInvalidSegmentRequests event was emitted with badCount = 2
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TxInvalidSegmentRequests_SIZE(1);
    ASSERT_EVENTS_TxInvalidSegmentRequests(0,                     // index
                                           Cfdp::Class::CLASS_2,  // cfdpClass
                                           testSrcEid,            // srcEid
                                           testSequenceId,        // seqNum
                                           2                      // badCount (reversed + overflow)
    );
}

void CfdpManagerTester::testTxInactivityTimeoutEvent() {
    // TxInactivityTimeout emitted when TX transaction sits idle too long
    // Strategy: Create Class 2 TX transaction in TXN_STATE_S2, configure
    // inactivity timer to expire during sTick(), then verify event emission

    // Define test parameters
    U8 channelId = 0;
    const char* srcFile = "test/ut/output/tx_inactivity.bin";
    const char* dstFile = "/ground/tx_inactivity.bin";
    U32 fileSize = 500;
    U32 sequenceId = 3000;
    U32 peerId = TEST_GROUND_EID;
    U32 localEid = this->component.getLocalEidParam();

    this->clearHistory();

    // Create Class 2 TX transaction in S2 state
    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_S2,  // Class 2 sender state
                                            channelId, srcFile, dstFile, fileSize, sequenceId, peerId);
    ASSERT_NE(txn, nullptr) << "Transaction should be created";

    // Set source entity ID (setupTestTransaction doesn't initialize this)
    txn->m_history->src_eid = localEid;

    // Set engine pointer (required for setTxnStatus call in sTick)
    txn->m_engine = this->component.m_engine;

    // Ensure flags are in correct initial state for event emission
    txn->m_flags.com.inactivity_fired = false;  // Must not have fired yet
    txn->m_flags.com.canceled = false;          // Must not be canceled
    txn->m_flags.com.suspended = false;         // For good measure

    // Set send_eof flag to prevent transaction recycling after event emission
    // (sTick will try to recycle if no pending sends)
    txn->m_flags.tx.send_eof = true;

    // Set timer to 1 second - will expire when sTick calls run()
    txn->m_inactivity_timer.setTimer(1);
    ASSERT_EQ(txn->m_inactivity_timer.getStatus(), Timer::RUNNING) << "Timer should be RUNNING before sTick()";

    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    // Call sTick() - will expire timer and emit event
    I32 cont = 0;
    txn->sTick(&cont);

    // Verify TxInactivityTimeout event was emitted
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TxInactivityTimeout_SIZE(1);

    // Verify event parameters are correct
    ASSERT_EVENTS_TxInactivityTimeout(0,                     // index
                                      Cfdp::Class::CLASS_2,  // cfdpClass
                                      localEid,              // srcEid
                                      sequenceId             // seqNum
    );
}

void CfdpManagerTester::testTxAckLimitReachedEvent() {
    // TxAckLimitReached emitted when EOF-ACK retry limit exceeded
    // Strategy: Create Class 2 TX transaction in CLOSEOUT_SYNC, set acknak_count
    // to limit-1, expire timer, then call sAckTimerTick() to trigger event

    U8 channelId = 0;
    const char* srcFile = "test/ut/output/tx_ack_limit.bin";
    const char* dstFile = "/ground/tx_ack_limit.bin";
    Cfdp::FileSize fileSize = 500;
    Cfdp::TransactionSeq transactionSeq = 3100;
    U32 localEid = this->component.getLocalEidParam();

    this->clearHistory();

    // Step 1: Create Class 2 TX transaction
    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_S2,  // Class 2 sender
                                            channelId, srcFile, dstFile, fileSize, transactionSeq,
                                            TEST_GROUND_EID  // peerId
    );
    ASSERT_NE(txn, nullptr) << "Transaction should exist";

    // Step 2: Set source entity ID (setupTestTransaction doesn't initialize this)
    txn->m_history->src_eid = localEid;

    // Step 3: Set engine pointer (required for setTxnStatus and finishTransaction)
    txn->m_engine = this->component.m_engine;

    // Step 4: Configure state for ACK limit scenario:
    // - Transaction must be in CLOSEOUT_SYNC (waiting for EOF-ACK)
    // - ACK timer must be armed
    // - acknak_count must be AT the limit (TX checks limit first, then increments on retry)
    txn->m_state_data.send.sub_state = TxSubState::TX_SUB_STATE_CLOSEOUT_SYNC;
    txn->m_flags.com.ack_timer_armed = true;

    // Set acknak_count to the limit (TX version checks `>=` before incrementing)
    // This differs from RX version which increments first, then checks
    U8 ack_limit = this->component.getAckLimitParam(channelId);
    txn->m_state_data.send.s2.acknak_count = ack_limit;

    // Step 5: Arm the timer with 1 second duration
    txn->m_ack_timer.setTimer(1);
    ASSERT_EQ(txn->m_ack_timer.getStatus(), Timer::RUNNING) << "Timer should be RUNNING";

    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    // Step 6: Call sAckTimerTick() FIRST time - expires the timer
    // The function sees timer is RUNNING, calls run(), which expires it
    // Then it returns (doesn't enter the else-if block on this call)
    txn->sAckTimerTick();
    ASSERT_EQ(txn->m_ack_timer.getStatus(), Timer::EXPIRED) << "Timer should be EXPIRED after first tick";

    // Step 7: Call sAckTimerTick() SECOND time - triggers the limit check
    // Now timer is not RUNNING, so it enters the else-if block
    // Checks acknak_count >= limit (true), emits events
    txn->sAckTimerTick();

    // Step 7: Verify events: should get TxAckLimitReached + TxFileTransferFailed
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_TxAckLimitReached_SIZE(1);
    ASSERT_EVENTS_TxFileTransferFailed_SIZE(1);

    // Step 8: Verify event parameters are correct
    ASSERT_EVENTS_TxAckLimitReached(0,                     // index
                                    Cfdp::Class::CLASS_2,  // cfdpClass
                                    localEid,              // srcEid
                                    transactionSeq         // seqNum
    );
}

void CfdpManagerTester::testTxPostEofAckNaksDoNotHitAckLimit() {
    U8 channelId = 0;
    const char* srcFile = "test/ut/output/tx_post_eof_ack_nak.bin";
    const char* dstFile = "/ground/tx_post_eof_ack_nak.bin";
    Cfdp::FileSize fileSize = 500;
    Cfdp::TransactionSeq transactionSeq = 3101;
    U32 localEid = this->component.getLocalEidParam();
    U8 ack_limit = this->component.getAckLimitParam(channelId);
    U32 ack_timer = this->component.getAckTimerParam(channelId);

    this->clearHistory();

    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_S2, channelId, srcFile, dstFile, fileSize,
                                            transactionSeq, TEST_GROUND_EID);
    ASSERT_NE(txn, nullptr);
    txn->m_history->src_eid = localEid;
    txn->m_history->peer_eid = TEST_GROUND_EID;
    txn->m_engine = this->component.m_engine;
    Channel* chan = this->component.m_engine->m_channels[channelId];
    ASSERT_NE(chan, nullptr);
    txn->m_chunks = chan->findUnusedChunks(Direction::DIRECTION_TX);
    ASSERT_NE(txn->m_chunks, nullptr);
    txn->m_state_data.send.sub_state = TxSubState::TX_SUB_STATE_CLOSEOUT_SYNC;
    txn->m_flags.com.ack_timer_armed = true;
    txn->m_ack_timer.setTimer(1);

    // Deliver ACK(EOF) so no EOF response is pending.
    this->sendAckPdu(channelId, localEid, TEST_GROUND_EID, transactionSeq,
                     Cfdp::FileDirective::FILE_DIRECTIVE_END_OF_FILE, 0, Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR,
                     Cfdp::AckTxnStatus::ACK_TXN_STATUS_ACTIVE);
    this->component.doDispatch();
    ASSERT_TRUE(txn->m_flags.tx.eof_ack_recv);
    ASSERT_FALSE(txn->m_flags.com.ack_timer_armed);
    ASSERT_EQ(0U, txn->m_state_data.send.s2.acknak_count);

    this->clearEvents();

    // Repeated NAK rounds past ack_limit must not arm ack_timer or abandon the send.
    Cfdp::SegmentRequest seg = {0, 100};
    for (U32 round = 0; round < static_cast<U32>(ack_limit) + 2U; ++round) {
        this->sendNakPdu(channelId, localEid, TEST_GROUND_EID, transactionSeq, 0, fileSize, 1, &seg);
        this->component.doDispatch();
        EXPECT_FALSE(txn->m_flags.com.ack_timer_armed) << "round " << round;

        for (U32 tick = 0; tick < ack_timer + 2U; ++tick) {
            txn->sAckTimerTick();
        }
        EXPECT_EQ(0U, txn->m_state_data.send.s2.acknak_count) << "round " << round;
        EXPECT_EQ(TxnState::TXN_STATE_S2, txn->m_state) << "round " << round;
    }
    ASSERT_EVENTS_TxAckLimitReached_SIZE(0);
    ASSERT_EVENTS_TxFileTransferFailed_SIZE(0);

    // Defensive check: an already-armed timer after EOF-ACK disarms without counting or failing.
    txn->m_flags.com.ack_timer_armed = true;
    txn->m_state_data.send.s2.acknak_count = ack_limit;
    txn->m_ack_timer.setTimer(1);
    txn->sAckTimerTick();
    txn->sAckTimerTick();
    EXPECT_FALSE(txn->m_flags.com.ack_timer_armed);
    EXPECT_EQ(ack_limit, txn->m_state_data.send.s2.acknak_count);
    EXPECT_EQ(TxnState::TXN_STATE_S2, txn->m_state);
    ASSERT_EVENTS_TxAckLimitReached_SIZE(0);
    ASSERT_EVENTS_TxFileTransferFailed_SIZE(0);

    // FIN still closes the transaction cleanly.
    this->sendFinPdu(channelId, localEid, TEST_GROUND_EID, transactionSeq, Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR,
                     Cfdp::FinDeliveryCode::FIN_DELIVERY_CODE_COMPLETE, Cfdp::FinFileStatus::FIN_FILE_STATUS_RETAINED);
    this->component.doDispatch();
    EXPECT_TRUE(txn->m_flags.tx.fin_recv);
    EXPECT_EQ(TxnState::TXN_STATE_HOLD, txn->m_state);
}

void CfdpManagerTester::testMaxTxTransactionsReachedEvent() {
    // MaxTxTransactionsReached emitted when commanded TX file limit reached

    U8 channelId = TEST_CHANNEL_ID_0;
    const char* srcFile = "test/ut/output/tx_limit_test.bin";
    const char* destFile = "/dest/tx_limit.bin";

    this->clearHistory();

    // Directly set the channel's commanded TX counter to the limit
    // This simulates having MaxCommandedPlaybackFilesPerChan (10)
    // active commanded TX transactions
    Channel* chan = this->component.m_engine->m_channels[channelId];
    FW_ASSERT(chan != nullptr);
    chan->m_numCmdTx = MaxCommandedPlaybackFilesPerChan;

    // Try to send one more file - should trigger MaxTxTransactionsReached
    Fw::String srcFileStr(srcFile);
    Fw::String destFileStr(destFile);
    this->sendCmd_SendFile(0, 0, channelId, TEST_GROUND_EID, Cfdp::Class::CLASS_1, Cfdp::Keep::DELETE, 0, srcFileStr,
                           destFileStr);
    this->component.doDispatch();

    // Verify the event was emitted
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_MaxTxTransactionsReached_SIZE(1);
}

// ----------------------------------------------------------------------
// File Management Events
// ----------------------------------------------------------------------

void CfdpManagerTester::testFileRemoveFailedEvent() {
    // FileRemoveFailed emitted when file deletion fails after transfer
    // Strategy: Establish a transaction, then call handleNotKeepFile() with
    // a file that doesn't exist or is in a protected location

    U8 channelId = 0;
    Cfdp::EntityId sourceEid = TEST_GROUND_EID;
    Cfdp::EntityId destEid = this->component.getLocalEidParam();
    Cfdp::TransactionSeq transactionSeq = 3000;
    const char* srcFile = "/ground/remove_test.bin";
    const char* dstFile = "test/ut/output/remove_test_rx.bin";
    Cfdp::FileSize fileSize = 50;

    this->clearHistory();

    // Start RX transaction to get a real transaction object
    this->sendMetadataPdu(channelId, sourceEid, destEid, transactionSeq, fileSize, srcFile, dstFile,
                          Cfdp::Class::CLASS_1, 0);  // 0 = DELETE (not KEEP)
    this->component.doDispatch();

    // Find the transaction
    Transaction* txn = this->findTransaction(channelId, transactionSeq);
    ASSERT_TRUE(txn != nullptr) << "Transaction should exist";

    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    // Modify transaction to point to a file in a protected/nonexistent location
    // Use /root which typically requires root permissions to write/delete
    txn->m_history->fnames.dst_filename = "/root/protected_file_that_cannot_be_deleted.bin";
    txn->m_history->dir = Direction::DIRECTION_RX;  // RX uses dst_filename

    // Directly call handleNotKeepFile which will try to delete the protected file
    this->component.m_engine->handleNotKeepFile(txn);

    // Verify FileRemoveFailed event and its filename argument. The status field is an
    // OS-dependent file-op code, so only the filename is asserted.
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_FileRemoveFailed_SIZE(1);
    ASSERT_STREQ("/root/protected_file_that_cannot_be_deleted.bin",
                 this->eventHistory_FileRemoveFailed->at(0).filename.toChar());

    // Cleanup
    Os::FileSystem::removeFile(dstFile);
}

void CfdpManagerTester::testPlaybackDirOpenFailedEvent() {
    // PlaybackDirOpenFailed already covered by Command.PlaybackDirectoryOpenFailed
    // Explicit test for completeness

    Fw::String nonexistentDir("/nonexistent/playback/dir");
    Fw::String destPath("/dest");

    this->clearHistory();

    // Try to playback nonexistent directory
    this->sendCmd_PlaybackDirectory(0, 0, 0, TEST_GROUND_EID, Cfdp::Class::CLASS_1, Cfdp::Keep::DELETE, 0,
                                    nonexistentDir, destPath);
    this->component.doDispatch();

    // Run cycles to trigger directory open
    for (U32 i = 0; i < 5; i++) {
        this->invoke_to_run1Hz(0, 0);
        this->component.doDispatch();
    }

    // Verify exact event count and PlaybackDirOpenFailed event with its directory argument.
    // The status field is an OS-dependent directory-op code, so only the directory is asserted.
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PlaybackDirOpenFailed_SIZE(1);
    ASSERT_STREQ(nonexistentDir.toChar(), this->eventHistory_PlaybackDirOpenFailed->at(0).directory.toChar());
}

// ----------------------------------------------------------------------
// Critical Error Path Events
// ----------------------------------------------------------------------

void CfdpManagerTester::testRxWriteFailedEvent() {
    // RxWriteFailed emitted when file write fails during FileData PDU processing

    const char* srcFile = "/ground/rx_write_fail_test.bin";
    const char* dstFile = "test/ut/output/rx_write_fail_test.bin";
    TransactionSetup setup;

    // Setup RX transaction receiving file data
    setupRxTransaction(srcFile, dstFile, TEST_CHANNEL_ID_0, TEST_GROUND_EID, Cfdp::Class::CLASS_1, 100, 600,
                       TxnState::TXN_STATE_R1, setup);

    // Close the file to cause write failure
    setup.txn->m_fd.close();

    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    // Send FileData PDU - write will fail
    U8 testData[32] = {1, 2, 3};
    sendFileDataPdu(TEST_CHANNEL_ID_0, TEST_GROUND_EID, component.getLocalEidParam(), 600, 0, 32, testData,
                    Cfdp::Class::CLASS_1);
    component.doDispatch();

    // Verify RxWriteFailed event and its deterministic arguments.
    // Note: Additional events may be emitted due to transaction state changes after write failure,
    // so only the specific _SIZE guard is used. "expected" is the FileData PDU dataSize (32).
    // "actual" is the OS-reported bytes-written on failure, so it is intentionally not asserted.
    ASSERT_EVENTS_RxWriteFailed_SIZE(1);
    ASSERT_EQ(Cfdp::Class::CLASS_1, this->eventHistory_RxWriteFailed->at(0).cfdpClass);
    ASSERT_EQ(static_cast<U32>(TEST_GROUND_EID), this->eventHistory_RxWriteFailed->at(0).srcEid);
    ASSERT_EQ(600u, this->eventHistory_RxWriteFailed->at(0).seqNum);
    ASSERT_EQ(32u, this->eventHistory_RxWriteFailed->at(0).expected);
}

void CfdpManagerTester::testRxSeekFailedEvent() {
    // RxSeekFailed emitted when file seek fails before writing data at offset

    const char* srcFile = "/ground/rx_seek_fail_test.bin";
    const char* dstFile = "test/ut/output/rx_seek_fail_test.bin";
    TransactionSetup setup;

    // Setup RX transaction with closed file to cause seek failure
    setupRxTransaction(srcFile, dstFile, TEST_CHANNEL_ID_0, TEST_GROUND_EID, Cfdp::Class::CLASS_1, 100, 700,
                       TxnState::TXN_STATE_R1, setup);

    // Close file to cause seek failure
    setup.txn->m_fd.close();

    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    // Send FileData PDU with non-zero offset requiring seek
    U8 testData[32] = {1, 2, 3};
    sendFileDataPdu(TEST_CHANNEL_ID_0, TEST_GROUND_EID, component.getLocalEidParam(), 700, 50, 32, testData,
                    Cfdp::Class::CLASS_1);
    component.doDispatch();

    // Verify RxSeekFailed event and its deterministic arguments.
    // Note: Additional events may be emitted due to transaction state changes after seek failure,
    // so only the specific _SIZE guard is used. "offset" is the FileData PDU offset (50). The
    // status field is an OS-dependent file-op code, so it is intentionally not asserted.
    ASSERT_EVENTS_RxSeekFailed_SIZE(1);
    ASSERT_EQ(Cfdp::Class::CLASS_1, this->eventHistory_RxSeekFailed->at(0).cfdpClass);
    ASSERT_EQ(static_cast<U32>(TEST_GROUND_EID), this->eventHistory_RxSeekFailed->at(0).srcEid);
    ASSERT_EQ(700u, this->eventHistory_RxSeekFailed->at(0).seqNum);
    ASSERT_EQ(50u, this->eventHistory_RxSeekFailed->at(0).offset);
}

void CfdpManagerTester::testRxFileRenameFailedEvent() {
    // RxFileRenameFailed emitted in r2RecvMd() when the Class-2 receiver learns the true
    // destination filename from a late Metadata PDU and the rename (moveFile) of the
    // current/temp file to that final destination fails.
    //
    // r2RecvMd() logic (TransactionRx.cpp ~1013-1090):
    //   fname = m_history->fnames.dst_filename;         // saved BEFORE parsing -> move SOURCE
    //   engine->recvMd(...)  ->  m_history->fnames.dst_filename = md.getDestFilename();  // move DEST
    //   m_fd.close();
    //   moveFile(fname /*src*/, dst_filename /*dst*/);   // fails -> RxFileRenameFailed
    //
    // Strategy: the move SOURCE (the txn's initial dst_filename) must be a real file on disk,
    // while the Metadata PDU's destination filename points to a nonexistent directory so
    // moveFile() fails. eof_recv is left false so the EOF/MD size-mismatch check is skipped
    // and control reaches the rename block with success==true.

    U8 channelId = 0;
    Cfdp::EntityId sourceEid = TEST_GROUND_EID;
    Cfdp::FileSize fileSize = 1000;
    Cfdp::TransactionSeq seq = 1;

    // Move SOURCE: the transaction's initial dst_filename (must exist on disk before moveFile)
    const char* moveSource = "test/ut/output/rename_src.bin";
    // Move DEST: comes from the Metadata PDU; point at a nonexistent directory to force failure
    const char* badDest = "/nonexistent_dir/subdir/renamed.bin";

    // Create the move-source file on disk so moveFile()'s source is valid
    Os::File srcFile;
    Os::File::Status openStatus = srcFile.open(moveSource, Os::File::OPEN_CREATE, Os::File::OVERWRITE);
    ASSERT_EQ(Os::File::OP_OK, openStatus);
    U8 data[4] = {1, 2, 3, 4};
    FwSizeType writeSize = sizeof(data);
    srcFile.write(data, writeSize);
    srcFile.close();

    // Set up Class 2 receiver transaction; its dst_filename is the move SOURCE
    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_R2,  // Class 2 receiver
                                            channelId,
                                            "test_src.dat",  // srcFilename (unused for rename)
                                            moveSource,      // dstFilename -> becomes the move SOURCE (fname)
                                            fileSize, seq, sourceEid);

    txn->m_engine = this->component.m_engine;
    txn->m_history->src_eid = sourceEid;

    // Force the "metadata arriving late" rename path:
    txn->m_flags.rx.md_recv = false;   // metadata not yet received -> enter rename branch
    txn->m_flags.rx.eof_recv = false;  // skip EOF/MD size-mismatch check -> keep success==true

    // Build the Metadata PDU whose destination filename is the (bad) rename target
    Cfdp::MetadataPdu metadataPdu;
    metadataPdu.initialize(Cfdp::PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_2,
                           sourceEid,                           // sourceEid
                           seq,                                 // transactionSeq
                           this->component.getLocalEidParam(),  // destEid
                           fileSize,                            // fileSize
                           "test_src.dat",                      // source filename
                           badDest,                             // dest filename -> move DEST (bad dir)
                           Cfdp::ChecksumType::CHECKSUM_TYPE_MODULAR,
                           1);  // closureRequested for Class 2

    // Serialize PDU to buffer (direct r2RecvMd call: no packet descriptor prefix)
    U8 tempBuffer[300];
    Fw::SerialBuffer sb(tempBuffer, sizeof(tempBuffer));
    metadataPdu.serializeTo(sb);
    Fw::Buffer pduBuffer(tempBuffer, sb.getSize());

    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    // Directly call r2RecvMd -> parses MD (MetadataReceived) then moveFile fails (RxFileRenameFailed)
    txn->r2RecvMd(pduBuffer);

    // Verify events: MetadataReceived (from recvMd) + RxFileRenameFailed (rename failure).
    // The rename SOURCE (tempFile) is the transaction's initial dst_filename (moveSource); the
    // rename DEST (finalFile) is the metadata's dest filename (badDest). The status field is an
    // OS-dependent file-op code, so it is intentionally not asserted.
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_MetadataReceived_SIZE(1);
    ASSERT_EVENTS_MetadataReceived(0,               // index
                                   "test_src.dat",  // srcFile from metadata
                                   badDest,         // destFile from metadata
                                   seq              // transaction sequence number
    );
    ASSERT_EVENTS_RxFileRenameFailed_SIZE(1);
    ASSERT_EQ(Cfdp::Class::CLASS_2, this->eventHistory_RxFileRenameFailed->at(0).cfdpClass);
    ASSERT_EQ(sourceEid, this->eventHistory_RxFileRenameFailed->at(0).srcEid);
    ASSERT_EQ(seq, this->eventHistory_RxFileRenameFailed->at(0).seqNum);
    ASSERT_STREQ(moveSource, this->eventHistory_RxFileRenameFailed->at(0).tempFile.toChar());
    ASSERT_STREQ(badDest, this->eventHistory_RxFileRenameFailed->at(0).finalFile.toChar());

    // Cleanup: moveFile failed so the source file still exists
    Os::FileSystem::removeFile(moveSource);
}

void CfdpManagerTester::testTxFileSeekFailedEvent() {
    // TxFileSeekFailed emitted in sSubstateSendMetadata() (TransactionTx.cpp) when
    // m_fd.size() returns non-OP_OK after the file has been opened for reading:
    //     if (false == m_fd.isOpen()) {
    //         m_fd.open(src_filename, OPEN_READ);           // must SUCCEED
    //         ...
    //         fileStatus = m_fd.size(file_size);            // must FAIL -> TxFileSeekFailed
    //     }
    //
    // White-box trigger (real Posix Os backend, verified against Os/Posix source and
    // empirically on this Linux host):
    //   - Os::File::open(path, OPEN_READ) -> ::open(path, O_RDONLY). Opening a "special"
    //     seekable-less file such as /proc/cpuinfo SUCCEEDS (returns a valid fd).
    //   - Os::File::size() -> position() then ::lseek(fd, 0, SEEK_END). On a /proc file the
    //     initial ::lseek(fd, 0, SEEK_CUR) in position() succeeds (returns 0), but
    //     ::lseek(fd, 0, SEEK_END) FAILS with EINVAL, which errno_to_file_status() maps to
    //     INVALID_ARGUMENT (non-OP_OK) -> TxFileSeekFailed is emitted.
    //
    // Because success==false the code then calls setTxnStatus(FILESTORE_REJECTION) +
    // finishTransaction(), which also emits TxFileTransferFailed. handleNotKeepFile() takes
    // the TX-error branch and only acts on polling-dir files, so /proc/cpuinfo is left
    // untouched. We therefore assert with the specific _SIZE(1) macro, not ASSERT_EVENTS_SIZE.

    // This test relies on a Linux-specific /proc quirk (open O_RDONLY succeeds, but
    // lseek(SEEK_END) fails with EINVAL) to reach the size()-failure branch. That file and
    // behavior do not exist on other platforms.
#ifndef TGT_OS_TYPE_LINUX
    GTEST_SKIP() << "TxFileSeekFailed trigger relies on Linux /proc lseek semantics";
#else
    U8 channelId = 0;
    // /proc/cpuinfo: opens O_RDONLY successfully, but lseek(SEEK_END) fails EINVAL.
    const char* srcFile = "/proc/cpuinfo";
    const char* dstFile = "/ground/tx_seek.bin";
    U32 fileSize = 500;
    U32 sequenceId = 3200;
    U32 localEid = this->component.getLocalEidParam();

    this->clearHistory();

    // Create a Class 2 TX transaction (S2 sender state)
    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_S2,  // Class 2 sender
                                            channelId, srcFile, dstFile, fileSize, sequenceId, TEST_GROUND_EID);
    ASSERT_NE(txn, nullptr) << "Transaction should be created";

    // Wire engine pointer (required for setTxnStatus / finishTransaction on failure)
    txn->m_engine = this->component.m_engine;

    // Set source entity ID (setupTestTransaction doesn't initialize this)
    txn->m_history->src_eid = localEid;

    // Drive the metadata substate so sSubstateSendMetadata() opens the file and calls size()
    txn->m_state_data.send.sub_state = TxSubState::TX_SUB_STATE_METADATA;

    // Ensure the file is not already open so sSubstateSendMetadata() opens it itself
    // (which is where the open(OPEN_READ)+size() sequence lives).
    if (txn->m_fd.isOpen()) {
        txn->m_fd.close();
    }

    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    // Direct substate call: no async message is queued, so do NOT call doDispatch().
    txn->sSubstateSendMetadata();

    // Verify TxFileSeekFailed was emitted (TxFileTransferFailed also fires from
    // finishTransaction, so use the specific _SIZE(1) macro).
    ASSERT_EVENTS_TxFileSeekFailed_SIZE(1);

    // Verify event parameters (status is OS-dependent, so only check class/eid/seq).
    ASSERT_EQ(this->eventHistory_TxFileSeekFailed->at(0).cfdpClass, Cfdp::Class::CLASS_2);
    ASSERT_EQ(this->eventHistory_TxFileSeekFailed->at(0).srcEid, localEid);
    ASSERT_EQ(this->eventHistory_TxFileSeekFailed->at(0).seqNum, sequenceId);
#endif
}

void CfdpManagerTester::testTxSendMetadataFailedEvent() {
    // TxSendMetadataFailed is emitted by sSubstateSendMetadata() only when sendMd() returns
    // ERROR. That status is unreachable for a well-formed MetadataPdu (its
    // getBufferSize() matches toSerialBuffer() byte-for-byte, and buffer exhaustion yields the
    // retry status SEND_PDU_NO_BUF_AVAIL_ERROR, not ERROR). We therefore substitute a
    // SendMdFailEngine whose sendMd() override returns ERROR, driving the real substate through
    // the failure guard. Because success==false, the substate then runs setTxnStatus(
    // FILESTORE_REJECTION) + finishTransaction(), which additionally emits TxFileTransferFailed.

    const char* srcFile = "test/ut/output/tx_send_md_failed.bin";
    const char* dstFile = "/ground/tx_send_md_failed.bin";
    U32 fileSize = 3;
    U32 sequenceId = 4200;
    U32 localEid = this->component.getLocalEidParam();

    // Create a real, non-empty source file so sSubstateSendMetadata() opens it and reaches
    // sendMd() (a missing/zero-length file would divert to TxFileOpenFailed/TxZeroLengthFile).
    Os::File file;
    file.open(srcFile, Os::File::OPEN_CREATE, Os::File::OVERWRITE);
    U8 testData[3] = {1, 2, 3};
    FwSizeType sizeToWrite = 3;
    file.write(testData, sizeToWrite);
    file.close();

    this->clearHistory();

    // Class 1 TX transaction (S1 sender state).
    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_S1, TEST_CHANNEL_ID_0, srcFile, dstFile, fileSize,
                                            sequenceId, TEST_GROUND_EID);
    ASSERT_NE(txn, nullptr) << "Transaction should be created";

    // Set source entity ID (setupTestTransaction doesn't initialize this).
    txn->m_history->src_eid = localEid;

    // Keep the source file so the post-event finishTransaction() -> handleNotKeepFile() does
    // not delete/move it (which could emit FileRemoveFailed/FailKeepFileMove).
    txn->m_keep = Keep::KEEP;

    // Substitute an engine whose sendMd() forces the failure branch. It borrows the real
    // allocator so ~Engine()'s FW_ASSERT(m_allocator != nullptr) is satisfied; all of its
    // m_channels are null, so the destructor cleanup loop is a no-op. m_chan must point at a
    // real channel because finishTransaction() dereferences it.
    SendMdFailEngine failEngine(&this->component);
    failEngine.m_allocator = this->component.m_engine->m_allocator;
    txn->m_engine = &failEngine;
    txn->m_chan = this->component.m_engine->m_channels[TEST_CHANNEL_ID_0];

    // Drive the metadata substate.
    txn->m_state_data.send.sub_state = TxSubState::TX_SUB_STATE_METADATA;
    if (txn->m_fd.isOpen()) {
        txn->m_fd.close();
    }

    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    // Direct substate call: no async message is queued, so do NOT call doDispatch().
    txn->sSubstateSendMetadata();

    // Restore the real engine before the transaction pool slot can be reused.
    txn->m_engine = this->component.m_engine;

    // Verify events: TxSendMetadataFailed from the guard, plus TxFileTransferFailed from the
    // finishTransaction() failure tail.
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_TxSendMetadataFailed_SIZE(1);
    ASSERT_EVENTS_TxFileTransferFailed_SIZE(1);

    // Verify TxSendMetadataFailed parameters.
    ASSERT_EVENTS_TxSendMetadataFailed(0,                     // index
                                       Cfdp::Class::CLASS_1,  // cfdpClass
                                       localEid,              // srcEid
                                       sequenceId             // seqNum
    );

    // Cleanup.
    Os::FileSystem::removeFile(srcFile);
}

// ----------------------------------------------------------------------
// Informational/Diagnostic Events
// ----------------------------------------------------------------------

void CfdpManagerTester::testRxTempFileCreatedEvent() {
    // RxTempFileCreated emitted when temporary file created for Class 2 RX without metadata

    this->clearHistory();

    // Send FileData PDU before Metadata PDU to trigger temp file creation
    U8 testData[32] = {1, 2, 3};
    sendFileDataPdu(TEST_CHANNEL_ID_0, TEST_GROUND_EID, component.getLocalEidParam(), 1000, 0, 32, testData,
                    Cfdp::Class::CLASS_2);
    component.doDispatch();

    // Verify RxTempFileCreated event and its deterministic arguments. The transaction was
    // created through the real receivePdu path (FileData before Metadata), so src_eid is the
    // sender (TEST_GROUND_EID) and seq is the FileData PDU sequence (1000). The filename is a
    // derived temp path (<tmpDir>/<src_eid>:<seq>.tmp), so it is not asserted here.
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_RxTempFileCreated_SIZE(1);
    ASSERT_EQ(Cfdp::Class::CLASS_2, this->eventHistory_RxTempFileCreated->at(0).cfdpClass);
    ASSERT_EQ(static_cast<U32>(TEST_GROUND_EID), this->eventHistory_RxTempFileCreated->at(0).srcEid);
    ASSERT_EQ(1000u, this->eventHistory_RxTempFileCreated->at(0).seqNum);

    // Cleanup temp file (temp file format: <tmpDir>/<src_eid>:<seq_num>.tmp)
    // Will be cleaned up by transaction cleanup
}

void CfdpManagerTester::testDanglingFileHandleClosedEvent() {
    // DanglingFileHandleClosed emitted when a transaction is recycled with its file still
    // open. The event is emitted by Channel::recycleTransaction() (Channel.cpp), NOT by
    // freeTransaction() - freeTransaction() calls txn->reset() which silently closes the
    // file, so it can never observe a dangling handle. recycleTransaction() checks
    // m_fd.isOpen() up front (before the reset in freeTransaction) and logs the event.
    //
    // We use a REAL RX transaction (established via a Metadata PDU) rather than the
    // white-box setupTestTransaction() helper, because recycleTransaction() ->
    // dequeueTransaction() removes the transaction from its queue by q_index and adjusts
    // queue-depth telemetry. Only a genuinely-queued transaction has a valid q_index
    // (QueueId::RX) and allocated chunk list, so the recycle path executes safely.

    const char* testFile = "test/ut/output/dangling.bin";
    U8 channelId = TEST_CHANNEL_ID_0;
    Cfdp::EntityId sourceEid = TEST_GROUND_EID;
    Cfdp::EntityId destEid = this->component.getLocalEidParam();
    Cfdp::TransactionSeq transactionSeq = 1100;
    Cfdp::FileSize fileSize = 100;

    // Create a real file the transaction can hold open
    Os::File file;
    Os::File::Status fileStatus = file.open(testFile, Os::File::OPEN_CREATE, Os::File::OVERWRITE);
    ASSERT_EQ(Os::File::OP_OK, fileStatus);
    U8 data[10] = {1, 2, 3};
    FwSizeType size = 3;
    fileStatus = file.write(data, size);
    ASSERT_EQ(Os::File::OP_OK, fileStatus);
    file.close();

    this->clearHistory();

    // Establish a real RX transaction (placed on QueueId::RX with a valid chunk list)
    this->sendMetadataPdu(channelId, sourceEid, destEid, transactionSeq, fileSize, "/ground/dangling_src.bin", testFile,
                          Cfdp::Class::CLASS_1, 0);
    this->component.doDispatch();

    Transaction* txn = this->findTransaction(channelId, transactionSeq);
    ASSERT_TRUE(txn != nullptr) << "RX transaction should exist";

    // Force a dangling file handle: open the transaction's file and leave it open
    if (txn->m_fd.isOpen()) {
        txn->m_fd.close();
    }
    fileStatus = txn->m_fd.open(testFile, Os::File::OPEN_READ);
    ASSERT_EQ(Os::File::OP_OK, fileStatus);
    ASSERT_TRUE(txn->m_fd.isOpen());

    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    // Recycle the transaction with the file still open -> DanglingFileHandleClosed
    Channel* chan = component.m_engine->m_channels[channelId];
    chan->recycleTransaction(txn);

    // Verify DanglingFileHandleClosed event and its arguments
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_DanglingFileHandleClosed_SIZE(1);
    ASSERT_EVENTS_DanglingFileHandleClosed(0,              // index
                                           channelId,      // channel ID
                                           transactionSeq  // transaction sequence
    );

    // Cleanup
    Os::FileSystem::removeFile(testFile);
}

void CfdpManagerTester::testResetFreedTransactionEvent() {
    // ResetFreedTransaction (DIAGNOSTIC) is emitted when finishTransaction() is called on a
    // transaction that has already been freed. The double-free guard in
    // Engine::finishTransaction() keys off q_index == QueueId::FREE, and
    // Channel::freeTransaction() now tags freed transactions with that queue id.

    // Acquire a transaction and put it into a live sender state.
    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_S1, TEST_CHANNEL_ID_0, "/test/src.bin", "/test/dst.bin",
                                            100, 1200, TEST_GROUND_EID);

    // Free the transaction back onto the FREE list. After the fix this tags q_index == FREE.
    Channel* chan = component.m_engine->m_channels[TEST_CHANNEL_ID_0];
    chan->freeTransaction(txn);
    ASSERT_EQ(QueueId::FREE, txn->m_flags.com.q_index);

    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    // Calling finishTransaction() on the already-freed transaction must trip the double-free
    // guard and emit exactly one ResetFreedTransaction diagnostic (and nothing else).
    component.m_engine->finishTransaction(txn, false);

    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_ResetFreedTransaction_SIZE(1);
}

// ----------------------------------------------------------------------
// RX CRC and Validation Events
// ----------------------------------------------------------------------

void CfdpManagerTester::testRxSeekCrcFailedEvent() {
    // RxSeekCrcFailed emitted when seek fails during CRC calculation
    // Strategy: Use white-box access to set up transaction in CRC calculation state,
    // then delete file to cause seek failure

    U8 channelId = 0;
    Cfdp::EntityId sourceEid = TEST_GROUND_EID;
    Cfdp::TransactionSeq transactionSeq = 2700;
    const char* srcFile = "/ground/crc_seek_fail.bin";
    const char* dstFile = "test/ut/output/crc_seek_fail.bin";

    // File must be larger than RxCrcCalcBytesPerCycle (default 65536) to require multiple CRC ticks
    Cfdp::FileSize fileSize = 70000;

    this->clearHistory();

    // Create test file
    Os::File file;
    Os::File::Status fileStatus = file.open(dstFile, Os::File::OPEN_CREATE, Os::File::OVERWRITE);
    ASSERT_EQ(Os::File::OP_OK, fileStatus);
    U8 testData[1000];
    memset(testData, 0xAB, sizeof(testData));
    for (U32 i = 0; i < fileSize / sizeof(testData); i++) {
        FwSizeType size = sizeof(testData);
        fileStatus = file.write(testData, size);
        ASSERT_EQ(Os::File::OP_OK, fileStatus);
    }
    file.close();

    // Set up a Class 2 RX transaction using setupTestTransaction helper
    Transaction* txn =
        setupTestTransaction(TxnState::TXN_STATE_R2, channelId, srcFile, dstFile, fileSize, transactionSeq, sourceEid);
    // preserve port/tlm history from setup; reset only events
    this->clearEvents();
    ASSERT_TRUE(txn != nullptr) << "Transaction should exist";

    // Set up state for CRC calculation:
    // - Set send_fin flag to true (triggers CRC calculation in r2SubstateSendFin)
    // - Set rx_crc_calc_bytes to non-zero to simulate partial CRC progress
    // - File must exist and be openable
    txn->m_flags.rx.send_fin = true;
    txn->m_flags.rx.md_recv = true;
    txn->m_flags.rx.eof_recv = true;
    txn->m_fsize = fileSize;
    txn->m_state_data.receive.r2.rx_crc_calc_bytes = 65536;  // Simulate first CRC tick completed

    // Close any existing file handle (transaction may have opened for metadata processing)
    if (txn->m_fd.isOpen()) {
        txn->m_fd.close();
    }

    // Open the file in READ mode to simulate CRC calculation state
    fileStatus = txn->m_fd.open(dstFile, Os::File::OPEN_READ);
    ASSERT_EQ(Os::File::OP_OK, fileStatus);
    txn->m_state_data.receive.cached_pos = 0;  // Position mismatch will trigger seek

    // Close the file descriptor to make seek fail
    // (On Unix, deleting an open file keeps the fd valid, so we close it first)
    txn->m_fd.close();

    // Call r2CalcCrcChunk directly - this will try to seek on closed fd and fail
    Cfdp::Status::T status = txn->r2CalcCrcChunk();

    // Verify seek failure was detected
    ASSERT_EQ(Cfdp::Status::ERROR, status);

    // Verify RxSeekCrcFailed event was emitted
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_RxSeekCrcFailed_SIZE(1);
    ASSERT_EVENTS_RxSeekCrcFailed(0, Cfdp::Class::CLASS_2,
                                  txn->m_history->src_eid,  // Use actual src_eid from transaction
                                  transactionSeq,
                                  65536,                        // The offset where seek failed
                                  Os::File::Status::NOT_OPENED  // Closed file descriptor
    );

    // Cleanup
    if (txn->m_fd.isOpen()) {
        txn->m_fd.close();
    }
    Os::FileSystem::removeFile(dstFile);
}

void CfdpManagerTester::testRxReadCrcFailedEvent() {
    // RxReadCrcFailed emitted when read fails during CRC calculation
    // This test verifies that read failures during CRC calculation are properly detected and reported
    const U32 channelId = 0;
    const U32 transactionSeq = 42;
    const U32 sourceEid = 100;
    const char* srcFile = "source_file.bin";
    const char* dstFile = "test/ut/output/crc_read_fail.bin";

    // File must be larger than RxCrcCalcBytesPerCycle (default 65536) to require multiple CRC ticks
    Cfdp::FileSize fileSize = 131072;  // 128KB

    this->clearHistory();

    // Create test file
    Os::File file;
    Os::File::Status fileStatus = file.open(dstFile, Os::File::OPEN_CREATE, Os::File::OVERWRITE);
    ASSERT_EQ(Os::File::OP_OK, fileStatus);
    U8 testData[1000];
    memset(testData, 0xCD, sizeof(testData));
    for (U32 i = 0; i < fileSize / sizeof(testData); i++) {
        FwSizeType size = sizeof(testData);
        fileStatus = file.write(testData, size);
        ASSERT_EQ(Os::File::OP_OK, fileStatus);
    }
    file.close();

    // Set up a Class 2 RX transaction using setupTestTransaction helper
    Transaction* txn =
        setupTestTransaction(TxnState::TXN_STATE_R2, channelId, srcFile, dstFile, fileSize, transactionSeq, sourceEid);
    // preserve port/tlm history from setup; reset only events
    this->clearEvents();
    ASSERT_TRUE(txn != nullptr) << "Transaction should exist";

    // Set up state for CRC calculation:
    // - Set send_fin flag to true (triggers CRC calculation in r2SubstateSendFin)
    // - Set rx_crc_calc_bytes to non-zero to simulate partial CRC progress
    // - Set cached_pos equal to rx_crc_calc_bytes to skip seek and proceed to read
    txn->m_flags.rx.send_fin = true;
    txn->m_flags.rx.md_recv = true;
    txn->m_flags.rx.eof_recv = true;
    txn->m_fsize = fileSize;
    txn->m_state_data.receive.r2.rx_crc_calc_bytes = 65536;  // Simulate first CRC tick completed
    txn->m_state_data.receive.cached_pos = 65536;            // Match rx_crc_calc_bytes to skip seek

    // Close any existing file handle (transaction may have opened for metadata processing)
    if (txn->m_fd.isOpen()) {
        txn->m_fd.close();
    }

    // Open the file in READ mode to simulate CRC calculation state
    fileStatus = txn->m_fd.open(dstFile, Os::File::OPEN_READ);
    ASSERT_EQ(Os::File::OP_OK, fileStatus);

    // Close the file descriptor to make read fail
    // Since cached_pos == rx_crc_calc_bytes, seek will be skipped and read will execute on closed fd
    txn->m_fd.close();

    // Call r2CalcCrcChunk directly - this will try to read on closed fd and fail
    Cfdp::Status::T status = txn->r2CalcCrcChunk();

    // Verify read failure was detected
    ASSERT_EQ(Cfdp::Status::ERROR, status);

    // Verify RxReadCrcFailed event was emitted
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_RxReadCrcFailed_SIZE(1);
    ASSERT_EVENTS_RxReadCrcFailed(0, Cfdp::Class::CLASS_2,
                                  txn->m_history->src_eid,  // Use actual src_eid from transaction
                                  transactionSeq,
                                  R2CrcChunkSize,  // Expected read size (CRC chunk buffer size, 1024)
                                  0                // Actual read size (read failed, returns 0)
    );

    // Cleanup
    if (txn->m_fd.isOpen()) {
        txn->m_fd.close();
    }
    Os::FileSystem::removeFile(dstFile);
}

// ----------------------------------------------------------------------
// Port and Command Input Validation
// ----------------------------------------------------------------------

void CfdpManagerTester::testUnsupportedSendFileArgumentsEvent() {
    // UnsupportedSendFileArguments emitted when fileIn port called with non-zero offset/length

    this->clearHistory();

    // Create a simple test file first
    const char* testFile = "test/ut/output/unsupported_args_test.bin";
    Os::File file;
    file.open(testFile, Os::File::OPEN_CREATE);
    U8 data[10] = {1, 2, 3};
    FwSizeType size = 3;
    file.write(data, size);
    file.close();

    // Invoke fileIn with non-zero offset (unsupported)
    Fw::String source(testFile);
    Fw::String dest("/dest/test.bin");

    // Call with offset=100, length=50 (unsupported)
    // fileIn is a guarded (synchronous) port: the handler runs inline and emits the
    // event immediately. Do NOT call doDispatch() here - it would block forever on the
    // active component's empty message queue.
    invoke_to_fileIn(0, source, dest, 100, 50);

    // Verify UnsupportedSendFileArguments event and its arguments (offset=100, length=50)
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_UnsupportedSendFileArguments_SIZE(1);
    ASSERT_EVENTS_UnsupportedSendFileArguments(0,    // index
                                               100,  // offset
                                               50    // length
    );

    // Cleanup
    Os::FileSystem::removeFile(testFile);
}

void CfdpManagerTester::testSendFileInitiateFailEvent() {
    // SendFileInitiateFail emitted when engine txFile() returns error.
    //
    // txFile() does NOT validate that the source file exists (a nonexistent file is
    // detected later, during a TX tick, as TxFileOpenFailed). The only path that makes
    // txFile() return ERROR is transaction-slot exhaustion, so drive that: fill the
    // channel's commanded-TX slots, then invoke the fileIn port. The port only enqueues
    // the request; draining the queue on the active thread runs txFile() and maps its
    // error to SendFileInitiateFail (see CfdpManager::drainFileInQueue).

    // Fill the commanded-TX slots on the default fileIn channel so the next txFile() fails.
    Fw::ParamValid valid;
    U8 channelId = this->component.paramGet_FileInDefaultChannel(valid);
    Channel* chan = this->component.m_engine->m_channels[channelId];
    FW_ASSERT(chan != nullptr);
    chan->m_numCmdTx = MaxCommandedPlaybackFilesPerChan;

    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    Fw::String source("test/ut/output/send_file_initiate_fail.bin");
    Fw::String dest("/dest/test.bin");

    // fileIn is a guarded (synchronous) port: the handler runs inline and only enqueues the
    // request, returning STATUS_OK. Do NOT call doDispatch() here - it would block forever on
    // the active component's empty message queue. Draining the queue runs txFile() and emits
    // the failure event.
    Svc::SendFileResponse response = invoke_to_fileIn(0, source, dest, 0, 0);
    ASSERT_EQ(Svc::SendFileStatus::STATUS_OK, response.get_status()) << "Request should be accepted for processing";
    this->component.drainFileInQueue();

    // Verify SendFileInitiateFail event and its argument (the source filename).
    // txFile()'s slot-exhaustion path also emits MaxTxTransactionsReached (Engine.cpp),
    // so the deterministic total is 2 (MaxTxTransactionsReached + SendFileInitiateFail).
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_SendFileInitiateFail_SIZE(1);
    ASSERT_EVENTS_SendFileInitiateFail(0,               // index
                                       source.toChar()  // source file that failed to send
    );
}

void CfdpManagerTester::testInvalidChannelPollEvent() {
    // InvalidChannelPoll emitted when poll command with invalid index

    this->clearHistory();

    // Send PollDirectory with pollIndex out of range
    U8 invalidPollIndex = 255;  // Guaranteed to be >= MaxPollingDirPerChan
    sendCmd_PollDirectory(0, 0, TEST_CHANNEL_ID_0, invalidPollIndex, TEST_GROUND_EID, Cfdp::Class::CLASS_1, 0, 10,
                          Fw::CmdStringArg("test/ut/output"), Fw::CmdStringArg("/dest"));
    component.doDispatch();

    // Verify InvalidChannelPoll event and its arguments
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_InvalidChannelPoll_SIZE(1);
    ASSERT_EVENTS_InvalidChannelPoll(0,                    // index
                                     invalidPollIndex,     // requested poll ID
                                     MaxPollingDirPerChan  // maximum poll ID
    );
}

void CfdpManagerTester::testChunklistUnavailableEvent() {
    // ChunklistUnavailable emitted when all RX chunklists exhausted but transaction slots remain
    // Strategy: Use white-box access to manually exhaust all RX chunklists by allocating them
    // directly, then send a FileData PDU which will get a free transaction but fail at chunklist allocation

    U8 channelId = 0;
    Cfdp::EntityId sourceEid = TEST_GROUND_EID;
    Cfdp::EntityId destEid = this->component.getLocalEidParam();

    this->clearHistory();

    // White-box: Get direct access to channel
    Channel* chan = this->component.m_engine->m_channels[channelId];
    ASSERT_NE(chan, nullptr);

    // White-box: Manually exhaust all RX chunklists by allocating them directly
    // There are CFDP_NUM_TRANSACTIONS_PER_CHANNEL RX chunklists per channel
    // We allocate them but don't use them, leaving transaction slots available
    CfdpChunkWrapper* exhaustedChunks[CFDP_NUM_TRANSACTIONS_PER_CHANNEL];
    for (U32 i = 0; i < CFDP_NUM_TRANSACTIONS_PER_CHANNEL; i++) {
        exhaustedChunks[i] = chan->findUnusedChunks(Direction::DIRECTION_RX);
        ASSERT_NE(exhaustedChunks[i], nullptr) << "Failed to allocate RX chunklist " << i;
    }

    // Verify no more RX chunklists available
    CfdpChunkWrapper* shouldBeNull = chan->findUnusedChunks(Direction::DIRECTION_RX);
    ASSERT_EQ(shouldBeNull, nullptr);

    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    // Send FileData PDU for a new transaction
    // Engine::receivePdu() will call startRxTransaction() which succeeds (transaction slots available)
    // Engine::recvInit() will attempt to allocate RX chunklist at line 506 but fail
    // ChunklistUnavailable event emitted at line 509
    U8 testData[] = {0x01, 0x02, 0x03, 0x04};
    this->sendFileDataPdu(channelId, sourceEid, destEid,
                          9999,  // New transaction sequence
                          0,     // offset
                          sizeof(testData), testData, Cfdp::Class::CLASS_2);
    this->component.doDispatch();

    // Verify ChunklistUnavailable event and its argument. The transaction never left INIT,
    // so no completion event is emitted and the slot is released immediately.
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_ChunklistUnavailable_SIZE(1);
    ASSERT_EVENTS_ChunklistUnavailable(0,    // index
                                       9999  // abandoned transaction sequence
    );
    ASSERT_EVENTS_RxFileTransferCompleted_SIZE(0);
    ASSERT_EQ(nullptr, this->findTransaction(0, 9999));
    ASSERT_EQ(0u, chan->getNumRx());

    // Note: No cleanup needed - chunklists remain allocated but test isolation
    // handles component teardown
}

void CfdpManagerTester::testFailKeepFileMoveEvent() {
    // FailKeepFileMove emitted when file move to keep directory fails after TX
    // Strategy: Create TX transaction via setupTestTransaction, set invalid move directory,
    // call handleNotKeepFile()

    U8 channelId = 0;
    const char* srcFile = "test/ut/output/move_test_src.bin";
    const char* dstFile = "/ground/move_test_dst.bin";

    // Step 1: Create source file for TX transaction
    // Tests run from fprime root, so use Svc-relative path
    Os::File testFile;
    Os::File::Status fileOpenStatus = testFile.open(srcFile, Os::File::OPEN_CREATE, Os::File::OVERWRITE);
    ASSERT_EQ(Os::File::OP_OK, fileOpenStatus) << "Failed to create test file " << srcFile;

    U8 testData[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    FwSizeType sizeWritten = 0;
    Os::File::Status fileWriteStatus = testFile.write(testData, sizeWritten, Os::File::WAIT);
    ASSERT_EQ(Os::File::OP_OK, fileWriteStatus);
    testFile.close();

    // Step 2: Setup TX transaction using white-box helper
    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_S1,  // Class 1 sender
                                            channelId, srcFile, dstFile,
                                            10,              // File size
                                            4000,            // Transaction sequence
                                            TEST_GROUND_EID  // Peer
    );

    ASSERT_TRUE(txn != nullptr) << "Transaction should exist";

    // Step 3: Configure transaction internals for handleNotKeepFile
    txn->m_engine = component.m_engine;
    txn->m_chan = component.m_engine->m_channels[channelId];
    txn->m_keep = Cfdp::Keep::DELETE;  // Must be DELETE to trigger handleNotKeepFile logic
    // Note: txn_stat doesn't need explicit setting - TxnStatusIsError checks will pass
    // for default state

    // Step 4: Try to set move directory parameter using paramSet
    Cfdp::ChannelArrayParams channelConfig;

    // Initialize channel 0 parameters with defaults
    Cfdp::ChannelParams& params = channelConfig[channelId];
    params.set_ack_limit(2);
    params.set_nack_limit(3);
    params.set_ack_timer(5000);
    params.set_inactivity_timer(30000);
    params.set_dequeue_enabled(Fw::Enabled::ENABLED);

    // Use Fw::String for string parameters
    Fw::String invalidMoveDir("/nonexistent/protected/move/directory");
    Fw::String tmpDir("test/ut/output/tmp");
    Fw::String failDir("test/ut/output/fail");

    params.set_move_dir(invalidMoveDir);
    params.set_max_outgoing_pdus_per_cycle(10);
    params.set_tmp_dir(tmpDir);
    params.set_fail_dir(failDir);

    // Stage the parameter value in the tester, then send it to the component.
    // paramSet_ only stages the value in the tester; paramSend_ invokes the
    // component's PRM_SET command handler over the cmdIn port. Parameter SET
    // opcodes are dispatched SYNCHRONOUSLY in cmdIn_handlerBase (unlike async
    // commands such as SendFile, which queue for doDispatch()), so the
    // component's OWN parameter storage (m_ChannelConfig) is updated inline.
    // No doDispatch() is needed here -- calling it would block on an empty
    // message queue.
    this->paramSet_ChannelConfig(channelConfig, Fw::ParamValid::VALID);
    this->paramSend_ChannelConfig(0, 0);

    // Verify move directory propagated to the component's own storage.
    Fw::String moveDir = component.getMoveDirParam(channelId);
    ASSERT_GT(moveDir.length(), 0u)
        << "move_dir parameter should have propagated to the component via paramSend + doDispatch";

    // Step 5: Clear event history and call handleNotKeepFile directly
    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    component.m_engine->handleNotKeepFile(txn);

    // Step 6: Assert FailKeepFileMove event and its filename arguments. The status field is an
    // OS-dependent file-op code, so only srcFile and moveDir are asserted.
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_FailKeepFileMove_SIZE(1);
    ASSERT_STREQ(srcFile, this->eventHistory_FailKeepFileMove->at(0).srcFile.toChar());
    ASSERT_STREQ(invalidMoveDir.toChar(), this->eventHistory_FailKeepFileMove->at(0).moveDir.toChar());

    // Step 7: Cleanup test file
    Os::FileSystem::removeFile(srcFile);
}

void CfdpManagerTester::testFailPduSerializationEvent() {
    // FailPduSerialization emitted when PDU serialization fails
    // Strategy: Create PDU that reports smaller size than it actually needs

    // Setup: Create minimal Class 2 sender transaction
    const U32 testSequenceId = 42;
    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_S2,  // Class 2 sender
                                            TEST_CHANNEL_ID_0,       // Channel 0
                                            "src.txt",               // Source file
                                            "dst.txt",               // Dest file
                                            1000,                    // File size
                                            testSequenceId,
                                            TEST_GROUND_EID  // Peer entity ID
    );
    ASSERT_NE(txn, nullptr);

    // Create test PDU that lies about its size
    // Report 20 bytes but actually try to write 100 bytes
    // This simulates a bug in PDU size calculation
    const U32 reportedSize = 20;
    const U32 actualSize = 100;
    OversizedTestPdu oversizedPdu(reportedSize, actualSize);

    // Clear event history before test
    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    // Execute: Call serializeAndSendPdu
    // - getPduBuffer will allocate 20 bytes (based on reportedSize)
    // - serializeTo will try to write 100 bytes
    // - Serialization will fail with FW_SERIALIZE_NO_ROOM_LEFT
    // - FailPduSerialization event should be emitted
    Cfdp::Status::T status = component.m_engine->serializeAndSendPdu(txn, oversizedPdu);

    // Verify: Serialization should fail
    ASSERT_EQ(Cfdp::Status::ERROR, status);

    // Verify: FailPduSerialization event was emitted with correct parameters
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_FailPduSerialization_SIZE(1);
    ASSERT_EVENTS_FailPduSerialization(0,                                               // Event index
                                       TEST_CHANNEL_ID_0,                               // Channel ID
                                       Cfdp::PduTypeEnum::ACKNOWLEDGMENT,               // PDU type
                                       static_cast<I32>(Fw::FW_SERIALIZE_NO_ROOM_LEFT)  // Serialize status
    );
}

void CfdpManagerTester::testFailPollFileMoveEvent() {
    // FailPollFileMove emitted when a source file that lives in a registered polling
    // directory fails to move to the channel's fail directory after an errored TX.
    //
    // Path exercised in Engine::handleNotKeepFile():
    //   dir == DIRECTION_TX && TxnStatusIsError(txn_stat) && isPollingDir(src, chan)
    //   -> failDir = getFailDirParam(chan); if (failDir.length() > 0)
    //      -> Os::FileSystem::moveFile(src, failDir) fails -> log_WARNING_LO_FailPollFileMove
    //
    // isPollingDir() compares the directory portion of the source filename (everything
    // before the last '/') against each channel PollDir::srcDir slot. We register a
    // slot by writing directly to the channel's CfdpPollDir via getPollDir() (friend
    // access), setting srcDir to the exact directory portion of our source file.

// Skip test if running as root, since root bypasses Unix permission checks and can
// create the default fail_dir ("/fail") at the filesystem root, making moveFile() succeed.
#if defined(__linux__) || defined(__unix__) || defined(__APPLE__)
    if (getuid() == 0) {
        GTEST_SKIP() << "Test skipped when running as root (permission checks are bypassed)";
    }
#endif

    U8 channelId = 0;
    const char* srcDirPath = "test/ut/output";
    const char* srcFile = "test/ut/output/poll_move_test.bin";
    const char* dstFile = "/ground/poll_move_dst.bin";

    this->clearHistory();

    // Step 1: Create a real source file (CWD is the component dir)
    Os::File testFile;
    Os::File::Status fileOpenStatus = testFile.open(srcFile, Os::File::OPEN_CREATE, Os::File::OVERWRITE);
    ASSERT_EQ(Os::File::OP_OK, fileOpenStatus) << "Failed to create test file " << srcFile;
    U8 testData[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    FwSizeType sizeWritten = sizeof(testData);
    Os::File::Status fileWriteStatus = testFile.write(testData, sizeWritten, Os::File::WAIT);
    ASSERT_EQ(Os::File::OP_OK, fileWriteStatus);
    testFile.close();

    // Step 2: Set up a TX transaction (Class 1 sender)
    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_S1,  // Class 1 sender
                                            channelId, srcFile, dstFile,
                                            10,              // File size
                                            4100,            // Transaction sequence
                                            TEST_GROUND_EID  // Peer
    );
    ASSERT_TRUE(txn != nullptr) << "Transaction should exist";

    // Step 3: Configure transaction internals for handleNotKeepFile
    txn->m_engine = component.m_engine;
    txn->m_chan = component.m_engine->m_channels[channelId];
    txn->m_keep = Cfdp::Keep::DELETE;  // DELETE selects the move/delete path
    // setupTestTransaction already sets history->dir = DIRECTION_TX; assert to be explicit
    ASSERT_EQ(Direction::DIRECTION_TX, txn->m_history->dir);

    // Step 4: Put the transaction into an error state so TxnStatusIsError() is true.
    // TxnStatusIsError returns (txn_stat > TXN_STATUS_NO_ERROR); PROTOCOL_ERROR (16) qualifies.
    txn->m_history->txn_stat = TxnStatus::TXN_STATUS_PROTOCOL_ERROR;

    // Step 5: Register a polling-dir slot so isPollingDir(src, chan) matches.
    // Write srcDir directly on the channel's first CfdpPollDir slot (friend access).
    Channel* chan = component.m_engine->m_channels[channelId];
    ASSERT_NE(chan, nullptr);
    CfdpPollDir* pd = chan->getPollDir(0);
    ASSERT_NE(pd, nullptr);
    pd->srcDir = Fw::String(srcDirPath);  // exact directory portion of srcFile
    ASSERT_TRUE(component.m_engine->isPollingDir(txn->m_history->fnames.src_filename, channelId))
        << "isPollingDir should match the registered polling-dir slot";

    // Step 6: The fail_dir parameter default ("/fail") is non-empty; the target directory
    // does not exist so Os::FileSystem::moveFile() will fail, triggering the event.
    Fw::String failDir = component.getFailDirParam(channelId);
    ASSERT_GT(failDir.length(), 0u) << "fail_dir default must be non-empty";

    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    // Step 7: Direct engine call (nothing queued -> no doDispatch)
    component.m_engine->handleNotKeepFile(txn);

    // Step 8: Assert the FailPollFileMove event and its filename arguments.
    // (moveFile status is OS-dependent, so only srcFile and failDir are asserted.)
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_FailPollFileMove_SIZE(1);
    ASSERT_STREQ(srcFile, this->eventHistory_FailPollFileMove->at(0).srcFile.toChar());
    ASSERT_STREQ(failDir.toChar(), this->eventHistory_FailPollFileMove->at(0).failDir.toChar());

    // Cleanup: the move failed so the source file remains
    Os::FileSystem::removeFile(srcFile);
}

// Helper for the keep/fail directory tests: create a 10-byte source file
static void createKeepTestFile(const char* srcFile) {
    Os::File testFile;
    Os::File::Status fileOpenStatus = testFile.open(srcFile, Os::File::OPEN_CREATE, Os::File::OVERWRITE);
    ASSERT_EQ(Os::File::OP_OK, fileOpenStatus) << "Failed to create test file " << srcFile;
    U8 testData[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    FwSizeType sizeWritten = sizeof(testData);
    Os::File::Status fileWriteStatus = testFile.write(testData, sizeWritten, Os::File::WAIT);
    ASSERT_EQ(Os::File::OP_OK, fileWriteStatus);
    testFile.close();
}

void CfdpManagerTester::setKeepDirectoryParams(U8 channelId, const char* moveDir, const char* failDir) {
    Cfdp::ChannelArrayParams channelConfig;
    Cfdp::ChannelParams& params = channelConfig[channelId];
    params.set_ack_limit(2);
    params.set_nack_limit(3);
    params.set_ack_timer(5000);
    params.set_inactivity_timer(30000);
    params.set_dequeue_enabled(Fw::Enabled::ENABLED);
    params.set_move_dir(Fw::String(moveDir));
    params.set_max_outgoing_pdus_per_cycle(10);
    params.set_tmp_dir(Fw::String("test/ut/output/tmp"));
    params.set_fail_dir(Fw::String(failDir));
    // PRM_SET is dispatched synchronously in cmdIn_handlerBase (see testFailKeepFileMoveEvent)
    this->paramSet_ChannelConfig(channelConfig, Fw::ParamValid::VALID);
    this->paramSend_ChannelConfig(0, 0);
    ASSERT_STREQ(moveDir, component.getMoveDirParam(channelId).toChar());
    ASSERT_STREQ(failDir, component.getFailDirParam(channelId).toChar());
}

void CfdpManagerTester::testKeepFileMoveToDirectory() {
    // After a successful TX with keep == DELETE and a non-empty move_dir, the source file
    // must be moved to <move_dir>/<basename>, not to the path named by move_dir itself.
    U8 channelId = 0;
    const char* moveDirPath = "test/ut/output/keep_move_dir";
    const char* srcFile = "test/ut/output/keep_move_src.bin";
    const char* dstFile = "/ground/keep_move_dst.bin";
    const char* expectedDest = "test/ut/output/keep_move_dir/keep_move_src.bin";

    ASSERT_EQ(Os::FileSystem::OP_OK, Os::FileSystem::createDirectory(moveDirPath));
    Os::FileSystem::removeFile(expectedDest);  // stale output from a previous run
    createKeepTestFile(srcFile);

    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_S1,  // Class 1 sender
                                            channelId, srcFile, dstFile,
                                            10,              // File size
                                            4200,            // Transaction sequence
                                            TEST_GROUND_EID  // Peer
    );
    ASSERT_TRUE(txn != nullptr) << "Transaction should exist";
    txn->m_engine = component.m_engine;
    txn->m_chan = component.m_engine->m_channels[channelId];
    txn->m_keep = Cfdp::Keep::DELETE;
    txn->m_history->txn_stat = TxnStatus::TXN_STATUS_NO_ERROR;  // successful transfer

    this->setKeepDirectoryParams(channelId, moveDirPath, "test/ut/output/fail");
    this->clearEvents();

    component.m_engine->handleNotKeepFile(txn);

    // The move succeeded: no warning event, source gone, file archived under move_dir
    ASSERT_EVENTS_SIZE(0);
    ASSERT_FALSE(Os::FileSystem::exists(srcFile)) << "source file should have been moved";
    ASSERT_TRUE(Os::FileSystem::exists(expectedDest)) << "file should be at <move_dir>/<basename>";
    ASSERT_TRUE(Os::FileSystem::exists(moveDirPath)) << "move_dir must still be a directory";

    // Cleanup
    Os::FileSystem::removeFile(expectedDest);
    Os::FileSystem::removeDirectory(moveDirPath);
}

void CfdpManagerTester::testPollFileMoveToDirectory() {
    // After a failed TX of a polled-directory file with a non-empty fail_dir, the source
    // file must be moved to <fail_dir>/<basename>.
    U8 channelId = 0;
    const char* srcDirPath = "test/ut/output";
    const char* failDirPath = "test/ut/output/poll_fail_dir";
    const char* srcFile = "test/ut/output/poll_fail_src.bin";
    const char* dstFile = "/ground/poll_fail_dst.bin";
    const char* expectedDest = "test/ut/output/poll_fail_dir/poll_fail_src.bin";

    ASSERT_EQ(Os::FileSystem::OP_OK, Os::FileSystem::createDirectory(failDirPath));
    Os::FileSystem::removeFile(expectedDest);  // stale output from a previous run
    createKeepTestFile(srcFile);

    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_S1,  // Class 1 sender
                                            channelId, srcFile, dstFile,
                                            10,              // File size
                                            4300,            // Transaction sequence
                                            TEST_GROUND_EID  // Peer
    );
    ASSERT_TRUE(txn != nullptr) << "Transaction should exist";
    txn->m_engine = component.m_engine;
    txn->m_chan = component.m_engine->m_channels[channelId];
    txn->m_keep = Cfdp::Keep::DELETE;
    txn->m_history->txn_stat = TxnStatus::TXN_STATUS_PROTOCOL_ERROR;  // failed transfer

    // Register the source directory as a polling directory (see testFailPollFileMoveEvent)
    Channel* chan = component.m_engine->m_channels[channelId];
    ASSERT_NE(chan, nullptr);
    CfdpPollDir* pd = chan->getPollDir(0);
    ASSERT_NE(pd, nullptr);
    pd->srcDir = Fw::String(srcDirPath);
    ASSERT_TRUE(component.m_engine->isPollingDir(txn->m_history->fnames.src_filename, channelId));

    this->setKeepDirectoryParams(channelId, "", failDirPath);
    this->clearEvents();

    component.m_engine->handleNotKeepFile(txn);

    ASSERT_EVENTS_SIZE(0);
    ASSERT_FALSE(Os::FileSystem::exists(srcFile)) << "source file should have been moved";
    ASSERT_TRUE(Os::FileSystem::exists(expectedDest)) << "file should be at <fail_dir>/<basename>";

    // Cleanup
    Os::FileSystem::removeFile(expectedDest);
    Os::FileSystem::removeDirectory(failDirPath);
}

void CfdpManagerTester::testKeepFileMoveOverlongPath() {
    // When <move_dir>/<basename> does not fit in the path string, the move is reported as
    // failed (FailKeepFileMove) and the source file is deleted, as for any failed move.
    U8 channelId = 0;
    const char* dstFile = "/ground/keep_overlong_dst.bin";

    // Source file with a long base name (still within MaxFilePathSize)
    char srcFile[Cfdp::MaxFilePathSize] = "test/ut/output/";
    for (FwSizeType i = strlen(srcFile); i < sizeof(srcFile) - 5; ++i) {
        srcFile[i] = 'f';
    }
    (void)strncpy(&srcFile[sizeof(srcFile) - 5], ".bin", 5);

    // Longest directory the parameter can hold; joined with the basename it overflows Fw::String
    char longDir[Cfdp::MaxFilePathSize] = {0};
    longDir[0] = '/';
    for (FwSizeType i = 1; i < sizeof(longDir) - 1; ++i) {
        longDir[i] = 'd';
    }
    Fw::String probe;
    ASSERT_NE(Fw::FormatStatus::SUCCESS, probe.format("%s/%s", longDir, srcFile))
        << "test precondition: joined path must not fit in Fw::String";

    createKeepTestFile(srcFile);

    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_S1,  // Class 1 sender
                                            channelId, srcFile, dstFile,
                                            10,              // File size
                                            4400,            // Transaction sequence
                                            TEST_GROUND_EID  // Peer
    );
    ASSERT_TRUE(txn != nullptr) << "Transaction should exist";
    txn->m_engine = component.m_engine;
    txn->m_chan = component.m_engine->m_channels[channelId];
    txn->m_keep = Cfdp::Keep::DELETE;

    this->setKeepDirectoryParams(channelId, longDir, "test/ut/output/fail");
    this->clearEvents();

    component.m_engine->handleNotKeepFile(txn);

    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_FailKeepFileMove_SIZE(1);
    ASSERT_STREQ(srcFile, this->eventHistory_FailKeepFileMove->at(0).srcFile.toChar());
    ASSERT_STREQ(longDir, this->eventHistory_FailKeepFileMove->at(0).moveDir.toChar());
    ASSERT_EQ(static_cast<I32>(Os::FileSystem::INVALID_PATH), this->eventHistory_FailKeepFileMove->at(0).status);
    ASSERT_FALSE(Os::FileSystem::exists(srcFile)) << "source file is deleted when the move fails";
}

void CfdpManagerTester::testFileDataSegmentMetadataEvent() {
    // FileDataSegmentMetadata emitted when a received FileData PDU has the (unsupported)
    // segment-metadata flag set. Engine::recvFd() checks header.hasSegmentMetadata() and,
    // if set, logs FileDataSegmentMetadata, marks the transaction PROTOCOL_ERROR, increments
    // recv errors, and returns ERROR.
    //
    // There is no public setter for the segment-metadata flag and the tester is not a friend
    // of PduHeader/FileDataPdu. Strategy (direct recvFd call):
    //   1. Establish a real RX transaction via a Metadata PDU so recvFd has a valid txn.
    //   2. Build a valid FileDataPdu and serialize it to a raw buffer (no packet-descriptor
    //      prefix - the descriptor is only used on the dataIn path).
    //   3. Flip bit 3 (0x08) of the header's eidTsnLengths byte. In the serialized PDU the
    //      fixed header layout is: byte 0 = flags, bytes 1-2 = PDU data length, byte 3 =
    //      eidTsnLengths (see Types/PduHeader.cpp serialize routine). So the segment-metadata
    //      bit lives at absolute offset 3.
    //   4. Deserialize the modified buffer back into a fresh FileDataPdu (header now reports
    //      hasSegmentMetadata() == true; body still parses because the flag consumes no bytes).
    //   5. Call component.m_engine->recvFd(txn, fd2) and assert the event.

    U8 channelId = 0;
    Cfdp::EntityId sourceEid = TEST_GROUND_EID;
    Cfdp::EntityId destEid = this->component.getLocalEidParam();
    Cfdp::TransactionSeq transactionSeq = 2800;
    const char* srcFile = "/ground/segmeta_test.bin";
    const char* dstFile = "test/ut/output/segmeta_test.bin";
    Cfdp::FileSize fileSize = 100;

    this->clearHistory();

    // Step 1: Establish an RX transaction with a Metadata PDU
    this->sendMetadataPdu(channelId, sourceEid, destEid, transactionSeq, fileSize, srcFile, dstFile,
                          Cfdp::Class::CLASS_1, 0);
    this->component.doDispatch();

    Transaction* txn = this->findTransaction(channelId, transactionSeq);
    ASSERT_TRUE(txn != nullptr) << "RX transaction should exist";

    // Step 2: Build a valid FileData PDU
    Cfdp::FileDataPdu fileDataPdu;
    U8 testData[20] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    fileDataPdu.initialize(Cfdp::PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_1, sourceEid,
                           transactionSeq, destEid, 0, 10, testData);  // offset, dataSize, data

    // Step 3: Serialize it into a raw buffer (NO packet-descriptor prefix)
    U32 pduSize = fileDataPdu.getBufferSize();
    U8 rawBuffer[300];
    Fw::SerialBuffer sb(rawBuffer, sizeof(rawBuffer));
    Fw::SerializeStatus serStatus = fileDataPdu.serializeTo(sb);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, serStatus);

    // Step 4: Set the segment-metadata flag (bit 3, 0x08) in the eidTsnLengths byte,
    // which is at absolute offset 3 within the serialized PDU.
    const U32 EID_TSN_LENGTHS_OFFSET = 3;
    rawBuffer[EID_TSN_LENGTHS_OFFSET] = static_cast<U8>(rawBuffer[EID_TSN_LENGTHS_OFFSET] | 0x08U);

    // Step 5: Deserialize the modified buffer into a fresh FileDataPdu.
    // setBuffLen marks the buffer as holding pduSize bytes of valid data so the
    // deserializer knows how much is available (same pattern used in Engine.cpp).
    Fw::SerialBuffer in(rawBuffer, sizeof(rawBuffer));
    in.setBuffLen(pduSize);

    Cfdp::FileDataPdu fd2;
    Fw::SerializeStatus deserStatus = fd2.deserializeFrom(in);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, deserStatus);

    // Sanity check: the flag round-tripped
    ASSERT_TRUE(fd2.asHeader().hasSegmentMetadata())
        << "Modified FileData PDU header should report segment metadata present";

    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    // Step 6: Call recvFd directly - should log the event and return ERROR
    Cfdp::Status::T st = this->component.m_engine->recvFd(txn, fd2);

    // Verify FileDataSegmentMetadata event was emitted and ERROR returned
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_FileDataSegmentMetadata_SIZE(1);
    ASSERT_EQ(Cfdp::Status::ERROR, st);

    // Cleanup
    Os::FileSystem::removeFile(dstFile);
}

void CfdpManagerTester::testPlaybackDirReadFailedEvent() {
    // PlaybackDirReadFailed emitted when directory read fails during a playback scan.
    //
    // Strategy (white-box, no OS mocking): Initiate a REAL playback so a slot opens the
    // directory successfully (playbackDir -> playbackDirInitiate -> pb->dir.open()). Then
    // close the underlying directory handle (pb->dir.close()) WITHOUT clearing pb->diropen
    // or pb->busy. On the next 1Hz cycle the engine drives
    //   run1Hz -> Engine::cycle() -> Channel::processPlaybackDirectories()
    //          -> Channel::processPlaybackDirectory()
    // which, with pending_file empty, calls pb->dir.read(). Because m_is_open is now false,
    // Os::Directory::read() returns NOT_OPENED (!= OP_OK and != NO_MORE_FILES), so the code
    // logs PlaybackDirReadFailed and tears the playback down.

    U8 channelId = TEST_CHANNEL_ID_0;
    Fw::String srcDir("test/ut/output");  // real, existing directory (CWD = component dir)
    Fw::String dstDir("/dest");

    this->clearHistory();

    // Initiate a real playback: opens the directory successfully and marks the slot busy.
    Cfdp::Status::T status = this->component.m_engine->playbackDir(srcDir, dstDir, Cfdp::Class::CLASS_1,
                                                                   Cfdp::Keep::DELETE, channelId, 0, TEST_GROUND_EID);
    ASSERT_EQ(status, Cfdp::Status::SUCCESS) << "playbackDir should succeed and open the directory";

    // Locate the busy playback slot that just opened the directory (index 0 expected).
    Channel* chan = this->component.m_engine->m_channels[channelId];
    ASSERT_NE(chan, nullptr);

    Playback* pb = nullptr;
    for (U32 i = 0; i < MaxCommandedPlaybackDirectoriesPerChan; ++i) {
        Playback* candidate = chan->getPlayback(i);
        if (candidate->busy && candidate->diropen) {
            pb = candidate;
            break;
        }
    }
    ASSERT_NE(pb, nullptr) << "An opened playback slot should exist";
    ASSERT_TRUE(pb->dir.isOpen()) << "Playback directory handle should be open";

    // White-box trick: close the directory handle so the next read() fails with NOT_OPENED,
    // but leave diropen/busy set so the scan still attempts the read.
    pb->dir.close();
    ASSERT_FALSE(pb->dir.isOpen());
    ASSERT_TRUE(pb->diropen) << "diropen must remain set so the scan attempts a read";

    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    // Drive the 1Hz cycle that runs processPlaybackDirectory -> pb->dir.read() (fails).
    this->invoke_to_run1Hz(0, 0);
    this->component.doDispatch();

    // Verify PlaybackDirReadFailed event and its directory argument (the playback source dir).
    // The status field is an OS-dependent directory-op code, so only the directory is asserted.
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PlaybackDirReadFailed_SIZE(1);
    ASSERT_STREQ(srcDir.toChar(), this->eventHistory_PlaybackDirReadFailed->at(0).directory.toChar());
}

void CfdpManagerTester::testPlaybackDirSlotUnavailableEvent() {
    // PlaybackDirSlotUnavailable emitted when all playback slots exhausted
    // Strategy: Fill all MaxCommandedPlaybackDirectoriesPerChan
    // playback slots with successful playbackDir() calls (each consumes a slot
    // by opening a real directory), then attempt one more which must fail.

    U8 channelId = TEST_CHANNEL_ID_0;
    Fw::String srcDir("test/ut/output");  // real, existing directory (CWD = component dir)
    Fw::String dstDir("/dest");

    this->clearHistory();

    // Consume every playback slot on the channel. Each call opens the real
    // directory successfully, setting pb->busy = true for that slot.
    for (U32 i = 0; i < MaxCommandedPlaybackDirectoriesPerChan; ++i) {
        Cfdp::Status::T setupStatus = this->component.m_engine->playbackDir(
            srcDir, dstDir, Cfdp::Class::CLASS_1, Cfdp::Keep::DELETE, channelId, 0, TEST_GROUND_EID);
        ASSERT_EQ(setupStatus, Cfdp::Status::SUCCESS) << "Setup playbackDir call " << i << " should consume a slot";
    }

    // Only assert on the event emitted by the final (failing) call.
    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    // All slots are now busy; this call must fail and emit the event.
    Cfdp::Status::T status = this->component.m_engine->playbackDir(srcDir, dstDir, Cfdp::Class::CLASS_1,
                                                                   Cfdp::Keep::DELETE, channelId, 0, TEST_GROUND_EID);

    ASSERT_EQ(status, Cfdp::Status::ERROR) << "playbackDir should fail when all slots are busy";
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PlaybackDirSlotUnavailable_SIZE(1);
}

void CfdpManagerTester::testRxFileReopenFailedEvent() {
    // RxFileReopenFailed emitted in r2RecvMd() (TransactionRx.cpp ~1073) on the SUCCESS branch
    // of the file rename: moveFile(fname -> dst_filename) succeeds, but the immediately-following
    // reopen open(dst_filename, OPEN_WRITE) fails.
    //
    // r2RecvMd() logic:
    //   fname = m_history->fnames.dst_filename;          // saved BEFORE parsing -> move SOURCE
    //   engine->recvMd(...) -> m_history->fnames.dst_filename = md.getDestFilename();  // move DEST
    //   m_fd.close();
    //   moveFile(fname /*src*/, dst_filename /*dst*/);    // must SUCCEED
    //   m_fd.open(dst_filename, OPEN_WRITE);              // must FAIL -> RxFileReopenFailed
    //
    // White-box trigger (real Posix Os backend, verified against Os/Posix source):
    //   - Os::FileSystem::moveFile() -> _rename() -> ::rename(2). rename(2) will happily rename a
    //     DIRECTORY to a new name, so if the move SOURCE (the txn's initial dst_filename) is a
    //     directory, the rename SUCCEEDS and the DEST path is now itself a directory.
    //   - Os::File::open(OPEN_WRITE) -> ::open(dst, O_WRONLY | O_CREAT). Opening an existing
    //     directory O_WRONLY fails with EISDIR, which errno_to_file_status() maps to a non-OP_OK
    //     status -> RxFileReopenFailed is emitted.
    //
    // eof_recv is left false so the EOF/MD size-mismatch check is skipped and control reaches the
    // rename block with success==true.

    U8 channelId = 0;
    Cfdp::EntityId sourceEid = TEST_GROUND_EID;
    Cfdp::FileSize fileSize = 1000;
    Cfdp::TransactionSeq seq = 1;

    // Move SOURCE: the transaction's initial dst_filename. Make it a DIRECTORY so that
    // rename(source_dir -> dest) succeeds and turns the DEST into a directory.
    const char* moveSourceDir = "test/ut/output/reopen_src_dir";
    // Move DEST: comes from the Metadata PDU. After the rename it is a directory; opening a
    // directory for writing then fails with EISDIR.
    const char* moveDest = "test/ut/output/reopen_dst_dir";

    // Make sure neither path pre-exists (clean slate), then create the source directory on disk.
    Os::FileSystem::removeDirectory(moveDest);
    Os::FileSystem::removeDirectory(moveSourceDir);
    Os::FileSystem::Status mkStatus = Os::FileSystem::createDirectory(moveSourceDir);
    ASSERT_EQ(Os::FileSystem::OP_OK, mkStatus);

    // Set up Class 2 receiver transaction; its dst_filename is the move SOURCE (the directory)
    Transaction* txn = setupTestTransaction(TxnState::TXN_STATE_R2,  // Class 2 receiver
                                            channelId,
                                            "test_src.dat",  // srcFilename (unused for rename)
                                            moveSourceDir,   // dstFilename -> becomes the move SOURCE (fname)
                                            fileSize, seq, sourceEid);

    txn->m_engine = this->component.m_engine;
    txn->m_history->src_eid = sourceEid;

    // Force the "metadata arriving late" rename path:
    txn->m_flags.rx.md_recv = false;   // metadata not yet received -> enter rename branch
    txn->m_flags.rx.eof_recv = false;  // skip EOF/MD size-mismatch check -> keep success==true

    // Build the Metadata PDU whose destination filename is the rename target
    Cfdp::MetadataPdu metadataPdu;
    metadataPdu.initialize(Cfdp::PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_2,
                           sourceEid,                           // sourceEid
                           seq,                                 // transactionSeq
                           this->component.getLocalEidParam(),  // destEid
                           fileSize,                            // fileSize
                           "test_src.dat",                      // source filename
                           moveDest,                            // dest filename -> move DEST (becomes a directory)
                           Cfdp::ChecksumType::CHECKSUM_TYPE_MODULAR,
                           1);  // closureRequested for Class 2

    // Serialize PDU to buffer (direct r2RecvMd call: no packet descriptor prefix)
    U8 tempBuffer[300];
    Fw::SerialBuffer sb(tempBuffer, sizeof(tempBuffer));
    metadataPdu.serializeTo(sb);
    Fw::Buffer pduBuffer(tempBuffer, sb.getSize());

    // preserve port/tlm history from setup; reset only events
    this->clearEvents();

    // Directly call r2RecvMd -> parses MD (MetadataReceived), rename of the directory succeeds,
    // then reopen of the (now-directory) dest for writing fails -> RxFileReopenFailed.
    txn->r2RecvMd(pduBuffer);

    // Verify events: MetadataReceived (from recvMd) + RxFileReopenFailed (reopen failure).
    // After the successful rename, the transaction's dst_filename is the metadata dest (moveDest),
    // which is the file that failed to reopen. The status field is an OS-dependent file-op code,
    // so it is intentionally not asserted.
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_MetadataReceived_SIZE(1);
    ASSERT_EVENTS_MetadataReceived(0,               // index
                                   "test_src.dat",  // srcFile from metadata
                                   moveDest,        // destFile from metadata
                                   seq              // transaction sequence number
    );
    ASSERT_EVENTS_RxFileReopenFailed_SIZE(1);
    ASSERT_EQ(Cfdp::Class::CLASS_2, this->eventHistory_RxFileReopenFailed->at(0).cfdpClass);
    ASSERT_EQ(sourceEid, this->eventHistory_RxFileReopenFailed->at(0).srcEid);
    ASSERT_EQ(seq, this->eventHistory_RxFileReopenFailed->at(0).seqNum);
    ASSERT_STREQ(moveDest, this->eventHistory_RxFileReopenFailed->at(0).filename.toChar());

    // Cleanup: rename succeeded, so the source no longer exists; the dest is now the directory.
    Os::FileSystem::removeDirectory(moveDest);
    Os::FileSystem::removeDirectory(moveSourceDir);
}

void CfdpManagerTester::runPlaybackPathTooLongCase(const char* srcDir,
                                                   const char* dstDir,
                                                   const char* longEntry,
                                                   const char* shortEntry,
                                                   bool sourceTooLong) {
    // A playback entry whose "<dir>/<entry>" source or destination path exceeds MaxFilePathSize is
    // skipped and reported instead of reaching the MetadataPdu length assert. A second, short entry
    // in the same directory verifies the playback keeps going.
    const FwSizeType maxPathLen = static_cast<FwSizeType>(MaxFilePathSize);
    const FwSizeType srcPathLen = static_cast<FwSizeType>(::strlen(srcDir) + 1 + ::strlen(longEntry));
    const FwSizeType dstPathLen = static_cast<FwSizeType>(::strlen(dstDir) + 1 + ::strlen(longEntry));
    ASSERT_EQ(srcPathLen > maxPathLen, sourceTooLong);
    ASSERT_EQ(dstPathLen > maxPathLen, !sourceTooLong);
    ASSERT_LE(::strlen(srcDir) + 1 + ::strlen(shortEntry), static_cast<size_t>(MaxFilePathSize));
    ASSERT_LE(::strlen(dstDir) + 1 + ::strlen(shortEntry), static_cast<size_t>(MaxFilePathSize));

    U8 channelId = TEST_CHANNEL_ID_0;

    Os::FileSystem::Status dirStatus = Os::FileSystem::createDirectory(srcDir);
    ASSERT_TRUE(dirStatus == Os::FileSystem::OP_OK || dirStatus == Os::FileSystem::ALREADY_EXISTS);

    Fw::String longPath(srcDir);
    longPath += "/";
    longPath += longEntry;
    Fw::String shortPath(srcDir);
    shortPath += "/";
    shortPath += shortEntry;

    const char* files[] = {longPath.toChar(), shortPath.toChar()};
    for (const char* path : files) {
        Os::File file;
        ASSERT_EQ(Os::File::OP_OK, file.open(path, Os::File::OPEN_CREATE, Os::File::OVERWRITE)) << path;
        U8 data[16] = {0};
        FwSizeType size = sizeof(data);
        ASSERT_EQ(Os::File::OP_OK, file.write(data, size));
        file.close();
    }

    this->clearHistory();

    Fw::String srcDirStr(srcDir);
    Fw::String dstDirStr(dstDir);
    Cfdp::Status::T status = this->component.m_engine->playbackDir(srcDirStr, dstDirStr, Cfdp::Class::CLASS_1,
                                                                   Cfdp::Keep::KEEP, channelId, 0, TEST_GROUND_EID);
    ASSERT_EQ(status, Cfdp::Status::SUCCESS);

    Channel* chan = this->component.m_engine->m_channels[channelId];
    ASSERT_NE(chan, nullptr);
    Playback* pb = nullptr;
    for (U32 i = 0; i < MaxCommandedPlaybackDirectoriesPerChan; ++i) {
        Playback* candidate = chan->getPlayback(i);
        if (candidate->busy && candidate->diropen) {
            pb = candidate;
            break;
        }
    }
    ASSERT_NE(pb, nullptr);

    // Count free transaction slots so the skipped entry can be shown not to consume one
    auto countQueue = [](CListNode* head) {
        U32 count = 0;
        for (CListNode* node = head; node != nullptr; node = node->next) {
            ++count;
            if (node->next == head) {
                break;
            }
        }
        return count;
    };
    const U32 freeBefore = countQueue(chan->m_qs[QueueId::FREE]);
    ASSERT_GE(freeBefore, 2U);

    this->clearEvents();

    // One 1Hz cycle scans the directory: the long entry is skipped, the short one starts a transaction.
    this->invoke_to_run1Hz(0, 0);
    this->component.doDispatch();

    if (sourceTooLong) {
        ASSERT_EVENTS_PlaybackSourcePathTooLong_SIZE(1);
        ASSERT_EVENTS_PlaybackSourcePathTooLong(0, srcPathLen, maxPathLen, srcDir, longEntry);
        ASSERT_EVENTS_PlaybackDestinationPathTooLong_SIZE(0);
    } else {
        ASSERT_EVENTS_PlaybackDestinationPathTooLong_SIZE(1);
        ASSERT_EVENTS_PlaybackDestinationPathTooLong(0, dstPathLen, maxPathLen, dstDir, longEntry);
        ASSERT_EVENTS_PlaybackSourcePathTooLong_SIZE(0);
    }
    ASSERT_EVENTS_SendFileInitiateFail_SIZE(0);
    ASSERT_EVENTS_PlaybackDirReadFailed_SIZE(0);
    ASSERT_EQ(pb->num_ts, 1) << "Only the short entry should have started a transaction";
    ASSERT_FALSE(pb->diropen) << "Directory scan should have run to completion";
    ASSERT_EQ(countQueue(chan->m_qs[QueueId::FREE]), freeBefore - 1)
        << "The skipped entry must not consume a transaction slot";

    Os::FileSystem::removeFile(longPath.toChar());
    Os::FileSystem::removeFile(shortPath.toChar());
    Os::FileSystem::removeDirectory(srcDir);
}

void CfdpManagerTester::testPlaybackDirEntrySourcePathTooLong() {
    // Entry name sized so that strlen(srcDir) + 1 + strlen(entry) > MaxFilePathSize while the
    // shorter "/dest/<entry>" destination path still fits, isolating the source-path check.
    char longName[MaxFilePathSize - 19] = {};
    (void)::memset(longName, 'a', sizeof(longName) - 1);
    this->runPlaybackPathTooLongCase("test/ut/output/playback_long", "/dest", longName, "short.bin", true);
}

void CfdpManagerTester::testPlaybackDirEntryDestinationPathTooLong() {
    // Destination directory sized so that a short entry fits but a longer one does not, while
    // every source path stays within MaxFilePathSize.
    char longDstDir[MaxFilePathSize - 9] = {};
    (void)::memset(longDstDir, 'd', sizeof(longDstDir) - 1);
    longDstDir[0] = '/';
    this->runPlaybackPathTooLongCase("test/ut/output/playback_long_dst", longDstDir, "toolongname.bin", "a.bin", false);
}

void CfdpManagerTester::testTimerZeroDurationExpiresOnFirstTick() {
    // setTimer(0) must not assert in run(); it expires on the first tick.
    Timer timer;
    ASSERT_EQ(timer.getStatus(), Timer::UNINITIALIZED);

    timer.setTimer(0);
    ASSERT_EQ(timer.getStatus(), Timer::RUNNING);

    timer.run();
    ASSERT_EQ(timer.getStatus(), Timer::EXPIRED);

    // Further ticks are harmless
    timer.run();
    ASSERT_EQ(timer.getStatus(), Timer::EXPIRED);

    // Non-zero durations are unchanged: expire after exactly N ticks
    timer.setTimer(2);
    timer.run();
    ASSERT_EQ(timer.getStatus(), Timer::RUNNING);
    timer.run();
    ASSERT_EQ(timer.getStatus(), Timer::EXPIRED);
}

void CfdpManagerTester::testZeroInactivityTimerExpiresOnFirstTick() {
    // An inactivity timer armed with a zero duration (ChannelConfig.inactivity_timer = 0)
    // fires the inactivity timeout on the first sTick() instead of asserting.
    U8 channelId = 0;
    const char* srcFile = "test/ut/output/tx_inactivity_zero.bin";
    const char* dstFile = "/ground/tx_inactivity_zero.bin";
    U32 fileSize = 500;
    U32 sequenceId = 3001;
    U32 peerId = TEST_GROUND_EID;
    U32 localEid = this->component.getLocalEidParam();

    this->clearHistory();

    Transaction* txn =
        setupTestTransaction(TxnState::TXN_STATE_S2, channelId, srcFile, dstFile, fileSize, sequenceId, peerId);
    ASSERT_NE(txn, nullptr);
    txn->m_history->src_eid = localEid;
    txn->m_engine = this->component.m_engine;
    txn->m_flags.com.inactivity_fired = false;
    txn->m_flags.com.canceled = false;
    txn->m_flags.com.suspended = false;
    txn->m_flags.tx.send_eof = true;

    txn->m_inactivity_timer.setTimer(0);
    ASSERT_EQ(txn->m_inactivity_timer.getStatus(), Timer::RUNNING);

    this->clearEvents();

    I32 cont = 0;
    txn->sTick(&cont);

    ASSERT_EQ(txn->m_inactivity_timer.getStatus(), Timer::EXPIRED);
    ASSERT_TRUE(txn->m_flags.com.inactivity_fired);
    ASSERT_EVENTS_TxInactivityTimeout_SIZE(1);
    ASSERT_EVENTS_TxInactivityTimeout(0, Cfdp::Class::CLASS_2, localEid, sequenceId);
}

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc
