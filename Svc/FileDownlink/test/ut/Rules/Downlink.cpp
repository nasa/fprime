// ======================================================================
// \title  Downlink.cpp
// \brief  Rule implementations for the Downlink rule group
//
// The component is driven only through its ports and commands, and
// observed only through its packets, events, telemetry, command responses
// and port calls. Expected behavior comes from a shadow model of the
// queue of files, of the downlink under way and of the cooldown.
// ======================================================================

#include <sys/stat.h>
#include <unistd.h>
#include <CFDP/Checksum/Checksum.hpp>
#include <Fw/FilePacket/FilePacket.hpp>
#include <Fw/Types/String.hpp>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <limits>

#include "STest/Pick/Pick.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "Svc/FileDownlink/test/ut/FileDownlinkTester.hpp"
#include "config/FileDownlinkCfg.hpp"

namespace Svc {

namespace {

// The configuration that the FileDownlinkTester constructor gives to the component
constexpr U32 RULES_COOLDOWN = 500;         //!< Cooldown time
constexpr U32 RULES_CYCLE = 100;            //!< Time between two calls to Run
constexpr U32 RULES_FILE_QUEUE_DEPTH = 10;  //!< Files that can wait for their downlink

//! Most data bytes in one packet
constexpr U32 RULES_MAX_DATA_SIZE =
    FILEDOWNLINK_INTERNAL_BUFFER_SIZE - Fw::FilePacket::DataPacket::HEADERSIZE - sizeof(FwPacketDescriptorType);

}  // namespace

//! Create the files that the rules ask for, and keep the packets instead of returning their buffers
void FileDownlinkTester::rulesSetUp() {
    this->m_rulesHoldBuffers = true;
    // The files, in a directory of this process. The names fit in a command argument.
    this->m_rulesDirectory = "fd_rules_" + std::to_string(getpid());
    ASSERT_EQ(0, mkdir(this->m_rulesDirectory.c_str(), 0777));
    this->m_rulesNames[FILE_SMALL] = this->m_rulesDirectory + "/small.bin";
    this->m_rulesNames[FILE_EXACT] = this->m_rulesDirectory + "/exact.bin";
    this->m_rulesNames[FILE_LARGE] = this->m_rulesDirectory + "/large.bin";
    this->m_rulesNames[FILE_EMPTY] = this->m_rulesDirectory + "/empty.bin";
    this->m_rulesNames[FILE_MISSING] = this->m_rulesDirectory + "/missing.bin";
    this->m_rulesNames[FILE_OUTSIDE] = "/etc/hostname";
    this->m_rulesContents[FILE_SMALL].resize(10);
    this->m_rulesContents[FILE_EXACT].resize(RULES_MAX_DATA_SIZE);
    this->m_rulesContents[FILE_LARGE].resize(3 * RULES_MAX_DATA_SIZE + 17);
    for (U32 kind = 0; kind <= FILE_EMPTY; kind++) {
        for (U8& byte : this->m_rulesContents[kind]) {
            byte = static_cast<U8>(STest::Pick::any());
        }
        this->rulesWriteFile(kind);
    }
}

//! Remove the files of the rules
void FileDownlinkTester::rulesTearDown() {
    for (U32 kind = 0; kind <= FILE_EMPTY; kind++) {
        (void)remove(this->m_rulesNames[kind].c_str());
    }
    (void)rmdir(this->m_rulesDirectory.c_str());
}

//! Apply the Downlink rules in a random order
void FileDownlinkTester::runRandomRules(U32 steps) {
    Downlink__SendFileCommand sendFileCommand;
    Downlink__SendPartialCommand sendPartialCommand;
    Downlink__SendFilePort sendFilePort;
    Downlink__Run run;
    Downlink__ReturnBuffer returnBuffer;
    Downlink__ReturnStaleBuffer returnStaleBuffer;
    Downlink__Cancel cancel;
    Downlink__TruncateFile truncateFile;
    Downlink__Ping ping;
    // Buffers come back often, so that files finish; cancellations and damage are rare
    STest::Rule<FileDownlinkTester>* rules[] = {&sendFileCommand,
                                                &sendPartialCommand,
                                                &sendPartialCommand,
                                                &sendFilePort,
                                                &sendFilePort,
                                                &run,
                                                &run,
                                                &run,
                                                &run,
                                                &run,
                                                &run,
                                                &returnBuffer,
                                                &returnBuffer,
                                                &returnBuffer,
                                                &returnBuffer,
                                                &returnBuffer,
                                                &returnBuffer,
                                                &returnBuffer,
                                                &returnBuffer,
                                                &returnBuffer,
                                                &returnBuffer,
                                                &returnBuffer,
                                                &returnBuffer,
                                                &returnBuffer,
                                                &returnBuffer,
                                                &returnBuffer,
                                                &returnBuffer,
                                                &returnStaleBuffer,
                                                &cancel,
                                                &truncateFile,
                                                &ping};
    STest::RandomScenario<FileDownlinkTester> random("Random Downlink rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
    STest::BoundedScenario<FileDownlinkTester> bounded("Bounded random Downlink rules", random, steps);
    this->rulesSetUp();
    const U32 applied = bounded.run(*this);
    ASSERT_EQ(steps, applied);
}

//! Run the component task once
void FileDownlinkTester::rulesDispatch() {
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->component.doDispatch());
}

//! Forget what the component sent so far
void FileDownlinkTester::rulesClear() {
    this->clearHistory();
    this->m_rulesPackets.clear();
}

//! Write a file with its contents
void FileDownlinkTester::rulesWriteFile(U32 kind) {
    std::ofstream stream(this->m_rulesNames[kind], std::ios::binary | std::ios::trunc);
    stream.write(reinterpret_cast<const char*>(this->m_rulesContents[kind].data()),
                 static_cast<std::streamsize>(this->m_rulesContents[kind].size()));
    ASSERT_TRUE(stream.good());
}

//! Pick the file and the destination of a request
void FileDownlinkTester::rulesPickRequest(RulesRequest& request) {
    request.file = STest::Pick::lowerUpper(0, RULES_NUM_FILES - 1);
    request.dest = "dest" + std::to_string(STest::Pick::lowerUpper(0, 99)) + ".bin";
    request.cmdSeq = STest::Pick::any();
    request.context = std::numeric_limits<U32>::max();
    request.offset = 0;
    request.length = 0;
}

//! Pick the part of the file that a request asks for: within the file, at its end, or beyond
void FileDownlinkTester::rulesPickPart(RulesRequest& request) {
    const U32 size = static_cast<U32>(this->m_rulesContents[request.file].size());
    switch (STest::Pick::lowerUpper(0, 4)) {
        case 0:
            request.offset = 0;
            break;
        case 1:
            request.offset = STest::Pick::lowerUpper(0, size);
            break;
        case 2:
            request.offset = size + STest::Pick::lowerUpper(0, 3);
            break;
        case 3:
            request.offset = (size > 0) ? (size - 1) : 0;
            break;
        default:
            request.offset = STest::Pick::any();
            break;
    }
    switch (STest::Pick::lowerUpper(0, 4)) {
        case 0:
            request.length = 0;
            break;
        case 1:
            request.length = STest::Pick::lowerUpper(1, size + 5);
            break;
        case 2:
            request.length = (request.offset < size) ? (size - request.offset) : 1;
            break;
        case 3:
            request.length = std::numeric_limits<U32>::max() - STest::Pick::lowerUpper(0, 3);
            break;
        default:
            request.length = STest::Pick::lowerUpper(1, RULES_MAX_DATA_SIZE + 1);
            break;
    }
}

//! Check that a command is queued, or refused when no more files can wait
void FileDownlinkTester::rulesCheckCommandQueued(const RulesRequest& request) {
    ASSERT_EVENTS_SIZE(0);
    ASSERT_EQ(0U, this->m_rulesPackets.size());
    if (this->m_rulesQueue.size() < RULES_FILE_QUEUE_DEPTH) {
        // The response comes when the downlink ends
        ASSERT_CMD_RESPONSE_SIZE(0);
        this->m_rulesQueue.push_back(request);
    } else {
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, request.opcode, request.cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
    }
}

//! Check the report that ends the request under way.
//! The default configuration reports success, whatever the outcome.
void FileDownlinkTester::rulesCheckDone() {
    if (this->m_rulesCurrent.isCommand) {
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, this->m_rulesCurrent.opcode, this->m_rulesCurrent.cmdSeq, Fw::CmdResponse::OK);
        ASSERT_from_FileComplete_SIZE(0);
    } else {
        ASSERT_CMD_RESPONSE_SIZE(0);
        ASSERT_from_FileComplete_SIZE(1);
        ASSERT_from_FileComplete(
            0, Svc::SendFileResponse(SendFileStatus(SendFileStatus::STATUS_OK), this->m_rulesCurrent.context));
    }
}

//! Check that one more warning is counted
void FileDownlinkTester::rulesCheckWarning() {
    this->m_rulesWarnings++;
    ASSERT_TLM_Warnings_SIZE(1);
    ASSERT_TLM_Warnings(0, this->m_rulesWarnings);
}

//! Check that one packet went out, and read it
void FileDownlinkTester::rulesCheckPacket(Fw::FilePacket& packet, Fw::FilePacket::Type type, U32 expectedIndex) {
    ASSERT_EQ(1U, this->m_rulesPackets.size());
    std::vector<U8>& bytes = this->m_rulesPackets[0];
    ASSERT_GT(bytes.size(), sizeof(FwPacketDescriptorType));
    const Fw::Buffer buffer(&bytes[sizeof(FwPacketDescriptorType)],
                            static_cast<Fw::Buffer::SizeType>(bytes.size() - sizeof(FwPacketDescriptorType)));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, packet.fromBuffer(buffer));
    ASSERT_EQ(type, packet.asHeader().getType());
    ASSERT_EQ(expectedIndex, packet.asHeader().getSequenceIndex());
    this->m_rulesPacketsSent++;
    ASSERT_TLM_PacketsSent_SIZE(1);
    ASSERT_TLM_PacketsSent(0, this->m_rulesPacketsSent);
}

//! The downlink under way is over: the cooldown starts
void FileDownlinkTester::rulesStartCooldown() {
    this->m_rulesMode = RulesMode::COOLDOWN;
    this->m_rulesTimer = 0;
    if (this->m_rulesTruncated) {
        // Put the file back for the requests to come
        this->rulesWriteFile(this->m_rulesCurrent.file);
        this->m_rulesTruncated = false;
    }
}

//! Check the start of the next file in the queue
void FileDownlinkTester::rulesCheckStart() {
    this->m_rulesCurrent = this->m_rulesQueue.front();
    this->m_rulesQueue.pop_front();
    const char* const source = this->m_rulesNames[this->m_rulesCurrent.file].c_str();
    const char* const dest = this->m_rulesCurrent.dest.c_str();
    const U32 size = static_cast<U32>(this->m_rulesContents[this->m_rulesCurrent.file].size());
    const U32 offset = this->m_rulesCurrent.offset;
    U32 length = this->m_rulesCurrent.length;

    if (this->m_rulesCurrent.file == FILE_MISSING) {
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_FileOpenError_SIZE(1);
        ASSERT_EVENTS_FileOpenError(0, source);
    } else if (this->m_rulesCurrent.file == FILE_OUTSIDE) {
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_SourceOutOfSandbox_SIZE(1);
        ASSERT_EVENTS_SourceOutOfSandbox(0, source);
    } else if (size == 0) {
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_DownlinkZeroSizeFile_SIZE(1);
        ASSERT_EVENTS_DownlinkZeroSizeFile(0, source);
    } else if (offset >= size) {
        // Nothing to send from there: this is not counted as a warning, and a cooldown follows
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_DownlinkPartialFail_SIZE(1);
        ASSERT_EVENTS_DownlinkPartialFail(0, source, dest, offset, size);
        ASSERT_TLM_SIZE(0);
        ASSERT_EQ(0U, this->m_rulesPackets.size());
        this->rulesCheckDone();
        this->rulesStartCooldown();
        return;
    } else {
        // The downlink starts. A part that goes beyond the end of the file is cut there.
        if (length > size - offset) {
            ASSERT_EVENTS_SIZE(2);
            ASSERT_EVENTS_DownlinkPartialWarning_SIZE(1);
            ASSERT_EVENTS_DownlinkPartialWarning(0, offset, length, size, source, dest);
            length = size - offset;
        } else {
            ASSERT_EVENTS_SIZE(1);
        }
        if (length == 0) {
            length = size - offset;
        }
        ASSERT_EVENTS_SendStarted_SIZE(1);
        ASSERT_EVENTS_SendStarted(0, length, source, dest);
        Fw::FilePacket packet;
        this->rulesCheckPacket(packet, Fw::FilePacket::T_START, 0);
        const Fw::FilePacket::StartPacket& start = packet.asStartPacket();
        ASSERT_EQ(size, start.getFileSize());
        ASSERT_EQ(std::string(source),
                  std::string(start.getSourcePath().getValue(), start.getSourcePath().getLength()));
        ASSERT_EQ(std::string(dest),
                  std::string(start.getDestinationPath().getValue(), start.getDestinationPath().getLength()));
        ASSERT_TLM_SIZE(1);
        ASSERT_CMD_RESPONSE_SIZE(0);
        ASSERT_from_FileComplete_SIZE(0);
        this->m_rulesMode = RulesMode::WAIT;
        this->m_rulesStep = RulesStep::START;
        this->m_rulesSequenceIndex = 1;
        this->m_rulesOffset = offset;
        this->m_rulesEnd = offset + length;
        this->m_rulesChecksum = CFDP::Checksum();
        return;
    }
    // The file cannot be sent: a warning is counted, and the next file can start at once
    this->rulesCheckWarning();
    ASSERT_TLM_SIZE(1);
    ASSERT_EQ(0U, this->m_rulesPackets.size());
    this->rulesCheckDone();
}

// ----------------------------------------------------------------------
// Requests
// ----------------------------------------------------------------------

bool FileDownlinkTester::Downlink__SendFileCommand__precondition() const {
    return true;
}

void FileDownlinkTester::Downlink__SendFileCommand__action() {
    this->rulesClear();
    RulesRequest request;
    this->rulesPickRequest(request);
    request.isCommand = true;
    request.opcode = FileDownlink::OPCODE_SENDFILE;
    this->sendCmd_SendFile(0, request.cmdSeq, Fw::CmdStringArg(this->m_rulesNames[request.file].c_str()),
                           Fw::CmdStringArg(request.dest.c_str()));
    this->rulesDispatch();
    this->rulesCheckCommandQueued(request);
}

bool FileDownlinkTester::Downlink__SendPartialCommand__precondition() const {
    return true;
}

void FileDownlinkTester::Downlink__SendPartialCommand__action() {
    this->rulesClear();
    RulesRequest request;
    this->rulesPickRequest(request);
    this->rulesPickPart(request);
    request.isCommand = true;
    request.opcode = FileDownlink::OPCODE_SENDPARTIAL;
    this->sendCmd_SendPartial(0, request.cmdSeq, Fw::CmdStringArg(this->m_rulesNames[request.file].c_str()),
                              Fw::CmdStringArg(request.dest.c_str()), request.offset, request.length);
    this->rulesDispatch();
    this->rulesCheckCommandQueued(request);
}

bool FileDownlinkTester::Downlink__SendFilePort__precondition() const {
    return true;
}

void FileDownlinkTester::Downlink__SendFilePort__action() {
    this->rulesClear();
    RulesRequest request;
    this->rulesPickRequest(request);
    this->rulesPickPart(request);
    request.isCommand = false;
    request.opcode = 0;
    // One time in ten a name is as long as a file name can be, or longer: no command can carry such a name
    const U32 nameChoice = STest::Pick::lowerUpper(0, 19);
    const Fw::FileNameString fileName;
    const std::string tooLong(static_cast<size_t>(fileName.getCapacity()) + STest::Pick::lowerUpper(0, 5), 'n');
    const Fw::String source((nameChoice == 0) ? tooLong.c_str() : this->m_rulesNames[request.file].c_str());
    const Fw::String dest((nameChoice == 1) ? tooLong.c_str() : request.dest.c_str());
    ASSERT_GE(source.getCapacity(), tooLong.size());

    const Svc::SendFileResponse response = this->invoke_to_SendFile(0, source, dest, request.offset, request.length);

    // Each request takes a context, accepted or not
    request.context = this->m_rulesNextContext;
    this->m_rulesNextContext++;
    ASSERT_EQ(0U, this->m_rulesPackets.size());
    ASSERT_CMD_RESPONSE_SIZE(0);
    ASSERT_from_FileComplete_SIZE(0);
    if (nameChoice <= 1) {
        ASSERT_EVENTS_SIZE(1);
        if (nameChoice == 0) {
            ASSERT_EVENTS_FilenameSourceOverflow_SIZE(1);
        } else {
            ASSERT_EVENTS_FilenameDestinationOverflow_SIZE(1);
        }
        ASSERT_EQ(SendFileStatus::STATUS_ERROR, response.get_status());
        ASSERT_EQ(std::numeric_limits<U32>::max(), response.get_context());
    } else if (this->m_rulesQueue.size() < RULES_FILE_QUEUE_DEPTH) {
        ASSERT_EVENTS_SIZE(0);
        ASSERT_EQ(SendFileStatus::STATUS_OK, response.get_status());
        ASSERT_EQ(request.context, response.get_context());
        this->m_rulesQueue.push_back(request);
    } else {
        // No more files can wait
        ASSERT_EVENTS_SIZE(0);
        ASSERT_EQ(SendFileStatus::STATUS_ERROR, response.get_status());
        ASSERT_EQ(std::numeric_limits<U32>::max(), response.get_context());
    }
}

// ----------------------------------------------------------------------
// Cycles
// ----------------------------------------------------------------------

bool FileDownlinkTester::Downlink__Run__precondition() const {
    return true;
}

void FileDownlinkTester::Downlink__Run__action() {
    this->rulesClear();
    this->invoke_to_Run(0, 0);
    this->rulesDispatch();
    if ((this->m_rulesMode == RulesMode::IDLE) && (!this->m_rulesQueue.empty())) {
        this->rulesCheckStart();
        return;
    }
    if (this->m_rulesMode == RulesMode::COOLDOWN) {
        if (this->m_rulesTimer >= RULES_COOLDOWN) {
            this->m_rulesTimer = 0;
            this->m_rulesMode = RulesMode::IDLE;
        } else {
            this->m_rulesTimer += RULES_CYCLE;
        }
    }
    // Nothing shows: no file starts in the cycle that ends the cooldown
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(0);
    ASSERT_CMD_RESPONSE_SIZE(0);
    ASSERT_from_FileComplete_SIZE(0);
    ASSERT_EQ(0U, this->m_rulesPackets.size());
}

// ----------------------------------------------------------------------
// Buffers
// ----------------------------------------------------------------------

bool FileDownlinkTester::Downlink__ReturnBuffer__precondition() const {
    // A packet is out
    return (this->m_rulesMode == RulesMode::WAIT) || (this->m_rulesMode == RulesMode::CANCEL);
}

void FileDownlinkTester::Downlink__ReturnBuffer__action() {
    Fw::Buffer buffer = this->m_rulesLastBuffer;
    this->rulesClear();
    this->invoke_to_bufferReturn(0, buffer);
    this->rulesDispatch();

    const char* const source = this->m_rulesNames[this->m_rulesCurrent.file].c_str();
    const char* const dest = this->m_rulesCurrent.dest.c_str();

    if ((this->m_rulesStep == RulesStep::END) || (this->m_rulesStep == RulesStep::CANCEL)) {
        // The last packet is back: the file is done
        ASSERT_EVENTS_SIZE(1);
        if (this->m_rulesStep == RulesStep::END) {
            // A cancellation that comes after the last data packet changes nothing
            ASSERT_EVENTS_FileSent_SIZE(1);
            ASSERT_EVENTS_FileSent(0, source, dest);
            this->m_rulesFilesSent++;
            ASSERT_TLM_SIZE(1);
            ASSERT_TLM_FilesSent_SIZE(1);
            ASSERT_TLM_FilesSent(0, this->m_rulesFilesSent);
        } else {
            ASSERT_EVENTS_DownlinkCanceled_SIZE(1);
            ASSERT_EVENTS_DownlinkCanceled(0, source, dest);
            ASSERT_TLM_SIZE(0);
        }
        ASSERT_EQ(0U, this->m_rulesPackets.size());
        this->rulesCheckDone();
        this->rulesStartCooldown();
        return;
    }

    Fw::FilePacket packet;
    if (this->m_rulesStep == RulesStep::DATA) {
        // All the data is out: the end packet carries the checksum of what was sent
        this->rulesCheckPacket(packet, Fw::FilePacket::T_END, this->m_rulesSequenceIndex);
        CFDP::Checksum checksum;
        packet.asEndPacket().getChecksum(checksum);
        ASSERT_EQ(this->m_rulesChecksum.getValue(), checksum.getValue());
        this->m_rulesStep = RulesStep::END;
    } else if (this->m_rulesMode == RulesMode::CANCEL) {
        this->rulesCheckPacket(packet, Fw::FilePacket::T_CANCEL, this->m_rulesSequenceIndex);
        this->m_rulesStep = RulesStep::CANCEL;
    } else {
        const U32 remaining = this->m_rulesEnd - this->m_rulesOffset;
        const U32 size = FW_MIN(remaining, RULES_MAX_DATA_SIZE);
        if (this->m_rulesTruncated) {
            // The data is no longer there: the downlink stops
            ASSERT_EVENTS_SIZE(2);
            ASSERT_EVENTS_FileReadError_SIZE(1);
            ASSERT_EVENTS_FileReadError(0, source, Os::File::BAD_SIZE);
            ASSERT_EVENTS_SendDataFail_SIZE(1);
            ASSERT_EVENTS_SendDataFail(0, source, this->m_rulesOffset);
            this->rulesCheckWarning();
            ASSERT_TLM_SIZE(1);
            ASSERT_EQ(0U, this->m_rulesPackets.size());
            this->rulesCheckDone();
            this->rulesStartCooldown();
            return;
        }
        this->rulesCheckPacket(packet, Fw::FilePacket::T_DATA, this->m_rulesSequenceIndex);
        const Fw::FilePacket::DataPacket& data = packet.asDataPacket();
        ASSERT_EQ(this->m_rulesOffset, data.getByteOffset());
        ASSERT_EQ(size, data.getDataSize());
        const U8* const expected = &this->m_rulesContents[this->m_rulesCurrent.file][this->m_rulesOffset];
        ASSERT_EQ(0, memcmp(expected, data.getData(), size));
        this->m_rulesChecksum.update(expected, this->m_rulesOffset, size);
        this->m_rulesSequenceIndex++;
        this->m_rulesOffset += size;
        if (this->m_rulesOffset == this->m_rulesEnd) {
            this->m_rulesStep = RulesStep::DATA;
        }
    }
    // One packet is out again, and nothing else shows
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(1);
    ASSERT_CMD_RESPONSE_SIZE(0);
    ASSERT_from_FileComplete_SIZE(0);
    this->m_rulesMode = RulesMode::WAIT;
}

bool FileDownlinkTester::Downlink__ReturnStaleBuffer__precondition() const {
    return true;
}

void FileDownlinkTester::Downlink__ReturnStaleBuffer__action() {
    this->rulesClear();
    // A buffer that the component did not send last: its context is ahead of all those in use
    U8 data[4] = {};
    Fw::Buffer buffer(data, sizeof(data), this->m_rulesLastBuffer.getContext() + STest::Pick::lowerUpper(1, 1000));
    this->invoke_to_bufferReturn(0, buffer);
    this->rulesDispatch();
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(0);
    ASSERT_CMD_RESPONSE_SIZE(0);
    ASSERT_from_FileComplete_SIZE(0);
    ASSERT_EQ(0U, this->m_rulesPackets.size());
}

// ----------------------------------------------------------------------
// Cancel, truncate, ping
// ----------------------------------------------------------------------

bool FileDownlinkTester::Downlink__Cancel__precondition() const {
    return true;
}

void FileDownlinkTester::Downlink__Cancel__action() {
    this->rulesClear();
    const U32 cmdSeq = STest::Pick::any();
    this->sendCmd_Cancel(0, cmdSeq);
    this->rulesDispatch();
    // Accepted in any state; it only acts on a downlink under way
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileDownlink::OPCODE_CANCEL, cmdSeq, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(0);
    ASSERT_EQ(0U, this->m_rulesPackets.size());
    if (this->m_rulesMode == RulesMode::WAIT) {
        this->m_rulesMode = RulesMode::CANCEL;
    }
}

bool FileDownlinkTester::Downlink__TruncateFile__precondition() const {
    return ((this->m_rulesMode == RulesMode::WAIT) || (this->m_rulesMode == RulesMode::CANCEL)) &&
           (!this->m_rulesTruncated);
}

void FileDownlinkTester::Downlink__TruncateFile__action() {
    ASSERT_EQ(0, truncate(this->m_rulesNames[this->m_rulesCurrent.file].c_str(), 0));
    this->m_rulesTruncated = true;
}

bool FileDownlinkTester::Downlink__Ping__precondition() const {
    return true;
}

void FileDownlinkTester::Downlink__Ping__action() {
    this->rulesClear();
    const U32 key = STest::Pick::any();
    this->invoke_to_pingIn(0, key);
    this->rulesDispatch();
    ASSERT_from_pingOut_SIZE(1);
    ASSERT_from_pingOut(0, key);
    ASSERT_EVENTS_SIZE(0);
}

}  // namespace Svc
