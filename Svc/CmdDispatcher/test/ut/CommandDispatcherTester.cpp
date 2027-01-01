/*
 * CommandDispatcherTester.cpp
 *
 *  Created on: Mar 18, 2015
 *      Author: tcanham
 */

#include <Fw/Com/ComBuffer.hpp>
#include <Fw/Com/ComPacket.hpp>
#include <Os/IntervalTimer.hpp>
#include <Os/Task.hpp>
#include <Svc/CmdDispatcher/test/ut/CommandDispatcherTester.hpp>
#include <config/CommandDispatcherImplCfg.hpp>

#include <cstdio>

#include <gtest/gtest.h>
#include <Fw/Test/UnitTest.hpp>

static_assert(CMD_DISPATCHER_SEQUENCER_TABLE_SIZE + 1 <= std::numeric_limits<U32>::max(),
              "Unit test depends on CMD_DISPATCHER_SEQUENCER_TABLE_SIZE + 1 within range of U32");

namespace {
FwOpcodeType getExpectedEventOpcode(const FwOpcodeType opcode) {
    return Svc::CmdDispatcherCfg::getEventOpcode(opcode);
}
}  // namespace

namespace Svc {
CommandDispatcherTester::CommandDispatcherTester(Svc::CommandDispatcherImpl& inst)
    : CommandDispatcherGTestBase("testerbase", 100),
      m_impl(inst),
      m_pingRcvd(false),
      m_pingKey(0),
      m_cmdSendPortNum(0),
      m_seqStatusPortNum(0) {}

CommandDispatcherTester::~CommandDispatcherTester() {
    this->m_impl.deinit();
}

void CommandDispatcherTester::from_compCmdSend_handler(FwIndexType portNum,
                                                       FwOpcodeType opCode,
                                                       U32 cmdSeq,
                                                       Fw::CmdArgBuffer& args) {
    this->m_cmdSendOpCode = opCode;
    this->m_cmdSendCmdSeq = cmdSeq;
    this->m_cmdSendArgs = args;
    this->m_cmdSendRcvd = true;
    this->m_cmdSendPortNum = portNum;
}

void CommandDispatcherTester::from_seqCmdStatus_handler(FwIndexType portNum,
                                                        FwOpcodeType opCode,
                                                        U32 cmdSeq,
                                                        const Fw::CmdResponse& response) {
    this->m_seqStatusRcvd = true;
    this->m_seqStatusOpCode = opCode;
    this->m_seqStatusCmdSeq = cmdSeq;
    this->m_seqStatusCmdResponse = response;
    this->m_seqStatusPortNum = portNum;
}

void CommandDispatcherTester::registerBuiltinCommands() {
    // verify dispatch table is empty
    ASSERT_EQ(this->m_impl.m_entryTable.getSize(), 0);
    this->clearEvents();
    // register built-in commands
    this->m_impl.regCommands();

    ASSERT_EQ(this->m_impl.m_entryTable.getSize(), 4);

    FwIndexType port;
    Fw::Success exists = Fw::Success::FAILURE;
    exists = this->m_impl.m_entryTable.find(CommandDispatcherImpl::OPCODE_CMD_NO_OP, port);
    ASSERT_EQ(exists, Fw::Success::SUCCESS);
    ASSERT_EQ(port, 1);

    exists = this->m_impl.m_entryTable.find(CommandDispatcherImpl::OPCODE_CMD_NO_OP_STRING, port);
    ASSERT_EQ(exists, Fw::Success::SUCCESS);
    ASSERT_EQ(port, 1);

    exists = this->m_impl.m_entryTable.find(CommandDispatcherImpl::OPCODE_CMD_TEST_CMD_1, port);
    ASSERT_EQ(exists, Fw::Success::SUCCESS);
    ASSERT_EQ(port, 1);

    exists = this->m_impl.m_entryTable.find(CommandDispatcherImpl::OPCODE_CMD_CLEAR_TRACKING, port);
    ASSERT_EQ(exists, Fw::Success::SUCCESS);
    ASSERT_EQ(port, 1);

    // verify event
    ASSERT_EVENTS_SIZE(4);
    ASSERT_EVENTS_OpCodeRegistered_SIZE(4);
    ASSERT_EVENTS_OpCodeRegistered(0, getExpectedEventOpcode(CommandDispatcherImpl::OPCODE_CMD_NO_OP), 1, 0);
    ASSERT_EVENTS_OpCodeRegistered(1, getExpectedEventOpcode(CommandDispatcherImpl::OPCODE_CMD_NO_OP_STRING), 1, 1);
    ASSERT_EVENTS_OpCodeRegistered(2, getExpectedEventOpcode(CommandDispatcherImpl::OPCODE_CMD_TEST_CMD_1), 1, 2);
    ASSERT_EVENTS_OpCodeRegistered(3, getExpectedEventOpcode(CommandDispatcherImpl::OPCODE_CMD_CLEAR_TRACKING), 1, 3);
}

void CommandDispatcherTester::runNominalDispatch() {
    // verify sequence tracker table is empty
    ASSERT_EQ(this->m_impl.m_sequenceTracker.getSize(), 0);
    this->registerBuiltinCommands();

    REQUIREMENT("CD-003");
    // register our own command
    FwOpcodeType testOpCode = 0x50;

    this->clearEvents();
    this->invoke_to_compCmdReg(0, 0x50);
    ASSERT_EQ(this->m_impl.m_entryTable.getSize(), 5);
    FwIndexType port;
    ASSERT_EQ(Fw::Success::SUCCESS, this->m_impl.m_entryTable.find(testOpCode, port));
    ASSERT_EQ(port, 0);

    // verify registration event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_OpCodeRegistered_SIZE(1);
    ASSERT_EVENTS_OpCodeRegistered(0, getExpectedEventOpcode(testOpCode), 0, 4);

    // dispatch a test command
    REQUIREMENT("CD-001");

    U32 testCmdArg = 100;
    U32 testContext = 110;
    this->clearEvents();
    Fw::ComBuffer buff;
    ASSERT_EQ(buff.serializeFrom(FwPacketDescriptorType(Fw::ComPacketType::FW_PACKET_COMMAND)), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buff.serializeFrom(testOpCode), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buff.serializeFrom(testCmdArg), Fw::FW_SERIALIZE_OK);

    this->invoke_to_seqCmdBuff(0, buff, testContext);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());

    REQUIREMENT("CD-002");

    // verify dispatch event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_OpCodeDispatched_SIZE(1);
    ASSERT_EVENTS_OpCodeDispatched(0, getExpectedEventOpcode(testOpCode), 0);

    // verify sequence table entry
    CommandDispatcherImpl::SequenceTrackerEntry entry;
    ASSERT_EQ(this->m_impl.m_sequenceTracker.find(0, entry), Fw::Success::SUCCESS);
    ASSERT_EQ(entry.opCode, testOpCode);
    ASSERT_EQ(entry.callerPort, 0);

    // verify command received
    ASSERT_TRUE(this->m_cmdSendRcvd);
    ASSERT_EQ(this->m_cmdSendOpCode, testOpCode);
    ASSERT_EQ(this->m_cmdSendCmdSeq, 0);
    // check argument
    U32 checkVal;
    ASSERT_EQ(this->m_cmdSendArgs.deserializeTo(checkVal), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(checkVal, testCmdArg);

    this->clearEvents();
    this->m_seqStatusRcvd = false;
    // perform command response
    this->invoke_to_compCmdStat(0, testOpCode, this->m_cmdSendCmdSeq, Fw::CmdResponse::OK);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());

    // verify sequence table entry has been removed
    ASSERT_EQ(this->m_impl.m_sequenceTracker.find(0, entry), Fw::Success::FAILURE);

    // Verify completed event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_OpCodeCompleted_SIZE(1);
    ASSERT_EVENTS_OpCodeCompleted(0u, getExpectedEventOpcode(testOpCode));

    REQUIREMENT("CD-004");

    // Verify status passed back to port
    ASSERT_TRUE(this->m_seqStatusRcvd);
    ASSERT_EQ(this->m_seqStatusOpCode, testOpCode);
    ASSERT_EQ(this->m_seqStatusCmdSeq, testContext);
    ASSERT_EQ(this->m_seqStatusCmdResponse, Fw::CmdResponse::OK);

    // Verify update-on-change telemetry
    this->clearTlm();
    this->invoke_to_run(0, 0);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    ASSERT_TLM_CommandsDispatched_SIZE(1);
    ASSERT_TLM_CommandsDispatched(0, 1);
    ASSERT_TLM_CommandErrors_SIZE(1);
    ASSERT_TLM_CommandErrors(0, 0);
}

void CommandDispatcherTester::runNopCommands() {
    // verify sequence tracker table is empty

    ASSERT_EQ(this->m_impl.m_sequenceTracker.getSize(), 0);
    this->registerBuiltinCommands();

    // send NO_OP command
    this->m_seqStatusRcvd = false;
    Fw::ComBuffer buff;
    ASSERT_EQ(buff.serializeFrom(static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_COMMAND)),
              Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buff.serializeFrom(static_cast<FwOpcodeType>(CommandDispatcherImpl::OPCODE_CMD_NO_OP)),
              Fw::FW_SERIALIZE_OK);

    this->clearEvents();
    this->invoke_to_seqCmdBuff(0, buff, 12);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());

    // verify dispatch event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_OpCodeDispatched_SIZE(1);
    ASSERT_EVENTS_OpCodeDispatched(0, getExpectedEventOpcode(CommandDispatcherImpl::OPCODE_CMD_NO_OP), 1);

    // dispatch for async command
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    ASSERT_EVENTS_NoOpReceived_SIZE(1);
    // dispatch for async command response
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    // Verify status passed back to port
    ASSERT_TRUE(this->m_seqStatusRcvd);
    ASSERT_EQ(CommandDispatcherImpl::OPCODE_CMD_NO_OP, this->m_seqStatusOpCode);
    // Verify correct context value is passed back.
    ASSERT_EQ(12u, this->m_seqStatusCmdSeq);
    ASSERT_EQ(this->m_seqStatusCmdResponse, Fw::CmdResponse::OK);

    // send NO_OP_STRING command
    this->clearEvents();
    this->m_seqStatusRcvd = false;
    buff.resetSer();
    ASSERT_EQ(buff.serializeFrom(FwPacketDescriptorType(Fw::ComPacketType::FW_PACKET_COMMAND)), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buff.serializeFrom(FwOpcodeType(CommandDispatcherImpl::OPCODE_CMD_NO_OP_STRING)), Fw::FW_SERIALIZE_OK);
    // serialize arg1
    Fw::CmdStringArg argString("BOO!");
    ASSERT_EQ(buff.serializeFrom(argString), Fw::FW_SERIALIZE_OK);

    this->invoke_to_seqCmdBuff(0, buff, 13);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());

    // verify dispatch event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_OpCodeDispatched_SIZE(1);
    ASSERT_EVENTS_OpCodeDispatched(0, getExpectedEventOpcode(CommandDispatcherImpl::OPCODE_CMD_NO_OP_STRING), 1);

    // dispatch for async command; the handler echoes the string argument
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    ASSERT_EVENTS_NoOpStringReceived_SIZE(1);
    ASSERT_EVENTS_NoOpStringReceived(0, "BOO!");
    // dispatch for async command response
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    // Verify status passed back to port
    ASSERT_TRUE(this->m_seqStatusRcvd);
    ASSERT_EQ(CommandDispatcherImpl::OPCODE_CMD_NO_OP_STRING, this->m_seqStatusOpCode);
    ASSERT_EQ(13u, this->m_seqStatusCmdSeq);
    ASSERT_EQ(this->m_seqStatusCmdResponse, Fw::CmdResponse::OK);

    // send TEST_CMD_1 command
    this->m_seqStatusRcvd = false;
    buff.resetSer();
    ASSERT_EQ(buff.serializeFrom(static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_COMMAND)),
              Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buff.serializeFrom(static_cast<FwOpcodeType>(CommandDispatcherImpl::OPCODE_CMD_TEST_CMD_1)),
              Fw::FW_SERIALIZE_OK);
    // serialize arg1
    ASSERT_EQ(buff.serializeFrom(static_cast<I32>(1)), Fw::FW_SERIALIZE_OK);
    // serialize arg2
    ASSERT_EQ(buff.serializeFrom(static_cast<F32>(2.3)), Fw::FW_SERIALIZE_OK);
    // serialize arg3
    ASSERT_EQ(buff.serializeFrom(static_cast<U8>(4)), Fw::FW_SERIALIZE_OK);

    this->clearEvents();
    this->invoke_to_seqCmdBuff(0, buff, 14);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());

    // verify dispatch event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_OpCodeDispatched_SIZE(1);
    ASSERT_EVENTS_OpCodeDispatched(0, getExpectedEventOpcode(CommandDispatcherImpl::OPCODE_CMD_TEST_CMD_1), 1);

    // dispatch for async command; the handler echoes all three arguments
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    ASSERT_EVENTS_TestCmd1Args_SIZE(1);
    ASSERT_EVENTS_TestCmd1Args(0, 1, static_cast<F32>(2.3), 4);
    // dispatch for async command response
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    // Verify status passed back to port
    ASSERT_TRUE(this->m_seqStatusRcvd);
    ASSERT_EQ(CommandDispatcherImpl::OPCODE_CMD_TEST_CMD_1, this->m_seqStatusOpCode);
    ASSERT_EQ(14u, this->m_seqStatusCmdSeq);
    ASSERT_EQ(this->m_seqStatusCmdResponse, Fw::CmdResponse::OK);
}

void CommandDispatcherTester::runCommandReregister() {
    this->registerBuiltinCommands();
    // clear reg events
    this->clearEvents();

    // register our own command
    FwOpcodeType testOpCode = 0x50;
    this->invoke_to_compCmdReg(0, 0x50);
    ASSERT_EQ(this->m_impl.m_entryTable.getSize(), 5);
    FwIndexType port;
    ASSERT_EQ(Fw::Success::SUCCESS, this->m_impl.m_entryTable.find(testOpCode, port));
    ASSERT_EQ(port, 0);

    // verify registration event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_OpCodeRegistered_SIZE(1);
    ASSERT_EVENTS_OpCodeRegistered(0, getExpectedEventOpcode(testOpCode), 0, 4);

    // clear reg events
    this->clearEvents();

    // verify we can call cmdReg port again with the same opcode
    this->invoke_to_compCmdReg(0, 0x50);
    ASSERT_EQ(this->m_impl.m_entryTable.getSize(), 5);
    ASSERT_EQ(Fw::Success::SUCCESS, this->m_impl.m_entryTable.find(testOpCode, port));
    ASSERT_EQ(port, 0);

    // verify re-registration event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_OpCodeReregistered_SIZE(1);
    ASSERT_EVENTS_OpCodeReregistered(0, getExpectedEventOpcode(testOpCode), 0);
}

void CommandDispatcherTester::runInvalidOpcodeDispatch() {
    // verify sequence tracker table is empty
    ASSERT_EQ(this->m_impl.m_sequenceTracker.getSize(), 0);
    this->registerBuiltinCommands();

    // register our own command
    FwOpcodeType testOpCode = 0x50;

    this->clearEvents();
    this->invoke_to_compCmdReg(0, 0x50);
    ASSERT_EQ(this->m_impl.m_entryTable.getSize(), 5);
    FwIndexType port;
    ASSERT_EQ(Fw::Success::SUCCESS, this->m_impl.m_entryTable.find(testOpCode, port));
    ASSERT_EQ(port, 0);

    // verify registration event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_OpCodeRegistered_SIZE(1);
    ASSERT_EVENTS_OpCodeRegistered(0, getExpectedEventOpcode(testOpCode), 0, 4);

    // dispatch a test command with a bad opcode
    U32 testCmdArg = 100;
    U32 testContext = 13;
    this->clearEvents();
    this->m_seqStatusRcvd = false;
    Fw::ComBuffer buff;
    ASSERT_EQ(buff.serializeFrom(FwPacketDescriptorType(Fw::ComPacketType::FW_PACKET_COMMAND)), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buff.serializeFrom(FwOpcodeType(testOpCode + 1)), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buff.serializeFrom(testCmdArg), Fw::FW_SERIALIZE_OK);

    this->clearEvents();
    this->invoke_to_seqCmdBuff(0, buff, testContext);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());

    // verify dispatch event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_InvalidCommand_SIZE(1);
    ASSERT_EVENTS_InvalidCommand(0u, getExpectedEventOpcode(testOpCode + 1));

    // Verify status passed back to port

    ASSERT_TRUE(this->m_seqStatusRcvd);
    ASSERT_EQ(this->m_seqStatusOpCode, testOpCode + 1);
    ASSERT_EQ(this->m_seqStatusCmdSeq, testContext);
    ASSERT_EQ(this->m_seqStatusCmdResponse, Fw::CmdResponse::INVALID_OPCODE);
}

void CommandDispatcherTester::runFailedCommand() {
    // verify sequence tracker table is empty
    ASSERT_EQ(this->m_impl.m_sequenceTracker.getSize(), 0);
    this->registerBuiltinCommands();
    // register our own command
    FwOpcodeType testOpCode = 0x50;

    this->clearEvents();
    this->invoke_to_compCmdReg(0, 0x50);
    ASSERT_EQ(this->m_impl.m_entryTable.getSize(), 5);
    FwIndexType port;
    ASSERT_EQ(Fw::Success::SUCCESS, this->m_impl.m_entryTable.find(testOpCode, port));
    ASSERT_EQ(port, 0);

    // verify registration event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_OpCodeRegistered_SIZE(1);
    ASSERT_EVENTS_OpCodeRegistered(0, getExpectedEventOpcode(testOpCode), 0, 4);

    U32 currSeq = 0;

    // dispatch a test command
    U32 testCmdArg = 100;
    U32 testContext = 13;
    this->clearEvents();
    Fw::ComBuffer buff;
    ASSERT_EQ(buff.serializeFrom(FwPacketDescriptorType(Fw::ComPacketType::FW_PACKET_COMMAND)), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buff.serializeFrom(testOpCode), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buff.serializeFrom(testCmdArg), Fw::FW_SERIALIZE_OK);

    this->invoke_to_seqCmdBuff(0, buff, testContext);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());

    // verify dispatch event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_OpCodeDispatched_SIZE(1);
    ASSERT_EVENTS_OpCodeDispatched(0, getExpectedEventOpcode(testOpCode), 0);

    // verify sequence table entry
    CommandDispatcherImpl::SequenceTrackerEntry entry;
    ASSERT_EQ(this->m_impl.m_sequenceTracker.find(currSeq, entry), Fw::Success::SUCCESS);
    ASSERT_EQ(entry.opCode, testOpCode);
    ASSERT_EQ(entry.context, testContext);
    ASSERT_EQ(entry.callerPort, 0);

    // verify command received
    ASSERT_TRUE(this->m_cmdSendRcvd);
    ASSERT_EQ(this->m_cmdSendOpCode, testOpCode);
    ASSERT_EQ(currSeq, this->m_cmdSendCmdSeq);
    // check argument
    U32 checkVal;
    ASSERT_EQ(this->m_cmdSendArgs.deserializeTo(checkVal), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(checkVal, testCmdArg);

    this->clearEvents();
    this->m_seqStatusRcvd = false;
    // perform command response
    this->invoke_to_compCmdStat(0, testOpCode, this->m_cmdSendCmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());

    // Check dispatch table to ensure that the tracking entry was removed
    ASSERT_EQ(this->m_impl.m_sequenceTracker.find(currSeq, entry), Fw::Success::FAILURE);

    // Verify completed event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_OpCodeError_SIZE(1);
    ASSERT_EVENTS_OpCodeError(0, getExpectedEventOpcode(testOpCode), Fw::CmdResponse::EXECUTION_ERROR);

    // Verify status passed back to port
    ASSERT_TRUE(this->m_seqStatusRcvd);
    ASSERT_EQ(this->m_seqStatusCmdSeq, testContext);
    ASSERT_EQ(this->m_seqStatusCmdResponse, Fw::CmdResponse::EXECUTION_ERROR);

    // dispatch a test command
    currSeq++;
    this->clearEvents();
    buff.resetSer();
    ASSERT_EQ(buff.serializeFrom(FwPacketDescriptorType(Fw::ComPacketType::FW_PACKET_COMMAND)), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buff.serializeFrom(testOpCode), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buff.serializeFrom(testCmdArg), Fw::FW_SERIALIZE_OK);

    this->invoke_to_seqCmdBuff(0, buff, testContext);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());

    // verify dispatch event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_OpCodeDispatched_SIZE(1);
    ASSERT_EVENTS_OpCodeDispatched(0, getExpectedEventOpcode(testOpCode), 0);

    // verify sequence table entry
    ASSERT_EQ(this->m_impl.m_sequenceTracker.find(currSeq, entry), Fw::Success::SUCCESS);
    ASSERT_EQ(entry.opCode, testOpCode);
    ASSERT_EQ(entry.context, testContext);
    ASSERT_EQ(entry.callerPort, 0);

    // verify command received
    ASSERT_TRUE(this->m_cmdSendRcvd);
    ASSERT_EQ(this->m_cmdSendOpCode, testOpCode);
    ASSERT_EQ(currSeq, this->m_cmdSendCmdSeq);
    // check argument
    ASSERT_EQ(this->m_cmdSendArgs.deserializeTo(checkVal), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(checkVal, testCmdArg);

    this->clearEvents();
    this->m_seqStatusRcvd = false;
    // perform command response
    this->invoke_to_compCmdStat(0, testOpCode, this->m_cmdSendCmdSeq, Fw::CmdResponse::INVALID_OPCODE);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());

    // Check dispatch table
    ASSERT_EQ(this->m_impl.m_sequenceTracker.find(currSeq, entry), Fw::Success::FAILURE);

    // Verify completed event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_OpCodeError_SIZE(1);
    ASSERT_EVENTS_OpCodeError(0, getExpectedEventOpcode(testOpCode), Fw::CmdResponse::INVALID_OPCODE);

    // Verify status passed back to port
    ASSERT_TRUE(this->m_seqStatusRcvd);
    ASSERT_EQ(this->m_seqStatusOpCode, testOpCode);
    ASSERT_EQ(testContext, this->m_seqStatusCmdSeq);
    ASSERT_EQ(this->m_seqStatusCmdResponse, Fw::CmdResponse::INVALID_OPCODE);

    currSeq++;
    // dispatch a test command
    this->clearEvents();
    buff.resetSer();
    ASSERT_EQ(buff.serializeFrom(FwPacketDescriptorType(Fw::ComPacketType::FW_PACKET_COMMAND)), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buff.serializeFrom(testOpCode), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buff.serializeFrom(testCmdArg), Fw::FW_SERIALIZE_OK);

    this->invoke_to_seqCmdBuff(0, buff, testContext);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());

    // verify dispatch event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_OpCodeDispatched_SIZE(1);
    ASSERT_EVENTS_OpCodeDispatched(0, getExpectedEventOpcode(testOpCode), 0);

    // verify sequence table entry
    ASSERT_EQ(this->m_impl.m_sequenceTracker.find(currSeq, entry), Fw::Success::SUCCESS);
    ASSERT_EQ(entry.opCode, testOpCode);
    ASSERT_EQ(entry.context, testContext);
    ASSERT_EQ(entry.callerPort, 0);

    // verify command received
    ASSERT_TRUE(this->m_cmdSendRcvd);
    ASSERT_EQ(this->m_cmdSendOpCode, testOpCode);
    ASSERT_EQ(currSeq, this->m_cmdSendCmdSeq);
    // check argument
    ASSERT_EQ(this->m_cmdSendArgs.deserializeTo(checkVal), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(checkVal, testCmdArg);

    this->clearEvents();
    this->m_seqStatusRcvd = false;
    // perform command response
    this->invoke_to_compCmdStat(0, testOpCode, this->m_cmdSendCmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());

    // Check dispatch table
    ASSERT_EQ(this->m_impl.m_sequenceTracker.find(currSeq, entry), Fw::Success::FAILURE);

    // Verify completed event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_OpCodeError_SIZE(1);
    ASSERT_EVENTS_OpCodeError(0, getExpectedEventOpcode(testOpCode), Fw::CmdResponse::VALIDATION_ERROR);

    // Verify status passed back to port
    ASSERT_TRUE(this->m_seqStatusRcvd);
    ASSERT_EQ(this->m_seqStatusOpCode, testOpCode);
    ASSERT_EQ(testContext, this->m_seqStatusCmdSeq);
    ASSERT_EQ(this->m_seqStatusCmdResponse, Fw::CmdResponse::VALIDATION_ERROR);

    // Verify update-on-change telemetry
    this->clearTlm();
    this->invoke_to_run(0, 0);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    ASSERT_TLM_CommandsDispatched_SIZE(1);
    ASSERT_TLM_CommandsDispatched(0, 3);
    ASSERT_TLM_CommandErrors_SIZE(1);
    ASSERT_TLM_CommandErrors(0, 3);
}

void CommandDispatcherTester::runInvalidCommand() {
    // verify sequence tracker table is empty
    ASSERT_EQ(this->m_impl.m_sequenceTracker.getSize(), 0);
    // clear reg events
    this->clearEvents();

    // dispatch a flawed command
    U32 testCmdArg = 100;
    U32 testContext = 13;
    FwOpcodeType testOpCode = 0x50;
    this->clearEvents();
    Fw::ComBuffer buff;
    // Serialize a log packet type instead of command packet type to cause flawed command
    ASSERT_EQ(buff.serializeFrom(static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_LOG)),
              Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buff.serializeFrom(testOpCode), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buff.serializeFrom(testCmdArg), Fw::FW_SERIALIZE_OK);

    this->invoke_to_seqCmdBuff(0, buff, testContext);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());

    // verify dispatch event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_MalformedCommand_SIZE(1);
    ASSERT_EVENTS_MalformedCommand(0, Fw::DeserialStatus::TYPE_MISMATCH);
}

void CommandDispatcherTester::runOverflowCommands(bool executeWhenSequenceTableFull) {
    this->m_impl.configure(executeWhenSequenceTableFull);
    ASSERT_EQ(this->m_impl.m_executeWhenSequenceTableFull, executeWhenSequenceTableFull);

    // verify sequence tracker table is empty
    ASSERT_EQ(this->m_impl.m_sequenceTracker.getSize(), 0);
    this->registerBuiltinCommands();

    // verify event
    ASSERT_EVENTS_SIZE(4);
    ASSERT_EVENTS_OpCodeRegistered_SIZE(4);
    ASSERT_EVENTS_OpCodeRegistered(0, getExpectedEventOpcode(CommandDispatcherImpl::OPCODE_CMD_NO_OP), 1, 0);
    ASSERT_EVENTS_OpCodeRegistered(1, getExpectedEventOpcode(CommandDispatcherImpl::OPCODE_CMD_NO_OP_STRING), 1, 1);
    ASSERT_EVENTS_OpCodeRegistered(2, getExpectedEventOpcode(CommandDispatcherImpl::OPCODE_CMD_TEST_CMD_1), 1, 2);
    ASSERT_EVENTS_OpCodeRegistered(3, getExpectedEventOpcode(CommandDispatcherImpl::OPCODE_CMD_CLEAR_TRACKING), 1, 3);

    // register our own command
    FwOpcodeType testOpCode = 0x50;

    this->clearEvents();
    this->invoke_to_compCmdReg(0, 0x50);
    ASSERT_EQ(this->m_impl.m_entryTable.getSize(), 5);
    FwIndexType port;
    ASSERT_EQ(Fw::Success::SUCCESS, this->m_impl.m_entryTable.find(testOpCode, port));
    ASSERT_EQ(port, 0);

    // verify registration event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_OpCodeRegistered_SIZE(1);
    ASSERT_EVENTS_OpCodeRegistered(0, getExpectedEventOpcode(testOpCode), 0, 4);

    for (U32 disp = 0; disp < CMD_DISPATCHER_SEQUENCER_TABLE_SIZE + 1; disp++) {
        // dispatch a test command
        U32 testCmdArg = 100;
        U32 testContext = 13;
        this->clearEvents();
        Fw::ComBuffer buff;
        ASSERT_EQ(buff.serializeFrom(FwPacketDescriptorType(Fw::ComPacketType::FW_PACKET_COMMAND)),
                  Fw::FW_SERIALIZE_OK);
        ASSERT_EQ(buff.serializeFrom(testOpCode), Fw::FW_SERIALIZE_OK);
        ASSERT_EQ(buff.serializeFrom(testCmdArg), Fw::FW_SERIALIZE_OK);

        this->m_cmdSendRcvd = false;
        this->m_seqStatusRcvd = false;

        this->invoke_to_seqCmdBuff(0, buff, testContext);
        ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());

        if (disp < CMD_DISPATCHER_SEQUENCER_TABLE_SIZE) {
            // verify dispatch event
            ASSERT_EVENTS_SIZE(1);
            ASSERT_EVENTS_OpCodeDispatched_SIZE(1);
            ASSERT_EVENTS_OpCodeDispatched(0, getExpectedEventOpcode(testOpCode), 0);

            // verify sequence table entry
            CommandDispatcherImpl::SequenceTrackerEntry entry;
            ASSERT_EQ(this->m_impl.m_sequenceTracker.find(disp, entry), Fw::Success::SUCCESS);
            ASSERT_EQ(entry.opCode, testOpCode);
            ASSERT_EQ(entry.context, testContext);
            ASSERT_EQ(entry.callerPort, 0);

            // verify command received
            ASSERT_TRUE(this->m_cmdSendRcvd);
            ASSERT_EQ(this->m_cmdSendOpCode, testOpCode);
            ASSERT_EQ(disp, this->m_cmdSendCmdSeq);
            // check argument
            U32 checkVal;
            ASSERT_EQ(this->m_cmdSendArgs.deserializeTo(checkVal), Fw::FW_SERIALIZE_OK);
            ASSERT_EQ(checkVal, testCmdArg);
        } else {
            // the sequence tracker table is full; the behavior is selected by configure()
            if (executeWhenSequenceTableFull) {
                // verify the command was dispatched anyway, and that the overflow was still reported
                ASSERT_EVENTS_SIZE(2);
                ASSERT_EVENTS_OpCodeDispatched_SIZE(1);
                ASSERT_EVENTS_OpCodeDispatched(0, getExpectedEventOpcode(testOpCode), 0);
                ASSERT_EVENTS_TooManyCommands_SIZE(1);
                ASSERT_EVENTS_TooManyCommands(0, getExpectedEventOpcode(testOpCode));

                // verify the command reached the component
                ASSERT_TRUE(this->m_cmdSendRcvd);
                ASSERT_EQ(this->m_cmdSendOpCode, testOpCode);

                // verify the caller was told the command is running but cannot be tracked
                ASSERT_TRUE(this->m_seqStatusRcvd);
                ASSERT_EQ(this->m_seqStatusOpCode, testOpCode);
                ASSERT_EQ(this->m_seqStatusCmdSeq, testContext);
                ASSERT_EQ(this->m_seqStatusCmdResponse, Fw::CmdResponse::DISPATCHED_UNTRACKED);
            } else {
                // verify failed to find slot, and that the command was not dispatched
                ASSERT_EVENTS_SIZE(1);
                ASSERT_EVENTS_TooManyCommands_SIZE(1);
                ASSERT_EVENTS_TooManyCommands(0, getExpectedEventOpcode(testOpCode));
                ASSERT_EVENTS_OpCodeDispatched_SIZE(0);

                // verify the command never reached the component
                ASSERT_FALSE(this->m_cmdSendRcvd);

                // verify the caller was told the command failed
                ASSERT_TRUE(this->m_seqStatusRcvd);
                ASSERT_EQ(this->m_seqStatusOpCode, testOpCode);
                ASSERT_EQ(this->m_seqStatusCmdSeq, testContext);
                ASSERT_EQ(this->m_seqStatusCmdResponse, Fw::CmdResponse::EXECUTION_ERROR);
            }

            // in either case, the full table gained no new entry
            ASSERT_EQ(this->m_impl.m_sequenceTracker.getSize(), CMD_DISPATCHER_SEQUENCER_TABLE_SIZE);
        }
    }
}

void CommandDispatcherTester::runClearCommandTracking() {
    // verify sequence tracker table is empty
    ASSERT_EQ(this->m_impl.m_sequenceTracker.getSize(), 0);
    this->registerBuiltinCommands();

    // register our own command
    FwOpcodeType testOpCode = 0x50;
    U32 testContext = 13;

    this->clearEvents();
    this->invoke_to_compCmdReg(0, testOpCode);
    ASSERT_EQ(this->m_impl.m_entryTable.getSize(), 5);
    FwIndexType port;
    ASSERT_EQ(Fw::Success::SUCCESS, this->m_impl.m_entryTable.find(testOpCode, port));
    ASSERT_EQ(port, 0);

    // verify registration event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_OpCodeRegistered_SIZE(1);
    ASSERT_EVENTS_OpCodeRegistered(0, getExpectedEventOpcode(testOpCode), 0, 4);

    // dispatch a test command
    U32 testCmdArg = 100;
    this->clearEvents();
    Fw::ComBuffer buff;
    ASSERT_EQ(buff.serializeFrom(FwPacketDescriptorType(Fw::ComPacketType::FW_PACKET_COMMAND)), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buff.serializeFrom(testOpCode), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buff.serializeFrom(testCmdArg), Fw::FW_SERIALIZE_OK);

    this->invoke_to_seqCmdBuff(0, buff, testContext);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());

    // verify dispatch event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_OpCodeDispatched_SIZE(1);
    ASSERT_EVENTS_OpCodeDispatched(0, getExpectedEventOpcode(testOpCode), 0);

    // verify sequence table entry
    CommandDispatcherImpl::SequenceTrackerEntry entry;
    ASSERT_EQ(this->m_impl.m_sequenceTracker.find(0, entry), Fw::Success::SUCCESS);
    ASSERT_EQ(entry.opCode, testOpCode);
    ASSERT_EQ(entry.context, testContext);
    ASSERT_EQ(entry.callerPort, 0);

    // verify command received
    ASSERT_TRUE(this->m_cmdSendRcvd);
    ASSERT_EQ(this->m_cmdSendOpCode, testOpCode);
    ASSERT_EQ(0u, this->m_cmdSendCmdSeq);
    // check argument
    U32 checkVal;
    ASSERT_EQ(this->m_cmdSendArgs.deserializeTo(checkVal), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(checkVal, testCmdArg);
    this->clearEvents();

    // dispatch command to clear sequence tracker table

    buff.resetSer();
    ASSERT_EQ(buff.serializeFrom(FwPacketDescriptorType(Fw::ComPacketType::FW_PACKET_COMMAND)), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buff.serializeFrom(static_cast<FwOpcodeType>(CommandDispatcherImpl::OPCODE_CMD_CLEAR_TRACKING)),
              Fw::FW_SERIALIZE_OK);

    this->invoke_to_seqCmdBuff(0, buff, testContext);
    // send buffer to command dispatcher
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());

    // verify dispatch event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_OpCodeDispatched_SIZE(1);
    ASSERT_EVENTS_OpCodeDispatched(0, getExpectedEventOpcode(CommandDispatcherImpl::OPCODE_CMD_CLEAR_TRACKING), 1);

    // verify both the test command and CLEAR_TRACKING are tracked
    ASSERT_EQ(this->m_impl.m_sequenceTracker.getSize(), 2);
    this->m_seqStatusRcvd = false;

    // dispatch command from dispatcher to command handler
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());

    // verify the pending test command's caller was told its status was cleared
    ASSERT_TRUE(this->m_seqStatusRcvd);
    ASSERT_EQ(this->m_seqStatusOpCode, testOpCode);
    ASSERT_EQ(this->m_seqStatusCmdSeq, testContext);
    ASSERT_EQ(this->m_seqStatusCmdResponse, Fw::CmdResponse::CLEARED);
    ASSERT_EQ(this->m_seqStatusPortNum, 0);
    // verify only CLEAR_TRACKING's own entry remains
    ASSERT_EQ(this->m_impl.m_sequenceTracker.getSize(), 1);
    ASSERT_EQ(this->m_impl.m_sequenceTracker.find(1, entry), Fw::Success::SUCCESS);
    ASSERT_EQ(entry.opCode, CommandDispatcherImpl::OPCODE_CMD_CLEAR_TRACKING);

    // dispatch CLEAR_TRACKING's own completion status back to its caller
    this->m_seqStatusRcvd = false;
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    ASSERT_TRUE(this->m_seqStatusRcvd);
    ASSERT_EQ(this->m_seqStatusOpCode, CommandDispatcherImpl::OPCODE_CMD_CLEAR_TRACKING);
    ASSERT_EQ(this->m_seqStatusCmdSeq, testContext);
    ASSERT_EQ(this->m_seqStatusCmdResponse, Fw::CmdResponse::OK);
    // verify tracking table empty
    ASSERT_EQ(this->m_impl.m_sequenceTracker.getSize(), 0);

    // late completion of the cleared command must not produce a second status
    this->m_seqStatusRcvd = false;
    this->invoke_to_compCmdStat(0, testOpCode, this->m_cmdSendCmdSeq, Fw::CmdResponse::OK);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    ASSERT_FALSE(this->m_seqStatusRcvd);
}

void CommandDispatcherTester::overflowHookTask(void* ptr) {
    CommandDispatcherImpl* impl = static_cast<CommandDispatcherImpl*>(ptr);
    Fw::ComBuffer buff;
    for (U32 i = 0; i < CONCURRENT_OVERFLOW_DROPS_PER_TASK; i++) {
        impl->seqCmdBuff_overflowHook(0, buff, 0);
    }
}

void CommandDispatcherTester::runConcurrentQueueOverflow() {
    this->clearEvents();
    this->clearTlm();
    ASSERT_EQ(0u, this->m_impl.m_numCmdsDropped.load());

    // Saturate the CommandDroppedQueueOverflow throttle on this thread so the concurrent
    // hook invocations below exercise only the dropped-command counter
    const U32 throttleDrops = 5;
    Fw::ComBuffer buff;
    for (U32 i = 0; i < throttleDrops; i++) {
        this->m_impl.seqCmdBuff_overflowHook(0, buff, 0);
    }
    ASSERT_EVENTS_CommandDroppedQueueOverflow_SIZE(throttleDrops);

    // Drive the overflow hook from several caller threads at once
    Os::Task tasks[CONCURRENT_OVERFLOW_TASKS];
    for (U32 i = 0; i < CONCURRENT_OVERFLOW_TASKS; i++) {
        Os::Task::Arguments arguments(Fw::String("CmdDispOverflow"), CommandDispatcherTester::overflowHookTask,
                                      &this->m_impl);
        ASSERT_EQ(Os::Task::Status::OP_OK, tasks[i].start(arguments));
    }
    for (U32 i = 0; i < CONCURRENT_OVERFLOW_TASKS; i++) {
        ASSERT_EQ(Os::Task::Status::OP_OK, tasks[i].join());
    }

    // Every drop must be counted: no lost increments across threads
    const U32 expectedDrops = throttleDrops + CONCURRENT_OVERFLOW_TASKS * CONCURRENT_OVERFLOW_DROPS_PER_TASK;
    ASSERT_EQ(expectedDrops, this->m_impl.m_numCmdsDropped.load());

    // The dispatcher thread reports the same value in telemetry
    this->invoke_to_run(0, 0);
    this->dispatchCurrentMessages(this->m_impl);
    ASSERT_TLM_CommandsDropped_SIZE(1);
    ASSERT_TLM_CommandsDropped(0, expectedDrops);
}

void CommandDispatcherTester::runCommandQueueOverflow() {
    U8 testNumCmdsToSend = 19;

    // verify sequence tracker table is empty
    ASSERT_EQ(this->m_impl.m_sequenceTracker.getSize(), 0);
    this->registerBuiltinCommands();

    // register our own command
    FwOpcodeType testOpCode = 0x50;

    this->clearEvents();
    this->invoke_to_compCmdReg(0, 0x50);
    ASSERT_EQ(this->m_impl.m_entryTable.getSize(), 5);
    FwIndexType port;
    ASSERT_EQ(Fw::Success::SUCCESS, this->m_impl.m_entryTable.find(testOpCode, port));
    ASSERT_EQ(port, 0);

    // verify registration event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_OpCodeRegistered_SIZE(1);
    ASSERT_EVENTS_OpCodeRegistered(0, getExpectedEventOpcode(testOpCode), 0, 4);

    // Flood CmdDispatcher with a series of NOOP commands until the command queue overflows
    for (U8 numCmds = 1; numCmds <= testNumCmdsToSend; numCmds++) {
        // send NO_OP command
        this->m_seqStatusRcvd = false;
        Fw::ComBuffer buff;
        ASSERT_EQ(buff.serializeFrom(static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_COMMAND)),
                  Fw::FW_SERIALIZE_OK);
        ASSERT_EQ(buff.serializeFrom(static_cast<FwOpcodeType>(CommandDispatcherImpl::OPCODE_CMD_NO_OP)),
                  Fw::FW_SERIALIZE_OK);

        this->invoke_to_seqCmdBuff(0, buff, 12);
        ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    }
    this->dispatchCurrentMessages(this->m_impl);

    // Verify CommandsDropped Tlm channel incremented by 6, while the CommandDroppedQueueOverflow
    // event count incremented by 5. This verifies the CommandDroppedQueueOverflow is being
    // properly throttled.
    ASSERT_EVENTS_CommandDroppedQueueOverflow_SIZE(5);

    // Telemetry is emitted via the run call, thus no output is had before the call, and one value
    // is seen after the call.  This value is 6 as discussed above.
    ASSERT_TLM_CommandsDropped_SIZE(0);
    this->invoke_to_run(0, 0);
    this->dispatchCurrentMessages(this->m_impl);
    ASSERT_TLM_CommandsDropped_SIZE(1);
    ASSERT_TLM_CommandsDropped(0, 6);
}

void CommandDispatcherTester::runNonZeroPortDispatch() {
    // verify sequence tracker table is empty
    ASSERT_EQ(this->m_impl.m_sequenceTracker.getSize(), 0);
    this->registerBuiltinCommands();

    // register our own command via a nonzero port index
    FwOpcodeType testOpCode = 0x50;

    this->clearEvents();
    this->invoke_to_compCmdReg(2, testOpCode);
    ASSERT_EQ(this->m_impl.m_entryTable.getSize(), 5);
    FwIndexType port;
    ASSERT_EQ(Fw::Success::SUCCESS, this->m_impl.m_entryTable.find(testOpCode, port));
    ASSERT_EQ(port, 2);

    // verify registration event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_OpCodeRegistered_SIZE(1);
    ASSERT_EVENTS_OpCodeRegistered(0, getExpectedEventOpcode(testOpCode), 2, 4);

    // dispatch a test command via a nonzero port index
    U32 testCmdArg = 100;
    U32 testContext = 110;
    this->clearEvents();
    this->m_cmdSendRcvd = false;
    Fw::ComBuffer buff;
    ASSERT_EQ(buff.serializeFrom(FwPacketDescriptorType(Fw::ComPacketType::FW_PACKET_COMMAND)), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buff.serializeFrom(testOpCode), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buff.serializeFrom(testCmdArg), Fw::FW_SERIALIZE_OK);

    this->invoke_to_seqCmdBuff(2, buff, testContext);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());

    // verify dispatch event
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_OpCodeDispatched_SIZE(1);
    ASSERT_EVENTS_OpCodeDispatched(0, getExpectedEventOpcode(testOpCode), 2);

    // verify sequence table entry tracks the nonzero caller port
    CommandDispatcherImpl::SequenceTrackerEntry entry;
    ASSERT_EQ(this->m_impl.m_sequenceTracker.find(0, entry), Fw::Success::SUCCESS);
    ASSERT_EQ(entry.opCode, testOpCode);
    ASSERT_EQ(entry.callerPort, 2);

    // verify command received on the nonzero dispatch port
    ASSERT_TRUE(this->m_cmdSendRcvd);
    ASSERT_EQ(this->m_cmdSendOpCode, testOpCode);
    ASSERT_EQ(this->m_cmdSendCmdSeq, 0);
    ASSERT_EQ(this->m_cmdSendPortNum, 2);
    U32 checkVal;
    ASSERT_EQ(this->m_cmdSendArgs.deserializeTo(checkVal), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(checkVal, testCmdArg);

    this->clearEvents();
    this->m_seqStatusRcvd = false;
    // perform command response
    this->invoke_to_compCmdStat(0, testOpCode, this->m_cmdSendCmdSeq, Fw::CmdResponse::OK);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());

    // Verify status passed back to the nonzero caller port
    ASSERT_TRUE(this->m_seqStatusRcvd);
    ASSERT_EQ(this->m_seqStatusOpCode, testOpCode);
    ASSERT_EQ(this->m_seqStatusCmdSeq, testContext);
    ASSERT_EQ(this->m_seqStatusCmdResponse, Fw::CmdResponse::OK);
    ASSERT_EQ(this->m_seqStatusPortNum, 2);
}

void CommandDispatcherTester::from_pingOut_handler(const FwIndexType portNum, /*!< The port number*/
                                                   U32 key                    /*!< Value to return to pinger*/
) {
    this->m_pingRcvd = true;
    this->m_pingKey = key;
}

FwOpcodeType CommandDispatcherTester::fillDispatchTable() {
    const FwOpcodeType firstOpCode = 0x50;
    FwOpcodeType opCode = firstOpCode;
    this->registerBuiltinCommands();
    const FwSizeType builtin = this->m_impl.m_entryTable.getSize();
    for (FwSizeType slot = builtin; slot < CMD_DISPATCHER_DISPATCH_TABLE_SIZE; slot++) {
        opCode = firstOpCode + static_cast<FwOpcodeType>(slot - builtin);
        // the histories hold only the latest registration
        this->clearHistory();
        this->invoke_to_compCmdReg(0, opCode);
    }
    EXPECT_EQ(this->m_impl.m_entryTable.getSize(), CMD_DISPATCHER_DISPATCH_TABLE_SIZE);
    return opCode;
}

void CommandDispatcherTester::runDispatchTableLimit() {
    const FwOpcodeType lastOpCode = this->fillDispatchTable();

    // the last registration went into the last slot
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_OpCodeRegistered_SIZE(1);
    ASSERT_EVENTS_OpCodeRegistered(0, getExpectedEventOpcode(lastOpCode), 0, CMD_DISPATCHER_DISPATCH_TABLE_SIZE - 1);

    // the opcode in the last slot dispatches
    Fw::ComBuffer buff;
    ASSERT_EQ(buff.serializeFrom(static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_COMMAND)),
              Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buff.serializeFrom(lastOpCode), Fw::FW_SERIALIZE_OK);
    this->clearEvents();
    this->m_cmdSendRcvd = false;
    this->invoke_to_seqCmdBuff(0, buff, 12);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    ASSERT_TRUE(this->m_cmdSendRcvd);
    ASSERT_EQ(this->m_cmdSendOpCode, lastOpCode);
    ASSERT_EQ(this->m_cmdSendPortNum, 0);
    ASSERT_EVENTS_OpCodeDispatched_SIZE(1);
    ASSERT_EVENTS_OpCodeDispatched(0, getExpectedEventOpcode(lastOpCode), 0);
}

void CommandDispatcherTester::runDispatchTableOverflow() {
    const FwOpcodeType lastOpCode = this->fillDispatchTable();
    const FwOpcodeType rejectedOpCode = lastOpCode + 1;

    // one registration more than the table holds is rejected with a warning
    this->clearEvents();
    this->invoke_to_compCmdReg(0, rejectedOpCode);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_DispatchTableFull_SIZE(1);
    ASSERT_EVENTS_DispatchTableFull(0, getExpectedEventOpcode(rejectedOpCode), 0);
    ASSERT_EQ(this->m_impl.m_entryTable.getSize(), CMD_DISPATCHER_DISPATCH_TABLE_SIZE);
    FwIndexType port;
    ASSERT_EQ(Fw::Success::FAILURE, this->m_impl.m_entryTable.find(rejectedOpCode, port));

    // the rejected opcode does not dispatch
    Fw::ComBuffer buff;
    ASSERT_EQ(buff.serializeFrom(static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_COMMAND)),
              Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buff.serializeFrom(rejectedOpCode), Fw::FW_SERIALIZE_OK);
    this->clearEvents();
    this->m_cmdSendRcvd = false;
    this->invoke_to_seqCmdBuff(0, buff, 12);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    ASSERT_FALSE(this->m_cmdSendRcvd);
    ASSERT_EVENTS_InvalidCommand_SIZE(1);
    ASSERT_EVENTS_InvalidCommand(0, getExpectedEventOpcode(rejectedOpCode));

    // an opcode registered before the rejection still dispatches
    buff.resetSer();
    ASSERT_EQ(buff.serializeFrom(static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_COMMAND)),
              Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buff.serializeFrom(lastOpCode), Fw::FW_SERIALIZE_OK);
    this->invoke_to_seqCmdBuff(0, buff, 12);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    ASSERT_TRUE(this->m_cmdSendRcvd);
    ASSERT_EQ(this->m_cmdSendOpCode, lastOpCode);

    // with the table full, a registration on a second port still reports the conflict
    this->clearEvents();
    this->invoke_to_compCmdReg(2, lastOpCode);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_OpCodeRegistrationConflict_SIZE(1);
    ASSERT_EVENTS_OpCodeRegistrationConflict(0, getExpectedEventOpcode(lastOpCode), 2, 0);
    ASSERT_EQ(this->m_impl.m_entryTable.getSize(), CMD_DISPATCHER_DISPATCH_TABLE_SIZE);
}

void CommandDispatcherTester::runRegistrationConflict() {
    this->registerBuiltinCommands();
    const FwOpcodeType testOpCode = 0x50;
    this->invoke_to_compCmdReg(0, testOpCode);
    const FwSizeType registered = this->m_impl.m_entryTable.getSize();

    // registering the opcode on a different port is rejected with a warning
    this->clearEvents();
    this->invoke_to_compCmdReg(2, testOpCode);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_OpCodeRegistrationConflict_SIZE(1);
    ASSERT_EVENTS_OpCodeRegistrationConflict(0, getExpectedEventOpcode(testOpCode), 2, 0);

    // the existing registration is kept
    ASSERT_EQ(this->m_impl.m_entryTable.getSize(), registered);
    FwIndexType port;
    ASSERT_EQ(Fw::Success::SUCCESS, this->m_impl.m_entryTable.find(testOpCode, port));
    ASSERT_EQ(port, 0);

    // the opcode still dispatches to the port it was first registered on
    Fw::ComBuffer buff;
    ASSERT_EQ(buff.serializeFrom(static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_COMMAND)),
              Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buff.serializeFrom(testOpCode), Fw::FW_SERIALIZE_OK);
    this->clearEvents();
    this->m_cmdSendRcvd = false;
    this->invoke_to_seqCmdBuff(0, buff, 12);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    ASSERT_TRUE(this->m_cmdSendRcvd);
    ASSERT_EQ(this->m_cmdSendOpCode, testOpCode);
    ASSERT_EQ(this->m_cmdSendPortNum, 0);

    // and its completion is reported to the command source
    this->m_seqStatusRcvd = false;
    this->invoke_to_compCmdStat(0, testOpCode, this->m_cmdSendCmdSeq, Fw::CmdResponse::OK);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    ASSERT_TRUE(this->m_seqStatusRcvd);
    ASSERT_EQ(this->m_seqStatusOpCode, testOpCode);
    ASSERT_EQ(this->m_seqStatusCmdResponse, Fw::CmdResponse::OK);
}

void CommandDispatcherTester::runCommandStatusQueueOverflow() {
    this->registerBuiltinCommands();
    const FwOpcodeType testOpCode = 0x50;
    this->invoke_to_compCmdReg(0, testOpCode);

    // dispatch a command so one entry is pending
    Fw::ComBuffer buff;
    ASSERT_EQ(buff.serializeFrom(static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_COMMAND)),
              Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buff.serializeFrom(testOpCode), Fw::FW_SERIALIZE_OK);
    this->m_cmdSendRcvd = false;
    this->invoke_to_seqCmdBuff(0, buff, 12);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    ASSERT_TRUE(this->m_cmdSendRcvd);
    const U32 pendingSeq = this->m_cmdSendCmdSeq;
    ASSERT_EQ(this->m_impl.m_sequenceTracker.getSize(), 1);

    // fill the message queue with statuses for a sequence number that is not pending
    const U32 untrackedSeq = pendingSeq + 1;
    this->clearEvents();
    while (this->m_impl.m_queue.getMessagesAvailable() < this->m_impl.m_queue.getDepth()) {
        this->invoke_to_compCmdStat(0, testOpCode, untrackedSeq, Fw::CmdResponse::OK);
    }
    ASSERT_EVENTS_SIZE(0);

    // statuses arriving on the full queue are dropped with a throttled warning
    const U32 throttle = CommandDispatcherImpl::EVENTID_COMMANDSTATUSDROPPEDQUEUEOVERFLOW_THROTTLE;
    for (U32 drop = 0; drop <= throttle; drop++) {
        this->invoke_to_compCmdStat(0, testOpCode, pendingSeq, Fw::CmdResponse::OK);
    }
    ASSERT_EVENTS_SIZE(throttle);
    ASSERT_EVENTS_CommandStatusDroppedQueueOverflow_SIZE(throttle);
    ASSERT_EVENTS_CommandStatusDroppedQueueOverflow(0, getExpectedEventOpcode(testOpCode), pendingSeq);

    // a drop inside the throttle interval is still not reported
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 59, 0));
    this->clearEvents();
    this->invoke_to_compCmdStat(0, testOpCode, pendingSeq, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(0);

    // once the throttle interval has passed, a further drop is reported again
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 60, 0));
    this->invoke_to_compCmdStat(0, testOpCode, pendingSeq, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CommandStatusDroppedQueueOverflow_SIZE(1);

    // the dropped status was not processed: the command is still pending and its source was not told
    this->m_seqStatusRcvd = false;
    this->dispatchCurrentMessages(this->m_impl);
    ASSERT_FALSE(this->m_seqStatusRcvd);
    ASSERT_EQ(this->m_impl.m_sequenceTracker.getSize(), 1);

    // a status delivered once the queue has room completes the command
    this->invoke_to_compCmdStat(0, testOpCode, pendingSeq, Fw::CmdResponse::OK);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    ASSERT_TRUE(this->m_seqStatusRcvd);
    ASSERT_EQ(this->m_seqStatusOpCode, testOpCode);
    ASSERT_EQ(this->m_impl.m_sequenceTracker.getSize(), 0);
}

void CommandDispatcherTester::runPing() {
    const U32 key = 0x1234ABCD;
    this->m_pingRcvd = false;
    this->invoke_to_pingIn(0, key);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    ASSERT_TRUE(this->m_pingRcvd);
    ASSERT_EQ(this->m_pingKey, key);
}

void CommandDispatcherTester::runRunQueueOverflow() {
    this->registerBuiltinCommands();

    // Fill the message queue so the run call cannot queue its internal message
    Fw::ComBuffer buff;
    ASSERT_EQ(buff.serializeFrom(static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_COMMAND)),
              Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(buff.serializeFrom(static_cast<FwOpcodeType>(CommandDispatcherImpl::OPCODE_CMD_NO_OP)),
              Fw::FW_SERIALIZE_OK);
    this->clearEvents();
    while (this->eventHistory_CommandDroppedQueueOverflow->size() == 0) {
        this->invoke_to_seqCmdBuff(0, buff, 12);
    }

    // The dropped run leaves the latch clear and emits no telemetry
    this->invoke_to_run(0, 0);
    ASSERT_FALSE(this->m_impl.m_runQueued);
    // drain the queue, including the messages the queued commands produce
    while (this->m_impl.m_queue.getMessagesAvailable() > 0) {
        ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->m_impl.doDispatch());
    }
    ASSERT_TLM_SIZE(0);

    // so the next run call queues and emits telemetry
    this->invoke_to_run(0, 0);
    ASSERT_TRUE(this->m_impl.m_runQueued);
    this->dispatchCurrentMessages(this->m_impl);
    ASSERT_FALSE(this->m_impl.m_runQueued);
    ASSERT_TLM_CommandsDropped_SIZE(1);
    ASSERT_TLM_CommandsDropped(0, 1);
}

}  // namespace Svc
