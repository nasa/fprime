// ======================================================================
// \title  BufferSendIn.cpp
// \author Rob Bocchino
// \brief  BufferSendIn class implementation
//
// \copyright
// Copyright (C) 2024 California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government sponsorship
// acknowledged.
// ======================================================================

#include <algorithm>
#include <limits>
#include <string>

#include "STest/Pick/Pick.hpp"
#include "Svc/DpWriter/test/ut/Rules/BufferSendIn.hpp"
#include "Svc/DpWriter/test/ut/Rules/Testers.hpp"
#include "config/FppConstantsAc.hpp"

namespace Svc {

// ----------------------------------------------------------------------
// Rule definitions
// ----------------------------------------------------------------------

bool TestState ::precondition__BufferSendIn__OK() const {
    const auto& fileData = DpWriterTestFile::data;
    bool result = true;
    result &= (fileData.openStatus == Os::File::Status::OP_OK);
    result &= (fileData.writeStatus == Os::File::Status::OP_OK);
    return result;
}

void TestState ::action__BufferSendIn__OK() {
    // Clear the history
    this->clearHistory();
    // Reset the saved proc types
    // These are updated in the from_procBufferSendOut handler
    this->abstractState.m_procTypes = 0;
    // Reset the file pointer in the stub file implementation
    auto& fileData = DpWriterTestFile::data;
    fileData.pointer = 0;
    // Update m_NumBuffersReceived
    this->abstractState.m_NumBuffersReceived.value++;
    // Construct a random buffer
    Fw::Buffer buffer = this->abstractState.getDpBuffer();
    // Send the buffer
    this->invoke_to_bufferSendIn(0, buffer);
    this->doDispatch();
    // Deserialize the container header
    Fw::DpContainer container;
    container.setBuffer(buffer);
    const Fw::SerializeStatus status = container.deserializeHeader();
    ASSERT_EQ(status, Fw::FW_SERIALIZE_OK);
    // Check events
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_FileWritten_SIZE(1);
    Fw::FileNameString fileName;
    this->constructDpFileName(container.getId(), container.getTimeTag(), fileName);
    ASSERT_EVENTS_FileWritten(0, static_cast<U32>(buffer.getSize()), fileName.toChar());
    // Check processing types
    this->checkProcTypes(container);
    // Check DP notification
    ASSERT_from_dpWrittenOut_SIZE(1);
    ASSERT_from_dpWrittenOut(0, fileName, container.getPriority(), buffer.getSize());
    // Check deallocation
    ASSERT_from_deallocBufferSendOut_SIZE(1);
    ASSERT_from_deallocBufferSendOut(0, buffer);
    // Check file write
    ASSERT_EQ(buffer.getSize(), fileData.pointer);
    ASSERT_EQ(0, ::memcmp(buffer.getData(), fileData.writeResult, buffer.getSize()));
    // Check data checksum is valid for the container buffer
    Utils::HashBuffer storedHash;
    Utils::HashBuffer computedHash;
    ASSERT_EQ(Fw::Success::SUCCESS, container.checkDataHash(storedHash, computedHash));
    // Update m_NumBytesWritten
    this->abstractState.m_NumBytesWritten.value += buffer.getSize();
    // Update m_NumSuccessfulWrites
    this->abstractState.m_NumSuccessfulWrites.value++;
}

bool TestState ::precondition__BufferSendIn__OKProcShrink() const {
    const auto& fileData = DpWriterTestFile::data;
    bool result = true;
    result &= (fileData.openStatus == Os::File::Status::OP_OK);
    result &= (fileData.writeStatus == Os::File::Status::OP_OK);
    return result;
}

void TestState ::action__BufferSendIn__OKProcShrink() {
    // Clear the history
    this->clearHistory();
    // Reset the saved proc types
    // These are updated in the from_procBufferSendOut handler
    this->abstractState.m_procTypes = 0;
    // Reset the file pointer in the stub file implementation
    auto& fileData = DpWriterTestFile::data;
    fileData.pointer = 0;
    // Update m_NumBuffersReceived
    this->abstractState.m_NumBuffersReceived.value++;
    // Construct a random buffer
    const FwSizeType buffer_data_size =
        STest::Pick::lowerUpper(AbstractState::MAX_DATA_SIZE / 2, AbstractState::MAX_DATA_SIZE);
    const FwSizeType shrink_data_size = buffer_data_size / 2;
    this->abstractState.setDataSize(buffer_data_size);
    Fw::Buffer buffer = this->abstractState.getDpBufferWithProc(1);
    // Instruct the proc handler to shrink the buffer
    this->abstractState.m_procShrinkDataSizeOpt = shrink_data_size;
    // The buffer shrinks only if the override leaves some processing in place
    const bool processed = (this->abstractState.applyProcOverride(this->abstractState.m_requestedProcTypes) != 0);
    const FwSizeType exp_buffer_size =
        processed ? (Fw::DpContainer::MIN_PACKET_SIZE + shrink_data_size) : buffer.getSize();
    // Send the buffer
    this->invoke_to_bufferSendIn(0, buffer);
    this->doDispatch();
    // Deserialize the container header
    Fw::DpContainer container;
    container.setBuffer(buffer);
    const Fw::SerializeStatus status = container.deserializeHeader();
    ASSERT_EQ(status, Fw::FW_SERIALIZE_OK);
    // Check events
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_FileWritten_SIZE(1);
    Fw::FileNameString fileName;
    this->constructDpFileName(container.getId(), container.getTimeTag(), fileName);
    ASSERT_EVENTS_FileWritten(0, static_cast<U32>(exp_buffer_size), fileName.toChar());
    // Check processing types
    this->checkProcTypes(container);
    // Check DP notification
    ASSERT_from_dpWrittenOut_SIZE(1);
    ASSERT_from_dpWrittenOut(0, fileName, container.getPriority(), exp_buffer_size);
    // Check deallocation
    ASSERT_from_deallocBufferSendOut_SIZE(1);
    ASSERT_from_deallocBufferSendOut(0, buffer);
    // Check file write
    ASSERT_EQ(exp_buffer_size, fileData.pointer);
    ASSERT_EQ(0, ::memcmp(buffer.getData(), fileData.writeResult, exp_buffer_size));
    // Check data checksum is valid for the container buffer
    Utils::HashBuffer storedHash;
    Utils::HashBuffer computedHash;
    ASSERT_EQ(Fw::Success::SUCCESS, container.checkDataHash(storedHash, computedHash));
    // Update m_NumBytesWritten
    this->abstractState.m_NumBytesWritten.value += exp_buffer_size;
    // Update m_NumSuccessfulWrites
    this->abstractState.m_NumSuccessfulWrites.value++;

    this->abstractState.clearDataSize();
    this->abstractState.m_procShrinkDataSizeOpt.reset();
}

bool TestState ::precondition__BufferSendIn__InvalidBuffer() const {
    bool result = true;
    return result;
}

void TestState ::action__BufferSendIn__InvalidBuffer() {
    // Clear the history
    this->clearHistory();
    // Reset the file pointer in the stub file implementation
    auto& fileData = DpWriterTestFile::data;
    fileData.pointer = 0;
    // Update m_NumBuffersReceived
    this->abstractState.m_NumBuffersReceived.value++;
    // Construct an invalid buffer
    Fw::Buffer buffer;
    // Send the buffer
    this->invoke_to_bufferSendIn(0, buffer);
    this->doDispatch();
    // Check events
    if (this->abstractState.m_invalidBufferEventCount < Svc::DpWriterTester::getInvalidBufferThrottle()) {
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_InvalidBuffer_SIZE(1);
        this->abstractState.m_invalidBufferEventCount++;
    } else {
        ASSERT_EVENTS_SIZE(0);
    }
    // Verify no file output
    ASSERT_EQ(fileData.pointer, 0);
    // Verify no port output
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
    // Increment m_NumErrors
    this->abstractState.m_NumErrors.value++;
}

bool TestState ::precondition__BufferSendIn__BufferTooSmallForPacket() const {
    bool result = true;
    return result;
}

void TestState ::action__BufferSendIn__BufferTooSmallForPacket() {
    // Clear the history
    this->clearHistory();
    // Reset the file pointer in the stub file implementation
    auto& fileData = DpWriterTestFile::data;
    fileData.pointer = 0;
    // Update m_NumBuffersReceived
    this->abstractState.m_NumBuffersReceived.value++;
    // Construct a buffer that is too small to hold a data packet
    const FwSizeType minPacketSize = Fw::DpContainer::MIN_PACKET_SIZE;
    ASSERT_GT(minPacketSize, 1);
    const U32 bufferSize = STest::Pick::lowerUpper(1, minPacketSize - 1);
    Fw::Buffer buffer(this->abstractState.m_bufferData, bufferSize);
    // Send the buffer
    this->invoke_to_bufferSendIn(0, buffer);
    this->doDispatch();
    // Check events
    if (this->abstractState.m_bufferTooSmallForPacketEventCount <
        Svc::DpWriterTester::getBufferTooSmallForPacketThrottle()) {
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_BufferTooSmallForPacket(0, bufferSize, minPacketSize);
        this->abstractState.m_bufferTooSmallForPacketEventCount++;
    } else {
        ASSERT_EVENTS_SIZE(0);
    }
    // Verify no file output
    ASSERT_EQ(fileData.pointer, 0);
    // Verify port output
    ASSERT_FROM_PORT_HISTORY_SIZE(1);
    ASSERT_from_deallocBufferSendOut(0, buffer);
    // Increment m_NumErrors
    this->abstractState.m_NumErrors.value++;
}

bool TestState ::precondition__BufferSendIn__InvalidHeaderHash() const {
    bool result = true;
    return result;
}

void TestState ::action__BufferSendIn__InvalidHeaderHash() {
    // Clear the history
    this->clearHistory();
    // Reset the file pointer in the stub file implementation
    auto& fileData = DpWriterTestFile::data;
    fileData.pointer = 0;
    // Update m_NumBuffersReceived
    this->abstractState.m_NumBuffersReceived.value++;
    // Construct a valid buffer
    Fw::Buffer buffer = this->abstractState.getDpBuffer();
    // Set up the container
    Fw::DpContainer container;
    container.setBuffer(buffer);
    // Get the header hash
    const U32 computedHash = container.getHeaderHash().asBigEndianU32();
    // Perturb the header hash
    const U32 storedHash = computedHash + 1;
    Utils::HashBuffer storedHashBuffer;
    const Fw::SerializeStatus serialStatus = storedHashBuffer.serializeFrom(storedHash);
    ASSERT_EQ(serialStatus, Fw::FW_SERIALIZE_OK);
    container.setHeaderHash(storedHashBuffer);
    // Send the buffer
    this->invoke_to_bufferSendIn(0, buffer);
    this->doDispatch();
    // Check events
    if (this->abstractState.m_invalidHeaderHashEventCount < Svc::DpWriterTester::getInvalidHeaderHashThrottle()) {
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_InvalidHeaderHash(0, buffer.getSize(), storedHash, computedHash);
        this->abstractState.m_invalidHeaderHashEventCount++;
    } else {
        ASSERT_EVENTS_SIZE(0);
    }
    // Verify no file output
    ASSERT_EQ(fileData.pointer, 0);
    // Verify port output
    ASSERT_FROM_PORT_HISTORY_SIZE(1);
    ASSERT_from_deallocBufferSendOut(0, buffer);
    // Increment m_NumErrors
    this->abstractState.m_NumErrors.value++;
}

bool TestState ::precondition__BufferSendIn__InvalidHeader() const {
    bool result = true;
    return result;
}

void TestState ::action__BufferSendIn__InvalidHeader() {
    // Clear the history
    this->clearHistory();
    // Reset the file pointer in the stub file implementation
    auto& fileData = DpWriterTestFile::data;
    fileData.pointer = 0;
    // Update m_NumBuffersReceived
    this->abstractState.m_NumBuffersReceived.value++;
    // Construct a valid buffer
    Fw::Buffer buffer = this->abstractState.getDpBuffer();
    // Invalidate the packet descriptor
    U8* const buffAddr = buffer.getData();
    ASSERT_GT(static_cast<FwSizeType>(buffer.getSize()), static_cast<FwSizeType>(1));
    buffAddr[0]++;
    // Update the header hash
    Fw::DpContainer container;
    container.setBuffer(buffer);
    container.updateHeaderHash();
    // Send the buffer
    this->invoke_to_bufferSendIn(0, buffer);
    this->doDispatch();
    // Check events
    if (this->abstractState.m_invalidHeaderEventCount < Svc::DpWriterTester::getInvalidHeaderThrottle()) {
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_InvalidHeader(0, buffer.getSize(), static_cast<U32>(Fw::FW_SERIALIZE_FORMAT_ERROR));
        this->abstractState.m_invalidHeaderEventCount++;
    } else {
        ASSERT_EVENTS_SIZE(0);
    }
    // Verify no file output
    ASSERT_EQ(fileData.pointer, 0);
    // Verify port output
    ASSERT_FROM_PORT_HISTORY_SIZE(1);
    ASSERT_from_deallocBufferSendOut(0, buffer);
    // Increment m_NumErrors
    this->abstractState.m_NumErrors.value++;
}

bool TestState ::precondition__BufferSendIn__BufferTooSmallForData() const {
    bool result = true;
    return result;
}

void TestState ::action__BufferSendIn__BufferTooSmallForData() {
    // Clear the history
    this->clearHistory();
    // Reset the file pointer in the stub file implementation
    auto& fileData = DpWriterTestFile::data;
    fileData.pointer = 0;
    // Update m_NumBuffersReceived
    this->abstractState.m_NumBuffersReceived.value++;
    // Construct a valid buffer
    Fw::Buffer buffer = this->abstractState.getDpBuffer();
    // Set up the container
    Fw::DpContainer container;
    container.setBuffer(buffer);
    // Invalidate the data size
    Fw::SerializeStatus serialStatus = container.deserializeHeader();
    ASSERT_EQ(serialStatus, Fw::FW_SERIALIZE_OK);
    // Bound the pick by U32 since Pick::lowerUpper operates on U32 values
    constexpr FwSizeType maxDataSize = std::min(static_cast<FwSizeType>(std::numeric_limits<FwSizeStoreType>::max()),
                                                static_cast<FwSizeType>(std::numeric_limits<U32>::max()));
    const FwSizeType dataSize =
        STest::Pick::lowerUpper(static_cast<U32>(AbstractState::MAX_DATA_SIZE + 1), static_cast<U32>(maxDataSize));
    container.setDataSize(dataSize);
    container.updateHeaderHash();
    container.serializeHeader();
    // Send the buffer
    this->invoke_to_bufferSendIn(0, buffer);
    this->doDispatch();
    // Check events
    if (this->abstractState.m_bufferTooSmallForDataEventCount < Svc::DpWriterTester::getInvalidHeaderThrottle()) {
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_BufferTooSmallForData(0, buffer.getSize(), static_cast<U32>(container.getPacketSize()));
        this->abstractState.m_bufferTooSmallForDataEventCount++;
    } else {
        ASSERT_EVENTS_SIZE(0);
    }
    // Verify no file output
    ASSERT_EQ(fileData.pointer, 0);
    // Verify port output
    ASSERT_from_procBufferSendOut_SIZE(0);
    ASSERT_from_dpWrittenOut_SIZE(0);
    ASSERT_from_deallocBufferSendOut_SIZE(1);
    ASSERT_from_deallocBufferSendOut(0, buffer);
    // Increment m_NumErrors
    this->abstractState.m_NumErrors.value++;
}

bool TestState ::precondition__BufferSendIn__FileOpenError() const {
    const auto& fileData = DpWriterTestFile::data;
    return (fileData.openStatus != Os::File::Status::OP_OK);
}

void TestState ::action__BufferSendIn__FileOpenError() {
    // Clear the history
    this->clearHistory();
    // Reset the saved proc types
    // These are updated in the from_procBufferSendOut handler
    this->abstractState.m_procTypes = 0;
    // Reset the file pointer in the stub file implementation
    auto& fileData = DpWriterTestFile::data;
    fileData.pointer = 0;
    // Update m_NumBuffersReceived
    this->abstractState.m_NumBuffersReceived.value++;
    // Construct a valid buffer
    Fw::Buffer buffer = this->abstractState.getDpBuffer();
    // Set up the container
    Fw::DpContainer container;
    container.setBuffer(buffer);
    container.deserializeHeader();
    // Send the buffer
    this->invoke_to_bufferSendIn(0, buffer);
    this->doDispatch();
    // Check events
    if (this->abstractState.m_fileOpenErrorEventCount < Svc::DpWriterTester::getFileOpenErrorThrottle()) {
        ASSERT_EVENTS_SIZE(1);
        Fw::FileNameString fileName;
        this->constructDpFileName(container.getId(), container.getTimeTag(), fileName);
        const Os::File::Status openStatus = fileData.openStatus;
        ASSERT_EVENTS_FileOpenError(0, static_cast<U32>(openStatus), fileName.toChar());
        this->abstractState.m_fileOpenErrorEventCount++;
    } else {
        ASSERT_EVENTS_SIZE(0);
    }
    // Verify no file output
    ASSERT_EQ(fileData.pointer, 0);
    // Verify port output: processing ran before the open, so re-read the header
    ASSERT_EQ(container.deserializeHeader(), Fw::FW_SERIALIZE_OK);
    this->checkProcTypes(container);
    ASSERT_from_dpWrittenOut_SIZE(0);
    ASSERT_from_deallocBufferSendOut_SIZE(1);
    ASSERT_from_deallocBufferSendOut(0, buffer);
    // Increment m_NumFailedWrites
    this->abstractState.m_NumFailedWrites.value++;
    // Increment m_NumErrors
    this->abstractState.m_NumErrors.value++;
}

bool TestState ::precondition__BufferSendIn__FileWriteError() const {
    const auto& fileData = DpWriterTestFile::data;
    bool result = true;
    result &= (fileData.openStatus == Os::File::Status::OP_OK);
    result &= (fileData.writeStatus != Os::File::Status::OP_OK);
    return result;
}

void TestState ::action__BufferSendIn__FileWriteError() {
    // Clear the history
    this->clearHistory();
    // Reset the saved proc types
    // These are updated in the from_procBufferSendOut handler
    this->abstractState.m_procTypes = 0;
    // Update m_NumBuffersReceived
    this->abstractState.m_NumBuffersReceived.value++;
    // Construct a valid buffer
    Fw::Buffer buffer = this->abstractState.getDpBuffer();
    // Set up the container
    Fw::DpContainer container;
    container.setBuffer(buffer);
    container.deserializeHeader();
    // Get the file size
    const FwSizeType fileSize = container.getPacketSize();
    // Turn off file writing
    auto& fileData = DpWriterTestFile::data;
    U8* const savedWriteResult = fileData.writeResult;
    fileData.writeResult = nullptr;
    // Adjust size result of write
    fileData.writeSizeResult = STest::Pick::lowerUpper(0, static_cast<U32>(fileSize));
    // Send the buffer
    this->invoke_to_bufferSendIn(0, buffer);
    this->doDispatch();
    // Check events
    if (this->abstractState.m_fileWriteErrorEventCount < Svc::DpWriterTester::getFileWriteErrorThrottle()) {
        ASSERT_EVENTS_SIZE(1);
        Fw::FileNameString fileName;
        this->constructDpFileName(container.getId(), container.getTimeTag(), fileName);
        const Os::File::Status writeStatus = DpWriterTestFile::data.writeStatus;
        ASSERT_EVENTS_FileWriteError(0, static_cast<U32>(writeStatus), static_cast<U32>(fileData.writeSizeResult),
                                     static_cast<U32>(fileSize), fileName.toChar());
        this->abstractState.m_fileWriteErrorEventCount++;
    } else {
        ASSERT_EVENTS_SIZE(0);
    }
    // Verify port output
    // Processing ran before the write, so re-read the header
    ASSERT_EQ(container.deserializeHeader(), Fw::FW_SERIALIZE_OK);
    this->checkProcTypes(container);
    ASSERT_from_dpWrittenOut_SIZE(0);
    ASSERT_from_deallocBufferSendOut_SIZE(1);
    ASSERT_from_deallocBufferSendOut(0, buffer);
    // Increment m_NumFailedWrites
    this->abstractState.m_NumFailedWrites.value++;
    // Increment m_NumErrors
    this->abstractState.m_NumErrors.value++;
    // Turn on file writing
    fileData.writeResult = savedWriteResult;
}

// ----------------------------------------------------------------------
// Non-rule tests
// ----------------------------------------------------------------------

void TestState ::testFileNameFormatError() {
    // Configure a prefix that fills the file name string, forcing a format overflow
    Fw::FileNameString prefix;
    const std::string longPrefix(static_cast<size_t>(prefix.getCapacity() - 1), 'A');
    prefix = longPrefix.c_str();
    this->component.configure(prefix);
    const FwSizeType throttle = Svc::DpWriterTester::getFileNameFormatErrorThrottle();
    for (FwSizeType i = 0; i < throttle + 1; i++) {
        this->clearHistory();
        Fw::Buffer buffer = this->abstractState.getDpBuffer();
        this->invoke_to_bufferSendIn(0, buffer);
        this->doDispatch();
        if (i < throttle) {
            ASSERT_EVENTS_SIZE(1);
            ASSERT_EVENTS_FileNameFormatError_SIZE(1);
            ASSERT_EVENTS_FileNameFormatError(0, Fw::StringFormatStatus::OVERFLOWED);
        } else {
            ASSERT_EVENTS_SIZE(0);
        }
    }
}

void TestState::testRoutingPorts() {
    auto& fileData = DpWriterTestFile::data;
    for (FwIndexType portNum = 0; portNum < DpWriterNumPorts; ++portNum) {
        this->clearHistory();
        this->abstractState.m_dpWrittenOutPortNumOpt.reset();
        this->abstractState.m_deallocBufferSendOutPortNumOpt.reset();
        fileData.pointer = 0;

        Fw::Buffer buffer = this->abstractState.getDpBuffer();
        this->invoke_to_bufferSendIn(portNum, buffer);
        this->doDispatch();

        ASSERT_from_dpWrittenOut_SIZE(1);
        ASSERT_from_deallocBufferSendOut_SIZE(1);
        ASSERT_from_deallocBufferSendOut(0, buffer);
        ASSERT_TRUE(this->abstractState.m_dpWrittenOutPortNumOpt.has_value());
        ASSERT_TRUE(this->abstractState.m_deallocBufferSendOutPortNumOpt.has_value());
        ASSERT_EQ(this->abstractState.m_dpWrittenOutPortNumOpt.value(), portNum);
        ASSERT_EQ(this->abstractState.m_deallocBufferSendOutPortNumOpt.value(), portNum);
    }
}

void TestState::testUnconnectedProcPorts() {
    this->disconnectProcPort(1);
    const U8 expectedConnectedMask = static_cast<U8>(AbstractState::getAllProcMask() & static_cast<U8>(~0x02U));

    // Reject SET_PROC_OVERRIDE_MASK selecting unconnected port 1
    this->clearHistory();
    this->sendCmd_SET_PROC_OVERRIDE_MASK(0, 10, 0x02);
    this->doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, DpWriterTester::getOpCodeSetProcOverrideMask(), 10, Fw::CmdResponse::VALIDATION_ERROR);
    ASSERT_EVENTS_ProcOverrideInvalid_SIZE(1);
    ASSERT_EVENTS_ProcOverrideInvalid(0, 0x02, expectedConnectedMask);

    // Reject ADD_PROC_OVERRIDE selecting unconnected port 1
    this->clearHistory();
    this->sendCmd_ADD_PROC_OVERRIDE(0, 11, Fw::DpCfg::ProcType::PROC_TYPE_ONE);
    this->doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, DpWriterTester::getOpCodeAddProcOverride(), 11, Fw::CmdResponse::VALIDATION_ERROR);
    ASSERT_EVENTS_ProcOverrideInvalid_SIZE(1);
    ASSERT_EVENTS_ProcOverrideInvalid(0, 0x02, expectedConnectedMask);

    // Mixed mask 0x03 (port 0 connected, port 1 unconnected): port 0 runs, port 1 is skipped and cleared
    this->clearHistory();
    this->abstractState.m_procTypes = 0;
    DpWriterTestFile::data.pointer = 0;
    this->abstractState.setDataSize(32);
    Fw::Buffer buffer = this->abstractState.getDpBufferWithProc(0x03);
    this->invoke_to_bufferSendIn(0, buffer);
    this->doDispatch();

    ASSERT_from_procBufferSendOut_SIZE(1);
    ASSERT_EQ(this->abstractState.m_procTypes, 0x01);
    ASSERT_EVENTS_ProcPortNotConnected_SIZE(1);
    ASSERT_EVENTS_ProcPortNotConnected(0, 1);
    ASSERT_EQ(this->getProcPortNotConnectedThrottleCount(), 1);
    ASSERT_EVENTS_FileWritten_SIZE(1);
    ASSERT_from_deallocBufferSendOut_SIZE(1);

    Fw::DpContainer outContainer;
    outContainer.setBuffer(buffer);
    ASSERT_EQ(outContainer.deserializeHeader(), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(outContainer.getProcTypes(), 0x01);
    Utils::HashBuffer storedHash;
    Utils::HashBuffer computedHash;
    ASSERT_EQ(outContainer.checkHeaderHash(storedHash, computedHash), Fw::Success::SUCCESS);

    this->invoke_to_schedIn(0, 0);
    this->doDispatch();
    ASSERT_TLM_NumErrors_SIZE(1);
    ASSERT_TLM_NumErrors(0, 1);
    ASSERT_TLM_NumSuccessfulWrites_SIZE(1);
    ASSERT_TLM_NumSuccessfulWrites(0, 1);

    // Only-unconnected mask 0x02 (did_process == false) across the ProcPortNotConnected throttle limit
    const FwSizeType throttle = DpWriterTester::getProcPortNotConnectedThrottle();
    for (FwSizeType i = 1; i < throttle + 2; ++i) {
        this->clearHistory();
        this->abstractState.m_procTypes = 0;
        DpWriterTestFile::data.pointer = 0;
        Fw::Buffer unconnectedOnlyBuffer = this->abstractState.getDpBufferWithProc(0x02);
        this->invoke_to_bufferSendIn(0, unconnectedOnlyBuffer);
        this->doDispatch();

        ASSERT_from_procBufferSendOut_SIZE(0);
        if (i < throttle) {
            ASSERT_EVENTS_ProcPortNotConnected_SIZE(1);
            ASSERT_EVENTS_ProcPortNotConnected(0, 1);
            ASSERT_EQ(this->getProcPortNotConnectedThrottleCount(), static_cast<FwIndexType>(i + 1));
        } else {
            ASSERT_EVENTS_ProcPortNotConnected_SIZE(0);
            ASSERT_EQ(this->getProcPortNotConnectedThrottleCount(), static_cast<FwIndexType>(throttle));
        }
        ASSERT_EVENTS_FileWritten_SIZE(1);
        ASSERT_from_deallocBufferSendOut_SIZE(1);

        Fw::DpContainer skippedContainer;
        skippedContainer.setBuffer(unconnectedOnlyBuffer);
        ASSERT_EQ(skippedContainer.deserializeHeader(), Fw::FW_SERIALIZE_OK);
        ASSERT_EQ(skippedContainer.getProcTypes(), 0x00);
        ASSERT_EQ(skippedContainer.checkHeaderHash(storedHash, computedHash), Fw::Success::SUCCESS);
    }

    // Verify NumErrors increments on every skipped port even after ProcPortNotConnected is throttled
    this->clearHistory();
    this->invoke_to_schedIn(0, 0);
    this->doDispatch();
    ASSERT_TLM_NumErrors_SIZE(1);
    ASSERT_TLM_NumErrors(0, static_cast<U32>(throttle + 2));
    ASSERT_TLM_NumSuccessfulWrites_SIZE(1);
    ASSERT_TLM_NumSuccessfulWrites(0, static_cast<U32>(throttle + 2));

    // Clear event throttle and confirm ProcPortNotConnected throttle counter resets and fires again
    this->action__CLEAR_EVENT_THROTTLE__OK();

    this->clearHistory();
    this->abstractState.m_procTypes = 0;
    DpWriterTestFile::data.pointer = 0;
    Fw::Buffer postClearBuffer = this->abstractState.getDpBufferWithProc(0x02);
    this->invoke_to_bufferSendIn(0, postClearBuffer);
    this->doDispatch();

    ASSERT_from_procBufferSendOut_SIZE(0);
    ASSERT_EVENTS_ProcPortNotConnected_SIZE(1);
    ASSERT_EVENTS_ProcPortNotConnected(0, 1);
    ASSERT_EQ(this->getProcPortNotConnectedThrottleCount(), 1);
    ASSERT_EVENTS_FileWritten_SIZE(1);
}

namespace BufferSendIn {

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void Tester::BufferTooSmallForData() {
    this->ruleBufferTooSmallForData.apply(this->testState);
    this->testState.printEvents();
}

void Tester::BufferTooSmallForPacket() {
    this->ruleBufferTooSmallForPacket.apply(this->testState);
    this->testState.printEvents();
}

void Tester::FileNameFormatError() {
    this->testState.testFileNameFormatError();
    this->testState.printEvents();
}

void Tester::FileOpenError() {
    Testers::fileOpenStatus.ruleError.apply(this->testState);
    this->ruleFileOpenError.apply(this->testState);
    this->testState.printEvents();
}

void Tester::FileWriteError() {
    Testers::fileWriteStatus.ruleError.apply(this->testState);
    this->ruleFileWriteError.apply(this->testState);
    this->testState.printEvents();
}

void Tester::InvalidBuffer() {
    this->ruleInvalidBuffer.apply(this->testState);
    this->testState.printEvents();
}

void Tester::InvalidHeader() {
    this->ruleInvalidHeader.apply(this->testState);
    this->testState.printEvents();
}

void Tester::InvalidHeaderHash() {
    this->ruleInvalidHeaderHash.apply(this->testState);
    this->testState.printEvents();
}

void Tester::OK() {
    this->ruleOK.apply(this->testState);
    this->testState.printEvents();
}

void Tester::OKProcShrink() {
    this->ruleOKProcShrink.apply(this->testState);
    this->testState.printEvents();
}

void Tester::RoutingPorts() {
    this->testState.testRoutingPorts();
    this->testState.printEvents();
}

void Tester::UnconnectedProcPorts() {
    this->testState.testUnconnectedProcPorts();
    this->testState.printEvents();
}

}  // namespace BufferSendIn

}  // namespace Svc
