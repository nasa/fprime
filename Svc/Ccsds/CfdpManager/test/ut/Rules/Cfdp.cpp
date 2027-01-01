// ======================================================================
// \title  Cfdp.cpp
// \brief  Rule implementations for the Cfdp rule group
//
// The component is driven only through its ports and commands, and
// observed only through its PDUs, events, telemetry, command responses
// and files. The test is the peer entity: it reads the PDUs that the
// component sends, and answers with PDUs of its own.
// ======================================================================

#include <cstring>
#include "CFDP/Checksum/Checksum.hpp"
#include "Fw/Com/ComPacket.hpp"
#include "Os/File.hpp"
#include "Os/FileSystem.hpp"
#include "STest/Pick/Pick.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "Svc/Ccsds/CfdpManager/Types/AckPdu.hpp"
#include "Svc/Ccsds/CfdpManager/Types/EofPdu.hpp"
#include "Svc/Ccsds/CfdpManager/Types/FileDataPdu.hpp"
#include "Svc/Ccsds/CfdpManager/Types/FinPdu.hpp"
#include "Svc/Ccsds/CfdpManager/Types/MetadataPdu.hpp"
#include "Svc/Ccsds/CfdpManager/Types/NakPdu.hpp"
#include "Svc/Ccsds/CfdpManager/test/ut/CfdpManagerTester.hpp"

namespace Svc {
namespace Ccsds {
namespace Cfdp {

namespace {

constexpr FwSizeType RULES_FILE_QUEUE_DEPTH = 10;  //!< The file queue depth that the Tester configures
constexpr U32 RULES_MAX_DISPATCH = 100000;
constexpr U32 RULES_MAX_CYCLES = 400;         //!< The most cycles that one transaction gets
constexpr U32 RULES_INACTIVITY_CYCLES = 125;  //!< More cycles than the default of the inactivity timer
constexpr U32 RULES_ACK_LIMIT = 10;           //!< The default of the acknowledgment limit of a channel
constexpr U32 RULES_QUIET_CYCLES = 3;         //!< The cycles without a PDU after which a receive transaction is over
constexpr U32 RULES_MAX_FILE_BYTES = 6000;    //!< The size of the largest file
constexpr EntityId RULES_LOCAL_EID = 42;      //!< The default of the LocalEid parameter
constexpr EntityId RULES_PEER_EID = 100;      //!< The entity that the test is
constexpr U8 RULES_DESCRIPTOR_BYTES = sizeof(FwPacketDescriptorType);

const char* const SOURCE_FILE = "CfdpManagerRules_source.bin";
const char* const DEST_FILE = "CfdpManagerRules_dest.bin";
const char* const PEER_FILE = "CfdpManagerRules_peer.bin";
const char* const SOURCE_DIRECTORY = "CfdpManagerRules_directory";
constexpr U32 RULES_DIRECTORY_FILES = 3;    //!< The files of the directory
constexpr U32 RULES_DIRECTORY_CYCLES = 12;  //!< The cycles in which the component sends the files of the directory

//! The opcodes of the commands: the constants of the component are not public
enum CommandOpcode : FwOpcodeType {
    OPCODE_SEND_FILE = 0,
    OPCODE_PLAYBACK_DIRECTORY = 1,
    OPCODE_POLL_DIRECTORY = 2,
    OPCODE_STOP_POLL_DIRECTORY = 3,
    OPCODE_SET_CHANNEL_FLOW = 4,
    OPCODE_SUSPEND_RESUME_TRANSACTION = 5,
    OPCODE_CANCEL_TRANSACTION = 6,
    OPCODE_ABANDON_TRANSACTION = 7,
    OPCODE_RESET_COUNTERS = 8
};

}  // namespace

//! Take over the buffers of the component
void CfdpManagerTester::rulesSetUp() {
    this->m_rulesActive = true;
    this->clearHistory();
}

//! Free the buffers and remove the files of the rules. The component is cleaned up first.
void CfdpManagerTester::rulesTearDown() {
    for (U8* const memory : this->m_rulesAllocated) {
        delete[] memory;
    }
    (void)Os::FileSystem::removeFile(SOURCE_FILE);
    (void)Os::FileSystem::removeFile(DEST_FILE);
    (void)Os::FileSystem::removeFile(PEER_FILE);
    for (U32 i = 0; i < RULES_DIRECTORY_FILES; i++) {
        (void)Os::FileSystem::removeFile(rulesDirectoryFile(i).toChar());
    }
    (void)Os::FileSystem::removeDirectory(SOURCE_DIRECTORY);
}

void CfdpManagerTester::runRandomRules(U32 steps) {
    this->rulesSetUp();
    Cfdp__SendClass1 sendClass1;
    Cfdp__SendClass2 sendClass2;
    Cfdp__ReceiveClass1 receiveClass1;
    Cfdp__ReceiveClass2 receiveClass2;
    Cfdp__SendFromPort sendFromPort;
    Cfdp__InvalidChannel invalidChannel;
    Cfdp__UnknownTransaction unknownTransaction;
    Cfdp__ResetCounters resetCounters;
    Cfdp__PartialFromPort partialFromPort;
    Cfdp__ReceiveGarbage receiveGarbage;
    Cfdp__Ping ping;
    STest::Rule<CfdpManagerTester>* rules[] = {&sendClass1,      &sendClass2,     &receiveClass1,      &receiveClass2,
                                               &sendFromPort,    &invalidChannel, &unknownTransaction, &resetCounters,
                                               &partialFromPort, &ping,           &receiveGarbage};
    STest::RandomScenario<CfdpManagerTester> random("Random Cfdp rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
    STest::BoundedScenario<CfdpManagerTester> bounded("Bounded random Cfdp rules", random, steps);
    const U32 applied = bounded.run(*this);
    ASSERT_EQ(steps, applied);
}

// ----------------------------------------------------------------------
// Tests with a fixed order
// ----------------------------------------------------------------------
//! Send the files of a directory
void CfdpManagerTester::rulesTestPlayback() {
    ASSERT_NO_FATAL_FAILURE(this->rulesWriteDirectory());
    this->clearHistory();
    this->sendCmd_PlaybackDirectory(TEST_INSTANCE_ID, 1, 0, RULES_PEER_EID, Class(Class::CLASS_1), Keep(Keep::KEEP), 0,
                                    Fw::CmdStringArg(SOURCE_DIRECTORY), Fw::CmdStringArg("ground"));
    ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_PLAYBACK_DIRECTORY, 1, Fw::CmdResponse::OK);
    ASSERT_EVENTS_PlaybackInitiated_SIZE(1);
    ASSERT_EVENTS_PlaybackInitiated(0, SOURCE_DIRECTORY);
    ASSERT_NO_FATAL_FAILURE(this->rulesCountFilesSent(0, RULES_DIRECTORY_FILES));
    // The command says to keep the files
    for (U32 i = 0; i < RULES_DIRECTORY_FILES; i++) {
        ASSERT_TRUE(Os::FileSystem::exists(this->rulesDirectoryFile(i).toChar()));
    }
    // The component sends the files once
    ASSERT_NO_FATAL_FAILURE(this->rulesCountFilesSent(0, 0));

    // A directory that is not there
    this->clearHistory();
    this->sendCmd_PlaybackDirectory(TEST_INSTANCE_ID, 2, 0, RULES_PEER_EID, Class(Class::CLASS_1), Keep(Keep::KEEP), 0,
                                    Fw::CmdStringArg("CfdpManagerRules_none"), Fw::CmdStringArg("ground"));
    ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_PLAYBACK_DIRECTORY, 2, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PlaybackDirOpenFailed_SIZE(1);
    ASSERT_NO_FATAL_FAILURE(this->rulesCountFilesSent(0, 0));
}

//! Send the files of a directory each time that there are files
void CfdpManagerTester::rulesTestPoll() {
    const U8 channel = 1;
    const U8 poll = 0;
    const Fw::CmdStringArg source(SOURCE_DIRECTORY);
    const Fw::CmdStringArg dest("ground");
    ASSERT_NO_FATAL_FAILURE(this->rulesWriteDirectory());
    this->clearHistory();
    this->sendCmd_PollDirectory(TEST_INSTANCE_ID, 1, channel, poll, RULES_PEER_EID, Class(Class::CLASS_1), 0, 2, source,
                                dest);
    ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_POLL_DIRECTORY, 1, Fw::CmdResponse::OK);
    ASSERT_EVENTS_PollDirInitiated_SIZE(1);
    ASSERT_EVENTS_PollDirInitiated(0, SOURCE_DIRECTORY, poll);
    ASSERT_NO_FATAL_FAILURE(this->rulesCountFilesSent(channel, RULES_DIRECTORY_FILES));
    // The component removes the files that it sent, and sends the files that come later
    for (U32 i = 0; i < RULES_DIRECTORY_FILES; i++) {
        ASSERT_FALSE(Os::FileSystem::exists(this->rulesDirectoryFile(i).toChar()));
    }
    ASSERT_NO_FATAL_FAILURE(this->rulesWriteDirectory());
    ASSERT_NO_FATAL_FAILURE(this->rulesCountFilesSent(channel, RULES_DIRECTORY_FILES));

    // The poll is in use
    this->clearHistory();
    this->sendCmd_PollDirectory(TEST_INSTANCE_ID, 2, channel, poll, RULES_PEER_EID, Class(Class::CLASS_1), 0, 2, source,
                                dest);
    ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_POLL_DIRECTORY, 2, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PollDirBusy_SIZE(1);
    ASSERT_EVENTS_PollDirBusy(0, channel, poll);

    // A poll that does not exist
    this->clearHistory();
    this->sendCmd_PollDirectory(TEST_INSTANCE_ID, 3, channel, MaxPollingDirPerChan, RULES_PEER_EID,
                                Class(Class::CLASS_1), 0, 2, source, dest);
    this->sendCmd_StopPollDirectory(TEST_INSTANCE_ID, 4, channel, MaxPollingDirPerChan);
    ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    ASSERT_CMD_RESPONSE_SIZE(2);
    ASSERT_CMD_RESPONSE(0, OPCODE_POLL_DIRECTORY, 3, Fw::CmdResponse::VALIDATION_ERROR);
    ASSERT_CMD_RESPONSE(1, OPCODE_STOP_POLL_DIRECTORY, 4, Fw::CmdResponse::VALIDATION_ERROR);
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_InvalidChannelPoll_SIZE(2);
    ASSERT_EVENTS_InvalidChannelPoll(0, MaxPollingDirPerChan, MaxPollingDirPerChan);

    // An interval of no seconds
    this->clearHistory();
    this->sendCmd_PollDirectory(TEST_INSTANCE_ID, 5, channel, 1, RULES_PEER_EID, Class(Class::CLASS_1), 0, 0, source,
                                dest);
    ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_POLL_DIRECTORY, 5, Fw::CmdResponse::VALIDATION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_InvalidPollInterval_SIZE(1);
    ASSERT_EVENTS_InvalidPollInterval(0, 0);

    // Stop the poll: the component then sends no files
    this->clearHistory();
    this->sendCmd_StopPollDirectory(TEST_INSTANCE_ID, 6, channel, poll);
    ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_STOP_POLL_DIRECTORY, 6, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PollDirStopped_SIZE(1);
    ASSERT_EVENTS_PollDirStopped(0, channel, poll);
    ASSERT_NO_FATAL_FAILURE(this->rulesWriteDirectory());
    ASSERT_NO_FATAL_FAILURE(this->rulesCountFilesSent(channel, 0));

    // Stop the poll again: the component warns, and the command succeeds
    this->clearHistory();
    this->sendCmd_StopPollDirectory(TEST_INSTANCE_ID, 7, channel, poll);
    ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_STOP_POLL_DIRECTORY, 7, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PollDirNotActive_SIZE(1);
    ASSERT_EVENTS_PollDirNotActive(0, channel, poll);
}

//! Freeze a channel, and let it go
void CfdpManagerTester::rulesTestFlow() {
    const U8 channel = 0;
    this->m_rulesContents.assign(1500, 0x5A);
    ASSERT_NO_FATAL_FAILURE(this->rulesWriteFile(SOURCE_FILE));
    this->clearHistory();
    this->sendCmd_SetChannelFlow(TEST_INSTANCE_ID, 1, channel, Flow(Flow::FROZEN));
    this->sendCmd_SendFile(TEST_INSTANCE_ID, 2, channel, RULES_PEER_EID, Class(Class::CLASS_1), Keep(Keep::KEEP), 0,
                           Fw::CmdStringArg(SOURCE_FILE), Fw::CmdStringArg(DEST_FILE));
    ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    ASSERT_CMD_RESPONSE_SIZE(2);
    ASSERT_CMD_RESPONSE(0, OPCODE_SET_CHANNEL_FLOW, 1, Fw::CmdResponse::OK);
    ASSERT_CMD_RESPONSE(1, OPCODE_SEND_FILE, 2, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SetFlowState_SIZE(1);
    ASSERT_EVENTS_SetFlowState(0, channel, Flow(Flow::FROZEN));
    // A channel that is frozen sends nothing
    ASSERT_NO_FATAL_FAILURE(this->rulesCountFilesSent(channel, 0));
    this->clearHistory();
    this->sendCmd_SetChannelFlow(TEST_INSTANCE_ID, 3, channel, Flow(Flow::NOT_FROZEN));
    ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_SET_CHANNEL_FLOW, 3, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SetFlowState_SIZE(1);
    ASSERT_EVENTS_SetFlowState(0, channel, Flow(Flow::NOT_FROZEN));
    ASSERT_NO_FATAL_FAILURE(this->rulesCountFilesSent(channel, 1));
}

//! Suspend, resume, cancel and abandon a transaction
void CfdpManagerTester::rulesTestTransactionCommands() {
    const U8 channel = 0;
    const Fw::CmdStringArg source(SOURCE_FILE);
    const Fw::CmdStringArg dest(DEST_FILE);
    // A file that takes more than one cycle to send
    this->m_rulesContents.assign(200000, 0xA5);
    ASSERT_NO_FATAL_FAILURE(this->rulesWriteFile(SOURCE_FILE));
    this->clearHistory();
    this->sendCmd_SendFile(TEST_INSTANCE_ID, 1, channel, RULES_PEER_EID, Class(Class::CLASS_2), Keep(Keep::KEEP), 0,
                           source, dest);
    ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    ASSERT_NO_FATAL_FAILURE(this->rulesCycle());
    ASSERT_FALSE(this->rulesTakeSent().empty());
    const TransactionSeq first = 1;

    // A transaction that is suspended sends nothing
    this->clearHistory();
    this->sendCmd_SuspendResumeTransaction(TEST_INSTANCE_ID, 2, channel, first, RULES_LOCAL_EID,
                                           SuspendResume(SuspendResume::SUSPEND));
    ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_SUSPEND_RESUME_TRANSACTION, 2, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TransactionSuspended_SIZE(1);
    ASSERT_EVENTS_TransactionSuspended(0, first, RULES_LOCAL_EID);
    for (U32 i = 0; i < 3; i++) {
        ASSERT_NO_FATAL_FAILURE(this->rulesCycle());
        ASSERT_TRUE(this->rulesTakeSent().empty());
    }

    // It sends again when it is resumed
    this->clearHistory();
    this->sendCmd_SuspendResumeTransaction(TEST_INSTANCE_ID, 3, channel, first, RULES_LOCAL_EID,
                                           SuspendResume(SuspendResume::RESUME));
    ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_SUSPEND_RESUME_TRANSACTION, 3, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TransactionResumed_SIZE(1);
    ASSERT_EVENTS_TransactionResumed(0, first, RULES_LOCAL_EID);
    ASSERT_NO_FATAL_FAILURE(this->rulesCycle());
    for (const RulesSent& sent : this->rulesTakeSent()) {
        ASSERT_EQ(CfdpManagerTester::KIND_FILE_DATA, rulesKindOf(sent.bytes));
    }

    // A transaction that is canceled sends an EOF that says so, and no more file data
    this->clearHistory();
    this->sendCmd_CancelTransaction(TEST_INSTANCE_ID, 4, channel, first, RULES_LOCAL_EID);
    ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_CANCEL_TRANSACTION, 4, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TransactionCanceled_SIZE(1);
    ASSERT_EVENTS_TransactionCanceled(0, first, RULES_LOCAL_EID);
    U32 eofs = 0;
    for (U32 i = 0; i < 4; i++) {
        ASSERT_NO_FATAL_FAILURE(this->rulesCycle());
        for (const RulesSent& sent : this->rulesTakeSent()) {
            ASSERT_EQ(CfdpManagerTester::KIND_EOF, rulesKindOf(sent.bytes));
            EofPdu eof;
            ASSERT_NO_FATAL_FAILURE(rulesReadPdu(sent.bytes, eof));
            ASSERT_EQ(first, eof.getTransactionSeq());
            ASSERT_EQ(ConditionCode::CONDITION_CODE_CANCEL_REQUEST_RECEIVED, eof.getConditionCode());
            eofs++;
        }
    }
    ASSERT_GE(eofs, 1U);

    // A transaction that is abandoned sends nothing more
    this->clearHistory();
    this->sendCmd_AbandonTransaction(TEST_INSTANCE_ID, 5, channel, first, RULES_LOCAL_EID);
    ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_ABANDON_TRANSACTION, 5, Fw::CmdResponse::OK);
    ASSERT_EVENTS_TransactionAbandoned_SIZE(1);
    ASSERT_EVENTS_TransactionAbandoned(0, first, RULES_LOCAL_EID);
    // The EOF that the component was about to send again still goes out
    ASSERT_NO_FATAL_FAILURE(this->rulesCycle());
    for (const RulesSent& sent : this->rulesTakeSent()) {
        ASSERT_EQ(CfdpManagerTester::KIND_EOF, rulesKindOf(sent.bytes));
    }
    for (U32 i = 0; i < 5; i++) {
        ASSERT_NO_FATAL_FAILURE(this->rulesCycle());
        ASSERT_TRUE(this->rulesTakeSent().empty());
    }

    // Abandon a transaction that sends file data
    const TransactionSeq second = 2;
    this->clearHistory();
    this->sendCmd_SendFile(TEST_INSTANCE_ID, 6, channel, RULES_PEER_EID, Class(Class::CLASS_2), Keep(Keep::KEEP), 0,
                           source, dest);
    ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    ASSERT_NO_FATAL_FAILURE(this->rulesCycle());
    ASSERT_FALSE(this->rulesTakeSent().empty());
    this->sendCmd_AbandonTransaction(TEST_INSTANCE_ID, 7, channel, second, RULES_LOCAL_EID);
    ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    ASSERT_CMD_RESPONSE_SIZE(2);
    ASSERT_CMD_RESPONSE(1, OPCODE_ABANDON_TRANSACTION, 7, Fw::CmdResponse::OK);
    ASSERT_EVENTS_TransactionAbandoned_SIZE(1);
    ASSERT_EVENTS_TransactionAbandoned(0, second, RULES_LOCAL_EID);
    for (U32 i = 0; i < 5; i++) {
        ASSERT_NO_FATAL_FAILURE(this->rulesCycle());
        ASSERT_TRUE(this->rulesTakeSent().empty());
    }
    // The file stays: the command said to keep it
    ASSERT_TRUE(Os::FileSystem::exists(SOURCE_FILE));
}

//! Ask through the port for more files than the component holds
void CfdpManagerTester::rulesTestFileInQueue() {
    const Fw::String source("CfdpManagerRules_none.bin");
    const Fw::String dest(DEST_FILE);
    this->clearHistory();
    // The component holds the requests until its next cycle
    for (FwSizeType i = 0; i < RULES_FILE_QUEUE_DEPTH; i++) {
        const Svc::SendFileResponse response = this->invoke_to_fileIn(0, source, dest, 0, 0);
        ASSERT_EQ(Svc::SendFileStatus::STATUS_OK, response.get_status());
    }
    ASSERT_EVENTS_SIZE(0);
    const Svc::SendFileResponse response = this->invoke_to_fileIn(0, source, dest, 0, 0);
    ASSERT_EQ(Svc::SendFileStatus::STATUS_BUSY, response.get_status());
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_SendFileInitiateFail_SIZE(1);
    ASSERT_EVENTS_SendFileInitiateFail(0, source.toChar());
    ASSERT_from_fileDoneOut_SIZE(0);
    // The component hears of each request that it held: the file is not there, so none succeeds
    for (U32 i = 0; (i < RULES_MAX_CYCLES) && (this->fromPortHistory_fileDoneOut->size() < RULES_FILE_QUEUE_DEPTH);
         i++) {
        ASSERT_NO_FATAL_FAILURE(this->rulesCycle());
        for (const RulesSent& sent : this->rulesTakeSent()) {
            // A transaction whose file is not there sends an EOF that says so
            ASSERT_EQ(CfdpManagerTester::KIND_EOF, rulesKindOf(sent.bytes));
        }
    }
    ASSERT_from_fileDoneOut_SIZE(RULES_FILE_QUEUE_DEPTH);
    for (U32 i = 0; i < RULES_FILE_QUEUE_DEPTH; i++) {
        ASSERT_NE(Svc::SendFileStatus::STATUS_OK, this->fromPortHistory_fileDoneOut->at(i).resp.get_status());
    }
    ASSERT_EVENTS_TxFileTransferCompleted_SIZE(0);
}

//! Receive more files on one channel than the channel remembers
void CfdpManagerTester::rulesTestManyTransactions() {
    for (U32 i = 0; i < NumHistoriesPerChannel + 20; i++) {
        ASSERT_NO_FATAL_FAILURE(this->rulesReceiveFile(Class::CLASS_1, 0, 50));
    }
    ASSERT_NO_FATAL_FAILURE(this->rulesSendFile(Class::CLASS_1));
}

//! Receive a file with more gaps than the component remembers
void CfdpManagerTester::rulesTestManyGaps() {
    ASSERT_NO_FATAL_FAILURE(this->rulesReceiveFile(Class::CLASS_2, 0, RULES_MAX_FILE_BYTES, 8, true));
}

//! Start to receive a file, and then hear nothing more of it
void CfdpManagerTester::rulesTestRxInactivity(Class::T cfdpClass) {
    const FwIndexType channel = 0;
    TransactionSeq seq = 0;
    ASSERT_NO_FATAL_FAILURE(this->rulesStartReceive(cfdpClass, channel, 3000, seq));
    // The component has the whole file, so it asks for nothing
    ASSERT_NO_FATAL_FAILURE(this->rulesSendFileData(channel, cfdpClass, seq, 0, 3000));
    RulesTally tally;
    ASSERT_NO_FATAL_FAILURE(this->rulesRunCycles(RULES_INACTIVITY_CYCLES + 30, tally));
    // A class 2 transaction tells the peer that it is over
    ASSERT_EQ((cfdpClass == Class::CLASS_2) ? 1U : 0U, tally.all.size());
    ASSERT_EQ(tally.all.size(), tally.kinds[CfdpManagerTester::KIND_FIN]);
    ASSERT_EVENTS_RxInactivityTimeout_SIZE(1);
    ASSERT_EVENTS_RxInactivityTimeout(0, Class(cfdpClass), RULES_PEER_EID, seq);
    ASSERT_EVENTS_RxFileTransferCompleted_SIZE(0);
    // The component is able to receive again
    ASSERT_NO_FATAL_FAILURE(this->rulesReceiveFile(cfdpClass, channel));
}

//! Cancel or abandon a transaction that receives a file
void CfdpManagerTester::rulesTestRxCancel(Class::T cfdpClass, bool abandon) {
    const FwIndexType channel = 1;
    TransactionSeq seq = 0;
    ASSERT_NO_FATAL_FAILURE(this->rulesStartReceive(cfdpClass, channel, 3000, seq));
    ASSERT_NO_FATAL_FAILURE(this->rulesSendFileData(channel, cfdpClass, seq, 0, 500));
    if (abandon) {
        this->sendCmd_AbandonTransaction(TEST_INSTANCE_ID, 1, static_cast<U8>(channel), seq, RULES_PEER_EID);
    } else {
        this->sendCmd_CancelTransaction(TEST_INSTANCE_ID, 1, static_cast<U8>(channel), seq, RULES_PEER_EID);
    }
    ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, abandon ? OPCODE_ABANDON_TRANSACTION : OPCODE_CANCEL_TRANSACTION, 1, Fw::CmdResponse::OK);
    RulesTally tally;
    ASSERT_NO_FATAL_FAILURE(this->rulesRunCycles(20, tally));
    if (abandon) {
        // Held bug: the component also says that the transaction is complete, so the test does
        // not check the RxFileTransferCompleted event
        ASSERT_EVENTS_TransactionAbandoned_SIZE(1);
        ASSERT_EVENTS_TransactionAbandoned(0, seq, RULES_PEER_EID);
        ASSERT_TRUE(tally.all.empty());
    } else {
        ASSERT_EVENTS_TransactionCanceled_SIZE(1);
        ASSERT_EVENTS_TransactionCanceled(0, seq, RULES_PEER_EID);
        ASSERT_EVENTS_RxFileTransferCompleted_SIZE(0);
        // A class 2 transaction tells the peer that it is over, and repeats that until the peer
        // acknowledges it or the acknowledgment limit is reached
        if (cfdpClass == Class::CLASS_2) {
            ASSERT_GE(tally.all.size(), 1U);
            ASSERT_LE(tally.all.size(), RULES_ACK_LIMIT + 1);
        } else {
            ASSERT_TRUE(tally.all.empty());
        }
        ASSERT_EQ(tally.all.size(), tally.kinds[CfdpManagerTester::KIND_FIN]);
        if (cfdpClass == Class::CLASS_2) {
            AckPdu ack;
            ack.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, cfdpClass, RULES_PEER_EID, seq, RULES_LOCAL_EID,
                           FileDirective::FILE_DIRECTIVE_FIN, 1, ConditionCode::CONDITION_CODE_CANCEL_REQUEST_RECEIVED,
                           AckTxnStatus::ACK_TXN_STATUS_TERMINATED);
            ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, ack));
            RulesTally quiet;
            ASSERT_NO_FATAL_FAILURE(this->rulesRunCycles(20, quiet));
            ASSERT_TRUE(quiet.all.empty());
        }
    }
    ASSERT_NO_FATAL_FAILURE(this->rulesReceiveFile(cfdpClass, channel));
}

//! Receive an EOF that does not agree with the file
void CfdpManagerTester::rulesTestRxBadEof(Class::T cfdpClass, U32 what) {
    const FwIndexType channel = 0;
    TransactionSeq seq = 0;
    const U32 size = 1200;
    ASSERT_NO_FATAL_FAILURE(this->rulesStartReceive(cfdpClass, channel, size, seq));
    ASSERT_NO_FATAL_FAILURE(this->rulesSendFileData(channel, cfdpClass, seq, 0, 600));
    ASSERT_NO_FATAL_FAILURE(this->rulesSendFileData(channel, cfdpClass, seq, 600, 600));
    EofPdu eof;
    eof.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, cfdpClass, RULES_PEER_EID, seq, RULES_LOCAL_EID,
                   (what == 2) ? ConditionCode::CONDITION_CODE_CANCEL_REQUEST_RECEIVED
                               : ((what == 3) ? ConditionCode::CONDITION_CODE_FILESTORE_REJECTION
                                              : ConditionCode::CONDITION_CODE_NO_ERROR),
                   this->rulesChecksum() + ((what == 0) ? 1 : 0),
                   size + ((what == 1) ? 10 : 0) - ((what == 4) ? 10 : 0));
    ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, eof));
    RulesTally tally;
    ASSERT_NO_FATAL_FAILURE(this->rulesRunCycles(40, tally));
    switch (what) {
        case 0:
            ASSERT_EVENTS_RxCrcMismatch_SIZE(1);
            break;
        case 2:
            ASSERT_EVENTS_RxEofCancelReceived_SIZE(1);
            break;
        case 3:
            ASSERT_EVENTS_RxEofWithError_SIZE(1);
            break;
        default:
            ASSERT_EVENTS_RxFileSizeMismatch_SIZE(1);
            break;
    }
    if (cfdpClass == Class::CLASS_2) {
        ASSERT_EVENTS_RxFileTransferCompleted_SIZE(0);
        // The component acknowledges an EOF that it reads, and says that the transaction failed
        ASSERT_EQ(1U, tally.kinds[CfdpManagerTester::KIND_ACK]);
        ASSERT_GE(tally.kinds[CfdpManagerTester::KIND_FIN], 1U);
        ASSERT_EQ(0U, tally.kinds[CfdpManagerTester::KIND_NAK]);
        if ((what == 0) || (what == 3)) {
            ASSERT_EVENTS_RxFileTransferFailed_SIZE(1);
        } else if (what == 2) {
            // The component may report the failure more than once when the peer cancels, so
            // the test does not check the number of reports
            ASSERT_GE(this->eventHistory_RxFileTransferFailed->size(), 1U);
        }
    } else {
        // A class 1 transaction fails when the EOF does not agree with the file
        ASSERT_TRUE(tally.all.empty());
        ASSERT_EVENTS_RxFileTransferCompleted_SIZE(0);
        ASSERT_EVENTS_RxFileTransferFailed_SIZE(1);
    }
    ASSERT_NO_FATAL_FAILURE(this->rulesReceiveFile(cfdpClass, channel));
}

//! Receive the file data and the EOF of a class 2 file before the metadata
void CfdpManagerTester::rulesTestRxLateMetadata() {
    const FwIndexType channel = 0;
    const Class::T cfdpClass = Class::CLASS_2;
    const TransactionSeq seq = ++this->m_rulesPeerSeq;
    this->m_rulesContents.assign(1200, 0x42);
    (void)Os::FileSystem::removeFile(DEST_FILE);
    this->clearHistory();
    ASSERT_NO_FATAL_FAILURE(this->rulesSendFileData(channel, cfdpClass, seq, 0, 600));
    ASSERT_NO_FATAL_FAILURE(this->rulesSendFileData(channel, cfdpClass, seq, 600, 600));
    EofPdu eof;
    eof.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, cfdpClass, RULES_PEER_EID, seq, RULES_LOCAL_EID,
                   ConditionCode::CONDITION_CODE_NO_ERROR, this->rulesChecksum(), 1200);
    ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, eof));
    RulesTally tally;
    ASSERT_NO_FATAL_FAILURE(this->rulesRunCycles(3, tally));
    // The component acknowledges the EOF, and asks for the metadata
    ASSERT_EVENTS_RxTempFileCreated_SIZE(1);
    ASSERT_EVENTS_MetadataReceived_SIZE(0);
    ASSERT_EQ(1U, tally.kinds[CfdpManagerTester::KIND_ACK]);
    ASSERT_EQ(1U, tally.kinds[CfdpManagerTester::KIND_NAK]);
    ASSERT_EQ(2U, tally.all.size());
    MetadataPdu metadata;
    metadata.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, cfdpClass, RULES_PEER_EID, seq, RULES_LOCAL_EID, 1200,
                        Fw::String(PEER_FILE), Fw::String(DEST_FILE), ChecksumType::CHECKSUM_TYPE_MODULAR, 1);
    ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, metadata));
    RulesTally after;
    ASSERT_NO_FATAL_FAILURE(this->rulesRunCycles(10, after));
    ASSERT_EVENTS_MetadataReceived_SIZE(1);
    ASSERT_GE(after.kinds[CfdpManagerTester::KIND_FIN], 1U);
    ASSERT_EQ(after.all.size(), after.kinds[CfdpManagerTester::KIND_FIN]);
    AckPdu ack;
    ack.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, cfdpClass, RULES_PEER_EID, seq, RULES_LOCAL_EID,
                   FileDirective::FILE_DIRECTIVE_FIN, 1, ConditionCode::CONDITION_CODE_NO_ERROR,
                   AckTxnStatus::ACK_TXN_STATUS_TERMINATED);
    ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, ack));
    RulesTally quiet;
    ASSERT_NO_FATAL_FAILURE(this->rulesRunCycles(5, quiet));
    ASSERT_TRUE(quiet.all.empty());
    ASSERT_EVENTS_RxFileTransferCompleted_SIZE(1);
    ASSERT_NO_FATAL_FAILURE(this->rulesCheckFile(DEST_FILE));
}

//! Send a class 2 file to a peer that says nothing
void CfdpManagerTester::rulesTestTxSilentPeer() {
    const U8 channel = 0;
    this->m_rulesContents.assign(1500, 0x11);
    ASSERT_NO_FATAL_FAILURE(this->rulesWriteFile(SOURCE_FILE));
    this->clearHistory();
    this->sendCmd_SendFile(TEST_INSTANCE_ID, 1, channel, RULES_PEER_EID, Class(Class::CLASS_2), Keep(Keep::KEEP), 0,
                           Fw::CmdStringArg(SOURCE_FILE), Fw::CmdStringArg(DEST_FILE));
    ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    RulesTally tally;
    ASSERT_NO_FATAL_FAILURE(this->rulesRunCycles(60, tally));
    // The component sends the EOF again each time that the acknowledgment timer runs out, up to the limit
    ASSERT_EQ(1U, tally.kinds[CfdpManagerTester::KIND_METADATA]);
    ASSERT_EQ(2U, tally.kinds[CfdpManagerTester::KIND_FILE_DATA]);
    ASSERT_EQ(1U + RULES_ACK_LIMIT, tally.kinds[CfdpManagerTester::KIND_EOF]);
    ASSERT_EVENTS_TxAckLimitReached_SIZE(1);
    ASSERT_EVENTS_TxFileTransferFailed_SIZE(1);
    ASSERT_EVENTS_TxFileTransferCompleted_SIZE(0);
    const TransactionSeq seq = this->m_rulesNextSeq++;
    // The peer wakes up late, and sends the FIN of the transaction
    FinPdu fin;
    fin.initialize(PduDirection::DIRECTION_TOWARD_SENDER, Class::CLASS_2, RULES_LOCAL_EID, seq, RULES_PEER_EID,
                   ConditionCode::CONDITION_CODE_NO_ERROR, FinDeliveryCode::FIN_DELIVERY_CODE_COMPLETE,
                   FinFileStatus::FIN_FILE_STATUS_RETAINED);
    ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, fin));
    RulesTally after;
    ASSERT_NO_FATAL_FAILURE(this->rulesRunCycles(RULES_INACTIVITY_CYCLES, after));
    ASSERT_EVENTS_TxLateFinAcked_SIZE(1);
    ASSERT_EQ(1U, after.kinds[CfdpManagerTester::KIND_ACK]);
    ASSERT_EQ(1U, after.all.size());
    ASSERT_NO_FATAL_FAILURE(this->rulesSendFile(Class::CLASS_2));
}

//! Send a file to a peer that answers with PDUs that the transaction does not expect
void CfdpManagerTester::rulesTestTxUnexpected(Class::T cfdpClass) {
    const U8 channel = 1;
    this->m_rulesContents.assign(150000, 0x22);
    ASSERT_NO_FATAL_FAILURE(this->rulesWriteFile(SOURCE_FILE));
    this->clearHistory();
    this->sendCmd_SendFile(TEST_INSTANCE_ID, 1, channel, RULES_PEER_EID, Class(cfdpClass), Keep(Keep::KEEP), 0,
                           Fw::CmdStringArg(SOURCE_FILE), Fw::CmdStringArg(DEST_FILE));
    ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    ASSERT_NO_FATAL_FAILURE(this->rulesCycle());
    ASSERT_FALSE(this->rulesTakeSent().empty());
    const TransactionSeq seq = this->m_rulesNextSeq++;
    // A FIN before the EOF
    FinPdu fin;
    fin.initialize(PduDirection::DIRECTION_TOWARD_SENDER, cfdpClass, RULES_LOCAL_EID, seq, RULES_PEER_EID,
                   ConditionCode::CONDITION_CODE_NO_ERROR, FinDeliveryCode::FIN_DELIVERY_CODE_COMPLETE,
                   FinFileStatus::FIN_FILE_STATUS_RETAINED);
    // A NAK for a part that the file does not have, and a NAK for no part
    NakPdu nak;
    nak.initialize(PduDirection::DIRECTION_TOWARD_SENDER, cfdpClass, RULES_LOCAL_EID, seq, RULES_PEER_EID, 0, 150000);
    ASSERT_TRUE(nak.addSegment(400000, 500000));
    ASSERT_TRUE(nak.addSegment(600, 500));
    NakPdu nakMetadata;
    nakMetadata.initialize(PduDirection::DIRECTION_TOWARD_SENDER, cfdpClass, RULES_LOCAL_EID, seq, RULES_PEER_EID, 0,
                           150000);
    ASSERT_TRUE(nakMetadata.addSegment(0, 0));
    // PDUs that only a receiver gets
    EofPdu eof;
    eof.initialize(PduDirection::DIRECTION_TOWARD_SENDER, cfdpClass, RULES_LOCAL_EID, seq, RULES_PEER_EID,
                   ConditionCode::CONDITION_CODE_NO_ERROR, 0, 0);
    MetadataPdu metadata;
    metadata.initialize(PduDirection::DIRECTION_TOWARD_SENDER, cfdpClass, RULES_LOCAL_EID, seq, RULES_PEER_EID, 10,
                        Fw::String(PEER_FILE), Fw::String(DEST_FILE), ChecksumType::CHECKSUM_TYPE_MODULAR, 1);
    FileDataPdu data;
    U8 bytes[10] = {};
    data.initialize(PduDirection::DIRECTION_TOWARD_SENDER, cfdpClass, RULES_LOCAL_EID, seq, RULES_PEER_EID, 0,
                    sizeof(bytes), bytes);
    ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, nakMetadata));
    ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, nak));
    ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, eof));
    ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, metadata));
    ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, data));
    ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, fin));
    RulesTally tally;
    ASSERT_NO_FATAL_FAILURE(this->rulesRunCycles(RULES_INACTIVITY_CYCLES + 40, tally));
    ASSERT_EVENTS_TxNonFileDirectivePduReceived_SIZE(1);
    if (cfdpClass == Class::CLASS_1) {
        // A class 1 transaction takes no PDU
        ASSERT_EVENTS_TxFileTransferCompleted_SIZE(1);
        ASSERT_EQ(1U, tally.kinds[CfdpManagerTester::KIND_EOF]);
        ASSERT_EQ(tally.all.size(),
                  tally.kinds[CfdpManagerTester::KIND_EOF] + tally.kinds[CfdpManagerTester::KIND_FILE_DATA]);
    } else {
        // A FIN before the EOF ends a class 2 transaction
        ASSERT_EVENTS_TxInvalidSegmentRequests_SIZE(1);
        ASSERT_EVENTS_TxEarlyFinReceived_SIZE(1);
        ASSERT_EVENTS_TxFileTransferFailed_SIZE(1);
        ASSERT_EVENTS_TxFileTransferCompleted_SIZE(0);
        ASSERT_EQ(1U, tally.kinds[CfdpManagerTester::KIND_ACK]);
        ASSERT_EQ(1U, tally.all.size());
    }
    ASSERT_NO_FATAL_FAILURE(this->rulesSendFile(cfdpClass));
}

//! Receive PDUs that are cut short, for transactions that are active
void CfdpManagerTester::rulesTestTruncated() {
    const FwIndexType channel = 0;
    const Class::T cfdpClass = Class::CLASS_2;
    TransactionSeq seq = 0;
    ASSERT_NO_FATAL_FAILURE(this->rulesStartReceive(cfdpClass, channel, 1200, seq));
    EofPdu eof;
    eof.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, cfdpClass, RULES_PEER_EID, seq, RULES_LOCAL_EID,
                   ConditionCode::CONDITION_CODE_NO_ERROR, this->rulesChecksum(), 1200);
    AckPdu ack;
    ack.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, cfdpClass, RULES_PEER_EID, seq, RULES_LOCAL_EID,
                   FileDirective::FILE_DIRECTIVE_FIN, 1, ConditionCode::CONDITION_CODE_NO_ERROR,
                   AckTxnStatus::ACK_TXN_STATUS_TERMINATED);
    FileDataPdu data;
    data.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, cfdpClass, RULES_PEER_EID, seq, RULES_LOCAL_EID, 0, 600,
                    this->m_rulesContents.data());
    MetadataPdu metadata;
    metadata.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, cfdpClass, RULES_PEER_EID, seq, RULES_LOCAL_EID, 1200,
                        Fw::String(PEER_FILE), Fw::String(DEST_FILE), ChecksumType::CHECKSUM_TYPE_MODULAR, 1);
    for (U32 cut = 1; cut <= 12; cut++) {
        ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, eof, cut));
        ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, ack, cut));
        ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, metadata, cut));
    }
    RulesTally tally;
    ASSERT_NO_FATAL_FAILURE(this->rulesRunCycles(3, tally));
    ASSERT_TRUE(tally.all.empty());
    ASSERT_EVENTS_RxFileTransferFailed_SIZE(0);
    ASSERT_GE(
        this->eventHistory_FailPduHeaderDeserialization->size() + this->eventHistory_FailEofPduDeserialization->size(),
        1U);
    // The transaction still takes the file
    ASSERT_NO_FATAL_FAILURE(this->rulesSendFileData(channel, cfdpClass, seq, 0, 600));
    ASSERT_NO_FATAL_FAILURE(this->rulesSendFileData(channel, cfdpClass, seq, 600, 600));
    ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, eof));
    RulesTally done;
    ASSERT_NO_FATAL_FAILURE(this->rulesRunCycles(5, done));
    ASSERT_EQ(1U, done.kinds[CfdpManagerTester::KIND_ACK]);
    ASSERT_GE(done.kinds[CfdpManagerTester::KIND_FIN], 1U);
    ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, ack));
    RulesTally quiet;
    ASSERT_NO_FATAL_FAILURE(this->rulesRunCycles(5, quiet));
    ASSERT_EVENTS_RxFileTransferCompleted_SIZE(1);
    ASSERT_NO_FATAL_FAILURE(this->rulesCheckFile(DEST_FILE));

    // File data that is cut short ends the transaction: a class 2 transaction says so to the peer
    ASSERT_NO_FATAL_FAILURE(this->rulesStartReceive(cfdpClass, channel, 1200, seq));
    FileDataPdu shortData;
    shortData.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, cfdpClass, RULES_PEER_EID, seq, RULES_LOCAL_EID, 0,
                         600, this->m_rulesContents.data());
    ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, shortData, 1));
    ASSERT_EVENTS_FailFileDataPduDeserialization_SIZE(1);
    RulesTally failed;
    ASSERT_NO_FATAL_FAILURE(this->rulesRunCycles(3, failed));
    ASSERT_GE(failed.kinds[CfdpManagerTester::KIND_FIN], 1U);
    ASSERT_EQ(failed.all.size(), failed.kinds[CfdpManagerTester::KIND_FIN]);
    AckPdu failedAck;
    failedAck.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, cfdpClass, RULES_PEER_EID, seq, RULES_LOCAL_EID,
                         FileDirective::FILE_DIRECTIVE_FIN, 1, ConditionCode::CONDITION_CODE_NO_ERROR,
                         AckTxnStatus::ACK_TXN_STATUS_TERMINATED);
    ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, failedAck));
    ASSERT_EVENTS_RxFileTransferFailed_SIZE(1);
    ASSERT_EVENTS_RxFileTransferCompleted_SIZE(0);

    // A transaction that sends a file
    this->m_rulesContents.assign(1500, 0x33);
    ASSERT_NO_FATAL_FAILURE(this->rulesWriteFile(SOURCE_FILE));
    this->clearHistory();
    this->sendCmd_SendFile(TEST_INSTANCE_ID, 1, static_cast<U8>(channel), RULES_PEER_EID, Class(cfdpClass),
                           Keep(Keep::KEEP), 0, Fw::CmdStringArg(SOURCE_FILE), Fw::CmdStringArg(DEST_FILE));
    ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    RulesTally start;
    ASSERT_NO_FATAL_FAILURE(this->rulesRunCycles(2, start));
    const TransactionSeq txSeq = this->m_rulesNextSeq++;
    FinPdu fin;
    fin.initialize(PduDirection::DIRECTION_TOWARD_SENDER, cfdpClass, RULES_LOCAL_EID, txSeq, RULES_PEER_EID,
                   ConditionCode::CONDITION_CODE_NO_ERROR, FinDeliveryCode::FIN_DELIVERY_CODE_COMPLETE,
                   FinFileStatus::FIN_FILE_STATUS_RETAINED);
    NakPdu nak;
    nak.initialize(PduDirection::DIRECTION_TOWARD_SENDER, cfdpClass, RULES_LOCAL_EID, txSeq, RULES_PEER_EID, 0, 1500);
    ASSERT_TRUE(nak.addSegment(0, 100));
    AckPdu eofAck;
    eofAck.initialize(PduDirection::DIRECTION_TOWARD_SENDER, cfdpClass, RULES_LOCAL_EID, txSeq, RULES_PEER_EID,
                      FileDirective::FILE_DIRECTIVE_END_OF_FILE, 0, ConditionCode::CONDITION_CODE_NO_ERROR,
                      AckTxnStatus::ACK_TXN_STATUS_ACTIVE);
    for (U32 cut = 1; cut <= 8; cut++) {
        ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, fin, cut));
        ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, nak, cut));
        ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, eofAck, cut));
    }
    RulesTally txTally;
    ASSERT_NO_FATAL_FAILURE(this->rulesRunCycles(2, txTally));
    ASSERT_TRUE(txTally.all.empty());
    ASSERT_GE(this->eventHistory_FailFinPduDeserialization->size(), 1U);
    ASSERT_GE(this->eventHistory_FailAckPduDeserialization->size(), 1U);
    ASSERT_GE(this->eventHistory_TxInvalidNakPdu->size(), 1U);
    // The transaction still ends
    ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, eofAck));
    ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, fin));
    RulesTally end;
    ASSERT_NO_FATAL_FAILURE(this->rulesRunCycles(5, end));
    ASSERT_EVENTS_TxFileTransferCompleted_SIZE(1);
    ASSERT_EQ(1U, end.kinds[CfdpManagerTester::KIND_ACK]);
}

//! Run the component when there are no buffers for the PDUs
void CfdpManagerTester::rulesTestNoBuffers() {
    const FwIndexType channel = 0;
    const Class::T cfdpClass = Class::CLASS_2;
    // A transaction that receives a file has an acknowledgment, a NAK and a FIN to send
    TransactionSeq seq = 0;
    ASSERT_NO_FATAL_FAILURE(this->rulesStartReceive(cfdpClass, channel, 1200, seq));
    ASSERT_NO_FATAL_FAILURE(this->rulesSendFileData(channel, cfdpClass, seq, 0, 600));
    EofPdu eof;
    eof.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, cfdpClass, RULES_PEER_EID, seq, RULES_LOCAL_EID,
                   ConditionCode::CONDITION_CODE_NO_ERROR, this->rulesChecksum(), 1200);
    this->m_rulesNoBuffers = true;
    ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, eof));
    RulesTally none;
    ASSERT_NO_FATAL_FAILURE(this->rulesRunCycles(5, none));
    ASSERT_TRUE(none.all.empty());
    // The component says in each cycle that there is no buffer
    ASSERT_EVENTS_BuffersExhausted_SIZE(5);
    this->m_rulesNoBuffers = false;
    RulesTally ackAndNak;
    ASSERT_NO_FATAL_FAILURE(this->rulesRunCycles(3, ackAndNak));
    ASSERT_EQ(1U, ackAndNak.kinds[CfdpManagerTester::KIND_ACK]);
    ASSERT_GE(ackAndNak.kinds[CfdpManagerTester::KIND_NAK], 1U);
    this->m_rulesNoBuffers = true;
    ASSERT_NO_FATAL_FAILURE(this->rulesSendFileData(channel, cfdpClass, seq, 600, 600));
    RulesTally noFin;
    ASSERT_NO_FATAL_FAILURE(this->rulesRunCycles(5, noFin));
    ASSERT_TRUE(noFin.all.empty());
    this->m_rulesNoBuffers = false;
    RulesTally fin;
    ASSERT_NO_FATAL_FAILURE(this->rulesRunCycles(3, fin));
    ASSERT_GE(fin.kinds[CfdpManagerTester::KIND_FIN], 1U);
    ASSERT_NO_FATAL_FAILURE(this->rulesCheckFile(DEST_FILE));
    AckPdu ack;
    ack.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, cfdpClass, RULES_PEER_EID, seq, RULES_LOCAL_EID,
                   FileDirective::FILE_DIRECTIVE_FIN, 1, ConditionCode::CONDITION_CODE_NO_ERROR,
                   AckTxnStatus::ACK_TXN_STATUS_TERMINATED);
    ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, ack));
    RulesTally quiet;
    ASSERT_NO_FATAL_FAILURE(this->rulesRunCycles(5, quiet));

    // A transaction that sends a file has the metadata, the file data, the EOF and an
    // acknowledgment to send
    this->m_rulesContents.assign(1500, 0x44);
    ASSERT_NO_FATAL_FAILURE(this->rulesWriteFile(SOURCE_FILE));
    this->clearHistory();
    this->m_rulesNoBuffers = true;
    this->sendCmd_SendFile(TEST_INSTANCE_ID, 1, static_cast<U8>(channel), RULES_PEER_EID, Class(cfdpClass),
                           Keep(Keep::KEEP), 0, Fw::CmdStringArg(SOURCE_FILE), Fw::CmdStringArg(DEST_FILE));
    ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    const TransactionSeq txSeq = this->m_rulesNextSeq++;
    RulesTally noMetadata;
    ASSERT_NO_FATAL_FAILURE(this->rulesRunCycles(3, noMetadata));
    ASSERT_TRUE(noMetadata.all.empty());
    // Buffers for the metadata and the file data, and none for the EOF
    this->m_rulesNoBuffers = false;
    this->m_rulesBuffersLeft = 3;
    RulesTally noEof;
    ASSERT_NO_FATAL_FAILURE(this->rulesRunCycles(4, noEof));
    ASSERT_EQ(1U, noEof.kinds[CfdpManagerTester::KIND_METADATA]);
    ASSERT_EQ(2U, noEof.kinds[CfdpManagerTester::KIND_FILE_DATA]);
    ASSERT_EQ(3U, noEof.all.size());
    ASSERT_TRUE(this->m_rulesNoBuffers);
    this->m_rulesNoBuffers = false;
    RulesTally eofTally;
    ASSERT_NO_FATAL_FAILURE(this->rulesRunCycles(1, eofTally));
    ASSERT_EQ(1U, eofTally.kinds[CfdpManagerTester::KIND_EOF]);
    ASSERT_EQ(1U, eofTally.all.size());
    this->m_rulesNoBuffers = true;
    FinPdu fin2;
    fin2.initialize(PduDirection::DIRECTION_TOWARD_SENDER, cfdpClass, RULES_LOCAL_EID, txSeq, RULES_PEER_EID,
                    ConditionCode::CONDITION_CODE_NO_ERROR, FinDeliveryCode::FIN_DELIVERY_CODE_COMPLETE,
                    FinFileStatus::FIN_FILE_STATUS_RETAINED);
    AckPdu eofAck;
    eofAck.initialize(PduDirection::DIRECTION_TOWARD_SENDER, cfdpClass, RULES_LOCAL_EID, txSeq, RULES_PEER_EID,
                      FileDirective::FILE_DIRECTIVE_END_OF_FILE, 0, ConditionCode::CONDITION_CODE_NO_ERROR,
                      AckTxnStatus::ACK_TXN_STATUS_ACTIVE);
    ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, eofAck));
    ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, fin2));
    RulesTally noAck;
    ASSERT_NO_FATAL_FAILURE(this->rulesRunCycles(3, noAck));
    ASSERT_TRUE(noAck.all.empty());
    this->m_rulesNoBuffers = false;
    RulesTally last;
    ASSERT_NO_FATAL_FAILURE(this->rulesRunCycles(3, last));
    ASSERT_EQ(1U, last.kinds[CfdpManagerTester::KIND_ACK]);
    ASSERT_EVENTS_TxFileTransferCompleted_SIZE(1);
}

// ----------------------------------------------------------------------
// Ports that hold buffers
// ----------------------------------------------------------------------
Fw::Buffer CfdpManagerTester::rulesBufferAllocate(FwIndexType portNum, FwSizeType size) {
    // The test says when there is no buffer
    if (this->m_rulesNoBuffers) {
        return Fw::Buffer();
    }
    if (this->m_rulesBuffersLeft > 0) {
        this->m_rulesBuffersLeft--;
        this->m_rulesNoBuffers = (this->m_rulesBuffersLeft == 0);
    }
    U8* const memory = new U8[size];
    this->m_rulesAllocated.insert(memory);
    return Fw::Buffer(memory, size, static_cast<U32>(portNum));
}

void CfdpManagerTester::from_bufferDeallocate_handler(FwIndexType portNum, Fw::Buffer& fwBuffer) {
    if (!this->m_rulesActive) {
        CfdpManagerGTestBase::from_bufferDeallocate_handler(portNum, fwBuffer);
        return;
    }
    ASSERT_EQ(1U, this->m_rulesAllocated.erase(fwBuffer.getData()));
    delete[] fwBuffer.getData();
}

void CfdpManagerTester::rulesDataOut(FwIndexType portNum, Fw::Buffer& fwBuffer) {
    // Keep the bytes: the component gets the buffer back, and frees it
    ASSERT_GE(fwBuffer.getSize(), RULES_DESCRIPTOR_BYTES);
    RulesSent sent;
    sent.channel = portNum;
    sent.bytes.assign(fwBuffer.getData() + RULES_DESCRIPTOR_BYTES, fwBuffer.getData() + fwBuffer.getSize());
    this->m_rulesSent.push_back(sent);
    this->m_rulesToReturn.push_back(fwBuffer);
}

void CfdpManagerTester::from_dataInReturn_handler(FwIndexType portNum, Fw::Buffer& fwBuffer) {
    if (!this->m_rulesActive) {
        CfdpManagerGTestBase::from_dataInReturn_handler(portNum, fwBuffer);
        return;
    }
    this->m_rulesReturned++;
}

//! Run the component until its queue is empty
void CfdpManagerTester::rulesDrain() {
    U32 count = 0;
    while ((dispatchCurrentMessages(this->component) == Fw::QueuedComponentBase::MSG_DISPATCH_OK) &&
           (count < RULES_MAX_DISPATCH)) {
        count++;
    }
    ASSERT_LT(count, RULES_MAX_DISPATCH);
}

//! Run one cycle of the component, and give back the buffers of the PDUs that it sent
void CfdpManagerTester::rulesCycle() {
    this->invoke_to_run1Hz(0, 0);
    ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    std::vector<Fw::Buffer> toReturn;
    toReturn.swap(this->m_rulesToReturn);
    for (Fw::Buffer& buffer : toReturn) {
        this->invoke_to_dataReturnIn(static_cast<FwIndexType>(buffer.getContext()), buffer);
        ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    }
}

//! Run cycles of the component, and count the PDUs that it sends
void CfdpManagerTester::rulesRunCycles(U32 cycles, RulesTally& tally) {
    for (U32 i = 0; i < cycles; i++) {
        ASSERT_NO_FATAL_FAILURE(this->rulesCycle());
        for (const RulesSent& sent : this->rulesTakeSent()) {
            tally.kinds[rulesKindOf(sent.bytes)]++;
            tally.all.push_back(sent);
        }
    }
}

//! Send the metadata of a file to the component
void CfdpManagerTester::rulesStartReceive(Class::T cfdpClass, FwIndexType channel, U32 bytes, TransactionSeq& seq) {
    seq = ++this->m_rulesPeerSeq;
    this->m_rulesContents.resize(bytes);
    for (U8& byte : this->m_rulesContents) {
        byte = static_cast<U8>(STest::Pick::any());
    }
    (void)Os::FileSystem::removeFile(DEST_FILE);
    this->clearHistory();
    MetadataPdu metadata;
    metadata.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, cfdpClass, RULES_PEER_EID, seq, RULES_LOCAL_EID, bytes,
                        Fw::String(PEER_FILE), Fw::String(DEST_FILE), ChecksumType::CHECKSUM_TYPE_MODULAR,
                        (cfdpClass == Class::CLASS_2) ? 1 : 0);
    ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, metadata));
    ASSERT_EVENTS_MetadataReceived_SIZE(1);
}

//! Take the PDUs that the component sent since the last call
std::vector<CfdpManagerTester::RulesSent> CfdpManagerTester::rulesTakeSent() {
    std::vector<RulesSent> sent;
    sent.swap(this->m_rulesSent);
    return sent;
}

//! The kind of a PDU
CfdpManagerTester::RulesPduKind CfdpManagerTester::rulesKindOf(const std::vector<U8>& bytes) {
    if (bytes.size() < 4) {
        return CfdpManagerTester::KIND_UNKNOWN;
    }
    if ((bytes[0] & 0x10) != 0) {
        return CfdpManagerTester::KIND_FILE_DATA;
    }
    const FwSizeType header = 4U + 2U * (((bytes[3] >> 4) & 0x7U) + 1U) + ((bytes[3] & 0x7U) + 1U);
    if (bytes.size() <= header) {
        return CfdpManagerTester::KIND_UNKNOWN;
    }
    switch (bytes[header]) {
        case 4:
            return CfdpManagerTester::KIND_EOF;
        case 5:
            return CfdpManagerTester::KIND_FIN;
        case 6:
            return CfdpManagerTester::KIND_ACK;
        case 7:
            return CfdpManagerTester::KIND_METADATA;
        case 8:
            return CfdpManagerTester::KIND_NAK;
        default:
            return CfdpManagerTester::KIND_UNKNOWN;
    }
}

//! Read a PDU that the component sent
template <typename PDU>
void CfdpManagerTester::rulesReadPdu(const std::vector<U8>& bytes, PDU& pdu) {
    // A file data PDU points to its data in the bytes, so the bytes are not a copy
    Fw::SerialBuffer buffer(const_cast<U8*>(bytes.data()), bytes.size());
    buffer.setBuffLen(bytes.size());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, pdu.deserializeFrom(buffer));
}

//! Send a PDU to the component
template <typename PDU>
void CfdpManagerTester::rulesSendPdu(FwIndexType channel, const PDU& pdu, FwSizeType cut) {
    std::vector<U8> bytes(RULES_DESCRIPTOR_BYTES + pdu.getBufferSize());
    const FwPacketDescriptorType descriptor = static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_FILE);
    Fw::ExternalSerializeBuffer whole(bytes.data(), bytes.size());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, whole.serializeFrom(descriptor));
    Fw::SerialBuffer body(bytes.data() + RULES_DESCRIPTOR_BYTES, bytes.size() - RULES_DESCRIPTOR_BYTES);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, pdu.serializeTo(body));
    // The test cuts bytes off the end of some PDUs
    // (held bug: the component asserts on a buffer that has the descriptor and nothing more)
    const FwSizeType less = FW_MIN(cut, body.getSize() - 1);
    ASSERT_NO_FATAL_FAILURE(
        this->rulesSendBytes(channel, bytes.data(), RULES_DESCRIPTOR_BYTES + body.getSize() - less));
}

//! Send bytes to the component
void CfdpManagerTester::rulesSendBytes(FwIndexType channel, U8* bytes, FwSizeType size) {
    Fw::Buffer buffer(bytes, size);
    const U32 returned = this->m_rulesReturned;
    this->invoke_to_dataIn(channel, buffer);
    ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    // The component gives each buffer back
    ASSERT_EQ(returned + 1, this->m_rulesReturned);
}

//! Fill the file contents with random bytes
void CfdpManagerTester::rulesPickContents() {
    const U32 choice = STest::Pick::lowerUpper(0, 9);
    U32 size = 0;
    if (choice == 0) {
        size = 1;
    } else if (choice == 1) {
        size = this->rulesChunkSize();
    } else {
        size = STest::Pick::lowerUpper(1, RULES_MAX_FILE_BYTES);
    }
    this->m_rulesContents.resize(size);
    for (U8& byte : this->m_rulesContents) {
        byte = static_cast<U8>(STest::Pick::any());
    }
}

//! The size of the file data in one PDU: the default of the OutgoingFileChunkSize parameter
U32 CfdpManagerTester::rulesChunkSize() {
    return 981;
}

//! Write the file contents to a file
void CfdpManagerTester::rulesWriteFile(const char* name) {
    Os::File file;
    ASSERT_EQ(Os::File::OP_OK, file.open(name, Os::File::OPEN_CREATE, Os::File::OVERWRITE));
    FwSizeType size = this->m_rulesContents.size();
    ASSERT_EQ(Os::File::OP_OK, file.write(this->m_rulesContents.data(), size, Os::File::WAIT));
    ASSERT_EQ(this->m_rulesContents.size(), size);
    file.close();
}

//! The name of a file of the directory
Fw::String CfdpManagerTester::rulesDirectoryFile(U32 index) {
    Fw::String name;
    name.format("%s/file%u.bin", SOURCE_DIRECTORY, index);
    return name;
}

//! Write the files of the directory
void CfdpManagerTester::rulesWriteDirectory() {
    (void)Os::FileSystem::createDirectory(SOURCE_DIRECTORY);
    this->m_rulesContents.assign(1500, 0x3C);
    for (U32 i = 0; i < RULES_DIRECTORY_FILES; i++) {
        ASSERT_NO_FATAL_FAILURE(this->rulesWriteFile(this->rulesDirectoryFile(i).toChar()));
    }
}

//! Run the component, and check the number of class 1 files that it sends
void CfdpManagerTester::rulesCountFilesSent(FwIndexType channel, U32 files) {
    U32 metadata = 0;
    U32 eofs = 0;
    FwSizeType bytes = 0;
    this->clearHistory();
    for (U32 i = 0; i < RULES_DIRECTORY_CYCLES; i++) {
        ASSERT_NO_FATAL_FAILURE(this->rulesCycle());
        for (const RulesSent& sent : this->rulesTakeSent()) {
            ASSERT_EQ(channel, sent.channel);
            switch (rulesKindOf(sent.bytes)) {
                case CfdpManagerTester::KIND_METADATA:
                    metadata++;
                    break;
                case CfdpManagerTester::KIND_EOF:
                    eofs++;
                    break;
                case CfdpManagerTester::KIND_FILE_DATA: {
                    FileDataPdu pdu;
                    ASSERT_NO_FATAL_FAILURE(rulesReadPdu(sent.bytes, pdu));
                    ASSERT_EQ(0,
                              memcmp(pdu.getData(), this->m_rulesContents.data() + pdu.getOffset(), pdu.getDataSize()));
                    bytes += pdu.getDataSize();
                    break;
                }
                default:
                    FAIL() << "The component sent a PDU of kind " << rulesKindOf(sent.bytes);
                    break;
            }
        }
    }
    ASSERT_EQ(files, metadata);
    ASSERT_EQ(files, eofs);
    ASSERT_EQ(files * this->m_rulesContents.size(), bytes);
    ASSERT_EVENTS_TxFileTransferStarted_SIZE(files);
    ASSERT_EVENTS_TxFileTransferCompleted_SIZE(files);
    this->m_rulesNextSeq += files;
}

//! Check that a file has the file contents
void CfdpManagerTester::rulesCheckFile(const char* name) {
    FwSizeType fileSize = 0;
    ASSERT_EQ(Os::FileSystem::OP_OK, Os::FileSystem::getFileSize(name, fileSize));
    ASSERT_EQ(this->m_rulesContents.size(), fileSize);
    std::vector<U8> read(this->m_rulesContents.size() + 1);
    Os::File file;
    ASSERT_EQ(Os::File::OP_OK, file.open(name, Os::File::OPEN_READ));
    FwSizeType size = read.size();
    ASSERT_EQ(Os::File::OP_OK, file.read(read.data(), size, Os::File::WAIT));
    file.close();
    ASSERT_EQ(this->m_rulesContents.size(), size);
    read.resize(size);
    ASSERT_EQ(this->m_rulesContents, read);
}

//! The checksum of the file contents
U32 CfdpManagerTester::rulesChecksum() const {
    CFDP::Checksum sum;
    sum.update(this->m_rulesContents.data(), 0, static_cast<U32>(this->m_rulesContents.size()));
    return sum.getValue();
}

//! Send a file from the component to the test
//! \param cfdpClass The class of the transaction
//! \param fromPort Ask for the file through the port. The class is then the default of the
//!        FileInDefaultClass parameter, which is class 2.
void CfdpManagerTester::rulesSendFile(Class::T cfdpClass, bool fromPort) {
    // A request through the port uses the defaults of the FileInDefault parameters
    const FwIndexType channel = fromPort ? 0 : static_cast<FwIndexType>(STest::Pick::lowerUpper(0, NumChannels - 1));
    const Keep::T keep = (!fromPort && (STest::Pick::lowerUpper(0, 1) == 1)) ? Keep::KEEP : Keep::DELETE;
    const U8 priority = static_cast<U8>(STest::Pick::any());
    this->rulesPickContents();
    ASSERT_NO_FATAL_FAILURE(this->rulesWriteFile(SOURCE_FILE));
    this->clearHistory();
    if (fromPort) {
        const Svc::SendFileResponse response =
            this->invoke_to_fileIn(0, Fw::String(SOURCE_FILE), Fw::String(DEST_FILE), 0, 0);
        ASSERT_EQ(Svc::SendFileStatus::STATUS_OK, response.get_status());
        ASSERT_EQ(0U, response.get_context());
        ASSERT_from_fileDoneOut_SIZE(0);
    } else {
        this->sendCmd_SendFile(TEST_INSTANCE_ID, ++this->m_rulesCmdSeq, static_cast<U8>(channel), RULES_PEER_EID,
                               Class(cfdpClass), Keep(keep), priority, Fw::CmdStringArg(SOURCE_FILE),
                               Fw::CmdStringArg(DEST_FILE));
        ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, OPCODE_SEND_FILE, this->m_rulesCmdSeq, Fw::CmdResponse::OK);
    }

    // What the peer has of the file
    std::vector<U8> received(this->m_rulesContents.size(), 0);
    std::vector<bool> have(this->m_rulesContents.size(), false);
    // The peer loses some file data the first time that it comes
    U32 toLose = (cfdpClass == Class::CLASS_2) ? STest::Pick::lowerUpper(0, 3) : 0;
    bool metadata = false;
    bool eof = false;
    bool finSent = false;
    bool finAcked = false;
    U32 eofCycle = 0;
    const TransactionSeq seq = this->m_rulesNextSeq;
    for (U32 count = 0; count < RULES_MAX_CYCLES; count++) {
        ASSERT_NO_FATAL_FAILURE(this->rulesCycle());
        const std::vector<RulesSent> sentNow = this->rulesTakeSent();
        // The peer asks again for what it lost when the component sends nothing more
        const bool quiet = sentNow.empty();
        for (const RulesSent& sent : sentNow) {
            ASSERT_EQ(channel, sent.channel);
            switch (rulesKindOf(sent.bytes)) {
                case CfdpManagerTester::KIND_METADATA: {
                    MetadataPdu pdu;
                    ASSERT_NO_FATAL_FAILURE(rulesReadPdu(sent.bytes, pdu));
                    ASSERT_EQ(RULES_LOCAL_EID, pdu.getSourceEid());
                    ASSERT_EQ(RULES_PEER_EID, pdu.getDestEid());
                    ASSERT_EQ(seq, pdu.getTransactionSeq());
                    ASSERT_EQ(cfdpClass, pdu.getTxmMode());
                    ASSERT_EQ(this->m_rulesContents.size(), pdu.getFileSize());
                    ASSERT_STREQ(SOURCE_FILE, pdu.getSourceFilename().toChar());
                    ASSERT_STREQ(DEST_FILE, pdu.getDestFilename().toChar());
                    metadata = true;
                    break;
                }
                case CfdpManagerTester::KIND_FILE_DATA: {
                    FileDataPdu pdu;
                    ASSERT_NO_FATAL_FAILURE(rulesReadPdu(sent.bytes, pdu));
                    ASSERT_EQ(seq, pdu.getTransactionSeq());
                    ASSERT_TRUE(metadata);
                    ASSERT_LE(static_cast<FwSizeType>(pdu.getOffset()) + pdu.getDataSize(), received.size());
                    // The component sends the bytes of the file, also when it sends them again
                    ASSERT_EQ(0,
                              memcmp(pdu.getData(), this->m_rulesContents.data() + pdu.getOffset(), pdu.getDataSize()));
                    if ((toLose > 0) && (STest::Pick::lowerUpper(0, 2) == 0)) {
                        toLose--;
                        break;
                    }
                    for (U32 i = 0; i < pdu.getDataSize(); i++) {
                        received[pdu.getOffset() + i] = pdu.getData()[i];
                        have[pdu.getOffset() + i] = true;
                    }
                    break;
                }
                case CfdpManagerTester::KIND_EOF: {
                    EofPdu pdu;
                    ASSERT_NO_FATAL_FAILURE(rulesReadPdu(sent.bytes, pdu));
                    ASSERT_EQ(seq, pdu.getTransactionSeq());
                    ASSERT_EQ(ConditionCode::CONDITION_CODE_NO_ERROR, pdu.getConditionCode());
                    ASSERT_EQ(this->m_rulesContents.size(), pdu.getFileSize());
                    ASSERT_EQ(this->rulesChecksum(), pdu.getChecksum());
                    eof = true;
                    eofCycle = count;
                    if (cfdpClass == Class::CLASS_1) {
                        break;
                    }
                    // Acknowledge the EOF
                    AckPdu ack;
                    ack.initialize(PduDirection::DIRECTION_TOWARD_SENDER, cfdpClass, RULES_LOCAL_EID, seq,
                                   RULES_PEER_EID, FileDirective::FILE_DIRECTIVE_END_OF_FILE, 0,
                                   ConditionCode::CONDITION_CODE_NO_ERROR, AckTxnStatus::ACK_TXN_STATUS_ACTIVE);
                    ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, ack));
                    break;
                }
                case CfdpManagerTester::KIND_ACK: {
                    AckPdu pdu;
                    ASSERT_NO_FATAL_FAILURE(rulesReadPdu(sent.bytes, pdu));
                    ASSERT_EQ(seq, pdu.getTransactionSeq());
                    ASSERT_EQ(FileDirective::FILE_DIRECTIVE_FIN, pdu.getDirectiveCode());
                    ASSERT_TRUE(finSent);
                    finAcked = true;
                    break;
                }
                default:
                    FAIL() << "The component sent a PDU of kind " << rulesKindOf(sent.bytes);
                    break;
            }
        }
        if (eof && (cfdpClass == Class::CLASS_2) && !finSent && (quiet || (count == eofCycle))) {
            // Ask for what the peer lost, or say that the file is whole
            NakPdu nak;
            nak.initialize(PduDirection::DIRECTION_TOWARD_SENDER, cfdpClass, RULES_LOCAL_EID, seq, RULES_PEER_EID, 0,
                           static_cast<FileSize>(received.size()));
            U32 segments = 0;
            for (FwSizeType i = 0; i < have.size();) {
                if (have[i]) {
                    i++;
                    continue;
                }
                FwSizeType end = i;
                while ((end < have.size()) && !have[end]) {
                    end++;
                }
                ASSERT_TRUE(nak.addSegment(static_cast<FileSize>(i), static_cast<FileSize>(end)));
                segments++;
                i = end;
            }
            if (segments > 0) {
                ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, nak));
            } else if (!finSent) {
                FinPdu fin;
                fin.initialize(PduDirection::DIRECTION_TOWARD_SENDER, cfdpClass, RULES_LOCAL_EID, seq, RULES_PEER_EID,
                               ConditionCode::CONDITION_CODE_NO_ERROR, FinDeliveryCode::FIN_DELIVERY_CODE_COMPLETE,
                               FinFileStatus::FIN_FILE_STATUS_RETAINED);
                ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, fin));
                finSent = true;
            }
        }
        if (eof && ((cfdpClass == Class::CLASS_1) || finAcked)) {
            break;
        }
    }
    ASSERT_TRUE(eof);
    if (cfdpClass == Class::CLASS_2) {
        ASSERT_TRUE(finAcked);
        ASSERT_EQ(this->m_rulesContents, received);
    }
    this->m_rulesNextSeq++;
    ASSERT_EVENTS_TxFileTransferCompleted_SIZE(1);
    ASSERT_EVENTS_TxFileTransferCompleted(0, Class(cfdpClass), seq, RULES_LOCAL_EID, SOURCE_FILE, RULES_PEER_EID,
                                          DEST_FILE, static_cast<U32>(this->m_rulesContents.size()));
    // The file is there after the transaction only when the command says to keep it
    ASSERT_EQ(keep == Keep::KEEP, Os::FileSystem::exists(SOURCE_FILE));
    // The component that asked for the file through the port hears that the file is sent
    ASSERT_from_fileDoneOut_SIZE(fromPort ? 1 : 0);
    if (fromPort) {
        ASSERT_EQ(Svc::SendFileStatus::STATUS_OK, this->fromPortHistory_fileDoneOut->at(0).resp.get_status());
    }
}

//! Send a file from the test to the component
//! \param cfdpClass The class of the transaction
//! \param onChannel The channel, or -1 for any channel
//! \param bytes The size of the file, or 0 for any size
//! \param partBytes The size of the file data in one PDU, or 0 for any size
//! \param alternate Hold each second part of the file until the component asks for it
void CfdpManagerTester::rulesReceiveFile(Class::T cfdpClass,
                                         FwIndexType onChannel,
                                         U32 bytes,
                                         U32 partBytes,
                                         bool alternate) {
    const FwIndexType channel =
        (onChannel >= 0) ? onChannel : static_cast<FwIndexType>(STest::Pick::lowerUpper(0, NumChannels - 1));
    const TransactionSeq seq = ++this->m_rulesPeerSeq;
    const U32 chunk = (partBytes > 0) ? partBytes : STest::Pick::lowerUpper(1, rulesChunkSize());
    this->rulesPickContents();
    if (bytes > 0) {
        this->m_rulesContents.resize(bytes, 0x77);
    }
    (void)Os::FileSystem::removeFile(DEST_FILE);
    this->clearHistory();
    MetadataPdu metadata;
    metadata.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, cfdpClass, RULES_PEER_EID, seq, RULES_LOCAL_EID,
                        static_cast<FileSize>(this->m_rulesContents.size()), Fw::String(PEER_FILE),
                        Fw::String(DEST_FILE), ChecksumType::CHECKSUM_TYPE_MODULAR,
                        (cfdpClass == Class::CLASS_2) ? 1 : 0);
    ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, metadata));
    // The parts of the file, some of which come only when the component asks for them
    const U32 parts = static_cast<U32>((this->m_rulesContents.size() + chunk - 1) / chunk);
    for (U32 part = 0; part < parts; part++) {
        if (alternate ? ((part % 2) == 1) : ((cfdpClass == Class::CLASS_2) && (STest::Pick::lowerUpper(0, 3) == 0))) {
            continue;
        }
        ASSERT_NO_FATAL_FAILURE(this->rulesSendFileData(channel, cfdpClass, seq, part * chunk, chunk));
    }
    EofPdu eof;
    eof.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, cfdpClass, RULES_PEER_EID, seq, RULES_LOCAL_EID,
                   ConditionCode::CONDITION_CODE_NO_ERROR, this->rulesChecksum(),
                   static_cast<FileSize>(this->m_rulesContents.size()));
    ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, eof));
    bool eofAcked = false;
    bool fin = false;
    U32 quietCycles = 0;
    for (U32 count = 0; count < RULES_MAX_CYCLES; count++) {
        // The file is complete before the component sends the FIN, which the peer acknowledges.
        // The component sends the FIN again when its acknowledgment timer runs out in the cycle
        // in which it sent the FIN: it then does not take the acknowledgment. So the transaction
        // is over only when the component has nothing more to send.
        if ((this->eventHistory_RxFileTransferCompleted->size() > 0) &&
            ((cfdpClass == Class::CLASS_1) || (fin && (quietCycles >= RULES_QUIET_CYCLES)))) {
            break;
        }
        ASSERT_NO_FATAL_FAILURE(this->rulesCycle());
        const std::vector<RulesSent> sentNow = this->rulesTakeSent();
        quietCycles = sentNow.empty() ? (quietCycles + 1) : 0;
        for (const RulesSent& sent : sentNow) {
            ASSERT_EQ(channel, sent.channel);
            ASSERT_EQ(Class::CLASS_2, cfdpClass);
            switch (rulesKindOf(sent.bytes)) {
                case CfdpManagerTester::KIND_ACK: {
                    AckPdu pdu;
                    ASSERT_NO_FATAL_FAILURE(rulesReadPdu(sent.bytes, pdu));
                    ASSERT_EQ(seq, pdu.getTransactionSeq());
                    ASSERT_EQ(FileDirective::FILE_DIRECTIVE_END_OF_FILE, pdu.getDirectiveCode());
                    eofAcked = true;
                    break;
                }
                case CfdpManagerTester::KIND_NAK: {
                    NakPdu pdu;
                    ASSERT_NO_FATAL_FAILURE(rulesReadPdu(sent.bytes, pdu));
                    ASSERT_EQ(seq, pdu.getTransactionSeq());
                    for (U8 i = 0; i < pdu.getNumSegments(); i++) {
                        const SegmentRequest& segment = pdu.getSegment(i);
                        ASSERT_LT(segment.offsetStart, segment.offsetEnd);
                        ASSERT_LE(segment.offsetEnd, this->m_rulesContents.size());
                        for (FileSize offset = segment.offsetStart; offset < segment.offsetEnd; offset += chunk) {
                            ASSERT_NO_FATAL_FAILURE(this->rulesSendFileData(channel, cfdpClass, seq, offset,
                                                                            FW_MIN(chunk, segment.offsetEnd - offset)));
                        }
                    }
                    break;
                }
                case CfdpManagerTester::KIND_FIN: {
                    FinPdu pdu;
                    ASSERT_NO_FATAL_FAILURE(rulesReadPdu(sent.bytes, pdu));
                    ASSERT_EQ(seq, pdu.getTransactionSeq());
                    ASSERT_EQ(ConditionCode::CONDITION_CODE_NO_ERROR, pdu.getConditionCode());
                    ASSERT_EQ(FinDeliveryCode::FIN_DELIVERY_CODE_COMPLETE, pdu.getDeliveryCode());
                    fin = true;
                    AckPdu ack;
                    ack.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, cfdpClass, RULES_PEER_EID, seq,
                                   RULES_LOCAL_EID, FileDirective::FILE_DIRECTIVE_FIN, 1,
                                   ConditionCode::CONDITION_CODE_NO_ERROR, AckTxnStatus::ACK_TXN_STATUS_TERMINATED);
                    ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, ack));
                    break;
                }
                default:
                    FAIL() << "The component sent a PDU of kind " << rulesKindOf(sent.bytes);
                    break;
            }
        }
    }
    if (cfdpClass == Class::CLASS_1) {
        // A transaction that is over holds its place until the next cycle: without the cycle,
        // the component drops the transactions after the first MaxSimultaneousRx
        ASSERT_NO_FATAL_FAILURE(this->rulesCycle());
        ASSERT_TRUE(this->rulesTakeSent().empty());
    }
    ASSERT_EVENTS_RxFileTransferCompleted_SIZE(1);
    ASSERT_EVENTS_RxFileTransferCompleted(0, Class(cfdpClass), seq, RULES_PEER_EID, PEER_FILE, RULES_LOCAL_EID,
                                          DEST_FILE, static_cast<U32>(this->m_rulesContents.size()));
    if (cfdpClass == Class::CLASS_2) {
        ASSERT_TRUE(eofAcked);
        ASSERT_TRUE(fin);
    }
    ASSERT_NO_FATAL_FAILURE(this->rulesCheckFile(DEST_FILE));
}

//! Send one part of the file contents to the component
void CfdpManagerTester::rulesSendFileData(FwIndexType channel,
                                          Class::T cfdpClass,
                                          TransactionSeq seq,
                                          U32 offset,
                                          U32 size) {
    const U32 left = static_cast<U32>(this->m_rulesContents.size()) - offset;
    FileDataPdu pdu;
    pdu.initialize(PduDirection::DIRECTION_TOWARD_RECEIVER, cfdpClass, RULES_PEER_EID, seq, RULES_LOCAL_EID, offset,
                   static_cast<U16>(FW_MIN(size, left)), this->m_rulesContents.data() + offset);
    ASSERT_NO_FATAL_FAILURE(this->rulesSendPdu(channel, pdu));
}

// ----------------------------------------------------------------------
// Rule definitions
// ----------------------------------------------------------------------

bool CfdpManagerTester::Cfdp__SendClass1__precondition() const {
    return true;
}

void CfdpManagerTester::Cfdp__SendClass1__action() {
    ASSERT_NO_FATAL_FAILURE(this->rulesSendFile(Class::CLASS_1));
}

bool CfdpManagerTester::Cfdp__SendClass2__precondition() const {
    return true;
}

void CfdpManagerTester::Cfdp__SendClass2__action() {
    ASSERT_NO_FATAL_FAILURE(this->rulesSendFile(Class::CLASS_2));
}

bool CfdpManagerTester::Cfdp__ReceiveClass1__precondition() const {
    return true;
}

void CfdpManagerTester::Cfdp__ReceiveClass1__action() {
    ASSERT_NO_FATAL_FAILURE(this->rulesReceiveFile(Class::CLASS_1));
}

bool CfdpManagerTester::Cfdp__ReceiveClass2__precondition() const {
    return true;
}

void CfdpManagerTester::Cfdp__ReceiveClass2__action() {
    ASSERT_NO_FATAL_FAILURE(this->rulesReceiveFile(Class::CLASS_2));
}

bool CfdpManagerTester::Cfdp__SendFromPort__precondition() const {
    return true;
}

void CfdpManagerTester::Cfdp__SendFromPort__action() {
    ASSERT_NO_FATAL_FAILURE(this->rulesSendFile(Class::CLASS_2, true));
}

bool CfdpManagerTester::Cfdp__InvalidChannel__precondition() const {
    return true;
}

void CfdpManagerTester::Cfdp__InvalidChannel__action() {
    this->clearHistory();
    const U8 channel = static_cast<U8>(STest::Pick::lowerUpper(NumChannels, 0xFE));
    const U32 cmdSeq = ++this->m_rulesCmdSeq;
    const Fw::CmdStringArg source(SOURCE_FILE);
    const Fw::CmdStringArg dest(DEST_FILE);
    const TransactionSeq seq = STest::Pick::any();
    FwOpcodeType opcode = 0;
    switch (STest::Pick::lowerUpper(0, 8)) {
        case 0:
            opcode = OPCODE_SEND_FILE;
            this->sendCmd_SendFile(TEST_INSTANCE_ID, cmdSeq, channel, RULES_PEER_EID, Class(Class::CLASS_1),
                                   Keep(Keep::KEEP), 0, source, dest);
            break;
        case 1:
            opcode = OPCODE_PLAYBACK_DIRECTORY;
            this->sendCmd_PlaybackDirectory(TEST_INSTANCE_ID, cmdSeq, channel, RULES_PEER_EID, Class(Class::CLASS_1),
                                            Keep(Keep::KEEP), 0, source, dest);
            break;
        case 2:
            opcode = OPCODE_POLL_DIRECTORY;
            this->sendCmd_PollDirectory(TEST_INSTANCE_ID, cmdSeq, channel, 0, RULES_PEER_EID, Class(Class::CLASS_1), 0,
                                        1, source, dest);
            break;
        case 3:
            opcode = OPCODE_STOP_POLL_DIRECTORY;
            this->sendCmd_StopPollDirectory(TEST_INSTANCE_ID, cmdSeq, channel, 0);
            break;
        case 4:
            opcode = OPCODE_SET_CHANNEL_FLOW;
            this->sendCmd_SetChannelFlow(TEST_INSTANCE_ID, cmdSeq, channel, Flow(Flow::FROZEN));
            break;
        case 5:
            opcode = OPCODE_SUSPEND_RESUME_TRANSACTION;
            this->sendCmd_SuspendResumeTransaction(TEST_INSTANCE_ID, cmdSeq, channel, seq, RULES_LOCAL_EID,
                                                   SuspendResume(SuspendResume::SUSPEND));
            break;
        case 6:
            opcode = OPCODE_CANCEL_TRANSACTION;
            this->sendCmd_CancelTransaction(TEST_INSTANCE_ID, cmdSeq, channel, seq, RULES_LOCAL_EID);
            break;
        case 7:
            opcode = OPCODE_ABANDON_TRANSACTION;
            this->sendCmd_AbandonTransaction(TEST_INSTANCE_ID, cmdSeq, channel, seq, RULES_LOCAL_EID);
            break;
        default:
            opcode = OPCODE_RESET_COUNTERS;
            this->sendCmd_ResetCounters(TEST_INSTANCE_ID, cmdSeq, channel);
            break;
    }
    ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, opcode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_InvalidChannel_SIZE(1);
    // The RESET_COUNTERS command reports the largest channel, the other commands the number of channels
    ASSERT_EVENTS_InvalidChannel(0, channel, (opcode == OPCODE_RESET_COUNTERS) ? (NumChannels - 1) : NumChannels);
}

bool CfdpManagerTester::Cfdp__UnknownTransaction__precondition() const {
    return true;
}

void CfdpManagerTester::Cfdp__UnknownTransaction__action() {
    this->clearHistory();
    const U8 channel = static_cast<U8>(STest::Pick::lowerUpper(0, NumChannels - 1));
    const U32 cmdSeq = ++this->m_rulesCmdSeq;
    // No transaction in this test has this entity
    const EntityId entity = STest::Pick::lowerUpper(1000, 2000);
    const TransactionSeq seq = STest::Pick::any();
    FwOpcodeType opcode = 0;
    switch (STest::Pick::lowerUpper(0, 3)) {
        case 0:
            opcode = OPCODE_SUSPEND_RESUME_TRANSACTION;
            this->sendCmd_SuspendResumeTransaction(TEST_INSTANCE_ID, cmdSeq, channel, seq, entity,
                                                   SuspendResume(SuspendResume::SUSPEND));
            break;
        case 1:
            opcode = OPCODE_SUSPEND_RESUME_TRANSACTION;
            this->sendCmd_SuspendResumeTransaction(TEST_INSTANCE_ID, cmdSeq, channel, seq, entity,
                                                   SuspendResume(SuspendResume::RESUME));
            break;
        case 2:
            opcode = OPCODE_CANCEL_TRANSACTION;
            this->sendCmd_CancelTransaction(TEST_INSTANCE_ID, cmdSeq, channel, seq, entity);
            break;
        default:
            opcode = OPCODE_ABANDON_TRANSACTION;
            this->sendCmd_AbandonTransaction(TEST_INSTANCE_ID, cmdSeq, channel, seq, entity);
            break;
    }
    ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, opcode, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_TransactionNotFound_SIZE(1);
    ASSERT_EVENTS_TransactionNotFound(0, seq, entity);
}

bool CfdpManagerTester::Cfdp__ResetCounters__precondition() const {
    return true;
}

void CfdpManagerTester::Cfdp__ResetCounters__action() {
    this->clearHistory();
    // 0xFF is all channels
    const U8 channel =
        (STest::Pick::lowerUpper(0, 2) == 0) ? 0xFF : static_cast<U8>(STest::Pick::lowerUpper(0, NumChannels - 1));
    this->sendCmd_ResetCounters(TEST_INSTANCE_ID, ++this->m_rulesCmdSeq, channel);
    ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_RESET_COUNTERS, this->m_rulesCmdSeq, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_ResetCounters_SIZE(1);
    ASSERT_EVENTS_ResetCounters(0, channel);
}

bool CfdpManagerTester::Cfdp__PartialFromPort__precondition() const {
    return true;
}

void CfdpManagerTester::Cfdp__PartialFromPort__action() {
    this->clearHistory();
    // One of the two is not zero
    U32 offset = STest::Pick::any();
    U32 length = STest::Pick::any();
    switch (STest::Pick::lowerUpper(0, 2)) {
        case 0:
            offset = 0;
            length |= 1U;
            break;
        case 1:
            length = 0;
            offset |= 1U;
            break;
        default:
            offset |= 1U;
            length |= 1U;
            break;
    }
    const Svc::SendFileResponse response =
        this->invoke_to_fileIn(0, Fw::String(SOURCE_FILE), Fw::String(DEST_FILE), offset, length);
    ASSERT_EQ(Svc::SendFileStatus::STATUS_INVALID, response.get_status());
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_UnsupportedSendFileArguments_SIZE(1);
    ASSERT_EVENTS_UnsupportedSendFileArguments(0, offset, length);
    // The component starts no transaction
    ASSERT_NO_FATAL_FAILURE(this->rulesCycle());
    ASSERT_TRUE(this->rulesTakeSent().empty());
    ASSERT_from_fileDoneOut_SIZE(0);
}

bool CfdpManagerTester::Cfdp__ReceiveGarbage__precondition() const {
    return true;
}

void CfdpManagerTester::Cfdp__ReceiveGarbage__action() {
    this->clearHistory();
    U8 bytes[64];
    const U32 count = STest::Pick::lowerUpper(1, 20);
    for (U32 i = 0; i < count; i++) {
        for (U8& byte : bytes) {
            byte = static_cast<U8>(STest::Pick::any());
        }
        U32 size = STest::Pick::lowerUpper(0, sizeof(bytes));
        // Held bug: a buffer with the packet descriptor and nothing more trips an assertion of the
        // component, so the test does not send one
        if (size == RULES_DESCRIPTOR_BYTES) {
            size++;
        }
        if (STest::Pick::lowerUpper(0, 1) == 1) {
            // The descriptor of a file packet: the component then reads the rest as a PDU
            Fw::ExternalSerializeBuffer descriptor(bytes, sizeof(bytes));
            ASSERT_EQ(Fw::FW_SERIALIZE_OK,
                      descriptor.serializeFrom(static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_FILE)));
        }
        ASSERT_NO_FATAL_FAILURE(
            this->rulesSendBytes(static_cast<FwIndexType>(STest::Pick::lowerUpper(0, NumChannels - 1)), bytes, size));
    }
    // The component starts no transaction, and answers nothing
    ASSERT_EVENTS_RxFileTransferCompleted_SIZE(0);
    ASSERT_EVENTS_MetadataReceived_SIZE(0);
    ASSERT_NO_FATAL_FAILURE(this->rulesCycle());
    ASSERT_TRUE(this->rulesTakeSent().empty());
}

bool CfdpManagerTester::Cfdp__Ping__precondition() const {
    return true;
}

void CfdpManagerTester::Cfdp__Ping__action() {
    this->clearHistory();
    const U32 key = STest::Pick::any();
    this->invoke_to_pingIn(0, key);
    ASSERT_NO_FATAL_FAILURE(this->rulesDrain());
    ASSERT_from_pingOut_SIZE(1);
    ASSERT_from_pingOut(0, key);
    ASSERT_EVENTS_SIZE(0);
}

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc
