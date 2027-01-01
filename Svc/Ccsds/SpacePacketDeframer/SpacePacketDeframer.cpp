// ======================================================================
// \title  SpacePacketDeframer.cpp
// \author thomas-bc
// \brief  cpp file for SpacePacketDeframer component implementation class
// ======================================================================

#include "Svc/Ccsds/SpacePacketDeframer/SpacePacketDeframer.hpp"
#include "Svc/Ccsds/Types/FppConstantsAc.hpp"
#include "Svc/Ccsds/Types/SpacePacketHeaderSerializableAc.hpp"

namespace Svc {

namespace Ccsds {

// ----------------------------------------------------------------------
// Component construction and destruction
// ----------------------------------------------------------------------

SpacePacketDeframer ::SpacePacketDeframer(const char* const compName) : SpacePacketDeframerComponentBase(compName) {}

SpacePacketDeframer ::~SpacePacketDeframer() {}

namespace {

bool isValidPacketVersionNumber(const SpacePacketHeader& header) {
    const U16 packetIdentification = header.get_packetIdentification();
    const U16 pvn = (packetIdentification & SpacePacketSubfields::PvnMask) >> SpacePacketSubfields::PvnOffset;
    return pvn == static_cast<U16>(ComCfg::Pvn::SPACE_PACKET_PROTOCOL);
}

}  // namespace

// ----------------------------------------------------------------------
// Handler implementations for typed input ports
// ----------------------------------------------------------------------

void SpacePacketDeframer ::dataIn_handler(FwIndexType portNum, Fw::Buffer& data, const ComCfg::FrameContext& context) {
    // ################################
    // CCSDS SpacePacket Format:
    // 6 octets - Primary Header
    // 0-65536 octets - Data Field (with optional secondary header)

    // CCSDS SpacePacket Primary Header:
    //  3b - 000 - (PVN) Packet Version Number
    //  1b - 0/1 - (PT) Packet Type
    //  1b - 0/1 - (SHF) Secondary Header Flag
    // 11b - n/a - (APID) Application Process ID
    //  2b - 00/01/10/11 - Sequence Flag
    // 14b - n/a - Sequence Count
    // 16b - n/a - Packet Data Length
    // ################################

    // Check size and drop packets that are too-small
    if (data.getSize() <= SpacePacketHeader::SERIALIZED_SIZE) {
        this->log_WARNING_HI_InvalidPacket();
        if (this->isConnected_errorNotify_OutputPort(0)) {
            this->errorNotify_out(0, Svc::Ccsds::FrameError::SP_INVALID_PACKET);
        }
        this->dataReturnOut_out(0, data, context);  // Drop the packet
        return;
    }

    SpacePacketHeader header;
    Fw::SerializeStatus status = data.getDeserializer().deserializeTo(header);
    // Deserialization can still fail if the buffer is malformed despite passing the size check
    if (status != Fw::FW_SERIALIZE_OK) {
        this->log_WARNING_HI_InvalidPacket();
        if (this->isConnected_errorNotify_OutputPort(0)) {
            this->errorNotify_out(0, Svc::Ccsds::FrameError::SP_INVALID_PACKET);
        }
        this->dataReturnOut_out(0, data, context);  // Drop the packet
        return;
    }

    if (!isValidPacketVersionNumber(header)) {
        this->log_WARNING_HI_InvalidPacket();
        if (this->isConnected_errorNotify_OutputPort(0)) {
            this->errorNotify_out(0, Svc::Ccsds::FrameError::SP_INVALID_PACKET);
        }
        this->dataReturnOut_out(0, data, context);  // Drop the packet
        return;
    }

    // Widen to U32 before adding 1 to prevent U16 truncation to 0 when packetDataLength == 0xFFFF (max U16 value).
    // This is a undefined behavior condition in C++.
    const U32 pkt_length = static_cast<U32>(header.get_packetDataLength()) + 1U;
    if ((pkt_length > data.getSize() - SpacePacketHeader::SERIALIZED_SIZE) ||
        (pkt_length > std::numeric_limits<FwSizeType>::max())) {
        FwSizeType maxDataAvailable = data.getSize() - SpacePacketHeader::SERIALIZED_SIZE;
        this->log_WARNING_HI_InvalidLength(pkt_length, maxDataAvailable);
        if (this->isConnected_errorNotify_OutputPort(0)) {
            this->errorNotify_out(0, Svc::Ccsds::FrameError::SP_INVALID_LENGTH);
        }
        this->dataReturnOut_out(0, data, context);  // Drop the packet
        return;
    }

    U16 apidValue = header.get_packetIdentification() & SpacePacketSubfields::ApidMask;
    // Idle Packets (APID all ones, which equals the APID mask) carry no user data and are discarded
    if (apidValue == SpacePacketSubfields::ApidMask) {
        this->dataReturnOut_out(0, data, context);
        return;
    }
    ComCfg::Apid::T apid = ComCfg::Apid::isValid(apidValue) ? static_cast<ComCfg::Apid::T>(apidValue)
                                                            : ComCfg::Apid::INVALID_UNINITIALIZED;
    ComCfg::FrameContext contextCopy = context;
    contextCopy.set_apid(apid);

    // Extract packet type
    U8 pktType = static_cast<U8>((header.get_packetIdentification() & SpacePacketSubfields::PktTypeMask) >>
                                 SpacePacketSubfields::PktTypeOffset);
    contextCopy.set_pktType(static_cast<ComCfg::SppPacketType::T>(pktType));

    // Extract secondary header flag
    bool hasSecHdr = (header.get_packetIdentification() & SpacePacketSubfields::SecHdrMask) != 0;
    contextCopy.set_hasSecHdr(hasSecHdr);

    // Extract sequence flags
    U8 sequenceFlags = static_cast<U8>((header.get_packetSequenceControl() & SpacePacketSubfields::SeqFlagsMask) >>
                                       SpacePacketSubfields::SeqFlagsOffset);
    contextCopy.set_sequenceFlags(sequenceFlags);

    // Validate the sequence count (e.g. with the ApidManager), only if the port is connected
    U16 receivedSequenceCount = header.get_packetSequenceControl() & SpacePacketSubfields::SeqCountMask;
    if (this->isConnected_validateApidSeqCount_OutputPort(0)) {
        (void)this->validateApidSeqCount_out(0, apid, receivedSequenceCount);
    }
    contextCopy.set_sequenceCount(receivedSequenceCount);

    // Set data buffer to be of the encapsulated data: HEADER (6 bytes) | PACKET DATA
    data.advance(SpacePacketHeader::SERIALIZED_SIZE);
    data.setSize(pkt_length);

    this->dataOut_out(0, data, contextCopy);
}

void SpacePacketDeframer ::dataReturnIn_handler(FwIndexType portNum,
                                                Fw::Buffer& data,
                                                const ComCfg::FrameContext& context) {
    this->dataReturnOut_out(0, data, context);
}

}  // namespace Ccsds
}  // namespace Svc
