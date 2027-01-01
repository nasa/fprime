// ======================================================================
// \title  SpacePacketFramerTester.cpp
// \author thomas-bc
// \brief  cpp file for SpacePacketFramer component test harness implementation class
// ======================================================================

#include "SpacePacketFramerTester.hpp"
#include <cstring>
#include <limits>
#include <string>
#include "STest/Random/Random.hpp"
#include "Svc/Ccsds/TestUtils/TestUtils.hpp"
#include "Svc/Ccsds/Types/FppConstantsAc.hpp"

namespace Svc {

namespace Ccsds {

//! Largest packet data field, in bytes
static const FwSizeType MAX_PACKET_DATA_SIZE = std::numeric_limits<U16>::max();
//! Largest APID that fits the 11-bit APID field
static const U16 MAX_APID = SpacePacketSubfields::ApidMask;
//! Payload one byte past the largest packet data field
static U8 s_largePayload[MAX_PACKET_DATA_SIZE + 1];
//! Frame storage for the large payload
static U8 s_largeFrame[SpacePacketHeader::SERIALIZED_SIZE + sizeof(s_largePayload)];

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

SpacePacketFramerTester ::SpacePacketFramerTester()
    : SpacePacketFramerGTestBase("SpacePacketFramerTester", SpacePacketFramerTester::MAX_HISTORY_SIZE),
      component("SpacePacketFramer") {
    this->initComponents();
    this->connectPorts();
}

SpacePacketFramerTester ::~SpacePacketFramerTester() {}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void SpacePacketFramerTester::testComStatusPassthrough() {
    // Simulate a comStatusIn event and check comStatusOut
    Fw::Success status = Fw::Success::SUCCESS;
    this->invoke_to_comStatusIn(0, status);
    ASSERT_from_comStatusOut_SIZE(1);
    ASSERT_EQ(this->fromPortHistory_comStatusOut->at(0).condition, status);
    this->clearHistory();
    status = Fw::Success::FAILURE;
    this->invoke_to_comStatusIn(0, status);
    ASSERT_from_comStatusOut_SIZE(1);
    ASSERT_EQ(this->fromPortHistory_comStatusOut->at(0).condition, status);
}

void SpacePacketFramerTester::testDataReturnPassthrough() {
    // Simulate a dataReturnIn event and check bufferDeallocate_out
    U8 data[8] = {0};
    Fw::Buffer buffer(data, sizeof(data));
    ComCfg::FrameContext context;
    this->invoke_to_dataReturnIn(0, buffer, context);
    ASSERT_from_bufferDeallocate_SIZE(1);
    ASSERT_EQ(this->fromPortHistory_bufferDeallocate->at(0).fwBuffer.getData(), data);
    ASSERT_EQ(this->fromPortHistory_bufferDeallocate->at(0).fwBuffer.getSize(), sizeof(data));
}

void SpacePacketFramerTester::testNominalFraming() {
    // Simulate framing a buffer and check output
    U8 payload[16];
    for (U32 i = 0; i < sizeof(payload); ++i) {
        payload[i] = static_cast<U8>(STest::Random::lowerUpper(0, 0xFF));
    }
    Fw::Buffer data(payload, sizeof(payload));
    const auto apidOption = CcsdsTestUtils::getRandomApid();
    if (!apidOption.has_value()) {
        GTEST_SKIP() << "Could not find a valid APID\n";
    }
    const auto apid = apidOption.value();
    // Set packet type to SPP_COMMAND
    ComCfg::SppPacketType::T pktType = ComCfg::SppPacketType::SPP_COMMAND;
    // Choose a random 14-bit sequence count
    U16 seqCount = static_cast<U16>(STest::Random::lowerUpper(0, 0x3FFF));
    // Choose a random secondary header flag
    bool hasSecHdr = static_cast<bool>(STest::Random::lowerUpper(0, 1));
    // Choose random 2-bit sequence flags
    U8 seqFlags = static_cast<U8>(STest::Random::lowerUpper(0, 3));
    ComCfg::FrameContext context;
    context.set_apid(apid);
    context.set_pktType(pktType);
    context.set_hasSecHdr(hasSecHdr);
    context.set_sequenceFlags(seqFlags);
    this->m_nextSeqCount = seqCount;  // seqCount to be returned by getApidSeqCount output port

    this->invoke_to_dataIn(0, data, context);

    // Check dataOut
    ASSERT_from_dataOut_SIZE(1);
    Fw::Buffer outBuffer = this->fromPortHistory_dataOut->at(0).data;
    ASSERT_EQ(outBuffer.getSize(), sizeof(payload) + SpacePacketHeader::SERIALIZED_SIZE);

    // Deserialize and verify the SpacePacket header
    SpacePacketHeader header;
    ASSERT_EQ(outBuffer.getDeserializer().deserializeTo(header), Fw::FW_SERIALIZE_OK);

    // Verify APID in packetIdentification
    U16 extractedApid = header.get_packetIdentification() & SpacePacketSubfields::ApidMask;
    ASSERT_EQ(extractedApid, apid);

    // Verify SPP packet type in packetIdentification
    U16 extractedPktType = static_cast<U16>((header.get_packetIdentification() & SpacePacketSubfields::PktTypeMask) >>
                                            SpacePacketSubfields::PktTypeOffset);
    ASSERT_EQ(extractedPktType, static_cast<U16>(pktType));

    // Verify secondary header flag in packetIdentification
    U16 extractedSecHdr = static_cast<U16>((header.get_packetIdentification() & SpacePacketSubfields::SecHdrMask) >>
                                           SpacePacketSubfields::SecHdrOffset);
    ASSERT_EQ(extractedSecHdr, hasSecHdr ? 1 : 0);

    // Verify sequence flags in packetSequenceControl
    U8 extractedSeqFlags = static_cast<U8>((header.get_packetSequenceControl() & SpacePacketSubfields::SeqFlagsMask) >>
                                           SpacePacketSubfields::SeqFlagsOffset);
    ASSERT_EQ(extractedSeqFlags, seqFlags);

    // Verify sequence count in packetSequenceControl
    U16 extractedSeqCount = header.get_packetSequenceControl() & SpacePacketSubfields::SeqCountMask;
    ASSERT_EQ(extractedSeqCount, seqCount);

    // Check that the payload is present at the correct offset
    for (U32 i = 0; i < sizeof(payload); ++i) {
        ASSERT_EQ(outBuffer.getData()[SpacePacketHeader::SERIALIZED_SIZE + i], payload[i]);
    }
    // Check that dataReturnOut is called for the original buffer
    ASSERT_from_dataReturnOut_SIZE(1);
    ASSERT_EQ(this->fromPortHistory_dataReturnOut->at(0).data.getData(), payload);
    ASSERT_EQ(this->fromPortHistory_dataReturnOut->at(0).data.getSize(), sizeof(payload));
}

void SpacePacketFramerTester ::testOversizedAllocatorBufferIsTrimmed() {
    U8 payload[16];
    for (U32 i = 0; i < sizeof(payload); ++i) {
        payload[i] = static_cast<U8>(STest::Random::lowerUpper(0, 0xFF));
    }
    Fw::Buffer data(payload, sizeof(payload));
    ComCfg::FrameContext context;
    context.set_apid(static_cast<ComCfg::Apid::T>(0x01));
    this->m_nextSeqCount = 0;

    // Signal the allocator handler to return a larger-than-needed buffer,
    // simulating a BufferManager bin that is bigger than the exact packet size.
    this->m_useOversizedAlloc = true;
    this->invoke_to_dataIn(0, data, context);
    this->m_useOversizedAlloc = false;

    ASSERT_from_dataOut_SIZE(1);
    ASSERT_from_dataReturnOut_SIZE(1);

    const FwSizeType expectedFrameSize = sizeof(payload) + SpacePacketHeader::SERIALIZED_SIZE;

    Fw::Buffer outBuffer = this->fromPortHistory_dataOut->at(0).data;
    // If setSize() is missing from SpacePacketFramer, getSize() returns the
    // oversized allocation (2 * expectedFrameSize) and this assertion fails.
    ASSERT_EQ(outBuffer.getSize(), expectedFrameSize);
    ASSERT_from_comStatusOut_SIZE(0);  // Frame produced: status is reported by the downstream component
}

void SpacePacketFramerTester ::testInvalidAllocationEmitsComStatus() {
    U8 payload[16] = {0};
    Fw::Buffer data(payload, sizeof(payload));
    ComCfg::FrameContext context;

    this->m_useInvalidAlloc = true;
    this->invoke_to_dataIn(0, data, context);
    this->m_useInvalidAlloc = false;

    ASSERT_from_dataOut_SIZE(0);           // No frame produced
    ASSERT_from_bufferDeallocate_SIZE(0);  // Nothing to deallocate for an invalid buffer
    ASSERT_from_dataReturnOut_SIZE(1);     // Input buffer returned to sender
    ASSERT_from_dataReturnOut(0, data, context);
    ASSERT_EVENTS_NoBufferAvailable_SIZE(1);
    // Zero frames produced: exactly one SUCCESS so ComQueue keeps sending
    ASSERT_from_comStatusOut_SIZE(1);
    ASSERT_from_comStatusOut(0, Fw::Success(Fw::Success::SUCCESS));
}

void SpacePacketFramerTester ::testUndersizedAllocationEmitsComStatus() {
    U8 payload[16] = {0};
    Fw::Buffer data(payload, sizeof(payload));
    ComCfg::FrameContext context;

    this->m_useUndersizedAlloc = true;
    this->invoke_to_dataIn(0, data, context);
    this->m_useUndersizedAlloc = false;

    ASSERT_from_dataOut_SIZE(0);           // No frame produced
    ASSERT_from_bufferDeallocate_SIZE(1);  // Undersized but valid buffer is returned to the allocator
    ASSERT_from_bufferDeallocate(
        0, Fw::Buffer(this->m_internalDataBuffer, sizeof(payload) + SpacePacketHeader::SERIALIZED_SIZE - 1));
    ASSERT_from_dataReturnOut_SIZE(1);  // Input buffer returned to sender
    ASSERT_from_dataReturnOut(0, data, context);
    ASSERT_EVENTS_NoBufferAvailable_SIZE(1);
    ASSERT_from_comStatusOut_SIZE(1);
    ASSERT_from_comStatusOut(0, Fw::Success(Fw::Success::SUCCESS));
}

void SpacePacketFramerTester ::testDataSizeLimits() {
    for (FwSizeType i = 0; i < sizeof(s_largePayload); ++i) {
        s_largePayload[i] = static_cast<U8>(STest::Random::lowerUpper(0, 0xFF));
    }
    ComCfg::FrameContext context;
    context.set_apid(static_cast<ComCfg::Apid::T>(0x01));
    this->m_nextSeqCount = 0;
    this->m_useLargeAlloc = true;

    const FwSizeType limits[] = {1, MAX_PACKET_DATA_SIZE};
    for (const FwSizeType dataSize : limits) {
        this->clearHistory();
        Fw::Buffer data(s_largePayload, dataSize);
        this->invoke_to_dataIn(0, data, context);

        ASSERT_from_dataOut_SIZE(1);
        Fw::Buffer outBuffer = this->fromPortHistory_dataOut->at(0).data;
        ASSERT_EQ(outBuffer.getData(), s_largeFrame);
        ASSERT_EQ(outBuffer.getSize(), SpacePacketHeader::SERIALIZED_SIZE + dataSize);
        SpacePacketHeader header;
        ASSERT_EQ(outBuffer.getDeserializer().deserializeTo(header), Fw::FW_SERIALIZE_OK);
        // The length field holds the data size minus one
        ASSERT_EQ(header.get_packetDataLength(), dataSize - 1);
        ASSERT_EQ(::memcmp(outBuffer.getData() + SpacePacketHeader::SERIALIZED_SIZE, s_largePayload, dataSize), 0);
        ASSERT_from_dataReturnOut_SIZE(1);
        ASSERT_from_dataReturnOut(0, data, context);
    }
}

void SpacePacketFramerTester ::testDataSizePastLimits() {
    ComCfg::FrameContext context;
    context.set_apid(static_cast<ComCfg::Apid::T>(0x01));
    this->m_nextSeqCount = 0;
    this->m_useLargeAlloc = true;

    Fw::Buffer empty(s_largePayload, 0);
    ASSERT_DEATH_IF_SUPPORTED(this->invoke_to_dataIn(0, empty, context), "SpacePacketFramer.cpp");
    Fw::Buffer tooLarge(s_largePayload, MAX_PACKET_DATA_SIZE + 1);
    ASSERT_DEATH_IF_SUPPORTED(this->invoke_to_dataIn(0, tooLarge, context), "SpacePacketFramer.cpp");
}

void SpacePacketFramerTester ::testApidLimits() {
    U8 payload[] = {0xAB};
    Fw::Buffer data(payload, sizeof(payload));
    ComCfg::FrameContext context;
    this->m_nextSeqCount = 0;

    // Largest APID that fits the 11-bit field
    context.set_apid(static_cast<ComCfg::Apid::T>(MAX_APID));
    this->invoke_to_dataIn(0, data, context);
    ASSERT_from_dataOut_SIZE(1);
    Fw::Buffer outBuffer = this->fromPortHistory_dataOut->at(0).data;
    SpacePacketHeader header;
    ASSERT_EQ(outBuffer.getDeserializer().deserializeTo(header), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(header.get_packetIdentification() & MAX_APID, MAX_APID);

    // One past the field
    this->clearHistory();
    context.set_apid(static_cast<ComCfg::Apid::T>(MAX_APID + 1));
    // The APID check reports the rejected APID
    ASSERT_DEATH_IF_SUPPORTED(this->invoke_to_dataIn(0, data, context),
                              "SpacePacketFramer\\.cpp:[0-9]+\" " + std::to_string(MAX_APID + 1) + "\n");
}

// ----------------------------------------------------------------------
// Output port handler overrides
// ----------------------------------------------------------------------

U16 SpacePacketFramerTester ::from_getApidSeqCount_handler(FwIndexType portNum,
                                                           const ComCfg::Apid& apid,
                                                           U16 sequenceCount) {
    return this->m_nextSeqCount;
}

Fw::Buffer SpacePacketFramerTester ::from_bufferAllocate_handler(FwIndexType portNum, FwSizeType size) {
    if (this->m_useInvalidAlloc) {
        // Simulate an exhausted pool: return an invalid (empty) buffer
        return Fw::Buffer();
    }
    if (this->m_useLargeAlloc) {
        return Fw::Buffer(s_largeFrame, size);
    }
    FwSizeType allocation = (this->m_useOversizedAlloc) ? sizeof(this->m_internalDataBuffer) : size;
    if (this->m_useUndersizedAlloc) {
        allocation = size - 1;
    }
    return Fw::Buffer(this->m_internalDataBuffer, allocation);
}

}  // namespace Ccsds

}  // namespace Svc
