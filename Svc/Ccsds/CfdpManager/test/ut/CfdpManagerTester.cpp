// ======================================================================
// \title  CfdpManagerTester.cpp
// \author Brian Campuzano
// \brief  cpp file for CfdpManager component test harness implementation class
// ======================================================================

#include "CfdpManagerTester.hpp"
#include <Fw/Com/ComPacket.hpp>
#include <Os/File.hpp>
#include <Os/FileSystem.hpp>
#include <Svc/Ccsds/CfdpManager/Clist.hpp>
#include <Svc/Ccsds/CfdpManager/Engine.hpp>
#include <Svc/Ccsds/CfdpManager/Utils.hpp>
#include <limits>

namespace Svc {
namespace Ccsds {
namespace Cfdp {

// ----------------------------------------------------------------------
// Static member definitions
// ----------------------------------------------------------------------

constexpr FwSizeType CfdpManagerTester::MAX_PDU_COPIES;

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

CfdpManagerTester ::CfdpManagerTester()
    : CfdpManagerGTestBase("CfdpManagerTester", MAX_HISTORY_SIZE),
      component("CfdpManager"),
      m_pduCopyCount(0),
      m_failBufferAllocation(false) {
    this->connectPorts();
    this->initComponents();
    this->component.loadParameters();

    // Configure CFDP engine after parameters are loaded
    this->component.configure(this->m_allocator, 10);
}

CfdpManagerTester ::~CfdpManagerTester() {
    this->component.cleanup();
    if (this->m_rulesActive) {
        this->rulesTearDown();
    }
}

// ----------------------------------------------------------------------
// Handler implementations for typed from ports
// ----------------------------------------------------------------------

Fw::Buffer CfdpManagerTester::from_bufferAllocate_handler(FwIndexType portNum, FwSizeType size) {
    if (this->m_rulesActive) {
        return this->rulesBufferAllocate(portNum, size);
    }
    // Simulate allocation failure if flag is set
    if (this->m_failBufferAllocation) {
        return Fw::Buffer();
    }

    EXPECT_LE(size, static_cast<FwSizeType>(MAX_PDU_BUFFER_SIZE)) << "Buffer size request is too large";
    if (size > MAX_PDU_BUFFER_SIZE) {
        return Fw::Buffer();
    }
    return Fw::Buffer(this->m_internalDataBuffer, size);
}

void CfdpManagerTester::from_dataOut_handler(FwIndexType portNum, Fw::Buffer& fwBuffer) {
    if (this->m_rulesActive) {
        this->rulesDataOut(portNum, fwBuffer);
        return;
    }
    // Make a copy of the PDU data to avoid buffer reuse issues
    EXPECT_LT(m_pduCopyCount, MAX_PDU_COPIES) << "Too many PDUs sent";
    if (m_pduCopyCount < MAX_PDU_COPIES) {
        FwSizeType copySize = fwBuffer.getSize();
        if (copySize > MAX_PDU_BUFFER_SIZE) {
            copySize = MAX_PDU_BUFFER_SIZE;
        }
        memcpy(m_pduCopyStorage[m_pduCopyCount], fwBuffer.getData(), copySize);

        // Create a new buffer pointing to our copy
        Fw::Buffer copyBuffer(m_pduCopyStorage[m_pduCopyCount], copySize);
        m_pduCopyCount++;

        // Call base class handler with the copy
        CfdpManagerTesterBase::from_dataOut_handler(portNum, copyBuffer);
    }
}

void CfdpManagerTester::from_fileDoneOut_handler(FwIndexType portNum, const Svc::SendFileResponse& response) {
    // Push to port history
    CfdpManagerGTestBase::from_fileDoneOut_handler(portNum, response);
}

// ----------------------------------------------------------------------
// Transaction Test Helper Implementations
// ----------------------------------------------------------------------

Transaction* CfdpManagerTester::findTransaction(U8 chanNum, TransactionSeq seqNum) {
    // Grab requested channel
    Channel* chan = component.m_engine->m_channels[chanNum];

    // Search through all transaction queues (PEND, TXA, TXW, RX, FREE)
    // Skip HIST and HIST_FREE as they contain History, not Transaction
    for (U8 qIdx = 0; qIdx < Cfdp::QueueId::NUM; qIdx++) {
        // Skip history queues (HIST=4, HIST_FREE=5)
        if (qIdx == Cfdp::QueueId::HIST || qIdx == Cfdp::QueueId::HIST_FREE) {
            continue;
        }

        CListNode* head = chan->m_qs[qIdx];
        if (head == nullptr) {
            continue;
        }

        // Traverse circular linked list, stopping when we loop back to head
        CListNode* node = head;
        do {
            Transaction* txn = container_of_cpp(node, &Transaction::m_cl_node);
            if (txn->m_history && txn->m_history->seq_num == seqNum) {
                return txn;
            }
            node = node->next;
        } while (node != nullptr && node != head);
    }
    return nullptr;
}

// ----------------------------------------------------------------------
// Test Helper Function Implementations
// ----------------------------------------------------------------------

void CfdpManagerTester::createAndVerifyTestFile(const char* filePath,
                                                FwSizeType expectedFileSize,
                                                FwSizeType& actualFileSize) {
    Os::File::Status fileStatus;
    Os::File testFile;

    // Create file with repeating 0-255 pattern
    fileStatus = testFile.open(filePath, Os::File::OPEN_CREATE, Os::File::OVERWRITE);
    ASSERT_EQ(Os::File::OP_OK, fileStatus) << "Should create test file";

    U8 writeBuffer[256];
    for (U16 i = 0; i < 256; i++) {
        writeBuffer[i] = static_cast<U8>(i);
    }

    FwSizeType bytesWritten = 0;
    while (bytesWritten < expectedFileSize) {
        FwSizeType chunkSize = (expectedFileSize - bytesWritten > 256) ? 256 : (expectedFileSize - bytesWritten);
        FwSizeType writeSize = chunkSize;
        fileStatus = testFile.write(writeBuffer, writeSize, Os::File::WAIT);
        ASSERT_EQ(Os::File::OP_OK, fileStatus) << "Should write to test file";
        ASSERT_EQ(chunkSize, writeSize) << "Should write requested bytes";
        bytesWritten += writeSize;
    }
    testFile.close();

    // Verify file and get size
    fileStatus = testFile.open(filePath, Os::File::OPEN_READ);
    ASSERT_EQ(Os::File::OP_OK, fileStatus) << "Test file should exist";
    fileStatus = testFile.size(actualFileSize);
    ASSERT_EQ(Os::File::OP_OK, fileStatus) << "Should get file size";
    testFile.close();

    EXPECT_EQ(expectedFileSize, actualFileSize) << "File size should match expected size";
}

void CfdpManagerTester::setupTxTransaction(const char* srcFile,
                                           const char* dstFile,
                                           U8 channelId,
                                           EntityId destEid,
                                           Cfdp::Class cfdpClass,
                                           U8 priority,
                                           TxnState expectedState,
                                           TransactionSetup& setup) {
    const U32 initialSeqNum = component.m_engine->m_seqNum;

    this->sendCmd_SendFile(0, 0, channelId, destEid, cfdpClass, Cfdp::Keep::KEEP, priority, Fw::CmdStringArg(srcFile),
                           Fw::CmdStringArg(dstFile));
    this->component.doDispatch();

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, CfdpManager::OPCODE_SENDFILE, 0, Fw::CmdResponse::OK);

    setup.expectedSeqNum = initialSeqNum + 1;
    EXPECT_EQ(setup.expectedSeqNum, component.m_engine->m_seqNum) << "Sequence number should increment";

    setup.txn = findTransaction(channelId, setup.expectedSeqNum);
    ASSERT_NE(nullptr, setup.txn) << "Transaction should exist";

    // Now verify initial state
    EXPECT_EQ(expectedState, setup.txn->m_state) << "Should be in expected state";
    EXPECT_EQ(0, setup.txn->m_foffs) << "File offset should be 0 initially";
    EXPECT_EQ(TxSubState::TX_SUB_STATE_METADATA, setup.txn->m_state_data.send.sub_state)
        << "Should start in METADATA sub-state";
    EXPECT_EQ(channelId, setup.txn->m_chan_num) << "Channel number should match";
    EXPECT_EQ(priority, setup.txn->m_priority) << "Priority should match";

    EXPECT_EQ(setup.expectedSeqNum, setup.txn->m_history->seq_num) << "History seq_num should match";
    EXPECT_EQ(component.getLocalEidParam(), setup.txn->m_history->src_eid) << "Source EID should match local EID";
    EXPECT_EQ(destEid, setup.txn->m_history->peer_eid) << "Peer EID should match dest EID";
    EXPECT_STREQ(srcFile, setup.txn->m_history->fnames.src_filename.toChar()) << "Source filename should match";
    EXPECT_STREQ(dstFile, setup.txn->m_history->fnames.dst_filename.toChar()) << "Destination filename should match";
}

void CfdpManagerTester::setupTxPortTransaction(const char* srcFile,
                                               const char* dstFile,
                                               U8 channelId,
                                               TxnState expectedState,
                                               TransactionSetup& setup) {
    // Capture current sequence number before initiating
    const U32 initialSeqNum = component.m_engine->m_seqNum;

    // Initiate via port. The guarded port only enqueues the request; the transaction is not
    // created until the active thread drains the queue, which we trigger explicitly here.
    Svc::SendFileResponse response = invokeSendFilePort(srcFile, dstFile);

    ASSERT_EQ(Svc::SendFileStatus::STATUS_OK, response.get_status()) << "Port-based file send should be accepted";

    this->component.drainFileInQueue();

    // Find the transaction that was created
    setup.expectedSeqNum = initialSeqNum + 1;
    EXPECT_EQ(setup.expectedSeqNum, component.m_engine->m_seqNum) << "Sequence number should increment";

    setup.txn = findTransaction(channelId, setup.expectedSeqNum);
    ASSERT_NE(nullptr, setup.txn) << "Transaction should exist after port invocation";

    // Verify initial transaction state
    ASSERT_EQ(expectedState, setup.txn->m_state) << "Should be in expected state";
    ASSERT_EQ(TransactionInitType::INIT_BY_PORT, setup.txn->m_initType) << "Should be marked as port-initiated";
    EXPECT_EQ(0, setup.txn->m_foffs) << "File offset should be 0 initially";
    EXPECT_EQ(TxSubState::TX_SUB_STATE_METADATA, setup.txn->m_state_data.send.sub_state)
        << "Should start in METADATA sub-state";
    EXPECT_EQ(channelId, setup.txn->m_chan_num) << "Channel number should match";

    // Verify transaction history
    EXPECT_EQ(setup.expectedSeqNum, setup.txn->m_history->seq_num) << "History seq_num should match";
    EXPECT_EQ(component.getLocalEidParam(), setup.txn->m_history->src_eid) << "Source EID should match local EID";
    EXPECT_STREQ(srcFile, setup.txn->m_history->fnames.src_filename.toChar()) << "Source filename should match";
    EXPECT_STREQ(dstFile, setup.txn->m_history->fnames.dst_filename.toChar()) << "Destination filename should match";
}

void CfdpManagerTester::setupRxTransaction(const char* srcFile,
                                           const char* dstFile,
                                           U8 channelId,
                                           EntityId sourceEid,
                                           Cfdp::Class::T cfdpClass,
                                           U32 fileSize,
                                           U32 transactionSeq,
                                           TxnState expectedState,
                                           TransactionSetup& setup) {
    // Send Metadata PDU to initiate RX transaction
    U8 closureRequested = (cfdpClass == Cfdp::Class::CLASS_1) ? 0 : 1;

    this->sendMetadataPdu(channelId, sourceEid, component.getLocalEidParam(), transactionSeq, fileSize, srcFile,
                          dstFile, cfdpClass, closureRequested);
    this->component.doDispatch();

    // Find the created transaction
    setup.expectedSeqNum = transactionSeq;
    setup.txn = findTransaction(channelId, transactionSeq);
    ASSERT_NE(nullptr, setup.txn) << "RX transaction should be created after Metadata PDU";

    // Verify transaction state
    EXPECT_EQ(expectedState, setup.txn->m_state) << "Should be in expected RX state";
    EXPECT_EQ(RxSubState::RX_SUB_STATE_FILEDATA, setup.txn->m_state_data.receive.sub_state)
        << "Should start in FILEDATA sub-state";
    EXPECT_EQ(channelId, setup.txn->m_chan_num) << "Channel number should match";
    EXPECT_TRUE(setup.txn->m_flags.rx.md_recv) << "md_recv flag should be set after Metadata PDU";

    // Verify transaction history
    EXPECT_EQ(transactionSeq, setup.txn->m_history->seq_num) << "History seq_num should match";
    EXPECT_EQ(sourceEid, setup.txn->m_history->src_eid) << "Source EID should match ground EID (sender)";
    EXPECT_EQ(sourceEid, setup.txn->m_history->peer_eid) << "Peer EID should match ground EID (the remote peer)";
    EXPECT_STREQ(srcFile, setup.txn->m_history->fnames.src_filename.toChar()) << "Source filename should match";
    EXPECT_STREQ(dstFile, setup.txn->m_history->fnames.dst_filename.toChar()) << "Destination filename should match";
}

void CfdpManagerTester::waitForTransactionRecycle(U8 channelId, U32 expectedSeqNum) {
    this->clearHistory();
    this->m_pduCopyCount = 0;

    U32 inactivityTimer = this->component.getInactivityTimerParam(channelId);
    U32 cyclesToRun = inactivityTimer + 1;
    for (U32 i = 0; i < cyclesToRun; ++i) {
        this->invoke_to_run1Hz(0, 0);
        this->component.doDispatch();
    }

    Transaction* txn = findTransaction(channelId, expectedSeqNum);
    EXPECT_EQ(nullptr, txn) << "Transaction should be recycled after inactivity timeout";
}

void CfdpManagerTester::completeClass2Handshake(U8 channelId, EntityId destEid, U32 expectedSeqNum, Transaction* txn) {
    // Send EOF-ACK
    this->sendAckPdu(channelId, component.getLocalEidParam(), destEid, expectedSeqNum,
                     Cfdp::FileDirective::FILE_DIRECTIVE_END_OF_FILE, 0, Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR,
                     Cfdp::AckTxnStatus::ACK_TXN_STATUS_ACTIVE);
    this->component.doDispatch();

    EXPECT_TRUE(txn->m_flags.tx.eof_ack_recv) << "eof_ack_recv flag should be set after EOF-ACK received";
    EXPECT_FALSE(txn->m_flags.com.ack_timer_armed) << "ack_timer_armed should be cleared after EOF-ACK";
    EXPECT_EQ(TxnState::TXN_STATE_S2, txn->m_state) << "Should remain in S2 state waiting for FIN";
    EXPECT_EQ(TxSubState::TX_SUB_STATE_CLOSEOUT_SYNC, txn->m_state_data.send.sub_state)
        << "Should remain in CLOSEOUT_SYNC waiting for FIN";

    // Send FIN
    this->sendFinPdu(channelId, component.getLocalEidParam(), destEid, expectedSeqNum,
                     Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, Cfdp::FinDeliveryCode::FIN_DELIVERY_CODE_COMPLETE,
                     Cfdp::FinFileStatus::FIN_FILE_STATUS_RETAINED);
    this->component.doDispatch();

    EXPECT_TRUE(txn->m_flags.tx.fin_recv) << "fin_recv flag should be set after FIN received";
    EXPECT_EQ(TxnState::TXN_STATE_HOLD, txn->m_state) << "Should move to HOLD state after FIN received";
    EXPECT_TRUE(txn->m_flags.tx.send_fin_ack) << "send_fin_ack flag should be set";

    // Run cycle to send FIN-ACK
    this->invoke_to_run1Hz(0, 0);
    this->component.doDispatch();
}

void CfdpManagerTester::verifyFinAckPdu(FwIndexType pduIndex,
                                        EntityId sourceEid,
                                        EntityId destEid,
                                        U32 expectedSeqNum) {
    Fw::Buffer finAckPduBuffer = this->getSentPduBuffer(pduIndex);
    ASSERT_GT(finAckPduBuffer.getSize(), 0) << "FIN-ACK PDU should be sent";

    verifyAckPdu(finAckPduBuffer, sourceEid, destEid, expectedSeqNum, Cfdp::FileDirective::FILE_DIRECTIVE_FIN, 1,
                 Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, Cfdp::AckTxnStatus::ACK_TXN_STATUS_TERMINATED);
}

void CfdpManagerTester::verifyMetadataPduAtIndex(FwIndexType pduIndex,
                                                 const TransactionSetup& setup,
                                                 FwSizeType fileSize,
                                                 const char* srcFile,
                                                 const char* dstFile,
                                                 Cfdp::Class::T cfdpClass) {
    Fw::Buffer metadataPduBuffer = this->getSentPduBuffer(pduIndex);
    ASSERT_GT(metadataPduBuffer.getSize(), 0) << "Metadata PDU should be sent";
    EXPECT_EQ(fileSize, setup.txn->m_fsize) << "File size should be set after file is opened";
    verifyMetadataPdu(metadataPduBuffer, component.getLocalEidParam(), TEST_GROUND_EID, setup.expectedSeqNum,
                      static_cast<FileSize>(fileSize), srcFile, dstFile, cfdpClass);
}

void CfdpManagerTester::verifyMultipleFileDataPdus(FwIndexType startIndex,
                                                   U8 numPdus,
                                                   const TransactionSetup& setup,
                                                   U16 dataPerPdu,
                                                   const char* srcFile,
                                                   Cfdp::Class::T cfdpClass) {
    for (U8 pduIdx = 0; pduIdx < numPdus; pduIdx++) {
        Fw::Buffer fileDataPduBuffer = this->getSentPduBuffer(static_cast<FwIndexType>(startIndex + pduIdx));
        ASSERT_GT(fileDataPduBuffer.getSize(), 0) << "File data PDU " << static_cast<int>(pduIdx) << " should be sent";
        verifyFileDataPdu(fileDataPduBuffer, component.getLocalEidParam(), TEST_GROUND_EID, setup.expectedSeqNum,
                          pduIdx * dataPerPdu, dataPerPdu, srcFile, cfdpClass);
    }
}

void CfdpManagerTester::cleanupTestFile(const char* filePath) {
    Os::FileSystem::Status fsStatus = Os::FileSystem::removeFile(filePath);
    // File may already be deleted by CFDP (keep=DELETE), which is acceptable
    EXPECT_TRUE(fsStatus == Os::FileSystem::OP_OK || fsStatus == Os::FileSystem::DOESNT_EXIST)
        << "Should remove test file or file already deleted";
}

void CfdpManagerTester::setFailBufferAllocation(bool fail) {
    this->m_failBufferAllocation = fail;
}

void CfdpManagerTester::verifyReceivedFile(const char* filePath, const U8* expectedData, FwSizeType expectedSize) {
    // Read destination file
    U8* receivedData = new U8[expectedSize];
    Os::File file;
    Os::File::Status fileStatus = file.open(filePath, Os::File::OPEN_READ, Os::File::NO_OVERWRITE);
    ASSERT_EQ(Os::File::OP_OK, fileStatus) << "Received file should exist";

    FwSizeType bytesRead = expectedSize;
    fileStatus = file.read(receivedData, bytesRead, Os::File::WAIT);
    file.close();
    ASSERT_EQ(Os::File::OP_OK, fileStatus) << "Should read received file successfully";
    ASSERT_EQ(expectedSize, bytesRead) << "Received file size should match expected size";

    // Compare content byte-by-byte
    for (FwSizeType i = 0; i < expectedSize; ++i) {
        EXPECT_EQ(expectedData[i], receivedData[i]) << "File content mismatch at byte " << i;
    }

    // Clean up buffer
    delete[] receivedData;
}

// ----------------------------------------------------------------------
// Refactored Test Helper Implementations
// ----------------------------------------------------------------------

Svc::SendFileResponse CfdpManagerTester::invokeSendFilePort(const char* srcFile, const char* dstFile) {
    Fw::String source(srcFile);
    Fw::String dest(dstFile);
    Svc::SendFileResponse response = this->invoke_to_fileIn(0,       // portNum
                                                            source,  // sourceFileName
                                                            dest,    // destFileName
                                                            0,       // offset (unused)
                                                            0        // length (0 = entire file)
    );
    return response;
}

void CfdpManagerTester::sendAndVerifyClass1Tx(const char* srcFile, const char* dstFile, FwSizeType expectedFileSize) {
    // Create and verify test file
    FwSizeType fileSize;
    createAndVerifyTestFile(srcFile, expectedFileSize, fileSize);

    // Setup transaction and verify initial state (command-based only)
    TransactionSetup setup;
    setupTxTransaction(srcFile, dstFile, TEST_CHANNEL_ID_0, TEST_GROUND_EID, Cfdp::Class::CLASS_1, TEST_PRIORITY,
                       TxnState::TXN_STATE_S1, setup);

    // Run first engine cycle - should send Metadata + FileData PDUs
    this->invoke_to_run1Hz(0, 0);
    this->component.doDispatch();
    ASSERT_FROM_PORT_HISTORY_SIZE(2);

    // Verify Metadata PDU
    verifyMetadataPduAtIndex(0, setup, fileSize, srcFile, dstFile, Cfdp::Class::CLASS_1);

    // Verify FileData PDU
    Fw::Buffer fileDataPduBuffer = this->getSentPduBuffer(1);
    ASSERT_GT(fileDataPduBuffer.getSize(), 0) << "File data PDU should be sent";
    verifyFileDataPdu(fileDataPduBuffer, component.getLocalEidParam(), TEST_GROUND_EID, setup.expectedSeqNum, 0,
                      static_cast<U16>(fileSize), srcFile, Cfdp::Class::CLASS_1);

    EXPECT_EQ(fileSize, setup.txn->m_foffs) << "Should have read entire file";
    EXPECT_EQ(TxSubState::TX_SUB_STATE_EOF, setup.txn->m_state_data.send.sub_state)
        << "Should progress to EOF sub-state";

    // Run second engine cycle - should send EOF PDU
    this->invoke_to_run1Hz(0, 0);
    this->component.doDispatch();
    ASSERT_FROM_PORT_HISTORY_SIZE(3);

    // Verify EOF PDU
    Fw::Buffer eofPduBuffer = this->getSentPduBuffer(2);
    ASSERT_GT(eofPduBuffer.getSize(), 0) << "EOF PDU should be sent";
    verifyEofPdu(eofPduBuffer, component.getLocalEidParam(), TEST_GROUND_EID, setup.expectedSeqNum,
                 Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, static_cast<FileSize>(fileSize), srcFile);

    // Verify telemetry was emitted (should be emitted at end of each run1Hz)
    // We called run1Hz twice, so expect at least 2 telemetry emissions
    ASSERT_GE(this->tlmHistory_ChannelTelemetry->size(), 1u);

    // Get the LATEST telemetry value (last emission has cumulative counts)
    U32 tlmIndex = static_cast<U32>(this->tlmHistory_ChannelTelemetry->size() - 1);
    Cfdp::ChannelTelemetryArray tlm = this->tlmHistory_ChannelTelemetry->at(tlmIndex).arg;

    // Verify TX counters incremented (we sent Metadata + FileData + EOF PDUs = 3 total)
    EXPECT_EQ(3u, tlm[TEST_CHANNEL_ID_0].get_sentPdu()) << "sentPdu should be 3 (Metadata + FileData + EOF)";
    EXPECT_GT(tlm[TEST_CHANNEL_ID_0].get_sentFileDataBytes(), 0u)
        << "sentFileDataBytes should increment when file data is sent";
    EXPECT_EQ(fileSize, tlm[TEST_CHANNEL_ID_0].get_sentFileDataBytes()) << "sentFileDataBytes should equal file size";

    // Verify no receive counters incremented (this is TX only)
    EXPECT_EQ(0u, tlm[TEST_CHANNEL_ID_0].get_recvPdu()) << "recvPdu should be 0 for TX-only transaction";
    EXPECT_EQ(0u, tlm[TEST_CHANNEL_ID_0].get_recvFileDataBytes())
        << "recvFileDataBytes should be 0 for TX-only transaction";

    // Verify no errors occurred
    EXPECT_EQ(0u, tlm[TEST_CHANNEL_ID_0].get_recvErrors()) << "No receive errors should occur";
    EXPECT_EQ(0u, tlm[TEST_CHANNEL_ID_0].get_faultAckLimit()) << "No ACK limit faults should occur";
    EXPECT_EQ(0u, tlm[TEST_CHANNEL_ID_0].get_faultNakLimit()) << "No NAK limit faults should occur";

    // Verify completion event was emitted
    ASSERT_EVENTS_TxFileTransferCompleted_SIZE(1);
    ASSERT_EVENTS_TxFileTransferCompleted(0,  // index
                                          Cfdp::Class::CLASS_1, setup.expectedSeqNum, component.getLocalEidParam(),
                                          srcFile, TEST_GROUND_EID, dstFile, static_cast<U32>(fileSize));

    // Wait for transaction recycle
    waitForTransactionRecycle(TEST_CHANNEL_ID_0, setup.expectedSeqNum);
}

void CfdpManagerTester::sendAndVerifyClass1Rx(const char* srcFile,
                                              const char* dstFile,
                                              const char* groundSrcFile,
                                              FwSizeType expectedFileSize,
                                              U8 channelId) {
    const U32 transactionSeq = 100;

    // Create test data file dynamically
    FwSizeType actualFileSize;
    createAndVerifyTestFile(srcFile, expectedFileSize, actualFileSize);

    // Uplink Metadata PDU and setup RX transaction
    TransactionSetup setup;
    setupRxTransaction(groundSrcFile, dstFile, channelId, TEST_GROUND_EID, Cfdp::Class::CLASS_1,
                       static_cast<U32>(actualFileSize), transactionSeq, TxnState::TXN_STATE_R1, setup);

    // Read test data from source file
    U8* testData = new U8[actualFileSize];
    Os::File file;
    Os::File::Status fileStatus = file.open(srcFile, Os::File::OPEN_READ, Os::File::NO_OVERWRITE);
    ASSERT_EQ(Os::File::OP_OK, fileStatus) << "Failed to open source file for reading";

    FwSizeType bytesRead = actualFileSize;
    fileStatus = file.read(testData, bytesRead, Os::File::WAIT);
    file.close();
    ASSERT_EQ(Os::File::OP_OK, fileStatus) << "Failed to read source file";
    ASSERT_EQ(actualFileSize, bytesRead) << "Should read entire file";

    // Send FileData PDU
    sendFileDataPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
                    0,                                 // offset
                    static_cast<U16>(actualFileSize),  // size
                    testData, Cfdp::Class::CLASS_1);
    component.doDispatch();

    // Verify FileData processed
    EXPECT_EQ(TxnState::TXN_STATE_R1, setup.txn->m_state) << "Should remain in R1 state after FileData";
    EXPECT_EQ(RxSubState::RX_SUB_STATE_FILEDATA, setup.txn->m_state_data.receive.sub_state)
        << "Should remain in FILEDATA sub-state";

    // Compute CRC for EOF PDU
    CFDP::Checksum crc;
    crc.update(testData, 0, static_cast<U32>(actualFileSize));
    U32 expectedCrc = crc.getValue();

    // Send EOF PDU
    sendEofPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
               Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, expectedCrc, static_cast<FileSize>(actualFileSize),
               Cfdp::Class::CLASS_1);
    component.doDispatch();

    // Verify transaction completed
    EXPECT_EQ(TxnState::TXN_STATE_HOLD, setup.txn->m_state) << "Should be in HOLD state after EOF processing";

    // Verify file written to disk
    verifyReceivedFile(dstFile, testData, actualFileSize);

    // Emit telemetry by calling run1Hz (RX tests don't automatically call this)
    this->invoke_to_run1Hz(0, 0);
    this->component.doDispatch();

    // Verify telemetry for RX transaction
    ASSERT_GE(this->tlmHistory_ChannelTelemetry->size(), 1u);
    U32 tlmIndex = static_cast<U32>(this->tlmHistory_ChannelTelemetry->size() - 1);
    Cfdp::ChannelTelemetryArray tlm = this->tlmHistory_ChannelTelemetry->at(tlmIndex).arg;

    // Verify RX counters (received Metadata + FileData + EOF = exactly 3 PDUs)
    EXPECT_EQ(3u, tlm[channelId].get_recvPdu()) << "recvPdu should be exactly 3 (Metadata + FileData + EOF)";
    EXPECT_EQ(actualFileSize, tlm[channelId].get_recvFileDataBytes()) << "recvFileDataBytes should match file size";

    // Class1 RX doesn't send responses, but sentPdu may have values from previous transactions
    // So we just log the values without strict assertions for Class1 RX

    // Verify no errors occurred
    EXPECT_EQ(0u, tlm[channelId].get_recvErrors()) << "No receive errors should occur";

    // Verify completion event was emitted
    ASSERT_EVENTS_RxFileTransferCompleted_SIZE(1);
    ASSERT_EVENTS_RxFileTransferCompleted(0,  // index
                                          Cfdp::Class::CLASS_1, transactionSeq, TEST_GROUND_EID, groundSrcFile,
                                          component.getLocalEidParam(), dstFile, static_cast<U32>(actualFileSize));

    // Clean up
    delete[] testData;
    waitForTransactionRecycle(channelId, transactionSeq);
    cleanupTestFile(dstFile);
    cleanupTestFile(srcFile);
}

void CfdpManagerTester::sendAndVerifyClass2Rx(const char* srcFile,
                                              const char* dstFile,
                                              const char* groundSrcFile,
                                              FwSizeType expectedFileSize,
                                              bool simulateNak,
                                              bool expectExactCounts,
                                              U8 channelId) {
    const U16 dataPerPdu = static_cast<U16>(this->component.getOutgoingFileChunkSizeParam());
    const U32 transactionSeq = simulateNak ? 300 : 200;

    // Create test data file
    FwSizeType actualFileSize;
    createAndVerifyTestFile(srcFile, expectedFileSize, actualFileSize);

    // Setup RX transaction
    TransactionSetup setup;
    setupRxTransaction(groundSrcFile, dstFile, channelId, TEST_GROUND_EID, Cfdp::Class::CLASS_2,
                       static_cast<U32>(actualFileSize), transactionSeq, TxnState::TXN_STATE_R2, setup);

    // Read test data
    U8* testData = new U8[actualFileSize];
    Os::File file;
    Os::File::Status fileStatus = file.open(srcFile, Os::File::OPEN_READ, Os::File::NO_OVERWRITE);
    ASSERT_EQ(Os::File::OP_OK, fileStatus);

    FwSizeType bytesRead = actualFileSize;
    fileStatus = file.read(testData, bytesRead, Os::File::WAIT);
    file.close();
    ASSERT_EQ(Os::File::OP_OK, fileStatus);
    ASSERT_EQ(actualFileSize, bytesRead);

    // Send FileData PDUs
    if (simulateNak) {
        // Send only PDUs 0 and 3 (skip 1, 2, 4 to create gaps)
        U8 pduIndices[] = {0, 3};
        for (U8 i = 0; i < 2; i++) {
            U8 pduIdx = pduIndices[i];
            U32 offset = pduIdx * dataPerPdu;
            sendFileDataPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq, offset,
                            dataPerPdu, testData + offset, Cfdp::Class::CLASS_2);
            component.doDispatch();
        }
    } else {
        // Send all PDUs
        U8 numPdus = static_cast<U8>(actualFileSize / dataPerPdu);
        for (U8 pduIdx = 0; pduIdx < numPdus; pduIdx++) {
            U32 offset = pduIdx * dataPerPdu;
            sendFileDataPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq, offset,
                            dataPerPdu, testData + offset, Cfdp::Class::CLASS_2);
            component.doDispatch();
        }
    }

    // Verify FileData processed
    EXPECT_EQ(TxnState::TXN_STATE_R2, setup.txn->m_state);
    EXPECT_EQ(RxSubState::RX_SUB_STATE_FILEDATA, setup.txn->m_state_data.receive.sub_state);

    // Compute CRC and send EOF
    CFDP::Checksum crc;
    crc.update(testData, 0, static_cast<U32>(actualFileSize));
    U32 expectedCrc = crc.getValue();

    FwSizeType pduCountBeforeEof = this->fromPortHistory_dataOut->size();

    sendEofPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
               Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, expectedCrc, static_cast<FileSize>(actualFileSize),
               Cfdp::Class::CLASS_2);
    component.doDispatch();

    // Verify EOF processed
    EXPECT_EQ(TxnState::TXN_STATE_R2, setup.txn->m_state);
    EXPECT_TRUE(setup.txn->m_flags.rx.eof_recv);
    EXPECT_TRUE(setup.txn->m_flags.rx.send_eof_ack);

    if (simulateNak) {
        EXPECT_FALSE(setup.txn->m_flags.rx.send_fin);
        EXPECT_TRUE(setup.txn->m_flags.rx.send_nak);
    } else {
        EXPECT_TRUE(setup.txn->m_flags.rx.send_fin);
    }

    // Run cycle to send EOF-ACK
    this->invoke_to_run1Hz(0, 0);
    this->component.doDispatch();

    // Verify EOF-ACK sent
    FwSizeType pduCountAfterTick = this->fromPortHistory_dataOut->size();
    EXPECT_EQ(pduCountBeforeEof + 1, pduCountAfterTick);
    Fw::Buffer eofAckPduBuffer = this->getSentPduBuffer(static_cast<FwIndexType>(pduCountBeforeEof));
    ASSERT_GT(eofAckPduBuffer.getSize(), 0);
    verifyAckPdu(eofAckPduBuffer, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
                 Cfdp::FileDirective::FILE_DIRECTIVE_END_OF_FILE, 1, Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR,
                 Cfdp::AckTxnStatus::ACK_TXN_STATUS_ACTIVE);

    // Handle NAK if simulated
    if (simulateNak) {
        // Wait for NAK
        U32 maxCycles = 20;
        bool foundNak = false;

        for (U32 cycle = 0; cycle < maxCycles && !foundNak; ++cycle) {
            this->invoke_to_run1Hz(0, 0);
            this->component.doDispatch();

            if (this->fromPortHistory_dataOut->size() > pduCountAfterTick) {
                FwIndexType lastIndex = static_cast<FwIndexType>(this->fromPortHistory_dataOut->size() - 1);
                Fw::Buffer lastPdu = this->getSentPduBuffer(lastIndex);
                Cfdp::NakPdu nakPdu;
                const U8* pduData;
                FwSizeType pduSize;
                if (this->getPduData(lastPdu, pduData, pduSize)) {
                    Fw::SerialBuffer sb(const_cast<U8*>(pduData), pduSize);
                    sb.setBuffLen(pduSize);
                    if (nakPdu.deserializeFrom(sb) == Fw::FW_SERIALIZE_OK) {
                        foundNak = true;
                    }
                }
            }
        }

        ASSERT_TRUE(foundNak);

        // Send missing PDUs 1, 2, and 4
        FwSizeType pduCountBeforeRetransmit = this->fromPortHistory_dataOut->size();
        U8 missingPduIndices[] = {1, 2, 4};
        for (U8 i = 0; i < 3; i++) {
            U8 pduIdx = missingPduIndices[i];
            U32 offset = pduIdx * dataPerPdu;
            sendFileDataPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq, offset,
                            dataPerPdu, testData + offset, Cfdp::Class::CLASS_2);
            component.doDispatch();
        }

        EXPECT_TRUE(setup.txn->m_flags.rx.complete);

        // Wait for FIN after retransmission
        bool foundFin = false;

        for (U32 cycle = 0; cycle < maxCycles && !foundFin; ++cycle) {
            this->invoke_to_run1Hz(0, 0);
            this->component.doDispatch();

            if (this->fromPortHistory_dataOut->size() > pduCountBeforeRetransmit) {
                FwIndexType lastIndex = static_cast<FwIndexType>(this->fromPortHistory_dataOut->size() - 1);
                Fw::Buffer lastPdu = this->getSentPduBuffer(lastIndex);
                Cfdp::FinPdu finPdu;
                const U8* pduData;
                FwSizeType pduSize;
                if (this->getPduData(lastPdu, pduData, pduSize)) {
                    Fw::SerialBuffer sb(const_cast<U8*>(pduData), pduSize);
                    sb.setBuffLen(pduSize);
                    if (finPdu.deserializeFrom(sb) == Fw::FW_SERIALIZE_OK) {
                        foundFin = true;
                    }
                }
            }
        }

        ASSERT_TRUE(foundFin);
    } else {
        // Wait for FIN (no NAK)
        U32 maxCycles = 20;
        bool foundFin = false;

        for (U32 cycle = 0; cycle < maxCycles && !foundFin; ++cycle) {
            this->invoke_to_run1Hz(0, 0);
            this->component.doDispatch();

            if (this->fromPortHistory_dataOut->size() > 1) {
                FwIndexType lastIndex = static_cast<FwIndexType>(this->fromPortHistory_dataOut->size() - 1);
                Fw::Buffer lastPdu = this->getSentPduBuffer(lastIndex);
                Cfdp::FinPdu finPdu;
                const U8* pduData;
                FwSizeType pduSize;
                if (this->getPduData(lastPdu, pduData, pduSize)) {
                    Fw::SerialBuffer sb(const_cast<U8*>(pduData), pduSize);
                    sb.setBuffLen(pduSize);
                    if (finPdu.deserializeFrom(sb) == Fw::FW_SERIALIZE_OK) {
                        foundFin = true;
                    }
                }
            }
        }

        ASSERT_TRUE(foundFin);
    }

    // Verify transaction state before FIN-ACK
    EXPECT_EQ(TxnState::TXN_STATE_R2, setup.txn->m_state);
    EXPECT_EQ(RxSubState::RX_SUB_STATE_CLOSEOUT_SYNC, setup.txn->m_state_data.receive.sub_state);

    // Send FIN-ACK
    this->sendAckPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
                     Cfdp::FileDirective::FILE_DIRECTIVE_FIN, 1, Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR,
                     Cfdp::AckTxnStatus::ACK_TXN_STATUS_TERMINATED);
    this->component.doDispatch();

    // Verify transaction completed
    EXPECT_EQ(TxnState::TXN_STATE_HOLD, setup.txn->m_state);

    // Verify completion event was emitted
    ASSERT_EVENTS_RxFileTransferCompleted_SIZE(1);
    ASSERT_EVENTS_RxFileTransferCompleted(0,  // index
                                          Cfdp::Class::CLASS_2, transactionSeq, TEST_GROUND_EID, groundSrcFile,
                                          component.getLocalEidParam(), dstFile, static_cast<U32>(actualFileSize));

    // Wait for transaction recycle
    waitForTransactionRecycle(channelId, transactionSeq);

    // Verify file
    verifyReceivedFile(dstFile, testData, actualFileSize);

    // Verify telemetry for Class2 RX transaction
    ASSERT_GE(this->tlmHistory_ChannelTelemetry->size(), 1u);
    U32 tlmIndex = static_cast<U32>(this->tlmHistory_ChannelTelemetry->size() - 1);
    Cfdp::ChannelTelemetryArray tlm = this->tlmHistory_ChannelTelemetry->at(tlmIndex).arg;

    // Verify RX counters (cumulative across all transactions on this channel)
    U8 numFileDataPdus = static_cast<U8>(actualFileSize / dataPerPdu);
    U32 expectedRecvPdus = 1 + numFileDataPdus + 1 + 1;  // Metadata + FileData PDUs + EOF + FIN-ACK
    if (simulateNak) {
        expectedRecvPdus += 3;  // Add 3 retransmitted FileData PDUs
    }

    if (expectExactCounts && !simulateNak) {
        // Single-transaction test without NAKs: expect exact counts
        EXPECT_EQ(expectedRecvPdus, tlm[channelId].get_recvPdu())
            << "recvPdu should be exactly Metadata + FileData + EOF + FIN-ACK";
        EXPECT_EQ(actualFileSize, tlm[channelId].get_recvFileDataBytes())
            << "recvFileDataBytes should exactly match file size";
        EXPECT_EQ(2u, tlm[channelId].get_sentPdu()) << "sentPdu should be exactly 2 (EOF-ACK + FIN)";
    } else {
        // Multi-transaction test or NAK test: use lower bounds
        EXPECT_GT(tlm[channelId].get_recvPdu(), numFileDataPdus)
            << "recvPdu should include Metadata + FileData + EOF + FIN-ACK";
        EXPECT_GE(tlm[channelId].get_recvFileDataBytes(), actualFileSize)
            << "recvFileDataBytes should be at least file size (cumulative)";
        EXPECT_GE(tlm[channelId].get_sentPdu(), 2u) << "sentPdu should be at least 2 (EOF-ACK + FIN)";
    }
    if (simulateNak) {
        EXPECT_GT(tlm[channelId].get_sentNakSegmentRequests(), 0u)
            << "NAK segment requests should be sent when gaps detected";
    }

    // Verify no errors occurred
    EXPECT_EQ(0u, tlm[channelId].get_recvErrors()) << "No receive errors should occur";

    // Clean up
    delete[] testData;
    cleanupTestFile(dstFile);
    cleanupTestFile(srcFile);
}

void CfdpManagerTester::sendAndVerifyClass2Tx(TransactionInitType initType,
                                              const char* srcFile,
                                              const char* dstFile,
                                              FwSizeType expectedFileSize,
                                              bool simulateNak,
                                              bool expectExactCounts) {
    const U16 dataPerPdu = static_cast<U16>(this->component.getOutgoingFileChunkSizeParam());
    const U8 channelId = (initType == TransactionInitType::INIT_BY_COMMAND) ? TEST_CHANNEL_ID_1 : TEST_CHANNEL_ID_0;

    // Create and verify test file
    FwSizeType fileSize;
    createAndVerifyTestFile(srcFile, expectedFileSize, fileSize);

    // Setup transaction
    TransactionSetup setup;

    if (initType == TransactionInitType::INIT_BY_COMMAND) {
        setupTxTransaction(srcFile, dstFile, channelId, TEST_GROUND_EID, Cfdp::Class::CLASS_2, TEST_PRIORITY,
                           TxnState::TXN_STATE_S2, setup);
    } else {
        // Initiate via port
        setupTxPortTransaction(srcFile, dstFile, channelId, TxnState::TXN_STATE_S2, setup);
    }

    // Run engine cycle - Metadata + FileData PDUs
    U8 numFileDataPdus = static_cast<U8>(fileSize / dataPerPdu);
    if (fileSize % dataPerPdu != 0) {
        numFileDataPdus++;
    }

    this->invoke_to_run1Hz(0, 0);
    this->component.doDispatch();
    ASSERT_FROM_PORT_HISTORY_SIZE(1 + numFileDataPdus);

    verifyMetadataPduAtIndex(0, setup, expectedFileSize, srcFile, dstFile, Cfdp::Class::CLASS_2);
    verifyMultipleFileDataPdus(1, numFileDataPdus, setup, dataPerPdu, srcFile, Cfdp::Class::CLASS_2);

    EXPECT_EQ(expectedFileSize, setup.txn->m_foffs);
    EXPECT_EQ(TxSubState::TX_SUB_STATE_CLOSEOUT_SYNC, setup.txn->m_state_data.send.sub_state);
    EXPECT_TRUE(setup.txn->m_flags.tx.send_eof);

    // Run cycle - EOF PDU
    this->invoke_to_run1Hz(0, 0);
    this->component.doDispatch();
    FwIndexType firstEofIndex = static_cast<FwIndexType>(1 + numFileDataPdus);
    ASSERT_FROM_PORT_HISTORY_SIZE(static_cast<U32>(firstEofIndex + 1));

    Fw::Buffer firstEofPduBuffer = this->getSentPduBuffer(firstEofIndex);
    ASSERT_GT(firstEofPduBuffer.getSize(), 0);
    verifyEofPdu(firstEofPduBuffer, component.getLocalEidParam(), TEST_GROUND_EID, setup.expectedSeqNum,
                 Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, static_cast<FileSize>(expectedFileSize), srcFile);

    EXPECT_FALSE(setup.txn->m_flags.tx.send_eof);

    // Handle NAK if requested
    if (simulateNak) {
        // Clear history for retransmission
        this->clearHistory();
        this->m_pduCopyCount = 0;

        // Send NAK requesting retransmission of PDUs 2 and 5
        Cfdp::SegmentRequest segments[2];
        segments[0].offsetStart = dataPerPdu;
        segments[0].offsetEnd = 2 * dataPerPdu;
        segments[1].offsetStart = 4 * dataPerPdu;
        segments[1].offsetEnd = 5 * dataPerPdu;

        this->sendNakPdu(channelId, component.getLocalEidParam(), TEST_GROUND_EID, setup.expectedSeqNum, 0,
                         static_cast<FileSize>(expectedFileSize), 2, segments);
        this->component.doDispatch();

        // Run cycles until second EOF
        U32 maxCycles = 20;
        bool foundSecondEof = false;

        for (U32 cycle = 0; cycle < maxCycles && !foundSecondEof; ++cycle) {
            this->invoke_to_run1Hz(0, 0);
            this->component.doDispatch();

            if (this->fromPortHistory_dataOut->size() > 0) {
                FwIndexType lastIndex = static_cast<FwIndexType>(this->fromPortHistory_dataOut->size() - 1);
                Fw::Buffer lastPdu = this->getSentPduBuffer(lastIndex);
                Cfdp::EofPdu eofPdu;
                const U8* pduData;
                FwSizeType pduSize;
                if (this->getPduData(lastPdu, pduData, pduSize)) {
                    Fw::SerialBuffer sb(const_cast<U8*>(pduData), pduSize);
                    sb.setBuffLen(pduSize);
                    if (eofPdu.deserializeFrom(sb) == Fw::FW_SERIALIZE_OK) {
                        foundSecondEof = true;
                    }
                }
            }
        }

        ASSERT_TRUE(foundSecondEof) << "Second EOF should be sent after NAK retransmission";
    }

    // Complete Class 2 handshake
    completeClass2Handshake(channelId, TEST_GROUND_EID, setup.expectedSeqNum, setup.txn);

    // If port-initiated, verify fileDoneOut callback BEFORE clearing history
    if (initType == TransactionInitType::INIT_BY_PORT) {
        ASSERT_EQ(1u, this->fromPortHistory_fileDoneOut->size())
            << "fileDoneOut port should be invoked once for port-initiated transfer";
        Svc::SendFileResponse completionResp = this->fromPortHistory_fileDoneOut->at(0).resp;
        ASSERT_EQ(Svc::SendFileStatus::STATUS_OK, completionResp.get_status()) << "fileDoneOut should indicate success";
    }

    // Verify completion event was emitted
    ASSERT_EVENTS_TxFileTransferCompleted_SIZE(1);
    ASSERT_EVENTS_TxFileTransferCompleted(0,  // index
                                          Cfdp::Class::CLASS_2, setup.expectedSeqNum, component.getLocalEidParam(),
                                          srcFile, TEST_GROUND_EID, dstFile, static_cast<U32>(expectedFileSize));

    // Wait for transaction recycle
    waitForTransactionRecycle(channelId, setup.expectedSeqNum);

    // Verify telemetry for Class2 TX transaction
    ASSERT_GE(this->tlmHistory_ChannelTelemetry->size(), 1u);
    U32 tlmIndex = static_cast<U32>(this->tlmHistory_ChannelTelemetry->size() - 1);
    Cfdp::ChannelTelemetryArray tlm = this->tlmHistory_ChannelTelemetry->at(tlmIndex).arg;

    // Verify TX counters (Metadata + FileData PDUs + EOF(s) + FIN-ACK)
    U32 expectedSentPdus = 1 + numFileDataPdus + 1 + 1;  // Metadata + FileData + EOF + FIN-ACK
    if (simulateNak) {
        expectedSentPdus += 3;  // Add 2 retransmitted FileData PDUs + second EOF
    }

    if (expectExactCounts && !simulateNak) {
        // Single-transaction test without NAKs: expect exact counts
        EXPECT_EQ(expectedSentPdus, tlm[channelId].get_sentPdu())
            << "sentPdu should be exactly Metadata + FileData + EOF + FIN-ACK";
        EXPECT_EQ(fileSize, tlm[channelId].get_sentFileDataBytes())
            << "sentFileDataBytes should exactly match file size";
        EXPECT_EQ(2u, tlm[channelId].get_recvPdu()) << "recvPdu should be exactly 2 (EOF-ACK + FIN)";
    } else {
        // Multi-transaction test or NAK test: use lower bounds
        EXPECT_GE(tlm[channelId].get_sentPdu(), expectedSentPdus - 1)
            << "sentPdu should include Metadata + FileData + EOF + FIN-ACK";
        EXPECT_GE(tlm[channelId].get_sentFileDataBytes(), fileSize)
            << "sentFileDataBytes should be at least file size (may include retransmissions)";
        EXPECT_GE(tlm[channelId].get_recvPdu(), 2u) << "recvPdu should be at least 2 (EOF-ACK + FIN)";
    }
    if (simulateNak) {
        EXPECT_GT(tlm[channelId].get_recvNakSegmentRequests(), 0u)
            << "NAK segment requests should be received when peer requests retransmission";
    }

    // Verify no errors occurred
    EXPECT_EQ(0u, tlm[channelId].get_recvErrors()) << "No receive errors should occur";

    // Clean up
    cleanupTestFile(srcFile);
}

// ----------------------------------------------------------------------
// Command based Transaction Tests
// ----------------------------------------------------------------------

void CfdpManagerTester::testClass1TxNominal() {
    sendAndVerifyClass1Tx("test/ut/output/test_class1_tx.bin", "test/ut/output/test_class1_tx_dst.dat",
                          component.getOutgoingFileChunkSizeParam());
}

void CfdpManagerTester::testClass1TxWideEidFileDataPduSizing() {
    // Two-byte entity ID and a chunk size that does not bind: the File Data payload must be
    // sized from the real header so that no PDU exceeds MaxPduSize
    const EntityId wideLocalEid = 0x1234;
    this->paramSet_LocalEid(wideLocalEid, Fw::ParamValid::VALID);
    this->paramSend_LocalEid(0, 0);
    this->paramSet_OutgoingFileChunkSize(MaxPduSize, Fw::ParamValid::VALID);
    this->paramSend_OutgoingFileChunkSize(0, 0);
    this->clearHistory();
    ASSERT_EQ(wideLocalEid, this->component.getLocalEidParam());

    const char* srcFile = "test/ut/output/c1_wide_eid.bin";
    const char* dstFile = "test/ut/output/c1_wide_eid_dst.dat";
    FwSizeType fileSize;
    createAndVerifyTestFile(srcFile, MaxPduSize, fileSize);

    TransactionSetup setup;
    setupTxTransaction(srcFile, dstFile, TEST_CHANNEL_ID_0, TEST_GROUND_EID, Cfdp::Class::CLASS_1, TEST_PRIORITY,
                       TxnState::TXN_STATE_S1, setup);

    // Expected payload of a full File Data PDU: MaxPduSize less the real header and the 32-bit offset
    PduHeader header;
    header.initialize(PduTypeEnum::FILE_DATA, PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_1,
                      wideLocalEid, setup.expectedSeqNum, TEST_GROUND_EID);
    const U16 fullPduData = static_cast<U16>(MaxPduSize - header.getBufferSize() - sizeof(U32));
    ASSERT_GT(fileSize, fullPduData) << "File must span two File Data PDUs";
    const U16 lastPduData = static_cast<U16>(fileSize - fullPduData);

    // Cycle until Metadata, two File Data PDUs and EOF have been sent
    for (U32 cycle = 0; (cycle < 4) && (this->fromPortHistory_dataOut->size() < 4); cycle++) {
        this->invoke_to_run1Hz(0, 0);
        this->component.doDispatch();
    }
    ASSERT_EQ(4u, this->fromPortHistory_dataOut->size()) << "Expected Metadata + 2 File Data + EOF";
    ASSERT_EVENTS_BuffersExhausted_SIZE(0);

    for (FwIndexType pduIndex = 0; pduIndex < 4; pduIndex++) {
        EXPECT_LE(this->getSentPduBuffer(pduIndex).getSize(), static_cast<FwSizeType>(MAX_PDU_BUFFER_SIZE))
            << "PDU " << pduIndex << " exceeds MaxPduSize";
    }

    verifyMetadataPduAtIndex(0, setup, fileSize, srcFile, dstFile, Cfdp::Class::CLASS_1);
    EXPECT_EQ(static_cast<FwSizeType>(MAX_PDU_BUFFER_SIZE), this->getSentPduBuffer(1).getSize())
        << "First File Data PDU should fill MaxPduSize";
    verifyFileDataPdu(this->getSentPduBuffer(1), wideLocalEid, TEST_GROUND_EID, setup.expectedSeqNum, 0, fullPduData,
                      srcFile, Cfdp::Class::CLASS_1);
    verifyFileDataPdu(this->getSentPduBuffer(2), wideLocalEid, TEST_GROUND_EID, setup.expectedSeqNum, fullPduData,
                      lastPduData, srcFile, Cfdp::Class::CLASS_1);
    verifyEofPdu(this->getSentPduBuffer(3), wideLocalEid, TEST_GROUND_EID, setup.expectedSeqNum,
                 Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, static_cast<FileSize>(fileSize), srcFile);

    ASSERT_EVENTS_TxFileTransferCompleted_SIZE(1);
    cleanupTestFile(srcFile);
}

void CfdpManagerTester::testClass2TxNominal() {
    const U16 dataPerPdu = static_cast<U16>(this->component.getOutgoingFileChunkSizeParam());
    const FwSizeType expectedFileSize = 5 * dataPerPdu;

    sendAndVerifyClass2Tx(TransactionInitType::INIT_BY_COMMAND, "test/ut/output/test_class2_tx_5pdu.bin",
                          "test/ut/output/test_class2_tx_dst.dat", expectedFileSize,
                          false,  // No NAK simulation
                          true    // Expect exact counts (single transaction)
    );
}

void CfdpManagerTester::testClass2TxNack() {
    const U16 dataPerPdu = static_cast<U16>(this->component.getOutgoingFileChunkSizeParam());
    const FwSizeType expectedFileSize = 5 * dataPerPdu;

    sendAndVerifyClass2Tx(TransactionInitType::INIT_BY_COMMAND, "test/ut/output/test_c2_tx_nak.bin",
                          "test/ut/output/test_c2_nak_dst.dat", expectedFileSize,
                          true  // Simulate NAK
    );
}

void CfdpManagerTester::testClass2TxLateFinAck() {
    // Exercises Engine::receivePdu's stateless FIN-ACK path: a retransmitted FIN arrives for a
    // downlink (TX) transaction this entity sourced, but that transaction has already completed
    // and been recycled (no live transaction remains). Per CFDP the sender must still acknowledge
    // the FIN, so the engine re-ACKs it statelessly and emits TxLateFinAcked.
    const U16 dataPerPdu = static_cast<U16>(this->component.getOutgoingFileChunkSizeParam());
    const FwSizeType expectedFileSize = 5 * dataPerPdu;
    const char* srcFile = "test/ut/output/c2_latefin.bin";
    const char* dstFile = "test/ut/output/c2_latefin_dst.dat";
    const U8 channelId = TEST_CHANNEL_ID_1;

    // Create the source file and drive a full nominal Class 2 TX to completion.
    FwSizeType fileSize;
    createAndVerifyTestFile(srcFile, expectedFileSize, fileSize);

    TransactionSetup setup;
    setupTxTransaction(srcFile, dstFile, channelId, TEST_GROUND_EID, Cfdp::Class::CLASS_2, TEST_PRIORITY,
                       TxnState::TXN_STATE_S2, setup);
    const TransactionSeq seqNum = setup.expectedSeqNum;

    U8 numFileDataPdus = static_cast<U8>(fileSize / dataPerPdu);
    if (fileSize % dataPerPdu != 0) {
        numFileDataPdus++;
    }

    // Metadata + FileData PDUs
    this->invoke_to_run1Hz(0, 0);
    this->component.doDispatch();
    ASSERT_FROM_PORT_HISTORY_SIZE(1 + numFileDataPdus);
    // EOF PDU
    this->invoke_to_run1Hz(0, 0);
    this->component.doDispatch();

    // Close out the handshake (EOF-ACK + FIN -> FIN-ACK) and confirm completion.
    completeClass2Handshake(channelId, TEST_GROUND_EID, seqNum, setup.txn);
    ASSERT_EVENTS_TxFileTransferCompleted_SIZE(1);

    // Let the inactivity timer fire so the transaction is recycled (txn == nullptr precondition).
    waitForTransactionRecycle(channelId, seqNum);
    ASSERT_EQ(nullptr, findTransaction(channelId, seqNum)) << "Transaction should be recycled before late FIN";

    // Only observe what the late FIN produces.
    this->clearHistory();
    this->m_pduCopyCount = 0;

    // Retransmitted FIN for the completed transaction. Its sourceEid is the local (sender) EID and
    // destEid is the ground peer -- exactly the header a FIN toward this sender carries, which is
    // what routes it into the stateless FIN-ACK branch.
    this->sendFinPdu(channelId, component.getLocalEidParam(), TEST_GROUND_EID, seqNum,
                     Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, Cfdp::FinDeliveryCode::FIN_DELIVERY_CODE_COMPLETE,
                     Cfdp::FinFileStatus::FIN_FILE_STATUS_RETAINED);
    this->invoke_to_run1Hz(0, 0);
    this->component.doDispatch();

    // A stateless ACK(FIN) must go out. Unlike the in-transaction FIN-ACK (verifyFinAckPdu, which
    // expects ACK_TXN_STATUS_TERMINATED), the stateless path reports ACK_TXN_STATUS_UNRECOGNIZED.
    ASSERT_EQ(1u, this->fromPortHistory_dataOut->size()) << "Exactly one PDU (the stateless FIN-ACK) should be sent";
    Fw::Buffer finAckBuffer = this->getSentPduBuffer(0);
    ASSERT_GT(finAckBuffer.getSize(), 0) << "Stateless FIN-ACK PDU should be sent";
    verifyAckPdu(finAckBuffer, component.getLocalEidParam(), TEST_GROUND_EID, seqNum,
                 Cfdp::FileDirective::FILE_DIRECTIVE_FIN, 1, Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR,
                 Cfdp::AckTxnStatus::ACK_TXN_STATUS_UNRECOGNIZED);

    // The diagnostic event should be emitted with the source EID and sequence number.
    ASSERT_EVENTS_TxLateFinAcked_SIZE(1);
    ASSERT_EVENTS_TxLateFinAcked(0, component.getLocalEidParam(), seqNum);

    // No stray transaction should have been created by the late FIN.
    ASSERT_EQ(nullptr, findTransaction(channelId, seqNum)) << "Late FIN must not create a new transaction";

    cleanupTestFile(srcFile);
}

void CfdpManagerTester::testClass1RxNominal() {
    const U16 fileDataSize = static_cast<U16>(this->component.getOutgoingFileChunkSizeParam());

    sendAndVerifyClass1Rx("test/ut/output/test_rx_source.bin", "test/ut/output/test_rx_received.bin",
                          "/ground/test_rx_source.bin", fileDataSize);
}

void CfdpManagerTester::testClass2RxNominal() {
    const U16 dataPerPdu = static_cast<U16>(this->component.getOutgoingFileChunkSizeParam());
    const FwSizeType expectedFileSize = 5 * dataPerPdu;

    sendAndVerifyClass2Rx("test/ut/output/test_class2_rx_source.bin", "test/ut/output/test_class2_rx_received.bin",
                          "/ground/test_class2_rx_source.bin", expectedFileSize,
                          false,  // No NAK simulation
                          true    // Expect exact counts (single transaction)
    );
}

void CfdpManagerTester::testClass2RxNack() {
    const U16 dataPerPdu = static_cast<U16>(this->component.getOutgoingFileChunkSizeParam());
    const FwSizeType expectedFileSize = 5 * dataPerPdu;

    sendAndVerifyClass2Rx("test/ut/output/test_class2_rx_nack_source.bin",
                          "test/ut/output/test_class2_rx_nack_received.bin", "/ground/test_class2_rx_nack_source.bin",
                          expectedFileSize,
                          true  // Simulate NAK
    );
}

void CfdpManagerTester::testClass2RxZeroLengthFile() {
    const char* groundSrcFile = "/ground/test_class2_rx_zero_source.bin";
    const char* dstFile = "test/ut/output/test_class2_rx_zero_received.bin";
    const U8 channelId = 0;
    const U32 transactionSeq = 500;

    // A zero-length file is a legal CFDP transfer: metadata declares size 0 and no FileData
    // PDUs follow, so the EOF alone must complete the transaction.
    TransactionSetup setup;
    setupRxTransaction(groundSrcFile, dstFile, channelId, TEST_GROUND_EID, Cfdp::Class::CLASS_2, 0, transactionSeq,
                       TxnState::TXN_STATE_R2, setup);

    CFDP::Checksum crc;
    sendEofPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
               Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, crc.getValue(), 0, Cfdp::Class::CLASS_2);
    component.doDispatch();

    EXPECT_TRUE(setup.txn->m_flags.rx.eof_recv);
    EXPECT_TRUE(setup.txn->m_flags.rx.send_fin) << "Zero-length file has no gaps, so FIN should be requested";

    // Cycle until the FIN is emitted
    bool foundFin = false;
    for (U32 cycle = 0; (cycle < 20) && !foundFin; ++cycle) {
        this->invoke_to_run1Hz(0, 0);
        this->component.doDispatch();

        for (FwSizeType i = 0; (i < this->fromPortHistory_dataOut->size()) && !foundFin; ++i) {
            Fw::Buffer pduBuffer = this->getSentPduBuffer(static_cast<FwIndexType>(i));
            const U8* pduData;
            FwSizeType pduSize;
            if (this->getPduData(pduBuffer, pduData, pduSize) &&
                (Cfdp::peekPduType(Fw::Buffer(const_cast<U8*>(pduData), pduSize)) == Cfdp::PduTypeEnum::FINISHED)) {
                foundFin = true;
            }
        }
    }
    ASSERT_TRUE(foundFin) << "FIN should be sent for a completed zero-length transfer";

    EXPECT_EQ(RxSubState::RX_SUB_STATE_CLOSEOUT_SYNC, setup.txn->m_state_data.receive.sub_state);
    EXPECT_FALSE(TxnStatusIsError(setup.txn->m_history->txn_stat)) << "Zero-length transfer should not fault";

    cleanupTestFile(dstFile);
}

void CfdpManagerTester::testClass2RxFileDataOffsetOverflow() {
    const U8 channelId = 0;
    const U32 transactionSeq = 501;
    const U16 dataSize = 32;
    // Offset chosen so that offset + dataSize runs past the receive limit (and, at the default
    // limit, would wrap the 32-bit file offset space)
    const FileSize offset = RxFileSizeLimit() - (dataSize / 2);
    U8 data[dataSize];
    memset(data, 0xA5, sizeof(data));

    // Class 2 FileData arriving before any metadata starts an R2 transaction with no declared
    // file size. The PDU must still be rejected rather than overflowing the offset arithmetic.
    sendFileDataPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq, offset, dataSize, data,
                    Cfdp::Class::CLASS_2);
    component.doDispatch();

    Transaction* txn = findTransaction(channelId, transactionSeq);
    ASSERT_NE(nullptr, txn) << "R2 transaction should be created for FileData received before metadata";
    EXPECT_FALSE(txn->m_flags.rx.md_recv);

    ASSERT_EVENTS_RxFileDataOutOfBounds_SIZE(1);
    ASSERT_EVENTS_RxFileDataOutOfBounds(0,  // index
                                        Cfdp::Class::CLASS_2, TEST_GROUND_EID, transactionSeq, offset, dataSize,
                                        RxFileSizeLimit());

    // Cycle once so channel telemetry is emitted
    this->invoke_to_run1Hz(0, 0);
    this->component.doDispatch();

    ASSERT_GE(this->tlmHistory_ChannelTelemetry->size(), 1u);
    U32 tlmIndex = static_cast<U32>(this->tlmHistory_ChannelTelemetry->size() - 1);
    Cfdp::ChannelTelemetryArray tlm = this->tlmHistory_ChannelTelemetry->at(tlmIndex).arg;
    EXPECT_EQ(0u, tlm[channelId].get_recvFileDataBytes()) << "Rejected FileData must not be written";

    cleanupTestFile(txn->m_history->fnames.dst_filename.toChar());
}

void CfdpManagerTester::testClass2RxDataBeforeMdPastDeclaredSize() {
    const U8 channelId = 0;
    const U32 transactionSeq = 502;
    const U16 dataSize = 16;
    const FileSize farOffset = 4096;
    const FileSize declaredSize = dataSize;
    const char* srcFile = "/ground/far_offset.bin";
    const char* dstFile = "test/ut/output/far_offset_rx.bin";
    U8 data[dataSize];
    memset(data, 0x5A, sizeof(data));
    cleanupTestFile(dstFile);

    // Class 2 FileData before metadata, far past the size the metadata will declare
    sendFileDataPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq, farOffset, dataSize, data,
                    Cfdp::Class::CLASS_2);
    component.doDispatch();

    Transaction* txn = findTransaction(channelId, transactionSeq);
    ASSERT_NE(nullptr, txn) << "R2 transaction should be created for FileData received before metadata";
    EXPECT_FALSE(txn->m_flags.rx.md_recv);
    EXPECT_EQ(farOffset + dataSize, txn->m_state_data.receive.max_recv_end);
    // Before metadata the transaction writes to its temp file
    const Fw::String tempFile = txn->m_history->fnames.dst_filename;

    // Metadata then declares a file smaller than the data already received
    this->clearHistory();
    sendMetadataPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq, declaredSize, srcFile,
                    dstFile, Cfdp::Class::CLASS_2, 1);
    component.doDispatch();

    ASSERT_EVENTS_RxDataPastMdSize_SIZE(1);
    ASSERT_EVENTS_RxDataPastMdSize(0, Cfdp::Class::CLASS_2, TEST_GROUND_EID, transactionSeq, farOffset + dataSize,
                                   declaredSize);
    EXPECT_EQ(TxnStatus::TXN_STATUS_FILE_SIZE_ERROR, txn->m_history->txn_stat);
    EXPECT_TRUE(txn->m_flags.rx.send_fin) << "Sender must be told the transfer failed";
    EXPECT_FALSE(txn->m_flags.rx.md_recv) << "Rejected metadata must not complete the transaction setup";
    EXPECT_FALSE(Os::FileSystem::exists(dstFile)) << "Oversized temp file must not be moved to the destination";

    cleanupTestFile(tempFile.toChar());
    cleanupTestFile(dstFile);
}

void CfdpManagerTester::testClass2RxDataBeforeMdAtDeclaredSize() {
    const U8 channelId = 0;
    const U32 transactionSeq = 503;
    const U16 dataSize = 16;
    const FileSize declaredSize = 2 * dataSize;
    const char* srcFile = "/ground/at_size.bin";
    const char* dstFile = "test/ut/output/at_size_rx.bin";
    U8 data[dataSize];
    memset(data, 0x3C, sizeof(data));
    cleanupTestFile(dstFile);

    // Control: FileData before metadata that ends exactly at the declared size is kept
    sendFileDataPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq, declaredSize - dataSize,
                    dataSize, data, Cfdp::Class::CLASS_2);
    component.doDispatch();

    Transaction* txn = findTransaction(channelId, transactionSeq);
    ASSERT_NE(nullptr, txn);
    const Fw::String tempFile = txn->m_history->fnames.dst_filename;

    this->clearHistory();
    sendMetadataPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq, declaredSize, srcFile,
                    dstFile, Cfdp::Class::CLASS_2, 1);
    component.doDispatch();

    ASSERT_EVENTS_RxDataPastMdSize_SIZE(0);
    EXPECT_FALSE(TxnStatusIsError(txn->m_history->txn_stat));
    EXPECT_TRUE(txn->m_flags.rx.md_recv);
    EXPECT_TRUE(Os::FileSystem::exists(dstFile)) << "In-bounds temp file must be moved to the destination";

    cleanupTestFile(tempFile.toChar());
    cleanupTestFile(dstFile);
}

void CfdpManagerTester::runTxSourceTruncatedCase(Cfdp::Class::T cfdpClass, const char* srcFile) {
    const U8 channelId = TEST_CHANNEL_ID_0;
    // Large enough that the downlink spans several cycles at the default throttle
    const FwSizeType fileSize = 200000;

    FwSizeType actualSize;
    createAndVerifyTestFile(srcFile, fileSize, actualSize);
    TransactionSetup setup;
    const TxnState expectedState =
        (cfdpClass == Cfdp::Class::CLASS_1) ? TxnState::TXN_STATE_S1 : TxnState::TXN_STATE_S2;
    setupTxTransaction(srcFile, "/dest/truncated.bin", channelId, TEST_GROUND_EID, cfdpClass, TEST_PRIORITY,
                       expectedState, setup);

    // First cycle opens the source and sends part of it
    this->invoke_to_run1Hz(0, 0);
    this->component.doDispatch();
    ASSERT_GT(setup.txn->m_foffs, 0U);
    ASSERT_LT(setup.txn->m_foffs, setup.txn->m_fsize) << "Downlink must still be in progress";
    const FileSize truncatedAt = setup.txn->m_foffs;

    // Something onboard truncates the source while it is being sent; the transaction keeps its
    // open handle, so later reads at the current offset return 0 bytes
    Os::File truncator;
    ASSERT_EQ(Os::File::OP_OK, truncator.open(srcFile, Os::File::OPEN_CREATE, Os::File::OVERWRITE));
    truncator.close();

    this->clearHistory();
    const FwSizeType pdusBefore = this->fromPortHistory_dataOut->size();
    for (U32 cycle = 0; cycle < 10; cycle++) {
        this->invoke_to_run1Hz(0, 0);
        this->component.doDispatch();
    }

    ASSERT_EVENTS_TxFileShortRead_SIZE(1);
    ASSERT_EVENTS_TxFileShortRead(0, cfdpClass, component.getLocalEidParam(), setup.expectedSeqNum, srcFile,
                                  truncatedAt, static_cast<FileSize>(fileSize));
    ASSERT_EVENTS_TxFileTransferCompleted_SIZE(0);
    if (cfdpClass == Cfdp::Class::CLASS_1) {
        // Class 1 finishes right after its EOF, and the transaction may already be recycled, so
        // check the failure event rather than transaction state
        ASSERT_EVENTS_TxFileTransferFailed_SIZE(1);
        ASSERT_EVENTS_TxFileTransferFailed(0, cfdpClass, setup.expectedSeqNum, component.getLocalEidParam(), srcFile,
                                           TEST_GROUND_EID, "/dest/truncated.bin",
                                           static_cast<U8>(TxnStatus::TXN_STATUS_FILESTORE_REJECTION));
    } else {
        // Class 2 has sent its EOF with the error and is waiting for the EOF-ACK
        ASSERT_NE(nullptr, setup.txn->m_history);
        EXPECT_EQ(TxnStatus::TXN_STATUS_FILESTORE_REJECTION, setup.txn->m_history->txn_stat);
        EXPECT_GE(setup.txn->m_state_data.send.sub_state, TxSubState::TX_SUB_STATE_EOF)
            << "Downlink must stop sending file data and move to EOF";
    }
    // Without the check, every cycle sends max_outgoing_pdus_per_cycle empty File Data PDUs
    EXPECT_LE(this->fromPortHistory_dataOut->size() - pdusBefore, 4U)
        << "Only the EOF (and its retries) should be sent after the source was truncated";

    cleanupTestFile(srcFile);
}

void CfdpManagerTester::testClass1TxSourceTruncated() {
    runTxSourceTruncatedCase(Cfdp::Class::CLASS_1, "test/ut/output/tx_truncated_c1.bin");
}

void CfdpManagerTester::testClass2TxSourceTruncated() {
    runTxSourceTruncatedCase(Cfdp::Class::CLASS_2, "test/ut/output/tx_truncated_c2.bin");
}

void CfdpManagerTester::testClass2RxTruncatedFileDataCrcSpin() {
    const char* groundSrcFile = "/ground/test_class2_rx_crcspin_source.bin";
    const char* dstFile = "test/ut/output/test_class2_rx_crcspin_received.bin";
    const U8 channelId = 0;
    const U32 transactionSeq = 7;
    const U32 declaredFileSize = 0x10000000;

    // Metadata declares a large file and creates a zero-length destination.
    TransactionSetup setup;
    setupRxTransaction(groundSrcFile, dstFile, channelId, TEST_GROUND_EID, Cfdp::Class::CLASS_2, declaredFileSize,
                       transactionSeq, TxnState::TXN_STATE_R2, setup);

    // A FileData PDU declaring 196 payload bytes but carrying 2 fails deserialization.
    U8 pdu[] = {0x00, 0x03, 0x34, 0x00, 0xC8, 0x00, 0x64, 0x07, 0x2A, 0x00, 0x00, 0x00, 0x00, 0xAA, 0xBB};
    pdu[6] = static_cast<U8>(TEST_GROUND_EID);
    pdu[7] = static_cast<U8>(transactionSeq);
    pdu[8] = static_cast<U8>(component.getLocalEidParam());
    Fw::Buffer fileDataBuffer(pdu, sizeof(pdu));
    this->invoke_to_dataIn(channelId, fileDataBuffer);
    this->component.doDispatch();

    // The malformed PDU must fault the transaction, not leave it in a no-error state that later
    // invites CRC processing of a file shorter than the declared size.
    ASSERT_EVENTS_FailFileDataPduDeserialization_SIZE(1);
    EXPECT_EQ(TxnStatus::TXN_STATUS_PROTOCOL_ERROR, setup.txn->m_history->txn_stat);
    EXPECT_EQ(TxnState::TXN_STATE_R2, setup.txn->m_state) << "Faulted transaction must stay open to send its FIN";

    // One tick. Before the fix this never returned: r2CalcCrcChunk looped on end-of-file short
    // reads that advanced neither rx_crc_calc_bytes nor count_bytes. The tick sends the FIN that
    // reports the fault, without CRC processing.
    this->clearHistory();
    this->invoke_to_run1Hz(0, 0);
    this->component.doDispatch();

    ASSERT_EQ(1u, this->fromPortHistory_dataOut->size());
    ASSERT_TRUE(isSentPduType(0, Cfdp::PduTypeEnum::FINISHED));
    EXPECT_EQ(RxSubState::RX_SUB_STATE_CLOSEOUT_SYNC, setup.txn->m_state_data.receive.sub_state);
    EXPECT_FALSE(setup.txn->m_flags.com.crc_calc);
    ASSERT_EVENTS_RxReadCrcFailed_SIZE(0);

    cleanupTestFile(dstFile);
}

void CfdpManagerTester::testClass2RxCrcShortFile() {
    const char* groundSrcFile = "/ground/test_class2_rx_crcshort_source.bin";
    const char* dstFile = "test/ut/output/test_class2_rx_crcshort_received.bin";
    const U8 channelId = 0;
    const U32 transactionSeq = 504;
    const U16 dataSize = 16;
    U8 data[dataSize] = {};
    memset(data, 0x5A, sizeof(data));

    TransactionSetup setup;
    setupRxTransaction(groundSrcFile, dstFile, channelId, TEST_GROUND_EID, Cfdp::Class::CLASS_2, dataSize,
                       transactionSeq, TxnState::TXN_STATE_R2, setup);

    sendFileDataPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq, 0, dataSize, data,
                    Cfdp::Class::CLASS_2);
    component.doDispatch();

    // Drive the transaction into CRC verification with a declared size larger than the bytes on
    // disk. r2CalcCrcChunk must treat the resulting end-of-file short read as a file size error
    // rather than as progress.
    setup.txn->m_fsize = 4 * dataSize;
    setup.txn->m_flags.rx.send_fin = true;

    this->invoke_to_run1Hz(0, 0);
    this->component.doDispatch();

    ASSERT_EVENTS_RxReadCrcFailed_SIZE(1);
    ASSERT_EVENTS_RxReadCrcFailed(0, Cfdp::Class::CLASS_2, TEST_GROUND_EID, transactionSeq, 4 * dataSize, dataSize);
    EXPECT_EQ(TxnStatus::TXN_STATUS_FILE_SIZE_ERROR, setup.txn->m_history->txn_stat);
    EXPECT_FALSE(setup.txn->m_flags.com.crc_calc);

    cleanupTestFile(dstFile);
}

void CfdpManagerTester::testClass2RxChunkListAboveNakMaxSegments() {
    // A project may set CFDP_CHANNEL_NUM_RX_CHUNKS_PER_TRANSACTION above NakMaxSegments. With more
    // gaps than one NAK PDU can carry, each NAK PDU carries NakMaxSegments requests in file order,
    // later NAK PDUs request the remaining gaps, and sentNakSegmentRequests counts the requests sent.
    const U8 channelId = TEST_CHANNEL_ID_0;
    const U32 transactionSeq = 504;
    const FileSize runSize = 16;
    const U32 numGaps = 2 * NakMaxSegments + 3;
    const U32 fileSize = 2 * runSize * numGaps;
    const char* srcFile = "/ground/many_gaps.bin";
    const char* dstFile = "test/ut/output/many_gaps_rx.bin";
    cleanupTestFile(dstFile);

    TransactionSetup setup{};
    setupRxTransaction(srcFile, dstFile, channelId, TEST_GROUND_EID, Cfdp::Class::CLASS_2, fileSize, transactionSeq,
                       TxnState::TXN_STATE_R2, setup);
    ASSERT_NE(nullptr, setup.txn);

    // RX chunk list of 4 * NakMaxSegments chunks. Gap k is [2k * runSize, (2k + 1) * runSize); the
    // data after it is received.
    constexpr ChunkIdx listSize = static_cast<ChunkIdx>(4 * NakMaxSegments);
    Chunk listMem[listSize] = {};
    CfdpChunkWrapper list(listSize, listMem);
    for (U32 k = 0; k < numGaps; k++) {
        list.chunks.add((2 * k + 1) * runSize, runSize);
    }
    ASSERT_EQ(numGaps, list.chunks.getCount());

    CfdpChunkWrapper* const configuredList = setup.txn->m_chunks;
    // Use only EXPECT_* from here to the restore below: a fatal ASSERT_* would leave m_chunks pointing at `list`
    setup.txn->m_chunks = &list;
    Channel* chan = this->component.m_engine->m_channels[channelId];

    U32 gapsRequested = 0;
    while (gapsRequested < numGaps) {
        const U32 gapsLeft = numGaps - gapsRequested;
        const U32 expectedCount = (gapsLeft < NakMaxSegments) ? gapsLeft : static_cast<U32>(NakMaxSegments);
        Cfdp::SegmentRequest expected[NakMaxSegments];
        for (U32 i = 0; i < expectedCount; i++) {
            const U32 k = gapsRequested + i;
            expected[i].offsetStart = 2 * k * runSize;
            expected[i].offsetEnd = (2 * k + 1) * runSize;
        }
        const U32 sentBefore = this->component.m_channelTelemetry[channelId].get_sentNakSegmentRequests();

        this->clearHistory();
        chan->m_outgoingCounter = 0;
        EXPECT_EQ(Cfdp::Status::SUCCESS, setup.txn->rSubstateSendNak());
        EXPECT_FALSE(setup.txn->m_flags.rx.complete);
        EXPECT_EQ(1u, this->fromPortHistory_dataOut->size()) << "One NAK PDU per call";
        if (this->fromPortHistory_dataOut->size() == 1u) {
            verifyNakPdu(this->getSentPduBuffer(0), TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq, 0, 0,
                         static_cast<U8>(expectedCount), expected);
        }
        EXPECT_EQ(sentBefore + expectedCount,
                  this->component.m_channelTelemetry[channelId].get_sentNakSegmentRequests())
            << "sentNakSegmentRequests must count the requests in the NAK PDU";

        // The sender resends the requested data
        for (U32 i = 0; i < expectedCount; i++) {
            list.chunks.add(expected[i].offsetStart, runSize);
        }
        gapsRequested += expectedCount;
    }

    // Every gap was requested and filled: no NAK PDU is sent and reception is complete
    this->clearHistory();
    chan->m_outgoingCounter = 0;
    EXPECT_EQ(Cfdp::Status::SUCCESS, setup.txn->rSubstateSendNak());
    EXPECT_EQ(0u, this->fromPortHistory_dataOut->size());
    EXPECT_TRUE(setup.txn->m_flags.rx.complete);

    setup.txn->m_chunks = configuredList;
    cleanupTestFile(dstFile);
}

void CfdpManagerTester::testClass2RxZeroLengthFileData() {
    // Regression test for GHSA-mh5x-2m6h-8267.
    //
    // A syntactically valid Class 2 FileData PDU that carries a complete file offset but zero
    // file-data octets (PDU payload length equal to the encoded offset length) deserializes with
    // dataSize == 0. Before the fix this reached CfdpChunkList::combineNext(), where a zero-size
    // chunk violated FW_ASSERT(chunk_end > chunk->offset) and terminated the process via FATAL.
    //
    // Received before any metadata, this starts an R2 transaction (bound == FileSize max), so the
    // offset/size bounds check does not reject it. The engine must instead treat the empty segment
    // as a harmless no-op: no bytes written, no gap tracked, no fault, and above all no crash.
    const U8 channelId = 0;
    const U32 transactionSeq = 502;
    const FileSize offset = 0;
    const U16 dataSize = 0;
    U8 data[1] = {0xA5};  // non-null pointer; zero octets are actually serialized

    // Reaching this call at all after component dispatch proves the assertion no longer fires.
    sendFileDataPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq, offset, dataSize, data,
                    Cfdp::Class::CLASS_2);
    component.doDispatch();

    Transaction* txn = findTransaction(channelId, transactionSeq);
    ASSERT_NE(nullptr, txn) << "R2 transaction should be created for FileData received before metadata";
    EXPECT_FALSE(txn->m_flags.rx.md_recv);

    // An empty segment is neither out of bounds nor a fault; it is simply ignored.
    ASSERT_EVENTS_RxFileDataOutOfBounds_SIZE(0);
    EXPECT_FALSE(TxnStatusIsError(txn->m_history->txn_stat)) << "Empty FileData segment must not fault the transaction";

    // Cycle once so channel telemetry is emitted
    this->invoke_to_run1Hz(0, 0);
    this->component.doDispatch();

    ASSERT_GE(this->tlmHistory_ChannelTelemetry->size(), 1u);
    U32 tlmIndex = static_cast<U32>(this->tlmHistory_ChannelTelemetry->size() - 1);
    Cfdp::ChannelTelemetryArray tlm = this->tlmHistory_ChannelTelemetry->at(tlmIndex).arg;
    EXPECT_EQ(0u, tlm[channelId].get_recvFileDataBytes()) << "Empty FileData segment writes no bytes";
    EXPECT_EQ(0u, tlm[channelId].get_recvErrors()) << "Empty FileData segment must not raise a receive error";

    cleanupTestFile(txn->m_history->fnames.dst_filename.toChar());
}

void CfdpManagerTester::startClass2RxWithPartialFile(const char* dstFile, U32 transactionSeq, TransactionSetup& setup) {
    const U8 channelId = 0;
    const U16 dataSize = 16;
    const FileSize declaredSize = 4 * dataSize;
    U8 data[dataSize] = {};
    memset(data, 0x3C, sizeof(data));
    cleanupTestFile(dstFile);

    setupRxTransaction("/ground/test_class2_rx_cancel_source.bin", dstFile, channelId, TEST_GROUND_EID,
                       Cfdp::Class::CLASS_2, declaredSize, transactionSeq, TxnState::TXN_STATE_R2, setup);

    // Only the first segment arrives, leaving a gap at the end of the file
    this->clearHistory();
    sendFileDataPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq, 0, dataSize, data,
                    Cfdp::Class::CLASS_2);
    component.doDispatch();
}

void CfdpManagerTester::sendEofCancelAndExpectFinPending(TransactionSetup& setup, U32 transactionSeq) {
    const U8 channelId = 0;
    // An EOF (cancel) carries the progress so far as its file size; it is not checked against the
    // size declared in the Metadata PDU
    this->clearHistory();
    sendEofPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
               Cfdp::ConditionCode::CONDITION_CODE_CANCEL_REQUEST_RECEIVED, 0, 16, Cfdp::Class::CLASS_2);
    component.doDispatch();

    ASSERT_EVENTS_RxEofCancelReceived_SIZE(1);
    ASSERT_EVENTS_RxEofCancelReceived(0, Cfdp::Class::CLASS_2, TEST_GROUND_EID, transactionSeq);
    EXPECT_TRUE(setup.txn->m_flags.rx.eof_recv);
    EXPECT_TRUE(setup.txn->m_flags.rx.send_eof_ack);
    EXPECT_TRUE(setup.txn->m_flags.rx.send_fin) << "EOF (cancel) must be answered with a FIN in Class 2";
    EXPECT_EQ(TxnState::TXN_STATE_R2, setup.txn->m_state) << "Transaction must stay open until ACK(FIN)";
    EXPECT_EQ(TxnStatus::TXN_STATUS_CANCEL_REQUEST_RECEIVED, setup.txn->m_history->txn_stat);
}

void CfdpManagerTester::runOneCycle() {
    this->invoke_to_run1Hz(0, 0);
    this->component.doDispatch();
}

bool CfdpManagerTester::isSentPduType(FwIndexType pduIndex, Cfdp::PduTypeEnum::T pduType) {
    const U8* pduData = nullptr;
    FwSizeType pduSize = 0;
    Fw::Buffer pduBuffer = this->getSentPduBuffer(pduIndex);
    // const_cast: Fw::Buffer takes a non-const pointer; peekPduType only reads the bytes
    return this->getPduData(pduBuffer, pduData, pduSize) &&
           (Cfdp::peekPduType(Fw::Buffer(const_cast<U8*>(pduData), pduSize)) == pduType);
}

U32 CfdpManagerTester::runCyclesCountingSentPdus(TransactionSetup& setup,
                                                 Cfdp::PduTypeEnum::T pduType,
                                                 U32 maxCycles,
                                                 U32 stopAtCount) {
    U32 count = 0;
    FwSizeType checked = this->fromPortHistory_dataOut->size();
    for (U32 cycle = 0; (cycle < maxCycles) && (count < stopAtCount) && (setup.txn->m_state == TxnState::TXN_STATE_R2);
         ++cycle) {
        this->runOneCycle();
        for (; checked < this->fromPortHistory_dataOut->size(); ++checked) {
            if (isSentPduType(static_cast<FwIndexType>(checked), pduType)) {
                ++count;
            }
        }
    }
    return count;
}

void CfdpManagerTester::expectNextCycleSendsEofAck(U32 transactionSeq) {
    this->clearHistory();
    this->runOneCycle();
    ASSERT_EQ(1u, this->fromPortHistory_dataOut->size());
    verifyAckPdu(this->getSentPduBuffer(0), TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
                 Cfdp::FileDirective::FILE_DIRECTIVE_END_OF_FILE, 1,
                 Cfdp::ConditionCode::CONDITION_CODE_CANCEL_REQUEST_RECEIVED,
                 Cfdp::AckTxnStatus::ACK_TXN_STATUS_ACTIVE);
}

void CfdpManagerTester::expectNextCycleSendsCancelFin(TransactionSetup& setup,
                                                      U32 transactionSeq,
                                                      Cfdp::ConditionCode expectedConditionCode) {
    this->clearHistory();
    this->runOneCycle();
    ASSERT_EQ(1u, this->fromPortHistory_dataOut->size());
    ASSERT_TRUE(isSentPduType(0, Cfdp::PduTypeEnum::FINISHED)) << "FIN must follow the ACK(EOF)";
    verifyFinPdu(this->getSentPduBuffer(0), TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
                 expectedConditionCode, Cfdp::FinDeliveryCode::FIN_DELIVERY_CODE_INCOMPLETE,
                 Cfdp::FinFileStatus::FIN_FILE_STATUS_DISCARDED);
    EXPECT_EQ(TxnState::TXN_STATE_R2, setup.txn->m_state);
    EXPECT_EQ(RxSubState::RX_SUB_STATE_CLOSEOUT_SYNC, setup.txn->m_state_data.receive.sub_state);
}

void CfdpManagerTester::sendFinAckAndExpectClosed(TransactionSetup& setup, U32 transactionSeq) {
    const U8 channelId = 0;
    this->clearHistory();
    this->sendAckPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
                     Cfdp::FileDirective::FILE_DIRECTIVE_FIN, 1,
                     Cfdp::ConditionCode::CONDITION_CODE_CANCEL_REQUEST_RECEIVED,
                     Cfdp::AckTxnStatus::ACK_TXN_STATUS_TERMINATED);
    this->component.doDispatch();
    EXPECT_EQ(TxnState::TXN_STATE_HOLD, setup.txn->m_state);
    EXPECT_EQ(TxnStatus::TXN_STATUS_CANCEL_REQUEST_RECEIVED, setup.txn->m_history->txn_stat);
    ASSERT_EVENTS_RxFileTransferCompleted_SIZE(0);
}

void CfdpManagerTester::expectFinRetransmittedUntilAckLimit(TransactionSetup& setup) {
    // No ACK(FIN) arrives: the ACK timer must retransmit the FIN and give up at the ACK limit, like any
    // other Class 2 FIN. Stop before the inactivity timer could fire, so only the ACK timer is exercised.
    const U8 channelId = 0;
    const U32 maxCycles = this->component.getInactivityTimerParam(channelId) - 1;
    this->clearHistory();
    const U32 finCount = runCyclesCountingSentPdus(setup, Cfdp::PduTypeEnum::FINISHED, maxCycles, maxCycles);
    U32 nakCount = 0;
    for (FwSizeType i = 0; i < this->fromPortHistory_dataOut->size(); ++i) {
        if (isSentPduType(static_cast<FwIndexType>(i), Cfdp::PduTypeEnum::NEGATIVE_ACK)) {
            ++nakCount;
        }
    }
    EXPECT_EQ(0u, nakCount) << "No NAK may follow an EOF (cancel)";
    EXPECT_FALSE(setup.txn->m_flags.com.inactivity_fired) << "Only the ACK timer may drive the retransmissions";
    EXPECT_EQ(static_cast<U32>(this->component.getAckLimitParam(channelId)), finCount)
        << "FIN for EOF (cancel) must be retransmitted with a full ACK retry budget";
    ASSERT_EVENTS_RxAckLimitReached_SIZE(1);
    ASSERT_EVENTS_RxAckLimitReached(0, Cfdp::Class::CLASS_2, TEST_GROUND_EID, setup.txn->m_history->seq_num);
    EXPECT_EQ(TxnState::TXN_STATE_HOLD, setup.txn->m_state) << "Transaction must be abandoned at the ACK limit";
}

void CfdpManagerTester::testClass2RxEofCancelSendsFin() {
    const U32 transactionSeq = 510;
    const char* dstFile = "test/ut/output/test_class2_rx_cancel_received.bin";
    TransactionSetup setup{};
    startClass2RxWithPartialFile(dstFile, transactionSeq, setup);
    sendEofCancelAndExpectFinPending(setup, transactionSeq);
    expectNextCycleSendsEofAck(transactionSeq);
    expectNextCycleSendsCancelFin(setup, transactionSeq, Cfdp::ConditionCode::CONDITION_CODE_CANCEL_REQUEST_RECEIVED);
    sendFinAckAndExpectClosed(setup, transactionSeq);
    cleanupTestFile(dstFile);
}

void CfdpManagerTester::testClass2RxEofCancelFinRetransmit() {
    const U32 transactionSeq = 511;
    const char* dstFile = "test/ut/output/test_class2_rx_cancel_retx_received.bin";
    TransactionSetup setup{};
    startClass2RxWithPartialFile(dstFile, transactionSeq, setup);
    sendEofCancelAndExpectFinPending(setup, transactionSeq);
    expectFinRetransmittedUntilAckLimit(setup);
    cleanupTestFile(dstFile);
}

void CfdpManagerTester::testClass2RxEofCancelAfterNakRetries() {
    // NAK recovery has nearly used up its retries when the sender cancels; the FIN closeout must
    // still get its own retries
    const U8 channelId = 0;
    const U32 transactionSeq = 512;
    const char* dstFile = "test/ut/output/test_class2_rx_cancel_nak_received.bin";
    const U32 nakRetries = static_cast<U32>(this->component.getAckLimitParam(channelId)) - 1;
    ASSERT_GT(static_cast<U32>(this->component.getNackLimitParam(channelId)), nakRetries)
        << "Test needs NAK recovery to stay below the NAK limit";
    TransactionSetup setup{};
    startClass2RxWithPartialFile(dstFile, transactionSeq, setup);

    // The ACK timer drives NAKs for the missing data until one short of the ACK limit
    this->clearHistory();
    const U32 maxCycles = this->component.getInactivityTimerParam(channelId) - 1;
    const U32 nakCount = runCyclesCountingSentPdus(setup, Cfdp::PduTypeEnum::NEGATIVE_ACK, maxCycles, nakRetries);
    ASSERT_EQ(nakRetries, nakCount);

    sendEofCancelAndExpectFinPending(setup, transactionSeq);
    expectFinRetransmittedUntilAckLimit(setup);
    cleanupTestFile(dstFile);
}

void CfdpManagerTester::testClass2RxEofCancelWithNakPending() {
    // The ACK timer has just asked for a NAK (sent on the next cycle) when the sender cancels; that
    // NAK must not go out
    const U8 channelId = 0;
    const U32 transactionSeq = 513;
    const char* dstFile = "test/ut/output/test_class2_rx_cancel_nak_pending_received.bin";
    TransactionSetup setup{};
    startClass2RxWithPartialFile(dstFile, transactionSeq, setup);

    this->clearHistory();
    const U32 maxCycles = this->component.getInactivityTimerParam(channelId) - 1;
    bool nakPending = false;
    for (U32 cycle = 0; (cycle < maxCycles) && !nakPending; ++cycle) {
        this->runOneCycle();
        nakPending = setup.txn->m_flags.rx.send_nak;
    }
    ASSERT_TRUE(nakPending) << "Test needs a NAK requested but not yet sent";
    ASSERT_EQ(0u, this->fromPortHistory_dataOut->size()) << "No NAK may have been sent yet";

    sendEofCancelAndExpectFinPending(setup, transactionSeq);
    expectFinRetransmittedUntilAckLimit(setup);
    cleanupTestFile(dstFile);
}

void CfdpManagerTester::testClass2RxEofCancelKeepsEarlierError() {
    // An error recorded before the EOF (cancel) is the one the FIN reports
    const U8 channelId = 0;
    const U32 transactionSeq = 514;
    const U16 dataSize = 16;
    const FileSize farOffset = 4096;
    const char* srcFile = "/ground/test_class2_rx_cancel_err_source.bin";
    const char* dstFile = "test/ut/output/test_class2_rx_cancel_err_received.bin";
    U8 data[dataSize] = {};
    memset(data, 0x5A, sizeof(data));
    cleanupTestFile(dstFile);

    // FileData before Metadata, past the size the Metadata then declares: file size error
    this->clearHistory();
    sendFileDataPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq, farOffset, dataSize, data,
                    Cfdp::Class::CLASS_2);
    component.doDispatch();
    TransactionSetup setup{};
    setup.txn = findTransaction(channelId, transactionSeq);
    ASSERT_NE(nullptr, setup.txn);
    const Fw::String tempFile = setup.txn->m_history->fnames.dst_filename;
    this->clearHistory();
    sendMetadataPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq, dataSize, srcFile,
                    dstFile, Cfdp::Class::CLASS_2, 1);
    component.doDispatch();
    ASSERT_EQ(TxnStatus::TXN_STATUS_FILE_SIZE_ERROR, setup.txn->m_history->txn_stat);

    this->clearHistory();
    sendEofPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
               Cfdp::ConditionCode::CONDITION_CODE_CANCEL_REQUEST_RECEIVED, 0, dataSize, Cfdp::Class::CLASS_2);
    component.doDispatch();
    ASSERT_EVENTS_RxEofCancelReceived_SIZE(1);
    ASSERT_EVENTS_RxEofCancelReceived(0, Cfdp::Class::CLASS_2, TEST_GROUND_EID, transactionSeq);
    EXPECT_EQ(TxnStatus::TXN_STATUS_FILE_SIZE_ERROR, setup.txn->m_history->txn_stat)
        << "EOF (cancel) must not overwrite an earlier error";

    expectNextCycleSendsEofAck(transactionSeq);
    expectNextCycleSendsCancelFin(setup, transactionSeq, Cfdp::ConditionCode::CONDITION_CODE_FILE_SIZE_ERROR);

    cleanupTestFile(tempFile.toChar());
    cleanupTestFile(dstFile);
}

U32 CfdpManagerTester::countSentPdus(Cfdp::PduTypeEnum::T pduType) {
    U32 count = 0;
    for (FwSizeType i = 0; i < this->fromPortHistory_dataOut->size(); ++i) {
        if (isSentPduType(static_cast<FwIndexType>(i), pduType)) {
            ++count;
        }
    }
    return count;
}

void CfdpManagerTester::startClass2RxWithWholeFile(const char* dstFile, U32 transactionSeq, TransactionSetup& setup) {
    const U8 channelId = 0;
    const U16 dataSize = 16;
    U8 data[dataSize] = {};
    memset(data, 0x3C, sizeof(data));
    cleanupTestFile(dstFile);

    setupRxTransaction("/ground/test_class2_rx_eof_source.bin", dstFile, channelId, TEST_GROUND_EID,
                       Cfdp::Class::CLASS_2, dataSize, transactionSeq, TxnState::TXN_STATE_R2, setup);
    this->clearHistory();
    sendFileDataPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq, 0, dataSize, data,
                    Cfdp::Class::CLASS_2);
    component.doDispatch();
}

void CfdpManagerTester::testClass2RxRepeatedEofAcked() {
    // The file has a gap, so the reception stays open after the EOF; the sender repeats the EOF
    // because the ACK (EOF) was lost
    const U8 channelId = 0;
    const U32 transactionSeq = 520;
    const U32 eofCount = 4;
    const char* dstFile = "test/ut/output/test_class2_rx_repeated_eof_received.bin";
    TransactionSetup setup{};
    startClass2RxWithPartialFile(dstFile, transactionSeq, setup);

    this->clearHistory();
    for (U32 i = 0; i < eofCount; ++i) {
        sendEofPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
                   Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, 0, 64, Cfdp::Class::CLASS_2);
        component.doDispatch();
        EXPECT_TRUE(setup.txn->m_flags.rx.send_eof_ack) << "EOF " << i << " must be acknowledged";
        this->runOneCycle();
        EXPECT_FALSE(setup.txn->m_flags.rx.send_eof_ack);
    }
    EXPECT_EQ(eofCount, countSentPdus(Cfdp::PduTypeEnum::ACKNOWLEDGMENT));
    EXPECT_EQ(TxnState::TXN_STATE_R2, setup.txn->m_state);
    EXPECT_FALSE(TxnStatusIsError(setup.txn->m_history->txn_stat));
    cleanupTestFile(dstFile);
}

void CfdpManagerTester::testClass2RxEofCancelAfterEof() {
    // The sender cancels after its first EOF (no error) was received, while the receiver asks for
    // the missing data
    const U8 channelId = 0;
    const U32 transactionSeq = 521;
    const char* dstFile = "test/ut/output/test_class2_rx_cancel_after_eof_received.bin";
    TransactionSetup setup{};
    startClass2RxWithPartialFile(dstFile, transactionSeq, setup);

    sendEofPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
               Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, 0, 64, Cfdp::Class::CLASS_2);
    component.doDispatch();
    this->runOneCycle();
    ASSERT_TRUE(setup.txn->m_flags.rx.eof_recv);
    ASSERT_FALSE(setup.txn->m_flags.rx.send_eof_ack);

    sendEofCancelAndExpectFinPending(setup, transactionSeq);
    EXPECT_FALSE(setup.txn->m_flags.rx.send_nak) << "No NAK may follow an EOF (cancel)";
    expectNextCycleSendsEofAck(transactionSeq);
    expectNextCycleSendsCancelFin(setup, transactionSeq, Cfdp::ConditionCode::CONDITION_CODE_CANCEL_REQUEST_RECEIVED);
    sendFinAckAndExpectClosed(setup, transactionSeq);
    cleanupTestFile(dstFile);
}

void CfdpManagerTester::testClass2RxStartsFromEof() {
    // The Metadata and File Data PDUs of a small file were lost: the EOF is the first PDU seen
    const U8 channelId = 0;
    const U32 transactionSeq = 522;
    const FileSize fileSize = 16;

    this->clearHistory();
    sendEofPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
               Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, 0, fileSize, Cfdp::Class::CLASS_2);
    component.doDispatch();

    ASSERT_EVENTS_UnhandledPduInIdleState_SIZE(0);
    Transaction* txn = findTransaction(channelId, transactionSeq);
    ASSERT_NE(nullptr, txn) << "An EOF must start a Class 2 reception";
    const Fw::String tempFile = txn->m_history->fnames.dst_filename;
    EXPECT_EQ(TxnState::TXN_STATE_R2, txn->m_state);
    EXPECT_TRUE(txn->m_flags.rx.eof_recv);
    EXPECT_FALSE(txn->m_flags.rx.md_recv);
    EXPECT_EQ(fileSize, txn->m_state_data.receive.r2.eof_size);

    // The EOF is acknowledged, then a NAK asks for the Metadata and the data
    this->runOneCycle();
    ASSERT_EQ(1u, this->fromPortHistory_dataOut->size());
    verifyAckPdu(this->getSentPduBuffer(0), TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
                 Cfdp::FileDirective::FILE_DIRECTIVE_END_OF_FILE, 1, Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR,
                 Cfdp::AckTxnStatus::ACK_TXN_STATUS_ACTIVE);
    this->clearHistory();
    this->runOneCycle();
    ASSERT_EQ(1u, this->fromPortHistory_dataOut->size());
    EXPECT_TRUE(isSentPduType(0, Cfdp::PduTypeEnum::NEGATIVE_ACK));
    EXPECT_EQ(TxnState::TXN_STATE_R2, txn->m_state);
    EXPECT_FALSE(TxnStatusIsError(txn->m_history->txn_stat));

    cleanupTestFile(tempFile.toChar());
}

void CfdpManagerTester::testClass2RxFileDataFaultSendsFin() {
    // File data beyond the declared file size faults the reception
    const U8 channelId = 0;
    const U32 transactionSeq = 523;
    const U16 dataSize = 16;
    const char* dstFile = "test/ut/output/test_class2_rx_fd_fault_received.bin";
    U8 data[dataSize] = {};
    memset(data, 0x3C, sizeof(data));
    TransactionSetup setup{};
    startClass2RxWithWholeFile(dstFile, transactionSeq, setup);

    this->clearHistory();
    sendFileDataPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq, dataSize, dataSize, data,
                    Cfdp::Class::CLASS_2);
    component.doDispatch();
    EXPECT_EQ(TxnStatus::TXN_STATUS_FILE_SIZE_ERROR, setup.txn->m_history->txn_stat);
    ASSERT_EQ(TxnState::TXN_STATE_R2, setup.txn->m_state) << "Reception must stay open to send its FIN";
    EXPECT_TRUE(setup.txn->m_flags.rx.send_fin);
    ASSERT_EVENTS_RxFileTransferFailed_SIZE(0);

    // The FIN carries the condition code of the fault
    this->runOneCycle();
    ASSERT_EQ(1u, this->fromPortHistory_dataOut->size());
    ASSERT_TRUE(isSentPduType(0, Cfdp::PduTypeEnum::FINISHED));
    verifyFinPdu(this->getSentPduBuffer(0), TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
                 Cfdp::ConditionCode::CONDITION_CODE_FILE_SIZE_ERROR,
                 Cfdp::FinDeliveryCode::FIN_DELIVERY_CODE_INCOMPLETE, Cfdp::FinFileStatus::FIN_FILE_STATUS_DISCARDED);

    // The EOF that follows is acknowledged
    this->clearHistory();
    sendEofPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
               Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, 0, dataSize, Cfdp::Class::CLASS_2);
    component.doDispatch();
    this->runOneCycle();
    EXPECT_EQ(1u, countSentPdus(Cfdp::PduTypeEnum::ACKNOWLEDGMENT));

    // No ACK (FIN) arrives: the FIN is repeated up to the ACK limit. The first FIN is already out.
    const U32 maxCycles = this->component.getInactivityTimerParam(channelId) - 2;
    this->clearHistory();
    const U32 finCount = runCyclesCountingSentPdus(setup, Cfdp::PduTypeEnum::FINISHED, maxCycles, maxCycles);
    EXPECT_EQ(static_cast<U32>(this->component.getAckLimitParam(channelId)) - 1, finCount);
    EXPECT_EQ(0u, countSentPdus(Cfdp::PduTypeEnum::NEGATIVE_ACK));
    ASSERT_EVENTS_RxAckLimitReached_SIZE(1);
    EXPECT_EQ(TxnState::TXN_STATE_HOLD, setup.txn->m_state);
    ASSERT_EVENTS_RxFileTransferFailed_SIZE(1);
    ASSERT_EVENTS_RxFileTransferCompleted_SIZE(0);
    cleanupTestFile(dstFile);
}

void CfdpManagerTester::testClass2RxEofSizeMismatchAckedFinRepeated() {
    const U8 channelId = 0;
    const U32 transactionSeq = 524;
    const char* dstFile = "test/ut/output/test_class2_rx_eof_size_received.bin";
    TransactionSetup setup{};
    startClass2RxWithWholeFile(dstFile, transactionSeq, setup);

    // The EOF declares twice the size that the Metadata PDU declared
    this->clearHistory();
    sendEofPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
               Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, 0, 32, Cfdp::Class::CLASS_2);
    component.doDispatch();
    ASSERT_EVENTS_RxFileSizeMismatch_SIZE(1);
    EXPECT_EQ(TxnStatus::TXN_STATUS_FILE_SIZE_ERROR, setup.txn->m_history->txn_stat);
    EXPECT_TRUE(setup.txn->m_flags.rx.send_eof_ack) << "The EOF must be acknowledged";
    EXPECT_TRUE(setup.txn->m_flags.rx.send_fin);

    // No ACK (FIN) arrives: one ACK (EOF), then the FIN is repeated up to the ACK limit
    const U32 maxCycles = this->component.getInactivityTimerParam(channelId) - 1;
    const U32 finCount = runCyclesCountingSentPdus(setup, Cfdp::PduTypeEnum::FINISHED, maxCycles, maxCycles);
    EXPECT_EQ(static_cast<U32>(this->component.getAckLimitParam(channelId)), finCount);
    EXPECT_EQ(1u, countSentPdus(Cfdp::PduTypeEnum::ACKNOWLEDGMENT));
    EXPECT_EQ(0u, countSentPdus(Cfdp::PduTypeEnum::NEGATIVE_ACK));
    EXPECT_FALSE(setup.txn->m_flags.com.inactivity_fired) << "Only the ACK timer may drive the retransmissions";
    ASSERT_EVENTS_RxAckLimitReached_SIZE(1);
    ASSERT_EVENTS_RxAckLimitReached(0, Cfdp::Class::CLASS_2, TEST_GROUND_EID, transactionSeq);
    EXPECT_EQ(TxnState::TXN_STATE_HOLD, setup.txn->m_state);
    cleanupTestFile(dstFile);
}

void CfdpManagerTester::testClass2RxMalformedEofKeepsFinCloseout() {
    // File data beyond the declared file size faults the reception; its FIN is sent
    const U8 channelId = 0;
    const U32 transactionSeq = 527;
    const U16 dataSize = 16;
    const char* dstFile = "test/ut/output/test_class2_rx_malformed_eof_received.bin";
    U8 data[dataSize] = {};
    memset(data, 0x3C, sizeof(data));
    TransactionSetup setup{};
    startClass2RxWithWholeFile(dstFile, transactionSeq, setup);
    sendFileDataPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq, dataSize, dataSize, data,
                    Cfdp::Class::CLASS_2);
    component.doDispatch();
    this->runOneCycle();
    ASSERT_EQ(RxSubState::RX_SUB_STATE_CLOSEOUT_SYNC, setup.txn->m_state_data.receive.sub_state);

    // An EOF with its last octets cut off arrives
    const FwSizeType descriptorSize = sizeof(FwPacketDescriptorType);
    const FwPacketDescriptorType descriptor = static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_FILE);
    const FwSizeType cutSize = 3;
    Cfdp::EofPdu eof;
    eof.initialize(Cfdp::PduDirection::DIRECTION_TOWARD_RECEIVER, Cfdp::Class::CLASS_2, TEST_GROUND_EID, transactionSeq,
                   component.getLocalEidParam(), Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, 0, dataSize);
    U8 bytes[MAX_PDU_BUFFER_SIZE] = {};
    Fw::ExternalSerializeBuffer whole(bytes, sizeof(bytes));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, whole.serializeFrom(descriptor));
    Fw::SerialBuffer body(bytes + descriptorSize, eof.getBufferSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, eof.serializeTo(body));
    ASSERT_GT(body.getSize(), cutSize);
    Fw::Buffer cutEof(bytes, descriptorSize + body.getSize() - cutSize);
    this->clearHistory();
    this->invoke_to_dataIn(channelId, cutEof);
    component.doDispatch();
    ASSERT_EVENTS_FailEofPduDeserialization_SIZE(1);
    EXPECT_FALSE(setup.txn->m_flags.rx.eof_recv);
    EXPECT_EQ(RxSubState::RX_SUB_STATE_CLOSEOUT_SYNC, setup.txn->m_state_data.receive.sub_state);

    // The ACK (FIN) still closes the reception
    this->sendAckPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
                     Cfdp::FileDirective::FILE_DIRECTIVE_FIN, 1, Cfdp::ConditionCode::CONDITION_CODE_FILE_SIZE_ERROR,
                     Cfdp::AckTxnStatus::ACK_TXN_STATUS_TERMINATED);
    this->component.doDispatch();
    EXPECT_EQ(TxnState::TXN_STATE_HOLD, setup.txn->m_state);
    ASSERT_EVENTS_RxFileTransferFailed_SIZE(1);
    cleanupTestFile(dstFile);
}

void CfdpManagerTester::testClass2RxFaultFinRepeatedAfterNaks() {
    // The file has a gap and no data follows: the ACK timer sends NAKs before the EOF arrives
    const U8 channelId = 0;
    const U32 transactionSeq = 528;
    const U32 nakCycles = 12;
    const char* dstFile = "test/ut/output/test_class2_rx_fin_after_naks_received.bin";
    TransactionSetup setup{};
    startClass2RxWithPartialFile(dstFile, transactionSeq, setup);
    for (U32 i = 0; i < nakCycles; ++i) {
        this->runOneCycle();
    }
    ASSERT_GT(setup.txn->m_state_data.receive.r2.acknak_count, 0u);
    ASSERT_GE(countSentPdus(Cfdp::PduTypeEnum::NEGATIVE_ACK), 1u);

    // The EOF declares a size other than the 64 octets of the Metadata PDU
    this->clearHistory();
    sendEofPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
               Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, 0, 80, Cfdp::Class::CLASS_2);
    component.doDispatch();
    ASSERT_EVENTS_RxFileSizeMismatch_SIZE(1);

    // No ACK (FIN) arrives: the FIN is repeated up to the ACK limit, whatever the NAK count was
    const U32 maxCycles = this->component.getInactivityTimerParam(channelId) - 1;
    const U32 finCount = runCyclesCountingSentPdus(setup, Cfdp::PduTypeEnum::FINISHED, maxCycles, maxCycles);
    EXPECT_EQ(static_cast<U32>(this->component.getAckLimitParam(channelId)), finCount);
    EXPECT_FALSE(setup.txn->m_flags.com.inactivity_fired) << "Only the ACK timer may drive the retransmissions";
    ASSERT_EVENTS_RxAckLimitReached_SIZE(1);
    EXPECT_EQ(TxnState::TXN_STATE_HOLD, setup.txn->m_state);
    cleanupTestFile(dstFile);
}

void CfdpManagerTester::testClass2RxSuspendedAcksEof() {
    const U8 channelId = 0;
    const U32 transactionSeq = 525;
    const char* dstFile = "test/ut/output/test_class2_rx_suspended_eof_received.bin";
    TransactionSetup setup{};
    startClass2RxWithWholeFile(dstFile, transactionSeq, setup);

    this->sendCmd_SuspendResumeTransaction(0, 0, channelId, transactionSeq, TEST_GROUND_EID,
                                           Cfdp::SuspendResume::SUSPEND);
    this->component.doDispatch();
    ASSERT_TRUE(setup.txn->m_flags.com.suspended);

    // The ACK (EOF) goes out on receipt: the tick of a suspended transaction does not run
    this->clearHistory();
    sendEofPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
               Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, 0, 16, Cfdp::Class::CLASS_2);
    component.doDispatch();
    ASSERT_EQ(1u, this->fromPortHistory_dataOut->size());
    verifyAckPdu(this->getSentPduBuffer(0), TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
                 Cfdp::FileDirective::FILE_DIRECTIVE_END_OF_FILE, 1, Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR,
                 Cfdp::AckTxnStatus::ACK_TXN_STATUS_ACTIVE);
    EXPECT_FALSE(setup.txn->m_flags.rx.send_eof_ack);

    // Nothing else is sent while suspended
    for (U32 i = 0; i < 5; ++i) {
        this->runOneCycle();
    }
    EXPECT_EQ(1u, this->fromPortHistory_dataOut->size());
    EXPECT_EQ(TxnState::TXN_STATE_R2, setup.txn->m_state);
    cleanupTestFile(dstFile);
}

void CfdpManagerTester::testClass2RxFrozenAcksEof() {
    const U8 channelId = 0;
    const U32 transactionSeq = 526;
    const char* dstFile = "test/ut/output/test_class2_rx_frozen_eof_received.bin";
    TransactionSetup setup{};
    startClass2RxWithWholeFile(dstFile, transactionSeq, setup);

    this->sendCmd_SetChannelFlow(0, 0, channelId, Cfdp::Flow::FROZEN);
    this->component.doDispatch();

    // The ACK (EOF) goes out on receipt: the ticks of a frozen channel do not run
    this->clearHistory();
    sendEofPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
               Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, 0, 16, Cfdp::Class::CLASS_2);
    component.doDispatch();
    ASSERT_EQ(1u, this->fromPortHistory_dataOut->size());
    verifyAckPdu(this->getSentPduBuffer(0), TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
                 Cfdp::FileDirective::FILE_DIRECTIVE_END_OF_FILE, 1, Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR,
                 Cfdp::AckTxnStatus::ACK_TXN_STATUS_ACTIVE);

    // A repeated EOF is acknowledged again; nothing else is sent while frozen
    sendEofPdu(channelId, TEST_GROUND_EID, component.getLocalEidParam(), transactionSeq,
               Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, 0, 16, Cfdp::Class::CLASS_2);
    component.doDispatch();
    for (U32 i = 0; i < 5; ++i) {
        this->runOneCycle();
    }
    EXPECT_EQ(2u, this->fromPortHistory_dataOut->size());
    EXPECT_EQ(2u, countSentPdus(Cfdp::PduTypeEnum::ACKNOWLEDGMENT));
    EXPECT_EQ(TxnState::TXN_STATE_R2, setup.txn->m_state);
    cleanupTestFile(dstFile);
}

void CfdpManagerTester::testClass2TxSuspendedAcksFin() {
    const U16 dataPerPdu = static_cast<U16>(this->component.getOutgoingFileChunkSizeParam());
    const char* srcFile = "test/ut/output/c2_suspended_fin.bin";
    const char* dstFile = "test/ut/output/c2_suspended_fin_dst.dat";
    const U8 channelId = TEST_CHANNEL_ID_1;

    FwSizeType fileSize;
    createAndVerifyTestFile(srcFile, dataPerPdu, fileSize);
    TransactionSetup setup;
    setupTxTransaction(srcFile, dstFile, channelId, TEST_GROUND_EID, Cfdp::Class::CLASS_2, TEST_PRIORITY,
                       TxnState::TXN_STATE_S2, setup);
    const TransactionSeq seqNum = setup.expectedSeqNum;

    // Metadata and File Data, then the EOF and its ACK
    this->runOneCycle();
    this->runOneCycle();
    this->sendAckPdu(channelId, component.getLocalEidParam(), TEST_GROUND_EID, seqNum,
                     Cfdp::FileDirective::FILE_DIRECTIVE_END_OF_FILE, 0, Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR,
                     Cfdp::AckTxnStatus::ACK_TXN_STATUS_ACTIVE);
    this->component.doDispatch();

    this->sendCmd_SuspendResumeTransaction(0, 0, channelId, seqNum, component.getLocalEidParam(),
                                           Cfdp::SuspendResume::SUSPEND);
    this->component.doDispatch();
    ASSERT_TRUE(setup.txn->m_flags.com.suspended);

    // The ACK (FIN) goes out on receipt: the tick of a suspended transaction does not run
    this->clearHistory();
    this->m_pduCopyCount = 0;
    this->sendFinPdu(channelId, component.getLocalEidParam(), TEST_GROUND_EID, seqNum,
                     Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR, Cfdp::FinDeliveryCode::FIN_DELIVERY_CODE_COMPLETE,
                     Cfdp::FinFileStatus::FIN_FILE_STATUS_RETAINED);
    this->component.doDispatch();
    ASSERT_EVENTS_TxFileTransferCompleted_SIZE(1);
    ASSERT_EQ(1u, this->fromPortHistory_dataOut->size());
    verifyAckPdu(this->getSentPduBuffer(0), component.getLocalEidParam(), TEST_GROUND_EID, seqNum,
                 Cfdp::FileDirective::FILE_DIRECTIVE_FIN, 1, Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR,
                 Cfdp::AckTxnStatus::ACK_TXN_STATUS_TERMINATED);
    EXPECT_FALSE(setup.txn->m_flags.tx.send_fin_ack);

    // The finished transaction is recycled although it is still suspended
    waitForTransactionRecycle(channelId, seqNum);
    EXPECT_EQ(nullptr, findTransaction(channelId, seqNum)) << "A finished transaction must be recycled";

    cleanupTestFile(srcFile);
}

// ----------------------------------------------------------------------
// Port-Based Transaction Tests
// ----------------------------------------------------------------------

void CfdpManagerTester::testClass2TxPortBased() {
    // Port-initiated transfers use Class 2 for reliability
    sendAndVerifyClass2Tx(TransactionInitType::INIT_BY_PORT, "test/ut/output/test_class2_tx_port.bin",
                          "test/ut/output/test_class2_tx_port_dst.dat", component.getOutgoingFileChunkSizeParam(),
                          false,  // No NAK simulation
                          true    // Expect exact counts (single transaction)
    );
}

void CfdpManagerTester::testClass2TxPortBasedNack() {
    // Port-initiated Class 2 transfer that exercises NAK-driven retransmission,
    // mirroring testClass2TxNack but initiated via the fileIn port.
    const U16 dataPerPdu = static_cast<U16>(this->component.getOutgoingFileChunkSizeParam());
    const FwSizeType expectedFileSize = 5 * dataPerPdu;

    sendAndVerifyClass2Tx(TransactionInitType::INIT_BY_PORT, "test/ut/output/test_c2_tx_port_nak.bin",
                          "test/ut/output/test_c2_tx_port_nak_dst.dat", expectedFileSize,
                          true  // Simulate NAK
    );
}

// ----------------------------------------------------------------------
// Multi-Transactions Tests
// ----------------------------------------------------------------------

void CfdpManagerTester::testMultipleTransactionsInSeries() {
    const U16 dataPerPdu = static_cast<U16>(this->component.getOutgoingFileChunkSizeParam());

    // Transaction 1: Class 1 TX (command-based)
    sendAndVerifyClass1Tx("test/ut/output/series_c1_tx.bin", "test/ut/output/series_c1_tx_dst.dat", dataPerPdu);

    // Transaction 2: Class 1 RX
    sendAndVerifyClass1Rx("test/ut/output/series_c1_rx_src.bin", "test/ut/output/series_c1_rx_dst.bin",
                          "/ground/series_c1_rx_src.bin", dataPerPdu);

    // Transaction 3: Class 2 TX (port-based)
    sendAndVerifyClass2Tx(TransactionInitType::INIT_BY_PORT, "test/ut/output/series_c2_tx.bin",
                          "test/ut/output/series_c2_tx_dst.dat", 5 * dataPerPdu,
                          false  // No NAK simulation
    );

    // Transaction 4: Class 2 RX
    sendAndVerifyClass2Rx("test/ut/output/series_c2_rx_src.bin", "test/ut/output/series_c2_rx_dst.bin",
                          "/ground/series_c2_rx_src.bin", 5 * dataPerPdu,
                          false  // No NAK simulation
    );
}

// ----------------------------------------------------------------------
// Miscellaneous Tests
// ----------------------------------------------------------------------

void CfdpManagerTester ::testPing() {
    const U32 key = 1234;
    this->invoke_to_pingIn(0, key);
    this->component.doDispatch();
    ASSERT_from_pingOut_SIZE(1);
    ASSERT_from_pingOut(0, key);
}

void CfdpManagerTester::queuedTxFinishedNoHang(bool viaAbandon) {
    // Regression test: finishing a downlink that is still queued must not stall run1Hz.
    //
    // Two Class 2 downlinks are commanded on one channel. After one run1Hz cycle the first is
    // active on TXA and the second is still waiting on PEND. Finishing the queued one, either by
    // an uplinked early FIN addressed to it or by ABANDON_TRANSACTION, used to leave it on PEND in
    // HOLD state. PEND is never ticked, so it was never recycled, and on the next cycle cycleTx
    // promoted it to TXA where cycleTxFirstActive looped forever because dispatchTx has no
    // handler for HOLD. The fix moves the finished transaction to TXW so the inactivity timer
    // recycles it like any other finished downlink.
    const U16 dataPerPdu = static_cast<U16>(this->component.getOutgoingFileChunkSizeParam());
    const FwSizeType expectedFileSize = 3 * dataPerPdu;
    const char* srcFile1 = "test/ut/output/c2_queued_1.bin";
    const char* srcFile2 = "test/ut/output/c2_queued_2.bin";
    const char* dstFile = "/dest/c2_queued.dat";
    const U8 channelId = TEST_CHANNEL_ID_1;
    const EntityId localEid = this->component.getLocalEidParam();

    FwSizeType fileSize;
    createAndVerifyTestFile(srcFile1, expectedFileSize, fileSize);
    createAndVerifyTestFile(srcFile2, expectedFileSize, fileSize);

    // Queue two downlinks. Both start in S2 on PEND.
    TransactionSetup first;
    setupTxTransaction(srcFile1, dstFile, channelId, TEST_GROUND_EID, Cfdp::Class::CLASS_2, TEST_PRIORITY,
                       TxnState::TXN_STATE_S2, first);
    this->clearHistory();
    TransactionSetup second;
    setupTxTransaction(srcFile2, dstFile, channelId, TEST_GROUND_EID, Cfdp::Class::CLASS_2, TEST_PRIORITY,
                       TxnState::TXN_STATE_S2, second);

    // One cycle: the first transaction is dequeued and starts sending (a short file leaves it
    // on TXW waiting to send EOF by the end of the cycle), the second stays queued on PEND.
    this->invoke_to_run1Hz(0, 0);
    this->component.doDispatch();
    ASSERT_NE(QueueId::PEND, first.txn->m_flags.com.q_index) << "First downlink should have been dequeued";
    ASSERT_EQ(QueueId::PEND, second.txn->m_flags.com.q_index) << "Second downlink should be queued";
    const U8 firstQueue = first.txn->m_flags.com.q_index;

    this->clearHistory();

    if (viaAbandon) {
        this->sendCmd_AbandonTransaction(0, 0, channelId, second.expectedSeqNum, localEid);
        this->component.doDispatch();
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_ABANDONTRANSACTION, 0, Fw::CmdResponse::OK);
        ASSERT_EVENTS_TransactionAbandoned_SIZE(1);
    } else {
        // Early FIN from the ground for the queued downlink. The source EID is the local (sender)
        // EID and the destination is the ground peer, which is how receivePdu matches it.
        this->sendFinPdu(
            channelId, localEid, TEST_GROUND_EID, second.expectedSeqNum, Cfdp::ConditionCode::CONDITION_CODE_NO_ERROR,
            Cfdp::FinDeliveryCode::FIN_DELIVERY_CODE_COMPLETE, Cfdp::FinFileStatus::FIN_FILE_STATUS_RETAINED);
        this->component.doDispatch();
        ASSERT_EVENTS_TxEarlyFinReceived_SIZE(1);
        ASSERT_EVENTS_TxEarlyFinReceived(0, Cfdp::Class::CLASS_2, localEid, second.expectedSeqNum);
    }

    // The finished transaction must be in HOLD and must have left PEND for TXW, where the
    // tick processor can see it. This assertion fails (rather than hangs) without the fix.
    ASSERT_EQ(second.txn, findTransaction(channelId, second.expectedSeqNum));
    ASSERT_EQ(TxnState::TXN_STATE_HOLD, second.txn->m_state) << "Finished downlink should be in HOLD";
    ASSERT_EQ(QueueId::TXW, second.txn->m_flags.com.q_index) << "Finished downlink must not remain on PEND";

    // The first transaction is untouched.
    ASSERT_EQ(firstQueue, first.txn->m_flags.com.q_index);
    ASSERT_EQ(TxnState::TXN_STATE_S2, first.txn->m_state);

    // This cycle used to never return.
    this->invoke_to_run1Hz(0, 0);
    this->component.doDispatch();

    // The inactivity timer recycles the finished transaction like any other completed downlink.
    // (With no peer answering, the first downlink times out and is recycled in the same window.)
    waitForTransactionRecycle(channelId, second.expectedSeqNum);

    cleanupTestFile(srcFile1);
    cleanupTestFile(srcFile2);
}

void CfdpManagerTester::testClass2TxQueuedEarlyFinNoHang() {
    this->queuedTxFinishedNoHang(false);
}

void CfdpManagerTester::testClass2TxQueuedAbandonNoHang() {
    this->queuedTxFinishedNoHang(true);
}

void CfdpManagerTester::expireWaitingClass2Tx(Transaction* txn) {
    // Put the sender where it waits for the peer after EOF has been sent and acknowledged: on the
    // TXW queue with nothing left to send. The peer then never sends its FIN, so the inactivity
    // timer runs out. sTick() is what the channel calls for every TXW transaction each cycle.
    Channel* chan = this->component.m_engine->m_channels[txn->m_chan_num];
    chan->dequeueTransaction(txn);
    chan->insertSortPrio(txn, QueueId::TXW);
    txn->m_flags.tx.send_eof = false;
    txn->m_flags.tx.send_fin_ack = false;
    txn->m_flags.com.inactivity_fired = false;
    txn->m_flags.com.canceled = false;
    txn->m_inactivity_timer.setTimer(1);

    I32 cont = 0;
    txn->sTick(&cont);
}

void CfdpManagerTester::testClass2TxInactivityReleasesCommandedSlot() {
    // A Class 2 downlink that times out waiting for the peer must be finished, not just recycled.
    // Before the fix the transaction object went back to the free pool but its commanded-transfer
    // slot was never released, so MaxCommandedPlaybackFilesPerChan timeouts left SendFile refusing
    // every later request on the channel.
    const U8 channelId = TEST_CHANNEL_ID_0;
    Channel* chan = this->component.m_engine->m_channels[channelId];
    ASSERT_NE(nullptr, chan);
    const U32 localEid = this->component.getLocalEidParam();

    // More timeouts than there are slots: every SendFile must still be accepted
    for (U32 i = 0; i < MaxCommandedPlaybackFilesPerChan + 2; i++) {
        this->clearHistory();
        TransactionSetup setup;
        setupTxTransaction("timeout.bin", "/ground/timeout.bin", channelId, TEST_GROUND_EID, Cfdp::Class::CLASS_2,
                           TEST_PRIORITY, TxnState::TXN_STATE_S2, setup);
        ASSERT_NE(nullptr, setup.txn) << "SendFile " << i << " should have started a transaction";
        ASSERT_EQ(1U, chan->getNumCmdTx());

        this->expireWaitingClass2Tx(setup.txn);

        // The slot is released and the object is recycled
        ASSERT_EQ(0U, chan->getNumCmdTx()) << "Timeout " << i << " should release the commanded-transfer slot";
        ASSERT_EQ(nullptr, findTransaction(channelId, setup.expectedSeqNum));

        // The timeout is reported as a failed transfer, once
        ASSERT_EVENTS_TxInactivityTimeout_SIZE(1);
        ASSERT_EVENTS_TxFileTransferFailed_SIZE(1);
        ASSERT_EVENTS_TxFileTransferFailed(0, Cfdp::Class::CLASS_2, setup.expectedSeqNum, localEid, "timeout.bin",
                                           TEST_GROUND_EID, "/ground/timeout.bin",
                                           static_cast<U8>(TxnStatus::TXN_STATUS_INACTIVITY_DETECTED));
        ASSERT_EVENTS_TxFileTransferCompleted_SIZE(0);
    }
}

void CfdpManagerTester::testClass2TxInactivityNotifiesPortRequester() {
    // A port-initiated downlink that times out must report the failure on fileDoneOut, or the
    // requesting component waits for a completion that never comes.
    const U8 channelId = TEST_CHANNEL_ID_0;
    this->clearHistory();

    TransactionSetup setup;
    setupTxPortTransaction("timeout_port.bin", "/ground/timeout_port.bin", channelId, TxnState::TXN_STATE_S2, setup);
    ASSERT_NE(nullptr, setup.txn);
    ASSERT_from_fileDoneOut_SIZE(0);

    this->expireWaitingClass2Tx(setup.txn);

    ASSERT_EQ(1U, this->fromPortHistory_fileDoneOut->size()) << "Timeout should be reported on fileDoneOut";
    ASSERT_EQ(Svc::SendFileStatus::STATUS_ERROR, this->fromPortHistory_fileDoneOut->at(0).resp.get_status());
    ASSERT_EVENTS_TxFileTransferFailed_SIZE(1);
    ASSERT_EQ(nullptr, findTransaction(channelId, setup.expectedSeqNum));
}

void CfdpManagerTester::testClass2TxInactivityReleasesPlaybackCount() {
    // A playback or poll counts its outstanding transactions and only completes when the count
    // reaches zero. A child transaction that times out must be removed from that count.
    const U8 channelId = TEST_CHANNEL_ID_0;
    this->clearHistory();

    TransactionSetup setup;
    setupTxTransaction("timeout_pb.bin", "/ground/timeout_pb.bin", channelId, TEST_GROUND_EID, Cfdp::Class::CLASS_2,
                       TEST_PRIORITY, TxnState::TXN_STATE_S2, setup);
    ASSERT_NE(nullptr, setup.txn);

    // Attach the transaction to a playback as its only outstanding child
    Playback playback;
    playback.num_ts = 1;
    setup.txn->m_pb = &playback;

    this->expireWaitingClass2Tx(setup.txn);

    ASSERT_EQ(0U, playback.num_ts);
    ASSERT_EQ(nullptr, findTransaction(channelId, setup.expectedSeqNum));
}

void CfdpManagerTester::testClass2TxHoldRecycleDoesNotFinishTwice() {
    // The same recycle path serves a transaction that was already finished and is sitting in
    // HOLD. Its completion work must not be repeated when the HOLD timer expires.
    const U8 channelId = TEST_CHANNEL_ID_0;
    Channel* chan = this->component.m_engine->m_channels[channelId];
    ASSERT_NE(nullptr, chan);
    this->clearHistory();

    TransactionSetup setup;
    setupTxTransaction("held.bin", "/ground/held.bin", channelId, TEST_GROUND_EID, Cfdp::Class::CLASS_2, TEST_PRIORITY,
                       TxnState::TXN_STATE_S2, setup);
    ASSERT_NE(nullptr, setup.txn);
    ASSERT_EQ(1U, chan->getNumCmdTx());

    this->component.m_engine->setTxnStatus(setup.txn, TxnStatus::TXN_STATUS_ACK_LIMIT_NO_EOF);
    this->component.m_engine->finishTransaction(setup.txn, true);
    ASSERT_EQ(TxnState::TXN_STATE_HOLD, setup.txn->m_state);
    ASSERT_EQ(0U, chan->getNumCmdTx());
    ASSERT_EVENTS_TxFileTransferFailed_SIZE(1);

    // Expire the HOLD timer: the transaction is recycled with no second failure event, and the
    // slot count is not decremented again (decrementing at zero would assert)
    setup.txn->m_flags.com.inactivity_fired = false;
    setup.txn->m_inactivity_timer.setTimer(1);
    I32 cont = 0;
    setup.txn->sTick(&cont);

    ASSERT_EQ(nullptr, findTransaction(channelId, setup.expectedSeqNum));
    ASSERT_EQ(0U, chan->getNumCmdTx());
    ASSERT_EVENTS_TxFileTransferFailed_SIZE(1);
    ASSERT_EVENTS_TxInactivityTimeout_SIZE(0);
}

void CfdpManagerTester::startActiveClass2Tx(const char* srcFile, TransactionSetup& setup) {
    // Start a Class 2 downlink and leave it mid-transfer on TXA in FILEDATA: allow exactly two
    // PDUs this cycle (Metadata and the first FileData) so the second FileData is throttled.
    const U16 dataPerPdu = static_cast<U16>(this->component.getOutgoingFileChunkSizeParam());
    const FwSizeType expectedFileSize = 3 * dataPerPdu;
    const char* dstFile = "/dest/c2_active.dat";
    const U8 channelId = TEST_CHANNEL_ID_0;

    FwSizeType fileSize;
    createAndVerifyTestFile(srcFile, expectedFileSize, fileSize);
    setupTxTransaction(srcFile, dstFile, channelId, TEST_GROUND_EID, Cfdp::Class::CLASS_2, TEST_PRIORITY,
                       TxnState::TXN_STATE_S2, setup);

    Channel* chan = this->component.m_engine->m_channels[channelId];
    chan->m_outgoingCounter = this->component.getMaxOutgoingPdusPerCycleParam(channelId) - 2;
    chan->cycleTx();

    ASSERT_EQ(TxnState::TXN_STATE_S2, setup.txn->m_state);
    ASSERT_EQ(QueueId::TXA, setup.txn->m_flags.com.q_index) << "Downlink should be active";
    ASSERT_EQ(TxSubState::TX_SUB_STATE_FILEDATA, setup.txn->m_state_data.send.sub_state);
    ASSERT_EQ(static_cast<FileSize>(dataPerPdu), setup.txn->m_foffs) << "Exactly one FileData PDU should be sent";
}

void CfdpManagerTester::testClass2TxMalformedEarlyFinNoSpin() {
    // Regression test: a FIN that fails deserialization while a Class 2 downlink is still
    // transmitting must not move the transaction to CLOSEOUT_SYNC. That sub-state has no S2
    // transmit handler, so a transaction left on TXA in it made cycleTxFirstActive spin forever.
    const char* srcFile = "test/ut/output/c2_malformed_fin.bin";
    TransactionSetup setup;
    startActiveClass2Tx(srcFile, setup);
    this->clearHistory();

    // Packet descriptor, a file-directive PDU header toward the sender declaring a one-octet data
    // field, then only the FIN directive code: the FIN body is missing so deserialization fails.
    U8 pdu[] = {0x00, 0x03, 0x28, 0x00, 0x01, 0x00, 0x2A, 0x01, 0x64, 0x05};
    pdu[6] = static_cast<U8>(component.getLocalEidParam());
    pdu[7] = static_cast<U8>(setup.expectedSeqNum);
    pdu[8] = static_cast<U8>(TEST_GROUND_EID);
    Fw::Buffer finBuffer(pdu, sizeof(pdu));
    this->invoke_to_dataIn(TEST_CHANNEL_ID_0, finBuffer);
    this->component.doDispatch();

    ASSERT_EVENTS_FailFinPduDeserialization_SIZE(1);
    ASSERT_EVENTS_TxEarlyFinReceived_SIZE(0);
    EXPECT_EQ(TxSubState::TX_SUB_STATE_FILEDATA, setup.txn->m_state_data.send.sub_state)
        << "A malformed FIN must not change the sub-state";
    EXPECT_NE(TxnStatus::TXN_STATUS_EARLY_FIN, setup.txn->m_history->txn_stat);

    // This cycle used to never return. The downlink carries on sending file data.
    this->invoke_to_run1Hz(0, 0);
    this->component.doDispatch();

    EXPECT_EQ(TxnState::TXN_STATE_S2, setup.txn->m_state) << "Downlink should continue";
    EXPECT_EQ(setup.txn->m_fsize, setup.txn->m_foffs) << "Remaining file data should be sent";

    cleanupTestFile(srcFile);
}

void CfdpManagerTester::testClass2TxThrottledNakMetadataYields() {
    // Regression test: a NAK requesting Metadata retransmission whose resend is throttled must
    // yield the cycle and retry, not spin in cycleTxFirstActive.
    const char* srcFile = "test/ut/output/c2_nak_md_throttle.bin";
    TransactionSetup setup;
    startActiveClass2Tx(srcFile, setup);

    Channel* chan = this->component.m_engine->m_channels[TEST_CHANNEL_ID_0];
    const U32 maxPdus = this->component.getMaxOutgoingPdusPerCycleParam(TEST_CHANNEL_ID_0);
    setup.txn->m_flags.tx.md_need_send = true;

    // Throttled cycle: used to never return. The transaction must not be failed by the
    // no-progress guard either; it is waiting for a buffer, not stuck.
    chan->m_outgoingCounter = maxPdus;
    chan->cycleTx();
    EXPECT_TRUE(setup.txn->m_flags.tx.md_need_send) << "Metadata resend should still be pending";
    EXPECT_EQ(TxnState::TXN_STATE_S2, setup.txn->m_state);
    EXPECT_EQ(QueueId::TXA, setup.txn->m_flags.com.q_index);

    // Unthrottled cycle: the Metadata PDU goes out.
    this->clearHistory();
    chan->m_outgoingCounter = maxPdus - 1;
    chan->cycleTx();
    EXPECT_FALSE(setup.txn->m_flags.tx.md_need_send) << "Metadata should be resent";
    EXPECT_EQ(1U, this->fromPortHistory_dataOut->size());
    EXPECT_EQ(TxnState::TXN_STATE_S2, setup.txn->m_state);

    cleanupTestFile(srcFile);
}

void CfdpManagerTester::testClass2TxThrottledNakChunkRetries() {
    // Regression test: a throttled FileData resend in response to a NAK is transient. It must be
    // retried next cycle instead of failing the transaction with NAK_RESPONSE_ERROR.
    const char* srcFile = "test/ut/output/c2_nak_chunk_throttle.bin";
    TransactionSetup setup;
    startActiveClass2Tx(srcFile, setup);

    Channel* chan = this->component.m_engine->m_channels[TEST_CHANNEL_ID_0];
    const U32 maxPdus = this->component.getMaxOutgoingPdusPerCycleParam(TEST_CHANNEL_ID_0);
    const FileSize gapSize = 16;
    setup.txn->m_chunks->chunks.add(0, gapSize);

    // Throttled cycle: the gap stays pending and the transaction stays live.
    chan->m_outgoingCounter = maxPdus;
    chan->cycleTx();
    EXPECT_EQ(TxnState::TXN_STATE_S2, setup.txn->m_state) << "Throttled NAK response must not fail the downlink";
    EXPECT_NE(TxnStatus::TXN_STATUS_NAK_RESPONSE_ERROR, setup.txn->m_history->txn_stat);
    ASSERT_NE(nullptr, setup.txn->m_chunks->chunks.getFirstChunk()) << "Gap should still be pending";

    // Unthrottled cycle: the gap is resent.
    this->clearHistory();
    chan->m_outgoingCounter = maxPdus - 1;
    chan->cycleTx();
    EXPECT_EQ(nullptr, setup.txn->m_chunks->chunks.getFirstChunk()) << "Gap should be resent";
    EXPECT_EQ(1U, this->fromPortHistory_dataOut->size());
    EXPECT_EQ(TxnState::TXN_STATE_S2, setup.txn->m_state);

    cleanupTestFile(srcFile);
}

void CfdpManagerTester::testClass2TxThrottledInitialMetadataYields() {
    // Regression test: a new downlink whose first Metadata PDU is throttled must yield the cycle
    // and stay in METADATA, not spin in cycleTxFirstActive.
    const U16 dataPerPdu = static_cast<U16>(this->component.getOutgoingFileChunkSizeParam());
    const char* srcFile = "test/ut/output/c2_md_throttle.bin";
    const U8 channelId = TEST_CHANNEL_ID_0;

    FwSizeType fileSize;
    createAndVerifyTestFile(srcFile, dataPerPdu, fileSize);
    TransactionSetup setup;
    setupTxTransaction(srcFile, "/dest/c2_md_throttle.dat", channelId, TEST_GROUND_EID, Cfdp::Class::CLASS_2,
                       TEST_PRIORITY, TxnState::TXN_STATE_S2, setup);

    Channel* chan = this->component.m_engine->m_channels[channelId];
    const U32 maxPdus = this->component.getMaxOutgoingPdusPerCycleParam(channelId);

    // Throttled cycle: used to never return.
    chan->m_outgoingCounter = maxPdus;
    chan->cycleTx();
    EXPECT_EQ(TxnState::TXN_STATE_S2, setup.txn->m_state);
    EXPECT_EQ(QueueId::TXA, setup.txn->m_flags.com.q_index);
    EXPECT_EQ(TxSubState::TX_SUB_STATE_METADATA, setup.txn->m_state_data.send.sub_state);

    // Unthrottled cycle: Metadata goes out and the transfer proceeds.
    chan->m_outgoingCounter = maxPdus - 1;
    chan->cycleTx();
    EXPECT_EQ(TxSubState::TX_SUB_STATE_FILEDATA, setup.txn->m_state_data.send.sub_state);

    cleanupTestFile(srcFile);
}

void CfdpManagerTester::testPlaybackThrottledMetadataYields() {
    // Regression test: with one outgoing PDU per cycle, a playback's first file sends its EOF
    // from the tick handler, which uses up the cycle's budget before cycleTx starts the second
    // file. That file's first Metadata send is throttled and must yield the cycle; it used to
    // spin cycleTxFirstActive forever.
    const char* srcDir = "test/ut/output/pb_throttle_src";
    const char* dstDir = "test/ut/output/pb_throttle_dst";
    const U8 channelId = TEST_CHANNEL_ID_0;
    const U32 numFiles = 2;

    Os::FileSystem::Status dirStatus = Os::FileSystem::createDirectory(srcDir);
    ASSERT_TRUE(dirStatus == Os::FileSystem::OP_OK || dirStatus == Os::FileSystem::ALREADY_EXISTS);
    Fw::String files[numFiles] = {Fw::String(srcDir), Fw::String(srcDir)};
    files[0] += "/a.bin";
    files[1] += "/b.bin";
    for (U32 i = 0; i < numFiles; ++i) {
        FwSizeType fileSize;
        createAndVerifyTestFile(files[i].toChar(), 50, fileSize);
    }

    // One outgoing PDU per cycle on this channel.
    Fw::ParamValid valid;
    ChannelArrayParams config = this->component.paramGet_ChannelConfig(valid);
    config[channelId].set_max_outgoing_pdus_per_cycle(1);
    this->paramSet_ChannelConfig(config, Fw::ParamValid::VALID);
    this->paramSend_ChannelConfig(0, 0);
    ASSERT_EQ(1U, this->component.getMaxOutgoingPdusPerCycleParam(channelId));

    this->clearHistory();
    this->sendCmd_PlaybackDirectory(0, 0, channelId, TEST_GROUND_EID, Cfdp::Class::CLASS_1, Cfdp::Keep::KEEP,
                                    TEST_PRIORITY, Fw::CmdStringArg(srcDir), Fw::CmdStringArg(dstDir));
    this->component.doDispatch();
    ASSERT_CMD_RESPONSE(0, CfdpManagerComponentBase::OPCODE_PLAYBACKDIRECTORY, 0, Fw::CmdResponse::OK);

    // Each Class 1 file takes three PDUs (Metadata, FileData, EOF) at one per cycle. Before the
    // fix, the cycle that started the second file never returned.
    for (U32 i = 0; i < 4 * numFiles + 4; ++i) {
        this->invoke_to_run1Hz(0, 0);
        this->component.doDispatch();
    }

    // Both files complete; the no-progress guard must not have failed the throttled one.
    ASSERT_EVENTS_TxFileTransferCompleted_SIZE(numFiles);
    ASSERT_EVENTS_TxFileTransferFailed_SIZE(0);

    for (U32 i = 0; i < numFiles; ++i) {
        cleanupTestFile(files[i].toChar());
    }
    Os::FileSystem::removeDirectory(srcDir);
}

void CfdpManagerTester::testTxCycleNoProgressFailsTransaction() {
    // Defense in depth: a transaction on TXA whose dispatch makes no progress (here, an S2
    // transaction forced into CLOSEOUT_SYNC, which has no transmit handler) must be failed
    // rather than dispatched forever.
    const char* srcFile = "test/ut/output/c2_no_progress.bin";
    TransactionSetup setup;
    startActiveClass2Tx(srcFile, setup);

    Channel* chan = this->component.m_engine->m_channels[TEST_CHANNEL_ID_0];
    setup.txn->m_state_data.send.sub_state = TxSubState::TX_SUB_STATE_CLOSEOUT_SYNC;
    chan->resetOutgoingCounter();
    chan->cycleTx();

    EXPECT_EQ(TxnState::TXN_STATE_HOLD, setup.txn->m_state) << "Stuck transaction should be finished";
    EXPECT_EQ(QueueId::TXW, setup.txn->m_flags.com.q_index) << "Finished transaction should leave TXA";
    EXPECT_EQ(TxnStatus::TXN_STATUS_PROTOCOL_ERROR, setup.txn->m_history->txn_stat);

    // The inactivity timer recycles it like any other finished downlink.
    waitForTransactionRecycle(TEST_CHANNEL_ID_0, setup.expectedSeqNum);

    cleanupTestFile(srcFile);
}

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc
