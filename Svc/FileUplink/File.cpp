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

#include <algorithm>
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
    this->m_rangeCount = 0;
    return this->osFile.open(path, Os::File::OPEN_WRITE);
}

Os::File::Status FileUplink::File::write(const U8* const data, const U32 byteOffset, const U32 length) {
    Os::File::Status status;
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
    this->recordRange(byteOffset, byteOffset + length);
    return Os::File::OP_OK;
}

void FileUplink::File::recordRange(const U32 start, const U32 end) {
    FW_ASSERT(start <= end, static_cast<FwAssertArgType>(start), static_cast<FwAssertArgType>(end));
    FW_ASSERT(this->m_rangeCount <= MAX_RANGES, static_cast<FwAssertArgType>(this->m_rangeCount));
    if (start == end) {
        return;
    }
    // Ranges [first, last) overlap or touch the new range
    U32 first = 0;
    while ((first < this->m_rangeCount) && (this->m_ranges[first].end < start)) {
        first++;
    }
    Range merged = {start, end};
    U32 last = first;
    while ((last < this->m_rangeCount) && (this->m_ranges[last].start <= end)) {
        merged.start = std::min(merged.start, this->m_ranges[last].start);
        merged.end = std::max(merged.end, this->m_ranges[last].end);
        last++;
    }
    if (first == last) {
        // With the table full the range is not counted, so the file can only be reported as incomplete
        if (this->m_rangeCount == MAX_RANGES) {
            return;
        }
        for (U32 i = this->m_rangeCount; i > first; i--) {
            this->m_ranges[i] = this->m_ranges[i - 1];
        }
        this->m_rangeCount++;
    } else {
        const U32 removed = last - first - 1;
        for (U32 i = last; i < this->m_rangeCount; i++) {
            this->m_ranges[i - removed] = this->m_ranges[i];
        }
        this->m_rangeCount -= removed;
    }
    this->m_ranges[first] = merged;
}

U32 FileUplink::File::getBytesReceived() const {
    U32 received = 0;
    for (U32 i = 0; i < this->m_rangeCount; i++) {
        received += this->m_ranges[i].end - this->m_ranges[i].start;
    }
    return received;
}

}  // namespace Svc
