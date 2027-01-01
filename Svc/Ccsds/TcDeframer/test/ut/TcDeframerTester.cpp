// ======================================================================
// \title  TcDeframerTester.cpp
// \author thomas-bc
// \brief  cpp file for TcDeframer component test harness implementation class
// ======================================================================

#include "TcDeframerTester.hpp"
#include "STest/Random/Random.hpp"
#include "Svc/Ccsds/Types/FppConstantsAc.hpp"
#include "Svc/Ccsds/Types/TCHeaderSerializableAc.hpp"
#include "Svc/Ccsds/Types/TCTrailerSerializableAc.hpp"
#include "Svc/Ccsds/Types/TfvnEnumAc.hpp"
#include "Svc/Ccsds/Utils/CRC16.hpp"

namespace Svc {

namespace Ccsds {

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

TcDeframerTester ::TcDeframerTester()
    : TcDeframerGTestBase("TcDeframerTester", TcDeframerTester::MAX_HISTORY_SIZE), component("TcDeframer") {
    this->initComponents();
    this->connectPorts();
}

TcDeframerTester ::~TcDeframerTester() {}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void TcDeframerTester::testDataReturn() {
    U8 data[1] = {0};
    Fw::Buffer buffer(data, sizeof(data));
    ComCfg::FrameContext nullContext;
    this->invoke_to_dataReturnIn(0, buffer, nullContext);
    ASSERT_from_dataReturnOut_SIZE(1);  // incoming buffer should be deallocated
    ASSERT_FROM_PORT_HISTORY_SIZE(1);   // only port call
    ASSERT_EQ(this->fromPortHistory_dataReturnOut->at(0).data.getData(), data);
    ASSERT_EQ(this->fromPortHistory_dataReturnOut->at(0).data.getSize(), sizeof(data));
    ASSERT_EQ(this->fromPortHistory_dataReturnOut->at(0).context, nullContext);
}

void TcDeframerTester::testNominalDeframing() {
    // Frame: 5 bytes (header) + bytes (data) + 2 bytes (trailer)
    U16 scId = static_cast<U16>(STest::Random::lowerUpper(0, 0x3FF));       // random 10 bit Spacecraft ID
    U8 vcId = static_cast<U8>(STest::Random::lowerUpper(0, 0x3F));          // random 6 bit virtual channel ID
    U8 seqCount = static_cast<U8>(STest::Random::lowerUpper(0, 0xFF));      // random 8 bit sequence count
    U8 payloadLength = static_cast<U8>(STest::Random::lowerUpper(1, 200));  // bytes of data, random length
    U8 payload[payloadLength];
    // Initialize payload with some data
    for (FwIndexType i = 0; i < payloadLength; i++) {
        payload[i] = static_cast<U8>(i % std::numeric_limits<U8>::max());
    }

    Fw::Buffer buffer = this->assembleFrameBuffer(payload, payloadLength, scId, vcId, seqCount);
    ComCfg::FrameContext nullContext;

    this->setComponentState(scId, vcId, seqCount);
    this->invoke_to_dataIn(0, buffer, nullContext);

    ASSERT_from_dataOut_SIZE(1);
    ASSERT_FROM_PORT_HISTORY_SIZE(1);  // only one port call
    Fw::Buffer outBuffer = this->fromPortHistory_dataOut->at(0).data;
    ASSERT_EQ(outBuffer.getSize(), payloadLength);
    for (FwIndexType i = 0; i < payloadLength; i++) {
        ASSERT_EQ(outBuffer.getData()[i], payload[i]);
    }
    // The frame's VCID is carried on the emitted context: Svc.Ccsds.AesGcmDecryptor builds its
    // AAD from this field, so a frame on VC != 0 fails its MAC check if it is not set here
    ASSERT_EQ(this->fromPortHistory_dataOut->at(0).context.get_vcId(), vcId);
}

void TcDeframerTester::testInvalidScId() {
    // Frame: 5 bytes (header) + 1 byte (data) + 2 bytes (trailer)
    U16 scId = static_cast<U16>(STest::Random::lowerUpper(1, 0x3FF));    // random 10 bit Spacecraft ID
    U8 dataLength = static_cast<U8>(STest::Random::lowerUpper(1, 200));  // bytes of data, random length
    U8 data[dataLength];

    // Assemble frame with incorrect scId value
    Fw::Buffer buffer = this->assembleFrameBuffer(data, dataLength, static_cast<U16>(scId - 1));
    ComCfg::FrameContext nullContext;

    this->setComponentState(scId);
    this->invoke_to_dataIn(0, buffer, nullContext);

    ASSERT_from_dataOut_SIZE(0);
    ASSERT_from_dataReturnOut_SIZE(1);  // invalid buffer was deallocated
    ASSERT_FROM_PORT_HISTORY_SIZE(2);   // two port calls, one for dataReturn, one for errorNotify
    ASSERT_from_errorNotify(0, Svc::Ccsds::FrameError::TC_INVALID_SCID);  // errorNotify port called with invalid SCID
    ASSERT_EQ(this->fromPortHistory_dataReturnOut->at(0).data.getData(), buffer.getData());
    ASSERT_EQ(this->fromPortHistory_dataReturnOut->at(0).data.getSize(), buffer.getSize());
    ASSERT_EVENTS_SIZE(1);                      // exactly 1 event emitted
    ASSERT_EVENTS_InvalidSpacecraftId_SIZE(1);  // event was emitted for invalid spacecraft ID
    ASSERT_EVENTS_InvalidSpacecraftId(0, static_cast<U16>(scId - 1),
                                      scId);  // event was emitted for invalid spacecraft ID
}

void TcDeframerTester::testInvalidVcId() {
    U8 vcId = static_cast<U8>(STest::Random::lowerUpper(1, 0x3F));       // random 6 bit VCID
    U8 dataLength = static_cast<U8>(STest::Random::lowerUpper(1, 200));  // bytes of data, random length
    U8 data[dataLength];

    // Assemble frame with incorrect vcId value
    Fw::Buffer buffer = this->assembleFrameBuffer(data, dataLength, 0, static_cast<U8>(vcId - 1));
    ComCfg::FrameContext nullContext;

    this->setComponentState(0, vcId, 0, false);  // set the component in mode where only one VCID is accepted
    this->invoke_to_dataIn(0, buffer, nullContext);

    ASSERT_from_dataOut_SIZE(0);
    ASSERT_from_dataReturnOut_SIZE(1);  // invalid buffer was deallocated
    ASSERT_FROM_PORT_HISTORY_SIZE(2);   // two port calls, one for dataReturn, one for errorNotify
    ASSERT_from_errorNotify(0, Svc::Ccsds::FrameError::TC_INVALID_VCID);  // errorNotify port called with invalid VCID
    ASSERT_EQ(this->fromPortHistory_dataReturnOut->at(0).data.getData(), buffer.getData());
    ASSERT_EQ(this->fromPortHistory_dataReturnOut->at(0).data.getSize(), buffer.getSize());
    ASSERT_EVENTS_SIZE(1);                                           // exactly 1 event emitted
    ASSERT_EVENTS_InvalidVcId_SIZE(1);                               // event was emitted for invalid VCID
    ASSERT_EVENTS_InvalidVcId(0, static_cast<U16>(vcId - 1), vcId);  // event was emitted for invalid VCID
}

void TcDeframerTester::testInvalidLengthToken() {
    U8 dataLength = static_cast<U8>(STest::Random::lowerUpper(1, 200));  // bytes of data, random length
    U8 data[dataLength];
    U8 incorrectLengthToken = static_cast<U8>(dataLength + TCHeader::SERIALIZED_SIZE + TCTrailer::SERIALIZED_SIZE + 1);

    Fw::Buffer buffer = this->assembleFrameBuffer(data, dataLength);
    buffer.getData()[3] = incorrectLengthToken;  // Override length token to invalid value
    ComCfg::FrameContext nullContext;

    this->setComponentState();
    this->invoke_to_dataIn(0, buffer, nullContext);

    ASSERT_from_dataOut_SIZE(0);
    ASSERT_from_dataReturnOut_SIZE(1);  // invalid buffer was deallocated
    ASSERT_FROM_PORT_HISTORY_SIZE(2);   // two port calls, one for dataReturn, one for errorNotify
    ASSERT_from_errorNotify(0, Svc::Ccsds::FrameError::TC_INVALID_LENGTH);
    ASSERT_EQ(this->fromPortHistory_dataReturnOut->at(0).data.getData(), buffer.getData());
    ASSERT_EQ(this->fromPortHistory_dataReturnOut->at(0).data.getSize(), buffer.getSize());
    ASSERT_EVENTS_SIZE(1);                     // exactly 1 event emitted
    ASSERT_EVENTS_InvalidFrameLength_SIZE(1);  // event was emitted for invalid frame length
    // event logs size in bytes which is length token + 1
    ASSERT_EVENTS_InvalidFrameLength(
        0, static_cast<U16>(incorrectLengthToken + 1),
        static_cast<FwSizeType>(dataLength + TCHeader::SERIALIZED_SIZE + TCTrailer::SERIALIZED_SIZE));
}

void TcDeframerTester::testFrameTooShort() {
    // A header and a trailer with no data field: the largest buffer that is too short to deframe
    U8 data[TCHeader::SERIALIZED_SIZE + TCTrailer::SERIALIZED_SIZE] = {};
    const FwSizeType sizes[] = {0, 1, sizeof(data) - 1, sizeof(data)};
    ComCfg::FrameContext nullContext;
    this->setComponentState();

    for (FwSizeType i = 0; i < FW_NUM_ARRAY_ELEMENTS(sizes); i++) {
        this->clearHistory();
        Fw::Buffer buffer(data, sizes[i]);
        this->invoke_to_dataIn(0, buffer, nullContext);

        ASSERT_from_dataOut_SIZE(0);
        ASSERT_from_dataReturnOut_SIZE(1);  // short buffer was returned
        ASSERT_FROM_PORT_HISTORY_SIZE(2);   // two port calls, one for dataReturn, one for errorNotify
        ASSERT_from_errorNotify(0, Svc::Ccsds::FrameError::TC_INVALID_LENGTH);
        ASSERT_EQ(this->fromPortHistory_dataReturnOut->at(0).data.getData(), buffer.getData());
        ASSERT_EQ(this->fromPortHistory_dataReturnOut->at(0).data.getSize(), sizes[i]);
        ASSERT_EVENTS_SIZE(1);  // exactly 1 event emitted
        ASSERT_EVENTS_InvalidPacket_SIZE(1);
    }
}

void TcDeframerTester::testInvalidCrc() {
    U8 dataLength = static_cast<U8>(STest::Random::lowerUpper(1, 200));  // bytes of data, random length
    U8 data[dataLength];

    Fw::Buffer buffer = this->assembleFrameBuffer(data, dataLength);
    // Increment CRC to corrupt its value
    buffer.getData()[TCHeader::SERIALIZED_SIZE + dataLength + 1]++;
    ComCfg::FrameContext nullContext;

    this->setComponentState();
    this->invoke_to_dataIn(0, buffer, nullContext);

    // Invalid CRC drops the frame
    ASSERT_from_dataOut_SIZE(0);
    ASSERT_from_dataReturnOut_SIZE(1);
    ASSERT_FROM_PORT_HISTORY_SIZE(2);  // two port calls, one for dataReturn, one for errorNotify
    ASSERT_from_errorNotify(0, Svc::Ccsds::FrameError::TC_INVALID_CRC);
    ASSERT_EQ(this->fromPortHistory_dataReturnOut->at(0).data.getData(), buffer.getData());
    ASSERT_EQ(this->fromPortHistory_dataReturnOut->at(0).data.getSize(), buffer.getSize());
    ASSERT_EVENTS_SIZE(1);  // exactly 1 event emitted
    ASSERT_EVENTS_InvalidCrc_SIZE(1);
}

void TcDeframerTester::testInvalidTfvn() {
    U8 data[10] = {};
    ComCfg::FrameContext nullContext;
    this->setComponentState();

    for (U8 tfvn = 1; tfvn <= 3; tfvn++) {
        this->clearHistory();
        Fw::Buffer buffer = this->assembleFrameBuffer(data, sizeof(data));
        this->setHeaderFlags(buffer, static_cast<U16>(tfvn << TCSubfields::FrameVersionOffset));

        this->invoke_to_dataIn(0, buffer, nullContext);

        this->assertFrameDropped(buffer, Svc::Ccsds::FrameError::TC_INVALID_VERSION);
        ASSERT_EVENTS_InvalidTfvn_SIZE(1);
        ASSERT_EVENTS_InvalidTfvn(0, tfvn, static_cast<U8>(Tfvn::TM_TC));
    }
}

void TcDeframerTester::testCheckPrecedence() {
    U8 data[10] = {};
    ComCfg::FrameContext nullContext;
    const U16 scid = 0x123;
    const U8 vcid = 5;
    this->setComponentState(scid, vcid, 0, false);

    // Wrong version number and wrong spacecraft ID: the version number is reported
    Fw::Buffer buffer = this->assembleFrameBuffer(data, sizeof(data), scid + 1, vcid);
    this->setHeaderFlags(buffer, static_cast<U16>(1 << TCSubfields::FrameVersionOffset));
    this->invoke_to_dataIn(0, buffer, nullContext);
    this->assertFrameDropped(buffer, Svc::Ccsds::FrameError::TC_INVALID_VERSION);
    ASSERT_EVENTS_InvalidTfvn_SIZE(1);

    // Control command frame on the wrong virtual channel: the virtual channel is reported
    this->clearHistory();
    buffer = this->assembleFrameBuffer(data, sizeof(data), scid, vcid + 1);
    this->setHeaderFlags(buffer, TCSubfields::ControlFlagMask);
    this->invoke_to_dataIn(0, buffer, nullContext);
    this->assertFrameDropped(buffer, Svc::Ccsds::FrameError::TC_INVALID_VCID);
    ASSERT_EVENTS_InvalidVcId_SIZE(1);

    // Control command frame with a wrong checksum: the checksum is reported
    this->clearHistory();
    buffer = this->assembleFrameBuffer(data, sizeof(data), scid, vcid);
    this->setHeaderFlags(buffer, TCSubfields::ControlFlagMask);
    buffer.getData()[buffer.getSize() - 1] = static_cast<U8>(~buffer.getData()[buffer.getSize() - 1]);
    this->invoke_to_dataIn(0, buffer, nullContext);
    this->assertFrameDropped(buffer, Svc::Ccsds::FrameError::TC_INVALID_CRC);
    ASSERT_EVENTS_InvalidCrc_SIZE(1);
}

void TcDeframerTester::testControlCommandFrame() {
    U8 data[10] = {};
    ComCfg::FrameContext nullContext;
    this->setComponentState();

    // Type-BC and Type-AC frames: control command flag set, with and without the bypass flag
    const U16 flags[] = {TCSubfields::ControlFlagMask, TCSubfields::ControlFlagMask | TCSubfields::BypassFlagMask};
    for (FwSizeType i = 0; i < FW_NUM_ARRAY_ELEMENTS(flags); i++) {
        this->clearHistory();
        Fw::Buffer buffer = this->assembleFrameBuffer(data, sizeof(data));
        this->setHeaderFlags(buffer, flags[i]);

        this->invoke_to_dataIn(0, buffer, nullContext);

        this->assertFrameDropped(buffer, Svc::Ccsds::FrameError::TC_UNSUPPORTED_CONTROL_COMMAND);
        ASSERT_EVENTS_UnsupportedControlCommand_SIZE(1);
    }

    // The bypass flag alone (Type-BD) is deframed
    this->clearHistory();
    Fw::Buffer buffer = this->assembleFrameBuffer(data, sizeof(data));
    this->setHeaderFlags(buffer, TCSubfields::BypassFlagMask);
    this->invoke_to_dataIn(0, buffer, nullContext);
    ASSERT_from_dataOut_SIZE(1);
    ASSERT_FROM_PORT_HISTORY_SIZE(1);
    ASSERT_EVENTS_SIZE(0);
}

void TcDeframerTester::testEmptyDataField() {
    // A valid 7-octet frame (header and trailer, no data field) in a buffer one byte longer than the frame
    U8 data[1] = {};
    Fw::Buffer frame = this->assembleFrameBuffer(data, 0);
    const FwSizeType frameLength = TCHeader::SERIALIZED_SIZE + TCTrailer::SERIALIZED_SIZE;
    ASSERT_EQ(frame.getSize(), frameLength);
    Fw::Buffer buffer(frame.getData(), frameLength + 1);
    ComCfg::FrameContext nullContext;

    this->setComponentState();
    this->invoke_to_dataIn(0, buffer, nullContext);

    this->assertFrameDropped(buffer, Svc::Ccsds::FrameError::TC_INVALID_LENGTH);
    ASSERT_EVENTS_InvalidFrameLength_SIZE(1);
    ASSERT_EVENTS_InvalidFrameLength(0, static_cast<U16>(frameLength), frameLength + 1);
}

void TcDeframerTester::setHeaderFlags(Fw::Buffer& buffer, U16 flags) {
    const U32 crcOffset = static_cast<U32>(buffer.getSize() - TCTrailer::SERIALIZED_SIZE);
    buffer.getData()[0] = static_cast<U8>(buffer.getData()[0] | static_cast<U8>(flags >> 8));
    const U16 crc = Ccsds::Utils::CRC16::compute(buffer.getData(), crcOffset);
    buffer.getData()[crcOffset] = static_cast<U8>(crc >> 8);
    buffer.getData()[crcOffset + 1] = static_cast<U8>(crc & 0xFF);
}

void TcDeframerTester::assertFrameDropped(const Fw::Buffer& buffer, Svc::Ccsds::FrameError error) {
    ASSERT_from_dataOut_SIZE(0);
    ASSERT_from_dataReturnOut_SIZE(1);
    ASSERT_FROM_PORT_HISTORY_SIZE(2);  // two port calls, one for dataReturn, one for errorNotify
    ASSERT_from_errorNotify(0, error);
    ASSERT_EQ(this->fromPortHistory_dataReturnOut->at(0).data.getData(), buffer.getData());
    ASSERT_EQ(this->fromPortHistory_dataReturnOut->at(0).data.getSize(), buffer.getSize());
    ASSERT_EVENTS_SIZE(1);  // exactly 1 event emitted
}

void TcDeframerTester::setComponentState(U16 scid, U8 vcid, U8 sequenceNumber, bool acceptAllVcid) {
    this->component.configure(vcid, scid, acceptAllVcid);
}

Fw::Buffer TcDeframerTester::assembleFrameBuffer(U8* data, U8 dataLength, U16 scid, U8 vcid, U8 seqNumber) {
    ::memset(this->m_frameData, 0, sizeof(this->m_frameData));
    U16 frameLength = static_cast<U16>(TCHeader::SERIALIZED_SIZE + dataLength + TCTrailer::SERIALIZED_SIZE);
    U16 frameLengthToken = static_cast<U16>(frameLength - 1);  // length token is length - 1
    // Header
    this->m_frameData[0] = static_cast<U8>(scid >> 8);
    this->m_frameData[1] = static_cast<U8>(scid & 0xFF);
    this->m_frameData[2] = static_cast<U8>((vcid << 2) | static_cast<U8>((frameLengthToken >> 8) & 0x03));
    this->m_frameData[3] = static_cast<U8>(frameLengthToken & 0xFF);
    this->m_frameData[4] = seqNumber;

    // Data
    memcpy(&this->m_frameData[TCHeader::SERIALIZED_SIZE], data, dataLength);

    // CRC trailer
    U16 crc = Ccsds::Utils::CRC16::compute(this->m_frameData, TCHeader::SERIALIZED_SIZE + dataLength);
    this->m_frameData[TCHeader::SERIALIZED_SIZE + dataLength] = static_cast<U8>(crc >> 8);
    this->m_frameData[TCHeader::SERIALIZED_SIZE + dataLength + 1] = static_cast<U8>(crc & 0xFF);

    return Fw::Buffer(this->m_frameData, frameLength);
}

}  // namespace Ccsds
}  // namespace Svc
