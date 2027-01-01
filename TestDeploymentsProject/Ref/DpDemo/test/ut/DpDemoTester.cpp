// ======================================================================
// \title  DpDemoTester.cpp
// \brief  cpp file for DpDemo test harness implementation class
// ======================================================================

#include "DpDemoTester.hpp"

#include <cstring>

#include "STest/Pick/Pick.hpp"

namespace Ref {

constexpr U32 DpDemoTester::RECORD_COUNT;
constexpr FwDpPriorityType DpDemoTester::DEFAULT_PRIORITY;

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

DpDemoTester ::DpDemoTester(bool connectProductPorts)
    : DpDemoGTestBase("DpDemoTester", MAX_HISTORY_SIZE), component("DpDemo") {
    this->initComponents();
    if (connectProductPorts) {
        this->connectPorts();
    } else {
        this->connectPortsWithoutProducts();
    }
    (void)::memset(this->m_dpStorage, 0, sizeof(this->m_dpStorage));
}

DpDemoTester ::~DpDemoTester() {
    this->component.deinit();
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void DpDemoTester ::testSelectColor() {
    const U32 cmdSeq = STest::Pick::any();
    const DpDemo_ColorEnum color = DpDemo_ColorEnum::BLUE;
    this->clearHistory();
    this->sendCmd_SelectColor(TEST_INSTANCE_ID, cmdSeq, color);
    // The command is asynchronous: nothing happens before dispatch
    ASSERT_CMD_RESPONSE_SIZE(0);
    ASSERT_EQ(this->component.doDispatch(), Fw::QueuedComponentBase::MSG_DISPATCH_OK);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, DpDemo::OPCODE_SELECTCOLOR, cmdSeq, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_ColorSelected(0, color);

    const Fw::DpCfg::ProcType procType = this->sendDp(DpDemo_DpReqType::IMMEDIATE, 0);
    this->checkDpResponse(Fw::CmdResponse::OK);
    this->runAndCheckProduct(DEFAULT_PRIORITY, procType, color);
}

void DpDemoTester ::testImmediate(U32 priority, FwDpPriorityType expectedPriority) {
    const Fw::DpCfg::ProcType procType = this->sendDp(DpDemo_DpReqType::IMMEDIATE, priority);
    this->checkDpResponse(Fw::CmdResponse::OK);
    ASSERT_PRODUCT_REQUEST_SIZE(0);
    ASSERT_PRODUCT_GET_SIZE(1);
    const FwSizeType packetSize = this->productGetHistory->at(0).size;
    const FwSizeType dataSize = packetSize - Fw::DpContainer::MIN_PACKET_SIZE;
    ASSERT_EQ(this->productGetHistory->at(0).id, this->component.getIdBase() + DpDemo::ContainerId::DpDemoContainer);
    ASSERT_EVENTS_SIZE(3);
    ASSERT_EVENTS_DpMemRequested(0, dataSize);
    ASSERT_EVENTS_DpStarted(0, RECORD_COUNT);
    ASSERT_EVENTS_DpMemReceived(0, packetSize);

    this->runAndCheckProduct(expectedPriority, procType);
    // The product is complete: further cycles write nothing
    this->runAndCheckNoProduct();
}

void DpDemoTester ::testImmediateMemoryFail() {
    this->m_productGetStatus = Fw::Success::FAILURE;
    (void)this->sendDp(DpDemo_DpReqType::IMMEDIATE, 0);
    this->checkDpResponse(Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_PRODUCT_GET_SIZE(1);
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_DpMemRequested_SIZE(1);
    ASSERT_EVENTS_DpMemoryFail_SIZE(1);
    this->runAndCheckNoProduct();
}

void DpDemoTester ::testAsync(U32 priority, FwDpPriorityType expectedPriority) {
    const Fw::DpCfg::ProcType procType = this->sendDp(DpDemo_DpReqType::ASYNC, priority);
    // The response waits for the buffer
    ASSERT_CMD_RESPONSE_SIZE(0);
    ASSERT_PRODUCT_GET_SIZE(0);
    ASSERT_PRODUCT_REQUEST_SIZE(1);
    const FwDpIdType id = this->productRequestHistory->at(0).id;
    const FwSizeType packetSize = this->productRequestHistory->at(0).size;
    const FwSizeType dataSize = packetSize - Fw::DpContainer::MIN_PACKET_SIZE;
    ASSERT_EQ(id, this->component.getIdBase() + DpDemo::ContainerId::DpDemoContainer);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_DpMemRequested(0, dataSize);
    this->runAndCheckNoProduct();

    ASSERT_LE(packetSize, sizeof(this->m_dpStorage));
    this->clearHistory();
    this->sendProductResponse(id, Fw::Buffer(this->m_dpStorage, static_cast<Fw::Buffer::SizeType>(packetSize)),
                              Fw::Success::SUCCESS);
    ASSERT_CMD_RESPONSE_SIZE(0);
    ASSERT_EQ(this->component.doDispatch(), Fw::QueuedComponentBase::MSG_DISPATCH_OK);
    this->checkDpResponse(Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_DpStarted(0, RECORD_COUNT);

    this->runAndCheckProduct(expectedPriority, procType);
    this->runAndCheckNoProduct();
}

void DpDemoTester ::testAsyncMemoryFail() {
    (void)this->sendDp(DpDemo_DpReqType::ASYNC, 0);
    ASSERT_PRODUCT_REQUEST_SIZE(1);
    const FwDpIdType id = this->productRequestHistory->at(0).id;

    this->clearHistory();
    this->sendProductResponse(id, Fw::Buffer(), Fw::Success::FAILURE);
    ASSERT_EQ(this->component.doDispatch(), Fw::QueuedComponentBase::MSG_DISPATCH_OK);
    this->checkDpResponse(Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_DpMemoryFail_SIZE(1);
    this->runAndCheckNoProduct();
}

void DpDemoTester ::testBusyImmediate() {
    const Fw::DpCfg::ProcType procType = this->sendDp(DpDemo_DpReqType::IMMEDIATE, 7);
    this->checkDpResponse(Fw::CmdResponse::OK);

    // A product is in progress: both request kinds are refused and request no buffer
    this->sendDpAndCheckBusy(DpDemo_DpReqType::IMMEDIATE);
    this->sendDpAndCheckBusy(DpDemo_DpReqType::ASYNC);

    // The product in progress is sent as first commanded
    this->runAndCheckProduct(7, procType);

    // Once it is sent, a new request is accepted
    (void)this->sendDp(DpDemo_DpReqType::IMMEDIATE, 0);
    this->checkDpResponse(Fw::CmdResponse::OK);
}

void DpDemoTester ::testBusyAsync() {
    const Fw::DpCfg::ProcType procType = this->sendDp(DpDemo_DpReqType::ASYNC, 7);
    const U32 cmdSeq = this->m_cmdSeq;
    ASSERT_PRODUCT_REQUEST_SIZE(1);
    const FwDpIdType id = this->productRequestHistory->at(0).id;
    const FwSizeType packetSize = this->productRequestHistory->at(0).size;

    // The container request is outstanding: both request kinds are refused and request no buffer
    this->sendDpAndCheckBusy(DpDemo_DpReqType::ASYNC);
    this->sendDpAndCheckBusy(DpDemo_DpReqType::IMMEDIATE);

    // The first command is still the one answered when its container arrives
    this->clearHistory();
    this->sendProductResponse(id, Fw::Buffer(this->m_dpStorage, static_cast<Fw::Buffer::SizeType>(packetSize)),
                              Fw::Success::SUCCESS);
    ASSERT_EQ(this->component.doDispatch(), Fw::QueuedComponentBase::MSG_DISPATCH_OK);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, DpDemo::OPCODE_DP, cmdSeq, Fw::CmdResponse::OK);
    this->runAndCheckProduct(7, procType);

    // A failed response also ends the outstanding request
    (void)this->sendDp(DpDemo_DpReqType::ASYNC, 0);
    this->sendProductResponse(id, Fw::Buffer(), Fw::Success::FAILURE);
    ASSERT_EQ(this->component.doDispatch(), Fw::QueuedComponentBase::MSG_DISPATCH_OK);
    (void)this->sendDp(DpDemo_DpReqType::ASYNC, 0);
    ASSERT_PRODUCT_REQUEST_SIZE(1);
}

void DpDemoTester ::testNotConnected() {
    (void)this->sendDp(DpDemo_DpReqType::IMMEDIATE, 0);
    this->checkDpResponse(Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_DpsNotConnected_SIZE(1);
    ASSERT_PRODUCT_GET_SIZE(0);
    ASSERT_PRODUCT_REQUEST_SIZE(0);

    (void)this->sendDp(DpDemo_DpReqType::ASYNC, 0);
    this->checkDpResponse(Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_DpsNotConnected_SIZE(1);
    ASSERT_PRODUCT_REQUEST_SIZE(0);
}

void DpDemoTester ::testRunIdle() {
    this->runAndCheckNoProduct();
}

// ----------------------------------------------------------------------
// Handlers for data product ports
// ----------------------------------------------------------------------

Fw::Success::T DpDemoTester ::productGet_handler(FwDpIdType id, FwSizeType dataSize, Fw::Buffer& buffer) {
    // dataSize is the size of the whole packet buffer
    this->pushProductGetEntry(id, dataSize);
    if (this->m_productGetStatus == Fw::Success::SUCCESS) {
        FW_ASSERT(dataSize <= sizeof(this->m_dpStorage), static_cast<FwAssertArgType>(dataSize));
        buffer.set(this->m_dpStorage, static_cast<Fw::Buffer::SizeType>(dataSize));
    }
    return this->m_productGetStatus;
}

// ----------------------------------------------------------------------
// Helper functions
// ----------------------------------------------------------------------

void DpDemoTester ::connectPortsWithoutProducts() {
    this->connect_to_cmdIn(0, this->component.get_cmdIn_InputPort(0));
    this->connect_to_run(0, this->component.get_run_InputPort(0));
    this->component.set_cmdResponseOut_OutputPort(0, this->get_from_cmdResponseOut(0));
    this->component.set_logOut_OutputPort(0, this->get_from_logOut(0));
    this->component.set_timeCaller_OutputPort(0, this->get_from_timeCaller(0));
}

Fw::DpCfg::ProcType DpDemoTester ::sendDp(const DpDemo_DpReqType& reqType, U32 priority) {
    const Fw::DpCfg::ProcType::T procTypes[] = {Fw::DpCfg::ProcType::PROC_TYPE_NONE,
                                                Fw::DpCfg::ProcType::PROC_TYPE_ZLIB_DEFLATE,
                                                Fw::DpCfg::ProcType::PROC_TYPE_ONE, Fw::DpCfg::ProcType::PROC_TYPE_TWO};
    const Fw::DpCfg::ProcType procType = procTypes[STest::Pick::startLength(0, FW_NUM_ARRAY_ELEMENTS(procTypes))];
    this->m_cmdSeq = STest::Pick::any();
    this->clearHistory();
    // Dp is a synchronous command: it runs in the caller
    this->sendCmd_Dp(TEST_INSTANCE_ID, this->m_cmdSeq, reqType, priority, procType);
    return procType;
}

void DpDemoTester ::checkDpResponse(Fw::CmdResponse response) {
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, DpDemo::OPCODE_DP, this->m_cmdSeq, response);
}

void DpDemoTester ::sendDpAndCheckBusy(const DpDemo_DpReqType& reqType) {
    (void)this->sendDp(reqType, 9);
    this->checkDpResponse(Fw::CmdResponse::BUSY);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_PRODUCT_GET_SIZE(0);
    ASSERT_PRODUCT_REQUEST_SIZE(0);
}

void DpDemoTester ::runAndCheckNoProduct() {
    this->clearHistory();
    this->invoke_to_run(0, 0);
    ASSERT_PRODUCT_SEND_SIZE(0);
    ASSERT_EVENTS_SIZE(0);
}

void DpDemoTester ::runAndCheckProduct(FwDpPriorityType priority,
                                       Fw::DpCfg::ProcType procType,
                                       const DpDemo_ColorEnum& color) {
    this->clearHistory();
    this->invoke_to_run(0, 0);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_DpComplete(0, RECORD_COUNT);
    ASSERT_PRODUCT_SEND_SIZE(1);

    Fw::DpContainer sent;
    Fw::Buffer sentBuffer = this->productSendHistory->at(0).buffer;
    sent.setBuffer(sentBuffer);
    ASSERT_EQ(sent.deserializeHeader(), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(sent.getId(), this->component.getIdBase() + DpDemo::ContainerId::DpDemoContainer);
    ASSERT_EQ(sent.getPriority(), priority);
    ASSERT_EQ(sent.getProcTypes(), procType.e);

    // Walk the records in the order the component writes them
    Fw::ExternalSerializeBufferWithMemberCopy data(sentBuffer.getData() + Fw::DpContainer::DATA_OFFSET,
                                                   sent.getDataSize());
    ASSERT_EQ(data.setBuffLen(sent.getDataSize()), Fw::FW_SERIALIZE_OK);
    U32 records = 0;

    Fw::String stringRecord;
    this->readRecord(data, DpDemo::RecordId::StringRecord, stringRecord, records);
    ASSERT_STREQ(stringRecord.toChar(), "Test string");
    bool booleanRecord = false;
    this->readRecord(data, DpDemo::RecordId::BooleanRecord, booleanRecord, records);
    ASSERT_TRUE(booleanRecord);
    I32 i32Record = 0;
    this->readRecord(data, DpDemo::RecordId::I32Record, i32Record, records);
    ASSERT_EQ(i32Record, -100);
    F64 f64Record = 0.0;
    this->readRecord(data, DpDemo::RecordId::F64Record, f64Record, records);
    ASSERT_EQ(f64Record, 1.25);
    DpDemo_U32Array u32Array;
    this->readRecord(data, DpDemo::RecordId::U32ArrayRecord, u32Array, records);
    ASSERT_EQ(u32Array, DpDemo_U32Array({1, 2, 3, 4, 5}));
    DpDemo_F32Array f32Array;
    this->readRecord(data, DpDemo::RecordId::F32ArrayRecord, f32Array, records);
    ASSERT_EQ(f32Array, DpDemo_F32Array({1.1f, 2.2f, 3.3f}));
    DpDemo_BooleanArray booleanArray;
    this->readRecord(data, DpDemo::RecordId::BooleanArrayRecord, booleanArray, records);
    ASSERT_EQ(booleanArray, DpDemo_BooleanArray({true, false}));

    Fw::String stringElements[3];
    this->readArrayRecord(data, DpDemo::RecordId::StringArrayRecord, stringElements, 3, records);
    ASSERT_STREQ(stringElements[0].toChar(), "String array element 0");
    ASSERT_STREQ(stringElements[2].toChar(), "String array element 2");
    DpDemo_StringArray arrayElements[1];
    this->readArrayRecord(data, DpDemo::RecordId::ArrayArrayRecord, arrayElements, 1, records);
    ASSERT_STREQ(arrayElements[0][1].toChar(), "0 - String array record element 1");
    DpDemo_StructWithStringMembers structElements[2];
    this->readArrayRecord(data, DpDemo::RecordId::StructArrayRecord, structElements, 2, records);
    ASSERT_STREQ(structElements[1].get_stringMember().toChar(), "1 - String member");

    DpDemo_ArrayOfStringArray arrayOfStringArray;
    this->readRecord(data, DpDemo::RecordId::ArrayOfStringArrayRecord, arrayOfStringArray, records);
    ASSERT_STREQ(arrayOfStringArray[2][1].toChar(), "2 - String array element 1");
    DpDemo_ArrayOfStructs arrayOfStructs;
    this->readRecord(data, DpDemo::RecordId::ArrayOfStructsRecord, arrayOfStructs, records);
    ASSERT_STREQ(arrayOfStructs[2].get_stringMember().toChar(), "2 - String member");
    DpDemo_EnumArray enumArray;
    this->readRecord(data, DpDemo::RecordId::EnumArrayRecord, enumArray, records);
    ASSERT_EQ(enumArray, DpDemo_EnumArray({DpDemo_ColorEnum::RED, DpDemo_ColorEnum::GREEN, DpDemo_ColorEnum::BLUE}));
    DpDemo_StructWithEverything everything;
    this->readRecord(data, DpDemo::RecordId::StructWithEverythingRecord, everything, records);
    ASSERT_EQ(everything.get_enumMember(), color);
    ASSERT_EQ(everything.get_integerMember(), -1);
    ASSERT_STREQ(everything.get_stringMember().toChar(), "String Member");

    // The product holds exactly the announced records and nothing else
    ASSERT_EQ(records, RECORD_COUNT);
    ASSERT_EQ(data.getDeserializeSizeLeft(), 0U);
}

}  // namespace Ref
