// ======================================================================
// \title  Uplink.cpp
// \brief  Rule implementations for the Uplink rule group
//
// The component is driven only through its ports, and observed only
// through its events, telemetry, returned buffers and the files it
// writes. Expected behavior comes from a shadow model of the receive
// mode, the file being received and the warning throttles.
// ======================================================================

#include <sys/stat.h>
#include <unistd.h>
#include <Fw/Com/ComPacket.hpp>
#include <Fw/FilePacket/FilePacket.hpp>
#include <Fw/Test/UnitTest.hpp>
#include <algorithm>
#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <limits>
#include "STest/Pick/Pick.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "Svc/FileUplink/test/ut/FileUplinkTester.hpp"

namespace Svc {

namespace {

constexpr U32 RULES_DESCRIPTOR_SIZE = static_cast<U32>(sizeof(FwPacketDescriptorType));
constexpr U32 RULES_MAX_FILE_SIZE = 300;
constexpr U32 RULES_MAX_DATA_SIZE = 64;
constexpr U32 RULES_NUM_FILES = 3;

// Values the component reports for its receive mode
constexpr U32 RULES_MODE_START = 0;
constexpr U32 RULES_MODE_DATA = 1;

// Limits of the throttled events
constexpr U32 RULES_THROTTLE_INVALID_MODE = 5;
constexpr U32 RULES_THROTTLE_OUT_OF_BOUNDS = 5;
constexpr U32 RULES_THROTTLE_OUT_OF_ORDER = 20;
constexpr U32 RULES_THROTTLE_DUPLICATE = 20;

}  // namespace

//! Restrict the component to a directory of this process
void FileUplinkTester::rulesSetUp() {
    // Uplinked files go to a directory of their own
    char directory[32];
    (void)snprintf(directory, sizeof(directory), "fu_rules_%d", static_cast<int>(getpid()));
    this->m_rulesDirectory = directory;
    (void)::mkdir(directory, 0777);
    // Only files in that directory may be written
    this->component.configure(directory);
}

//! Remove what the rules left in the file system
void FileUplinkTester::rulesTearDown() {
    for (const auto& file : this->m_rulesContents) {
        (void)::unlink(file.first.c_str());
    }
    (void)::rmdir(this->m_rulesDirectory.c_str());
}

//! Apply the Uplink rules in a random order
void FileUplinkTester::runRandomRules(U32 steps) {
    Uplink__Start start;
    Uplink__Data data;
    Uplink__End end;
    Uplink__Cancel cancel;
    Uplink__ShortBuffer shortBuffer;
    Uplink__WrongType wrongType;
    Uplink__Undecodable undecodable;
    Uplink__Ping ping;
    STest::Rule<FileUplinkTester>* rules[] = {&start, &data, &data,        &data,      &data,        &data,
                                              &data,  &data, &data,        &end,       &end,         &cancel,
                                              &data,  &data, &shortBuffer, &wrongType, &undecodable, &ping};
    STest::RandomScenario<FileUplinkTester> random("Random Uplink rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
    STest::BoundedScenario<FileUplinkTester> bounded("Bounded random Uplink rules", random, steps);
    this->rulesSetUp();
    const U32 applied = bounded.run(*this);
    ASSERT_EQ(steps, applied);
    // Leave no file open
    cancel.apply(*this);
}

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------
//! Start a frame holding a packet type, and return the space for the rest
Fw::Buffer FileUplinkTester::rulesStartFrame(FwPacketDescriptorType descriptor) {
    Fw::Buffer whole(this->m_rulesFrame, sizeof(this->m_rulesFrame));
    const Fw::SerializeStatus status = whole.getSerializer().serializeFrom(descriptor);
    EXPECT_EQ(Fw::FW_SERIALIZE_OK, status);
    return Fw::Buffer(&this->m_rulesFrame[RULES_DESCRIPTOR_SIZE],
                      static_cast<Fw::Buffer::SizeType>(sizeof(this->m_rulesFrame)) - RULES_DESCRIPTOR_SIZE);
}

//! Send the first bytes of the frame and run the component task once
void FileUplinkTester::rulesSendFrame(U32 size) {
    this->clearHistory();
    this->m_rulesEvents = 0;
    this->m_rulesWarningsBefore = this->m_rulesWarnings;
    Fw::Buffer buffer(this->m_rulesFrame, size);
    this->invoke_to_bufferSendIn(0, buffer);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->component.doDispatch());
    // The buffer always comes back
    ASSERT_from_bufferSendOut_SIZE(1);
    ASSERT_from_bufferSendOut(0, buffer);
    ASSERT_from_pingOut_SIZE(0);
}

//! Send a file packet in a frame
template <typename Packet>
void FileUplinkTester::rulesSendPacket(const Packet& packet) {
    Fw::Buffer space = this->rulesStartFrame(static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_FILE));
    space.setSize(packet.bufferSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, packet.toBuffer(space));
    this->rulesSendFrame(RULES_DESCRIPTOR_SIZE + packet.bufferSize());
    // Every file packet is counted
    this->m_rulesPackets++;
    ASSERT_TLM_PacketsReceived_SIZE(1);
    ASSERT_TLM_PacketsReceived(0, this->m_rulesPackets);
}

//! Model a warning. Return whether its event is emitted.
bool FileUplinkTester::rulesWarn(U32* throttleCount, U32 throttle) {
    // Warnings are counted even when their event is throttled
    this->m_rulesWarnings++;
    if (throttleCount != nullptr) {
        if (*throttleCount >= throttle) {
            return false;
        }
        (*throttleCount)++;
    }
    this->m_rulesEvents++;
    return true;
}

//! Model the receipt of a sequence index in DATA mode
void FileUplinkTester::rulesCheckSequenceIndex(U32 seqIndex) {
    if (seqIndex != this->m_rulesLastSequenceIndex + 1) {
        if (this->rulesWarn(&this->m_rulesOutOfOrderCount, RULES_THROTTLE_OUT_OF_ORDER)) {
            ASSERT_EVENTS_PacketOutOfOrder_SIZE(1);
            ASSERT_EVENTS_PacketOutOfOrder(0, seqIndex, this->m_rulesLastSequenceIndex);
        }
    }
    this->m_rulesLastSequenceIndex = seqIndex;
}

//! Model the receipt of a packet that START mode does not accept
void FileUplinkTester::rulesInvalidInStartMode(Fw::FilePacket::Type type) {
    if (this->rulesWarn(&this->m_rulesInvalidModeCount, RULES_THROTTLE_INVALID_MODE)) {
        ASSERT_EVENTS_InvalidReceiveMode_SIZE(1);
        ASSERT_EVENTS_InvalidReceiveMode(0, static_cast<FwPacketDescriptorType>(type), RULES_MODE_START);
    }
}

//! Model the return to START mode
void FileUplinkTester::rulesGoToStartMode() {
    this->m_rulesDataMode = false;
    this->m_rulesLastSequenceIndex = 0;
    this->m_rulesLastWriteOk = false;
}

//! Check the totals that every rule leaves behind
void FileUplinkTester::rulesCheckTotals() {
    ASSERT_EVENTS_SIZE(this->m_rulesEvents);
    const U32 newWarnings = this->m_rulesWarnings - this->m_rulesWarningsBefore;
    ASSERT_TLM_Warnings_SIZE(newWarnings);
    if (newWarnings > 0) {
        ASSERT_TLM_Warnings(newWarnings - 1, this->m_rulesWarnings);
    }
}

//! Pick the sequence index of the next packet: usually the expected one
U32 FileUplinkTester::rulesPickSequenceIndex() const {
    const U32 choice = STest::Pick::lowerUpper(0, 9);
    if (choice == 0) {
        return STest::Pick::any();
    }
    if (choice == 1) {
        return this->m_rulesLastSequenceIndex;
    }
    return this->m_rulesLastSequenceIndex + 1;
}

// ----------------------------------------------------------------------
// Start
// ----------------------------------------------------------------------

bool FileUplinkTester::Uplink__Start__precondition() const {
    return true;
}

void FileUplinkTester::Uplink__Start__action() {
    // Some files are in a directory that does not exist, or outside the directory that may be written
    const char* const prefixes[] = {"", "", "", "missing/", "../"};
    const char* const prefix = prefixes[STest::Pick::lowerUpper(0, FW_NUM_ARRAY_ELEMENTS(prefixes) - 1)];
    const bool usable = (prefix[0] == '\0');
    char path[Fw::FilePacket::PathName::MAX_LENGTH + 1];
    (void)snprintf(path, sizeof(path), "%s/%sf%" PRIu32 ".bin", this->m_rulesDirectory.c_str(), prefix,
                   STest::Pick::lowerUpper(0, RULES_NUM_FILES - 1));
    const U32 fileSize = STest::Pick::lowerUpper(0, RULES_MAX_FILE_SIZE);
    const bool wasDataMode = this->m_rulesDataMode;

    // The file is removed first, so that the rules do not depend on whether
    // the component truncates a file that already exists
    if (usable) {
        (void)::unlink(path);
    }

    Fw::FilePacket::StartPacket packet;
    packet.initialize(fileSize, "source.bin", path);
    this->rulesSendPacket(packet);

    // A new file starts the throttled warnings again
    this->m_rulesInvalidModeCount = 0;
    this->m_rulesOutOfBoundsCount = 0;
    this->m_rulesOutOfOrderCount = 0;
    this->m_rulesDuplicateCount = 0;
    if (wasDataMode) {
        // The file in progress is abandoned
        if (this->rulesWarn(&this->m_rulesInvalidModeCount, RULES_THROTTLE_INVALID_MODE)) {
            ASSERT_EVENTS_InvalidReceiveMode_SIZE(1);
            ASSERT_EVENTS_InvalidReceiveMode(0, static_cast<FwPacketDescriptorType>(Fw::FilePacket::T_START),
                                             RULES_MODE_DATA);
        }
    }
    this->rulesGoToStartMode();
    this->m_rulesName = path;
    this->m_rulesFileSize = fileSize;
    this->m_rulesChecksum = CFDP::Checksum();
    this->m_rulesReceived.assign(fileSize, false);
    if (usable) {
        this->m_rulesDataMode = true;
        // The file now exists, and is empty
        this->m_rulesContents[this->m_rulesName].clear();
    } else {
        (void)this->rulesWarn();
        ASSERT_EVENTS_FileOpenError_SIZE(1);
        ASSERT_EVENTS_FileOpenError(0, path);
    }
    this->rulesCheckTotals();
}

// ----------------------------------------------------------------------
// Data
// ----------------------------------------------------------------------

bool FileUplinkTester::Uplink__Data__precondition() const {
    return true;
}

void FileUplinkTester::Uplink__Data__action() {
    const U32 seqIndex = this->rulesPickSequenceIndex();
    U8 data[RULES_MAX_DATA_SIZE];
    for (U32 index = 0; index < RULES_MAX_DATA_SIZE; index++) {
        data[index] = static_cast<U8>(STest::Pick::any());
    }
    // Pick where the data goes: usually inside the file
    const U32 fileSize = this->m_rulesFileSize;
    U32 dataSize = 0;
    U32 byteOffset = 0;
    const U32 choice = (fileSize == 0) ? 0 : STest::Pick::lowerUpper(0, 9);
    if (choice >= 2) {
        dataSize = STest::Pick::lowerUpper(1, FW_MIN(RULES_MAX_DATA_SIZE, fileSize));
        byteOffset = STest::Pick::lowerUpper(0, fileSize - dataSize);
    } else if (choice == 1) {
        // The end of the data is beyond what a U32 can hold
        dataSize = STest::Pick::lowerUpper(1, RULES_MAX_DATA_SIZE);
        byteOffset = std::numeric_limits<U32>::max() - STest::Pick::lowerUpper(0, dataSize - 1);
    } else {
        // The data runs past the end of the file
        byteOffset = STest::Pick::lowerUpper(
            (fileSize > RULES_MAX_DATA_SIZE / 2) ? (fileSize - RULES_MAX_DATA_SIZE / 2) : 0, fileSize);
        dataSize = fileSize - byteOffset + STest::Pick::lowerUpper(1, RULES_MAX_DATA_SIZE / 2);
    }
    const bool inBounds = (choice >= 2);

    Fw::FilePacket::DataPacket packet;
    packet.initialize(seqIndex, byteOffset, static_cast<U16>(dataSize), data);
    this->rulesSendPacket(packet);

    if (!this->m_rulesDataMode) {
        this->rulesInvalidInStartMode(Fw::FilePacket::T_DATA);
    } else if (this->m_rulesLastWriteOk && (seqIndex == this->m_rulesLastSequenceIndex)) {
        // A packet that was already written is skipped
        if (this->rulesWarn(&this->m_rulesDuplicateCount, RULES_THROTTLE_DUPLICATE)) {
            ASSERT_EVENTS_PacketDuplicate_SIZE(1);
            ASSERT_EVENTS_PacketDuplicate(0, seqIndex);
        }
    } else {
        this->rulesCheckSequenceIndex(seqIndex);
        if (inBounds) {
            std::vector<U8>& contents = this->m_rulesContents[this->m_rulesName];
            if (contents.size() < byteOffset + dataSize) {
                contents.resize(byteOffset + dataSize, 0);
            }
            (void)memcpy(&contents[byteOffset], data, dataSize);
            this->m_rulesChecksum.update(data, byteOffset, dataSize);
            for (U32 index = byteOffset; index < byteOffset + dataSize; index++) {
                this->m_rulesReceived[index] = true;
            }
            this->m_rulesLastWriteOk = true;
        } else if (this->rulesWarn(&this->m_rulesOutOfBoundsCount, RULES_THROTTLE_OUT_OF_BOUNDS)) {
            ASSERT_EVENTS_PacketOutOfBounds_SIZE(1);
            ASSERT_EVENTS_PacketOutOfBounds(0, seqIndex, this->m_rulesName.c_str());
        }
    }
    this->rulesCheckTotals();
}

// ----------------------------------------------------------------------
// End
// ----------------------------------------------------------------------

bool FileUplinkTester::Uplink__End__precondition() const {
    return true;
}

void FileUplinkTester::Uplink__End__action() {
    const U32 seqIndex = this->rulesPickSequenceIndex();
    // One time in four the checksum is wrong
    const bool match = (STest::Pick::lowerUpper(0, 3) != 0);
    const U32 computed = this->m_rulesChecksum.getValue();
    const U32 sent = match ? computed : (computed + STest::Pick::lowerUpper(1, 1000));

    Fw::FilePacket::EndPacket packet;
    packet.initialize(seqIndex, CFDP::Checksum(sent));
    this->rulesSendPacket(packet);

    if (!this->m_rulesDataMode) {
        this->rulesInvalidInStartMode(Fw::FilePacket::T_END);
        ASSERT_from_fileAnnounce_SIZE(0);
    } else {
        this->rulesCheckSequenceIndex(seqIndex);
        const U32 received =
            static_cast<U32>(std::count(this->m_rulesReceived.begin(), this->m_rulesReceived.end(), true));
        const bool complete = (received == this->m_rulesFileSize);
        if (!complete) {
            (void)this->rulesWarn();
            ASSERT_EVENTS_FileIncomplete_SIZE(1);
            ASSERT_EVENTS_FileIncomplete(0, this->m_rulesName.c_str(), received, this->m_rulesFileSize);
        }
        if (!match) {
            (void)this->rulesWarn();
            ASSERT_EVENTS_BadChecksum_SIZE(1);
            ASSERT_EVENTS_BadChecksum(0, this->m_rulesName.c_str(), computed, sent);
        }
        if (match && complete) {
            this->m_rulesFilesReceived++;
            this->m_rulesEvents++;
            ASSERT_EVENTS_FileReceived_SIZE(1);
            ASSERT_EVENTS_FileReceived(0, this->m_rulesName.c_str());
            ASSERT_TLM_FilesReceived_SIZE(1);
            ASSERT_TLM_FilesReceived(0, this->m_rulesFilesReceived);
            ASSERT_TLM_FilesReceivedFailed_SIZE(0);
            ASSERT_from_fileAnnounce_SIZE(1);
            // The file holds what was sent
            std::ifstream stream(this->m_rulesName, std::ios::binary);
            const std::vector<U8> actual((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
            ASSERT_EQ(this->m_rulesContents[this->m_rulesName], actual);
        } else {
            this->m_rulesFilesFailed++;
            ASSERT_TLM_FilesReceivedFailed_SIZE(1);
            ASSERT_TLM_FilesReceivedFailed(0, this->m_rulesFilesFailed);
            ASSERT_TLM_FilesReceived_SIZE(0);
            ASSERT_from_fileAnnounce_SIZE(0);
        }
    }
    this->rulesGoToStartMode();
    this->rulesCheckTotals();
}

// ----------------------------------------------------------------------
// Cancel
// ----------------------------------------------------------------------

bool FileUplinkTester::Uplink__Cancel__precondition() const {
    return true;
}

void FileUplinkTester::Uplink__Cancel__action() {
    Fw::FilePacket::CancelPacket packet;
    packet.initialize(this->rulesPickSequenceIndex());
    this->rulesSendPacket(packet);
    this->m_rulesEvents++;
    ASSERT_EVENTS_UplinkCanceled_SIZE(1);
    this->rulesGoToStartMode();
    this->rulesCheckTotals();
}

// ----------------------------------------------------------------------
// Frames that are not file packets
// ----------------------------------------------------------------------

bool FileUplinkTester::Uplink__ShortBuffer__precondition() const {
    return true;
}

void FileUplinkTester::Uplink__ShortBuffer__action() {
    // A buffer with a packet type and nothing after it is too short as well
    this->rulesSendFrame(STest::Pick::lowerUpper(0, RULES_DESCRIPTOR_SIZE));
    this->m_rulesEvents++;
    ASSERT_EVENTS_InvalidPacketReceived_SIZE(1);
    ASSERT_EVENTS_InvalidPacketReceived(0, static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_UNKNOWN));
    ASSERT_TLM_SIZE(0);
    this->rulesCheckTotals();
}

bool FileUplinkTester::Uplink__WrongType__precondition() const {
    return true;
}

void FileUplinkTester::Uplink__WrongType__action() {
    FwPacketDescriptorType descriptor = static_cast<FwPacketDescriptorType>(STest::Pick::any());
    if (descriptor == static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_FILE)) {
        descriptor = static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_COMMAND);
    }
    (void)this->rulesStartFrame(descriptor);
    this->rulesSendFrame(RULES_DESCRIPTOR_SIZE + STest::Pick::lowerUpper(1, 100));
    this->m_rulesEvents++;
    ASSERT_EVENTS_InvalidPacketReceived_SIZE(1);
    ASSERT_EVENTS_InvalidPacketReceived(0, descriptor);
    ASSERT_TLM_SIZE(0);
    this->rulesCheckTotals();
}

bool FileUplinkTester::Uplink__Undecodable__precondition() const {
    return true;
}

void FileUplinkTester::Uplink__Undecodable__action() {
    Fw::Buffer space = this->rulesStartFrame(static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_FILE));
    Fw::FilePacket::StartPacket packet;
    packet.initialize(STest::Pick::any(), "source.bin", "destination.bin");
    space.setSize(packet.bufferSize());
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, packet.toBuffer(space));
    U32 size = packet.bufferSize();
    if (STest::Pick::lowerUpper(0, 1) == 0) {
        // Cut the packet short, leaving at least one byte
        size = STest::Pick::lowerUpper(1, size - 1);
    } else {
        // Use a packet type that does not exist
        space.getData()[0] = static_cast<U8>(STest::Pick::lowerUpper(Fw::FilePacket::T_CANCEL + 1, 0xFF));
    }
    // The packet decoder itself says how the decoding fails
    space.setSize(size);
    Fw::FilePacket decoded;
    const Fw::SerializeStatus status = decoded.fromBuffer(space);
    ASSERT_NE(Fw::FW_SERIALIZE_OK, status);

    this->rulesSendFrame(RULES_DESCRIPTOR_SIZE + size);
    this->m_rulesEvents++;
    ASSERT_EVENTS_DecodeError_SIZE(1);
    ASSERT_EVENTS_DecodeError(0, static_cast<I32>(status));
    ASSERT_TLM_SIZE(0);
    this->rulesCheckTotals();
}

// ----------------------------------------------------------------------
// Ping
// ----------------------------------------------------------------------

bool FileUplinkTester::Uplink__Ping__precondition() const {
    return true;
}

void FileUplinkTester::Uplink__Ping__action() {
    this->clearHistory();
    const U32 key = STest::Pick::any();
    this->invoke_to_pingIn(0, key);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->component.doDispatch());
    ASSERT_from_pingOut_SIZE(1);
    ASSERT_from_pingOut(0, key);
    ASSERT_EVENTS_SIZE(0);
    ASSERT_TLM_SIZE(0);
}

}  // namespace Svc
