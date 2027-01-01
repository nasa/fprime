// ======================================================================
// \title  CfdpManagerTestMain.cpp
// \author Brian Campuzano
// \brief  cpp file for CfdpManager component test main function
// ======================================================================

#include "CfdpManagerTester.hpp"
#include "Fw/Test/UnitTest.hpp"
#include "STest/Random/Random.hpp"

TEST(Pdu, MetaDataPdu) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testMetaDataPdu();
}

TEST(Pdu, FileDataPdu) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testFileDataPdu();
}

TEST(Pdu, EofPdu) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testEofPdu();
}

TEST(Pdu, FinPdu) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testFinPdu();
}

TEST(Pdu, AckPdu) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testAckPdu();
}

TEST(Pdu, NakPdu) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testNakPdu();
}

TEST(Pdu, NakPduSegmentCountLimit) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testNakPduSegmentCountLimit();
}

TEST(Transaction, Class1TxNominal) {
    REQUIREMENT("CFDP-001");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass1TxNominal();
}

TEST(Transaction, Class1TxWideEidFileDataPduSizing) {
    REQUIREMENT("CFDP-001");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass1TxWideEidFileDataPduSizing();
}

TEST(Transaction, Class2TxNominal) {
    REQUIREMENT("CFDP-002");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2TxNominal();
}

TEST(Transaction, Class2TxNack) {
    REQUIREMENT("CFDP-002");
    REQUIREMENT("CFDP-003");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2TxNack();
}

TEST(Transaction, Class2TxLateFinAck) {
    REQUIREMENT("CFDP-002");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2TxLateFinAck();
}

TEST(Transaction, Class2TxQueuedEarlyFinNoHang) {
    REQUIREMENT("CFDP-005");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2TxQueuedEarlyFinNoHang();
}

TEST(Transaction, Class2TxQueuedAbandonNoHang) {
    REQUIREMENT("CFDP-005");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2TxQueuedAbandonNoHang();
}

TEST(Transaction, Class2TxInactivityReleasesCommandedSlot) {
    REQUIREMENT("CFDP-009");
    REQUIREMENT("CFDP-011");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2TxInactivityReleasesCommandedSlot();
}

TEST(Transaction, Class2TxInactivityNotifiesPortRequester) {
    REQUIREMENT("CFDP-009");
    REQUIREMENT("CFDP-011");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2TxInactivityNotifiesPortRequester();
}

TEST(Transaction, Class2TxInactivityReleasesPlaybackCount) {
    REQUIREMENT("CFDP-009");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2TxInactivityReleasesPlaybackCount();
}

TEST(Transaction, Class2TxHoldRecycleDoesNotFinishTwice) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2TxHoldRecycleDoesNotFinishTwice();
}

TEST(Transaction, Class2TxMalformedEarlyFinNoSpin) {
    REQUIREMENT("CFDP-013");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2TxMalformedEarlyFinNoSpin();
}

TEST(Transaction, Class2TxThrottledNakMetadataYields) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2TxThrottledNakMetadataYields();
}

TEST(Transaction, Class2TxThrottledNakChunkRetries) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2TxThrottledNakChunkRetries();
}

TEST(Transaction, Class2TxThrottledInitialMetadataYields) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2TxThrottledInitialMetadataYields();
}

TEST(Transaction, PlaybackThrottledMetadataYields) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testPlaybackThrottledMetadataYields();
}

TEST(Transaction, TxCycleNoProgressFailsTransaction) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testTxCycleNoProgressFailsTransaction();
}

TEST(Transaction, Class1RxNominal) {
    REQUIREMENT("CFDP-001");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass1RxNominal();
}

TEST(Transaction, Class2RxNominal) {
    REQUIREMENT("CFDP-002");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxNominal();
}

TEST(Transaction, Class2RxNack) {
    REQUIREMENT("CFDP-002");
    REQUIREMENT("CFDP-003");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxNack();
}

TEST(Transaction, Class2TxPortBased) {
    REQUIREMENT("CFDP-002");
    REQUIREMENT("CFDP-011");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2TxPortBased();
}

TEST(Transaction, Class2TxPortBasedNack) {
    REQUIREMENT("CFDP-002");
    REQUIREMENT("CFDP-003");
    REQUIREMENT("CFDP-011");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2TxPortBasedNack();
}

TEST(Transaction, Class2RxZeroLengthFile) {
    REQUIREMENT("CFDP-002");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxZeroLengthFile();
}

TEST(Transaction, Class2RxFileDataOffsetOverflow) {
    REQUIREMENT("CFDP-013");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxFileDataOffsetOverflow();
}

TEST(Transaction, Class2RxDataBeforeMdPastDeclaredSize) {
    REQUIREMENT("CFDP-013");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxDataBeforeMdPastDeclaredSize();
}

TEST(Transaction, Class2RxDataBeforeMdAtDeclaredSize) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxDataBeforeMdAtDeclaredSize();
}

TEST(Transaction, Class1TxSourceTruncated) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass1TxSourceTruncated();
}

TEST(Transaction, Class2TxSourceTruncated) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2TxSourceTruncated();
}

TEST(Transaction, Class2RxTruncatedFileDataCrcSpin) {
    REQUIREMENT("CFDP-013");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxTruncatedFileDataCrcSpin();
}

TEST(Transaction, Class2RxCrcShortFile) {
    REQUIREMENT("CFDP-004");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxCrcShortFile();
}

TEST(Transaction, Class2RxChunkListAboveNakMaxSegments) {
    REQUIREMENT("CFDP-003");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxChunkListAboveNakMaxSegments();
}

// Regression test for GHSA-mh5x-2m6h-8267: a zero-length FileData segment must not assert/FATAL
TEST(Transaction, Class2RxZeroLengthFileData) {
    REQUIREMENT("CFDP-013");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxZeroLengthFileData();
}

TEST(Transaction, Class2RxEofCancelSendsFin) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxEofCancelSendsFin();
}

TEST(Transaction, Class2RxEofCancelFinRetransmit) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxEofCancelFinRetransmit();
}

TEST(Transaction, Class2RxEofCancelAfterNakRetries) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxEofCancelAfterNakRetries();
}

TEST(Transaction, Class2RxEofCancelWithNakPending) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxEofCancelWithNakPending();
}

TEST(Transaction, Class2RxEofCancelKeepsEarlierError) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxEofCancelKeepsEarlierError();
}

TEST(Transaction, Class1RxFailedKeepsExistingDestination) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass1RxFailedKeepsExistingDestination();
}

TEST(Transaction, Class2RxFailedKeepsExistingDestination) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxFailedKeepsExistingDestination();
}

TEST(Transaction, Class1RxVerifiedReplacesExistingDestination) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass1RxVerifiedReplacesExistingDestination();
}

TEST(Transaction, Class1RxRepeatedFileDataCompletes) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass1RxRepeatedFileDataCompletes();
}

TEST(Transaction, Class1RxFileDataAfterEofCompletes) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass1RxFileDataAfterEofCompletes();
}

TEST(Transaction, Class1RxMissingFileDataAfterEofCheckLimit) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass1RxMissingFileDataAfterEofCheckLimit();
}

TEST(Transaction, Class1RxFileDataBetweenCheckExpirationsCompletes) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass1RxFileDataBetweenCheckExpirationsCompletes();
}

TEST(Transaction, Class1RxCancelEofAfterEofEndsReception) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass1RxCancelEofAfterEofEndsReception();
}

TEST(Transaction, Class1RxMoreExtentsThanChunkListFails) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass1RxMoreExtentsThanChunkListFails();
}

TEST(Transaction, Class1RxFileDataBeforeMetadataReported) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass1RxFileDataBeforeMetadataReported();
}

TEST(Transaction, Class1RxSuspendRejected) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass1RxSuspendRejected();
}

TEST(Transaction, RxTickedAfterThrottleWithDequeueDisabled) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testRxTickedAfterThrottleWithDequeueDisabled();
}

TEST(Transaction, Class1RxChecksumMismatchRemovesFile) {
    REQUIREMENT("CFDP-004");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass1RxChecksumMismatchRemovesFile();
}

TEST(Transaction, Class1RxSizeMismatchRemovesFile) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass1RxSizeMismatchRemovesFile();
}

TEST(Transaction, Class2RxChecksumMismatchRemovesFile) {
    REQUIREMENT("CFDP-004");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxChecksumMismatchRemovesFile();
}

TEST(Transaction, Class1RxInactivityRemovesFile) {
    REQUIREMENT("CFDP-009");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass1RxInactivityRemovesFile();
}

TEST(Transaction, Class2RxStalledRemovesFile) {
    REQUIREMENT("CFDP-003");
    REQUIREMENT("CFDP-008");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxStalledRemovesFile();
}

TEST(Transaction, Class2RxWithoutMetadataRemovesTempFile) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxWithoutMetadataRemovesTempFile();
}

TEST(Transaction, Class1RxChecksumMismatchRetainsFile) {
    REQUIREMENT("CFDP-004");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass1RxChecksumMismatchRetainsFile();
}

TEST(Transaction, Class1RxInactivityRetainsFile) {
    REQUIREMENT("CFDP-009");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass1RxInactivityRetainsFile();
}

TEST(Transaction, Class2RxStalledRetainsFile) {
    REQUIREMENT("CFDP-003");
    REQUIREMENT("CFDP-008");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxStalledRetainsFile();
}

TEST(Transaction, Class2RxWithoutMetadataRetainsTempFile) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxWithoutMetadataRetainsTempFile();
}

TEST(Transaction, Class1RxVerifiedFileKeptWhenDiscarding) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass1RxVerifiedFileKeptWhenDiscarding();
}

TEST(Transaction, Class1RxFileCreateFailureReportsFailed) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass1RxFileCreateFailureReportsFailed();
}

TEST(Transaction, Class1RxMalformedFileDataRemovesFile) {
    REQUIREMENT("CFDP-013");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass1RxMalformedFileDataRemovesFile();
}

TEST(Transaction, Class1RxMalformedFileDataRetainsFile) {
    REQUIREMENT("CFDP-013");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass1RxMalformedFileDataRetainsFile();
}

TEST(Transaction, Class1RxMalformedEofRemovesFile) {
    REQUIREMENT("CFDP-013");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass1RxMalformedEofRemovesFile();
}

TEST(Transaction, Class1RxMalformedEofRetainsFile) {
    REQUIREMENT("CFDP-013");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass1RxMalformedEofRetainsFile();
}

TEST(Transaction, Class2RxLateMetadataEofSizeMismatchRemovesOnlyTempFile) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxLateMetadataEofSizeMismatchRemovesOnlyTempFile();
}

TEST(Transaction, Class2RxLateMetadataEofSizeMismatchRetainsTempFile) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxLateMetadataEofSizeMismatchRetainsTempFile();
}

TEST(Transaction, Class2RxLateMetadataDataPastSizeRemovesOnlyTempFile) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxLateMetadataDataPastSizeRemovesOnlyTempFile();
}

TEST(Transaction, Class2RxMoveFailedRemovesTempFile) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxMoveFailedRemovesTempFile();
}

TEST(Transaction, Class2RxMoveFailedRetainsTempFile) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxMoveFailedRetainsTempFile();
}

TEST(Transaction, Class2RxCrcReopenFailedRemovesFile) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxCrcReopenFailedRemovesFile();
}

TEST(Transaction, Class2RxCrcReopenFailedRetainsFile) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxCrcReopenFailedRetainsFile();
}

TEST(Transaction, Class1RxAbandonRemovesFile) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass1RxAbandonRemovesFile();
}

TEST(Transaction, Class2RxAbandonRemovesFile) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxAbandonRemovesFile();
}

TEST(Transaction, Class2RxAbandonRetainsFile) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxAbandonRetainsFile();
}

TEST(Transaction, MultipleTransactionsInSeries) {
    REQUIREMENT("CFDP-001");
    REQUIREMENT("CFDP-002");
    REQUIREMENT("CFDP-011");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testMultipleTransactionsInSeries();
}

TEST(Command, SendFileZeroLength) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testSendFileZeroLength();
}

TEST(Command, SendFileNonExistent) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testSendFileNonExistent();
}

TEST(Command, SendFileTooLarge) {
    REQUIREMENT("CFDP-016");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testSendFileTooLarge();
}

TEST(Command, SendFileMaxRepresentableSize) {
    REQUIREMENT("CFDP-016");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testSendFileMaxRepresentableSize();
}

TEST(Command, PollDirectoryFileTooLarge) {
    REQUIREMENT("CFDP-016");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testPollDirectoryFileTooLarge();
}

TEST(Command, StopPollDirNotActive) {
    REQUIREMENT("CFDP-007");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testStopPollDirNotActive();
}

TEST(Command, StopPollDirActive) {
    REQUIREMENT("CFDP-007");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testStopPollDirActive();
}

TEST(Command, SendFileInvalidChannel) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testSendFileInvalidChannel();
}

TEST(Command, PlaybackDirectoryNominal) {
    REQUIREMENT("CFDP-006");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testPlaybackDirectoryNominal();
}

TEST(Command, PlaybackDirectoryInvalidChannel) {
    REQUIREMENT("CFDP-006");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testPlaybackDirectoryInvalidChannel();
}

TEST(Command, PlaybackDirectoryOpenFailed) {
    REQUIREMENT("CFDP-006");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testPlaybackDirectoryOpenFailed();
}

TEST(Command, PollDirectoryNominal) {
    REQUIREMENT("CFDP-007");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testPollDirectoryNominal();
}

TEST(Command, PollDirectoryInvalidChannel) {
    REQUIREMENT("CFDP-007");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testPollDirectoryInvalidChannel();
}

TEST(Command, PollDirectoryBusy) {
    REQUIREMENT("CFDP-007");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testPollDirectoryBusy();
}

TEST(Command, PollDirectoryInvalidInterval) {
    REQUIREMENT("CFDP-007");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testPollDirectoryInvalidInterval();
}

TEST(Command, PollDirectoryTimerExpiry) {
    REQUIREMENT("CFDP-007");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testPollDirectoryTimerExpiry();
}

TEST(Command, SetChannelFlowNominal) {
    REQUIREMENT("CFDP-012");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testSetChannelFlowNominal();
}

TEST(Command, SetChannelFlowInvalidChannel) {
    REQUIREMENT("CFDP-012");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testSetChannelFlowInvalidChannel();
}

TEST(Command, SuspendResumeTransactionNominal) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testSuspendResumeTransactionNominal();
}

TEST(Command, SuspendResumeTransactionInvalidChannel) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testSuspendResumeTransactionInvalidChannel();
}

TEST(Command, SuspendResumeTransactionNotFound) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testSuspendResumeTransactionNotFound();
}

TEST(Command, CancelTransactionNominal) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testCancelTransactionNominal();
}

TEST(Command, CancelTransactionInvalidChannel) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testCancelTransactionInvalidChannel();
}

TEST(Command, AbandonTransactionNominal) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testAbandonTransactionNominal();
}

TEST(Command, AbandonTransactionInvalidChannel) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testAbandonTransactionInvalidChannel();
}

TEST(Command, AbandonTransactionTwice) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testAbandonTransactionTwice();
}

TEST(Command, AbandonTransactionAfterCompletion) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testAbandonTransactionAfterCompletion();
}

TEST(Command, AbandonPlaybackTransactionAfterCompletion) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testAbandonPlaybackTransactionAfterCompletion();
}

TEST(Command, ResetCountersSingleChannel) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testResetCountersSingleChannel();
}

TEST(Command, ResetCountersAllChannels) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testResetCountersAllChannels();
}

TEST(Parameter, LocalEidSetGet) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testParamLocalEidSetGet();
}

TEST(Parameter, LocalEidDefault) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testParamLocalEidDefault();
}

TEST(Parameter, OutgoingFileChunkSizeSetGet) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testParamOutgoingFileChunkSizeSetGet();
}

TEST(Parameter, OutgoingFileChunkSizeDefault) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testParamOutgoingFileChunkSizeDefault();
}

TEST(Parameter, RxCrcCalcBytesPerCycleSetGet) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testParamRxCrcCalcBytesPerCycleSetGet();
}

TEST(Parameter, RxCrcCalcBytesPerCycleDefault) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testParamRxCrcCalcBytesPerCycleDefault();
}

TEST(Parameter, FileInDefaultChannelSetGet) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testParamFileInDefaultChannelSetGet();
}

TEST(Parameter, FileInDefaultChannelDefault) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testParamFileInDefaultChannelDefault();
}

TEST(Parameter, FileInDefaultDestEntityIdSetGet) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testParamFileInDefaultDestEntityIdSetGet();
}

TEST(Parameter, FileInDefaultDestEntityIdDefault) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testParamFileInDefaultDestEntityIdDefault();
}

TEST(Parameter, FileInDefaultClassSetGet) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testParamFileInDefaultClassSetGet();
}

TEST(Parameter, FileInDefaultClassDefault) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testParamFileInDefaultClassDefault();
}

TEST(Parameter, FileInDefaultKeepSetGet) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testParamFileInDefaultKeepSetGet();
}

TEST(Parameter, FileInDefaultKeepDefault) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testParamFileInDefaultKeepDefault();
}

TEST(Parameter, FileInDefaultPrioritySetGet) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testParamFileInDefaultPrioritySetGet();
}

TEST(Parameter, FileInDefaultPriorityDefault) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testParamFileInDefaultPriorityDefault();
}

TEST(ParameterTelemetry, LocalEid) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testTlmLocalEid();
}

TEST(ParameterTelemetry, OutgoingFileChunkSize) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testTlmOutgoingFileChunkSize();
}

TEST(ParameterTelemetry, RxCrcCalcBytesPerCycle) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testTlmRxCrcCalcBytesPerCycle();
}

TEST(ParameterTelemetry, PostInactivitySendRetries) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testTlmPostInactivitySendRetries();
}

TEST(ParameterTelemetry, FileInDefaultChannel) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testTlmFileInDefaultChannel();
}

TEST(ParameterTelemetry, FileInDefaultDestEntityId) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testTlmFileInDefaultDestEntityId();
}

TEST(ParameterTelemetry, FileInDefaultClass) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testTlmFileInDefaultClass();
}

TEST(ParameterTelemetry, FileInDefaultKeep) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testTlmFileInDefaultKeep();
}

TEST(ParameterTelemetry, FileInDefaultPriority) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testTlmFileInDefaultPriority();
}

TEST(ParameterTelemetry, ChannelConfig) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testTlmChannelConfig();
}

TEST(ParameterTelemetry, UnknownIdAsserts) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testParameterUpdatedUnknownIdAsserts();
}

TEST(Port, DataReturnInChannel0) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testDataReturnInChannel0();
}

TEST(Port, DataReturnInChannel1) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testDataReturnInChannel1();
}

TEST(MultiChannel, Class1RxNominalChannel1) {
    REQUIREMENT("CFDP-001");
    REQUIREMENT("CFDP-005");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass1RxNominalChannel1();
}

TEST(MultiChannel, Class2RxNominalChannel1) {
    REQUIREMENT("CFDP-002");
    REQUIREMENT("CFDP-005");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testClass2RxNominalChannel1();
}

TEST(Event, TxFileQueued) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testTxFileQueuedEvent();
}

TEST(Event, TxFileTransferStarted) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testTxFileTransferStartedEvent();
}

TEST(Event, MetadataReceived) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testMetadataReceivedEvent();
}

TEST(Event, BuffersExhausted) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testBuffersExhaustedEvent();
}

TEST(Event, BuffersExhaustedThrottle) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testBuffersExhaustedThrottle();
}

TEST(Event, FailPduHeaderDeserialization) {
    REQUIREMENT("CFDP-013");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testFailPduHeaderDeserializationEvent();
}

TEST(Event, FailPduHeaderDeserializationUnsupportedVersion) {
    REQUIREMENT("CFDP-013");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testFailPduHeaderDeserializationUnsupportedVersionEvent();
}

TEST(Event, FailMetadataPduDeserialization) {
    REQUIREMENT("CFDP-013");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testFailMetadataPduDeserializationEvent();
}

TEST(Event, RxFileCreateFailed) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testRxFileCreateFailedEvent();
}

TEST(Event, RxCrcMismatch) {
    REQUIREMENT("CFDP-004");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testRxCrcMismatchEvent();
}

TEST(Event, RxFileSizeMismatch) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testRxFileSizeMismatchEvent();
}

TEST(Event, RxFileDataOutOfBounds) {
    REQUIREMENT("CFDP-013");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testRxFileDataOutOfBoundsEvent();
}

TEST(Event, RxEofCancelReceived) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testRxEofCancelReceivedEvent();
}

TEST(Event, RxTransactionLimitReached) {
    REQUIREMENT("CFDP-005");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testRxTransactionLimitReachedEvent();
}

TEST(Event, OrphanPdusDoNotHoldSlots) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testOrphanPdusDoNotHoldSlots();
}

TEST(Event, RxCapReservesTxCapacity) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testRxCapReservesTxCapacity();
}

TEST(Event, InvalidDestinationEid) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testInvalidDestinationEidEvent();
}

TEST(Event, MaxTxTransactionsReached) {
    REQUIREMENT("CFDP-005");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testMaxTxTransactionsReachedEvent();
}

TEST(Event, FileRemoveFailed) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testFileRemoveFailedEvent();
}

TEST(Event, PlaybackDirOpenFailed) {
    REQUIREMENT("CFDP-006");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testPlaybackDirOpenFailedEvent();
}

TEST(Event, FailFileDataPduDeserialization) {
    REQUIREMENT("CFDP-013");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testFailFileDataPduDeserializationEvent();
}

TEST(Event, FailEofPduDeserialization) {
    REQUIREMENT("CFDP-013");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testFailEofPduDeserializationEvent();
}

TEST(Event, FailAckPduDeserialization) {
    REQUIREMENT("CFDP-013");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testFailAckPduDeserializationEvent();
}

TEST(Event, FailFinPduDeserialization) {
    REQUIREMENT("CFDP-013");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testFailFinPduDeserializationEvent();
}

TEST(Event, FailNakPduDeserialization) {
    REQUIREMENT("CFDP-013");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testFailNakPduDeserializationEvent();
}

// Category A: New RX Error Tests
TEST(Event, RxEofWithError) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testRxEofWithErrorEvent();
}

TEST(Event, RxEofMdSizeMismatch) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testRxEofMdSizeMismatchEvent();
}

TEST(Event, RxInvalidDirectiveCode) {
    REQUIREMENT("CFDP-013");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testRxInvalidDirectiveCodeEvent();
}

TEST(Event, RxInactivityTimeout) {
    REQUIREMENT("CFDP-009");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testRxInactivityTimeoutEvent();
}

TEST(Event, RxAckLimitReached) {
    REQUIREMENT("CFDP-008");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testRxAckLimitReachedEvent();
}

TEST(Event, RxNakLimitReached) {
    REQUIREMENT("CFDP-008");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testRxNakLimitReachedEvent();
}

TEST(Event, UnhandledPduInIdleState) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testUnhandledPduInIdleStateEvent();
}

TEST(Event, TxInvalidDirectiveCode) {
    REQUIREMENT("CFDP-013");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testTxInvalidDirectiveCodeEvent();
}

TEST(Event, TxEarlyFinReceived) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testTxEarlyFinReceivedEvent();
}

TEST(Event, TxNonFileDirectivePduReceived) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testTxNonFileDirectivePduReceivedEvent();
}

TEST(Event, TxInvalidNakPdu) {
    REQUIREMENT("CFDP-013");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testTxInvalidNakPduEvent();
}

TEST(Event, TxInvalidSegmentRequests) {
    REQUIREMENT("CFDP-013");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testTxInvalidSegmentRequestsEvent();
}

TEST(Event, TxInactivityTimeout) {
    REQUIREMENT("CFDP-009");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testTxInactivityTimeoutEvent();
}

TEST(Event, TxAckLimitReached) {
    REQUIREMENT("CFDP-008");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testTxAckLimitReachedEvent();
}

TEST(Event, RxWriteFailed) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testRxWriteFailedEvent();
}

TEST(Event, RxSeekFailed) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testRxSeekFailedEvent();
}

TEST(Event, RxFileRenameFailed) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testRxFileRenameFailedEvent();
}

TEST(Event, TxFileSeekFailed) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testTxFileSeekFailedEvent();
}

TEST(Event, TxSendMetadataFailed) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testTxSendMetadataFailedEvent();
}

TEST(Event, RxTempFileCreated) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testRxTempFileCreatedEvent();
}

TEST(Event, DanglingFileHandleClosed) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testDanglingFileHandleClosedEvent();
}

TEST(Event, ResetFreedTransaction) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testResetFreedTransactionEvent();
}

TEST(Event, RxSeekCrcFailed) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testRxSeekCrcFailedEvent();
}

TEST(Event, RxReadCrcFailed) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testRxReadCrcFailedEvent();
}

TEST(Event, UnsupportedSendFileArguments) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testUnsupportedSendFileArgumentsEvent();
}

TEST(Event, SendFileInitiateFail) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testSendFileInitiateFailEvent();
}

TEST(Event, InvalidChannelPoll) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testInvalidChannelPollEvent();
}

TEST(Event, ChunklistUnavailable) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testChunklistUnavailableEvent();
}

TEST(Event, FailKeepFileMove) {
    REQUIREMENT("CFDP-010");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testFailKeepFileMoveEvent();
}

TEST(Event, FailPduSerialization) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testFailPduSerializationEvent();
}

TEST(Event, FailPollFileMove) {
    REQUIREMENT("CFDP-010");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testFailPollFileMoveEvent();
}

TEST(Event, KeepFileMoveToDirectory) {
    REQUIREMENT("CFDP-010");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testKeepFileMoveToDirectory();
}

TEST(Event, PollFileMoveToDirectory) {
    REQUIREMENT("CFDP-010");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testPollFileMoveToDirectory();
}

TEST(Event, KeepFileMoveOverlongPath) {
    REQUIREMENT("CFDP-010");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testKeepFileMoveOverlongPath();
}

TEST(Event, FileDataSegmentMetadata) {
    REQUIREMENT("CFDP-013");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testFileDataSegmentMetadataEvent();
}

TEST(Event, PlaybackDirReadFailed) {
    REQUIREMENT("CFDP-006");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testPlaybackDirReadFailedEvent();
}

TEST(Event, PlaybackDirSlotUnavailable) {
    REQUIREMENT("CFDP-006");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testPlaybackDirSlotUnavailableEvent();
}

TEST(Event, PlaybackDirEntrySourcePathTooLong) {
    REQUIREMENT("CFDP-014");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testPlaybackDirEntrySourcePathTooLong();
}

TEST(Event, PlaybackDirEntryDestinationPathTooLong) {
    REQUIREMENT("CFDP-014");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testPlaybackDirEntryDestinationPathTooLong();
}

TEST(Timer, ZeroDurationExpiresOnFirstTick) {
    REQUIREMENT("CFDP-015");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testTimerZeroDurationExpiresOnFirstTick();
}

TEST(Timer, ZeroInactivityTimerExpiresOnFirstTick) {
    REQUIREMENT("CFDP-015");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testZeroInactivityTimerExpiresOnFirstTick();
}

TEST(Event, RxDestPathRejected) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testRxDestPathRejectedEvent();
}

TEST(Event, RxDestPathContained) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testRxDestPathContained();
}

TEST(Event, RxDestPathRejectedLateMetadata) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testRxDestPathRejectedLateMetadata();
}

TEST(Event, RxDirPerChannel) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testRxDirPerChannel();
}

TEST(Event, RxDirUnresolvable) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testRxDirUnresolvable();
}

TEST(Miscellaneous, Ping) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testPing();
}

// ----------------------------------------------------------------------
// Coverage Tests
// ----------------------------------------------------------------------

TEST(Coverage, DataInBufferTooSmall) {
    REQUIREMENT("CFDP-013");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testDataInBufferTooSmall();
}

TEST(Coverage, DataInWrongDescriptor) {
    REQUIREMENT("CFDP-013");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testDataInWrongDescriptor();
}

TEST(Coverage, DataInDescriptorOnly) {
    REQUIREMENT("CFDP-013");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testDataInDescriptorOnly();
}

TEST(Coverage, DataInDescriptorPlusOneByte) {
    REQUIREMENT("CFDP-013");
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testDataInDescriptorPlusOneByte();
}

TEST(Coverage, GetPduBufferMaxOutgoing) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testGetPduBufferMaxOutgoing();
}

TEST(Coverage, CancelTransactionNotFound) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testCancelTransactionNotFound();
}

TEST(Coverage, AbandonTransactionNotFound) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testAbandonTransactionNotFound();
}

TEST(Coverage, ResetCountersInvalidChannel) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testResetCountersInvalidChannel();
}

TEST(Coverage, IncrementRecvDropped) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testIncrementRecvDropped();
}

TEST(Coverage, IncrementSentEofCanceled) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testIncrementSentEofCanceled();
}

TEST(Coverage, GetTxnStatusStates) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testGetTxnStatusStates();
}

TEST(Coverage, FindBySequenceNumberCallback) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testFindBySequenceNumberCallback();
}

TEST(Coverage, PrioritySearchCallback) {
    Svc::Ccsds::Cfdp::CfdpManagerTester tester;
    tester.testPrioritySearchCallback();
}

namespace Svc {
namespace Ccsds {
namespace Cfdp {

TEST(CfdpManagerRules, Playback) {
    REQUIREMENT("CFDP-006");
    CfdpManagerTester tester;
    tester.rulesSetUp();
    tester.rulesTestPlayback();
}

TEST(CfdpManagerRules, Poll) {
    REQUIREMENT("CFDP-007");
    CfdpManagerTester tester;
    tester.rulesSetUp();
    tester.rulesTestPoll();
}

TEST(CfdpManagerRules, Flow) {
    REQUIREMENT("CFDP-012");
    CfdpManagerTester tester;
    tester.rulesSetUp();
    tester.rulesTestFlow();
}

TEST(CfdpManagerRules, TransactionCommands) {
    CfdpManagerTester tester;
    tester.rulesSetUp();
    tester.rulesTestTransactionCommands();
}

TEST(CfdpManagerRules, FileInQueue) {
    REQUIREMENT("CFDP-011");
    CfdpManagerTester tester;
    tester.rulesSetUp();
    tester.rulesTestFileInQueue();
}

TEST(CfdpManagerRules, ManyTransactions) {
    STest::Random::seed();
    CfdpManagerTester tester;
    tester.rulesSetUp();
    tester.rulesTestManyTransactions();
}

TEST(CfdpManagerRules, ManyGaps) {
    REQUIREMENT("CFDP-003");
    STest::Random::seed();
    CfdpManagerTester tester;
    tester.rulesSetUp();
    tester.rulesTestManyGaps();
}

TEST(CfdpManagerRules, RxInactivity) {
    REQUIREMENT("CFDP-009");
    STest::Random::seed();
    CfdpManagerTester tester;
    tester.rulesSetUp();
    tester.rulesTestRxInactivity(Class::CLASS_1);
    tester.rulesTestRxInactivity(Class::CLASS_2);
}

TEST(CfdpManagerRules, RxCancel) {
    STest::Random::seed();
    CfdpManagerTester tester;
    tester.rulesSetUp();
    tester.rulesTestRxCancel(Class::CLASS_1, false);
    tester.rulesTestRxCancel(Class::CLASS_2, false);
    tester.rulesTestRxCancel(Class::CLASS_1, true);
    tester.rulesTestRxCancel(Class::CLASS_2, true);
}

TEST(CfdpManagerRules, RxBadEof) {
    REQUIREMENT("CFDP-004");
    STest::Random::seed();
    CfdpManagerTester tester;
    tester.rulesSetUp();
    for (U32 what = 0; what < 5; what++) {
        tester.rulesTestRxBadEof(Class::CLASS_1, what);
        tester.rulesTestRxBadEof(Class::CLASS_2, what);
    }
}

TEST(CfdpManagerRules, RxLateMetadata) {
    REQUIREMENT("CFDP-003");
    STest::Random::seed();
    CfdpManagerTester tester;
    tester.rulesSetUp();
    tester.rulesTestRxLateMetadata();
}

TEST(CfdpManagerRules, TxSilentPeer) {
    REQUIREMENT("CFDP-008");
    STest::Random::seed();
    CfdpManagerTester tester;
    tester.rulesSetUp();
    tester.rulesTestTxSilentPeer();
}

TEST(CfdpManagerRules, TxUnexpected) {
    REQUIREMENT("CFDP-013");
    STest::Random::seed();
    CfdpManagerTester tester;
    tester.rulesSetUp();
    tester.rulesTestTxUnexpected(Class::CLASS_1);
    tester.rulesTestTxUnexpected(Class::CLASS_2);
}

TEST(CfdpManagerRules, Truncated) {
    REQUIREMENT("CFDP-013");
    STest::Random::seed();
    CfdpManagerTester tester;
    tester.rulesSetUp();
    tester.rulesTestTruncated();
}

TEST(CfdpManagerRules, NoBuffers) {
    STest::Random::seed();
    CfdpManagerTester tester;
    tester.rulesSetUp();
    tester.rulesTestNoBuffers();
}

TEST(CfdpManagerRules, Random) {
    COMMENT("Random dispatch of the Cfdp rules, with the test as the peer entity");
    REQUIREMENT("CFDP-001");
    REQUIREMENT("CFDP-002");
    REQUIREMENT("CFDP-003");
    REQUIREMENT("CFDP-004");
    REQUIREMENT("CFDP-005");
    REQUIREMENT("CFDP-011");
    REQUIREMENT("CFDP-013");
    STest::Random::seed();
    CfdpManagerTester tester;
    tester.runRandomRules(2000);
}

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
