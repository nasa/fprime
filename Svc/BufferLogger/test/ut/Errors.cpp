// ======================================================================
// \title  Errors.cpp
// \author bocchino, mereweth
// \brief  Implementation for Buffer Logger error tests
//
// \copyright
// Copyright (C) 2017 California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================

// If this is compiled for unix, include unistd to check user id
#if defined(__linux__) || defined(__unix__) || defined(__APPLE__)
#include <unistd.h>
#endif

#include <cstdlib>
#include "Errors.hpp"
#include "Os/ValidatedFile.hpp"

namespace Svc {

namespace Errors {

void BufferLoggerTester ::LogFileOpen() {
    // Remove buf directory
    (void)system("rm -rf buf");

    this->component.m_file.m_baseName = Fw::String("LogFileOpen");

    // Check initial state
    ASSERT_EQ(BufferLogger::File::Mode::CLOSED, this->component.m_file.m_mode);
    ASSERT_EVENTS_SIZE(0);

    // Send data
    this->sendComBuffers(3);

    // Check events
    // NOTE(mereweth) - not throttled
    ASSERT_EVENTS_SIZE(3);
    ASSERT_EVENTS_BL_LogFileOpenError_SIZE(3);
    for (int i = 0; i < 3; i++) {
        ASSERT_EVENTS_BL_LogFileOpenError(i, Os::File::DOESNT_EXIST, this->component.m_file.m_name.toChar());
    }

    // Create buf directory and try again
    (void)system("mkdir buf");
    ASSERT_EQ(BufferLogger::File::Mode::CLOSED, this->component.m_file.m_mode);

    // Send data
    this->sendComBuffers(3);

    // Check events
    // NOTE(mereweth) - should have no more events than we did before
    ASSERT_EVENTS_SIZE(3);
    ASSERT_EVENTS_BL_LogFileOpenError_SIZE(3);
    this->component.m_file.close();

    // Remove buf directory and try again
    (void)system("rm -rf buf");
    ASSERT_EQ(BufferLogger::File::Mode::CLOSED, this->component.m_file.m_mode);

    // Send data
    this->sendComBuffers(3);

    // Check events
    // We expect 3 more; not throttled
    ASSERT_EVENTS_SIZE(6);
    ASSERT_EVENTS_BL_LogFileOpenError_SIZE(6);
    for (int i = 3; i < 6; i++) {
        ASSERT_EVENTS_BL_LogFileOpenError(i, Os::File::DOESNT_EXIST, this->component.m_file.m_name.toChar());
    }
}

void BufferLoggerTester ::LogFileWrite() {
    ASSERT_EQ(BufferLogger::File::Mode::CLOSED, this->component.m_file.m_mode);
    ASSERT_EVENTS_SIZE(0);

    this->component.m_file.m_baseName = Fw::String("LogFileWrite");

    // Send data
    this->sendComBuffers(1);

    // Force close the file
    this->component.m_file.m_osFile.close();

    // Send data
    this->sendComBuffers(1);

    // Construct file name
    Fw::String fileName;
    fileName.format("%s%s%s", this->component.m_file.m_prefix.toChar(), this->component.m_file.m_baseName.toChar(),
                    this->component.m_file.m_suffix.toChar());

    // Check events
    // NOTE(mereweth) - not throttled
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_BL_LogFileWriteError_SIZE(1);
    ASSERT_EVENTS_BL_LogFileWriteError(0,
                                       Os::File::NOT_OPENED,  // errornum
                                       0,                     // bytesWritten
                                       sizeof(SIZE_TYPE),     // bytesAttempted
                                       fileName.toChar()      // file
    );

    // Make comlogger open a new file:
    this->component.m_file.m_mode = BufferLogger::File::Mode::CLOSED;
    this->component.m_file.open();

    // NOTE(mereweth) - new file; counter has incremented
    fileName.format("%s%s%d%s", this->component.m_file.m_prefix.toChar(), this->component.m_file.m_baseName.toChar(), 1,
                    this->component.m_file.m_suffix.toChar());

    // Try to write and make sure it succeeds
    // Send data
    this->sendComBuffers(3);

    // Expect no new errors
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_BL_LogFileWriteError_SIZE(1);

    // Force close the file from underneath the component
    component.m_file.m_osFile.close();

    // Send data
    this->sendComBuffers(3);

    // Check events
    // NOTE(mereweth) - not throttled; 3 more events
    ASSERT_EVENTS_SIZE(4);
    ASSERT_EVENTS_BL_LogFileWriteError_SIZE(4);
    for (int i = 1; i < 4; i++) {
        ASSERT_EVENTS_BL_LogFileWriteError(i, Os::File::NOT_OPENED, 0, sizeof(SIZE_TYPE), fileName.toChar());
    }
}

void BufferLoggerTester ::LogFileValidation() {
// Skip test if running as root, since root bypasses Unix permission checks
#if defined(__linux__) || defined(__unix__) || defined(__APPLE__)
    if (getuid() == 0) {
        GTEST_SKIP() << "Test skipped when running as root (permission checks are bypassed)";
    }
#endif
    this->component.m_file.m_baseName = Fw::String("LogFileValidation");

    // Send data
    this->sendComBuffers(1);
    // Remove permission to buf directory
    (void)system("chmod -w buf");
    // Send close file command
    this->sendCmd_BL_CloseFile(0, 0);
    this->dispatchOne();
    // Check events
    ASSERT_EVENTS_SIZE(2);
    Fw::String fileName;
    fileName.format("%s%s%s", this->component.m_file.m_prefix.toChar(), this->component.m_file.m_baseName.toChar(),
                    this->component.m_file.m_suffix.toChar());
    ASSERT_EVENTS_BL_LogFileClosed(0, fileName.toChar());
    Os::ValidatedFile validatedFile(fileName.toChar());
    const Fw::ConstStringBase& hashFileName = validatedFile.getHashFileName();
    ASSERT_EVENTS_BL_LogFileValidationError(0, hashFileName.toChar(), Os::ValidateFile::VALIDATION_FILE_NO_PERMISSION);
    // Restore permission
    (void)system("chmod +w buf");
}

void BufferLoggerTester ::PathTraversalAndInvalidBuffer() {
    this->component.initLog("buf/", ".buf", static_cast<U32>(MAX_BYTES_PER_FILE), sizeof(SIZE_TYPE));

    this->clearHistory();
    this->sendCmd_BL_OpenFile(0, 1, Fw::CmdStringArg("../outside_target"));
    this->dispatchOne();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, BufferLogger::OPCODE_BL_OPENFILE, 1, Fw::CmdResponse::VALIDATION_ERROR);
    ASSERT_EVENTS_BL_OpenFileInvalidName_SIZE(1);
    ASSERT_EVENTS_BL_OpenFileInvalidName(0, "../outside_target", BufferLogger_OpenFileRejectReason::PATH_SEPARATOR);
    ASSERT_EQ(BufferLogger::File::Mode::CLOSED, this->component.m_file.m_mode);

    // Double dots inside a normal base name remain valid.
    this->clearHistory();
    this->sendCmd_BL_OpenFile(0, 2, Fw::CmdStringArg("run..1"));
    this->dispatchOne();
    ASSERT_CMD_RESPONSE(0, BufferLogger::OPCODE_BL_OPENFILE, 2, Fw::CmdResponse::OK);
    ASSERT_EQ(BufferLogger::File::Mode::OPEN, this->component.m_file.m_mode);

    // Rejected names must emit BL_OpenFileInvalidName and leave the current log open and unchanged.
    struct InvalidCase {
        const char* name;
        BufferLogger_OpenFileRejectReason::T reason;
    };
    const InvalidCase invalidCases[] = {
        {"", BufferLogger_OpenFileRejectReason::EMPTY},
        {"sub/file", BufferLogger_OpenFileRejectReason::PATH_SEPARATOR},
        {"file/", BufferLogger_OpenFileRejectReason::PATH_SEPARATOR},
        {"sub\\file", BufferLogger_OpenFileRejectReason::PATH_SEPARATOR},
        {".", BufferLogger_OpenFileRejectReason::RELATIVE_SEGMENT},
        {"..", BufferLogger_OpenFileRejectReason::RELATIVE_SEGMENT},
    };
    for (const InvalidCase& testCase : invalidCases) {
        SCOPED_TRACE(testCase.name);
        this->clearHistory();
        this->sendCmd_BL_OpenFile(0, 3, Fw::CmdStringArg(testCase.name));
        this->dispatchOne();
        ASSERT_CMD_RESPONSE_SIZE(1);
        ASSERT_CMD_RESPONSE(0, BufferLogger::OPCODE_BL_OPENFILE, 3, Fw::CmdResponse::VALIDATION_ERROR);
        ASSERT_EVENTS_BL_OpenFileInvalidName_SIZE(1);
        ASSERT_EVENTS_BL_OpenFileInvalidName(0, testCase.name, testCase.reason);
        ASSERT_EQ(BufferLogger::File::Mode::OPEN, this->component.m_file.m_mode);
        ASSERT_STREQ("run..1", this->component.m_file.m_baseName.toChar());
        ASSERT_EVENTS_BL_LogFileClosed_SIZE(0);
    }

    // Null-data buffer is skipped with BL_NullBufferReceived and forwarded unchanged.
    this->clearHistory();
    Fw::Buffer emptyBuf;
    this->invoke_to_bufferSendIn(0, emptyBuf);
    this->dispatchOne();
    ASSERT_from_bufferSendOut_SIZE(1);
    ASSERT_from_bufferSendOut(0, emptyBuf);
    ASSERT_EVENTS_BL_NullBufferReceived_SIZE(1);
    ASSERT_EQ(0U, this->component.m_file.m_bytesWritten);

    // Non-null zero-size buffer still logs a zero-length record and forwards unchanged.
    this->clearHistory();
    U8 dummyByte = 0;
    Fw::Buffer zeroSizeBuf(&dummyByte, 0);
    this->invoke_to_bufferSendIn(0, zeroSizeBuf);
    this->dispatchOne();
    ASSERT_from_bufferSendOut_SIZE(1);
    ASSERT_from_bufferSendOut(0, zeroSizeBuf);
    ASSERT_EVENTS_BL_NullBufferReceived_SIZE(0);
    ASSERT_EQ(sizeof(SIZE_TYPE), this->component.m_file.m_bytesWritten);
}

void BufferLoggerTester ::LogFileNameTooLong() {
    (void)system("mkdir -p buf");
    const FwSizeType hashExtLen = Utils::Hash::getFileExtensionLength();
    const FwSizeType maxLogNameLen = static_cast<FwSizeType>(FileNameStringSize) - hashExtLen;
    // Build a prefix inside "buf/" so a real file of exact maxLogNameLen opens and hashes cleanly.
    // Total prefix = 4 ("buf/") + 210 ('p') = 214 chars; suffix = ".buf" (4 chars) -> 218 fixed chars.
    char longPrefix[215] = {};
    memcpy(longPrefix, "buf/", 4);
    memset(longPrefix + 4, 'p', 210);
    longPrefix[214] = '\0';
    const FwSizeType fixedLen = static_cast<FwSizeType>(strlen(longPrefix)) + 4U;
    ASSERT_GT(maxLogNameLen, fixedLen);
    const FwSizeType exactBaseLen = maxLogNameLen - fixedLen;
    ASSERT_LT(exactBaseLen + 1U, static_cast<FwSizeType>(40U));

    char exactBase[41] = {};
    memset(exactBase, 'a', exactBaseLen);
    exactBase[exactBaseLen] = '\0';

    char overByOneBase[41] = {};
    memset(overByOneBase, 'b', exactBaseLen + 1U);
    overByOneBase[exactBaseLen + 1U] = '\0';

    this->component.initLog(longPrefix, ".buf", static_cast<U32>(MAX_BYTES_PER_FILE), sizeof(SIZE_TYPE));

    // Exact boundary (FileNameStringSize - hashExtLen): opens cleanly.
    this->clearHistory();
    this->sendCmd_BL_OpenFile(0, 1, Fw::CmdStringArg(exactBase));
    this->dispatchOne();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, BufferLogger::OPCODE_BL_OPENFILE, 1, Fw::CmdResponse::OK);
    ASSERT_EQ(BufferLogger::File::Mode::OPEN, this->component.m_file.m_mode);
    ASSERT_EQ(maxLogNameLen, this->component.m_file.m_name.length());

    // One character over the limit: rejected before setBaseName without closing the active log.
    this->clearHistory();
    this->sendCmd_BL_OpenFile(0, 2, Fw::CmdStringArg(overByOneBase));
    this->dispatchOne();
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, BufferLogger::OPCODE_BL_OPENFILE, 2, Fw::CmdResponse::VALIDATION_ERROR);
    ASSERT_EVENTS_BL_OpenFileInvalidName_SIZE(1);
    ASSERT_EVENTS_BL_OpenFileInvalidName(0, overByOneBase, BufferLogger_OpenFileRejectReason::NAME_TOO_LONG);
    ASSERT_EVENTS_BL_LogFileClosed_SIZE(0);
    ASSERT_EQ(BufferLogger::File::Mode::OPEN, this->component.m_file.m_mode);
    ASSERT_STREQ(exactBase, this->component.m_file.m_baseName.toChar());

    // Trigger rollover on the exact-limit file: closing writes <234 chars><hash ext> cleanly without
    // asserting, and opening counter=1 (235 chars + hash ext > FileNameStringSize) emits BL_LogFileNameTooLong.
    this->clearHistory();
    U8 payload[MAX_BYTES_PER_FILE] = {};
    Fw::Buffer firstBuf(payload, MAX_BYTES_PER_FILE - sizeof(SIZE_TYPE));
    this->invoke_to_bufferSendIn(0, firstBuf);
    this->dispatchOne();
    ASSERT_EQ(BufferLogger::File::Mode::OPEN, this->component.m_file.m_mode);

    this->clearHistory();
    Fw::Buffer rolloverBuf(payload, 1);
    this->invoke_to_bufferSendIn(0, rolloverBuf);
    this->dispatchOne();
    ASSERT_EVENTS_BL_LogFileClosed_SIZE(1);
    ASSERT_EVENTS_BL_LogFileNameTooLong_SIZE(1);
    ASSERT_EVENTS_BL_LogFileNameTooLong(0, static_cast<U32>(FileNameStringSize + 1U),
                                        static_cast<U32>(FileNameStringSize));
    ASSERT_EQ(BufferLogger::File::Mode::CLOSED, this->component.m_file.m_mode);
}

}  // namespace Errors

}  // namespace Svc
