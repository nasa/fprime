// ======================================================================
// \title  FileDownlinkTester.cpp
// \author bocchino
// \brief  cpp file for FileDownlink test harness implementation class
//
// \copyright
// Copyright 2009-2015, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
// ======================================================================

#include <unistd.h>
#include <cerrno>
#include <cstring>
#include <limits>

#include <Os/FilePathUtils.hpp>
#include "FileDownlinkTester.hpp"

#define INSTANCE 0
#define CMD_SEQ 0
#define QUEUE_DEPTH 10

#define COOLDOWN_MS 500
#define CYCLE_MS 100
#define MAX_ALLOCATED 100
namespace Svc {

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

FileDownlinkTester ::FileDownlinkTester(U32 packetSize)
    : FileDownlinkGTestBase("Tester", MAX_HISTORY_SIZE), component("FileDownlink"), buffers_index(0) {
    this->component.configure(COOLDOWN_MS, CYCLE_MS, 10, packetSize);
    this->connectPorts();
    this->initComponents();
    char cwd[Os::FilePathUtils::MAX_PATH_LENGTH] = {};
    const char* cwdResult = getcwd(cwd, sizeof(cwd));
    FW_ASSERT(cwdResult != nullptr);
    const FwSizeType cwdLen = std::strlen(cwd);
    FW_ASSERT(cwdLen + 2 <= sizeof(cwd));
    if (cwd[cwdLen - 1] != '/') {
        cwd[cwdLen] = '/';
        cwd[cwdLen + 1] = '\0';
    }
    this->component.configure(cwd);
}

FileDownlinkTester ::~FileDownlinkTester() {
    for (U32 i = 0; i < buffers_index; i++) {
        delete[] buffers[i];
    }
    if (this->m_rulesHoldBuffers) {
        this->rulesTearDown();
    }
    this->component.deinit();
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void FileDownlinkTester ::downlink() {
    // Assert idle mode
    ASSERT_EQ(FileDownlink::Mode::IDLE, this->component.m_mode.get());

    // Create a file
    const char* const sourceFileName = "source.bin";
    const char* const destFileName = "dest.bin";
    U8 data[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    FileBuffer fileBufferOut(data, sizeof(data));
    fileBufferOut.write(sourceFileName);

    // Send the file and assert COMMAND_OK
    this->sendFile(sourceFileName, destFileName, Fw::CmdResponse::OK);

    // Assert telemetry
    ASSERT_TLM_SIZE(4);
    ASSERT_TLM_PacketsSent_SIZE(3);
    for (size_t i = 0; i < 3; ++i) {
        ASSERT_TLM_PacketsSent(i, i + 1);
    }
    ASSERT_TLM_FilesSent_SIZE(1);
    ASSERT_TLM_FilesSent(0, 1);

    // Assert events
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_FileSent_SIZE(1);
    ASSERT_EVENTS_SendStarted_SIZE(1);
    //    printTextLogHistory(stdout);
    ASSERT_EVENTS_SendStarted(0, 10, sourceFileName, destFileName);
    ASSERT_EVENTS_FileSent(0, sourceFileName, destFileName);

    // Validate the packet history
    History<Fw::FilePacket::DataPacket> dataPackets(MAX_HISTORY_SIZE);
    CFDP::Checksum checksum;
    fileBufferOut.getChecksum(checksum);
    validatePacketHistory(*this->fromPortHistory_bufferSendOut, dataPackets, Fw::FilePacket::T_END, 3, checksum, 0);

    // Compare the outgoing and incoming files
    FileBuffer fileBufferIn(dataPackets);
    ASSERT_EQ(true, FileBuffer::compare(fileBufferIn, fileBufferOut));

    // Assert idle mode
    ASSERT_EQ(FileDownlink::Mode::IDLE, this->component.m_mode.get());

    // Remove the outgoing file
    this->removeFile(sourceFileName);
}

void FileDownlinkTester ::fileOpenError() {
    const char* const sourceFileName = "missing_directory/source.bin";
    const char* const destFileName = "dest.bin";

    // Send the file and assert CmdResponse::EXECUTION_ERROR
    this->sendFile(sourceFileName, destFileName,
                   (FILEDOWNLINK_COMMAND_FAILURES_DISABLED) ? Fw::CmdResponse::OK : Fw::CmdResponse::EXECUTION_ERROR);

    // Assert telemetry
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_Warnings(0, 1);

    // Assert events
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_FileOpenError_SIZE(1);
    ASSERT_EVENTS_FileOpenError(0, sourceFileName);
}

void FileDownlinkTester ::sourceOutOfSandbox() {
    const char* const sourceFileName = "/etc/hosts";
    const char* const destFileName = "dest.bin";

    this->sendFile(sourceFileName, destFileName,
                   (FILEDOWNLINK_COMMAND_FAILURES_DISABLED) ? Fw::CmdResponse::OK : Fw::CmdResponse::EXECUTION_ERROR);

    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_Warnings(0, 1);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_SourceOutOfSandbox_SIZE(1);
    ASSERT_EVENTS_SourceOutOfSandbox(0, sourceFileName);
}

void FileDownlinkTester ::zeroSizeFile() {
    const char* const sourceFileName = "empty.bin";
    const char* const destFileName = "dest.bin";
    const U8 noData[1] = {0};
    FileBuffer emptyFile(noData, 0);
    emptyFile.write(sourceFileName);

    this->sendFile(sourceFileName, destFileName,
                   (FILEDOWNLINK_COMMAND_FAILURES_DISABLED) ? Fw::CmdResponse::OK : Fw::CmdResponse::EXECUTION_ERROR);

    // One warning, and no packet for the file
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_Warnings(0, 1);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_DownlinkZeroSizeFile_SIZE(1);
    ASSERT_EVENTS_DownlinkZeroSizeFile(0, sourceFileName);
    ASSERT_from_bufferSendOut_SIZE(0);

    this->removeFile(sourceFileName);
}

void FileDownlinkTester ::downlinkConfiguredPacketSize(U32 packetSize) {
    const char* const sourceFileName = "source.bin";
    const char* const destFileName = "dest.bin";
    const U32 maxDataSize = packetSize - Fw::FilePacket::DataPacket::HEADERSIZE - sizeof(FwPacketDescriptorType);
    // One full data packet and one partial
    const U32 dataSize = maxDataSize + 1;
    U8 data[FILE_BUFFER_CAPACITY];
    ASSERT_LE(dataSize, sizeof(data));
    for (U32 i = 0; i < dataSize; i++) {
        data[i] = static_cast<U8>(i);
    }
    FileBuffer fileBufferOut(data, dataSize);
    fileBufferOut.write(sourceFileName);

    this->sendFile(sourceFileName, destFileName, Fw::CmdResponse::OK);

    // Start, two data and end packets
    const U32 numPackets = 4;
    ASSERT_TLM_PacketsSent_SIZE(numPackets);
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_SendStarted(0, dataSize, sourceFileName, destFileName);
    ASSERT_EVENTS_FileSent(0, sourceFileName, destFileName);

    History<Fw::FilePacket::DataPacket> dataPackets(MAX_HISTORY_SIZE);
    CFDP::Checksum checksum;
    fileBufferOut.getChecksum(checksum);
    validatePacketHistory(*this->fromPortHistory_bufferSendOut, dataPackets, Fw::FilePacket::T_END, numPackets,
                          checksum, 0);

    // The full data packet is exactly the configured size; no packet exceeds it
    ASSERT_EQ(packetSize, this->fromPortHistory_bufferSendOut->at(1).fwBuffer.getSize());
    for (U32 i = 0; i < numPackets; i++) {
        ASSERT_LE(this->fromPortHistory_bufferSendOut->at(i).fwBuffer.getSize(), packetSize);
    }

    FileBuffer fileBufferIn(dataPackets);
    ASSERT_EQ(true, FileBuffer::compare(fileBufferIn, fileBufferOut));

    this->removeFile(sourceFileName);
}

void FileDownlinkTester ::startPacketTooLarge() {
    const char* const sourceFileName = "source.bin";
    const char* const destFileName = "destination_too_long.bin";
    U8 data[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    FileBuffer fileBufferOut(data, sizeof(data));
    fileBufferOut.write(sourceFileName);

    this->sendFile(sourceFileName, destFileName,
                   (FILEDOWNLINK_COMMAND_FAILURES_DISABLED) ? Fw::CmdResponse::OK : Fw::CmdResponse::VALIDATION_ERROR);

    // The file is refused before any packet is sent
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_StartPacketTooLarge_SIZE(1);
    ASSERT_EVENTS_StartPacketTooLarge(0, startPacketSize(sourceFileName, destFileName), this->component.m_packetSize);
    ASSERT_from_bufferSendOut_SIZE(0);
    ASSERT_EQ(FileDownlink::Mode::IDLE, this->component.m_mode.get());
    this->clearHistory();

    // A partial downlink is refused the same way, with no length warning first
    this->sendFilePartial(
        sourceFileName, destFileName,
        (FILEDOWNLINK_COMMAND_FAILURES_DISABLED) ? Fw::CmdResponse::OK : Fw::CmdResponse::VALIDATION_ERROR, 0,
        sizeof(data) + 1);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_StartPacketTooLarge_SIZE(1);
    ASSERT_from_bufferSendOut_SIZE(0);
    this->clearHistory();

    // A file enqueued on the SendFile port is refused the same way
    Fw::String srcFileArg(sourceFileName);
    Fw::String destFileArg(destFileName);
    const Svc::SendFileResponse resp = this->invoke_to_SendFile(0, srcFileArg, destFileArg, 0, 0);
    ASSERT_EQ(resp.get_status(), SendFileStatus::STATUS_OK);
    this->component.Run_handler(0, 0);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_StartPacketTooLarge_SIZE(1);
    ASSERT_from_bufferSendOut_SIZE(0);
    ASSERT_from_FileComplete_SIZE(1);
    ASSERT_from_FileComplete(0, Svc::SendFileResponse(SendFileStatus(FILEDOWNLINK_COMMAND_FAILURES_DISABLED
                                                                         ? SendFileStatus::STATUS_OK
                                                                         : SendFileStatus::STATUS_INVALID),
                                                      0));
    ASSERT_EQ(FileDownlink::Mode::IDLE, this->component.m_mode.get());

    this->removeFile(sourceFileName);
}

U32 FileDownlinkTester ::startPacketSize(const char* const sourceFileName, const char* const destFileName) {
    Fw::FilePacket::StartPacket startPacket;
    startPacket.initialize(0, sourceFileName, destFileName);
    return startPacket.bufferSize() + static_cast<U32>(sizeof(FwPacketDescriptorType));
}

void FileDownlinkTester ::startPacketBoundary(U32 packetSize) {
    const char* const sourceFileName = "source.bin";
    const char* const destFileName = "dest.bin";
    // One character more than fits
    const char* const longDestFileName = "dest1.bin";
    ASSERT_EQ(packetSize, startPacketSize(sourceFileName, destFileName));
    ASSERT_EQ(packetSize + 1, startPacketSize(sourceFileName, longDestFileName));
    U8 data[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    FileBuffer fileBufferOut(data, sizeof(data));
    fileBufferOut.write(sourceFileName);

    // One byte over the packet size is refused
    this->sendFile(sourceFileName, longDestFileName,
                   (FILEDOWNLINK_COMMAND_FAILURES_DISABLED) ? Fw::CmdResponse::OK : Fw::CmdResponse::VALIDATION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_StartPacketTooLarge(0, packetSize + 1, packetSize);
    ASSERT_from_bufferSendOut_SIZE(0);
    this->clearHistory();

    // The refusal leaves the component able to downlink; an exact fit is sent
    this->sendFile(sourceFileName, destFileName, Fw::CmdResponse::OK);
    // Start, data and end packets
    const U32 numPackets = 3;
    ASSERT_from_bufferSendOut_SIZE(numPackets);
    ASSERT_EQ(packetSize, this->fromPortHistory_bufferSendOut->at(0).fwBuffer.getSize());
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_SendStarted(0, sizeof(data), sourceFileName, destFileName);
    ASSERT_EVENTS_FileSent(0, sourceFileName, destFileName);

    History<Fw::FilePacket::DataPacket> dataPackets(MAX_HISTORY_SIZE);
    CFDP::Checksum checksum;
    fileBufferOut.getChecksum(checksum);
    validatePacketHistory(*this->fromPortHistory_bufferSendOut, dataPackets, Fw::FilePacket::T_END, numPackets,
                          checksum, 0);
    FileBuffer fileBufferIn(dataPackets);
    ASSERT_EQ(true, FileBuffer::compare(fileBufferIn, fileBufferOut));

    this->removeFile(sourceFileName);
}

void FileDownlinkTester ::cancelDownlink() {
    // Create a file
    const char* const sourceFileName = "source.bin";
    const char* const destFileName = "dest.bin";
    U8 data[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    FileBuffer fileBufferOut(data, sizeof(data));
    fileBufferOut.write(sourceFileName);

    // Send a file
    Fw::CmdStringArg sourceCmdStringArg(sourceFileName);
    Fw::CmdStringArg destCmdStringArg(destFileName);
    this->sendCmd_SendFile(INSTANCE, CMD_SEQ, sourceCmdStringArg, destCmdStringArg);
    this->sendCmd_Cancel(INSTANCE, CMD_SEQ);
    this->component.doDispatch();       // Dispatch start command
    this->component.Run_handler(0, 0);  // Enqueue and start processing file
    this->component.doDispatch();       // Dispatch cancel command
    // Assert cancelation response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileDownlink::OPCODE_CANCEL, CMD_SEQ, Fw::CmdResponse::OK);
    this->cmdResponseHistory->clear();
    ASSERT_EQ(FileDownlink::Mode::CANCEL, this->component.m_mode.get());

    this->component.doDispatch();  // Process return of original buffer and send cancel packet
    this->component.doDispatch();  // Process return of cancel packet

    // Ensure initial send file command also receives a response.
    Fw::CmdResponse resp =
        (FILEDOWNLINK_COMMAND_FAILURES_DISABLED) ? Fw::CmdResponse::OK : Fw::CmdResponse::EXECUTION_ERROR;
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileDownlink::OPCODE_SENDFILE, CMD_SEQ, resp);

    // Assert telemetry
    ASSERT_TLM_SIZE(2);

    // Assert cancel event
    ASSERT_EVENTS_SIZE(2);  // Started and cancel
    ASSERT_EVENTS_DownlinkCanceled_SIZE(1);

    ASSERT_EQ(FileDownlink::Mode::COOLDOWN, this->component.m_mode.get());

    this->removeFile(sourceFileName);
}

void FileDownlinkTester ::cancelInIdleMode() {
    // Assert idle mode
    ASSERT_EQ(FileDownlink::Mode::IDLE, this->component.m_mode.get());

    // Send a cancel command
    this->cancel(Fw::CmdResponse::OK);

    this->component.Run_handler(0, 0);
    // Assert idle mode
    ASSERT_EQ(FileDownlink::Mode::IDLE, this->component.m_mode.get());
}

void FileDownlinkTester ::downlinkPartial() {
    // Assert idle mode
    ASSERT_EQ(FileDownlink::Mode::IDLE, this->component.m_mode.get());

    // Create a file
    const char* const sourceFileName = "source.bin";
    const char* const destFileName = "dest.bin";
    U8 data[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    U8 dataSubset[] = {1, 2, 3, 4};
    U32 offset = 1;
    U32 length = 4;

    FileBuffer fileBufferOut(data, sizeof(data));
    fileBufferOut.write(sourceFileName);
    FileBuffer fileBufferOutSubset(dataSubset, sizeof(dataSubset));

    // Test send partial past end of file, should return COMMAND_OK but raise a warning event.
    Fw::CmdResponse expResp =
        FILEDOWNLINK_COMMAND_FAILURES_DISABLED ? Fw::CmdResponse::OK : Fw::CmdResponse::VALIDATION_ERROR;
    this->sendFilePartial(sourceFileName, destFileName, expResp, sizeof(data), length);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_DownlinkPartialFail(0, sourceFileName, destFileName, sizeof(data), sizeof(data));
    this->cmdResponseHistory->clear();
    this->clearEvents();

    // Send the file and assert COMMAND_OK
    this->sendFilePartial(sourceFileName, destFileName, Fw::CmdResponse::OK, offset, length);

    // Assert telemetry
    ASSERT_TLM_SIZE(4);
    ASSERT_TLM_PacketsSent_SIZE(3);
    for (size_t i = 0; i < 3; ++i) {
        ASSERT_TLM_PacketsSent(i, i + 1);
    }
    ASSERT_TLM_FilesSent_SIZE(1);
    ASSERT_TLM_FilesSent(0, 1);

    // Assert events
    ASSERT_EVENTS_SIZE(2);  // Start and sent
    ASSERT_EVENTS_SendStarted_SIZE(1);
    ASSERT_EVENTS_FileSent_SIZE(1);
    //    printTextLogHistory(stdout);
    ASSERT_EVENTS_FileSent(0, sourceFileName, destFileName);
    ASSERT_EVENTS_SendStarted(0, length, sourceFileName, destFileName);

    // Validate the packet history
    History<Fw::FilePacket::DataPacket> dataPackets(MAX_HISTORY_SIZE);

    CFDP::Checksum checksum;
    checksum.update(dataSubset, offset, length);

    validatePacketHistory(*this->fromPortHistory_bufferSendOut, dataPackets, Fw::FilePacket::T_END, 3, checksum, 1);

    // Compare the outgoing and incoming files
    FileBuffer fileBufferIn(dataPackets);
    ASSERT_EQ(true, FileBuffer::compare(fileBufferIn, fileBufferOutSubset));

    // Assert idle mode
    ASSERT_EQ(FileDownlink::Mode::IDLE, this->component.m_mode.get());

    // Remove the outgoing file
    this->removeFile(sourceFileName);
}

void FileDownlinkTester ::downlinkPartialOffsetLengthOverflow() {
    // Regression test: a startOffset/length pair whose U32 sum wraps must still be clamped to the
    // end of the file rather than skipping the bounds check.
    ASSERT_EQ(FileDownlink::Mode::IDLE, this->component.m_mode.get());

    const char* const sourceFileName = "source.bin";
    const char* const destFileName = "dest.bin";
    U8 data[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    U8 dataSubset[] = {5, 6, 7, 8, 9};
    const U32 offset = 5;
    // offset + length wraps to 0 in U32 arithmetic
    const U32 length = std::numeric_limits<U32>::max() - offset + 1;
    const U32 clampedLength = static_cast<U32>(sizeof(data)) - offset;

    FileBuffer fileBufferOut(data, sizeof(data));
    fileBufferOut.write(sourceFileName);
    FileBuffer fileBufferOutSubset(dataSubset, sizeof(dataSubset));

    // The command must succeed with the length clamped to the remainder of the file, not read
    // past the end of it
    this->sendFilePartial(sourceFileName, destFileName, Fw::CmdResponse::OK, offset, length);

    // The clamp must have been reported
    ASSERT_EVENTS_DownlinkPartialWarning_SIZE(1);
    ASSERT_EVENTS_DownlinkPartialWarning(0, offset, length, static_cast<U32>(sizeof(data)), sourceFileName,
                                         destFileName);
    ASSERT_EVENTS_SendStarted_SIZE(1);
    ASSERT_EVENTS_SendStarted(0, clampedLength, sourceFileName, destFileName);
    ASSERT_EVENTS_FileSent_SIZE(1);
    ASSERT_EVENTS_FileSent(0, sourceFileName, destFileName);

    // Exactly the tail of the file was downlinked
    History<Fw::FilePacket::DataPacket> dataPackets(MAX_HISTORY_SIZE);
    CFDP::Checksum checksum;
    checksum.update(dataSubset, offset, clampedLength);
    validatePacketHistory(*this->fromPortHistory_bufferSendOut, dataPackets, Fw::FilePacket::T_END, 3, checksum,
                          offset);

    FileBuffer fileBufferIn(dataPackets);
    ASSERT_EQ(true, FileBuffer::compare(fileBufferIn, fileBufferOutSubset));

    ASSERT_EQ(FileDownlink::Mode::IDLE, this->component.m_mode.get());

    this->removeFile(sourceFileName);
}

void FileDownlinkTester ::sendDataPacketRejectsExhaustedRange() {
    // Regression test: sendDataPacket() must reject an exhausted range rather than compute an
    // underflowed dataSize when its byteOffset < m_endOffset precondition is violated.
    this->component.m_endOffset = 100;

    // byteOffset == m_endOffset: the old code computed dataSize == 0 and read into the buffer
    U32 byteOffset = 100;
    ASSERT_EQ(Os::File::INVALID_ARGUMENT, this->component.sendDataPacket(byteOffset));
    // byteOffset must be left untouched by the rejected call
    ASSERT_EQ(100u, byteOffset);

    // byteOffset > m_endOffset: the old code computed dataSize == 0xFFFFFF9C
    byteOffset = 200;
    ASSERT_EQ(Os::File::INVALID_ARGUMENT, this->component.sendDataPacket(byteOffset));
    ASSERT_EQ(200u, byteOffset);

    // No packets were emitted
    ASSERT_from_bufferSendOut_SIZE(0);
}

void FileDownlinkTester ::sendFilePort() {
    // Create a file
    const char* const sourceFileName = "source.bin";
    const char* const destFileName = "dest.bin";
    U8 data[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
    FileBuffer fileBufferOut(data, sizeof(data));
    fileBufferOut.write(sourceFileName);

    Fw::String srcFileArg(sourceFileName);
    Fw::String destFileArg(destFileName);
    Svc::SendFileResponse resp = this->invoke_to_SendFile(0, srcFileArg, destFileArg, 0, 0);

    ASSERT_EQ(resp.get_status(), SendFileStatus::STATUS_OK);
    ASSERT_EQ(resp.get_context(), 0);

    this->component.Run_handler(0, 0);  // Dequeue file downlink request
    while (this->component.m_mode.get() != FileDownlink::Mode::IDLE) {
        if (this->component.m_mode.get() != FileDownlink::Mode::COOLDOWN) {
            this->component.doDispatch();
        }
        this->component.Run_handler(0, 0);
    }

    ASSERT_from_FileComplete_SIZE(1);
    ASSERT_from_FileComplete(0, Svc::SendFileResponse(SendFileStatus(SendFileStatus::STATUS_OK), 0));

    // Assert telemetry
    ASSERT_TLM_SIZE(4);
    ASSERT_TLM_PacketsSent_SIZE(3);
    for (size_t i = 0; i < 3; ++i) {
        ASSERT_TLM_PacketsSent(i, i + 1);
    }
    ASSERT_TLM_FilesSent_SIZE(1);
    ASSERT_TLM_FilesSent(0, 1);

    // Assert events
    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_FileSent_SIZE(1);
    ASSERT_EVENTS_SendStarted_SIZE(1);
    ASSERT_EVENTS_SendStarted(0, 10, sourceFileName, destFileName);
    ASSERT_EVENTS_FileSent(0, sourceFileName, destFileName);

    // Validate the packet history
    History<Fw::FilePacket::DataPacket> dataPackets(MAX_HISTORY_SIZE);
    CFDP::Checksum checksum;
    fileBufferOut.getChecksum(checksum);
    validatePacketHistory(*this->fromPortHistory_bufferSendOut, dataPackets, Fw::FilePacket::T_END, 3, checksum, 0);

    // Compare the outgoing and incoming files
    FileBuffer fileBufferIn(dataPackets);
    ASSERT_EQ(true, FileBuffer::compare(fileBufferIn, fileBufferOut));

    // Remove the outgoing file
    this->removeFile(sourceFileName);
}

// ----------------------------------------------------------------------
// Handlers for from ports
// ----------------------------------------------------------------------

void FileDownlinkTester ::from_bufferSendOut_handler(const FwIndexType portNum, Fw::Buffer& buffer) {
    if (this->m_rulesHoldBuffers) {
        // The rules return the buffer themselves: keep the bytes of the packet, and the buffer to return
        this->m_rulesPackets.push_back(std::vector<U8>(buffer.getData(), buffer.getData() + buffer.getSize()));
        this->m_rulesLastBuffer = buffer;
        return;
    }
    ASSERT_LT(buffers_index, FW_NUM_ARRAY_ELEMENTS(this->buffers));
    // Copy buffer before recycling
    U8* data = new U8[buffer.getSize()];
    this->buffers[buffers_index] = data;  // NOLINT(clang-analyzer-security.ArrayBound)
    buffers_index++;
    ::memcpy(data, buffer.getData(), buffer.getSize());
    Fw::Buffer buffer_new(data, buffer.getSize(), buffer.getContext());
    pushFromPortEntry_bufferSendOut(buffer_new);
    invoke_to_bufferReturn(0, buffer);
}

void FileDownlinkTester ::from_pingOut_handler(const FwIndexType portNum, U32 key) {
    pushFromPortEntry_pingOut(key);
}

void FileDownlinkTester ::from_FileComplete_handler(const FwIndexType portNum, /*!< The port number*/
                                                    const Svc::SendFileResponse& response) {
    pushFromPortEntry_FileComplete(response);
}

// ----------------------------------------------------------------------
// Private instance methods
// ----------------------------------------------------------------------

void FileDownlinkTester ::connectPorts() {
    // cmdIn
    this->connect_to_cmdIn(0, this->component.get_cmdIn_InputPort(0));

    // Run
    this->connect_to_Run(0, this->component.get_Run_InputPort(0));

    // bufferReturn
    this->connect_to_bufferReturn(0, this->component.get_bufferReturn_InputPort(0));

    // Sendfile
    this->connect_to_SendFile(0, this->component.get_SendFile_InputPort(0));

    // timeCaller
    this->component.set_timeCaller_OutputPort(0, this->get_from_timeCaller(0));

    // cmdRegOut
    this->component.set_cmdRegOut_OutputPort(0, this->get_from_cmdRegOut(0));

    // eventOut
    this->component.set_eventOut_OutputPort(0, this->get_from_eventOut(0));

    // bufferSendOut
    this->component.set_bufferSendOut_OutputPort(0, this->get_from_bufferSendOut(0));

    // tlmOut
    this->component.set_tlmOut_OutputPort(0, this->get_from_tlmOut(0));

    // cmdResponseOut
    this->component.set_cmdResponseOut_OutputPort(0, this->get_from_cmdResponseOut(0));

    // LogText
    this->component.set_textEventOut_OutputPort(0, this->get_from_textEventOut(0));

    // FileComplete
    this->component.set_FileComplete_OutputPort(0, this->get_from_FileComplete(0));

    // ping
    this->connect_to_pingIn(0, this->component.get_pingIn_InputPort(0));
    this->component.set_pingOut_OutputPort(0, this->get_from_pingOut(0));
}

void FileDownlinkTester ::initComponents() {
    this->init();
    this->component.init(QUEUE_DEPTH, INSTANCE);
}

void FileDownlinkTester ::sendFile(const char* const sourceFileName,
                                   const char* const destFileName,
                                   const Fw::CmdResponse response) {
    Fw::CmdStringArg sourceCmdStringArg(sourceFileName);
    Fw::CmdStringArg destCmdStringArg(destFileName);
    this->sendCmd_SendFile(INSTANCE, CMD_SEQ, sourceCmdStringArg, destCmdStringArg);

    this->component.doDispatch();
    this->component.Run_handler(0, 0);

    while (this->component.m_mode.get() != FileDownlink::Mode::IDLE) {
        if (this->component.m_mode.get() != FileDownlink::Mode::COOLDOWN) {
            this->component.doDispatch();
        }
        this->component.Run_handler(0, 0);
    }

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileDownlink::OPCODE_SENDFILE, CMD_SEQ, response);
}

void FileDownlinkTester ::sendFilePartial(const char* const sourceFileName,  //!< The source file name
                                          const char* const destFileName,    //!< The destination file name
                                          const Fw::CmdResponse response,    //!< The expected command response
                                          U32 startIndex,                    //!< The starting index
                                          U32 length                         //!< The amount of bytes to downlink
) {
    Fw::CmdStringArg sourceCmdStringArg(sourceFileName);
    Fw::CmdStringArg destCmdStringArg(destFileName);
    this->sendCmd_SendPartial(INSTANCE, CMD_SEQ, sourceCmdStringArg, destCmdStringArg, startIndex, length);

    this->component.doDispatch();
    this->component.Run_handler(0, 0);

    while (this->component.m_mode.get() != FileDownlink::Mode::IDLE) {
        if (this->component.m_mode.get() != FileDownlink::Mode::COOLDOWN) {
            this->component.doDispatch();
        }
        this->component.Run_handler(0, 0);
    }

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileDownlink::OPCODE_SENDPARTIAL, CMD_SEQ, response);
}

void FileDownlinkTester ::cancel(const Fw::CmdResponse response) {
    // Command the File Downlink component to cancel a file downlink
    this->sendCmd_Cancel(INSTANCE, CMD_SEQ);
    this->component.doDispatch();  // Cancel command processes here
    // Assert command response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileDownlink::OPCODE_CANCEL, CMD_SEQ, response);
}

void FileDownlinkTester ::removeFile(const char* const name) {
    const int status = ::unlink(name);
    if (status != 0) {
        // OK if file is not there
        ASSERT_EQ(ENOENT, errno);
    }
}

// ----------------------------------------------------------------------
// Private static methods
// ----------------------------------------------------------------------

void FileDownlinkTester ::validatePacketHistory(const History<FromPortEntry_bufferSendOut>& historyIn,
                                                History<Fw::FilePacket::DataPacket>& historyOut,
                                                const Fw::FilePacket::Type finalPacketType,
                                                const size_t numPackets,
                                                const CFDP::Checksum& checksum,
                                                U32 startOffset) {
    FW_ASSERT(numPackets > 0);

    const size_t size = historyIn.size();
    ASSERT_EQ(numPackets, size);

    {
        const Fw::Buffer& buffer = historyIn.at(0).fwBuffer;
        validateStartPacket(buffer);
    }

    for (size_t i = 1; i < size - 1; ++i) {
        const Fw::Buffer& buffer = historyIn.at(i).fwBuffer;
        Fw::FilePacket::DataPacket dataPacket;
        validateDataPacket(buffer, dataPacket, i, startOffset);
        historyOut.push_back(dataPacket);
    }

    const size_t index = size - 1;
    const Fw::Buffer& buffer = historyIn.at(index).fwBuffer;
    switch (finalPacketType) {
        case Fw::FilePacket::T_END: {
            validateEndPacket(buffer, index, checksum);
            break;
        }
        case Fw::FilePacket::T_CANCEL: {
            validateCancelPacket(buffer, index);
            break;
        }
        default:
            FW_ASSERT(0);
    }
}

void FileDownlinkTester ::validateFilePacket(const Fw::Buffer& buffer, Fw::FilePacket& filePacket) {
    // buffer contains the FW_PACKET_FILE descriptor - we remove it before deserializing into the filePacket
    Fw::Buffer packetDataBuffer(buffer.getData() + sizeof(FwPacketDescriptorType),
                                buffer.getSize() - sizeof(FwPacketDescriptorType));
    const Fw::SerializeStatus status = filePacket.fromBuffer(packetDataBuffer);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, status);
}

void FileDownlinkTester ::validateStartPacket(const Fw::Buffer& buffer) {
    Fw::FilePacket filePacket;
    validateFilePacket(buffer, filePacket);
    const Fw::FilePacket::Header& header = filePacket.asHeader();
    ASSERT_EQ(0U, header.m_sequenceIndex);
    ASSERT_EQ(Fw::FilePacket::T_START, header.m_type);
}

void FileDownlinkTester ::validateDataPacket(const Fw::Buffer& buffer,
                                             Fw::FilePacket::DataPacket& dataPacket,
                                             const U32 sequenceIndex,
                                             U32& byteOffset) {
    Fw::FilePacket filePacket;
    validateFilePacket(buffer, filePacket);
    const Fw::FilePacket::Header& header = filePacket.asHeader();
    ASSERT_EQ(sequenceIndex, header.m_sequenceIndex);
    ASSERT_EQ(Fw::FilePacket::T_DATA, header.m_type);
    dataPacket = filePacket.asDataPacket();
    ASSERT_EQ(byteOffset, dataPacket.m_byteOffset);
    byteOffset += dataPacket.m_dataSize;
}

void FileDownlinkTester ::validateEndPacket(const Fw::Buffer& buffer,
                                            const U32 sequenceIndex,
                                            const CFDP::Checksum& checksum) {
    Fw::FilePacket filePacket;
    validateFilePacket(buffer, filePacket);
    const Fw::FilePacket::Header& header = filePacket.asHeader();
    ASSERT_EQ(sequenceIndex, header.m_sequenceIndex);
    ASSERT_EQ(Fw::FilePacket::T_END, header.m_type);
    const Fw::FilePacket::EndPacket endPacket = filePacket.asEndPacket();
    CFDP::Checksum computedChecksum;
    endPacket.getChecksum(computedChecksum);
    ASSERT_EQ(true, checksum == computedChecksum);
}

void FileDownlinkTester ::validateCancelPacket(const Fw::Buffer& buffer, const U32 sequenceIndex) {
    Fw::FilePacket filePacket;
    validateFilePacket(buffer, filePacket);
    const Fw::FilePacket::Header& header = filePacket.asHeader();
    ASSERT_EQ(sequenceIndex, header.m_sequenceIndex);
    ASSERT_EQ(Fw::FilePacket::T_CANCEL, header.m_type);
    // Cancel buffers must advertise exact payload size (same contract as Start/Data/End).
    // Full-size internal buffers break strict fromBuffer() consumers (#5347).
    ASSERT_EQ(filePacket.bufferSize() + sizeof(FwPacketDescriptorType), static_cast<U32>(buffer.getSize()));
}

}  // namespace Svc
