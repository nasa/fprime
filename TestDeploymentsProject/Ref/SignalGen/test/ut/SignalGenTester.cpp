// ======================================================================
// \title  SignalGen.hpp
// \author mstarch
// \brief  cpp file for SignalGen test harness implementation class
//
// \copyright
// Copyright 2009-2015, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================

#include "SignalGenTester.hpp"

namespace Ref {

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

SignalGenTester ::SignalGenTester() : SignalGenGTestBase("Tester", MAX_HISTORY_SIZE), component("SignalGen") {
    this->initComponents();
    this->connectPorts();
    this->m_reqDpBuff.set(this->m_dpBuff, sizeof(this->m_dpBuff));
}

SignalGenTester ::~SignalGenTester() {
    this->component.deinit();
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void SignalGenTester ::test_start() {
    ASSERT_TLM_Output_SIZE(0);
    sendCmd_Toggle(0, 0);
    component.doDispatch();
    invoke_to_schedIn(0, 0);
    component.doDispatch();
    ASSERT_TLM_Output_SIZE(1);
    sendCmd_Dp(0, 10, Ref::SignalGen_DpReqType::IMMEDIATE, 1, 1);
    component.doDispatch();
    // verify request for data product buffer
    ASSERT_PRODUCT_GET_SIZE(1);
    // run 2 cycles, should output data product on second
    invoke_to_schedIn(0, 0);
    ASSERT_PRODUCT_SEND_SIZE(1);
}

void SignalGenTester ::test_settings_frequency_bounds() {
    // Sample frequency is 25 Hz: half a period must hold at least one sample
    this->sendSettings(0, 1.0f, SignalType::SINE, Fw::CmdResponse::VALIDATION_ERROR);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(0);

    this->sendSettings(1, 1.5f, SignalType::SQUARE, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_SettingsChanged(0, 1, 1.5f, 0.25f, SignalType::SQUARE);
    ASSERT_TLM_Type_SIZE(1);
    ASSERT_TLM_Type(0, SignalType::SQUARE);

    this->sendSettings(12, 2.5f, SignalType::TRIANGLE, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_SettingsChanged(0, 12, 2.5f, 0.25f, SignalType::TRIANGLE);

    this->sendSettings(13, 1.0f, SignalType::SINE, Fw::CmdResponse::VALIDATION_ERROR);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(0);

    // The rejected command left the frequency-12 triangle in place: one sample per half period
    this->toggle();
    this->stepAndCheckOutput(0.0f);
    ASSERT_TLM_Type(0, SignalType::TRIANGLE);
    this->stepAndCheckOutput(0.0f);
}

void SignalGenTester ::test_waveforms() {
    const U32 samplesPerPeriod = 25;
    const U32 halfPeriod = 12;
    const F32 amplitude = 3.0f;

    this->sendSettings(1, amplitude, SignalType::SQUARE, Fw::CmdResponse::OK);
    this->toggle();
    for (U32 tick = 0; tick <= samplesPerPeriod; tick++) {
        const F32 expected = ((tick % samplesPerPeriod) < halfPeriod) ? amplitude : -amplitude;
        this->stepAndCheckOutput(expected);
        ASSERT_TLM_PairOutput(0, SignalPair(static_cast<F32>(tick), expected));
    }
    this->toggle();

    this->sendSettings(1, amplitude, SignalType::TRIANGLE, Fw::CmdResponse::OK);
    this->toggle();
    for (U32 tick = 0; tick <= halfPeriod; tick++) {
        const F32 expected = (amplitude / static_cast<F32>(halfPeriod)) * static_cast<F32>(tick % halfPeriod);
        this->stepAndCheckOutput(expected);
    }
}

void SignalGenTester ::test_skip_and_toggle() {
    this->sendSettings(1, 2.0f, SignalType::SQUARE, Fw::CmdResponse::OK);
    this->toggle();
    this->stepAndCheckOutput(2.0f);

    this->clearHistory();
    this->sendCmd_Skip(0, 7);
    this->component.doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, SignalGen::OPCODE_SKIP, 7, Fw::CmdResponse::OK);
    this->stepAndCheckOutput(0.0f);
    // The skipped sample still advances the tick count
    ASSERT_TLM_PairOutput(0, SignalPair(1.0f, 0.0f));
    this->stepAndCheckOutput(2.0f);
    ASSERT_TLM_PairOutput(0, SignalPair(2.0f, 2.0f));

    this->toggle();
    this->clearHistory();
    this->invoke_to_schedIn(0, 0);
    ASSERT_TLM_SIZE(0);

    // Toggling back on restarts the tick count
    this->toggle();
    this->stepAndCheckOutput(2.0f);
    ASSERT_TLM_PairOutput(0, SignalPair(0.0f, 2.0f));
}

void SignalGenTester ::test_dp_record_bounds() {
    this->toggle();

    this->sendDp(SignalGen_DpReqType::IMMEDIATE, 0, 1, Fw::CmdResponse::VALIDATION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_InSufficientDpRecords_SIZE(1);
    ASSERT_PRODUCT_GET_SIZE(0);
    this->invoke_to_schedIn(0, 0);
    ASSERT_PRODUCT_SEND_SIZE(0);

    for (U32 records = 1; records <= 2; records++) {
        const U32 dataSize = records * static_cast<U32>(SignalGen::SIZE_OF_DataRecord_RECORD);
        const U32 priority = 10 + records;
        this->sendDp(SignalGen_DpReqType::IMMEDIATE, records, priority, Fw::CmdResponse::OK);
        ASSERT_PRODUCT_GET_SIZE(1);
        ASSERT_PRODUCT_GET(0, this->component.getIdBase() + SignalGen::ContainerId::DataContainer,
                           Fw::DpContainer::getPacketSizeForDataSize(dataSize));
        ASSERT_EVENTS_SIZE(3);
        ASSERT_EVENTS_DpMemRequested(0, dataSize);
        ASSERT_EVENTS_DpStarted(0, records);
        ASSERT_EVENTS_DpMemReceived(0, static_cast<U32>(Fw::DpContainer::getPacketSizeForDataSize(dataSize)));

        this->clearHistory();
        for (U32 cycle = 1; cycle < records; cycle++) {
            this->invoke_to_schedIn(0, 0);
            ASSERT_PRODUCT_SEND_SIZE(0);
            ASSERT_TLM_DpRecords(cycle - 1, cycle);
        }
        this->invoke_to_schedIn(0, 0);
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_DpComplete(0, records, records * SignalInfo::SERIALIZED_SIZE);
        ASSERT_PRODUCT_SEND_SIZE(1);
        this->checkSentProduct(records, priority);

        // No further product without a new request
        this->clearHistory();
        this->invoke_to_schedIn(0, 0);
        ASSERT_PRODUCT_SEND_SIZE(0);
        ASSERT_EVENTS_SIZE(0);
    }
}

void SignalGenTester ::test_dp_memory_fail() {
    this->toggle();
    this->m_productGetStatus = Fw::Success::FAILURE;
    this->sendDp(SignalGen_DpReqType::IMMEDIATE, 1, 1, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_PRODUCT_GET_SIZE(1);
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_DpMemRequested_SIZE(1);
    ASSERT_EVENTS_DpMemoryFail_SIZE(1);

    this->clearHistory();
    this->invoke_to_schedIn(0, 0);
    ASSERT_PRODUCT_SEND_SIZE(0);
    ASSERT_TLM_DpRecords_SIZE(0);
}

void SignalGenTester ::test_dp_async() {
    const U32 records = 1;
    const U32 dataSize = records * static_cast<U32>(SignalGen::SIZE_OF_DataRecord_RECORD);
    const FwDpIdType id = this->component.getIdBase() + SignalGen::ContainerId::DataContainer;
    const FwSizeType packetSize = Fw::DpContainer::getPacketSizeForDataSize(dataSize);
    this->toggle();

    // A failed response does not start a product
    this->sendDp(SignalGen_DpReqType::ASYNC, records, 5, Fw::CmdResponse::OK);
    ASSERT_PRODUCT_REQUEST_SIZE(1);
    ASSERT_PRODUCT_REQUEST(0, id, packetSize);
    ASSERT_PRODUCT_GET_SIZE(0);
    this->clearHistory();
    this->sendProductResponse(id, Fw::Buffer(), Fw::Success::FAILURE);
    this->invoke_to_schedIn(0, 0);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_DpMemoryFail_SIZE(1);
    ASSERT_PRODUCT_SEND_SIZE(0);

    // A successful response starts the product, which completes after one record
    this->sendDp(SignalGen_DpReqType::ASYNC, records, 5, Fw::CmdResponse::OK);
    ASSERT_PRODUCT_REQUEST_SIZE(1);
    this->clearHistory();
    Fw::Buffer buffer(this->m_dpBuff, static_cast<Fw::Buffer::SizeType>(packetSize));
    this->sendProductResponse(id, buffer, Fw::Success::SUCCESS);
    this->invoke_to_schedIn(0, 0);
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_DpStarted(0, records);
    ASSERT_EVENTS_DpComplete(0, records, records * SignalInfo::SERIALIZED_SIZE);
    ASSERT_PRODUCT_SEND_SIZE(1);
    this->checkSentProduct(records, 5);
}

void SignalGenTester ::test_dp_busy_immediate() {
    const U32 records = 2;
    this->toggle();
    this->sendDp(SignalGen_DpReqType::IMMEDIATE, records, 7, Fw::CmdResponse::OK);
    this->invoke_to_schedIn(0, 0);

    // A product is being filled: both request kinds are refused and request no buffer
    this->sendDp(SignalGen_DpReqType::IMMEDIATE, 3, 8, Fw::CmdResponse::BUSY);
    this->sendDp(SignalGen_DpReqType::ASYNC, 3, 8, Fw::CmdResponse::BUSY);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_PRODUCT_GET_SIZE(0);
    ASSERT_PRODUCT_REQUEST_SIZE(0);

    // The product in progress completes as first commanded
    this->invoke_to_schedIn(0, 0);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_DpComplete(0, records, records * SignalInfo::SERIALIZED_SIZE);
    this->checkSentProduct(records, 7);

    // Once it is sent, a new request is accepted
    this->sendDp(SignalGen_DpReqType::IMMEDIATE, 1, 8, Fw::CmdResponse::OK);
    ASSERT_PRODUCT_GET_SIZE(1);
}

void SignalGenTester ::test_dp_busy_async() {
    const U32 records = 1;
    const U32 dataSize = records * static_cast<U32>(SignalGen::SIZE_OF_DataRecord_RECORD);
    const FwDpIdType id = this->component.getIdBase() + SignalGen::ContainerId::DataContainer;
    const FwSizeType packetSize = Fw::DpContainer::getPacketSizeForDataSize(dataSize);
    this->toggle();
    this->sendDp(SignalGen_DpReqType::ASYNC, records, 5, Fw::CmdResponse::OK);
    ASSERT_PRODUCT_REQUEST_SIZE(1);

    // The container request is outstanding: both request kinds are refused and request no buffer
    this->sendDp(SignalGen_DpReqType::ASYNC, 3, 6, Fw::CmdResponse::BUSY);
    this->sendDp(SignalGen_DpReqType::IMMEDIATE, 3, 6, Fw::CmdResponse::BUSY);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_PRODUCT_GET_SIZE(0);
    ASSERT_PRODUCT_REQUEST_SIZE(0);

    // The requested product completes as first commanded
    Fw::Buffer buffer(this->m_dpBuff, static_cast<Fw::Buffer::SizeType>(packetSize));
    this->sendProductResponse(id, buffer, Fw::Success::SUCCESS);
    this->invoke_to_schedIn(0, 0);
    ASSERT_EVENTS_DpStarted(0, records);
    ASSERT_EVENTS_DpComplete(0, records, records * SignalInfo::SERIALIZED_SIZE);
    this->checkSentProduct(records, 5);

    // A failed response also ends the outstanding request
    this->sendDp(SignalGen_DpReqType::ASYNC, records, 5, Fw::CmdResponse::OK);
    this->sendProductResponse(id, Fw::Buffer(), Fw::Success::FAILURE);
    this->invoke_to_schedIn(0, 0);
    this->sendDp(SignalGen_DpReqType::ASYNC, records, 5, Fw::CmdResponse::OK);
    ASSERT_PRODUCT_REQUEST_SIZE(1);
}

void SignalGenTester ::test_dp_record_full() {
    const U32 stored = 1;
    const U32 dataSize = stored * static_cast<U32>(SignalGen::SIZE_OF_DataRecord_RECORD);
    const FwDpIdType id = this->component.getIdBase() + SignalGen::ContainerId::DataContainer;
    this->toggle();

    // The container received holds one record fewer than commanded
    this->sendDp(SignalGen_DpReqType::ASYNC, stored + 1, 5, Fw::CmdResponse::OK);
    this->clearHistory();
    Fw::Buffer buffer(this->m_dpBuff,
                      static_cast<Fw::Buffer::SizeType>(Fw::DpContainer::getPacketSizeForDataSize(dataSize)));
    this->sendProductResponse(id, buffer, Fw::Success::SUCCESS);
    this->invoke_to_schedIn(0, 0);
    ASSERT_PRODUCT_SEND_SIZE(0);

    // The record that does not fit is not counted
    this->clearHistory();
    this->invoke_to_schedIn(0, 0);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_DpRecordFull(0, stored, stored * SignalInfo::SERIALIZED_SIZE);
    this->checkSentProduct(stored, 5);
}

// ----------------------------------------------------------------------
// Helper methods
// ----------------------------------------------------------------------

void SignalGenTester ::sendSettings(U32 frequency, F32 amplitude, const SignalType& type, Fw::CmdResponse expected) {
    const U32 cmdSeq = 3;
    this->clearHistory();
    this->sendCmd_Settings(0, cmdSeq, frequency, amplitude, 0.25f, type);
    this->component.doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, SignalGen::OPCODE_SETTINGS, cmdSeq, expected);
}

void SignalGenTester ::toggle() {
    const U32 cmdSeq = 4;
    this->clearHistory();
    this->sendCmd_Toggle(0, cmdSeq);
    this->component.doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, SignalGen::OPCODE_TOGGLE, cmdSeq, Fw::CmdResponse::OK);
}

void SignalGenTester ::stepAndCheckOutput(F32 expected) {
    this->clearHistory();
    this->invoke_to_schedIn(0, 0);
    ASSERT_TLM_Output_SIZE(1);
    ASSERT_TLM_Output(0, expected);
}

void SignalGenTester ::sendDp(const SignalGen_DpReqType& reqType, U32 records, U32 priority, Fw::CmdResponse expected) {
    const U32 cmdSeq = 5;
    this->clearHistory();
    this->sendCmd_Dp(0, cmdSeq, reqType, records, priority);
    this->component.doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, SignalGen::OPCODE_DP, cmdSeq, expected);
}

void SignalGenTester ::checkSentProduct(U32 records, U32 priority) {
    ASSERT_PRODUCT_SEND_SIZE(1);
    Fw::DpContainer sent;
    Fw::Buffer sentBuffer = this->productSendHistory->at(0).buffer;
    sent.setBuffer(sentBuffer);
    ASSERT_EQ(sent.deserializeHeader(), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(sent.getId(), this->component.getIdBase() + SignalGen::ContainerId::DataContainer);
    ASSERT_EQ(sent.getDataSize(), records * SignalGen::SIZE_OF_DataRecord_RECORD);
    ASSERT_EQ(sent.getPriority(), priority);
}

//! Handle a text event
void SignalGenTester::textLogIn(FwEventIdType id,                //!< The event ID
                                const Fw::Time& timeTag,         //!< The time
                                const Fw::LogSeverity severity,  //!< The severity
                                const Fw::TextLogString& text    //!< The event string
) {
    TextLogEntry e = {id, timeTag, severity, text};

    printTextLogHistoryEntry(e, stdout);
}

Fw::Success::T SignalGenTester ::productGet_handler(FwDpIdType id, FwSizeType dataSize, Fw::Buffer& buffer) {
    printf("Component requested %" PRI_FwSizeType " bytes.\n", dataSize);
    buffer.set(this->m_dpBuff, dataSize);
    this->pushProductGetEntry(id, dataSize);
    return this->m_productGetStatus;
}

}  // end namespace Ref
