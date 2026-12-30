// ======================================================================
// \title  PrmDpWriterTester.cpp
// \author tcanham
// \brief  cpp file for PrmDpWriter component test harness implementation class
// ======================================================================

#include "PrmDpWriterTester.hpp"

#include <cstring>
#include <limits>

#include "config/FppConstantsAc.hpp"

namespace Svc {

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

PrmDpWriterTester ::PrmDpWriterTester(bool connectGetPrm, bool connectProductGetOut, bool connectProductSendOut)
    : PrmDpWriterGTestBase("PrmDpWriterTester", PrmDpWriterTester::MAX_HISTORY_SIZE),
      component("PrmDpWriter"),
      m_connectGetPrm(connectGetPrm),
      m_connectProductGetOut(connectProductGetOut),
      m_connectProductSendOut(connectProductSendOut) {
    this->initComponents();
    this->connectPorts();
}

PrmDpWriterTester ::~PrmDpWriterTester() {
    this->component.deinit();
}

// ----------------------------------------------------------------------
// Helper functions
// ----------------------------------------------------------------------

void PrmDpWriterTester ::initComponents() {
    this->init();
    this->component.init(PrmDpWriterTester::TEST_INSTANCE_QUEUE_DEPTH, PrmDpWriterTester::TEST_INSTANCE_ID);
}

void PrmDpWriterTester ::connectPorts() {
    // Special ports
    this->connect_to_cmdIn(0, this->component.get_cmdIn_InputPort(0));
    this->component.set_cmdRegOut_OutputPort(0, this->get_from_cmdRegOut(0));
    this->component.set_cmdResponseOut_OutputPort(0, this->get_from_cmdResponseOut(0));
    this->component.set_logOut_OutputPort(0, this->get_from_logOut(0));
#if FW_ENABLE_TEXT_LOGGING == 1
    this->component.set_logTextOut_OutputPort(0, this->get_from_logTextOut(0));
#endif
    this->component.set_timeCaller_OutputPort(0, this->get_from_timeCaller(0));

    // Typed ports
    this->connect_to_pingIn(0, this->component.get_pingIn_InputPort(0));
    this->component.set_pingOut_OutputPort(0, this->get_from_pingOut(0));

    // Ports left selectively unconnected to exercise the precondition check
    if (this->m_connectGetPrm) {
        this->component.set_getPrm_OutputPort(0, this->get_from_getPrm(0));
    }
    if (this->m_connectProductGetOut) {
        this->component.set_productGetOut_OutputPort(0, this->get_from_productGetOut(0));
    }
    if (this->m_connectProductSendOut) {
        this->component.set_productSendOut_OutputPort(0, this->get_from_productSendOut(0));
    }
}

void PrmDpWriterTester ::addPrm(FwPrmIdType id, const Fw::ParamBuffer& value) {
    ASSERT_LT(this->m_numStoreEntries, static_cast<FwSizeType>(PrmDpWriterTester::MAX_STORE_ENTRIES));
    this->m_store[this->m_numStoreEntries].id = id;
    this->m_store[this->m_numStoreEntries].value = value;
    this->m_numStoreEntries++;
}

Fw::ParamBuffer PrmDpWriterTester ::makeU32Prm(U32 value) {
    Fw::ParamBuffer buff;
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, buff.serializeFrom(value));
    return buff;
}

Fw::ParamBuffer PrmDpWriterTester ::makeMaxSizePrm() {
    Fw::ParamBuffer buff;
    U8 data[FW_PARAM_BUFFER_MAX_SIZE];
    ::memset(data, 0xA5, sizeof(data));
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, buff.serializeFrom(data, sizeof(data), Fw::Serialization::OMIT_LENGTH));
    return buff;
}

FwSizeType PrmDpWriterTester ::configureForOneRecordPerContainer(const Fw::ParamBuffer& value) {
    // One record's worth of payload, plus its record overhead (id + size field), is the
    // smallest buffer that still fits exactly one record per container
    const FwSizeType recordDataSize = sizeof(FwPrmIdType) + value.getSize();
    const FwSizeType oneRecordDataSize = sizeof(FwDpIdType) + sizeof(FwSizeStoreType) + recordDataSize;
    const FwSizeType bufferSize = Fw::DpContainer::MIN_PACKET_SIZE + oneRecordDataSize;
    EXPECT_LE(bufferSize, sizeof(this->m_dpBuffer));
    this->component.configureDp(bufferSize);
    this->m_dpBufferSize = bufferSize;
    return bufferSize;
}

void PrmDpWriterTester ::dispatchRequest() {
    // The request message, then one continuation per further slice. Bounded by the widest request
    // so that a handler that never finishes fails the test instead of hanging it.
    this->dispatchOne();
    for (FwSizeType slice = 0; this->component.m_request.active && slice <= PrmDpWriterCfg::MAX_IDS_PER_REQUEST;
         slice++) {
        this->dispatchOne();
    }
    ASSERT_FALSE(this->component.m_request.active);
}

void PrmDpWriterTester ::dispatchOne() {
    const Fw::QueuedComponentBase::MsgDispatchStatus dispatchStatus = this->component.doDispatch();
    ASSERT_EQ(dispatchStatus, Fw::QueuedComponentBase::MSG_DISPATCH_OK);
}

// ----------------------------------------------------------------------
// Handler overrides
// ----------------------------------------------------------------------

Fw::ParamValid PrmDpWriterTester ::from_getPrm_handler(FwIndexType portNum, FwPrmIdType id, Fw::ParamBuffer& val) {
    this->pushFromPortEntry_getPrm(id, val);
    if (this->m_fillQueueOnGetPrm) {
        // pingIn is drop, so the invocations past the queue depth are discarded, not asserted
        this->m_fillQueueOnGetPrm = false;
        for (FwSizeType i = 0; i < PrmDpWriterTester::TEST_INSTANCE_QUEUE_DEPTH; i++) {
            this->invoke_to_pingIn(0, static_cast<U32>(i));
        }
    }
    for (FwSizeType i = 0; i < this->m_numStoreEntries; i++) {
        if (this->m_store[i].id == id) {
            val = this->m_store[i].value;
            return Fw::ParamValid::VALID;
        }
    }
    // Leave val untouched when the ID is not held, as a parameter database does
    return Fw::ParamValid::INVALID;
}

Fw::Success::T PrmDpWriterTester ::productGet_handler(FwDpIdType id, FwSizeType dataSize, Fw::Buffer& buffer) {
    EXPECT_EQ(id, PrmDpWriter::ContainerId::EntryContainer);
    this->pushProductGetEntry(id, dataSize);
    this->m_dpGetCallCount++;

    if (this->m_dpGetShouldFail || (this->m_dpGetCallCount == this->m_dpGetFailOnCall)) {
        return Fw::Success::FAILURE;
    }

    EXPECT_EQ(dataSize, this->m_dpBufferSize);
    EXPECT_LE(dataSize, sizeof(this->m_dpBuffer));
    buffer.set(this->m_dpBuffer, dataSize);
    return Fw::Success::SUCCESS;
}

void PrmDpWriterTester ::productSend_handler(FwDpIdType id, const Fw::Buffer& buffer) {
    this->pushProductSendEntry(id, buffer);

    // Decode this container's records now, while its backing memory (m_dpBuffer) is still
    // valid: the next dpGet call reuses the same backing storage.
    Fw::Buffer sent = buffer;
    Fw::DpContainer container(id, sent);
    ASSERT_EQ(container.deserializeHeader(), Fw::FW_SERIALIZE_OK);

    // Capture the priority as it was serialized into the packet header
    ASSERT_LT(this->m_numSentPriorities, static_cast<FwSizeType>(PrmDpWriterTester::MAX_STORE_ENTRIES));
    this->m_sentPriorities[this->m_numSentPriorities] = container.getPriority();
    this->m_numSentPriorities++;

    auto deserializer = sent.getDeserializer();
    Fw::SerializeStatus status = deserializer.moveDeserToOffset(Fw::DpContainer::DATA_OFFSET);
    ASSERT_EQ(status, Fw::FW_SERIALIZE_OK);

    FwSizeType bytesLeft = container.getDataSize();
    while (bytesLeft > 0) {
        ASSERT_LT(this->m_numDecodedRecords, static_cast<FwSizeType>(PrmDpWriterTester::MAX_STORE_ENTRIES));

        FwDpIdType recordId = 0;
        status = deserializer.deserializeTo(recordId);
        ASSERT_EQ(status, Fw::FW_SERIALIZE_OK);
        ASSERT_EQ(recordId, PrmDpWriter::RecordId::EntryRecord);

        FwSizeType arraySize = 0;
        status = deserializer.deserializeSize(arraySize);
        ASSERT_EQ(status, Fw::FW_SERIALIZE_OK);
        ASSERT_GE(arraySize, sizeof(FwPrmIdType));

        DecodedRecord& rec = this->m_decodedRecords[this->m_numDecodedRecords];
        status = deserializer.deserializeTo(rec.id);
        ASSERT_EQ(status, Fw::FW_SERIALIZE_OK);

        FwSizeType valSize = arraySize - sizeof(FwPrmIdType);
        status = deserializer.deserializeTo(rec.value.getBuffAddr(), valSize, Fw::Serialization::OMIT_LENGTH);
        ASSERT_EQ(status, Fw::FW_SERIALIZE_OK);
        ASSERT_EQ(rec.value.setBuffLen(static_cast<Fw::Serializable::SizeType>(valSize)), Fw::FW_SERIALIZE_OK);

        this->m_numDecodedRecords++;
        bytesLeft -= sizeof(FwDpIdType) + sizeof(FwSizeStoreType) + arraySize;
    }
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void PrmDpWriterTester ::testRequestDp() {
    // Three entries, two of which fall within the requested range
    const FwPrmIdType idInRange1 = 0x10;
    const FwPrmIdType idInRange2 = 0x15;
    const FwPrmIdType idOutOfRange = 0x20;
    const U32 valInRange1 = 0x11;
    const U32 valInRange2 = 0x22;

    this->addPrm(idInRange1, PrmDpWriterTester::makeU32Prm(valInRange1));
    this->addPrm(idInRange2, PrmDpWriterTester::makeU32Prm(valInRange2));
    this->addPrm(idOutOfRange, PrmDpWriterTester::makeU32Prm(0x33));

    this->component.configureDp(sizeof(this->m_dpBuffer));
    this->m_dpBufferSize = sizeof(this->m_dpBuffer);

    this->sendCmd_REQUEST_DP(0, 20, idInRange1, idInRange2, PrmDpWriter::USE_DEFAULT_PRIORITY);
    this->dispatchRequest();

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDpWriter::OPCODE_REQUEST_DP, 20, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_DpComplete_SIZE(1);
    ASSERT_EVENTS_DpComplete(0, idInRange1, idInRange2, 2, 1, 0, DEFAULT_PRIORITY);

    // Every ID in the range is queried once, in order, including the ones the store does not hold
    this->assertProbedRange(idInRange1, idInRange2);
    ASSERT_PRODUCT_GET_SIZE(1);
    ASSERT_PRODUCT_SEND_SIZE(1);

    // Verify the decoded records hold exactly the two in-range entries, in ID order
    ASSERT_EQ(this->m_numDecodedRecords, static_cast<FwSizeType>(2));

    EXPECT_EQ(this->m_decodedRecords[0].id, idInRange1);
    U32 decodedVal1 = 0;
    EXPECT_EQ(this->m_decodedRecords[0].value.deserializeTo(decodedVal1), Fw::FW_SERIALIZE_OK);
    EXPECT_EQ(decodedVal1, valInRange1);

    EXPECT_EQ(this->m_decodedRecords[1].id, idInRange2);
    U32 decodedVal2 = 0;
    EXPECT_EQ(this->m_decodedRecords[1].value.deserializeTo(decodedVal2), Fw::FW_SERIALIZE_OK);
    EXPECT_EQ(decodedVal2, valInRange2);
}

void PrmDpWriterTester ::testInvalidRange() {
    this->component.configureDp(sizeof(this->m_dpBuffer));
    this->m_dpBufferSize = sizeof(this->m_dpBuffer);

    this->sendCmd_REQUEST_DP(0, 21, 0x50, 0x10, PrmDpWriter::USE_DEFAULT_PRIORITY);
    this->dispatchRequest();

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDpWriter::OPCODE_REQUEST_DP, 21, Fw::CmdResponse::VALIDATION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_InvalidRange_SIZE(1);
    ASSERT_EVENTS_InvalidRange(0, 0x50, 0x10);
    ASSERT_from_getPrm_SIZE(0);
    ASSERT_PRODUCT_GET_SIZE(0);
    ASSERT_PRODUCT_SEND_SIZE(0);
}

void PrmDpWriterTester ::testRangeTooWide() {
    this->component.configureDp(sizeof(this->m_dpBuffer));
    this->m_dpBufferSize = sizeof(this->m_dpBuffer);

    // One ID wider than a single request may probe
    const FwPrmIdType startId = 0x10;
    const FwPrmIdType endId = startId + static_cast<FwPrmIdType>(PrmDpWriterCfg::MAX_IDS_PER_REQUEST);

    this->sendCmd_REQUEST_DP(0, 31, startId, endId, PrmDpWriter::USE_DEFAULT_PRIORITY);
    this->dispatchRequest();

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDpWriter::OPCODE_REQUEST_DP, 31, Fw::CmdResponse::VALIDATION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_RangeTooWide_SIZE(1);
    ASSERT_EVENTS_RangeTooWide(0, startId, endId, static_cast<U32>(PrmDpWriterCfg::MAX_IDS_PER_REQUEST));
    // The range is rejected before any parameter is queried
    ASSERT_from_getPrm_SIZE(0);
    ASSERT_PRODUCT_GET_SIZE(0);
    ASSERT_PRODUCT_SEND_SIZE(0);
}

void PrmDpWriterTester ::testWidestPossibleRange() {
    // The widest range the type can express. The handler computes span = endId - startId before
    // comparing against the cap; this pins that subtraction at its maximum value and confirms
    // the range is rejected before any parameter is queried rather than attempting 2^32 probes.
    this->component.configureDp(sizeof(this->m_dpBuffer));
    this->m_dpBufferSize = sizeof(this->m_dpBuffer);

    const FwPrmIdType startId = 0;
    const FwPrmIdType endId = std::numeric_limits<FwPrmIdType>::max();

    this->sendCmd_REQUEST_DP(0, 71, startId, endId, PrmDpWriter::USE_DEFAULT_PRIORITY);
    this->dispatchRequest();

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDpWriter::OPCODE_REQUEST_DP, 71, Fw::CmdResponse::VALIDATION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_RangeTooWide_SIZE(1);
    ASSERT_EVENTS_RangeTooWide(0, startId, endId, static_cast<U32>(PrmDpWriterCfg::MAX_IDS_PER_REQUEST));
    ASSERT_from_getPrm_SIZE(0);
    ASSERT_PRODUCT_GET_SIZE(0);
    ASSERT_PRODUCT_SEND_SIZE(0);
}

void PrmDpWriterTester ::testRangeAtTypeMaximum() {
    // A narrow range whose last ID is the largest value FwPrmIdType can hold. The handler
    // counts loop passes rather than comparing an ID against endId precisely so that this
    // terminates: incrementing an ID equal to the type maximum wraps to 0 and would never
    // exceed endId, so the naive loop form hangs here while passing every other test.
    const FwPrmIdType endId = std::numeric_limits<FwPrmIdType>::max();
    const FwPrmIdType numIds = 5;
    const FwPrmIdType startId = endId - (numIds - 1);
    const U32 val = 0x5A;

    // The entry sits at the type maximum, so the record is only produced if the final pass runs
    this->addPrm(endId, PrmDpWriterTester::makeU32Prm(val));

    this->component.configureDp(sizeof(this->m_dpBuffer));
    this->m_dpBufferSize = sizeof(this->m_dpBuffer);

    this->sendCmd_REQUEST_DP(0, 72, startId, endId, PrmDpWriter::USE_DEFAULT_PRIORITY);
    this->dispatchRequest();

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDpWriter::OPCODE_REQUEST_DP, 72, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_DpComplete_SIZE(1);
    ASSERT_EVENTS_DpComplete(0, startId, endId, 1, 1, 0, DEFAULT_PRIORITY);

    // Exactly numIds probes, the last of them at the type maximum, and then the loop stops
    this->assertProbedRange(startId, endId);
    ASSERT_PRODUCT_GET_SIZE(1);
    ASSERT_PRODUCT_SEND_SIZE(1);
    ASSERT_EQ(this->m_numDecodedRecords, static_cast<FwSizeType>(1));
    EXPECT_EQ(this->m_decodedRecords[0].id, endId);
    U32 decodedVal = 0;
    EXPECT_EQ(this->m_decodedRecords[0].value.deserializeTo(decodedVal), Fw::FW_SERIALIZE_OK);
    EXPECT_EQ(decodedVal, val);
}

void PrmDpWriterTester ::testMaxWidthRange() {
    // The widest permitted range is accepted and probes exactly MAX_IDS_PER_REQUEST IDs
    const FwPrmIdType startId = 0x10;
    const FwPrmIdType endId = startId + static_cast<FwPrmIdType>(PrmDpWriterCfg::MAX_IDS_PER_REQUEST) - 1;
    const U32 val = 0x44;

    this->addPrm(endId, PrmDpWriterTester::makeU32Prm(val));

    this->component.configureDp(sizeof(this->m_dpBuffer));
    this->m_dpBufferSize = sizeof(this->m_dpBuffer);

    this->sendCmd_REQUEST_DP(0, 32, startId, endId, PrmDpWriter::USE_DEFAULT_PRIORITY);
    // The first dispatch probes one slice of the configured size, then yields to the queue
    this->dispatchOne();
    ASSERT_TRUE(this->component.m_request.active);
    ASSERT_from_getPrm_SIZE(static_cast<U32>(PrmDpWriterCfg::IDS_PER_SLICE));
    this->dispatchRequest();

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDpWriter::OPCODE_REQUEST_DP, 32, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_DpComplete_SIZE(1);
    ASSERT_EVENTS_DpComplete(0, startId, endId, 1, 1, 0, DEFAULT_PRIORITY);

    this->assertProbedRange(startId, endId);
    ASSERT_PRODUCT_GET_SIZE(1);
    ASSERT_PRODUCT_SEND_SIZE(1);
    ASSERT_EQ(this->m_numDecodedRecords, static_cast<FwSizeType>(1));
    EXPECT_EQ(this->m_decodedRecords[0].id, endId);
}

void PrmDpWriterTester ::testEmptyRange() {
    // The only entry held is outside the requested range
    this->addPrm(0x100, PrmDpWriterTester::makeU32Prm(0x44));

    this->component.configureDp(sizeof(this->m_dpBuffer));
    this->m_dpBufferSize = sizeof(this->m_dpBuffer);

    this->sendCmd_REQUEST_DP(0, 22, 0x0, 0x10, PrmDpWriter::USE_DEFAULT_PRIORITY);
    this->dispatchRequest();

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDpWriter::OPCODE_REQUEST_DP, 22, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_NoEntriesInRange_SIZE(1);
    ASSERT_EVENTS_NoEntriesInRange(0, 0x0, 0x10);
    this->assertProbedRange(0x0, 0x10);
    ASSERT_PRODUCT_GET_SIZE(0);
    ASSERT_PRODUCT_SEND_SIZE(0);
}

void PrmDpWriterTester ::testBufferFailure() {
    // The single entry sits partway into the requested range, so the walk is expected to probe
    // the IDs below it, then stop at it when its container cannot be allocated
    const FwPrmIdType startId = 0x0;
    const FwPrmIdType onlyId = 0x10;
    const FwPrmIdType endId = 0x20;
    this->addPrm(onlyId, PrmDpWriterTester::makeU32Prm(0x55));

    this->component.configureDp(sizeof(this->m_dpBuffer));
    this->m_dpBufferSize = sizeof(this->m_dpBuffer);
    this->m_dpGetShouldFail = true;

    this->sendCmd_REQUEST_DP(0, 23, startId, endId, PrmDpWriter::USE_DEFAULT_PRIORITY);
    this->dispatchRequest();

    // A buffer allocation failure truncates the snapshot and fails the command, with the
    // failure reported via a warning event; DpComplete is not emitted in this case
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDpWriter::OPCODE_REQUEST_DP, 23, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_BufferFailed_SIZE(1);
    // The requested size is the whole packet, which is the buffer size the test configured
    ASSERT_EVENTS_BufferFailed(0, this->m_dpBufferSize, PrmDpWriter_BufferFailStage::FIRST_CONTAINER);
    ASSERT_EVENTS_DpComplete_SIZE(0);
    // Nothing reached the ground: the first container's allocation failed, so the accounting
    // event reports zero records and zero containers, stopped at the only in-range entry
    ASSERT_EVENTS_DpTruncated_SIZE(1);
    ASSERT_EVENTS_DpTruncated(0, startId, endId, onlyId, 0, 0, 0, DEFAULT_PRIORITY);
    // The walk stops at the entry whose container could not be allocated: the IDs from startId
    // up to and including that entry are probed, and the IDs above it never are
    this->assertProbedRange(startId, onlyId);
    ASSERT_PRODUCT_GET_SIZE(1);
    ASSERT_PRODUCT_SEND_SIZE(0);
    ASSERT_EQ(this->m_numDecodedRecords, static_cast<FwSizeType>(0));
}

void PrmDpWriterTester ::testChunking() {
    // Three consecutive entries with a buffer that holds only one record per container,
    // forcing the snapshot to span three containers
    const FwPrmIdType ids[3] = {0x10, 0x11, 0x12};
    const U32 vals[3] = {0x11, 0x22, 0x33};
    for (FwSizeType i = 0; i < 3; i++) {
        this->addPrm(ids[i], PrmDpWriterTester::makeU32Prm(vals[i]));
    }

    this->configureForOneRecordPerContainer(PrmDpWriterTester::makeU32Prm(vals[0]));

    this->sendCmd_REQUEST_DP(0, 24, ids[0], ids[2], PrmDpWriter::USE_DEFAULT_PRIORITY);
    this->dispatchRequest();

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDpWriter::OPCODE_REQUEST_DP, 24, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_DpComplete_SIZE(1);
    ASSERT_EVENTS_DpComplete(0, ids[0], ids[2], 3, 3, 0, DEFAULT_PRIORITY);

    this->assertProbedRange(ids[0], ids[2]);
    ASSERT_PRODUCT_GET_SIZE(3);
    ASSERT_PRODUCT_SEND_SIZE(3);

    ASSERT_EQ(this->m_numDecodedRecords, static_cast<FwSizeType>(3));
    for (FwSizeType i = 0; i < 3; i++) {
        EXPECT_EQ(this->m_decodedRecords[i].id, ids[i]);
        U32 decodedVal = 0;
        EXPECT_EQ(this->m_decodedRecords[i].value.deserializeTo(decodedVal), Fw::FW_SERIALIZE_OK);
        EXPECT_EQ(decodedVal, vals[i]);
    }
}

void PrmDpWriterTester ::testRecordTooLarge() {
    // One entry too large to fit in any container at the configured buffer size; a second,
    // normal-sized entry must still be sent
    const FwPrmIdType smallId = 0x10;
    const FwPrmIdType largeId = 0x11;
    const U32 smallVal = 0x77;
    const Fw::ParamBuffer smallPrm = PrmDpWriterTester::makeU32Prm(smallVal);

    this->addPrm(smallId, smallPrm);
    this->addPrm(largeId, PrmDpWriterTester::makeMaxSizePrm());

    // Size the container so that the small entry's record fits but the large one cannot
    this->configureForOneRecordPerContainer(smallPrm);

    this->sendCmd_REQUEST_DP(0, 25, smallId, largeId, PrmDpWriter::USE_DEFAULT_PRIORITY);
    this->dispatchRequest();

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDpWriter::OPCODE_REQUEST_DP, 25, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_RecordTooLarge_SIZE(1);
    ASSERT_EVENTS_RecordTooLarge(0, largeId);
    ASSERT_EVENTS_DpComplete_SIZE(1);
    ASSERT_EVENTS_DpComplete(0, smallId, largeId, 1, 1, 1, DEFAULT_PRIORITY);

    this->assertProbedRange(smallId, largeId);
    ASSERT_PRODUCT_GET_SIZE(1);
    ASSERT_PRODUCT_SEND_SIZE(1);
    ASSERT_EQ(this->m_numDecodedRecords, static_cast<FwSizeType>(1));
    EXPECT_EQ(this->m_decodedRecords[0].id, smallId);
}

void PrmDpWriterTester ::testMidStreamBufferFailure() {
    // Two entries, each forced into its own container; the second container's allocation fails
    const FwPrmIdType ids[2] = {0x10, 0x11};
    const U32 vals[2] = {0x11, 0x22};
    for (FwSizeType i = 0; i < 2; i++) {
        this->addPrm(ids[i], PrmDpWriterTester::makeU32Prm(vals[i]));
    }

    this->configureForOneRecordPerContainer(PrmDpWriterTester::makeU32Prm(vals[0]));
    this->m_dpGetFailOnCall = 2;  // second dpGet call fails

    // The requested range extends past the entry whose container fails, so stoppedId (ids[1])
    // is distinguishable from endId. With endId == ids[1] a handler that reported endId in
    // place of stoppedId would still pass.
    const FwPrmIdType endId = ids[1] + 4;
    this->sendCmd_REQUEST_DP(0, 26, ids[0], endId, PrmDpWriter::USE_DEFAULT_PRIORITY);
    this->dispatchRequest();

    // The mid-stream failure fails the command, even though the first container's record was
    // already sent before the failure occurred; DpComplete is not emitted in this case
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDpWriter::OPCODE_REQUEST_DP, 26, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_BufferFailed_SIZE(1);
    // The requested size is the whole packet, which is the buffer size the test configured
    ASSERT_EVENTS_BufferFailed(0, this->m_dpBufferSize, PrmDpWriter_BufferFailStage::NEXT_CONTAINER);
    ASSERT_EVENTS_DpComplete_SIZE(0);
    // The first entry's container was sent before the failure, so the accounting event must
    // report that one record and one container were sent on productSendOut, so the partial
    // result is not lost. The walk stopped at the second entry, which was read but never
    // sent, so re-requesting from ids[1] recovers the rest.
    ASSERT_EVENTS_DpTruncated_SIZE(1);
    ASSERT_EVENTS_DpTruncated(0, ids[0], endId, ids[1], 1, 1, 0, DEFAULT_PRIORITY);

    // Both IDs are probed; the walk stops only after the second one's container fails
    this->assertProbedRange(ids[0], ids[1]);
    ASSERT_PRODUCT_GET_SIZE(2);
    ASSERT_PRODUCT_SEND_SIZE(1);
    ASSERT_EQ(this->m_numDecodedRecords, static_cast<FwSizeType>(1));
    EXPECT_EQ(this->m_decodedRecords[0].id, ids[0]);
}

void PrmDpWriterTester ::checkNotConfigured(U32 cmdSeq, PrmDpWriter_NotConfiguredReason reason) {
    // Exactly one precondition is unmet, and REQUEST_DP must fail with EXECUTION_ERROR via the
    // structural precondition check, distinct from a runtime buffer-allocation failure. The
    // range is acceptable, so the failure is not a range rejection, and nothing is probed or
    // allocated.
    this->sendCmd_REQUEST_DP(0, cmdSeq, 0x0, 0x20, PrmDpWriter::USE_DEFAULT_PRIORITY);
    this->dispatchRequest();

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDpWriter::OPCODE_REQUEST_DP, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_NotConfigured_SIZE(1);
    ASSERT_EVENTS_NotConfigured(0, reason);
    ASSERT_from_getPrm_SIZE(0);
    ASSERT_PRODUCT_GET_SIZE(0);
    ASSERT_PRODUCT_SEND_SIZE(0);
}

void PrmDpWriterTester ::testNotConfigured() {
    // configureDp() is never called; every port is connected, so it is the only unmet precondition
    this->addPrm(0x10, PrmDpWriterTester::makeU32Prm(0x99));
    this->checkNotConfigured(27, PrmDpWriter_NotConfiguredReason::DP_NOT_CONFIGURED);
}

void PrmDpWriterTester ::testNotConfiguredGetPrmUnconnected() {
    // configureDp() is called, but getPrm is left unconnected
    this->component.configureDp(sizeof(this->m_dpBuffer));
    this->m_dpBufferSize = sizeof(this->m_dpBuffer);
    this->checkNotConfigured(28, PrmDpWriter_NotConfiguredReason::GET_PRM_UNCONNECTED);
}

void PrmDpWriterTester ::testNotConfiguredProductGetOutUnconnected() {
    // configureDp() is called, but productGetOut is left unconnected
    this->addPrm(0x10, PrmDpWriterTester::makeU32Prm(0x99));
    this->component.configureDp(sizeof(this->m_dpBuffer));
    this->m_dpBufferSize = sizeof(this->m_dpBuffer);
    this->checkNotConfigured(29, PrmDpWriter_NotConfiguredReason::PRODUCT_GET_UNCONNECTED);
}

void PrmDpWriterTester ::testNotConfiguredProductSendOutUnconnected() {
    // configureDp() is called, but productSendOut is left unconnected
    this->addPrm(0x10, PrmDpWriterTester::makeU32Prm(0x99));
    this->component.configureDp(sizeof(this->m_dpBuffer));
    this->m_dpBufferSize = sizeof(this->m_dpBuffer);
    this->checkNotConfigured(30, PrmDpWriter_NotConfiguredReason::PRODUCT_SEND_UNCONNECTED);
}

void PrmDpWriterTester ::testNotConfiguredPrecedence() {
    // Several preconditions fail at once -- nothing is connected and configureDp() was never
    // called. Exactly one reason is reported, and it is the first in the documented check
    // order, so the ordering is observable rather than incidental. Without this test any
    // permutation of the chain still passes the single-fault tests.
    this->sendCmd_REQUEST_DP(0, 70, 0x0, 0x20, PrmDpWriter::USE_DEFAULT_PRIORITY);
    this->dispatchRequest();

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDpWriter::OPCODE_REQUEST_DP, 70, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_NotConfigured_SIZE(1);
    ASSERT_EVENTS_NotConfigured(0, PrmDpWriter_NotConfiguredReason::GET_PRM_UNCONNECTED);
    ASSERT_PRODUCT_GET_SIZE(0);
    ASSERT_PRODUCT_SEND_SIZE(0);
}

void PrmDpWriterTester ::testRecordTooLargeThrottle() {
    // Six entries, all too large to fit in any container at the configured buffer size: the
    // RecordTooLarge warning is throttled to 5 occurrences, but numDropped in
    // DpComplete must still report all 6 drops
    constexpr FwSizeType numLargeEntries = 6;
    const FwPrmIdType largeIds[numLargeEntries] = {0x10, 0x11, 0x12, 0x13, 0x14, 0x15};
    for (FwSizeType i = 0; i < numLargeEntries; i++) {
        this->addPrm(largeIds[i], PrmDpWriterTester::makeMaxSizePrm());
    }

    // Size the container so that none of the entries' records can possibly fit
    const FwSizeType bufferSize = Fw::DpContainer::MIN_PACKET_SIZE + 1;
    this->component.configureDp(bufferSize);
    this->m_dpBufferSize = bufferSize;

    this->sendCmd_REQUEST_DP(0, 33, largeIds[0], largeIds[numLargeEntries - 1], PrmDpWriter::USE_DEFAULT_PRIORITY);
    this->dispatchRequest();

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDpWriter::OPCODE_REQUEST_DP, 33, Fw::CmdResponse::OK);
    // Five throttled warnings plus DpComplete, and nothing else on this path
    ASSERT_EVENTS_SIZE(5 + 1);
    // The throttle caps RecordTooLarge at 5 occurrences even though 6 entries were dropped.
    // The five reported must be the FIRST five drops, in order: asserting only the count
    // would equally accept the last five, or the same ID reported five times.
    ASSERT_EVENTS_RecordTooLarge_SIZE(5);
    for (U32 i = 0; i < 5; i++) {
        ASSERT_EVENTS_RecordTooLarge(i, largeIds[i]);
    }
    ASSERT_EVENTS_DpComplete_SIZE(1);
    ASSERT_EVENTS_DpComplete(0, largeIds[0], largeIds[numLargeEntries - 1], 0, 0, static_cast<U32>(numLargeEntries),
                             DEFAULT_PRIORITY);

    // A dropped record does not stop the walk: every ID in the range is still probed
    this->assertProbedRange(largeIds[0], largeIds[numLargeEntries - 1]);
    ASSERT_PRODUCT_GET_SIZE(0);
    ASSERT_PRODUCT_SEND_SIZE(0);
    ASSERT_EQ(this->m_numDecodedRecords, static_cast<FwSizeType>(0));
}

void PrmDpWriterTester ::testClearEventThrottle() {
    // Exhaust the RecordTooLarge throttle, then verify that it stays exhausted across a second
    // request (the throttle counts over the component's lifetime, not per command) and that
    // CLEAR_EVENT_THROTTLE restores reporting
    constexpr FwSizeType numLargeEntries = 6;
    const FwPrmIdType largeIds[numLargeEntries] = {0x10, 0x11, 0x12, 0x13, 0x14, 0x15};
    for (FwSizeType i = 0; i < numLargeEntries; i++) {
        this->addPrm(largeIds[i], PrmDpWriterTester::makeMaxSizePrm());
    }

    // Size the container so that none of the entries' records can possibly fit
    const FwSizeType bufferSize = Fw::DpContainer::MIN_PACKET_SIZE + 1;
    this->component.configureDp(bufferSize);
    this->m_dpBufferSize = bufferSize;

    // First request: the throttle caps the warning at 5 of the 6 drops
    this->sendCmd_REQUEST_DP(0, 50, largeIds[0], largeIds[numLargeEntries - 1], PrmDpWriter::USE_DEFAULT_PRIORITY);
    this->dispatchRequest();
    ASSERT_EVENTS_RecordTooLarge_SIZE(5);

    // Second request with the throttle still exhausted: no warning at all, though numDropped
    // still reports every drop
    this->clearEvents();
    this->clearHistory();
    this->sendCmd_REQUEST_DP(0, 51, largeIds[0], largeIds[numLargeEntries - 1], PrmDpWriter::USE_DEFAULT_PRIORITY);
    this->dispatchRequest();
    ASSERT_CMD_RESPONSE(0, PrmDpWriter::OPCODE_REQUEST_DP, 51, Fw::CmdResponse::OK);
    ASSERT_EVENTS_RecordTooLarge_SIZE(0);
    ASSERT_EVENTS_DpComplete_SIZE(1);
    ASSERT_EVENTS_DpComplete(0, largeIds[0], largeIds[numLargeEntries - 1], 0, 0, static_cast<U32>(numLargeEntries),
                             DEFAULT_PRIORITY);

    // Clearing the throttle restores reporting on the next request
    this->clearEvents();
    this->clearHistory();
    this->sendCmd_CLEAR_EVENT_THROTTLE(0, 52);
    this->dispatchOne();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDpWriter::OPCODE_CLEAR_EVENT_THROTTLE, 52, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_EventThrottleCleared_SIZE(1);

    this->clearHistory();
    this->sendCmd_REQUEST_DP(0, 53, largeIds[0], largeIds[numLargeEntries - 1], PrmDpWriter::USE_DEFAULT_PRIORITY);
    this->dispatchRequest();
    ASSERT_CMD_RESPONSE(0, PrmDpWriter::OPCODE_REQUEST_DP, 53, Fw::CmdResponse::OK);
    ASSERT_EVENTS_RecordTooLarge_SIZE(5);
    for (U32 i = 0; i < 5; i++) {
        ASSERT_EVENTS_RecordTooLarge(i, largeIds[i]);
    }
}

void PrmDpWriterTester ::assertProbedRange(FwPrmIdType startId, FwPrmIdType endId) {
    // Every ID in [startId, endId] must be probed exactly once, in ascending order. Asserting
    // the sequence and not just its length is what catches an off-by-one or a reversed walk in
    // the handler's id = startId + offset computation.
    // The span is counted in FwPrmIdType so that an endId at the top of the range cannot wrap
    const FwPrmIdType span = endId - startId;
    ASSERT_from_getPrm_SIZE(static_cast<U32>(span) + 1);
    for (FwPrmIdType offset = 0; offset <= span; offset++) {
        ASSERT_EQ(this->fromPortHistory_getPrm->at(static_cast<U32>(offset)).id,
                  static_cast<FwPrmIdType>(startId + offset));
    }
}

void PrmDpWriterTester ::testDefaultPriority() {
    // A priority argument of 0 leaves the EntryContainer default priority from the model in
    // place, rather than setting a priority of 0
    const FwPrmIdType id = 0x10;
    this->addPrm(id, PrmDpWriterTester::makeU32Prm(0x11));

    this->component.configureDp(sizeof(this->m_dpBuffer));
    this->m_dpBufferSize = sizeof(this->m_dpBuffer);

    this->sendCmd_REQUEST_DP(0, 60, id, id, PrmDpWriter::USE_DEFAULT_PRIORITY);
    this->dispatchRequest();

    ASSERT_CMD_RESPONSE(0, PrmDpWriter::OPCODE_REQUEST_DP, 60, Fw::CmdResponse::OK);
    ASSERT_PRODUCT_SEND_SIZE(1);
    ASSERT_EQ(this->m_numSentPriorities, static_cast<FwSizeType>(1));
    ASSERT_EQ(this->m_sentPriorities[0], static_cast<FwDpPriorityType>(PrmDpWriter::ContainerPriority::EntryContainer));
    // The default must not be the sentinel, or this test could not tell the two apart
    ASSERT_NE(static_cast<FwDpPriorityType>(PrmDpWriter::ContainerPriority::EntryContainer),
              static_cast<FwDpPriorityType>(PrmDpWriter::USE_DEFAULT_PRIORITY));
}

void PrmDpWriterTester ::testCommandedPriority() {
    // A nonzero priority argument overrides the default on every container the request
    // generates, so chunk the snapshot across three containers and check all three
    const FwPrmIdType ids[3] = {0x10, 0x11, 0x12};
    const U32 vals[3] = {0x11, 0x22, 0x33};
    for (FwSizeType i = 0; i < 3; i++) {
        this->addPrm(ids[i], PrmDpWriterTester::makeU32Prm(vals[i]));
    }

    this->configureForOneRecordPerContainer(PrmDpWriterTester::makeU32Prm(vals[0]));

    const FwDpPriorityType commandedPriority = 42;
    ASSERT_NE(commandedPriority, static_cast<FwDpPriorityType>(PrmDpWriter::ContainerPriority::EntryContainer));

    // One ID per slice, so the priority must also survive from one slice to the next
    this->component.m_idsPerSlice = 1;
    this->sendCmd_REQUEST_DP(0, 61, ids[0], ids[2], commandedPriority);
    this->dispatchRequest();

    ASSERT_CMD_RESPONSE(0, PrmDpWriter::OPCODE_REQUEST_DP, 61, Fw::CmdResponse::OK);
    // The completion event reports the commanded priority, not the default
    ASSERT_EVENTS_DpComplete_SIZE(1);
    ASSERT_EVENTS_DpComplete(0, ids[0], ids[2], 3, 3, 0, commandedPriority);
    ASSERT_PRODUCT_SEND_SIZE(3);
    ASSERT_EQ(this->m_numSentPriorities, static_cast<FwSizeType>(3));
    for (FwSizeType i = 0; i < 3; i++) {
        ASSERT_EQ(this->m_sentPriorities[i], commandedPriority);
    }
}

void PrmDpWriterTester ::testCommandsRejectedWhenQueueFull() {
    // Fill the queue with commands, then send one more of each kind. Both commands carry the
    // hook attribute, so each overflowing command is answered with BUSY when it is sent, rather
    // than asserting or being silently discarded.
    constexpr FwSizeType depth = PrmDpWriterTester::TEST_INSTANCE_QUEUE_DEPTH;
    for (FwSizeType i = 0; i < depth; i++) {
        this->sendCmd_CLEAR_EVENT_THROTTLE(0, static_cast<U32>(i));
    }
    this->sendCmd_CLEAR_EVENT_THROTTLE(0, 100);
    this->sendCmd_REQUEST_DP(0, 101, 0, 0, PrmDpWriter::USE_DEFAULT_PRIORITY);

    // The two overflowing commands were refused at once, before anything was dispatched, and
    // each response names its own opcode and sequence number
    ASSERT_CMD_RESPONSE_SIZE(2);
    ASSERT_CMD_RESPONSE(0, PrmDpWriter::OPCODE_CLEAR_EVENT_THROTTLE, 100, Fw::CmdResponse::BUSY);
    ASSERT_CMD_RESPONSE(1, PrmDpWriter::OPCODE_REQUEST_DP, 101, Fw::CmdResponse::BUSY);

    // Only the commands that fit in the queue are handled (doDispatch blocks on an empty queue,
    // so the dispatch count is exactly the queue depth)
    for (FwSizeType i = 0; i < depth; i++) {
        this->dispatchOne();
    }
    ASSERT_CMD_RESPONSE_SIZE(static_cast<U32>(depth) + 2);
    for (FwSizeType i = 0; i < depth; i++) {
        ASSERT_CMD_RESPONSE(static_cast<U32>(i) + 2, PrmDpWriter::OPCODE_CLEAR_EVENT_THROTTLE, static_cast<U32>(i),
                            Fw::CmdResponse::OK);
    }
}

void PrmDpWriterTester ::testSliceBoundaries() {
    // A slice of 4 IDs, with a stored value at the first and last ID of every range, so that an
    // ID skipped or probed twice at a slice edge shows up as a missing or repeated record
    this->component.m_idsPerSlice = 4;
    this->component.configureDp(sizeof(this->m_dpBuffer));
    this->m_dpBufferSize = sizeof(this->m_dpBuffer);

    const FwPrmIdType startId = 0x10;
    // One slice exactly, one ID more than a slice, and two and a half slices
    const FwPrmIdType widths[3] = {4, 5, 10};
    U32 cmdSeq = 80;
    for (const FwPrmIdType width : widths) {
        this->clearEvents();
        this->clearHistory();
        this->m_numStoreEntries = 0;
        this->m_numDecodedRecords = 0;
        const FwPrmIdType endId = startId + width - 1;
        this->addPrm(startId, PrmDpWriterTester::makeU32Prm(1));
        this->addPrm(endId, PrmDpWriterTester::makeU32Prm(2));

        this->sendCmd_REQUEST_DP(0, cmdSeq, startId, endId, PrmDpWriter::USE_DEFAULT_PRIORITY);
        this->dispatchRequest();

        // Exactly one response, deferred to the last slice, and one completion event
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, PrmDpWriter::OPCODE_REQUEST_DP, cmdSeq, Fw::CmdResponse::OK);
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_DpComplete_SIZE(1);
        ASSERT_EVENTS_DpComplete(0, startId, endId, 2, 1, 0, DEFAULT_PRIORITY);
        // Every ID probed exactly once and in order, whatever the slice edges
        this->assertProbedRange(startId, endId);
        ASSERT_EQ(this->m_numDecodedRecords, static_cast<FwSizeType>(2));
        EXPECT_EQ(this->m_decodedRecords[0].id, startId);
        EXPECT_EQ(this->m_decodedRecords[1].id, endId);
        cmdSeq++;
    }
}

void PrmDpWriterTester ::testPingServicedBetweenSlices() {
    // Eight slices of 4 IDs. The ping is queued while the snapshot is between slices, behind the
    // continuation that is already waiting in the queue, so it must be answered after the next
    // slice and long before the last one.
    this->component.m_idsPerSlice = 4;
    this->component.configureDp(sizeof(this->m_dpBuffer));
    this->m_dpBufferSize = sizeof(this->m_dpBuffer);

    const FwPrmIdType startId = 0x10;
    const FwPrmIdType endId = startId + 31;
    this->addPrm(endId, PrmDpWriterTester::makeU32Prm(7));

    this->sendCmd_REQUEST_DP(0, 90, startId, endId, PrmDpWriter::USE_DEFAULT_PRIORITY);
    this->dispatchOne();  // the command: first slice only
    ASSERT_TRUE(this->component.m_request.active);
    ASSERT_from_getPrm_SIZE(4);
    ASSERT_CMD_RESPONSE_SIZE(0);

    const U32 key = 0xBEEF;
    this->invoke_to_pingIn(0, key);

    this->dispatchOne();  // the continuation: second slice
    ASSERT_from_getPrm_SIZE(8);
    ASSERT_from_pingOut_SIZE(0);
    this->dispatchOne();  // the ping
    ASSERT_from_pingOut_SIZE(1);
    ASSERT_from_pingOut(0, key);

    // The snapshot is still unfinished when the ping is answered, and then completes
    ASSERT_TRUE(this->component.m_request.active);
    ASSERT_CMD_RESPONSE_SIZE(0);
    this->dispatchRequest();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDpWriter::OPCODE_REQUEST_DP, 90, Fw::CmdResponse::OK);
    this->assertProbedRange(startId, endId);
}

void PrmDpWriterTester ::testRequestBusyDuringSnapshot() {
    this->component.m_idsPerSlice = 4;
    this->component.configureDp(sizeof(this->m_dpBuffer));
    this->m_dpBufferSize = sizeof(this->m_dpBuffer);

    const FwPrmIdType startId = 0x10;
    const FwPrmIdType endId = startId + 11;
    this->addPrm(startId, PrmDpWriterTester::makeU32Prm(5));

    this->sendCmd_REQUEST_DP(0, 91, startId, endId, PrmDpWriter::USE_DEFAULT_PRIORITY);
    this->dispatchOne();
    ASSERT_TRUE(this->component.m_request.active);

    // A second request, with a different range, arrives between slices
    this->sendCmd_REQUEST_DP(0, 92, 0x500, 0x501, PrmDpWriter::USE_DEFAULT_PRIORITY);
    this->dispatchOne();  // the continuation of the first request
    this->dispatchOne();  // the second request
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDpWriter::OPCODE_REQUEST_DP, 92, Fw::CmdResponse::BUSY);
    ASSERT_TRUE(this->component.m_request.active);

    // The first request is undisturbed: it completes over its own range, and the busy request
    // probed nothing
    this->dispatchRequest();
    ASSERT_CMD_RESPONSE_SIZE(2);
    ASSERT_CMD_RESPONSE(1, PrmDpWriter::OPCODE_REQUEST_DP, 91, Fw::CmdResponse::OK);
    ASSERT_EVENTS_DpComplete_SIZE(1);
    ASSERT_EVENTS_DpComplete(0, startId, endId, 1, 1, 0, DEFAULT_PRIORITY);
    this->assertProbedRange(startId, endId);

    // Once finished, the component accepts a new request
    this->sendCmd_REQUEST_DP(0, 93, startId, startId, PrmDpWriter::USE_DEFAULT_PRIORITY);
    this->dispatchRequest();
    ASSERT_CMD_RESPONSE_SIZE(3);
    ASSERT_CMD_RESPONSE(2, PrmDpWriter::OPCODE_REQUEST_DP, 93, Fw::CmdResponse::OK);
}

void PrmDpWriterTester ::testContinuationFailure() {
    // The first slice finds a value, so a container is open and one record is in it when the
    // continuation fails to queue
    this->component.m_idsPerSlice = 4;
    this->component.configureDp(sizeof(this->m_dpBuffer));
    this->m_dpBufferSize = sizeof(this->m_dpBuffer);

    const FwPrmIdType startId = 0x10;
    const FwPrmIdType endId = startId + 11;
    this->addPrm(startId, PrmDpWriterTester::makeU32Prm(5));

    // Other traffic fills the queue while the first slice runs, so the continuation that slice
    // posts has no room. (The request was dequeued before its handler ran, so without this
    // there is always a free slot for the continuation.)
    this->m_fillQueueOnGetPrm = true;
    this->sendCmd_REQUEST_DP(0, 94, startId, endId, PrmDpWriter::USE_DEFAULT_PRIORITY);
    this->dispatchOne();  // the request: first slice, then the continuation is refused

    ASSERT_FALSE(this->component.m_request.active);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDpWriter::OPCODE_REQUEST_DP, 94, Fw::CmdResponse::EXECUTION_ERROR);
    // Where it stopped is the first ID of the second slice, and what was captured is accounted
    // for: the record found in the first slice was sent on productSendOut
    ASSERT_EVENTS_ContinuationFailed_SIZE(1);
    ASSERT_EVENTS_ContinuationFailed(0, startId + 4);
    ASSERT_EVENTS_DpTruncated_SIZE(1);
    ASSERT_EVENTS_DpTruncated(0, startId, endId, startId + 4, 1, 1, 0, DEFAULT_PRIORITY);
    ASSERT_EVENTS_DpComplete_SIZE(0);
    ASSERT_PRODUCT_SEND_SIZE(1);
    this->assertProbedRange(startId, startId + 3);

    // The component is usable again afterwards, once the queued pings are drained
    for (FwSizeType i = 0; i < PrmDpWriterTester::TEST_INSTANCE_QUEUE_DEPTH; i++) {
        this->dispatchOne();
    }
    this->clearHistory();
    this->sendCmd_REQUEST_DP(0, 95, startId, startId, PrmDpWriter::USE_DEFAULT_PRIORITY);
    this->dispatchRequest();
    ASSERT_CMD_RESPONSE(0, PrmDpWriter::OPCODE_REQUEST_DP, 95, Fw::CmdResponse::OK);

    // Cut short before any value was found: still a truncated snapshot, not an empty range
    this->clearEvents();
    this->clearHistory();
    this->m_fillQueueOnGetPrm = true;
    this->sendCmd_REQUEST_DP(0, 96, startId + 1, endId, PrmDpWriter::USE_DEFAULT_PRIORITY);
    this->dispatchOne();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, PrmDpWriter::OPCODE_REQUEST_DP, 96, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_NoEntriesInRange_SIZE(0);
    ASSERT_EVENTS_DpTruncated_SIZE(1);
    ASSERT_EVENTS_DpTruncated(0, startId + 1, endId, startId + 5, 0, 0, 0, DEFAULT_PRIORITY);
    ASSERT_PRODUCT_SEND_SIZE(0);
}

void PrmDpWriterTester ::testPing() {
    const U32 key = 0x1234;
    this->invoke_to_pingIn(0, key);
    this->dispatchOne();

    ASSERT_from_pingOut_SIZE(1);
    ASSERT_from_pingOut(0, key);
}

}  // namespace Svc
