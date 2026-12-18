// ======================================================================
// \title  File.cpp
// \author bocchino
// \brief  cpp file for FileUplink::File
//
// \copyright
// Copyright 2009-2016, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================

#include <Fw/Types/Assert.hpp>
#include <Fw/Types/StringUtils.hpp>
#include <Svc/FileUplink/FileUplink.hpp>

#include <cstring>
namespace Svc {

Os::File::Status FileUplink::File::open(const Fw::FilePacket::StartPacket& startPacket) {
    const U32 length = startPacket.getDestinationPath().getLength();
    char path[Fw::FilePacket::PathName::MAX_LENGTH + 1];
    // Ensure that length is not greater that the size of the variable we will copy into
    if (length >= sizeof(path)) {
        return Os::File::Status::BAD_SIZE;
    }
    (void)memcpy(path, startPacket.getDestinationPath().getValue(), length);
    path[length] = 0;
    Fw::LogStringArg logStringArg(path);
    this->name = logStringArg;
    this->size = startPacket.getFileSize();
    CFDP::Checksum checksum;
    this->m_checksum = checksum;
    return this->osFile.open(path, Os::File::OPEN_WRITE);
}

Os::File::Status FileUplink::File::write(const U8* const data, const U32 byteOffset, const U32 length) {
    Os::File::Status status;
    // Seek through the full-range absolute seek: byteOffset is an unsigned U32 offset that may
    // exceed the maximum representable by FwSignedSizeType (e.g. FwSizeType = U32 and
    // FwSignedSizeType = I32). A plain absolute seek with the narrowed argument would become a
    // negative offset and trip the assertion in Os::File::seek().
    status = this->osFile.seek_absolute(byteOffset);
    if (status != Os::File::OP_OK) {
        return status;
    }

    FwSizeType intLength = length;
    // Note: not waiting for the file write to finish
    status = this->osFile.write(data, intLength, Os::File::WaitType::NO_WAIT);
    if (status != Os::File::OP_OK) {
        return status;
    }

    // A short write (e.g. disk full) is an error, not an assertion failure
    if (static_cast<U32>(intLength) != length) {
        return Os::File::NO_SPACE;
    }
    this->m_checksum.update(data, byteOffset, length);
    return Os::File::OP_OK;
}

}  // namespace Svc
