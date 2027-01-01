// ======================================================================
// \title  InvalidFiles.cpp
// \author Canham/Bocchino
// \brief  Test immediate command sequences with EOS record
//
// \copyright
// Copyright (C) 2009-2018 California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
// ======================================================================

#include "Svc/CmdSequencer/test/ut/InvalidFiles.hpp"
#include "Os/FileSystem.hpp"
#include "Svc/CmdSequencer/test/ut/CommandBuffers.hpp"

namespace Svc {

namespace InvalidFiles {

// ----------------------------------------------------------------------
// Constructors
// ----------------------------------------------------------------------

CmdSequencerTester ::CmdSequencerTester(const SequenceFiles::File::Format::t a_format)
    : Svc::CmdSequencerTester(a_format) {}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void CmdSequencerTester ::BadCRC() {
    REQUIREMENT("ISF-CMDS-002");

    // Set the time
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, 0, 0);
    this->setTestTime(testTime);
    // Write the file
    SequenceFiles::BadCRCFile file(this->format);
    file.write();
    // Run the sequence
    this->sendCmd_CS_RUN(0, 0, file.getName(), Svc::BlockState::NO_BLOCK);
    this->clearAndDispatch();
    // Assert command response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, this->getRunOpcode(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    // Assert events
    const CmdSequencerComponentImpl::FPrimeSequence::CRC& crc = file.getCRC();
    ASSERT_EVENTS_SIZE(1);
    U32 crcFinal = 0;
    crc.m_computed.finalize(crcFinal);
    ASSERT_EVENTS_CS_FileCrcFailure(0, file.getName().toChar(), crc.m_stored, crcFinal);
    // Assert telemetry
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_CS_Errors(0, 1);
}

void CmdSequencerTester ::BadRecordDescriptor() {
    // Set the time
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, 1, 1);
    this->setTestTime(testTime);
    // Write the file
    FwSizeType numRecords = 1;
    SequenceFiles::BadDescriptorFile file(numRecords, this->format);
    file.write();
    // Validate the file
    this->sendCmd_CS_VALIDATE(0, 0, file.getName());
    this->clearAndDispatch();
    // Assert command response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, this->getValidateOpcode(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    // Assert events
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CS_RecordInvalid(0, file.getName().toChar(), 0, Fw::FW_DESERIALIZE_FORMAT_ERROR);
    // Run the sequence
    this->sendCmd_CS_RUN(0, 0, file.getName(), Svc::BlockState::NO_BLOCK);
    this->clearAndDispatch();
    // Assert command response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, this->getRunOpcode(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    // Assert events
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CS_RecordInvalid(0, file.getName().toChar(), 0, Fw::FW_DESERIALIZE_FORMAT_ERROR);
}

void CmdSequencerTester ::BadTimeBase() {
    // Set the time
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, 1, 1);
    this->setTestTime(testTime);
    // Write the file
    const FwSizeType numRecords = 5;
    SequenceFiles::BadTimeBaseFile file(numRecords, this->format);
    file.write();
    // Validate the file
    this->sendCmd_CS_VALIDATE(0, 0, file.getName());
    this->clearAndDispatch();
    // Assert command response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, this->getValidateOpcode(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    // Assert events
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CS_TimeBaseMismatch_SIZE(1);
    ASSERT_EVENTS_CS_TimeBaseMismatch(0, file.getName().toChar(), TimeBase::TB_WORKSTATION_TIME,
                                      TimeBase::TB_PROC_TIME);
}

void CmdSequencerTester ::BadTimeContext() {
    // Set the time
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, 0, 1, 1);
    this->setTestTime(testTime);
    // Write the file
    const U32 numRecords = 5;
    SequenceFiles::BadTimeContextFile file(numRecords, this->format);
    file.write();
    // Validate the file
    this->sendCmd_CS_VALIDATE(0, 0, file.getName());
    this->clearAndDispatch();
    // Assert command response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, this->getValidateOpcode(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    // Assert events
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CS_TimeContextMismatch_SIZE(1);
    ASSERT_EVENTS_CS_TimeContextMismatch(0, file.getName().toChar(), 0, 1);
}

void CmdSequencerTester ::EmptyFile() {
    // Write the file
    SequenceFiles::EmptyFile file(this->format);
    file.write();
    // Run the sequence
    this->sendCmd_CS_RUN(0, 0, file.getName(), Svc::BlockState::NO_BLOCK);
    this->clearAndDispatch();
    // Assert command response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, this->getRunOpcode(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    // Assert events
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CS_FileInvalid(0, file.getName().toChar(), CmdSequencer_FileReadStage::READ_HEADER_SIZE,
                                 Os::FileSystem::OP_OK);
    // Assert telemetry
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_CS_Errors(0, 1);
}

void CmdSequencerTester ::DataAfterRecords() {
    REQUIREMENT("ISF-CMDS-001");

    // Set the time
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, 1, 1);
    this->setTestTime(testTime);
    // Write the file
    const U32 numRecords = 5;
    SequenceFiles::DataAfterRecordsFile file(numRecords, this->format);
    file.write();
    // Validate the file
    this->sendCmd_CS_VALIDATE(0, 0, file.getName());
    this->clearAndDispatch();
    // Assert command response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, this->getValidateOpcode(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    // Assert events
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CS_RecordMismatch_SIZE(1);
    ASSERT_EVENTS_CS_RecordMismatch(0, file.getName().toChar(), 5, 8);
    // Assert telemetry
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_CS_Errors(0, 1);
}

void CmdSequencerTester ::FileTooLarge() {
    // Write the file
    SequenceFiles::TooLargeFile file(BUFFER_SIZE, this->format);
    file.write();
    // Set the time
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, 0, 0);
    this->setTestTime(testTime);
    // Run the sequence
    this->sendCmd_CS_RUN(0, 0, file.getName(), Svc::BlockState::NO_BLOCK);
    this->clearAndDispatch();
    // Assert command response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, this->getRunOpcode(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    // Assert events
    ASSERT_EVENTS_SIZE(1);
    const U32 dataSize = file.getDataSize();
    ASSERT_EVENTS_CS_FileSizeError(0, file.getName().toChar(), dataSize);
    // Assert telemetry
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_CS_Errors(0, 1);
}

void CmdSequencerTester ::MissingCRC() {
    // Write the file
    SequenceFiles::MissingCRCFile file(this->format);
    file.write();
    // Run the sequence
    this->sendCmd_CS_RUN(0, 0, file.getName(), Svc::BlockState::NO_BLOCK);
    this->clearAndDispatch();
    // Assert no response on seqDone
    ASSERT_from_seqDone_SIZE(0);
    // Assert command response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, this->getRunOpcode(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    // Assert events
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CS_FileInvalid(0, file.getName().toChar(), CmdSequencer_FileReadStage::READ_SEQ_CRC, sizeof(U8));
    // Assert telemetry
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_CS_Errors(0, 1);
    // Validate file
    this->sendCmd_CS_VALIDATE(0, 0, file.getName());
    this->clearAndDispatch();
    // Assert no response on seqDone
    ASSERT_from_seqDone_SIZE(0);
    // Assert command response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, this->getValidateOpcode(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    // Assert events
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CS_FileInvalid(0, file.getName().toChar(), CmdSequencer_FileReadStage::READ_SEQ_CRC, sizeof(U8));
    // Assert telemetry
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_CS_Errors(0, 2);
    // Run the sequence by port call
    Fw::String fArg(file.getName());
    Svc::SeqArgs emptyArgs{0, 0};
    this->invoke_to_seqRunIn(0, fArg, emptyArgs);
    this->clearAndDispatch();
    // Assert seqDone response
    ASSERT_from_seqDone_SIZE(1);
    ASSERT_from_seqDone(0U, 0U, 0U, Fw::CmdResponse(Fw::CmdResponse::EXECUTION_ERROR));
    // Assert events
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CS_FileInvalid(0, file.getName().toChar(), CmdSequencer_FileReadStage::READ_SEQ_CRC, sizeof(U8));
    // Assert telemetry
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_CS_Errors(0, 3);
}

void CmdSequencerTester ::MissingFile() {
    // Remove the file
    SequenceFiles::MissingFile file(this->format);
    file.remove();
    // Run the sequence
    this->sendCmd_CS_RUN(0, 0, file.getName(), Svc::BlockState::NO_BLOCK);
    this->clearAndDispatch();
    // Assert command response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, this->getRunOpcode(), 0, Fw::CmdResponse(Fw::CmdResponse::EXECUTION_ERROR));
    // Assert events
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CS_FileNotFound(0, file.getName().toChar());
    // Assert telemetry
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_CS_Errors(0, 1);
}

void CmdSequencerTester ::SizeFieldTooLarge() {
    // Set the time
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, 1, 1);
    this->setTestTime(testTime);
    // Write the file
    SequenceFiles::SizeFieldTooLargeFile file(BUFFER_SIZE, this->format);
    file.write();
    // Validate the file
    this->sendCmd_CS_VALIDATE(0, 0, file.getName());
    this->clearAndDispatch();
    // Assert command response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, this->getValidateOpcode(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    // Assert events
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CS_RecordInvalid(0, file.getName().toChar(), 0, Fw::FW_DESERIALIZE_SIZE_MISMATCH);
    // Run the sequence
    this->sendCmd_CS_RUN(0, 0, file.getName(), Svc::BlockState::NO_BLOCK);
    this->clearAndDispatch();
    // Assert command response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, this->getRunOpcode(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    // Assert events
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CS_RecordInvalid(0, file.getName().toChar(), 0, Fw::FW_DESERIALIZE_SIZE_MISMATCH);
}

void CmdSequencerTester ::SizeFieldTooSmall() {
    // Set the time
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, 1, 1);
    this->setTestTime(testTime);
    // Write the file
    SequenceFiles::SizeFieldTooSmallFile file(this->format);
    file.write();
    // Validate the file
    this->sendCmd_CS_VALIDATE(0, 0, file.getName());
    this->clearAndDispatch();
    // Assert command response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, this->getValidateOpcode(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    // Assert events
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CS_RecordInvalid_SIZE(1);
    ASSERT_EVENTS_CS_RecordInvalid(0, file.getName().toChar(), 0, Fw::FW_DESERIALIZE_SIZE_MISMATCH);
    // Run the sequence
    this->sendCmd_CS_RUN(0, 0, file.getName(), Svc::BlockState::NO_BLOCK);
    this->clearAndDispatch();
    // Assert command response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, this->getRunOpcode(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    // Assert events
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CS_RecordInvalid_SIZE(1);
    ASSERT_EVENTS_CS_RecordInvalid(0, file.getName().toChar(), 0, Fw::FW_DESERIALIZE_SIZE_MISMATCH);
}

void CmdSequencerTester ::USecFieldTooShort() {
    // Set the time
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, 1, 1);
    this->setTestTime(testTime);
    // Write the file
    SequenceFiles::USecFieldTooShortFile file(this->format);
    file.write();
    // Validate the file
    this->sendCmd_CS_VALIDATE(0, 0, file.getName());
    this->clearAndDispatch();
    // Assert command response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, this->getValidateOpcode(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    // Assert events
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CS_RecordInvalid(0, file.getName().toChar(), 0, Fw::FW_DESERIALIZE_SIZE_MISMATCH);
    // Run the sequence
    this->sendCmd_CS_RUN(0, 0, file.getName(), Svc::BlockState::NO_BLOCK);
    this->clearAndDispatch();
    // Assert command response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, this->getRunOpcode(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    // Assert events
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CS_RecordInvalid(0, file.getName().toChar(), 0, Fw::FW_DESERIALIZE_SIZE_MISMATCH);
}

void CmdSequencerTester ::BadUSec() {
    // Set the time
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, 1, 1);
    this->setTestTime(testTime);
    // Write the file
    SequenceFiles::BadUSecFile file(this->format);
    file.write();
    // Validate the file
    this->sendCmd_CS_VALIDATE(0, 0, file.getName());
    this->clearAndDispatch();
    // Assert command response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, this->getValidateOpcode(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    // Assert events
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CS_RecordInvalid(0, file.getName().toChar(), 0, Fw::FW_DESERIALIZE_FORMAT_ERROR);
    // Run the sequence
    this->sendCmd_CS_RUN(0, 0, file.getName(), Svc::BlockState::NO_BLOCK);
    this->clearAndDispatch();
    // Assert command response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, this->getRunOpcode(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    // Assert events
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CS_RecordInvalid(0, file.getName().toChar(), 0, Fw::FW_DESERIALIZE_FORMAT_ERROR);
}

void CmdSequencerTester ::RecordSizeTooSmall() {
    // Set the time
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, 1, 1);
    this->setTestTime(testTime);
    const U32 minRecordSize = sizeof(FwPacketDescriptorType) + sizeof(FwOpcodeType);
    this->validateRecordSizeRejected(0, 1);
    this->validateRecordSizeRejected(minRecordSize - 1, 2);
}

void CmdSequencerTester ::RecordSizeTooLarge() {
    // Set the time
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, 1, 1);
    this->setTestTime(testTime);
    this->validateRecordSizeRejected(FW_COM_BUFFER_MAX_SIZE + 1, 1);
}

void CmdSequencerTester ::RecordSizeLimits() {
    // Set the time
    Fw::Time testTime(TimeBase::TB_WORKSTATION_TIME, 1, 1);
    this->setTestTime(testTime);
    const U32 minRecordSize = sizeof(FwPacketDescriptorType) + sizeof(FwOpcodeType);
    const U32 recordSizes[] = {minRecordSize, FW_COM_BUFFER_MAX_SIZE};
    for (const U32 recordSize : recordSizes) {
        SequenceFiles::RecordSizeFile file(recordSize, this->format);
        file.write();
        // Validate the file
        this->sendCmd_CS_VALIDATE(0, 0, file.getName());
        this->clearAndDispatch();
        // Assert command response
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, this->getValidateOpcode(), 0, Fw::CmdResponse::OK);
        // Assert events
        ASSERT_EVENTS_SIZE(2);
        ASSERT_EVENTS_CS_SequenceLoaded(0, file.getName().toChar());
        ASSERT_EVENTS_CS_SequenceValid(0, file.getName().toChar());
    }
}

// ----------------------------------------------------------------------
// Private helper methods
// ----------------------------------------------------------------------

void CmdSequencerTester ::validateRecordSizeRejected(const U32 recordSize, const U32 errorCount) {
    SequenceFiles::RecordSizeFile file(recordSize, this->format);
    file.write();
    // Validate the file
    this->sendCmd_CS_VALIDATE(0, 0, file.getName());
    this->clearAndDispatch();
    // Assert command response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, this->getValidateOpcode(), 0, Fw::CmdResponse::EXECUTION_ERROR);
    // Assert events
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_CS_RecordInvalid(0, file.getName().toChar(), 0, Fw::FW_DESERIALIZE_SIZE_MISMATCH);
    // Assert telemetry
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_CS_Errors(0, errorCount);
}

}  // namespace InvalidFiles

}  // namespace Svc
