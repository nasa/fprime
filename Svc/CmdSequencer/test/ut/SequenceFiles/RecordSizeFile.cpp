// ======================================================================
// \title  RecordSizeFile.cpp
// \brief  RecordSizeFile implementation
//
// \copyright
// Copyright (C) 2026 California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
// ======================================================================

#include "Svc/CmdSequencer/test/ut/SequenceFiles/RecordSizeFile.hpp"
#include "Svc/CmdSequencer/test/ut/SequenceFiles/Buffers.hpp"
#include "Svc/CmdSequencer/test/ut/SequenceFiles/FPrime/FPrime.hpp"
#include "gtest/gtest.h"

namespace Svc {

namespace SequenceFiles {

RecordSizeFile ::RecordSizeFile(const U32 a_recordSize, const Format::t a_format)
    : File(a_format), recordSize(a_recordSize) {
    Fw::String s;
    s.format("record_size_%u", a_recordSize);
    this->setName(s.toChar());
}

void RecordSizeFile ::serializeFPrime(Fw::LinearBufferBase& buffer) {
    // Header
    const TimeBase timeBase = TimeBase::TB_WORKSTATION_TIME;
    const U32 timeContext = 0;
    const U32 numRecords = 1;
    const U32 recordDataSize = FPrime::Records::RECORD_DESCRIPTOR_SIZE + FPrime::Records::SECONDS_SIZE +
                               FPrime::Records::MICROSECONDS_SIZE + FPrime::Records::RECORD_SIZE_SIZE +
                               this->recordSize;
    const U32 dataSize = recordDataSize + FPrime::CRCs::SIZE;
    FPrime::Headers::serialize(dataSize, numRecords, timeBase, timeContext, buffer);
    // Record: the command buffer is all zeros, i.e. packet descriptor FW_PACKET_COMMAND,
    // opcode 0 and zero-valued argument bytes
    const U8 descriptor = CmdSequencerComponentImpl::Sequence::Record::RELATIVE;
    const U32 seconds = 0;
    const U32 uSeconds = 0;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(descriptor));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(seconds));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(uSeconds));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(this->recordSize));
    for (U32 i = 0; i < this->recordSize; ++i) {
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, buffer.serializeFrom(static_cast<U8>(0)));
    }
    // CRC
    FPrime::CRCs::serialize(buffer);
}

}  // namespace SequenceFiles

}  // namespace Svc
