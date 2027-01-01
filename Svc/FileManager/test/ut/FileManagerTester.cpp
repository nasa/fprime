// ======================================================================
// \title  FileManagerTester.cpp
// \author bocchino
// \brief  cpp file for FileManager test harness implementation class
//
// \copyright
// Copyright 2009-2015, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================

#include <climits>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <string>

#include <unistd.h>

#include "FileManagerTester.hpp"
#include "Os/File.hpp"
#include "Os/FilePathUtils.hpp"
#include "Os/FileSystem.hpp"

#define INSTANCE 0
#define CMD_SEQ 0
#define MAX_HISTORY_SIZE 100
#define QUEUE_DEPTH 10
#define LOG_FILE "log.txt"

namespace Svc {

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

FileManagerTester ::FileManagerTester() : FileManagerGTestBase("Tester", MAX_HISTORY_SIZE), component("FileManager") {
    this->connectPorts();
    this->initComponents();
    // The sandbox is fail-closed until configured; open it fully, as the subtopologies do by
    // default, so the nominal tests exercise unrestricted behavior. Sandbox tests re-configure.
    this->component.configure("/");
}

FileManagerTester ::~FileManagerTester() {
    if (this->m_rulesActive) {
        this->rulesTearDown();
    }
    this->component.deinit();
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void FileManagerTester ::createDirectorySucceed() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    // Remove test_dir, if it exists
    this->system("rm -rf test_dir");
    // Create test_dir
    this->createDirectory("test_dir");

#else
    FAIL();  // Commands not implemented for this OS
#endif

    // Assert success
    this->assertSuccess(FileManager::OPCODE_CREATEDIRECTORY);

#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    // Check that test_dir exists
    this->system("test -d test_dir");

    // Clean up
    this->system("rmdir test_dir");
#else
    FAIL();  // Commands not implemented for this OS
#endif
}

void FileManagerTester ::createDirectoryFail() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    // Create test_dir
    this->system("rm -rf test_dir");
    this->system("mkdir test_dir");
#else
    FAIL();  // Commands not implemented for this OS
#endif

    // Attempt to create test_dir (should fail)
    this->createDirectory("test_dir");

    // Assert failure
    this->assertFailure(FileManager::OPCODE_CREATEDIRECTORY);
    ASSERT_EVENTS_SIZE(2);  // Starting event + Error
    ASSERT_EVENTS_DirectoryCreateError(0, "test_dir", Os::FileSystem::ALREADY_EXISTS);
}

void FileManagerTester ::moveFileSucceed() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    // Remove file1 and file2, if they exist
    this->system("rm -rf file1 file2");

    // Create file1
    this->system("touch file1");
#else
    FAIL();  // Commands not implemented for this OS
#endif

    // Move file1 to file2
    this->moveFile("file1", "file2");

    // Assert success
    this->assertSuccess(FileManager::OPCODE_MOVEFILE);

#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    // Check that file name changed
    this->system("! test -e file1");
    this->system("test -f file2");

    // Clean up
    this->system("rm file2");
#else
    FAIL();  // Commands not implemented for this OS
#endif
}

void FileManagerTester ::moveFileFail() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    // Remove file1, if it exists
    this->system("rm -rf file1");
#else
    FAIL();  // Commands not implemented for this OS
#endif

    // Attempt to move file1 to file2 (should fail)
    this->moveFile("file1", "file2");

    // Assert failure
    this->assertFailure(FileManager::OPCODE_MOVEFILE);
    ASSERT_EVENTS_FileMoveError_SIZE(1);
    ASSERT_EVENTS_FileMoveError(0, "file1", "file2", Os::FileSystem::DOESNT_EXIST);
}

void FileManagerTester ::removeDirectorySucceed() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    // Remove test_dir, if it exists
    this->system("rm -rf test_dir");

    // Create test_dir
    this->system("mkdir test_dir");
#else
    FAIL();  // Commands not implemented for this OS
#endif

    // Remove test_dir
    this->removeDirectory("test_dir");

    // Assert success
    this->assertSuccess(FileManager::OPCODE_REMOVEDIRECTORY);

#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    // Check that test_dir is not there
    this->system("! test -e test_dir");
#else
    FAIL();  // Commands not implemented for this OS
#endif
}

void FileManagerTester ::removeDirectoryFail() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    // Remove test_dir, if it exists
    this->system("rm -rf test_dir");
#else
    FAIL();  // Commands not implemented for this OS
#endif

    // Attempt to remove test_dir (should fail)
    this->removeDirectory("test_dir");

    // Assert failure
    this->assertFailure(FileManager::OPCODE_REMOVEDIRECTORY);
    ASSERT_EVENTS_SIZE(2);  // Starting event + Error
    ASSERT_EVENTS_DirectoryRemoveError(0, "test_dir", Os::FileSystem::DOESNT_EXIST);
}

void FileManagerTester ::removeFileSucceed() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    // Remove test_file, if it exists
    this->system("rm -rf test_file");

    // Create test_file
    this->system("touch test_file");
#else
    FAIL();  // Commands not implemented for this OS
#endif

    // Remove test_file
    this->removeFile("test_file", false);

    // Assert success
    this->assertSuccess(FileManager::OPCODE_REMOVEFILE);

#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    // Check that test_file is not there
    this->system("! test -e test_file");
#else
    FAIL();  // Commands not implemented for this OS
#endif
}

void FileManagerTester ::removeFileFail() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    // Remove test_file, if it exists
    this->system("rm -rf test_file");
#else
    FAIL();  // Commands not implemented for this OS
#endif

    // Attempt to remove test_file (should fail)
    this->removeFile("test_file", false);

    // Assert failure
    this->assertFailure(FileManager::OPCODE_REMOVEFILE);
    ASSERT_EVENTS_SIZE(2);  // Starting event + Error
    ASSERT_EVENTS_FileRemoveError(0, "test_file", Os::FileSystem::DOESNT_EXIST);
}

void FileManagerTester ::appendFileSucceed_newFile() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    // Remove testing files, if they exist
    this->system("rm -rf file1 file2");

    //================================================================
    // Case 1: 1 normal files appended, new file created
    this->writeFile("file1", "file1 text\n");
#else
    FAIL();  // Commands not implemented for this OS
#endif

    this->appendFile("file1", "file2");
    this->assertSuccess(FileManager::OPCODE_APPENDFILE);

#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    // check new file exists and has correct text inside
    this->system("test -e file2");
    assertFileContent("file2", "file1 text\n", 12);

    // Clean up
    this->system("rm -rf file1 file2");
#else
    FAIL();  // Commands not implemented for this OS
#endif
}

void FileManagerTester ::appendFileSucceed_existingFile() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    // Remove testing files, if they exist
    this->system("rm -rf file1 file2");

    //================================================================
    // Case 2: 2 normal files appended, stored in existing file
    // create existing files
    this->writeFile("file1", "file1 text\n");
    this->writeFile("file2", "file2 text\n");
#else
    FAIL();  // Commands not implemented for this OS
#endif

    this->appendFile("file1", "file2");
    this->assertSuccess(FileManager::OPCODE_APPENDFILE);

#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    // check file still exists and has new text inside
    this->system("test -e file2");
    assertFileContent("file2", "file2 text\nfile1 text\n", 23);

    // Clean up
    this->system("rm -rf file1 file2");
#else
    FAIL();  // Commands not implemented for this OS
#endif
}

void FileManagerTester ::appendFileFail() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    // Remove testing files, if they exist
    this->system("rm -rf file1 file2");
#else
    FAIL();  // Commands not implemented for this OS
#endif

    // Attempt to append from a non-existing source
    this->appendFile("file1", "file2");

    // Assert failure
    this->assertFailure(FileManager::OPCODE_APPENDFILE);
    ASSERT_EVENTS_SIZE(2);  // Starting event + Error
    ASSERT_EVENTS_AppendFileFailed(0, "file1", "file2", Os::FileSystem::DOESNT_EXIST);
}

void FileManagerTester ::fileSizeSucceed() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    // Remove testing files, if they exist
    this->system("rm -rf file1");

    this->writeFile("file1", "file1 text\n");
#else
    FAIL();  // Commands not implemented for this OS
#endif
    Fw::CmdStringArg cmdStringFile("file1");
    this->sendCmd_FileSize(INSTANCE, CMD_SEQ, cmdStringFile);
    this->component.doDispatch();

    this->assertSuccess(FileManager::OPCODE_FILESIZE, 2);
    ASSERT_EVENTS_FileSizeSucceeded(0, "file1", 11);
}

void FileManagerTester ::fileSizeFail() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    // Remove testing files, if they exist
    this->system("rm -rf file1");
#else
    FAIL();  // Commands not implemented for this OS
#endif

    Fw::CmdStringArg cmdStringFile("file1");
    this->sendCmd_FileSize(INSTANCE, CMD_SEQ, cmdStringFile);
    this->component.doDispatch();

    this->assertFailure(FileManager::OPCODE_FILESIZE);
}

void FileManagerTester ::calculateCrcSucceed() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    const char* const fileName = "crc_test_file";

    // Remove and recreate the test file with deterministic content
    this->system("rm -f crc_test_file");
    this->writeFile(fileName, "123456789");  // Payload with a well-known CRC32

    // Compute expected CRC using the same file utility as the component
    Os::File crcFile;
    U32 expectedCrc = 0;
    ASSERT_EQ(Os::File::OP_OK, crcFile.open(fileName, Os::File::OPEN_READ));
    ASSERT_EQ(Os::File::OP_OK, crcFile.calculateCrc(expectedCrc));
    crcFile.close();

    Fw::CmdStringArg cmdStringFile(fileName);
    this->sendCmd_CalculateCrc(INSTANCE, CMD_SEQ, cmdStringFile);
    this->component.doDispatch();

    // Validate command response and emitted events
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_CALCULATECRC, CMD_SEQ, Fw::CmdResponse::OK);

    ASSERT_EVENTS_SIZE(2);
    ASSERT_EVENTS_CalculateCrcStarted(0, fileName);
    ASSERT_EVENTS_CalculateCrcSucceeded(0, fileName, expectedCrc);

    this->system("rm -f crc_test_file");
#else
    FAIL();  // Commands not implemented for this OS
#endif
}

void FileManagerTester ::resetDpState() {
    this->m_dpSendCount = 0;
    this->m_dpBytesSent = 0;
    this->m_dpGetShouldFail = false;
    this->m_dpGetUndersizedBuffer = false;
    this->m_dpLastPriority = 0;
    this->m_dpLastDataByte = 0;
    // Construct the buffer over the backing store: setData adjusts an existing
    // allocation rather than establishing one, so it cannot initialize a
    // default-constructed buffer
    this->m_dpContainerBuffer = Fw::Buffer(this->m_dpContainerData, sizeof this->m_dpContainerData);
}

FwSizeType FileManagerTester ::chunkPayloadSize(const Fw::StringBase& fileName, FwSizeType chunkBytes) {
    // The header record size depends on the file name only
    const FileManager_FileChunkHeader header(fileName, 0, 0);
    return sizeof(FwDpIdType) + header.serializedSize() + FileManager::SIZE_OF_FileChunkDataRecord_RECORD(chunkBytes);
}

Fw::Success::T FileManagerTester ::productGet_handler(FwDpIdType id, FwSizeType size, Fw::Buffer& buffer) {
    if (this->m_rulesActive) {
        // The rules ask for data products larger than a com buffer
        if (size > sizeof(this->m_rulesProductData)) {
            return Fw::Success::FAILURE;
        }
        buffer = Fw::Buffer(this->m_rulesProductData, static_cast<Fw::Buffer::SizeType>(size));
        return Fw::Success::SUCCESS;
    }
    if (this->m_dpGetShouldFail || (size > sizeof this->m_dpContainerData)) {
        return Fw::Success::FAILURE;
    }
    // An undersized buffer lets the serialization failure path be exercised
    const FwSizeType bufferSize =
        this->m_dpGetUndersizedBuffer ? Fw::DpContainer::MIN_PACKET_SIZE : sizeof this->m_dpContainerData;
    this->m_dpContainerBuffer = Fw::Buffer(this->m_dpContainerData, bufferSize);
    buffer = this->m_dpContainerBuffer;
    return Fw::Success::SUCCESS;
}

void FileManagerTester ::productSend_handler(FwDpIdType id, const Fw::Buffer& buffer) {
    this->m_dpSendCount++;
    this->m_rulesProductsSent++;
    this->m_dpBytesSent += buffer.getSize();

    // Recover the priority and payload size from the serialized container.
    // Each container holds one chunk: a FileChunkHeaderRecord followed by a
    // FileChunkDataRecord, so a non-zero data size confirms the chunk actually
    // carried header-plus-data content rather than an empty container.
    Fw::DpContainer container(id, buffer);
    if (container.deserializeHeader() == Fw::FW_SERIALIZE_OK) {
        this->m_dpLastPriority = container.getPriority();
        const FwSizeType dataSize = container.getDataSize();
        this->m_dpPayloadBytes += dataSize;
        if ((this->m_dpMinPayloadBytes == 0) || (dataSize < this->m_dpMinPayloadBytes)) {
            this->m_dpMinPayloadBytes = dataSize;
        }
        // The data record is last, so the last data byte of the container is the last file byte of the chunk
        const FwSizeType dataEnd = Fw::DpContainer::DATA_OFFSET + dataSize;
        if ((dataSize > 0) && (dataEnd <= buffer.getSize())) {
            this->m_dpLastDataByte = buffer.getData()[dataEnd - 1];
        }
    }
}

void FileManagerTester ::generateDpSucceed() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    const char* const fileName = "dp_test_file";
    this->system("rm -f dp_test_file");
    // 100 bytes of deterministic content
    this->system("printf '0123456789%.0s' $(seq 1 10) > dp_test_file");
#else
    SKIP();  // Commands not implemented for this OS
#endif

    this->resetDpState();

    Fw::CmdStringArg cmdStringFile(fileName);
    // 32 byte chunks over a 100 byte file yields 4 chunks (32 + 32 + 32 + 4)
    this->sendCmd_GenerateDp(INSTANCE, CMD_SEQ, cmdStringFile, 32, 0, 0, 0, FileManager_GenerateDpMode::PACED);
    this->component.doDispatch();

    // Only the start event so far; the response is deferred
    ASSERT_EVENTS_GenerateDpStarted_SIZE(1);
    ASSERT_EVENTS_GenerateDpStarted(0, fileName, 100);
    ASSERT_CMD_RESPONSE_SIZE(0);

    // Drive the rate group until the file is fully packaged
    this->runRateGroupCycles(10);

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_GENERATEDP, CMD_SEQ, Fw::CmdResponse::OK);
    ASSERT_EVENTS_GenerateDpComplete_SIZE(1);
    ASSERT_EVENTS_GenerateDpComplete(0, fileName, 4);
    ASSERT_EQ(4u, this->m_dpSendCount);

    // The smallest container is the final 4-byte chunk, and the total payload
    // is exactly three chunks of 32 bytes and one of 4 bytes
    ASSERT_EQ(chunkPayloadSize(cmdStringFile, 4), this->m_dpMinPayloadBytes);
    ASSERT_EQ(3 * chunkPayloadSize(cmdStringFile, 32) + chunkPayloadSize(cmdStringFile, 4), this->m_dpPayloadBytes);

#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    this->system("rm -f dp_test_file");
#endif
}

void FileManagerTester ::generateDpFileNotFound() {
    this->resetDpState();

    const char* const missingName = "no_such_dp_file";

    // Recover the exact open status the component will observe for the missing
    // file, so the assertion checks the real value rather than a hardcoded one
    Os::File probeFile;
    const Os::File::Status openStatus = probeFile.open(missingName, Os::File::OPEN_READ);
    ASSERT_NE(Os::File::OP_OK, openStatus);
    probeFile.close();

    Fw::CmdStringArg cmdStringFile(missingName);
    this->sendCmd_GenerateDp(INSTANCE, CMD_SEQ, cmdStringFile, 32, 0, 0, 0, FileManager_GenerateDpMode::PACED);
    this->component.doDispatch();

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_GENERATEDP, CMD_SEQ, Fw::CmdResponse::OK);
    ASSERT_EVENTS_GenerateDpFailed_SIZE(1);
    ASSERT_EVENTS_GenerateDpFailed(0, missingName, FileManager_GenerateDpStage::OPEN, static_cast<U32>(openStatus));
    ASSERT_EQ(0u, this->m_dpSendCount);
}

void FileManagerTester ::generateDpEmptyFile() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    const char* const fileName = "dp_empty_file";
    this->system("rm -f dp_empty_file");
    this->system("touch dp_empty_file");
#else
    SKIP();  // Commands not implemented for this OS
#endif

    this->resetDpState();

    Fw::CmdStringArg cmdStringFile(fileName);
    this->sendCmd_GenerateDp(INSTANCE, CMD_SEQ, cmdStringFile, 32, 0, 0, 0, FileManager_GenerateDpMode::PACED);
    this->component.doDispatch();

    // An empty file completes immediately with no chunks
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_GENERATEDP, CMD_SEQ, Fw::CmdResponse::OK);
    ASSERT_EVENTS_GenerateDpStarted_SIZE(1);
    ASSERT_EQ(0u, this->m_dpSendCount);

#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    this->system("rm -f dp_empty_file");
#endif
}

void FileManagerTester ::generateDpChunkSizeClamped() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    const char* const fileName = "dp_clamp_file";
    this->system("rm -f dp_clamp_file");
    this->system("printf '0123456789%.0s' $(seq 1 5) > dp_clamp_file");
#else
    SKIP();  // Commands not implemented for this OS
#endif

    this->resetDpState();

    Fw::CmdStringArg cmdStringFile(fileName);
    // A chunk size beyond the configured maximum is clamped, so the 50 byte
    // file still fits in a single chunk
    this->sendCmd_GenerateDp(INSTANCE, CMD_SEQ, cmdStringFile, FileManagerConfig::GENERATE_DP_MAX_CHUNK_SIZE * 4, 0, 0,
                             0, FileManager_GenerateDpMode::PACED);
    this->component.doDispatch();
    this->runRateGroupCycles(5);

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_GENERATEDP, CMD_SEQ, Fw::CmdResponse::OK);
    ASSERT_EVENTS_GenerateDpComplete(0, fileName, 1);
    ASSERT_EQ(1u, this->m_dpSendCount);

#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    this->system("rm -f dp_clamp_file");
#endif
}

void FileManagerTester ::generateDpPartialRange() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    const char* const fileName = "dp_range_file";
    this->system("rm -f dp_range_file");
    this->system("printf '0123456789%.0s' $(seq 1 10) > dp_range_file");
#else
    SKIP();  // Commands not implemented for this OS
#endif

    this->resetDpState();

    Fw::CmdStringArg cmdStringFile(fileName);
    // Bytes [20, 60) of a 100 byte file with 16 byte chunks yields 3 chunks
    // (16 + 16 + 8), which lets an operator retransmit part of a file
    this->sendCmd_GenerateDp(INSTANCE, CMD_SEQ, cmdStringFile, 16, 20, 60, 0, FileManager_GenerateDpMode::PACED);
    this->component.doDispatch();
    this->runRateGroupCycles(10);

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_GENERATEDP, CMD_SEQ, Fw::CmdResponse::OK);
    ASSERT_EVENTS_GenerateDpComplete(0, fileName, 3);
    ASSERT_EQ(3u, this->m_dpSendCount);

#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    this->system("rm -f dp_range_file");
#endif
}

void FileManagerTester ::generateDpInvalidRange() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    const char* const fileName = "dp_bad_range_file";
    this->system("rm -f dp_bad_range_file");
    this->system("printf '0123456789%.0s' $(seq 1 10) > dp_bad_range_file");
#else
    SKIP();  // Commands not implemented for this OS
#endif

    this->resetDpState();

    Fw::CmdStringArg cmdStringFile(fileName);
    // A begin offset at or past the end offset has nothing to package
    this->sendCmd_GenerateDp(INSTANCE, CMD_SEQ, cmdStringFile, 16, 60, 20, 0, FileManager_GenerateDpMode::PACED);
    this->component.doDispatch();

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_GENERATEDP, CMD_SEQ, Fw::CmdResponse::OK);
    ASSERT_EVENTS_GenerateDpInvalidRange_SIZE(1);
    ASSERT_EVENTS_GenerateDpInvalidRange(0, fileName, 60, 20, 100);
    ASSERT_EQ(0u, this->m_dpSendCount);

#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    this->system("rm -f dp_bad_range_file");
#endif
}

void FileManagerTester ::generateDpChunkSizeLimits() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    const char* const fileName = "dp_chunk_limit_file";
    this->system("rm -f dp_chunk_limit_file");
#else
    SKIP();  // Commands not implemented for this OS
#endif
    // One byte more than the largest chunk: two chunks at the limit, and two
    // chunks one past the limit only if the chunk size was clamped
    static const U32 MAX_CHUNK = FileManagerConfig::GENERATE_DP_MAX_CHUNK_SIZE;
    static U8 content[FileManagerConfig::GENERATE_DP_MAX_CHUNK_SIZE + 1];
    (void)::memset(content, 'x', sizeof content);
    Os::File file;
    ASSERT_EQ(Os::File::OP_OK, file.open(fileName, Os::File::OPEN_CREATE));
    FwSizeType size = sizeof content;
    ASSERT_EQ(Os::File::OP_OK, file.write(content, size));
    ASSERT_EQ(size, sizeof content);
    file.close();

    const U32 chunkSizes[] = {MAX_CHUNK, MAX_CHUNK + 1};
    Fw::CmdStringArg cmdStringFile(fileName);
    for (U32 i = 0; i < FW_NUM_ARRAY_ELEMENTS(chunkSizes); i++) {
        this->clearHistory();
        this->resetDpState();
        this->m_dpPayloadBytes = 0;
        this->sendCmd_GenerateDp(INSTANCE, CMD_SEQ, cmdStringFile, chunkSizes[i], 0, 0, 0,
                                 FileManager_GenerateDpMode::IMMEDIATE);
        this->component.doDispatch();

        ASSERT_EQ(MAX_CHUNK, this->component.m_dpChunkSize);
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_GENERATEDP, CMD_SEQ, Fw::CmdResponse::OK);
        ASSERT_EVENTS_GenerateDpComplete_SIZE(1);
        ASSERT_EVENTS_GenerateDpComplete(0, fileName, 2);
        ASSERT_EQ(2u, this->m_dpSendCount);
        ASSERT_EQ(chunkPayloadSize(cmdStringFile, MAX_CHUNK) + chunkPayloadSize(cmdStringFile, 1),
                  this->m_dpPayloadBytes);
    }

#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    this->system("rm -f dp_chunk_limit_file");
#endif
}

void FileManagerTester ::generateDpBeginAtEnd() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    const char* const fileName = "dp_begin_end_file";
    this->system("rm -f dp_begin_end_file");
    this->system("printf '0123456789%.0s' $(seq 1 10) > dp_begin_end_file");
#else
    SKIP();  // Commands not implemented for this OS
#endif

    this->resetDpState();
    this->m_dpPayloadBytes = 0;
    Fw::CmdStringArg cmdStringFile(fileName);
    const FwSizeType oneByteChunkSize = chunkPayloadSize(cmdStringFile, 1);

    // One byte below the end offset is the smallest range: one chunk of one byte
    this->sendCmd_GenerateDp(INSTANCE, CMD_SEQ, cmdStringFile, 16, 56, 57, 0, FileManager_GenerateDpMode::IMMEDIATE);
    this->component.doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_GENERATEDP, CMD_SEQ, Fw::CmdResponse::OK);
    ASSERT_EVENTS_GenerateDpInvalidRange_SIZE(0);
    ASSERT_EVENTS_GenerateDpStarted_SIZE(1);
    ASSERT_EVENTS_GenerateDpStarted(0, fileName, 1);
    ASSERT_EVENTS_GenerateDpComplete(0, fileName, 1);
    ASSERT_EQ(1u, this->m_dpSendCount);
    ASSERT_EQ(oneByteChunkSize, this->m_dpPayloadBytes);
    // The file repeats "0123456789", so the byte at offset 56 is '6' and its neighbors are not
    ASSERT_EQ('6', this->m_dpLastDataByte);

    // A begin offset equal to the end offset has nothing to package
    this->clearHistory();
    this->resetDpState();
    this->sendCmd_GenerateDp(INSTANCE, CMD_SEQ, cmdStringFile, 16, 60, 60, 0, FileManager_GenerateDpMode::IMMEDIATE);
    this->component.doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_GENERATEDP, CMD_SEQ, Fw::CmdResponse::OK);
    ASSERT_EVENTS_GenerateDpInvalidRange_SIZE(1);
    ASSERT_EVENTS_GenerateDpInvalidRange(0, fileName, 60, 60, 100);
    ASSERT_EQ(0u, this->m_dpSendCount);

    // The last byte of the file is accepted; the file size as begin offset is not
    this->clearHistory();
    this->resetDpState();
    this->m_dpPayloadBytes = 0;
    this->sendCmd_GenerateDp(INSTANCE, CMD_SEQ, cmdStringFile, 16, 99, 0, 0, FileManager_GenerateDpMode::IMMEDIATE);
    this->component.doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_GENERATEDP, CMD_SEQ, Fw::CmdResponse::OK);
    ASSERT_EVENTS_GenerateDpInvalidRange_SIZE(0);
    ASSERT_EVENTS_GenerateDpComplete(0, fileName, 1);
    ASSERT_EQ(1u, this->m_dpSendCount);
    ASSERT_EQ(oneByteChunkSize, this->m_dpPayloadBytes);
    // The last byte of the file is '9'
    ASSERT_EQ('9', this->m_dpLastDataByte);

    this->clearHistory();
    this->resetDpState();
    this->sendCmd_GenerateDp(INSTANCE, CMD_SEQ, cmdStringFile, 16, 100, 0, 0, FileManager_GenerateDpMode::IMMEDIATE);
    this->component.doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_GENERATEDP, CMD_SEQ, Fw::CmdResponse::OK);
    ASSERT_EVENTS_GenerateDpInvalidRange_SIZE(1);
    ASSERT_EVENTS_GenerateDpInvalidRange(0, fileName, 100, 0, 100);
    ASSERT_EQ(0u, this->m_dpSendCount);

#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    this->system("rm -f dp_begin_end_file");
#endif
}

void FileManagerTester ::generateDpChunksPerTick() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    const char* const fileName = "dp_tick_file";
    this->system("rm -f dp_tick_file");
    this->system("printf '0123456789%.0s' $(seq 1 10) > dp_tick_file");
#else
    SKIP();  // Commands not implemented for this OS
#endif

    this->resetDpState();
    // One byte per chunk, with enough chunks for three full ticks
    static const U32 TICKS = 3;
    static const U32 PER_TICK = FileManagerConfig::CHUNKS_PER_RATE_TICK;
    const U32 chunks = TICKS * PER_TICK;
    ASSERT_LE(chunks, 100u);

    Fw::CmdStringArg cmdStringFile(fileName);
    this->sendCmd_GenerateDp(INSTANCE, CMD_SEQ, cmdStringFile, 1, 0, chunks, 0, FileManager_GenerateDpMode::PACED);
    this->component.doDispatch();
    ASSERT_EQ(0u, this->m_dpSendCount);

    for (U32 tick = 1; tick <= TICKS; tick++) {
        ASSERT_CMD_RESPONSE_SIZE(0);
        this->invoke_to_schedIn(0, 0);
        this->component.doDispatch();
        // Exactly the per-tick limit, never one more
        ASSERT_EQ(tick * PER_TICK, this->m_dpSendCount);
    }
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_GENERATEDP, CMD_SEQ, Fw::CmdResponse::OK);
    ASSERT_EVENTS_GenerateDpComplete(0, fileName, chunks);

#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    this->system("rm -f dp_tick_file");
#endif
}

void FileManagerTester ::listDirectoryFilesPerTick() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    this->system("rm -rf test_dir");
    this->system("mkdir test_dir");
#else
    SKIP();  // Commands not implemented for this OS
#endif
    // Enough regular files for three full ticks
    static const U32 TICKS = 3;
    static const U32 PER_TICK = FileManagerConfig::FILES_PER_RATE_TICK;
    const U32 files = TICKS * PER_TICK;
    for (U32 i = 0; i < files; i++) {
        Fw::String name;
        ASSERT_EQ(Fw::FormatStatus::SUCCESS, name.format("test_dir/file%" PRIu32, i));
        this->writeFile(name.toChar(), "x");
    }

    this->listDirectory("test_dir");
    ASSERT_EVENTS_DirectoryListing_SIZE(0);

    for (U32 tick = 1; tick <= TICKS; tick++) {
        this->invoke_to_schedIn(0, 0);
        this->component.doDispatch();
        // Exactly the per-tick limit, never one more
        ASSERT_EVENTS_DirectoryListing_SIZE(tick * PER_TICK);
        ASSERT_CMD_RESPONSE_SIZE(0);
    }
    // The end of the directory is found on the next tick
    this->invoke_to_schedIn(0, 0);
    this->component.doDispatch();
    ASSERT_EVENTS_DirectoryListing_SIZE(files);
    ASSERT_EVENTS_ListDirectorySucceeded_SIZE(1);
    ASSERT_EVENTS_ListDirectorySucceeded(0, "test_dir", files);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_LISTDIRECTORY, CMD_SEQ, Fw::CmdResponse::OK);

#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    this->system("rm -rf test_dir");
#endif
}

void FileManagerTester ::generateDpBufferFailure() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    const char* const fileName = "dp_buffer_fail_file";
    this->system("rm -f dp_buffer_fail_file");
    this->system("printf '0123456789%.0s' $(seq 1 5) > dp_buffer_fail_file");
#else
    SKIP();  // Commands not implemented for this OS
#endif

    this->resetDpState();
    this->m_dpGetShouldFail = true;

    Fw::CmdStringArg cmdStringFile(fileName);
    this->sendCmd_GenerateDp(INSTANCE, CMD_SEQ, cmdStringFile, 16, 0, 0, 0, FileManager_GenerateDpMode::PACED);
    this->component.doDispatch();
    this->runRateGroupCycles(5);

    // A container allocation failure is reported but does not fail the command
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_GENERATEDP, CMD_SEQ, Fw::CmdResponse::OK);
    ASSERT_EVENTS_GenerateDpBufferFailed_SIZE(1);
    ASSERT_EVENTS_GenerateDpBufferFailed(0, fileName);
    ASSERT_EQ(0u, this->m_dpSendCount);

#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    this->system("rm -f dp_buffer_fail_file");
#endif
}

void FileManagerTester ::generateDpWhileBusy() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    const char* const fileName = "dp_busy_file";
    this->system("rm -f dp_busy_file");
    this->system("printf '0123456789%.0s' $(seq 1 10) > dp_busy_file");
#else
    SKIP();  // Commands not implemented for this OS
#endif

    this->resetDpState();

    Fw::CmdStringArg cmdStringFile(fileName);
    // Start a generation and leave it in progress by not running the rate group
    this->sendCmd_GenerateDp(INSTANCE, CMD_SEQ, cmdStringFile, 16, 0, 0, 0, FileManager_GenerateDpMode::PACED);
    this->component.doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(0);

    // A second request while one is in progress is reported and rejected
    this->sendCmd_GenerateDp(INSTANCE, CMD_SEQ, cmdStringFile, 16, 0, 0, 0, FileManager_GenerateDpMode::PACED);
    this->component.doDispatch();

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_GENERATEDP, CMD_SEQ, Fw::CmdResponse::OK);
    ASSERT_EVENTS_GenerateDpFailed_SIZE(1);
    ASSERT_EVENTS_GenerateDpFailed(0, fileName, FileManager_GenerateDpStage::BUSY, 0);

    // Let the first generation finish so the component returns to idle, and
    // confirm the busy rejection did not corrupt the in-progress generation
    this->runRateGroupCycles(10);

    ASSERT_CMD_RESPONSE_SIZE(2);
    ASSERT_CMD_RESPONSE(1, FileManager::OPCODE_GENERATEDP, CMD_SEQ, Fw::CmdResponse::OK);
    ASSERT_EVENTS_GenerateDpComplete_SIZE(1);
    ASSERT_EVENTS_GenerateDpComplete(0, fileName, 7);

#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    this->system("rm -f dp_busy_file");
#endif
}

void FileManagerTester ::generateDpSerializationFailure() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    const char* const fileName = "dp_serialize_fail_file";
    this->system("rm -f dp_serialize_fail_file");
    this->system("printf '0123456789%.0s' $(seq 1 5) > dp_serialize_fail_file");
#else
    SKIP();  // Commands not implemented for this OS
#endif

    this->resetDpState();
    this->m_dpGetUndersizedBuffer = true;

    Fw::CmdStringArg cmdStringFile(fileName);
    this->sendCmd_GenerateDp(INSTANCE, CMD_SEQ, cmdStringFile, 16, 0, 0, 0, FileManager_GenerateDpMode::PACED);
    this->component.doDispatch();
    this->runRateGroupCycles(5);

    // A serialization failure is reported but does not fail the command
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_GENERATEDP, CMD_SEQ, Fw::CmdResponse::OK);
    ASSERT_EVENTS_GenerateDpFailed_SIZE(1);
    // The undersized buffer leaves no room to serialize the chunk, so the
    // failure status is the serialize error the handler forwards
    ASSERT_EVENTS_GenerateDpFailed(0, fileName, FileManager_GenerateDpStage::SERIALIZE,
                                   static_cast<U32>(Fw::FW_SERIALIZE_NO_ROOM_LEFT));

#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    this->system("rm -f dp_serialize_fail_file");
#endif
}

void FileManagerTester ::generateDpImmediateMode() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    const char* const fileName = "dp_immediate_file";
    this->system("rm -f dp_immediate_file");
    this->system("printf '0123456789%.0s' $(seq 1 10) > dp_immediate_file");
#else
    SKIP();  // Commands not implemented for this OS
#endif

    this->resetDpState();

    Fw::CmdStringArg cmdStringFile(fileName);
    // In immediate mode the whole file is emitted without the rate group
    this->sendCmd_GenerateDp(INSTANCE, CMD_SEQ, cmdStringFile, 32, 0, 0, 0, FileManager_GenerateDpMode::IMMEDIATE);
    this->component.doDispatch();

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_GENERATEDP, CMD_SEQ, Fw::CmdResponse::OK);
    ASSERT_EVENTS_GenerateDpComplete(0, fileName, 4);
    ASSERT_EQ(4u, this->m_dpSendCount);

#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    this->system("rm -f dp_immediate_file");
#endif
}

void FileManagerTester ::generateDpCustomPriority() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    const char* const fileName = "dp_priority_file";
    this->system("rm -f dp_priority_file");
    this->system("printf '0123456789%.0s' $(seq 1 5) > dp_priority_file");
#else
    SKIP();  // Commands not implemented for this OS
#endif

    this->resetDpState();

    Fw::CmdStringArg cmdStringFile(fileName);
    // A non-zero priority overrides the configured default
    this->sendCmd_GenerateDp(INSTANCE, CMD_SEQ, cmdStringFile, 64, 0, 0, 42, FileManager_GenerateDpMode::IMMEDIATE);
    this->component.doDispatch();

    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_GENERATEDP, CMD_SEQ, Fw::CmdResponse::OK);
    ASSERT_EQ(1u, this->m_dpSendCount);
    ASSERT_EQ(42u, this->m_dpLastPriority);

#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    this->system("rm -f dp_priority_file");
#endif
}

void FileManagerTester ::listDirectorySucceed() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    // Remove test_dir and create it with some files
    this->system("rm -rf test_dir");
    this->system("mkdir test_dir");
    this->system("touch test_dir/file1.txt");
    this->system("touch test_dir/file2.txt");
    this->system("touch test_dir/file3.dat");
#else
    SKIP();  // Commands not implemented for this OS
#endif

    // List the directory
    this->listDirectory("test_dir");

    // At this point, only the "Starting" event should be present
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_ListDirectoryStarted_SIZE(1);

    // No command response yet (still in progress)
    ASSERT_CMD_RESPONSE_SIZE(0);

    // Run rate group cycles to process the directory listing asynchronously
    // We need enough cycles to process all files (3) plus completion
    this->runRateGroupCycles(10);  // Give it plenty of cycles to complete

    // Assert success - 5 events: Starting + 3 DirectoryListing + Success
    this->assertSuccess(FileManager::OPCODE_LISTDIRECTORY, 5);

#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    // Clean up
    this->system("rm -rf test_dir");
#else
    FAIL();  // Commands not implemented for this OS
#endif
}

void FileManagerTester ::listDirectoryWithSubdirs() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    // Remove test_dir and create a more complex directory structure with files and subdirectories
    this->system("rm -rf test_dir");

    // Create main directory structure with multiple levels of subdirectories
    this->system("mkdir -p test_dir/subdir1/nested1");
    this->system("mkdir -p test_dir/subdir2/nested2");
    this->system("mkdir -p test_dir/subdir3/nested3/deep1");
    this->system("mkdir -p test_dir/emptydir");  // An empty directory

    // Create various files with different sizes in root directory
    this->writeFile("test_dir/file1.txt", "Small file content\n");
    this->writeFile("test_dir/file2.txt", "Medium sized file with more content than the first one\n");
    this->system("dd if=/dev/zero bs=1K count=4 of=test_dir/binaryfile.dat 2>/dev/null");  // 4KB binary file

    // Create files in subdirectories
    this->writeFile("test_dir/subdir1/sub1_file1.txt", "Subdir1 file 1\n");
    this->writeFile("test_dir/subdir1/sub1_file2.txt", "Subdir1 file 2\n");
    this->writeFile("test_dir/subdir1/nested1/nested_file.txt", "Nested1 file\n");

    this->writeFile("test_dir/subdir2/sub2_file1.txt", "Subdir2 file 1\n");
    this->writeFile("test_dir/subdir2/nested2/nested_file.txt", "Nested2 file\n");

    this->writeFile("test_dir/subdir3/sub3_file1.txt", "Subdir3 file 1\n");
    this->writeFile("test_dir/subdir3/nested3/deep1/deep_file.txt", "Deep1 file\n");
#else
    FAIL();  // Commands not implemented for this OS
#endif

    // List the directory
    this->listDirectory("test_dir");

    // At this point, only the "Starting" event should be present
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_ListDirectoryStarted_SIZE(1);

    // No command response yet (still in progress)
    ASSERT_CMD_RESPONSE_SIZE(0);

    // Run rate group cycles to process the directory listing asynchronously
    // This directory has many files and subdirectories, so give it more cycles
    this->runRateGroupCycles(20);  // Give it plenty of cycles to complete

    // Check command response
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_LISTDIRECTORY, 0, Fw::CmdResponse::OK);

    // For this test, we'll just verify that events were emitted
    ASSERT_GT(this->eventHistory_DirectoryListing->size(), 0U);
    ASSERT_GT(this->eventHistory_DirectoryListingSubdir->size(), 0U);

#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    // Clean up
    this->system("rm -rf test_dir");
#else
    SKIP();  // Commands not implemented for this OS
#endif
}

void FileManagerTester ::listDirectoryLongEntryPath() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    // The component joins the canonical (absolute) directory path with each entry name
    char cwd[PATH_MAX];
    ASSERT_NE(nullptr, getcwd(cwd, sizeof(cwd)));
    const std::string dirPath = std::string(cwd) + "/test_dir";
    if (dirPath.size() + 1 >= static_cast<size_t>(FileNameStringSize)) {
        GTEST_SKIP() << "No entry of " << dirPath << " has a path of FileNameStringSize characters";
    }
    this->system("rm -rf test_dir");
    this->system("mkdir test_dir");

    // Joined path of exactly FileNameStringSize characters
    const std::string fitName(FileNameStringSize - dirPath.size() - 1, 'a');
    // Joined path one character past FileNameStringSize
    const std::string overName(fitName.size() + 1, 'b');
    // Path longer than FileNameStringSize when joined with the commanded name as well
    const std::string longName(FileNameStringSize, 'c');
    const char* const content = "abc";
    for (const std::string& name : {fitName, overName, longName}) {
        // Os::File does not open a path longer than FileNameStringSize
        std::ofstream stream("test_dir/" + name);
        stream << content;
        ASSERT_TRUE(stream.good());
    }

    this->listDirectory("test_dir");
    this->runRateGroupCycles(10);

    ASSERT_EVENTS_DirectoryListing_SIZE(1);
    // An event holds as much of a name as a log string argument does
    ASSERT_EVENTS_DirectoryListing(0, "test_dir", Fw::LogStringArg(fitName.c_str()).toChar(), strlen(content));
    ASSERT_EVENTS_DirectoryListingSubdir_SIZE(0);
    ASSERT_EVENTS_FileNameFormatError_SIZE(2);
    std::set<std::string> reported;
    for (U32 i = 0; i < this->eventHistory_FileNameFormatError->size(); i++) {
        const EventEntry_FileNameFormatError& entry = this->eventHistory_FileNameFormatError->at(i);
        ASSERT_EQ(Fw::StringFormatStatus::OVERFLOWED, entry.status);
        reported.insert(entry.fileName.toChar());
    }
    const std::set<std::string> expected{Fw::LogStringArg(overName.c_str()).toChar(),
                                         Fw::LogStringArg(longName.c_str()).toChar()};
    ASSERT_EQ(expected, reported);
    ASSERT_EVENTS_ListDirectorySucceeded_SIZE(1);
    ASSERT_EVENTS_ListDirectorySucceeded(0, "test_dir", 3);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_LISTDIRECTORY, CMD_SEQ, Fw::CmdResponse::OK);

    this->system("rm -rf test_dir");
#else
    SKIP();  // Commands not implemented for this OS
#endif
}

void FileManagerTester ::listDirectorySymlinkDotDot() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    // Textually test_dir/lnk/../data is test_dir/data; followed through the link it is test_dir/a/data
    this->system("rm -rf test_dir");
    this->system("mkdir -p test_dir/a/b test_dir/a/data test_dir/data/sub");
    this->system("ln -s a/b test_dir/lnk");
    this->writeFile("test_dir/data/f.txt", "12345");
    this->writeFile("test_dir/a/data/f.txt", "xxxxxxxxxxxx");
    this->writeFile("test_dir/data/onlyhere.txt", "only here\n");
    this->writeFile("test_dir/a/data/sub", "a file, not a dir\n");

    const char* const commanded = "test_dir/lnk/../data";
    this->listDirectory(commanded);
    this->runRateGroupCycles(10);

    ASSERT_EVENTS_DirectoryListing_SIZE(2);
    std::map<std::string, FwSizeType> sizes;
    for (U32 i = 0; i < this->eventHistory_DirectoryListing->size(); i++) {
        const EventEntry_DirectoryListing& entry = this->eventHistory_DirectoryListing->at(i);
        ASSERT_STREQ(commanded, entry.dirName.toChar());
        sizes[entry.fileName.toChar()] = entry.fileSize;
    }
    ASSERT_EQ((std::map<std::string, FwSizeType>{{"f.txt", 5}, {"onlyhere.txt", 10}}), sizes);
    ASSERT_EVENTS_DirectoryListingSubdir_SIZE(1);
    ASSERT_EVENTS_DirectoryListingSubdir(0, commanded, "sub");
    ASSERT_EVENTS_FileNameFormatError_SIZE(0);
    ASSERT_EVENTS_ListDirectorySucceeded_SIZE(1);
    ASSERT_EVENTS_ListDirectorySucceeded(0, commanded, 3);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_LISTDIRECTORY, CMD_SEQ, Fw::CmdResponse::OK);

    this->system("rm -rf test_dir");
#else
    SKIP();  // Commands not implemented for this OS
#endif
}

void FileManagerTester ::listDirectoryFail() {
#if defined TGT_OS_TYPE_LINUX || TGT_OS_TYPE_DARWIN
    // Remove test_dir to ensure it doesn't exist
    this->system("rm -rf test_dir");
#else
    FAIL();  // Commands not implemented for this OS
#endif

    // Attempt to list nonexistent directory
    this->listDirectory("test_dir");

    // Assert failure
    this->assertFailure(FileManager::OPCODE_LISTDIRECTORY);
}

// ----------------------------------------------------------------------
// Helper methods
// ----------------------------------------------------------------------

void FileManagerTester ::writeFile(const char* const fileName, const char* const content) {
    Os::File file;
    ASSERT_EQ(Os::File::OP_OK, file.open(fileName, Os::File::OPEN_CREATE, Os::File::OVERWRITE));
    const FwSizeType expectedSize = static_cast<FwSizeType>(::strlen(content));
    FwSizeType size = expectedSize;
    ASSERT_EQ(Os::File::OP_OK, file.write(reinterpret_cast<const U8*>(content), size, Os::File::WAIT));
    ASSERT_EQ(expectedSize, size);
    file.close();
}

void FileManagerTester ::system(const char* const cmd) {
    const int status = ::system(cmd);
    ASSERT_EQ(static_cast<int>(0), status);
}

void FileManagerTester ::createDirectory(const char* const dirName) {
    Fw::CmdStringArg cmdStringDir(dirName);
    this->sendCmd_CreateDirectory(INSTANCE, CMD_SEQ, cmdStringDir);
    this->component.doDispatch();
}

void FileManagerTester ::moveFile(const char* const sourceFileName, const char* const destFileName) {
    Fw::CmdStringArg cmdStringSource(sourceFileName);
    Fw::CmdStringArg cmdStringDest(destFileName);
    this->sendCmd_MoveFile(INSTANCE, CMD_SEQ, cmdStringSource, cmdStringDest);
    this->component.doDispatch();
}

void FileManagerTester ::removeDirectory(const char* const dirName) {
    Fw::CmdStringArg cmdStringDir(dirName);
    this->sendCmd_RemoveDirectory(INSTANCE, CMD_SEQ, cmdStringDir);
    this->component.doDispatch();
}

void FileManagerTester ::removeFile(const char* const fileName, bool ignoreErrors) {
    Fw::CmdStringArg cmdStringFile(fileName);
    this->sendCmd_RemoveFile(INSTANCE, CMD_SEQ, cmdStringFile, ignoreErrors);
    this->component.doDispatch();
}

void FileManagerTester ::appendFile(const char* const source, const char* const target) {
    Fw::CmdStringArg cmdSource(source);
    Fw::CmdStringArg cmdTarget(target);
    this->sendCmd_AppendFile(INSTANCE, CMD_SEQ, cmdSource, cmdTarget);
    this->component.doDispatch();
}

void FileManagerTester ::listDirectory(const char* const dirName) {
    Fw::CmdStringArg cmdStringDir(dirName);
    this->sendCmd_ListDirectory(INSTANCE, CMD_SEQ, cmdStringDir);
    this->component.doDispatch();
}

void FileManagerTester ::runRateGroupCycles(const U32 cycles) {
    // Simulate rate group execution for asynchronous operations (directory
    // listing and data product generation).
    // This method mimics the behavior of Rate Group 2 (0.5Hz) by calling the
    // schedule handler repeatedly until the directory listing operation completes.
    // Each cycle processes one directory entry, ensuring bounded execution time.
    for (U32 i = 0; i < cycles; i++) {
        // Call the schedule handler to process one directory entry per cycle
        this->invoke_to_schedIn(0, 0);
        this->component.doDispatch();

        // Check if the asynchronous operation has completed
        const bool listingActive = (this->component.m_listState == FileManager::LISTING_IN_PROGRESS);
        const bool dpActive = (this->component.m_dpState == FileManager::DP_IN_PROGRESS);
        if (!listingActive && !dpActive) {
            // Operation finished, no need to continue cycling
            break;
        }
    }
}

void FileManagerTester ::assertSuccess(const FwOpcodeType opcode, const U32 eventSize) const {
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, opcode, CMD_SEQ, Fw::CmdResponse::OK);

    ASSERT_EVENTS_SIZE(eventSize);

    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_CommandsExecuted_SIZE(1);
    ASSERT_TLM_CommandsExecuted(0, 1);
}

void FileManagerTester ::assertFileContent(const char* const fileName,
                                           const char* const expectedString,
                                           const U32 length) const {
    char fileString[length];
    memset(fileString, 0, length);
    std::ifstream file;
    file.open(fileName);

    file.read(fileString, length);
    file.close();

    ASSERT_STREQ(expectedString, fileString);
}

void FileManagerTester ::assertFailure(const FwOpcodeType opcode) const {
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, opcode, CMD_SEQ, Fw::CmdResponse::EXECUTION_ERROR);

    ASSERT_EVENTS_SIZE(2);  // Starting event + Error

    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_Errors_SIZE(1);
    ASSERT_TLM_Errors(0, 1);
}
void FileManagerTester ::assertSandboxRejection(const FwOpcodeType opcode, const char* const path) {
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, opcode, CMD_SEQ, Fw::CmdResponse::VALIDATION_ERROR);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PathOutsideSandbox_SIZE(1);
    ASSERT_STREQ(path, this->eventHistory_PathOutsideSandbox->at(0).path.toChar());
    ASSERT_TLM_SIZE(1);
    ASSERT_TLM_Errors_SIZE(1);
}

void FileManagerTester ::sandboxRejectsOutsidePaths() {
    // Confine the component to a test directory; anything resolving outside must be rejected
    // before any filesystem operation happens.
    this->system("rm -rf sandbox_ut && mkdir -p sandbox_ut/inner");
    this->component.configure("sandbox_ut");

    // Absolute path outside the sandbox
    this->clearHistory();
    this->removeFile("/tmp/fprime_sandbox_ut_target.txt", false);
    this->assertSandboxRejection(FileManager::OPCODE_REMOVEFILE, "/tmp/fprime_sandbox_ut_target.txt");

    // Relative path escaping via '..'
    this->clearHistory();
    this->createDirectory("sandbox_ut/../escaped_dir");
    this->assertSandboxRejection(FileManager::OPCODE_CREATEDIRECTORY, "sandbox_ut/../escaped_dir");
    int ret = ::system("test -e escaped_dir");
    ASSERT_NE(ret, 0) << "directory must not be created outside the sandbox";

    // MoveFile: contained source, escaping destination — nothing may happen
    this->writeFile("sandbox_ut/contained.txt", "data\n");
    this->clearHistory();
    this->moveFile("sandbox_ut/contained.txt", "../moved_out.txt");
    this->assertSandboxRejection(FileManager::OPCODE_MOVEFILE, "../moved_out.txt");
    ret = ::system("test -f sandbox_ut/contained.txt");
    ASSERT_EQ(ret, 0) << "source must be untouched when the destination is rejected";

    // AppendFile: escaping source
    this->clearHistory();
    this->appendFile("/etc/hostname", "sandbox_ut/contained.txt");
    this->assertSandboxRejection(FileManager::OPCODE_APPENDFILE, "/etc/hostname");

    // FileSize outside
    this->clearHistory();
    Fw::CmdStringArg sizeArg("/etc/hostname");
    this->sendCmd_FileSize(INSTANCE, CMD_SEQ, sizeArg);
    this->component.doDispatch();
    this->assertSandboxRejection(FileManager::OPCODE_FILESIZE, "/etc/hostname");

    // ListDirectory outside
    this->clearHistory();
    Fw::CmdStringArg listArg("/etc");
    this->sendCmd_ListDirectory(INSTANCE, CMD_SEQ, listArg);
    this->component.doDispatch();
    this->assertSandboxRejection(FileManager::OPCODE_LISTDIRECTORY, "/etc");

    // CalculateCrc outside
    this->clearHistory();
    Fw::CmdStringArg crcArg("/etc/hostname");
    this->sendCmd_CalculateCrc(INSTANCE, CMD_SEQ, crcArg);
    this->component.doDispatch();
    this->assertSandboxRejection(FileManager::OPCODE_CALCULATECRC, "/etc/hostname");

    // RemoveDirectory outside
    this->clearHistory();
    this->removeDirectory("/tmp");
    this->assertSandboxRejection(FileManager::OPCODE_REMOVEDIRECTORY, "/tmp");

    // GenerateDp outside
    this->clearHistory();
    Fw::CmdStringArg dpArg("/etc/hostname");
    this->sendCmd_GenerateDp(INSTANCE, CMD_SEQ, dpArg, 0, 0, 0, 0, FileManager_GenerateDpMode::IMMEDIATE);
    this->component.doDispatch();
    this->assertSandboxRejection(FileManager::OPCODE_GENERATEDP, "/etc/hostname");

    // A contained command still works
    this->clearHistory();
    this->createDirectory("sandbox_ut/new_dir");
    this->assertSuccess(FileManager::OPCODE_CREATEDIRECTORY);
    ret = ::system("test -d sandbox_ut/new_dir");
    ASSERT_EQ(ret, 0);

    this->system("rm -rf sandbox_ut escaped_dir");
}

void FileManagerTester ::sandboxFailClosed() {
    // Until configure() is called, every command must be rejected. The tester constructor
    // configures the component, so reset the flag (friend access) to exercise the
    // unconfigured state, then restore.
    ASSERT_TRUE(this->component.m_sandboxConfigured) << "tester component is configured in the constructor";
    this->component.m_sandboxConfigured = false;
    this->clearHistory();
    this->removeFile("any_file.txt", false);
    this->assertSandboxRejection(FileManager::OPCODE_REMOVEFILE, "any_file.txt");
    this->component.configure("/");
}

void FileManagerTester ::sandboxResolvesPaths() {
    // With the sandbox open ("/", set in the constructor), '..' segments that stay inside
    // still resolve, and operations act on the canonical path.
    this->system("rm -rf sandbox_res && mkdir -p sandbox_res/a");
    this->component.configure("sandbox_res");

    // 'a/../inside.txt' resolves to '<sandbox>/inside.txt': contained, so it is accepted
    this->clearHistory();
    this->writeFile("sandbox_res/inside.txt", "hello\n");
    Fw::CmdStringArg sizeArg("sandbox_res/a/../inside.txt");
    this->sendCmd_FileSize(INSTANCE, CMD_SEQ, sizeArg);
    this->component.doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_FILESIZE, CMD_SEQ, Fw::CmdResponse::OK);
    ASSERT_EVENTS_PathOutsideSandbox_SIZE(0);
    ASSERT_EVENTS_FileSizeSucceeded_SIZE(1);

    this->system("rm -rf sandbox_res");
    this->component.configure("/");
}

void FileManagerTester ::sandboxPathLengthLimits() {
    // The longest resolved path that fits a resolution buffer with its terminator
    const FwSizeType maxLength = Os::FilePathUtils::MAX_PATH_LENGTH - 1;
    // Command string arguments are short, so the working directory supplies most of the length
    const FwSizeType nameLength = 20;
    const FwSizeType longCwdLength = maxLength - nameLength - 1;
    char cwd[Os::FilePathUtils::MAX_PATH_LENGTH];
    ASSERT_EQ(Os::FileSystem::getWorkingDirectory(cwd, sizeof(cwd)), Os::FileSystem::OP_OK);
    const std::string startCwd(cwd);
    if (startCwd.length() + 2 > longCwdLength) {
        GTEST_SKIP() << "Working directory is too long to build a path at the limit";
    }
    const std::string longCwd = startCwd + "/" + std::string(longCwdLength - startCwd.length() - 1, 'd');
    (void)Os::FileSystem::removeDirectory(longCwd.c_str());
    ASSERT_EQ(Os::FileSystem::createDirectory(longCwd.c_str()), Os::FileSystem::OP_OK);

    // Return to the starting directory and remove the long one however the test ends
    struct CwdGuard {
        const std::string& start;
        const std::string& created;
        ~CwdGuard() {
            (void)Os::FileSystem::changeWorkingDirectory(start.c_str());
            (void)Os::FileSystem::removeDirectory(created.c_str());
        }
    } guard{startCwd, longCwd};
    ASSERT_EQ(Os::FileSystem::changeWorkingDirectory(longCwd.c_str()), Os::FileSystem::OP_OK);
    ASSERT_EQ(Os::FileSystem::getWorkingDirectory(cwd, sizeof(cwd)), Os::FileSystem::OP_OK);
    ASSERT_STREQ(cwd, longCwd.c_str());

    // At the limit: the directory is created at the full resolved path
    const std::string atLimit(nameLength, 'p');
    const std::string atLimitResolved = longCwd + "/" + atLimit;
    ASSERT_EQ(atLimitResolved.length(), maxLength);
    this->clearHistory();
    this->createDirectory(atLimit.c_str());
    this->assertSuccess(FileManager::OPCODE_CREATEDIRECTORY);
    ASSERT_EQ(Os::FileSystem::getPathType(atLimitResolved.c_str()), Os::FileSystem::DIRECTORY);
    ASSERT_EQ(Os::FileSystem::removeDirectory(atLimitResolved.c_str()), Os::FileSystem::OP_OK);

    // One past the limit: the command is rejected and nothing is created
    const std::string pastLimit(nameLength + 1, 'p');
    const std::string pastLimitResolved = longCwd + "/" + pastLimit;
    ASSERT_EQ(pastLimitResolved.length(), maxLength + 1);
    this->clearHistory();
    this->createDirectory(pastLimit.c_str());
    this->assertSandboxRejection(FileManager::OPCODE_CREATEDIRECTORY, pastLimit.c_str());
    ASSERT_EQ(Os::FileSystem::getPathType(pastLimitResolved.c_str()), Os::FileSystem::NOT_EXIST);
}

void FileManagerTester ::sandboxDirLengthLimits() {
    // The longest sandbox directory that still fits with its trailing '/'
    const FwSizeType maxLength = Os::FilePathUtils::MAX_PATH_LENGTH - 2;
    char dir[Os::FilePathUtils::MAX_PATH_LENGTH + 1];

    dir[0] = '/';
    (void)::memset(dir + 1, 's', maxLength - 1);
    dir[maxLength] = '\0';
    const std::string expected = std::string(dir) + "/";
    this->component.configure(dir);
    ASSERT_STREQ(this->component.m_sandboxDir.toChar(), expected.c_str());
    ASSERT_EQ(this->component.m_sandboxDir.length(), maxLength + 1);

    dir[maxLength] = 's';
    dir[maxLength + 1] = '\0';
    ASSERT_DEATH_IF_SUPPORTED(this->component.configure(dir), "FileManager.cpp");
    ASSERT_STREQ(this->component.m_sandboxDir.toChar(), expected.c_str());
    this->component.configure("/");
}

void FileManagerTester ::sandboxOpenRootIsUnrestricted() {
    // The FileHandling subtopologies configure the sandbox to "/" by default for backwards
    // compatibility. This test mirrors the operations from the report that motivated the
    // sandbox (arbitrary absolute paths under /tmp) and verifies they still succeed with the
    // open configuration, pinning the compatibility guarantee.
    this->component.configure("/");
    this->system("rm -rf /tmp/fprime_sandbox_ut_open");

    // CreateDirectory at an arbitrary absolute path
    this->clearHistory();
    this->createDirectory("/tmp/fprime_sandbox_ut_open");
    this->assertSuccess(FileManager::OPCODE_CREATEDIRECTORY);
    int ret = ::system("test -d /tmp/fprime_sandbox_ut_open");
    ASSERT_EQ(ret, 0);

    // FileSize at an arbitrary absolute path
    this->writeFile("/tmp/fprime_sandbox_ut_open/file.txt", "0123456789AB");
    this->clearHistory();
    Fw::CmdStringArg sizeArg("/tmp/fprime_sandbox_ut_open/file.txt");
    this->sendCmd_FileSize(INSTANCE, CMD_SEQ, sizeArg);
    this->component.doDispatch();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_FILESIZE, CMD_SEQ, Fw::CmdResponse::OK);
    ASSERT_EVENTS_PathOutsideSandbox_SIZE(0);
    ASSERT_EVENTS_FileSizeSucceeded_SIZE(1);
    ASSERT_EVENTS_FileSizeSucceeded(0, "/tmp/fprime_sandbox_ut_open/file.txt", 12);

    // MoveFile between arbitrary absolute paths (assert response directly: assertSuccess
    // expects CommandsExecuted == 1, which does not hold on this shared tester instance)
    this->clearHistory();
    this->moveFile("/tmp/fprime_sandbox_ut_open/file.txt", "/tmp/fprime_sandbox_ut_open/moved.txt");
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_MOVEFILE, CMD_SEQ, Fw::CmdResponse::OK);
    ASSERT_EVENTS_PathOutsideSandbox_SIZE(0);
    ret = ::system("test -f /tmp/fprime_sandbox_ut_open/moved.txt");
    ASSERT_EQ(ret, 0);

    // RemoveFile at an arbitrary absolute path
    this->clearHistory();
    this->removeFile("/tmp/fprime_sandbox_ut_open/moved.txt", false);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, FileManager::OPCODE_REMOVEFILE, CMD_SEQ, Fw::CmdResponse::OK);
    ASSERT_EVENTS_PathOutsideSandbox_SIZE(0);
    ret = ::system("test -f /tmp/fprime_sandbox_ut_open/moved.txt");
    ASSERT_NE(ret, 0);

    this->system("rm -rf /tmp/fprime_sandbox_ut_open");
}

void FileManagerTester ::from_pingOut_handler(const FwIndexType portNum, U32 key) {
    this->pushFromPortEntry_pingOut(key);
}

}  // end namespace Svc
