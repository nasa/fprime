// ======================================================================
// \title  CfdpManagerTester.hpp
// \author Brian Campuzano
// \brief  hpp file for CfdpManager component test harness implementation class
// ======================================================================

#ifndef Svc_Ccsds_CfdpManagerTester_HPP
#define Svc_Ccsds_CfdpManagerTester_HPP

#include <Fw/Types/MallocAllocator.hpp>
#include <Svc/Ccsds/CfdpManager/CfdpManager.hpp>
#include <Svc/Ccsds/CfdpManager/CfdpManagerGTestBase.hpp>
#include <Svc/Ccsds/CfdpManager/Channel.hpp>
#include <Svc/Ccsds/CfdpManager/Engine.hpp>
#include <Svc/Ccsds/CfdpManager/Types/PduBase.hpp>
#include <Svc/Ccsds/CfdpManager/Types/Types.hpp>
#include <set>
#include <vector>
#include "TestUtils/RuleBasedTesting.hpp"

namespace Svc {
namespace Ccsds {
namespace Cfdp {

class CfdpManagerTester final : public CfdpManagerGTestBase {
  public:
    // ----------------------------------------------------------------------
    // Constants
    // ----------------------------------------------------------------------

    // Maximum size of histories storing events, telemetry, and port outputs
    static const FwSizeType MAX_HISTORY_SIZE = 500;

    // Instance ID supplied to the component instance under test
    static const FwEnumStoreType TEST_INSTANCE_ID = 0;

    // Queue depth supplied to the component instance under test
    static const FwSizeType TEST_INSTANCE_QUEUE_DEPTH = 10;

  public:
    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

    //! Construct object CfdpManagerTester
    CfdpManagerTester();

    //! Destroy object CfdpManagerTester
    ~CfdpManagerTester();

  public:
    // ----------------------------------------------------------------------
    // White Box PDU Tests
    // ----------------------------------------------------------------------

    //! Test generating a Metadata PDU
    void testMetaDataPdu();

    //! Test generating a File Data PDU
    void testFileDataPdu();

    //! Test generating an EOF PDU
    void testEofPdu();

    //! Test generating a FIN PDU
    void testFinPdu();

    //! Test generating an ACK PDU
    void testAckPdu();

    //! Test generating a NAK PDU
    void testNakPdu();

    //! Test parsing NAK PDUs whose segment request count is at or above NakMaxSegments
    void testNakPduSegmentCountLimit();

  private:
    // ----------------------------------------------------------------------
    // Helper functions
    // ----------------------------------------------------------------------

    //! Connect ports
    void connectPorts();

    //! Initialize components
    void initComponents();

    // ----------------------------------------------------------------------
    // PDU Downlink Test Helper Functions
    // ----------------------------------------------------------------------

    //! Helper to create a minimal transaction for testing
    //! @param state Transaction state (S1, S2, R1, R2, etc.)
    //! @param channelId CFDP channel number (0-based)
    //! @param srcFilename Source filename for the transfer
    //! @param dstFilename Destination filename for the transfer
    //! @param fileSize File size in octets
    //! @param sequenceId Transaction sequence number
    //! @param peerId Peer entity ID
    //! @return Pointer to configured transaction (owned by component)
    Transaction* setupTestTransaction(TxnState state,
                                      U8 channelId,
                                      const char* srcFilename,
                                      const char* dstFilename,
                                      U32 fileSize,
                                      U32 sequenceId,
                                      U32 peerId);

    //! Helper to get PDU buffer from dataOut port history
    //! @param index History index (0 for most recent)
    //! @return Reference to the buffer
    const Fw::Buffer& getSentPduBuffer(FwIndexType index);

    //! Helper to verify Metadata PDU (deserialize + validate)
    //! @param pduBuffer Buffer containing complete PDU bytes (header + body)
    //! @param expectedSourceEid Expected source entity ID
    //! @param expectedDestEid Expected destination entity ID
    //! @param expectedTransactionSeq Expected transaction sequence number
    //! @param expectedFileSize Expected file size
    //! @param expectedSourceFilename Expected source filename
    //! @param expectedDestFilename Expected destination filename
    //! @param expectedClass Expected CFDP class (CLASS_1 or CLASS_2)
    void verifyMetadataPdu(const Fw::Buffer& pduBuffer,
                           U32 expectedSourceEid,
                           U32 expectedDestEid,
                           U32 expectedTransactionSeq,
                           FileSize expectedFileSize,
                           const char* expectedSourceFilename,
                           const char* expectedDestFilename,
                           Svc::Ccsds::Cfdp::Class::T expectedClass);

    //! Helper to verify File Data PDU (deserialize + validate)
    //! @param pduBuffer Buffer containing complete PDU bytes (header + body)
    //! @param expectedSourceEid Expected source entity ID
    //! @param expectedDestEid Expected destination entity ID
    //! @param expectedTransactionSeq Expected transaction sequence number
    //! @param expectedOffset Expected file offset
    //! @param expectedDataSize Expected data size
    //! @param filename Source file to read expected data from
    void verifyFileDataPdu(const Fw::Buffer& pduBuffer,
                           U32 expectedSourceEid,
                           U32 expectedDestEid,
                           U32 expectedTransactionSeq,
                           U32 expectedOffset,
                           U16 expectedDataSize,
                           const char* filename,
                           Svc::Ccsds::Cfdp::Class::T expectedClass);

    //! Helper to verify EOF PDU (deserialize + validate)
    //! @param pduBuffer Buffer containing complete PDU bytes (header + body)
    //! @param expectedSourceEid Expected source entity ID
    //! @param expectedDestEid Expected destination entity ID
    //! @param expectedTransactionSeq Expected transaction sequence number
    //! @param expectedConditionCode Expected condition code
    //! @param expectedFileSize Expected file size
    //! @param sourceFilename Source file path to compute CRC for validation
    void verifyEofPdu(const Fw::Buffer& pduBuffer,
                      U32 expectedSourceEid,
                      U32 expectedDestEid,
                      U32 expectedTransactionSeq,
                      Cfdp::ConditionCode expectedConditionCode,
                      FileSize expectedFileSize,
                      const char* sourceFilename);

    //! Helper to verify FIN PDU (deserialize + validate)
    //! @param pduBuffer Buffer containing complete PDU bytes (header + body)
    //! @param expectedSourceEid Expected source entity ID
    //! @param expectedDestEid Expected destination entity ID
    //! @param expectedTransactionSeq Expected transaction sequence number
    //! @param expectedConditionCode Expected condition code
    //! @param expectedDeliveryCode Expected delivery code
    //! @param expectedFileStatus Expected file status
    void verifyFinPdu(const Fw::Buffer& pduBuffer,
                      U32 expectedSourceEid,
                      U32 expectedDestEid,
                      U32 expectedTransactionSeq,
                      Cfdp::ConditionCode expectedConditionCode,
                      Cfdp::FinDeliveryCode expectedDeliveryCode,
                      Cfdp::FinFileStatus expectedFileStatus);

    //! Helper to verify ACK PDU (deserialize + validate)
    //! @param pduBuffer Buffer containing complete PDU bytes (header + body)
    //! @param expectedSourceEid Expected source entity ID
    //! @param expectedDestEid Expected destination entity ID
    //! @param expectedTransactionSeq Expected transaction sequence number
    //! @param expectedDirectiveCode Expected directive code being acknowledged
    //! @param expectedDirectiveSubtypeCode Expected directive subtype code
    //! @param expectedConditionCode Expected condition code
    //! @param expectedTransactionStatus Expected transaction status
    void verifyAckPdu(const Fw::Buffer& pduBuffer,
                      U32 expectedSourceEid,
                      U32 expectedDestEid,
                      U32 expectedTransactionSeq,
                      Cfdp::FileDirective expectedDirectiveCode,
                      U8 expectedDirectiveSubtypeCode,
                      Cfdp::ConditionCode expectedConditionCode,
                      Cfdp::AckTxnStatus expectedTransactionStatus);

    //! Helper to verify NAK PDU (deserialize + validate)
    //! @param pduBuffer Buffer containing complete PDU bytes (header + body)
    //! @param expectedSourceEid Expected source entity ID
    //! @param expectedDestEid Expected destination entity ID
    //! @param expectedTransactionSeq Expected transaction sequence number
    //! @param expectedScopeStart Expected scope start offset
    //! @param expectedScopeEnd Expected scope end offset
    //! @param expectedNumSegments Expected number of segment requests (0 = skip segment validation)
    //! @param expectedSegments Optional array of expected segment requests (only used if expectedNumSegments > 0)
    void verifyNakPdu(const Fw::Buffer& pduBuffer,
                      U32 expectedSourceEid,
                      U32 expectedDestEid,
                      U32 expectedTransactionSeq,
                      FileSize expectedScopeStart,
                      FileSize expectedScopeEnd,
                      U8 expectedNumSegments,
                      const Cfdp::SegmentRequest* expectedSegments);

    //! Helper to find transaction by sequence number
    //! @param chanNum Channel number to search
    //! @param seqNum Transaction sequence number
    //! @return Pointer to transaction or nullptr if not found
    Transaction* findTransaction(U8 chanNum, TransactionSeq seqNum);

    //! Helper to get pointer and size for PDU data (after packet descriptor)
    //! @param buffer Buffer containing packet descriptor + PDU
    //! @param pduData Output pointer to PDU data (after descriptor)
    //! @param pduSize Output size of PDU data
    //! @return true if successful, false if buffer too small
    bool getPduData(const Fw::Buffer& buffer, const U8*& pduData, FwSizeType& pduSize);

    // ----------------------------------------------------------------------
    // PDU Uplink Helper Functions
    // ----------------------------------------------------------------------

    //! Helper to send a Metadata PDU to CfdpManager via dataIn
    //! @param channelId CFDP channel number
    //! @param sourceEid Source entity ID (ground)
    //! @param destEid Destination entity ID (FSW)
    //! @param transactionSeq Transaction sequence number
    //! @param fileSize File size in octets
    //! @param sourceFilename Source filename
    //! @param destFilename Destination filename
    //! @param class Transmission mode (Class 1 or Class 2)
    //! @param closureRequested Closure requested flag (typically 0 for Class 1, 1 for Class 2)
    void sendMetadataPdu(U8 channelId,
                         EntityId sourceEid,
                         EntityId destEid,
                         TransactionSeq transactionSeq,
                         FileSize fileSize,
                         const char* sourceFilename,
                         const char* destFilename,
                         Cfdp::Class::T txmMode,
                         U8 closureRequested);

    //! Helper to send a File Data PDU to CfdpManager via dataIn
    //! @param channelId CFDP channel number
    //! @param sourceEid Source entity ID (ground)
    //! @param destEid Destination entity ID (FSW)
    //! @param transactionSeq Transaction sequence number
    //! @param offset File offset
    //! @param dataSize Data size in octets
    //! @param data Pointer to file data
    //! @param class Transmission mode (Class 1 or Class 2)
    void sendFileDataPdu(U8 channelId,
                         EntityId sourceEid,
                         EntityId destEid,
                         TransactionSeq transactionSeq,
                         FileSize offset,
                         U16 dataSize,
                         const U8* data,
                         Cfdp::Class::T txmMode);

    //! Helper to send an EOF PDU to CfdpManager via dataIn
    //! @param channelId CFDP channel number
    //! @param sourceEid Source entity ID (ground)
    //! @param destEid Destination entity ID (FSW)
    //! @param transactionSeq Transaction sequence number
    //! @param conditionCode Condition code
    //! @param checksum File checksum
    //! @param fileSize File size in octets
    //! @param class Transmission mode (Class 1 or Class 2)
    void sendEofPdu(U8 channelId,
                    EntityId sourceEid,
                    EntityId destEid,
                    TransactionSeq transactionSeq,
                    Cfdp::ConditionCode conditionCode,
                    U32 checksum,
                    FileSize fileSize,
                    Cfdp::Class::T txmMode);

    //! Helper to send a FIN PDU to CfdpManager via dataIn
    //! @param channelId CFDP channel number
    //! @param sourceEid Source entity ID (ground as receiver)
    //! @param destEid Destination entity ID (FSW as sender)
    //! @param transactionSeq Transaction sequence number
    //! @param conditionCode Condition code
    //! @param deliveryCode Delivery code
    //! @param fileStatus File status
    void sendFinPdu(U8 channelId,
                    EntityId sourceEid,
                    EntityId destEid,
                    TransactionSeq transactionSeq,
                    Cfdp::ConditionCode conditionCode,
                    Cfdp::FinDeliveryCode deliveryCode,
                    Cfdp::FinFileStatus fileStatus);

    //! Helper to send an ACK PDU to CfdpManager via dataIn
    //! @param channelId CFDP channel number
    //! @param sourceEid Source entity ID (ground as receiver)
    //! @param destEid Destination entity ID (FSW as sender)
    //! @param transactionSeq Transaction sequence number
    //! @param directiveCode Directive being acknowledged
    //! @param directiveSubtypeCode Directive subtype code
    //! @param conditionCode Condition code
    //! @param transactionStatus Transaction status
    void sendAckPdu(U8 channelId,
                    EntityId sourceEid,
                    EntityId destEid,
                    TransactionSeq transactionSeq,
                    Cfdp::FileDirective directiveCode,
                    U8 directiveSubtypeCode,
                    Cfdp::ConditionCode conditionCode,
                    Cfdp::AckTxnStatus transactionStatus);

    //! Helper to send a NAK PDU to CfdpManager via dataIn
    //! @param channelId CFDP channel number
    //! @param sourceEid Source entity ID (ground as receiver)
    //! @param destEid Destination entity ID (FSW as sender)
    //! @param transactionSeq Transaction sequence number
    //! @param scopeStart Scope start offset
    //! @param scopeEnd Scope end offset
    //! @param numSegments Number of segment requests (0 to CF_NAK_MAX_SEGMENTS)
    //! @param segments Array of segment requests (can be nullptr if numSegments is 0)
    void sendNakPdu(U8 channelId,
                    EntityId sourceEid,
                    EntityId destEid,
                    TransactionSeq transactionSeq,
                    FileSize scopeStart,
                    FileSize scopeEnd,
                    U8 numSegments,
                    const Cfdp::SegmentRequest* segments);

  public:
    // ----------------------------------------------------------------------
    // Transaction Tests
    // ----------------------------------------------------------------------

    //! Test nominal Class 1 TX file transfer
    void testClass1TxNominal();

    //! Test Class 1 TX File Data PDU sizing with multi-byte entity IDs and a non-binding chunk size
    void testClass1TxWideEidFileDataPduSizing();

    //! Test nominal Class 2 TX file transfer
    void testClass2TxNominal();

    //! Test Class 2 TX file transfer with NAK handling
    void testClass2TxNack();

    //! Test stateless FIN-ACK for a retransmitted FIN on an already-recycled TX transaction
    void testClass2TxLateFinAck();

    //! Regression: an early FIN for a Class 2 downlink still waiting on
    //! PEND must not leave a HOLD transaction on PEND and hang cycleTxFirstActive.
    void testClass2TxQueuedEarlyFinNoHang();

    //! Regression: ABANDON_TRANSACTION of a downlink still waiting on
    //! PEND must not leave a HOLD transaction on PEND and hang cycleTxFirstActive.
    void testClass2TxQueuedAbandonNoHang();

    //! Regression: a Class 2 downlink that times out waiting for the peer releases its
    //! commanded-transfer slot and is reported as a failed transfer.
    void testClass2TxInactivityReleasesCommandedSlot();

    //! Regression: a port-initiated Class 2 downlink that times out reports the failure
    //! on fileDoneOut.
    void testClass2TxInactivityNotifiesPortRequester();

    //! Regression: a playback child that times out is removed from the playback's
    //! outstanding-transaction count.
    void testClass2TxInactivityReleasesPlaybackCount();

    //! A transaction already finished and in HOLD is recycled without repeating its
    //! completion work.
    void testClass2TxHoldRecycleDoesNotFinishTwice();

    //! Time out a Class 2 sender that is waiting for the peer after EOF
    void expireWaitingClass2Tx(Transaction* txn);

    //! Regression: a malformed early FIN must not leave an active downlink in
    //! CLOSEOUT_SYNC on TXA and hang cycleTxFirstActive.
    void testClass2TxMalformedEarlyFinNoSpin();

    //! Regression: a throttled Metadata resend in response to a NAK must yield the cycle.
    void testClass2TxThrottledNakMetadataYields();

    //! Regression: a throttled FileData resend in response to a NAK must be retried, not fail the downlink.
    void testClass2TxThrottledNakChunkRetries();

    //! Regression: a throttled initial Metadata send must yield the cycle.
    void testClass2TxThrottledInitialMetadataYields();

    //! Regression: with one PDU per cycle, a multi-file playback's next file must yield on a
    //! throttled first Metadata send.
    void testPlaybackThrottledMetadataYields();

    //! A TXA transaction whose dispatch makes no progress must be failed, not dispatched forever.
    void testTxCycleNoProgressFailsTransaction();

    //! Test nominal Class 1 RX file transfer
    void testClass1RxNominal();

    //! Test nominal Class 2 RX file transfer
    void testClass2RxNominal();

    //! Test Class 2 RX file transfer with NAK retransmission
    void testClass2RxNack();

    //! Test nominal Class 2 TX file transfer (port-based)
    void testClass2TxPortBased();

    //! Test Class 2 TX file transfer with NAK handling (port-based)
    void testClass2TxPortBasedNack();

    //! Test Class 2 RX of a zero-length file
    void testClass2RxZeroLengthFile();

    //! Test Class 2 RX rejection of a FileData PDU whose offset and length overflow the offset space
    void testClass2RxFileDataOffsetOverflow();

    //! Test Class 2 RX rejection of metadata declaring a size below FileData already received
    void testClass2RxDataBeforeMdPastDeclaredSize();

    //! Test Class 2 RX acceptance of FileData before metadata ending exactly at the declared size
    void testClass2RxDataBeforeMdAtDeclaredSize();

    //! Test a downlink whose source file is truncated mid-transfer fails instead of stalling
    void testClass1TxSourceTruncated();
    void testClass2TxSourceTruncated();
    void runTxSourceTruncatedCase(Cfdp::Class::T cfdpClass, const char* srcFile);

    //! Test Class 2 RX handling of a truncated FileData PDU followed by a scheduler tick
    void testClass2RxTruncatedFileDataCrcSpin();

    //! Test Class 2 RX CRC verification of a file shorter than the declared size
    void testClass2RxCrcShortFile();

    //! Test Class 2 RX NAK PDUs with an RX chunk list larger than NakMaxSegments
    void testClass2RxChunkListAboveNakMaxSegments();

    //! Test Class 2 RX handling of a zero-length FileData segment (GHSA-mh5x-2m6h-8267)
    void testClass2RxZeroLengthFileData();

    //! Class 2 RX: EOF (cancel) is answered with ACK(EOF) then FIN, and ACK(FIN) closes the transaction (#6376)
    void testClass2RxEofCancelSendsFin();

    //! Class 2 RX: the FIN for EOF (cancel) is retransmitted by the ACK timer when ACK(FIN) is missing (#6376)
    void testClass2RxEofCancelFinRetransmit();

    //! Class 2 RX: EOF (cancel) after NAK retries still gets a full FIN retry budget (#6376)
    void testClass2RxEofCancelAfterNakRetries();

    //! Class 2 RX: EOF (cancel) while a NAK is requested but not yet sent; the NAK is dropped (#6376)
    void testClass2RxEofCancelWithNakPending();

    //! Class 2 RX: the FIN for EOF (cancel) reports an error recorded before the EOF (#6376)
    void testClass2RxEofCancelKeepsEarlierError();

    // Receptions that do not complete (CfdpManagerRxDisposalTests.cpp)

    //! Test a failed Class 1 reception leaves an existing destination file untouched
    void testClass1RxFailedKeepsExistingDestination();

    //! Test a failed Class 2 reception leaves an existing destination file untouched
    void testClass2RxFailedKeepsExistingDestination();

    //! Test a verified Class 1 reception replaces an existing destination file
    void testClass1RxVerifiedReplacesExistingDestination();

    //! Test repeated and overlapping Class 1 File Data does not change the checksum
    void testClass1RxRepeatedFileDataCompletes();

    //! Test Class 1 File Data arriving after the EOF completes the reception
    void testClass1RxFileDataAfterEofCompletes();

    //! Test a Class 1 reception missing data after the EOF ends with Check Limit Reached
    void testClass1RxMissingFileDataAfterEofCheckLimit();

    //! Test Class 1 File Data arriving between Check timer expirations completes the reception
    void testClass1RxFileDataBetweenCheckExpirationsCompletes();

    //! Test an EOF (Cancel) ends a Class 1 reception waiting for file data after its EOF
    void testClass1RxCancelEofAfterEofEndsReception();

    //! Test a Class 1 reception with more disjoint extents than its chunk list holds fails
    void testClass1RxMoreExtentsThanChunkListFails();

    //! Test a Class 1 reception starting with File Data is reported and dropped
    void testClass1RxFileDataBeforeMetadataReported();

    //! Test suspending a Class 1 reception is rejected and its inactivity timer keeps running
    void testClass1RxSuspendRejected();

    //! Test receptions are ticked after a throttled send with dequeue_enabled DISABLED
    void testRxTickedAfterThrottleWithDequeueDisabled();

    //! Test Class 1 RX checksum mismatch is reported failed and the file removed
    void testClass1RxChecksumMismatchRemovesFile();

    //! Test Class 1 RX EOF size mismatch is reported failed and the file removed
    void testClass1RxSizeMismatchRemovesFile();

    //! Test Class 2 RX checksum mismatch is reported failed and the file removed
    void testClass2RxChecksumMismatchRemovesFile();

    //! Test Class 1 RX inactivity timeout is reported failed and the file removed
    void testClass1RxInactivityRemovesFile();

    //! Test Class 2 RX that stops receiving data is reported failed and the file removed
    void testClass2RxStalledRemovesFile();

    //! Test Class 2 RX that never receives metadata removes its temporary file
    void testClass2RxWithoutMetadataRemovesTempFile();

    // ChannelConfig.rx_keep_incomplete: retain (default) and discard, for each way a reception fails
    void testClass1RxChecksumMismatchRetainsFile();
    void testClass1RxInactivityRetainsFile();
    void testClass2RxStalledRetainsFile();
    void testClass2RxWithoutMetadataRetainsTempFile();
    void testClass1RxVerifiedFileKeptWhenDiscarding();
    void testClass1RxFileCreateFailureReportsFailed();
    void testClass1RxMalformedFileDataRemovesFile();
    void testClass1RxMalformedFileDataRetainsFile();
    void testClass1RxMalformedEofRemovesFile();
    void testClass1RxMalformedEofRetainsFile();
    void testClass2RxLateMetadataEofSizeMismatchRemovesOnlyTempFile();
    void testClass2RxLateMetadataEofSizeMismatchRetainsTempFile();
    void testClass2RxLateMetadataDataPastSizeRemovesOnlyTempFile();
    void testClass2RxMoveFailedRemovesTempFile();
    void testClass2RxMoveFailedRetainsTempFile();
    void testClass2RxCrcReopenFailedRemovesFile();
    void testClass2RxCrcReopenFailedRetainsFile();
    void testClass1RxAbandonRemovesFile();
    void testClass2RxAbandonRemovesFile();
    void testClass2RxAbandonRetainsFile();

    //! Test multiple transactions in series
    void testMultipleTransactionsInSeries();

  public:
    // ----------------------------------------------------------------------
    // Command Tests
    // ----------------------------------------------------------------------

    //! Test SendFile command with zero-length file (fix verification)
    void testSendFileZeroLength();

    //! Test SendFile command with nonexistent file
    void testSendFileNonExistent();

    //! Test SendFile command with a source larger than Cfdp::FileSize can represent:
    //! refused before any PDU, and not removed under DELETE retention
    void testSendFileTooLarge();

    //! Test SendFile command with a source of exactly the maximum representable size
    void testSendFileMaxRepresentableSize();

    //! Test that an oversized file in a polled directory is refused and left in place
    void testPollDirectoryFileTooLarge();

    //! Test StopPollDirectory command on inactive directory
    void testStopPollDirNotActive();

    //! Test StopPollDirectory command on active directory (fix verification)
    void testStopPollDirActive();

    //! Test SendFile command with invalid channel ID
    void testSendFileInvalidChannel();

    //! Test PlaybackDirectory command with valid directory
    void testPlaybackDirectoryNominal();

    //! Test PlaybackDirectory command with invalid channel
    void testPlaybackDirectoryInvalidChannel();

    //! Test PlaybackDirectory command with nonexistent directory
    void testPlaybackDirectoryOpenFailed();

    //! Test PollDirectory command with valid directory
    void testPollDirectoryNominal();

    //! Test PollDirectory command with invalid channel
    void testPollDirectoryInvalidChannel();

    //! Test PollDirectory command when poll slot is busy
    void testPollDirectoryBusy();

    //! Test PollDirectory command rejects a zero polling interval
    void testPollDirectoryInvalidInterval();

    //! Test that a polling directory fires once its interval timer expires
    void testPollDirectoryTimerExpiry();

    //! Test SetChannelFlow command with valid channel
    void testSetChannelFlowNominal();

    //! Test SetChannelFlow command with invalid channel
    void testSetChannelFlowInvalidChannel();

    //! Test SuspendResumeTransaction command - suspend and resume
    void testSuspendResumeTransactionNominal();

    //! Test SuspendResumeTransaction command with invalid channel
    void testSuspendResumeTransactionInvalidChannel();

    //! Test SuspendResumeTransaction command with nonexistent transaction
    void testSuspendResumeTransactionNotFound();

    //! Test CancelTransaction command
    void testCancelTransactionNominal();

    //! Test CancelTransaction command with invalid channel
    void testCancelTransactionInvalidChannel();

    //! Test AbandonTransaction command
    void testAbandonTransactionNominal();

    //! Test AbandonTransaction command with invalid channel
    void testAbandonTransactionInvalidChannel();

    //! Regression: a second AbandonTransaction for the same transaction is rejected
    void testAbandonTransactionTwice();

    //! Regression: AbandonTransaction on a completed commanded downlink is rejected
    void testAbandonTransactionAfterCompletion();

    //! Regression: AbandonTransaction on a completed playback child is rejected
    void testAbandonPlaybackTransactionAfterCompletion();

    //! Test ResetCounters command for single channel
    void testResetCountersSingleChannel();

    //! Test ResetCounters command for all channels
    void testResetCountersAllChannels();

  public:
    // ----------------------------------------------------------------------
    // Parameter Tests
    // ----------------------------------------------------------------------

    //! Test LocalEid parameter set/get
    void testParamLocalEidSetGet();

    //! Test LocalEid parameter default value
    void testParamLocalEidDefault();

    //! Test OutgoingFileChunkSize parameter set/get
    void testParamOutgoingFileChunkSizeSetGet();

    //! Test OutgoingFileChunkSize parameter default value
    void testParamOutgoingFileChunkSizeDefault();

    //! Test RxCrcCalcBytesPerCycle parameter set/get
    void testParamRxCrcCalcBytesPerCycleSetGet();

    //! Test RxCrcCalcBytesPerCycle parameter default value
    void testParamRxCrcCalcBytesPerCycleDefault();

    //! Test FileInDefaultChannel parameter set/get
    void testParamFileInDefaultChannelSetGet();

    //! Test FileInDefaultChannel parameter default value
    void testParamFileInDefaultChannelDefault();

    //! Test FileInDefaultDestEntityId parameter set/get
    void testParamFileInDefaultDestEntityIdSetGet();

    //! Test FileInDefaultDestEntityId parameter default value
    void testParamFileInDefaultDestEntityIdDefault();

    //! Test FileInDefaultClass parameter set/get
    void testParamFileInDefaultClassSetGet();

    //! Test FileInDefaultClass parameter default value
    void testParamFileInDefaultClassDefault();

    //! Test FileInDefaultKeep parameter set/get
    void testParamFileInDefaultKeepSetGet();

    //! Test FileInDefaultKeep parameter default value
    void testParamFileInDefaultKeepDefault();

    //! Test FileInDefaultPriority parameter set/get
    void testParamFileInDefaultPrioritySetGet();

    //! Test FileInDefaultPriority parameter default value
    void testParamFileInDefaultPriorityDefault();

  public:
    // ----------------------------------------------------------------------
    // Parameter Telemetry Tests
    // ----------------------------------------------------------------------
    //
    // Each verifies the parameter-mimic channel reports the FPP default after
    // load and the updated value after a parameter change.

    //! Test PRM_LOCAL_EID telemetry mirrors the LocalEid parameter
    void testTlmLocalEid();

    //! Test PRM_OUTGOING_FILE_CHUNK_SIZE telemetry mirrors the OutgoingFileChunkSize parameter
    void testTlmOutgoingFileChunkSize();

    //! Test PRM_RX_CRC_CALC_BYTES_PER_CYCLE telemetry mirrors the RxCrcCalcBytesPerCycle parameter
    void testTlmRxCrcCalcBytesPerCycle();

    //! Test PRM_POST_INACTIVITY_SEND_RETRIES telemetry mirrors the PostInactivitySendRetries parameter
    void testTlmPostInactivitySendRetries();

    //! Test PRM_FILE_IN_DEFAULT_CHANNEL telemetry mirrors the FileInDefaultChannel parameter
    void testTlmFileInDefaultChannel();

    //! Test PRM_FILE_IN_DEFAULT_DEST_ENTITY_ID telemetry mirrors the FileInDefaultDestEntityId parameter
    void testTlmFileInDefaultDestEntityId();

    //! Test PRM_FILE_IN_DEFAULT_CLASS telemetry mirrors the FileInDefaultClass parameter
    void testTlmFileInDefaultClass();

    //! Test PRM_FILE_IN_DEFAULT_KEEP telemetry mirrors the FileInDefaultKeep parameter
    void testTlmFileInDefaultKeep();

    //! Test PRM_FILE_IN_DEFAULT_PRIORITY telemetry mirrors the FileInDefaultPriority parameter
    void testTlmFileInDefaultPriority();

    //! Test PRM_CHANNEL_CONFIG telemetry mirrors the ChannelConfig parameter
    void testTlmChannelConfig();

    //! Test parameterUpdated() asserts on an unknown parameter id (default branch)
    void testParameterUpdatedUnknownIdAsserts();

  public:
    // ----------------------------------------------------------------------
    // Port Tests
    // ----------------------------------------------------------------------

    //! Test dataReturnIn port on channel 0
    void testDataReturnInChannel0();

    //! Test dataReturnIn port on channel 1
    void testDataReturnInChannel1();

    //! Test Class 1 RX transaction on channel 1
    void testClass1RxNominalChannel1();

    //! Test Class 2 RX transaction on channel 1
    void testClass2RxNominalChannel1();

  public:
    // ----------------------------------------------------------------------
    // Event Coverage Tests
    // ----------------------------------------------------------------------

    // Transaction Activity Events
    void testTxFileQueuedEvent();
    void testTxFileTransferStartedEvent();
    void testMetadataReceivedEvent();

    // Buffer Management Events
    void testBuffersExhaustedEvent();
    void testBuffersExhaustedThrottle();
    void testChunklistUnavailableEvent();

    // Receive directory (rx_dir)
    //! Configure channel 0 with the given rx_dir (other fields keep sane test values)
    void setChannel0RxDir(const char* rxDir);
    //! Metadata PDU whose destination resolves outside rx_dir is rejected: event, no file, transaction finished
    void testRxDestPathRejectedEvent();
    //! Relative destination is resolved inside rx_dir and the transaction proceeds normally
    void testRxDestPathContained();
    //! Late Metadata (Class 2, temp file already open) with a destination outside rx_dir fails the transaction
    void testRxDestPathRejectedLateMetadata();
    //! rx_dir applies per channel: the same path is refused on a confined channel and accepted on an unrestricted one
    void testRxDirPerChannel();
    //! An rx_dir that cannot be resolved rejects every reception on the channel with RX_DIR_UNRESOLVABLE
    void testRxDirUnresolvable();
    //! Run one 1 Hz cycle and return the channel's latest faultFileOpen telemetry value
    U32 latestFaultFileOpen(U8 channelId);

    // PDU Deserialization Failure Events
    void testFailPduHeaderDeserializationEvent();
    void testFailPduHeaderDeserializationUnsupportedVersionEvent();
    void testFailMetadataPduDeserializationEvent();
    void testFailFileDataPduDeserializationEvent();
    void testFailEofPduDeserializationEvent();
    void testFailAckPduDeserializationEvent();
    void testFailFinPduDeserializationEvent();
    void testFailNakPduDeserializationEvent();

    // PDU Processing and Serialization Failure Events
    void testFailKeepFileMoveEvent();
    void testFailPduSerializationEvent();
    void testFailPollFileMoveEvent();
    void testKeepFileMoveToDirectory();
    void testPollFileMoveToDirectory();
    void testKeepFileMoveOverlongPath();
    //! Set move_dir/fail_dir (and nominal defaults) on a channel via PRM_SET
    void setKeepDirectoryParams(U8 channelId, const char* moveDir, const char* failDir);
    void testFileDataSegmentMetadataEvent();

    // RX Error Events
    void testRxFileCreateFailedEvent();
    void testRxCrcMismatchEvent();
    void testRxFileSizeMismatchEvent();
    void testRxFileDataOutOfBoundsEvent();
    void testRxEofCancelReceivedEvent();
    void testRxEofWithErrorEvent();
    void testRxEofMdSizeMismatchEvent();
    void testRxTransactionLimitReachedEvent();

    //! Stray PDUs that cannot start a transaction release their slot immediately and emit no
    //! completion event, so a stream of them cannot exhaust the pool
    void testOrphanPdusDoNotHoldSlots();

    //! Receive transactions are capped at MaxSimultaneousRx so commanded transmit still has slots
    void testRxCapReservesTxCapacity();
    void testRxInvalidDirectiveCodeEvent();
    void testRxInactivityTimeoutEvent();
    void testRxAckLimitReachedEvent();
    void testRxNakLimitReachedEvent();
    void testInvalidDestinationEidEvent();
    void testUnhandledPduInIdleStateEvent();

    // TX Error Events
    void testTxInvalidDirectiveCodeEvent();
    void testTxEarlyFinReceivedEvent();
    void testTxNonFileDirectivePduReceivedEvent();
    void testTxInvalidNakPduEvent();
    void testTxInvalidSegmentRequestsEvent();
    void testTxInactivityTimeoutEvent();
    void testTxAckLimitReachedEvent();
    void testMaxTxTransactionsReachedEvent();

    // File Management Events
    void testFileRemoveFailedEvent();
    void testPlaybackDirOpenFailedEvent();
    void testPlaybackDirReadFailedEvent();
    void testPlaybackDirSlotUnavailableEvent();
    void testPlaybackDirEntrySourcePathTooLong();
    void testPlaybackDirEntryDestinationPathTooLong();

    // Timer robustness (issue #5890)
    void testTimerZeroDurationExpiresOnFirstTick();
    void testZeroInactivityTimerExpiresOnFirstTick();

    // Critical Error Path Events
    void testRxWriteFailedEvent();
    void testRxSeekFailedEvent();
    void testRxFileRenameFailedEvent();
    void testTxFileSeekFailedEvent();
    void testTxSendMetadataFailedEvent();

    // Informational/Diagnostic Events
    void testRxTempFileCreatedEvent();
    void testDanglingFileHandleClosedEvent();
    void testResetFreedTransactionEvent();

    // RX CRC and Validation Events
    void testRxSeekCrcFailedEvent();
    void testRxReadCrcFailedEvent();

    // Port and Command Input Validation
    void testUnsupportedSendFileArgumentsEvent();
    void testSendFileInitiateFailEvent();
    void testInvalidChannelPollEvent();

  public:
    // ----------------------------------------------------------------------
    // Coverage Tests
    //
    // Target trivial paths in CfdpManager.cpp/.hpp and transaction-dependent
    // Utils.cpp helpers that are not otherwise exercised.
    // ----------------------------------------------------------------------

    //! dataIn_handler: buffer smaller than the 2-byte packet descriptor
    void testDataInBufferTooSmall();

    //! dataIn_handler: packet descriptor is not FW_PACKET_FILE
    void testDataInWrongDescriptor();

    //! dataIn_handler: FW_PACKET_FILE descriptor with no PDU bytes after it
    void testDataInDescriptorOnly();

    //! dataIn_handler: FW_PACKET_FILE descriptor plus one PDU byte (truncated header)
    void testDataInDescriptorPlusOneByte();

    //! getPduBuffer: max outgoing PDUs per cycle reached
    void testGetPduBufferMaxOutgoing();

    //! CancelTransaction command on a nonexistent transaction
    void testCancelTransactionNotFound();

    //! AbandonTransaction command on a nonexistent transaction
    void testAbandonTransactionNotFound();

    //! ResetCounters command with an invalid (non-0xFF, out-of-range) channel
    void testResetCountersInvalidChannel();

    //! Telemetry helper: incrementRecvDropped
    void testIncrementRecvDropped();

    //! Telemetry helper: incrementSentEofCanceled
    void testIncrementSentEofCanceled();

    //! GetTxnStatus over the transaction-state branches
    void testGetTxnStatusStates();

    //! Transaction::findBySequenceNumberCallback match and non-match
    void testFindBySequenceNumberCallback();

    //! Transaction::prioritySearchCallback match and non-match
    void testPrioritySearchCallback();

  public:
    // ----------------------------------------------------------------------
    // Miscellaneous Tests
    // ----------------------------------------------------------------------

    //! Test ping port functionality
    void testPing();

  private:
    // ----------------------------------------------------------------------
    //  Test Harness: output port overrides
    // ----------------------------------------------------------------------

    //! Handler for from_bufferAllocate - allocates test buffers
    Fw::Buffer from_bufferAllocate_handler(FwIndexType portNum, FwSizeType size) override;

    //! Handler for from_dataOut - copies PDU data to avoid buffer reuse issues
    void from_dataOut_handler(FwIndexType portNum, Fw::Buffer& fwBuffer) override;

    //! Handler for from_fileDoneOut - just push port history for testing
    void from_fileDoneOut_handler(FwIndexType portNum, const Svc::SendFileResponse& response) override;

  private:
    // ----------------------------------------------------------------------
    // Test helper functions
    // ----------------------------------------------------------------------

    //! Test configuration constants
    static constexpr U8 TEST_CHANNEL_ID_0 = 0;
    static constexpr U8 TEST_CHANNEL_ID_1 = 1;
    static constexpr EntityId TEST_GROUND_EID = 100;
    static constexpr U8 TEST_PRIORITY = 0;

    //! Helper struct for transaction setup results
    struct TransactionSetup {
        U32 expectedSeqNum;
        Transaction* txn;
    };

    //! Run scheduler cycles until the transaction is recycled, failing if it is not within maxCycles
    void runRxUntilRecycled(U8 channelId, TransactionSeq transactionSeq, U32 maxCycles);

    //! Upper bound on the cycles an RX transaction can take to be recycled with the current parameters
    U32 rxRecycleCycleBudget(U8 channelId);

    //! Expect exactly one RX failure event with the given status, no completion, and no file at path
    void expectRxFailedAndRemoved(TxnStatus expectedStatus, const char* path);

    //! Expect exactly one RX failure event with the given status, no completion, and the file still at path
    void expectRxFailedAndRetained(TxnStatus expectedStatus, const char* path);

    //! Expect a failed reception whose file was retained (KEEP) or removed (DELETE)
    void expectRxFailedAndDisposed(Cfdp::Keep::T keep, TxnStatus expectedStatus, const char* path);

    //! Set ChannelConfig.rx_keep_incomplete for a channel
    void setRxKeepIncomplete(U8 channelId, Cfdp::Keep::T keep);

    //! Part of a reception arrives, then nothing: an existing file at the destination must survive
    void runRxFailedKeepsExistingDestinationCase(Cfdp::Class::T cfdpClass, TransactionSeq transactionSeq);

    //! Set ChannelConfig.check_timer and ChannelConfig.check_limit of a channel
    void setCheckTimer(U8 channelId, U32 checkTimer, U8 checkLimit);

    //! Set ChannelConfig.tmp_dir of a channel
    void setTmpDir(U8 channelId, const char* tmpDir);

    //! Temp file a reception from TEST_GROUND_EID writes until its checksum is verified
    Fw::String rxTempFile(U8 channelId, TransactionSeq transactionSeq);

    //! Send part of a file, then go quiet until the reception is given up
    void runRxInactivityCase(Cfdp::Class::T cfdpClass, TransactionSeq transactionSeq, Cfdp::Keep::T keep);

    //! Class 2 file data with no Metadata PDU, left until the reception is given up
    void runRxWithoutMetadataCase(TransactionSeq transactionSeq, Cfdp::Keep::T keep);

    //! Class 1 reception ended by a File Data (or EOF) PDU that fails to deserialize
    void runClass1RxMalformedPduCase(bool malformedEof, TransactionSeq transactionSeq, Cfdp::Keep::T keep);

    //! Ways a Class 2 reception fails on a late Metadata PDU while its data is in the temporary file
    enum class LateMetadataFailure { EOF_SIZE_MISMATCH, DATA_PAST_SIZE, MOVE_FAILED };

    //! Class 2 reception that fails on a late Metadata PDU naming an existing file as destination
    void runClass2RxLateMetadataCase(LateMetadataFailure failure, TransactionSeq transactionSeq, Cfdp::Keep::T keep);

    //! Class 2 reception whose file cannot be reopened for the checksum pass
    void runClass2RxCrcReopenFailedCase(TransactionSeq transactionSeq, Cfdp::Keep::T keep);

    //! Reception in progress ended by the AbandonTransaction command
    void runRxAbandonCase(Cfdp::Class::T cfdpClass, TransactionSeq transactionSeq, Cfdp::Keep::T keep);

    //! Create test file and verify size matches expected
    void createAndVerifyTestFile(const char* filePath, FwSizeType expectedFileSize, FwSizeType& actualFileSize);

    //! Setup TX transaction and verify initial state (command-based)
    //! Play back a directory holding one over-long and one short entry; exactly one of the
    //! source (sourceTooLong) or destination path must exceed MaxFilePathSize
    void runPlaybackPathTooLongCase(const char* srcDir,
                                    const char* dstDir,
                                    const char* longEntry,
                                    const char* shortEntry,
                                    bool sourceTooLong);

    void setupTxTransaction(const char* srcFile,
                            const char* dstFile,
                            U8 channelId,
                            EntityId destEid,
                            Cfdp::Class cfdpClass,
                            U8 priority,
                            TxnState expectedState,
                            TransactionSetup& setup);

    //! Setup TX transaction and verify initial state (port-based)
    void setupTxPortTransaction(const char* srcFile,
                                const char* dstFile,
                                U8 channelId,
                                TxnState expectedState,
                                TransactionSetup& setup);

    //! Start a Class 2 RX transaction and deliver only the first segment of the file
    void startClass2RxWithPartialFile(const char* dstFile, U32 transactionSeq, TransactionSetup& setup);

    //! Deliver EOF (cancel) and check the EOF-ACK and FIN are pending
    void sendEofCancelAndExpectFinPending(TransactionSetup& setup, U32 transactionSeq);

    //! Run one 1 Hz cycle and dispatch
    void runOneCycle();

    //! True if the PDU sent at pduIndex on dataOut has the given type
    bool isSentPduType(FwIndexType pduIndex, Cfdp::PduTypeEnum::T pduType);

    //! Run cycles while the transaction is in R2, counting sent PDUs of one type
    //! @return number of PDUs of that type sent (stops at stopAtCount)
    U32 runCyclesCountingSentPdus(TransactionSetup& setup,
                                  Cfdp::PduTypeEnum::T pduType,
                                  U32 maxCycles,
                                  U32 stopAtCount);

    //! Run one cycle and check it sends exactly the ACK(EOF) for EOF (cancel)
    void expectNextCycleSendsEofAck(U32 transactionSeq);

    //! Run one cycle and check it sends exactly the FIN for EOF (cancel), carrying the given condition code
    void expectNextCycleSendsCancelFin(TransactionSetup& setup,
                                       U32 transactionSeq,
                                       Cfdp::ConditionCode expectedConditionCode);

    //! Deliver ACK(FIN) and check the transaction closes as cancelled
    void sendFinAckAndExpectClosed(TransactionSetup& setup, U32 transactionSeq);

    //! Tick until the transaction leaves R2 and check the FIN was retransmitted up to the ACK limit, with no NAK
    void expectFinRetransmittedUntilAckLimit(TransactionSetup& setup);

    //! Setup RX transaction via Metadata PDU and verify initial state
    void setupRxTransaction(const char* srcFile,
                            const char* dstFile,
                            U8 channelId,
                            EntityId sourceEid,
                            Cfdp::Class::T cfdpClass,
                            U32 fileSize,
                            U32 transactionSeq,
                            TxnState expectedState,
                            TransactionSetup& setup);

    //! Wait for transaction to be recycled by inactivity timer
    void waitForTransactionRecycle(U8 channelId, U32 expectedSeqNum);

    //! Abandon a transaction already finished (HOLD) and verify it is rejected without a second finish
    void abandonFinishedTransaction(U8 channelId, TransactionSeq transactionSeq);

    //! Complete Class 2 transaction handshake (EOF-ACK, FIN, FIN-ACK)
    void completeClass2Handshake(U8 channelId, EntityId destEid, U32 expectedSeqNum, Transaction* txn);

    //! Initiate a file transfer via SendFile port
    //! @param srcFile Source file path
    //! @param dstFile Destination file path
    //! @return SendFileResponse from port
    Svc::SendFileResponse invokeSendFilePort(const char* srcFile, const char* dstFile);

    //! Send and verify a Class 1 TX transaction (command-based only)
    //! @param srcFile Source file path
    //! @param dstFile Destination file path
    //! @param expectedFileSize Expected size of file to transfer
    void sendAndVerifyClass1Tx(const char* srcFile, const char* dstFile, FwSizeType expectedFileSize);

    //! Send and verify a Class 2 TX transaction
    //! @param initType How to initiate the transaction (command or port)
    //! @param srcFile Source file path
    //! @param dstFile Destination file path
    //! @param expectedFileSize Expected size of file to transfer
    //! @param simulateNak If true, simulate NAK response (optional, default false)
    void sendAndVerifyClass2Tx(TransactionInitType initType,
                               const char* srcFile,
                               const char* dstFile,
                               FwSizeType expectedFileSize,
                               bool simulateNak = false,
                               bool expectExactCounts = false);

    //! Receive and verify a Class 1 RX transaction
    //! @param srcFile Local file to read test data from
    //! @param dstFile Destination file path where received file will be written
    //! @param groundSrcFile Source filename from ground perspective
    //! @param expectedFileSize Expected size of file to receive
    //! @param channelId CFDP channel to run the transfer on (default channel 0)
    void sendAndVerifyClass1Rx(const char* srcFile,
                               const char* dstFile,
                               const char* groundSrcFile,
                               FwSizeType expectedFileSize,
                               U8 channelId = TEST_CHANNEL_ID_0);

    //! Receive and verify a Class 2 RX transaction
    //! @param srcFile Local file to read test data from
    //! @param dstFile Destination file path where received file will be written
    //! @param groundSrcFile Source filename from ground perspective
    //! @param expectedFileSize Expected size of file to receive
    //! @param simulateNak If true, simulate missing FileData to trigger NAK (optional, default false)
    //! @param expectExactCounts If true, assert exact counter values (single-transaction no-NAK only)
    //! @param channelId CFDP channel to run the transfer on (default channel 0)
    void sendAndVerifyClass2Rx(const char* srcFile,
                               const char* dstFile,
                               const char* groundSrcFile,
                               FwSizeType expectedFileSize,
                               bool simulateNak = false,
                               bool expectExactCounts = false,
                               U8 channelId = TEST_CHANNEL_ID_0);

    //! Verify FIN-ACK PDU at given index
    void verifyFinAckPdu(FwIndexType pduIndex, EntityId sourceEid, EntityId destEid, U32 expectedSeqNum);

    //! Verify Metadata PDU at specific index in port history
    void verifyMetadataPduAtIndex(FwIndexType pduIndex,
                                  const TransactionSetup& setup,
                                  FwSizeType fileSize,
                                  const char* srcFile,
                                  const char* dstFile,
                                  Cfdp::Class::T cfdpClass);

    //! Verify multiple FileData PDUs in sequence
    void verifyMultipleFileDataPdus(FwIndexType startIndex,
                                    U8 numPdus,
                                    const TransactionSetup& setup,
                                    U16 dataPerPdu,
                                    const char* srcFile,
                                    Cfdp::Class::T cfdpClass);

    //! Clean up test file (remove and verify)
    void cleanupTestFile(const char* filePath);

    //! Shared body for the queued-downlink finish regression tests
    //! @param viaAbandon true to finish via ABANDON_TRANSACTION, false via an uplinked early FIN
    void queuedTxFinishedNoHang(bool viaAbandon);

    //! Start a Class 2 downlink and leave it on TXA in FILEDATA with one FileData PDU sent
    void startActiveClass2Tx(const char* srcFile, TransactionSetup& setup);

    //! Verify received file matches expected data
    void verifyReceivedFile(const char* filePath, const U8* expectedData, FwSizeType expectedSize);

    //! Set buffer allocation failure flag for testing
    void setFailBufferAllocation(bool fail);

  private:
    // ----------------------------------------------------------------------
    // Member variables
    // ----------------------------------------------------------------------

    //! The component under test
    CfdpManager component;

    //! Memory allocator for component
    Fw::MallocAllocator m_allocator;

    //! Largest buffer a PDU send may request: a MaxPduSize PDU plus its packet descriptor
    static constexpr FwSizeType MAX_PDU_BUFFER_SIZE = MaxPduSize + CfdpManager::PACKET_DESCRIPTOR_SIZE;

    //! Reusable buffer for allocation handler
    U8 m_internalDataBuffer[MAX_PDU_BUFFER_SIZE];

    //! Storage for PDU copies (to avoid buffer reuse issues)
    static constexpr FwSizeType MAX_PDU_COPIES = 100;
    U8 m_pduCopyStorage[MAX_PDU_COPIES][MAX_PDU_BUFFER_SIZE];
    FwSizeType m_pduCopyCount;

    //! Flag to simulate buffer allocation failure for testing
    bool m_failBufferAllocation;

  public:
    // ----------------------------------------------------------------------
    // Rules (group: Cfdp)
    // ----------------------------------------------------------------------

    //! Send a file without acknowledgment
    FW_RBT_DEFINE_RULE(CfdpManagerTester, Cfdp, SendClass1);
    //! Send a file with acknowledgment, to a peer that loses some of it
    FW_RBT_DEFINE_RULE(CfdpManagerTester, Cfdp, SendClass2);
    //! Receive a file without acknowledgment
    FW_RBT_DEFINE_RULE(CfdpManagerTester, Cfdp, ReceiveClass1);
    //! Receive a file with acknowledgment, with parts that come late
    FW_RBT_DEFINE_RULE(CfdpManagerTester, Cfdp, ReceiveClass2);
    //! Send a file that another component asks for through the port
    FW_RBT_DEFINE_RULE(CfdpManagerTester, Cfdp, SendFromPort);
    //! Send a command for a channel that does not exist
    FW_RBT_DEFINE_RULE(CfdpManagerTester, Cfdp, InvalidChannel);
    //! Send a command for a transaction that does not exist
    FW_RBT_DEFINE_RULE(CfdpManagerTester, Cfdp, UnknownTransaction);
    //! Reset the counters
    FW_RBT_DEFINE_RULE(CfdpManagerTester, Cfdp, ResetCounters);
    //! Ask through the port for a part of a file, which the component does not send
    FW_RBT_DEFINE_RULE(CfdpManagerTester, Cfdp, PartialFromPort);
    //! Receive bytes that are no PDU
    FW_RBT_DEFINE_RULE(CfdpManagerTester, Cfdp, ReceiveGarbage);
    //! Ping the component
    FW_RBT_DEFINE_RULE(CfdpManagerTester, Cfdp, Ping);

    void runRandomRules(U32 steps);

    // ----------------------------------------------------------------------
    // Tests with a fixed order
    // ----------------------------------------------------------------------
    //! Take over the buffers of the component
    void rulesSetUp();

    //! Free the buffers and remove the files of the rules
    void rulesTearDown();

    //! Send the files of a directory
    void rulesTestPlayback();

    //! Send the files of a directory each time that there are files
    void rulesTestPoll();

    //! Freeze a channel, and let it go
    void rulesTestFlow();

    //! Suspend, resume, cancel and abandon a transaction
    void rulesTestTransactionCommands();

    //! Ask through the port for more files than the component holds
    void rulesTestFileInQueue();

    //! Receive more files on one channel than the channel remembers
    void rulesTestManyTransactions();

    //! Receive a file with more gaps than the component remembers
    void rulesTestManyGaps();

    //! Start to receive a file, and then hear nothing more of it
    void rulesTestRxInactivity(Class::T cfdpClass);

    //! Cancel or abandon a transaction that receives a file
    void rulesTestRxCancel(Class::T cfdpClass, bool abandon);

    //! Receive an EOF that does not agree with the file
    void rulesTestRxBadEof(Class::T cfdpClass, U32 what);

    //! Receive the file data and the EOF of a class 2 file before the metadata
    void rulesTestRxLateMetadata();

    //! Send a class 2 file to a peer that says nothing
    void rulesTestTxSilentPeer();

    //! Send a file to a peer that answers with PDUs that the transaction does not expect
    void rulesTestTxUnexpected(Class::T cfdpClass);

    //! Receive PDUs that are cut short, for transactions that are active
    void rulesTestTruncated();

    //! Run the component when there are no buffers for the PDUs
    void rulesTestNoBuffers();

  public:
    // ----------------------------------------------------------------------
    // Rules helpers and shadow model. The rules check only what leaves the
    // component: PDUs, events, telemetry, command responses and files.
    // ----------------------------------------------------------------------

    //! The kinds of PDU, from the bytes on the wire
    enum RulesPduKind : U32 { KIND_FILE_DATA, KIND_EOF, KIND_FIN, KIND_ACK, KIND_METADATA, KIND_NAK, KIND_UNKNOWN };

  private:
    bool m_rulesActive = false;  //!< Whether the rules took over the buffers of the component

    // ----------------------------------------------------------------------
    // Ports that hold buffers
    // ----------------------------------------------------------------------
    //! The rules give the component a buffer of its own for each request
    Fw::Buffer rulesBufferAllocate(FwIndexType portNum, FwSizeType size);

    //! The rules keep the bytes of a PDU, and the buffer to give back
    void rulesDataOut(FwIndexType portNum, Fw::Buffer& fwBuffer);

    void from_bufferDeallocate_handler(FwIndexType portNum, Fw::Buffer& fwBuffer) override;

    void from_dataInReturn_handler(FwIndexType portNum, Fw::Buffer& fwBuffer) override;

    // ----------------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------------

    //! One PDU that the component sent, without the packet descriptor
    struct RulesSent {
        FwIndexType channel;
        std::vector<U8> bytes;
    };

    //! Run the component until its queue is empty
    void rulesDrain();

    //! Run one cycle of the component, and give back the buffers of the PDUs that it sent
    void rulesCycle();

    //! The PDUs that the component sent in some cycles
    struct RulesTally {
        U32 kinds[KIND_UNKNOWN + 1] = {};
        std::vector<RulesSent> all;
    };

    //! Run cycles of the component, and count the PDUs that it sends
    void rulesRunCycles(U32 cycles, RulesTally& tally);

    //! Send the metadata of a file to the component
    void rulesStartReceive(Class::T cfdpClass, FwIndexType channel, U32 bytes, TransactionSeq& seq);

    //! Take the PDUs that the component sent since the last call
    std::vector<RulesSent> rulesTakeSent();

    //! The kind of a PDU
    static RulesPduKind rulesKindOf(const std::vector<U8>& bytes);

    //! Read a PDU that the component sent
    template <typename PDU>
    static void rulesReadPdu(const std::vector<U8>& bytes, PDU& pdu);

    //! Send a PDU to the component
    template <typename PDU>
    void rulesSendPdu(FwIndexType channel, const PDU& pdu, FwSizeType cut = 0);

    //! Send bytes to the component
    void rulesSendBytes(FwIndexType channel, U8* bytes, FwSizeType size);

    //! Fill the file contents with random bytes
    void rulesPickContents();

    //! The size of the file data in one PDU: the default of the OutgoingFileChunkSize parameter
    static U32 rulesChunkSize();

    //! Write the file contents to a file
    void rulesWriteFile(const char* name);

    //! The name of a file of the directory
    static Fw::String rulesDirectoryFile(U32 index);

    //! Write the files of the directory
    void rulesWriteDirectory();

    //! Run the component, and check the number of class 1 files that it sends
    void rulesCountFilesSent(FwIndexType channel, U32 files);

    //! Check that a file has the file contents
    void rulesCheckFile(const char* name);

    //! The checksum of the file contents
    U32 rulesChecksum() const;

    //! Send a file from the component to the test
    //! \param cfdpClass The class of the transaction
    //! \param fromPort Ask for the file through the port. The class is then the default of the
    //!        FileInDefaultClass parameter, which is class 2.
    void rulesSendFile(Class::T cfdpClass, bool fromPort = false);

    //! Send a file from the test to the component
    //! \param cfdpClass The class of the transaction
    //! \param onChannel The channel, or -1 for any channel
    //! \param bytes The size of the file, or 0 for any size
    //! \param partBytes The size of the file data in one PDU, or 0 for any size
    //! \param alternate Hold each second part of the file until the component asks for it
    void rulesReceiveFile(Class::T cfdpClass,
                          FwIndexType onChannel = -1,
                          U32 bytes = 0,
                          U32 partBytes = 0,
                          bool alternate = false);

    //! Send one part of the file contents to the component
    void rulesSendFileData(FwIndexType channel, Class::T cfdpClass, TransactionSeq seq, U32 offset, U32 size);

  private:
    std::set<U8*> m_rulesAllocated;           //!< The buffers that the component holds
    std::vector<RulesSent> m_rulesSent;       //!< The PDUs that the component sent
    std::vector<Fw::Buffer> m_rulesToReturn;  //!< The buffers of the PDUs that the component sent
    U32 m_rulesReturned = 0;                  //!< The buffers that the component gave back
    U32 m_rulesCmdSeq = 0;                    //!< The sequence number of the last command

    // The model
    bool m_rulesNoBuffers = false;      //!< There is no buffer for a PDU
    U32 m_rulesBuffersLeft = 0;         //!< When not zero, the buffers before there is no buffer
    TransactionSeq m_rulesNextSeq = 1;  //!< The sequence number of the next transaction that the component starts
    TransactionSeq m_rulesPeerSeq = 0;  //!< The sequence number of the last transaction that the test started
    std::vector<U8> m_rulesContents;    //!< The bytes of the file of the transaction
};

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc

#endif
