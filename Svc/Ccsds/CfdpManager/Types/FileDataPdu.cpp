// ======================================================================
// \title  FileDataPdu.cpp
// \author Brian Campuzano
// \brief  cpp file for CFDP File Data PDU
// ======================================================================

#include <Fw/Types/Assert.hpp>
#include <Svc/Ccsds/CfdpManager/Types/FileDataPdu.hpp>
#include <config/CfdpCfg.hpp>

namespace Svc {
namespace Ccsds {
namespace Cfdp {

void FileDataPdu::initialize(PduDirection direction,
                             Cfdp::Class::T txmMode,
                             EntityId sourceEid,
                             TransactionSeq transactionSeq,
                             EntityId destEid,
                             FileSize offset,
                             U16 dataSize,
                             const U8* data) {
    // A non-empty payload needs a backing buffer
    FW_ASSERT((dataSize == 0) || (data != nullptr), static_cast<FwAssertArgType>(dataSize));
    // Initialize header with PduTypeEnum::FILE_DATA type
    this->m_header.initialize(PduTypeEnum::FILE_DATA, direction, txmMode, sourceEid, transactionSeq, destEid);

    this->m_offset = offset;
    this->m_dataSize = dataSize;
    this->m_data = data;
}

U32 FileDataPdu::getBufferSize() const {
    U32 size = this->m_header.getBufferSize();

    // Offset field size depends on large file flag
    if (this->m_header.m_largeFileFlag == LargeFileFlag::LARGE_FILE_64_BIT) {
        size += static_cast<U32>(sizeof(U64));  // 8-byte offset
    } else {
        size += static_cast<U32>(sizeof(U32));  // 4-byte offset
    }

    size += this->m_dataSize;  // actual data
    return size;
}

U32 FileDataPdu::getMaxFileDataSize() {
    U32 size = this->m_header.getBufferSize();

    // Offset field size depends on large file flag
    if (this->m_header.m_largeFileFlag == LargeFileFlag::LARGE_FILE_64_BIT) {
        size += static_cast<U32>(sizeof(U64));  // 8-byte offset
    } else {
        size += static_cast<U32>(sizeof(U32));  // 4-byte offset
    }

    return MaxPduSize - size;
}

Fw::SerializeStatus FileDataPdu::toBuffer(Fw::Buffer& buffer) const {
    Fw::SerialBuffer serialBuffer(buffer.getData(), buffer.getSize());
    Fw::SerializeStatus status = this->toSerialBuffer(serialBuffer);
    if (status == Fw::FW_SERIALIZE_OK) {
        buffer.setSize(serialBuffer.getSize());
    }
    return status;
}

Fw::SerializeStatus FileDataPdu::fromBuffer(const Fw::Buffer& buffer) {
    // Create SerialBuffer from Buffer
    Fw::SerialBuffer serialBuffer(const_cast<Fw::Buffer&>(buffer).getData(), const_cast<Fw::Buffer&>(buffer).getSize());
    serialBuffer.fill();

    // Deserialize header first
    Fw::SerializeStatus status = this->m_header.fromSerialBuffer(serialBuffer);
    if (status != Fw::FW_SERIALIZE_OK) {
        return status;
    }

    // Validate this is a file data PDU
    if (this->m_header.m_pduType != PduType::PDU_TYPE_FILE_DATA) {
        return Fw::FW_DESERIALIZE_TYPE_MISMATCH;
    }

    // Set the type to PduTypeEnum::FILE_DATA since we've validated it
    this->m_header.m_type = PduTypeEnum::FILE_DATA;

    // Deserialize the file data body
    return this->fromSerialBuffer(serialBuffer);
}

Fw::SerializeStatus FileDataPdu::toSerialBuffer(Fw::SerialBuffer& serialBuffer) const {
    FW_ASSERT(this->m_header.m_type == PduTypeEnum::FILE_DATA);

    // Calculate PDU data length (everything after header)
    U32 dataLength = this->getBufferSize() - this->m_header.getBufferSize();

    // Update header with data length
    PduHeader headerCopy = this->m_header;
    headerCopy.setPduDataLength(static_cast<U16>(dataLength));

    // Serialize header
    Fw::SerializeStatus status = headerCopy.toSerialBuffer(serialBuffer);
    if (status != Fw::FW_SERIALIZE_OK) {
        return status;
    }

    // Serialize offset - size depends on large file flag
    if (this->m_header.m_largeFileFlag == LargeFileFlag::LARGE_FILE_64_BIT) {
        // Serialize as 8 bytes (64-bit)
        U64 offset64 = this->m_offset;
        status = serialBuffer.serializeFrom(offset64);
    } else {
        // Serialize as 4 bytes (32-bit)
        U32 offset32 = static_cast<U32>(this->m_offset);
        status = serialBuffer.serializeFrom(offset32);
    }
    if (status != Fw::FW_SERIALIZE_OK) {
        return status;
    }

    // Serialize file data (only if there is data to serialize)
    if (this->m_dataSize > 0) {
        status = serialBuffer.pushBytes(this->m_data, this->m_dataSize);
        if (status != Fw::FW_SERIALIZE_OK) {
            return status;
        }
    }

    return Fw::FW_SERIALIZE_OK;
}

Fw::SerializeStatus FileDataPdu::fromSerialBuffer(Fw::SerialBuffer& serialBuffer) {
    FW_ASSERT(this->m_header.m_type == PduTypeEnum::FILE_DATA);

    // Deserialize offset - size depends on large file flag
    Fw::SerializeStatus status;
    U8 offsetSize;
    status = serialBuffer.deserializeTo(this->m_offset);
    if (status != Fw::FW_SERIALIZE_OK) {
        return status;
    }
    offsetSize = sizeof(this->m_offset);

    // Calculate remaining data size based on header's PDU data length
    U16 pduDataLength = this->m_header.getPduDataLength();

    // Defensive check: prevent unsigned integer underflow
    if (pduDataLength < offsetSize) {
        return Fw::FW_DESERIALIZE_SIZE_MISMATCH;
    }

    this->m_dataSize = static_cast<U16>(pduDataLength - offsetSize);  // minus offset size

    // Point to the data in the buffer (zero-copy)
    this->m_data = serialBuffer.getBuffAddrLeft();

    // Validate we have enough bytes
    if (serialBuffer.getDeserializeSizeLeft() < this->m_dataSize) {
        return Fw::FW_DESERIALIZE_SIZE_MISMATCH;
    }

    // Advance the buffer pointer
    U8 tempBuf[1];  // Dummy buffer for validation
    for (U16 i = 0; i < this->m_dataSize; ++i) {
        status = serialBuffer.popBytes(tempBuf, 1);
        if (status != Fw::FW_SERIALIZE_OK) {
            return status;
        }
    }

    return Fw::FW_SERIALIZE_OK;
}

Fw::SerializeStatus FileDataPdu::serializeTo(Fw::SerialBufferBase& buffer, Fw::Endianness mode) const {
    // Caller contract guarantees a SerialBuffer.
    Fw::SerialBuffer* serialBuffer = static_cast<Fw::SerialBuffer*>(&buffer);
    return this->toSerialBuffer(*serialBuffer);
}

Fw::SerializeStatus FileDataPdu::deserializeFrom(Fw::SerialBufferBase& buffer, Fw::Endianness mode) {
    // Caller contract guarantees a SerialBuffer.
    Fw::SerialBuffer* serialBuffer = static_cast<Fw::SerialBuffer*>(&buffer);

    // Deserialize header first
    Fw::SerializeStatus status = this->m_header.fromSerialBuffer(*serialBuffer);
    if (status != Fw::FW_SERIALIZE_OK) {
        return status;
    }

    // Deserialize the file data body
    return this->fromSerialBuffer(*serialBuffer);
}

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc
