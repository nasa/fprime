// ======================================================================
// \title  FileUplink.hpp
// \author bocchino
// \brief  cpp file for FileUplink test harness implementation class
//
// \copyright
// Copyright 2009-2016, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================

#include <unistd.h>
#include <cerrno>
#include <cstring>

#include <Os/FilePathUtils.hpp>
#include "FileUplinkTester.hpp"
#include "Fw/Com/ComPacket.hpp"

#define INSTANCE 0
#define MAX_HISTORY_SIZE 10
#define QUEUE_DEPTH 10

namespace Svc {

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

FileUplinkTester ::FileUplinkTester()
    : FileUplinkGTestBase("Tester", MAX_HISTORY_SIZE),
      component("FileUplink"),
      expectedPacketsReceived(0),
      sequenceIndex(0) {
    this->connectPorts();
    this->initComponents();
    // Configure sandbox to allow the current working directory for test files
    char cwd[Os::FilePathUtils::MAX_PATH_LENGTH];
    FW_ASSERT(getcwd(cwd, sizeof(cwd)) != nullptr);
    const FwSizeType cwdLen = std::strlen(cwd);
    FW_ASSERT(cwdLen + 2 <= sizeof(cwd));
    if (cwd[cwdLen - 1] != '/') {
        cwd[cwdLen] = '/';
        cwd[cwdLen + 1] = '\0';
    }
    this->component.configure(cwd);
}

FileUplinkTester ::~FileUplinkTester() {
    this->component.m_file.osFile.close();
    if (!this->m_rulesDirectory.empty()) {
        this->rulesTearDown();
    }
    this->component.deinit();
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void FileUplinkTester ::sendFile() {
    const char* const sourcePath = "source.bin";
    const char* const destPath = "dest.bin";
    const U32 numPackets = 2;
    U8 packetData[numPackets][5] = {{0, 1, 2, 3, 4}, {5, 6, 7, 8, 9}};
    const U8* const linearPacketData = reinterpret_cast<U8*>(packetData);
    const size_t fileSize = sizeof(packetData);

    // Send the start packet
    this->sendStartPacket(sourcePath, destPath, fileSize);
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_PacketsReceived(0, ++this->expectedPacketsReceived);
    ASSERT_EVENTS_SIZE(0);

    // Send the data packets
    for (size_t i = 0; i < numPackets; ++i) {
        const size_t byteOffset = i * PACKET_SIZE;
        this->sendDataPacket(byteOffset, packetData[i]);
        ASSERT_TLM_SIZE(1);
        ASSERT_TLM_PacketsReceived(0, ++this->expectedPacketsReceived);
        ASSERT_EVENTS_SIZE(0);
    }

    // Send the end packet
    CFDP::Checksum checksum;
    checksum.update(linearPacketData, 0, fileSize);
    this->sendEndPacket(checksum);
    ASSERT_TLM_SIZE(2);
    ASSERT_TLM_PacketsReceived(0, ++this->expectedPacketsReceived);
    ASSERT_TLM_FilesReceived(0, 1);

    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_FileReceived(0, destPath);
    ASSERT_from_fileAnnounce_SIZE(1);
    Fw::String announceArg(destPath);
    ASSERT_from_fileAnnounce(0, announceArg);

    // Assert we are back in START mode
    ASSERT_EQ(FileUplink::START, this->component.m_receiveMode);

    // Verify the file data
    this->verifyFileData(destPath, linearPacketData, fileSize);

    // Remove the file
    this->removeFile(destPath);
}

void FileUplinkTester ::badChecksum() {
    const char* const sourcePath = "source.bin";
    const char* const destPath = "dest.bin";
    const U32 numPackets = 2;
    U8 packetData[numPackets][5] = {{0, 1, 2, 3, 4}, {5, 6, 7, 8, 9}};
    const U8* const linearPacketData = reinterpret_cast<U8*>(packetData);
    const size_t fileSize = sizeof(packetData);

    // Send the start packet
    this->sendStartPacket(sourcePath, destPath, fileSize);
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_PacketsReceived(0, ++this->expectedPacketsReceived);
    ASSERT_EVENTS_SIZE(0);

    // Send the data packets
    for (size_t i = 0; i < numPackets; ++i) {
        const size_t byteOffset = i * PACKET_SIZE;
        this->sendDataPacket(byteOffset, packetData[i]);
        ASSERT_TLM_SIZE(1);
        ASSERT_TLM_PacketsReceived(0, ++this->expectedPacketsReceived);
        ASSERT_EVENTS_SIZE(0);
    }

    // Send the end packet
    CFDP::Checksum checksum;
    // Perturb the packet data to alter the checksum
    ++packetData[0][0];
    checksum.update(linearPacketData, 0, fileSize);
    this->sendEndPacket(checksum);
    ASSERT_TLM_SIZE(3);
    ASSERT_TLM_PacketsReceived(0, ++this->expectedPacketsReceived);
    ASSERT_TLM_FilesReceivedFailed(0, 1);
    ASSERT_TLM_Warnings(0, 1);

    // A file that fails its checksum is not reported as received and is not
    // announced downstream; only the BadChecksum warning is emitted.
    ASSERT_TLM_FilesReceived_SIZE(0);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_BadChecksum(0, destPath, 202311690, 219088906);
    ASSERT_from_fileAnnounce_SIZE(0);

    // Remove the file
    this->removeFile(destPath);
}

void FileUplinkTester ::fileIncomplete() {
    const char* const destPath = "dest.bin";
    U8 packetData[2][PACKET_SIZE] = {{0, 0, 0, 0, 0}, {5, 6, 7, 8, 9}};
    const U8* const fileData = &packetData[0][0];
    CFDP::Checksum checksum;
    checksum.update(fileData, 0, sizeof(packetData));

    this->sendStartPacket("source.bin", destPath, sizeof(packetData));
    this->sendDataPacket(PACKET_SIZE, packetData[1]);
    this->sendEndPacket(checksum);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_FileIncomplete(0, destPath, PACKET_SIZE, sizeof(packetData));
    ASSERT_TLM_FilesReceivedFailed(0, 1);
    ASSERT_TLM_Warnings(0, 1);
    ASSERT_TLM_FilesReceived_SIZE(0);
    ASSERT_from_fileAnnounce_SIZE(0);
    ASSERT_EQ(FileUplink::START, this->component.m_receiveMode);

    // The ranges of the failed transfer do not count for the next one
    this->sendStartPacket("source.bin", destPath, sizeof(packetData));
    this->sendDataPacket(0, packetData[0]);
    this->sendEndPacket(checksum);
    ASSERT_EVENTS_FileIncomplete_SIZE(1);
    ASSERT_EVENTS_FileIncomplete(0, destPath, PACKET_SIZE, sizeof(packetData));

    this->sendStartPacket("source.bin", destPath, sizeof(packetData));
    this->sendDataPacket(0, packetData[0]);
    this->sendDataPacket(PACKET_SIZE, packetData[1]);
    this->sendEndPacket(checksum);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_FileReceived(0, destPath);
    ASSERT_from_fileAnnounce_SIZE(1);
    this->verifyFileData(destPath, fileData, sizeof(packetData));

    this->removeFile(destPath);
}

void FileUplinkTester ::packetsReversedAndRepeated() {
    const char* const destPath = "dest.bin";
    U8 zeros[PACKET_SIZE] = {};
    const CFDP::Checksum checksum;

    // Repeated bytes do not make up for the missing packet
    this->sendStartPacket("source.bin", destPath, 3 * PACKET_SIZE);
    this->sendDataPacket(2 * PACKET_SIZE, zeros);
    this->sendDataPacket(0, zeros);
    this->sendDataPacket(2 * PACKET_SIZE, zeros);
    this->sendEndPacket(checksum);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_FileIncomplete(0, destPath, 2 * PACKET_SIZE, 3 * PACKET_SIZE);

    // The same packets with the missing one are a complete file
    this->sendStartPacket("source.bin", destPath, 3 * PACKET_SIZE);
    this->sendDataPacket(2 * PACKET_SIZE, zeros);
    this->sendDataPacket(0, zeros);
    this->sendDataPacket(2 * PACKET_SIZE, zeros);
    this->sendDataPacket(PACKET_SIZE, zeros);
    this->sendEndPacket(checksum);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_FileReceived(0, destPath);

    this->removeFile(destPath);
}

void FileUplinkTester ::tooManyRanges() {
    const char* const destPath = "dest.bin";
    // Zeros, because bytes sent again are added to the checksum again
    U8 zeros[PACKET_SIZE] = {};
    const CFDP::Checksum checksum;
    const U32 maxRanges = FileUplink::File::MAX_RANGES;
    const U32 fileSize = 2 * (maxRanges + 1) * PACKET_SIZE;

    for (U32 resend = 0; resend < 2; resend++) {
        this->sendStartPacket("source.bin", destPath, fileSize);
        // Every other packet: the last one needs one range more than there are
        for (U32 i = 0; i <= maxRanges; i++) {
            this->sendDataPacket(2 * i * PACKET_SIZE, zeros);
            ASSERT_EVENTS_SIZE(0);
        }
        ASSERT_EQ(maxRanges, this->component.m_file.m_rangeCount);
        // The packets in between
        for (U32 i = 0; i <= maxRanges; i++) {
            this->sendDataPacket((2 * i + 1) * PACKET_SIZE, zeros);
        }
        if (resend == 1) {
            this->sendDataPacket(2 * maxRanges * PACKET_SIZE, zeros);
        }
        this->sendEndPacket(checksum);
        ASSERT_EVENTS_SIZE(1);
        if (resend == 0) {
            ASSERT_EVENTS_FileIncomplete(0, destPath, fileSize - PACKET_SIZE, fileSize);
        } else {
            ASSERT_EVENTS_FileReceived(0, destPath);
        }
    }

    // Sending a range with other values again covers the file, but the checksum counts the range twice
    U8 data[PACKET_SIZE] = {1, 2, 3, 4, 5};
    const U32 lastOffset = 2 * maxRanges * PACKET_SIZE;
    CFDP::Checksum dataChecksum;
    dataChecksum.update(data, lastOffset, PACKET_SIZE);
    CFDP::Checksum computedChecksum = dataChecksum;
    computedChecksum.update(data, lastOffset, PACKET_SIZE);
    this->sendStartPacket("source.bin", destPath, fileSize);
    for (U32 i = 0; i <= maxRanges; i++) {
        this->sendDataPacket(2 * i * PACKET_SIZE, (i == maxRanges) ? data : zeros);
    }
    for (U32 i = 0; i <= maxRanges; i++) {
        this->sendDataPacket((2 * i + 1) * PACKET_SIZE, zeros);
    }
    this->sendDataPacket(lastOffset, data);
    this->sendEndPacket(dataChecksum);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_BadChecksum(0, destPath, computedChecksum.getValue(), dataChecksum.getValue());
    ASSERT_from_fileAnnounce_SIZE(0);

    this->removeFile(destPath);
}

void FileUplinkTester ::packetOffsetAboveI32Range() {
    const char* const destPath = "dest.bin";
    U8 packetData[PACKET_SIZE] = {1, 2, 3, 4, 5};
    const U32 byteOffset = 0x80000000;

    this->sendStartPacket("source.bin", destPath, static_cast<size_t>(byteOffset) + PACKET_SIZE);
    this->sendDataPacket(byteOffset, packetData);
    // Written, or reported as a write error where the file system cannot represent the offset
    if (this->component.m_lastPacketWriteStatus == Os::File::OP_OK) {
        ASSERT_EVENTS_SIZE(0);
    } else {
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_FileWriteError(0, destPath);
    }
    this->sendCancelPacket();

    this->removeFile(destPath);
}

void FileUplinkTester ::fileOpenError() {
    const char* const sourcePath = "source.bin";
    const char* const destPath = "missing_directory/test.bin";
    this->sendStartPacket(sourcePath, destPath, 0);

    ASSERT_TLM_SIZE(2);
    ASSERT_TLM_PacketsReceived(0, ++this->expectedPacketsReceived);
    ASSERT_TLM_Warnings(0, 1);

    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_FileOpenError(0, destPath);

    ASSERT_EQ(FileUplink::START, this->component.m_receiveMode);
}

void FileUplinkTester ::fileWriteError() {
    const char* const sourcePath = "source.bin";
    const char* const destPath = "dest.bin";
    U8 packetData[] = {0, 1, 2, 3, 4};
    const size_t fileSize = 2 * PACKET_SIZE;

    // Send the start packet (packet 0)
    this->sendStartPacket(sourcePath, destPath, fileSize);
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_PacketsReceived(0, ++this->expectedPacketsReceived);
    ASSERT_EVENTS_SIZE(0);

    // Close the file so writing will fail
    this->component.m_file.osFile.close();

    // Send the data packet (packet 1)
    const size_t byteOffset = PACKET_SIZE;
    this->sendDataPacket(byteOffset, packetData);
    ASSERT_TLM_SIZE(2);
    ASSERT_TLM_PacketsReceived(0, ++this->expectedPacketsReceived);
    ASSERT_TLM_Warnings(0, 1);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_FileWriteError(0, destPath);
}

void FileUplinkTester ::startPacketInDataMode() {
    const char* const sourcePath = "source.bin";
    const char* const destPath = "dest.bin";
    const size_t fileSize = 0;

    this->sendStartPacket(sourcePath, destPath, fileSize);
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_PacketsReceived(0, ++this->expectedPacketsReceived);
    ASSERT_EVENTS_SIZE(0);

    this->sendStartPacket(sourcePath, destPath, fileSize);
    ASSERT_TLM_SIZE(2);
    ASSERT_TLM_PacketsReceived(0, ++this->expectedPacketsReceived);
    ASSERT_TLM_Warnings(0, 1);

    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_InvalidReceiveMode(0, Fw::FilePacket::T_START, FileUplink::DATA);

    ASSERT_EQ(FileUplink::DATA, this->component.m_receiveMode);

    this->removeFile(destPath);
}

void FileUplinkTester ::dataPacketInStartMode() {
    U8 packetData[PACKET_SIZE];
    const size_t byteOffset = 0;
    this->sendDataPacket(byteOffset, packetData);

    ASSERT_TLM_SIZE(2);
    ASSERT_TLM_PacketsReceived(0, ++this->expectedPacketsReceived);
    ASSERT_TLM_Warnings(0, 1);

    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_InvalidReceiveMode(0, Fw::FilePacket::T_DATA, FileUplink::START);
}

void FileUplinkTester ::endPacketInStartMode() {
    CFDP::Checksum checksum;
    this->sendEndPacket(checksum);

    ASSERT_TLM_SIZE(2);
    ASSERT_TLM_PacketsReceived(0, ++this->expectedPacketsReceived);
    ASSERT_TLM_Warnings(0, 1);

    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_InvalidReceiveMode(0, Fw::FilePacket::T_END, FileUplink::START);

    ASSERT_EQ(FileUplink::START, this->component.m_receiveMode);
}

void FileUplinkTester ::packetOutOfBounds() {
    const char* const sourcePath = "source.bin";
    const char* const destPath = "dest.bin";
    const size_t fileSize = 0;

    this->sendStartPacket(sourcePath, destPath, fileSize);
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_PacketsReceived(0, ++this->expectedPacketsReceived);
    ASSERT_EVENTS_SIZE(0);

    const size_t byteOffset = 0;
    U8 packetData[PACKET_SIZE];
    this->sendDataPacket(byteOffset, packetData);

    ASSERT_TLM_SIZE(2);
    ASSERT_TLM_PacketsReceived(0, ++this->expectedPacketsReceived);
    ASSERT_TLM_Warnings(0, 1);

    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PacketOutOfBounds(0, 1, destPath);

    this->removeFile(destPath);
}

void FileUplinkTester ::packetOutOfOrder() {
    const char* const sourcePath = "source.bin";
    const char* const destPath = "dest.bin";
    U8 packetData[] = {5, 6, 7, 8, 9};
    const size_t fileSize = 2 * PACKET_SIZE;

    // Send the start packet (packet 0)
    this->sendStartPacket(sourcePath, destPath, fileSize);
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_PacketsReceived(0, ++this->expectedPacketsReceived);
    ASSERT_EVENTS_SIZE(0);

    // Simulate dropping of packet 1
    ++this->sequenceIndex;

    // Send the data packet (packet 2)
    const size_t byteOffset = PACKET_SIZE;
    this->sendDataPacket(byteOffset, packetData);
    ASSERT_TLM_SIZE(2);
    ASSERT_TLM_PacketsReceived(0, ++this->expectedPacketsReceived);
    ASSERT_TLM_Warnings(0, 1);

    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PacketOutOfOrder(0, 2, 0);

    this->removeFile("test.bin");
}

void FileUplinkTester ::packetDuplicated() {
    const char* const sourcePath = "source.bin";
    const char* const destPath = "dest.bin";
    U8 packetData[] = {5, 6, 7, 8, 9};
    const size_t fileSize = 2 * PACKET_SIZE;

    // Send the start packet (packet 0)
    this->sendStartPacket(sourcePath, destPath, fileSize);
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_PacketsReceived(0, ++this->expectedPacketsReceived);
    ASSERT_EVENTS_SIZE(0);

    ASSERT_EQ(0, component.m_lastSequenceIndex);
    ASSERT_EQ(1, this->sequenceIndex);
    ASSERT_EQ(Os::File::MAX_STATUS, component.m_lastPacketWriteStatus);

    // Send data packet 1
    const size_t byteOffset = 0;
    this->sendDataPacket(byteOffset, packetData);
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_PacketsReceived(0, ++this->expectedPacketsReceived);
    ASSERT_TLM_Warnings_SIZE(0);

    // capture the checksum after sending the first packet
    const ::CFDP::Checksum expectedChecksum(component.m_file.m_checksum);

    // Simulate duplication of packet 1
    --this->sequenceIndex;

    ASSERT_EQ(this->sequenceIndex, component.m_lastSequenceIndex);
    ASSERT_EQ(Os::File::OP_OK, component.m_lastPacketWriteStatus);

    // Send data packet 1 again
    this->sendDataPacket(byteOffset, packetData);
    ASSERT_TLM_SIZE(2);
    ASSERT_TLM_PacketsReceived(0, ++this->expectedPacketsReceived);
    ASSERT_TLM_Warnings(0, 1);

    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PacketDuplicate(0, component.m_lastSequenceIndex);

    // verify that the checksum hasn't changed
    ASSERT_EQ(expectedChecksum, component.m_file.m_checksum);

    this->removeFile("test.bin");
}

void FileUplinkTester ::packetDuplicateThrottleCleared() {
    const char* const sourcePath = "source.bin";
    const char* const destPath = "dest.bin";
    U8 packetData[] = {5, 6, 7, 8, 9};
    const size_t fileSize = 2 * PACKET_SIZE;
    const size_t byteOffset = 0;
    const U32 throttle = FileUplinkComponentBase::EVENTID_PACKETDUPLICATE_THROTTLE;

    // Start a file and send data packet 1
    this->sendStartPacket(sourcePath, destPath, fileSize);
    ASSERT_EVENTS_SIZE(0);
    this->sendDataPacket(byteOffset, packetData);
    ASSERT_EVENTS_SIZE(0);

    // Duplicate packet 1 more often than the throttle allows: the warning stops at the throttle
    for (U32 duplicate = 0; duplicate < throttle + 5; duplicate++) {
        --this->sequenceIndex;
        this->sendDataPacket(byteOffset, packetData);
        ASSERT_EVENTS_PacketDuplicate_SIZE((duplicate < throttle) ? 1 : 0);
    }

    // A new start packet clears the throttle (nasa/fprime#6358): a duplicate in the new file is reported again
    this->sendStartPacket(sourcePath, destPath, fileSize);
    ASSERT_EVENTS_PacketDuplicate_SIZE(0);
    this->sendDataPacket(byteOffset, packetData);
    ASSERT_EVENTS_PacketDuplicate_SIZE(0);
    --this->sequenceIndex;
    this->sendDataPacket(byteOffset, packetData);
    ASSERT_EVENTS_PacketDuplicate_SIZE(1);
    ASSERT_EVENTS_PacketDuplicate(0, 1);

    this->removeFile("test.bin");
}

void FileUplinkTester ::cancelPacketInStartMode() {
    const char* const sourcePath = "source.bin";
    const char* const destPath = "dest.bin";
    const size_t fileSize = 0;

    // Send the start packet (packet 0)
    this->sendStartPacket(sourcePath, destPath, fileSize);
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_PacketsReceived(0, ++this->expectedPacketsReceived);
    ASSERT_EVENTS_SIZE(0);

    // Send a cancel packet
    this->sendCancelPacket();
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_PacketsReceived(0, ++this->expectedPacketsReceived);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_UplinkCanceled_SIZE(1);

    // Check component state
    ASSERT_EQ(0U, this->component.m_lastSequenceIndex);
    ASSERT_EQ(FileUplink::START, this->component.m_receiveMode);

    // Remove the file
    this->removeFile("test.bin");
}

void FileUplinkTester ::cancelPacketInDataMode() {
    const char* const sourcePath = "source.bin";
    const char* const destPath = "dest.bin";
    U8 packetData[] = {0, 1, 2, 3, 4};
    const size_t fileSize = 2 * PACKET_SIZE;

    // Send the start packet (packet 0)
    this->sendStartPacket(sourcePath, destPath, fileSize);
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_PacketsReceived(0, ++this->expectedPacketsReceived);
    ASSERT_EVENTS_SIZE(0);

    // Send the data packet (packet 1)
    const size_t byteOffset = PACKET_SIZE;
    this->sendDataPacket(byteOffset, packetData);
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_PacketsReceived(0, ++this->expectedPacketsReceived);
    ASSERT_EVENTS_SIZE(0);

    // Send a cancel packet
    this->sendCancelPacket();
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_PacketsReceived(0, ++this->expectedPacketsReceived);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_UplinkCanceled_SIZE(1);

    // Check component state
    ASSERT_EQ(0U, this->component.m_lastSequenceIndex);
    ASSERT_EQ(FileUplink::START, this->component.m_receiveMode);

    // Remove the file
    this->removeFile("test.bin");
}

void FileUplinkTester ::tooShortPacket() {
    // One byte cannot hold a packet descriptor
    U8 data[1] = {0xFF};
    this->sendRawPacket(data, sizeof(data));

    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_InvalidPacketReceived(0, static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_UNKNOWN));
    ASSERT_TLM_SIZE(0);
}

void FileUplinkTester ::descriptorOnlyPacket() {
    // Exactly the FW_PACKET_FILE descriptor with no body. Before the fix this reached
    // FilePacket::fromBuffer with a zero-length buffer and tripped an assertion.
    U8 data[sizeof(FwPacketDescriptorType)];
    this->writeFileDescriptor(data);
    this->sendRawPacket(data, sizeof(data));

    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_InvalidPacketReceived(0, static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_UNKNOWN));
    ASSERT_TLM_SIZE(0);
}

void FileUplinkTester ::truncatedBodyPacket() {
    // Descriptor plus one body byte: too short for a file packet header, so a decode error
    U8 data[sizeof(FwPacketDescriptorType) + 1];
    this->writeFileDescriptor(data);
    data[sizeof(FwPacketDescriptorType)] = 0;
    this->sendRawPacket(data, sizeof(data));

    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_DecodeError_SIZE(1);
    ASSERT_TLM_SIZE(0);
}

// ----------------------------------------------------------------------
// Handlers for from ports
// ----------------------------------------------------------------------

void FileUplinkTester ::from_bufferSendOut_handler(const FwIndexType portNum, Fw::Buffer& buffer) {
    this->pushFromPortEntry_bufferSendOut(buffer);
}

void FileUplinkTester ::from_pingOut_handler(const FwIndexType portNum, U32 key) {
    this->pushFromPortEntry_pingOut(key);
}

// ----------------------------------------------------------------------
// Helper methods
// ----------------------------------------------------------------------

void FileUplinkTester ::connectPorts() {
    // bufferSendIn
    this->connect_to_bufferSendIn(0, this->component.get_bufferSendIn_InputPort(0));

    // timeCaller
    this->component.set_timeCaller_OutputPort(0, this->get_from_timeCaller(0));

    // bufferSendOut
    this->component.set_bufferSendOut_OutputPort(0, this->get_from_bufferSendOut(0));

    // tlmOut
    this->component.set_tlmOut_OutputPort(0, this->get_from_tlmOut(0));

    // eventOut
    this->component.set_eventOut_OutputPort(0, this->get_from_eventOut(0));

    // LogText
    this->component.set_LogText_OutputPort(0, this->get_from_LogText(0));

    // pingIn
    this->connect_to_pingIn(0, this->component.get_pingIn_InputPort(0));

    // pingOut
    this->component.set_pingOut_OutputPort(0, this->get_from_pingOut(0));

    // announce
    this->component.set_fileAnnounce_OutputPort(0, this->get_from_fileAnnounce(0));
}

void FileUplinkTester ::initComponents() {
    this->init();
    this->component.init(QUEUE_DEPTH, INSTANCE);
}

void FileUplinkTester ::sendRawPacket(U8* const data, const size_t size) {
    this->clearHistory();

    Fw::Buffer buffer(data, static_cast<Fw::Buffer::SizeType>(size));
    this->invoke_to_bufferSendIn(0, buffer);
    this->component.doDispatch();

    // The buffer is always handed back to the sender
    ASSERT_from_bufferSendOut_SIZE(1);
    ASSERT_from_bufferSendOut(0, buffer);
}

void FileUplinkTester ::writeFileDescriptor(U8* const data) {
    Fw::Buffer buffer(data, sizeof(FwPacketDescriptorType));
    const Fw::SerializeStatus status =
        buffer.getSerializer().serializeFrom(static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_FILE));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, status);
}

void FileUplinkTester ::sendFilePacket(const Fw::FilePacket& filePacket) {
    this->clearHistory();

    const size_t bufferSize = filePacket.bufferSize() + sizeof(FwPacketDescriptorType);
    U8 bufferData[bufferSize];
    Fw::Buffer buffer(bufferData, bufferSize);

    // Serialize the packet descriptor FW_PACKET_FILE to the buffer
    Fw::SerializeStatus status =
        buffer.getSerializer().serializeFrom(static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_FILE));
    FW_ASSERT(status == Fw::FW_SERIALIZE_OK);
    // Serialize the filePacket content into the buffer after the packet descriptor token
    Fw::Buffer offsetBuffer(buffer.getData() + sizeof(FwPacketDescriptorType),
                            bufferSize - sizeof(FwPacketDescriptorType));
    status = filePacket.toBuffer(offsetBuffer);
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, status);

    this->invoke_to_bufferSendIn(0, buffer);
    this->component.doDispatch();

    ASSERT_from_bufferSendOut_SIZE(1);
    ASSERT_from_bufferSendOut(0, buffer);
}

void FileUplinkTester ::sendStartPacket(const char* const sourcePath,
                                        const char* const destPath,
                                        const size_t fileSize) {
    Fw::FilePacket::StartPacket startPacket;
    startPacket.initialize(fileSize, sourcePath, destPath);
    Fw::FilePacket filePacket;
    filePacket.fromStartPacket(startPacket);
    this->sendFilePacket(filePacket);
    this->sequenceIndex = 1;
}

void FileUplinkTester ::sendDataPacket(const size_t byteOffset, U8* const packetData) {
    Fw::FilePacket::DataPacket tempDataPacket;
    tempDataPacket.initialize(this->sequenceIndex++, static_cast<U32>(byteOffset), PACKET_SIZE, packetData);
    const Fw::FilePacket::DataPacket dataPacket = tempDataPacket;

    Fw::FilePacket filePacket;
    filePacket.fromDataPacket(dataPacket);
    this->sendFilePacket(filePacket);
}

void FileUplinkTester ::sendEndPacket(const CFDP::Checksum& checksum) {
    Fw::FilePacket::Header tempHeader;
    tempHeader.initialize(Fw::FilePacket::T_END, this->sequenceIndex++);
    const Fw::FilePacket::Header header = tempHeader;

    Fw::FilePacket::EndPacket endPacket;
    endPacket.m_header = header;
    endPacket.setChecksum(checksum);
    Fw::FilePacket filePacket;
    filePacket.fromEndPacket(endPacket);
    this->sendFilePacket(filePacket);
}

void FileUplinkTester ::sendCancelPacket() {
    Fw::FilePacket::Header tmpHeader;
    tmpHeader.initialize(Fw::FilePacket::T_CANCEL, this->sequenceIndex++);
    const Fw::FilePacket::Header header = tmpHeader;

    Fw::FilePacket::CancelPacket tmpCancelPacket;
    tmpCancelPacket.initialize(header.getSequenceIndex());
    tmpCancelPacket.m_header = header;
    const Fw::FilePacket::CancelPacket cancelPacket = tmpCancelPacket;

    Fw::FilePacket filePacket;
    filePacket.fromCancelPacket(cancelPacket);
    this->sendFilePacket(filePacket);
}

void FileUplinkTester ::verifyFileData(const char* const path, const U8* const sentData, const size_t dataSize) {
    Os::File file;
    U8 fileData[dataSize];

    file.open(path, Os::File::OPEN_READ);

    FwSizeType intSize = static_cast<FwSizeType>(dataSize);
    const Os::File::Status status = file.read(fileData, intSize);

    ASSERT_EQ(Os::File::OP_OK, status);
    ASSERT_EQ(static_cast<size_t>(intSize), dataSize);
    for (size_t i = 0; i < dataSize; ++i) {
        ASSERT_EQ(sentData[i], fileData[i]);
    }
}

void FileUplinkTester ::removeFile(const char* const path) {
    // status from unlink is a platform integer
    const int status = ::unlink(path);
    if (status != 0) {
        ASSERT_EQ(ENOENT, errno);
    }
}

}  // namespace Svc
