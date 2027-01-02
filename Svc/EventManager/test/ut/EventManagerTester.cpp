/*
 * EventManagerTester.cpp
 *
 *  Created on: Mar 18, 2015
 *      Author: tcanham
 */

#include <gtest/gtest.h>
#include <Fw/Com/ComBuffer.hpp>
#include <Fw/Com/ComPacket.hpp>
#include <Fw/Test/UnitTest.hpp>
#include <Os/IntervalTimer.hpp>
#include <Svc/EventManager/test/ut/EventManagerTester.hpp>

#include <cstdio>

namespace Svc {

typedef EventManager_Enabled Enabled;
typedef EventManager_FilterSeverity FilterSeverity;

EventManagerTester::EventManagerTester(Svc::EventManager& inst)
    : Svc::EventManagerGTestBase("testerbase", 100),
      m_impl(inst),
      m_receivedPacket(false),
      m_receivedFatalEvent(false),
      m_receivedFatalEventWithArgs(false) {}

EventManagerTester::~EventManagerTester() {
    this->m_impl.deinit();
}

void EventManagerTester::from_PktSend_handler(const FwIndexType portNum,  //!< The port number
                                              Fw::ComBuffer& data,        //!< Buffer containing packet data
                                              U32 context                 //!< context; not used
) {
    this->m_sentPacket = data;
    this->m_receivedPacket = true;
    this->pushFromPortEntry_PktSend(data, context);
    this->m_rulesPackets.push_back(data);
}

void EventManagerTester::from_FatalAnnounce_handler(const FwIndexType portNum,  //!< The port number
                                                    FwEventIdType Id            //!< The ID of the FATAL event
) {
    this->m_receivedFatalEvent = true;
    this->m_fatalID = Id;
    this->pushFromPortEntry_FatalAnnounce(Id);
}

void EventManagerTester::from_FatalAnnounceWithArgs_handler(
    const FwIndexType portNum,  //!< The port number
    FwEventIdType Id,           //!< The ID of the FATAL event
    const Fw::LogBuffer& args   //!< Serialized arguments of the FATAL event
) {
    this->m_receivedFatalEventWithArgs = true;
    this->m_fatalID = Id;
    this->m_fatalArgs = args;
}

void EventManagerTester::runEventNominal() {
    REQUIREMENT("AL-001");

    this->writeEvent(29, Fw::LogSeverity::WARNING_HI, 10);
}

void EventManagerTester::runWithFilters(Fw::LogSeverity filter) {
    REQUIREMENT("AL-002");

    Fw::LogBuffer buff;
    U32 val = 10;
    FwEventIdType id = 29;

    Fw::SerializeStatus stat = buff.serializeFrom(val);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat);
    Fw::Time timeTag(TimeBase::TB_NONE, 0, 0);
    U32 cmdSeq = 21;

    // enable report filter
    this->clearHistory();
    FilterSeverity reportFilterLevel = FilterSeverity::WARNING_HI;

    switch (filter.e) {
        case Fw::LogSeverity::WARNING_HI:
            reportFilterLevel = FilterSeverity::WARNING_HI;
            break;
        case Fw::LogSeverity::WARNING_LO:
            reportFilterLevel = FilterSeverity::WARNING_LO;
            break;
        case Fw::LogSeverity::COMMAND:
            reportFilterLevel = FilterSeverity::COMMAND;
            break;
        case Fw::LogSeverity::ACTIVITY_HI:
            reportFilterLevel = FilterSeverity::ACTIVITY_HI;
            break;
        case Fw::LogSeverity::ACTIVITY_LO:
            reportFilterLevel = FilterSeverity::ACTIVITY_LO;
            break;
        case Fw::LogSeverity::DIAGNOSTIC:
            reportFilterLevel = FilterSeverity::DIAGNOSTIC;
            break;
        default:
            ASSERT_TRUE(false);
            break;
    }

    this->clearHistory();
    this->sendCmd_SET_EVENT_FILTER(0, cmdSeq, reportFilterLevel, Enabled::ENABLED);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, EventManager::OPCODE_SET_EVENT_FILTER, cmdSeq, Fw::CmdResponse::OK);

    this->m_receivedPacket = false;

    this->invoke_to_LogRecv(0, id, timeTag, filter, buff);

    // should not have received packet
    ASSERT_FALSE(this->m_receivedPacket);
    // dispatch message
    this->m_impl.doDispatch();
    // should have received packet
    ASSERT_TRUE(this->m_receivedPacket);
    // verify contents
    // first piece should be log packet descriptor
    FwPacketDescriptorType desc;
    stat = this->m_sentPacket.deserializeTo(desc);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat);
    ASSERT_EQ(desc, static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_LOG));
    // next piece should be event ID
    FwEventIdType sentId;
    stat = this->m_sentPacket.deserializeTo(sentId);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat);
    ASSERT_EQ(sentId, id);
    // next piece is time tag
    Fw::Time recTimeTag(TimeBase::TB_NONE, 0, 0);
    stat = this->m_sentPacket.deserializeTo(recTimeTag);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat);
    ASSERT_TRUE(timeTag == recTimeTag);
    // next piece is event argument
    U32 readVal;
    stat = this->m_sentPacket.deserializeTo(readVal);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat);
    ASSERT_EQ(readVal, val);
    // packet should be empty
    ASSERT_EQ(this->m_sentPacket.getDeserializeSizeLeft(), 0u);

    // Disable severity filter
    this->clearHistory();
    this->sendCmd_SET_EVENT_FILTER(0, cmdSeq, reportFilterLevel, Enabled::DISABLED);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, EventManager::OPCODE_SET_EVENT_FILTER, cmdSeq, Fw::CmdResponse::OK);

    this->m_receivedPacket = false;

    this->invoke_to_LogRecv(0, id, timeTag, filter, buff);

    // should not have received packet - all we can check since no message is dispatched.
    ASSERT_FALSE(this->m_receivedPacket);
}

void EventManagerTester::runFilterInvalidCommands() {
    U32 cmdSeq = 21;
    this->clearHistory();
    FilterSeverity reportFilterLevel = FilterSeverity::WARNING_HI;
    Enabled filterEnabled;
    filterEnabled.setSerializeValue(10);
    this->sendCmd_SET_EVENT_FILTER(0, cmdSeq, reportFilterLevel, filterEnabled);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, EventManager::OPCODE_SET_EVENT_FILTER, cmdSeq, Fw::CmdResponse::FORMAT_ERROR);
    this->clearHistory();
    reportFilterLevel = FilterSeverity::WARNING_HI;
    filterEnabled.setSerializeValue(-2);
    this->sendCmd_SET_EVENT_FILTER(0, cmdSeq, reportFilterLevel, filterEnabled);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, EventManager::OPCODE_SET_EVENT_FILTER, cmdSeq, Fw::CmdResponse::FORMAT_ERROR);
    FilterSeverity eventLevel;
    this->clearHistory();
    Enabled reportEnable = Enabled::ENABLED;
    eventLevel.setSerializeValue(-1);
    this->sendCmd_SET_EVENT_FILTER(0, cmdSeq, eventLevel, reportEnable);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, EventManager::OPCODE_SET_EVENT_FILTER, cmdSeq, Fw::CmdResponse::FORMAT_ERROR);

    this->clearHistory();

    reportEnable = Enabled::ENABLED;
    eventLevel.setSerializeValue(100);
    this->sendCmd_SET_EVENT_FILTER(0, cmdSeq, eventLevel, reportEnable);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, EventManager::OPCODE_SET_EVENT_FILTER, cmdSeq, Fw::CmdResponse::FORMAT_ERROR);
}

void EventManagerTester::runInvalidSeverity() {
    REQUIREMENT("AL-001");

    Fw::LogBuffer buff;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buff.serializeFrom(static_cast<U32>(10)));
    Fw::Time timeTag(TimeBase::TB_NONE, 1, 2);

    // Zero is below the first severity of the enumeration
    Fw::LogSeverity invalid;
    invalid.e = static_cast<Fw::LogSeverity::T>(0);
    ASSERT_FALSE(invalid.isValid());

    this->m_receivedPacket = false;
    this->m_receivedFatalEvent = false;
    this->invoke_to_LogRecv(0, 29, timeTag, invalid, buff);

    // The event is dropped: nothing is queued, sent or announced
    ASSERT_EQ(0, this->m_impl.m_queue.getMessagesAvailable());
    ASSERT_FALSE(this->m_receivedPacket);
    ASSERT_FALSE(this->m_receivedFatalEvent);

    // The first valid severity is still accepted
    this->writeEvent(29, Fw::LogSeverity::FATAL, 10);
}

void EventManagerTester::runFilterEventNominal() {
    for (Fw::LogSeverity::t sev = Fw::LogSeverity::WARNING_HI; sev <= Fw::LogSeverity::DIAGNOSTIC;
         sev = static_cast<Fw::LogSeverity::t>(sev + 1)) {
        this->runWithFilters(sev);
    }
}

void EventManagerTester::runFilterIdNominal() {
    U32 cmdSeq = 21;

    // for a set of IDs, fill filter

    REQUIREMENT("AL-003");

    for (FwSizeType filterID = 1; filterID <= TELEM_ID_FILTER_SIZE; filterID++) {
        this->clearHistory();
        this->clearEvents();
        this->sendCmd_SET_ID_FILTER(0, cmdSeq, filterID, Enabled::ENABLED);
        // dispatch message
        this->m_impl.doDispatch();
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, EventManager::OPCODE_SET_ID_FILTER, cmdSeq, Fw::CmdResponse::OK);
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_ID_FILTER_ENABLED_SIZE(1);
        ASSERT_EVENTS_ID_FILTER_ENABLED(0, filterID);
        // send it again, to verify it will accept a second add
        this->clearHistory();
        this->clearEvents();
        this->sendCmd_SET_ID_FILTER(0, cmdSeq, filterID, Enabled::ENABLED);
        // dispatch message
        this->m_impl.doDispatch();
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, EventManager::OPCODE_SET_ID_FILTER, cmdSeq, Fw::CmdResponse::OK);
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_ID_FILTER_ENABLED_SIZE(1);
        ASSERT_EVENTS_ID_FILTER_ENABLED(0, filterID);
    }

    // Try to send the IDs that are filtered
    for (FwSizeType filterID = 1; filterID <= TELEM_ID_FILTER_SIZE; filterID++) {
        this->clearHistory();
        this->clearEvents();

        Fw::LogBuffer buff;
        U32 val = 10;
        FwEventIdType id = filterID;

        Fw::SerializeStatus stat = buff.serializeFrom(val);
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat);
        Fw::Time timeTag(TimeBase::TB_NONE, 0, 0);

        this->m_receivedPacket = false;

        this->invoke_to_LogRecv(0, id, timeTag, Fw::LogSeverity::ACTIVITY_HI, buff);

        // should not get a packet
        ASSERT_FALSE(this->m_receivedPacket);
    }

    // send one of the IDs as a FATAL, it should not be filtered event thought the ID is in the filter
    this->clearHistory();
    this->clearEvents();

    Fw::LogBuffer buff;
    U32 val = 10;
    FwEventIdType id = 1;

    Fw::SerializeStatus stat = buff.serializeFrom(val);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat);
    Fw::Time timeTag(TimeBase::TB_NONE, 0, 0);

    this->m_receivedPacket = false;

    this->invoke_to_LogRecv(0, id, timeTag, Fw::LogSeverity::FATAL, buff);
    this->m_impl.doDispatch();

    // should get a packet anyway
    ASSERT_TRUE(this->m_receivedPacket);

    // Try to add to the full filter. It should be rejected
    this->clearHistory();
    this->clearEvents();
    this->sendCmd_SET_ID_FILTER(0, cmdSeq, TELEM_ID_FILTER_SIZE + 1, Enabled::ENABLED);
    // dispatch message
    this->m_impl.doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, EventManager::OPCODE_SET_ID_FILTER, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_ID_FILTER_LIST_FULL_SIZE(1);
    ASSERT_EVENTS_ID_FILTER_LIST_FULL(0, TELEM_ID_FILTER_SIZE + 1);

    // Now clear them

    for (FwSizeType filterID = 1; filterID <= TELEM_ID_FILTER_SIZE; filterID++) {
        this->clearHistory();
        this->clearEvents();
        this->sendCmd_SET_ID_FILTER(0, cmdSeq, filterID, Enabled::DISABLED);
        // dispatch message
        this->m_impl.doDispatch();
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, EventManager::OPCODE_SET_ID_FILTER, cmdSeq, Fw::CmdResponse::OK);
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_ID_FILTER_REMOVED_SIZE(1);
        ASSERT_EVENTS_ID_FILTER_REMOVED(0, filterID);
    }

    // Try to clear one that doesn't exist

    this->clearHistory();
    this->clearEvents();
    this->sendCmd_SET_ID_FILTER(0, cmdSeq, 10, Enabled::DISABLED);
    // dispatch message
    this->m_impl.doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, EventManager::OPCODE_SET_ID_FILTER, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_ID_FILTER_NOT_FOUND_SIZE(1);
    ASSERT_EVENTS_ID_FILTER_NOT_FOUND(0, 10);

    // Send an invalid argument
    this->clearHistory();
    this->clearEvents();
    Enabled idEnabled;
    idEnabled.setSerializeValue(10);
    this->sendCmd_SET_ID_FILTER(0, cmdSeq, 10, idEnabled);
    // dispatch message
    this->m_impl.doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, EventManager::OPCODE_SET_ID_FILTER, cmdSeq, Fw::CmdResponse::FORMAT_ERROR);
    ASSERT_EVENTS_SIZE(0);
}

void EventManagerTester::runFilterDump() {
    U32 cmdSeq = 21;
    // set random set of filters

    this->sendCmd_SET_EVENT_FILTER(0, 0, FilterSeverity::WARNING_HI, Enabled::ENABLED);
    this->sendCmd_SET_EVENT_FILTER(0, 0, FilterSeverity::WARNING_LO, Enabled::DISABLED);
    this->sendCmd_SET_EVENT_FILTER(0, 0, FilterSeverity::COMMAND, Enabled::ENABLED);
    this->sendCmd_SET_EVENT_FILTER(0, 0, FilterSeverity::ACTIVITY_HI, Enabled::DISABLED);
    this->sendCmd_SET_EVENT_FILTER(0, 0, FilterSeverity::ACTIVITY_LO, Enabled::ENABLED);
    this->sendCmd_SET_EVENT_FILTER(0, 0, FilterSeverity::DIAGNOSTIC, Enabled::ENABLED);

    this->sendCmd_SET_ID_FILTER(0, cmdSeq, 4, Enabled::ENABLED);
    // dispatch message
    this->m_impl.doDispatch();

    this->sendCmd_SET_ID_FILTER(0, cmdSeq, 13, Enabled::ENABLED);
    // dispatch message
    this->m_impl.doDispatch();

    this->sendCmd_SET_ID_FILTER(0, cmdSeq, 4000, Enabled::ENABLED);
    // dispatch message
    this->m_impl.doDispatch();

    // send command to dump the filters

    this->clearHistory();
    this->clearEvents();
    this->sendCmd_DUMP_FILTER_STATE(0, cmdSeq);
    // dispatch message
    this->m_impl.doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, EventManager::OPCODE_DUMP_FILTER_STATE, cmdSeq, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(6 + 3);
    ASSERT_EVENTS_SEVERITY_FILTER_STATE_SIZE(6);
    ASSERT_EVENTS_SEVERITY_FILTER_STATE(0, FilterSeverity::WARNING_HI, true);
    ASSERT_EVENTS_SEVERITY_FILTER_STATE(1, FilterSeverity::WARNING_LO, false);
    ASSERT_EVENTS_SEVERITY_FILTER_STATE(2, FilterSeverity::COMMAND, true);
    ASSERT_EVENTS_SEVERITY_FILTER_STATE(3, FilterSeverity::ACTIVITY_HI, false);
    ASSERT_EVENTS_SEVERITY_FILTER_STATE(4, FilterSeverity::ACTIVITY_LO, true);
    ASSERT_EVENTS_SEVERITY_FILTER_STATE(5, FilterSeverity::DIAGNOSTIC, true);
}

void EventManagerTester::runEventFatal(bool withArgs) {
    Fw::LogBuffer buff;
    U32 val = 10;
    FwEventIdType id = 29;
    U32 cmdSeq = 21;
    REQUIREMENT("AL-004");

    Fw::SerializeStatus stat = buff.serializeFrom(val);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat);
    Fw::Time timeTag(TimeBase::TB_NONE, 0, 0);

    this->m_receivedPacket = false;

    this->invoke_to_LogRecv(0, id, timeTag, Fw::LogSeverity::FATAL, buff);

    // should not have received packet
    ASSERT_FALSE(this->m_receivedPacket);
    // should have seen exactly one of the FATAL announce ports
    ASSERT_EQ(this->m_receivedFatalEventWithArgs, withArgs);
    ASSERT_EQ(this->m_receivedFatalEvent, not withArgs);
    ASSERT_EQ(this->m_fatalID, id);
    if (withArgs) {
        ASSERT_EQ(this->m_fatalArgs, buff);
    }
    // dispatch message
    this->m_impl.doDispatch();
    // should have received packet
    ASSERT_TRUE(this->m_receivedPacket);
    // verify contents
    // first piece should be log packet descriptor
    FwPacketDescriptorType desc;
    stat = this->m_sentPacket.deserializeTo(desc);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat);
    ASSERT_EQ(desc, static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_LOG));
    // next piece should be event ID
    FwEventIdType sentId;
    stat = this->m_sentPacket.deserializeTo(sentId);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat);
    ASSERT_EQ(sentId, id);
    // next piece is time tag
    Fw::Time recTimeTag(TimeBase::TB_NONE, 0, 0);
    stat = this->m_sentPacket.deserializeTo(recTimeTag);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat);
    ASSERT_TRUE(timeTag == recTimeTag);
    // next piece is event argument
    U32 readVal;
    stat = this->m_sentPacket.deserializeTo(readVal);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat);
    ASSERT_EQ(readVal, val);
    // packet should be empty
    ASSERT_EQ(this->m_sentPacket.getDeserializeSizeLeft(), 0u);
    // Turn on all filters and make sure FATAL still gets through

    this->clearHistory();
    this->clearEvents();
    this->sendCmd_SET_EVENT_FILTER(0, cmdSeq, FilterSeverity::WARNING_HI, Enabled::DISABLED);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, EventManager::OPCODE_SET_EVENT_FILTER, cmdSeq, Fw::CmdResponse::OK);

    this->sendCmd_SET_EVENT_FILTER(0, cmdSeq, FilterSeverity::WARNING_LO, Enabled::DISABLED);
    this->sendCmd_SET_EVENT_FILTER(0, cmdSeq, FilterSeverity::COMMAND, Enabled::DISABLED);
    this->sendCmd_SET_EVENT_FILTER(0, cmdSeq, FilterSeverity::ACTIVITY_HI, Enabled::DISABLED);
    this->sendCmd_SET_EVENT_FILTER(0, cmdSeq, FilterSeverity::ACTIVITY_LO, Enabled::DISABLED);
    this->sendCmd_SET_EVENT_FILTER(0, cmdSeq, FilterSeverity::DIAGNOSTIC, Enabled::DISABLED);

    this->m_receivedPacket = false;

    this->invoke_to_LogRecv(0, id, timeTag, Fw::LogSeverity::FATAL, buff);

    // should not have received packet
    ASSERT_FALSE(this->m_receivedPacket);
    // dispatch message
    this->m_impl.doDispatch();
    // should have received packet
    ASSERT_TRUE(this->m_receivedPacket);
    // verify contents
    // first piece should be log packet descriptor
    stat = this->m_sentPacket.deserializeTo(desc);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat);
    ASSERT_EQ(desc, static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_LOG));
    // next piece should be event ID
    stat = this->m_sentPacket.deserializeTo(sentId);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat);
    ASSERT_EQ(sentId, id);
    // next piece is time tag
    stat = this->m_sentPacket.deserializeTo(recTimeTag);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat);
    ASSERT_TRUE(timeTag == recTimeTag);
    // next piece is event argument
    stat = this->m_sentPacket.deserializeTo(readVal);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat);
    ASSERT_EQ(readVal, val);
    // packet should be empty
    ASSERT_EQ(this->m_sentPacket.getDeserializeSizeLeft(), 0u);

    // turn off filters

    this->sendCmd_SET_EVENT_FILTER(0, cmdSeq, FilterSeverity::WARNING_HI, Enabled::ENABLED);
    this->sendCmd_SET_EVENT_FILTER(0, cmdSeq, FilterSeverity::WARNING_LO, Enabled::ENABLED);
    this->sendCmd_SET_EVENT_FILTER(0, cmdSeq, FilterSeverity::COMMAND, Enabled::ENABLED);
    this->sendCmd_SET_EVENT_FILTER(0, cmdSeq, FilterSeverity::ACTIVITY_HI, Enabled::ENABLED);
    this->sendCmd_SET_EVENT_FILTER(0, cmdSeq, FilterSeverity::ACTIVITY_LO, Enabled::ENABLED);
    this->sendCmd_SET_EVENT_FILTER(0, cmdSeq, FilterSeverity::DIAGNOSTIC, Enabled::ENABLED);
}

void EventManagerTester::runDroppedTelemetry() {
    this->clearHistory();

    // verify baseline: no drops yet
    this->invoke_to_run(0, 0);
    this->m_impl.doDispatch();
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_EventsDropped_SIZE(1);
    ASSERT_TLM_EventsDropped(0, 0);

    // fill the queue (size 10) without dispatching to cause drops
    Fw::LogBuffer buff;
    Fw::SerializeStatus stat = buff.serializeFrom(static_cast<U32>(0));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat);
    Fw::Time timeTag(TimeBase::TB_NONE, 0, 0);

    const FwSizeType queueDepth = 10;
    for (FwSizeType i = 0; i < queueDepth; i++) {
        this->invoke_to_LogRecv(0, static_cast<FwEventIdType>(i), timeTag, Fw::LogSeverity::ACTIVITY_HI, buff);
    }
    // queue is now full; next events will be dropped
    const FwSizeType numDropped = 3;
    for (FwSizeType i = 0; i < numDropped; i++) {
        this->invoke_to_LogRecv(0, static_cast<FwEventIdType>(100 + i), timeTag, Fw::LogSeverity::ACTIVITY_HI, buff);
    }

    // drain the queue
    for (FwSizeType i = 0; i < queueDepth; i++) {
        this->m_impl.doDispatch();
    }

    // invoke run to emit telemetry and dispatch it
    this->clearTlm();
    this->invoke_to_run(0, 0);
    this->m_impl.doDispatch();

    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_EventsDropped_SIZE(1);
    ASSERT_TLM_EventsDropped(0, numDropped);
}

void EventManagerTester::writeEvent(FwEventIdType id, Fw::LogSeverity severity, U32 value) {
    Fw::LogBuffer buff;

    Fw::SerializeStatus stat = buff.serializeFrom(value);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat);
    Fw::Time timeTag(TimeBase::TB_NONE, 1, 2);

    this->m_receivedPacket = false;

    this->invoke_to_LogRecv(0, id, timeTag, severity, buff);

    // should not have received packet
    ASSERT_FALSE(this->m_receivedPacket);
    // dispatch message
    this->m_impl.doDispatch();
    // should have received packet
    ASSERT_TRUE(this->m_receivedPacket);
    // verify contents
    // first piece should be log packet descriptor
    FwPacketDescriptorType desc;
    stat = this->m_sentPacket.deserializeTo(desc);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat);
    ASSERT_EQ(desc, static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_LOG));
    // next piece should be event ID
    FwEventIdType sentId;
    stat = this->m_sentPacket.deserializeTo(sentId);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat);
    ASSERT_EQ(sentId, id);
    // next piece is time tag
    Fw::Time recTimeTag(TimeBase::TB_NONE, 1, 2);
    stat = this->m_sentPacket.deserializeTo(recTimeTag);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat);
    ASSERT_TRUE(timeTag == recTimeTag);
    // next piece is event argument
    U32 readVal;
    stat = this->m_sentPacket.deserializeTo(readVal);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, stat);
    ASSERT_EQ(readVal, value);
    // packet should be empty
    ASSERT_EQ(this->m_sentPacket.getDeserializeSizeLeft(), 0u);
}

void EventManagerTester::readEvent(FwEventIdType id, Fw::LogSeverity severity, U32 value, Os::File& file) {
    static const BYTE delimiter = 0xA5;

    // first read should be delimiter
    BYTE de;
    FwSizeType readSize = static_cast<FwSizeType>(sizeof(de));

    ASSERT_EQ(file.read(&de, readSize, Os::File::WaitType::WAIT), Os::File::OP_OK);
    ASSERT_EQ(delimiter, de);
    // next is LogPacket
    Fw::ComBuffer comBuff;
    // size is specific to this test
    readSize = sizeof(FwPacketDescriptorType) + sizeof(FwEventIdType) + Fw::Time::SERIALIZED_SIZE + sizeof(U32);
    ASSERT_EQ(file.read(comBuff.getBuffAddr(), readSize, Os::File::WaitType::WAIT), Os::File::OP_OK);
    comBuff.setBuffLen(readSize);

    // deserialize LogPacket
    Fw::LogPacket packet;
    Fw::Time time(TimeBase::TB_NONE, 1, 2);
    Fw::LogBuffer logBuff;
    ASSERT_EQ(comBuff.deserializeTo(packet), Fw::FW_SERIALIZE_OK);

    // read back values
    ASSERT_EQ(id, packet.getId());
    ASSERT_EQ(time, packet.getTimeTag());
    logBuff = packet.getLogBuffer();
    U32 readValue;
    ASSERT_EQ(logBuff.deserializeTo(readValue), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(value, readValue);
}

void EventManagerTester::textLogIn(const FwEventIdType id,          //!< The event ID
                                   const Fw::Time& timeTag,         //!< The time
                                   const Fw::LogSeverity severity,  //!< The severity
                                   const Fw::TextLogString& text    //!< The event string
) {
    TextLogEntry e = {id, timeTag, severity, text};

    printTextLogHistoryEntry(e, stdout);
}
void EventManagerTester ::from_pingOut_handler(const FwIndexType portNum, U32 key) {
    this->pushFromPortEntry_pingOut(key);
}
}  // namespace Svc
