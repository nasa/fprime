// ======================================================================
// \title  FileWorkerTester.cpp
// \author racheljt
// \brief  cpp file for FileWorker component test harness implementation class
// ======================================================================

#include "FileWorkerTester.hpp"
#include <cstring>
#include <string>

#include "Os/File.hpp"
#include "Os/FileSystem.hpp"
#include "Utils/Hash/Hash.hpp"

namespace Svc {

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

FileWorkerTester ::FileWorkerTester()
    : FileWorkerGTestBase("FileWorkerTester", FileWorkerTester::MAX_HISTORY_SIZE), component("FileWorker") {
    this->initComponents();
    this->connectPorts();

    this->component.configure(100);
}

FileWorkerTester ::~FileWorkerTester() {
    this->component.deinit();
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void FileWorkerTester ::testReadNotIdle() {
    // White-box test: the component is idle whenever a handler starts, so no sequence of
    // port calls reaches this path. The test sets the state member instead.
    const U8 fill = 0x5A;
    U8 data[64];
    Fw::String fname = "nominalread.bin";
    const FileWorkerState states[] = {FileWorkerState::FW_STATE_WRITING, FileWorkerState::FW_STATE_READING};
    for (const FileWorkerState state : states) {
        this->clearHistory();
        memset(data, fill, sizeof(data));
        Fw::Buffer buf(data, sizeof(data));
        this->component.m_state = state;
        this->invoke_to_readIn(0, fname, buf);
        ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->component.doDispatch());

        // The read is refused: a warning, a done signal with the status and no bytes
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_NotInIdle_SIZE(1);
        ASSERT_EVENTS_NotInIdle(0, static_cast<U32>(state));
        ASSERT_from_readDoneOut_SIZE(1);
        ASSERT_from_readDoneOut(0, FW_STATUS_NOT_IDLE, 0);
        ASSERT_FROM_PORT_HISTORY_SIZE(1);
        // The work that was under way is left as it was, and the buffer is not written
        ASSERT_EQ(this->component.m_state, state);
        for (const U8 byte : data) {
            ASSERT_EQ(byte, fill);
        }
    }

    // Back in idle, the same request is done
    this->clearHistory();
    this->component.m_state = FileWorkerState::FW_STATE_IDLE;
    Fw::Buffer buf(data, sizeof(data));
    this->invoke_to_readIn(0, fname, buf);
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->component.doDispatch());
    ASSERT_EVENTS_NotInIdle_SIZE(0);
    ASSERT_from_readDoneOut_SIZE(1);
    ASSERT_from_readDoneOut(0, FW_STATUS_DONE_READ, sizeof(data));
}

void FileWorkerTester ::testReadFile() {
    FwSizeType maxDataSize = 4096;
    FwSizeType dataSize = 1024;
    U8 data[maxDataSize];
    Fw::Buffer buf(data, dataSize);
    const char* fnameChar = "nominalread.bin";
    Fw::String fname = fnameChar;

    // Nominal read
    ASSERT_EQ(this->component.m_state, FileWorkerState::FW_STATE_IDLE);
    this->invoke_to_readIn(0, fname, buf);
    this->component.doDispatch();
    ASSERT_EVENTS_NotInIdle_SIZE(0);
    ASSERT_EVENTS_CrcFailed_SIZE(0);
    ASSERT_EVENTS_ReadFailedFileSize_SIZE(0);
    ASSERT_from_readDoneOut_SIZE(1);
    ASSERT_EQ(this->component.m_state, FileWorkerState::FW_STATE_IDLE);

    // Verify read contents against original file
    Os::File file;
    Os::File::Status stat;
    U8 dataBuf[dataSize];
    stat = file.open(fnameChar, Os::File::OPEN_READ);
    ASSERT_EQ(stat, Os::File::OP_OK);

    for (FwSizeType i = 0; i < dataSize; i += sizeof(buf)) {
        FwSizeType amt = FW_MIN(sizeof(buf), dataSize - i);
        stat = file.read(dataBuf, amt);
        ASSERT_EQ(stat, Os::File::OP_OK);
        I32 cmp = memcmp(data + i, dataBuf, amt);
        ASSERT_EQ(cmp, 0) << "at i=" << i << "\n";
    }

    // Attempt to read when not in IDLE
    this->clearHistory();
    this->component.m_state = FileWorkerState::FW_STATE_WRITING;
    ASSERT_EQ(this->component.m_state, FileWorkerState::FW_STATE_WRITING);
    this->invoke_to_readIn(0, fname, buf);
    this->component.doDispatch();
    ASSERT_EQ(this->component.m_state, FileWorkerState::FW_STATE_WRITING);
    ASSERT_from_readDoneOut_SIZE(1);
    ASSERT_EVENTS_NotInIdle(0, FileWorkerState::FW_STATE_WRITING);
    ASSERT_EVENTS_NotInIdle_SIZE(1);

    // CRC failed
    this->clearHistory();
    this->component.m_state = FileWorkerState::FW_STATE_IDLE;
    ASSERT_EQ(this->component.m_state, FileWorkerState::FW_STATE_IDLE);
    fname = "nominaldne.bin";
    this->invoke_to_readIn(0, fname, buf);
    this->component.doDispatch();
    ASSERT_EQ(this->component.m_state, FileWorkerState::FW_STATE_IDLE);
    ASSERT_from_readDoneOut_SIZE(1);
    ASSERT_EVENTS_CrcFailed_SIZE(1);
}

void FileWorkerTester ::testCancel() {
    Os::File f;
    Os::File::Status fsStat;
    const char* fnameChar = "testfile.txt";
    Fw::String fname = fnameChar;
    FwSizeType readBytes = 0;
    FwSizeType writeBytes = 0;
    FwSizeType maxSize = 20 << 20;
    FwSizeType size = 1024 * 100;
    U8 data[size];
    Fw::Buffer buf(data, size);
    FileWorkerReadStatus rStat;

    fsStat = f.open(fnameChar, Os::File::OPEN_WRITE);
    ASSERT_EQ(fsStat, Os::File::OP_OK);
    fsStat = f.write(data, size);
    ASSERT_EQ(fsStat, Os::File::OP_OK);
    f.close();

    fsStat = f.open(fnameChar, Os::File::OPEN_READ);
    ASSERT_EQ(fsStat, Os::File::OP_OK);
    ASSERT_EQ(false, this->component.m_abort.load());
    this->invoke_to_cancelIn(0);
    ASSERT_EQ(true, this->component.m_abort.load());
    rStat = this->component.readFileBytes(buf, maxSize, f, readBytes);
    ASSERT_EQ(FileWorkerReadStatus::FW_READ_ABORT, rStat);
    this->component.m_abort.store(false);
    f.close();

    fsStat = f.open(fnameChar, Os::File::OPEN_WRITE);
    ASSERT_EQ(fsStat, Os::File::OP_OK);
    ASSERT_EQ(false, this->component.m_abort.load());
    this->invoke_to_cancelIn(0);
    ASSERT_EQ(true, this->component.m_abort.load());
    writeBytes = this->component.writeToFile(data, maxSize, f, fnameChar);
    ASSERT_EQ(0, writeBytes);
    ASSERT_EVENTS_WriteAborted_SIZE(1);
    this->component.m_abort.store(false);
    f.close();
}

void FileWorkerTester ::testFileError() {
    Os::File f;
    const char* fnameChar = "testfile.txt";
    Fw::String fname = fnameChar;
    FwSizeType size = 1024 * 100;
    U8 data[size];
    Fw::Buffer buf(data, size);

    this->component.readFile(buf, size, f, fname);
}

void FileWorkerTester ::testVerify() {
    Fw::String fname;
    U32 exp;

    fname = "nominalread.bin";
    exp = 0x0;
    this->invoke_to_verifyIn(0, fname, exp);
    this->component.doDispatch();
    ASSERT_EVENTS_CrcFailed_SIZE(0);
    ASSERT_EVENTS_CrcVerificationError_SIZE(1);
    ASSERT_from_verifyDoneOut_SIZE(1);
    ASSERT_from_verifyDoneOut(0, FileWorkerStatus::FW_STATUS_FAILED_CRC, 8247);

    this->clearHistory();
    fname = "nominalread.bin";
    exp = 0xBC0905F4;
    this->invoke_to_verifyIn(0, fname, exp);
    this->component.doDispatch();
    ASSERT_EVENTS_CrcFailed_SIZE(0);
    ASSERT_EVENTS_CrcVerificationError_SIZE(0);
    ASSERT_from_verifyDoneOut_SIZE(1);
    ASSERT_from_verifyDoneOut(0, FileWorkerStatus::FW_STATUS_DONE, 8247);

    this->clearHistory();
    fname = "nominaldne.bin";
    exp = 0xBC0905F4;
    this->invoke_to_verifyIn(0, fname, exp);
    this->component.doDispatch();
    ASSERT_EVENTS_CrcFailed_SIZE(1);
    ASSERT_EVENTS_CrcVerificationError_SIZE(1);
    ASSERT_from_verifyDoneOut_SIZE(1);
    ASSERT_from_verifyDoneOut(0, FileWorkerStatus::FW_STATUS_FAILED_FILE_SIZE, 0);
}

void FileWorkerTester ::testTransfer() {
    Fw::String fname;
    FwSizeType offsetBytes = 0;
    U8 data[1024];
    Fw::Buffer buf(data, sizeof(data));

    // Attempt to write when not in IDLE
    fname = "nominalwrite.bin";
    this->component.m_state = FileWorkerState::FW_STATE_WRITING;
    ASSERT_EQ(this->component.m_state, FileWorkerState::FW_STATE_WRITING);
    this->invoke_to_writeIn(0, fname, buf, offsetBytes, true);
    this->component.doDispatch();
    ASSERT_EQ(this->component.m_state, FileWorkerState::FW_STATE_WRITING);
    ASSERT_from_writeDoneOut_SIZE(1);
    ASSERT_from_writeDoneOut(0, FileWorkerState::FW_STATE_IDLE, 0);
    ASSERT_EVENTS_NotInIdle_SIZE(1);
    ASSERT_EVENTS_NotInIdle(0, FileWorkerState::FW_STATE_WRITING);
}

void FileWorkerTester ::testWriting() {
    FwSizeType maxSize = 4096;
    FwSizeType dataSize = 1024;
    U8 data[maxSize];
    U8* dataPtr = data;
    FwSizeType amt = 0;

    // Make data
    for (FwSizeType i = 0; i < dataSize && i < maxSize; i++) {
        data[i] = static_cast<U8>(i % 256);
    }
    for (FwSizeType i = dataSize; i < maxSize; i += dataSize) {
        amt = FW_MIN(dataSize, maxSize - i);
        (void)memcpy(dataPtr + i, data, amt);
    }

    // Make buffer
    Fw::Buffer buffer(data, dataSize);
    const char* fnameChar = "testwrite.txt";
    Fw::String fname = fnameChar;
    FwSizeType offsetBytes = 0;

    // Write
    this->invoke_to_writeIn(0, fname, buffer, offsetBytes, true);
    this->component.doDispatch();

    // Verify file contents
    Os::File file;
    Os::File::Status stat;
    U8 buf[maxSize];

    stat = file.open(fnameChar, Os::File::OPEN_READ);
    ASSERT_EQ(stat, Os::File::OP_OK);

    for (FwSizeType i = 0; i < dataSize; i += sizeof(buf)) {
        amt = FW_MIN(sizeof(buf), dataSize - i);
        stat = file.read(buf, amt);
        ASSERT_EQ(stat, Os::File::OP_OK);
        I32 cmp = memcmp(data + i, buf, amt);
        ASSERT_EQ(cmp, 0) << "at i=" << i << "\n";
    }

    // Verify validation file
    ASSERT_EVENTS_WriteValidationError_SIZE(0);
    std::string hashFileNameStr = std::string(fnameChar) + std::string(Utils::Hash::getFileExtensionString());
    const char* hashFileName = hashFileNameStr.c_str();
    Os::ValidateFile::Status validateStat = Os::ValidateFile::validate(fnameChar, hashFileName);
    ASSERT_EQ(validateStat, Os::ValidateFile::VALIDATION_OK);

    // Verify evr
    ASSERT_EVENTS_WriteBegin_SIZE(1);
    ASSERT_EVENTS_WriteCompleted_SIZE(1);
    ASSERT_EVENTS_WriteAborted_SIZE(0);
    ASSERT_EVENTS_OpenFileError_SIZE(0);
    ASSERT_EVENTS_WriteFileError_SIZE(0);
    ASSERT_EVENTS_WriteValidationError_SIZE(0);
    ASSERT_EVENTS_WriteTimeout_SIZE(0);
}

void FileWorkerTester ::testWritingOffset() {
    FwSizeType maxSize = 4096;
    FwSizeType dataSize = 1024;
    U8 data[maxSize];
    U8* dataPtr = data;
    FwSizeType amt = 0;

    // Make data
    for (FwSizeType i = 0; i < dataSize && i < maxSize; i++) {
        data[i] = static_cast<U8>(i % 256);
    }
    for (FwSizeType i = dataSize; i < maxSize; i += dataSize) {
        amt = FW_MIN(dataSize, maxSize - i);
        (void)memcpy(dataPtr + i, data, amt);
    }

    // Make buffer
    Fw::Buffer buffer(data, dataSize);
    const char* fnameChar = "testwriteoffset.txt";
    Fw::String fname = fnameChar;
    FwSizeType offsetBytes = 12;

    // Write
    this->invoke_to_writeIn(0, fname, buffer, offsetBytes, true);
    this->component.doDispatch();

    // Verify file contents
    Os::File file;
    Os::File::Status stat;
    U8 buf[maxSize];

    stat = file.open(fnameChar, Os::File::OPEN_READ);
    ASSERT_EQ(stat, Os::File::OP_OK);

    for (FwSizeType i = offsetBytes; i < dataSize; i += sizeof(buf)) {
        amt = FW_MIN(sizeof(buf), dataSize - i);
        stat = file.read(buf, amt);
        ASSERT_EQ(stat, Os::File::OP_OK);
        I32 cmp = memcmp(data + i, buf, amt);
        ASSERT_EQ(cmp, 0) << "at i=" << i << "\n";
    }

    // Verify validation file
    ASSERT_EVENTS_WriteValidationError_SIZE(0);
    std::string hashFileNameStr = std::string(fnameChar) + std::string(Utils::Hash::getFileExtensionString());
    const char* hashFileName = hashFileNameStr.c_str();
    Os::ValidateFile::Status validateStat = Os::ValidateFile::validate(fnameChar, hashFileName);
    ASSERT_EQ(validateStat, Os::ValidateFile::VALIDATION_OK);

    // Verify evr
    ASSERT_EVENTS_WriteBegin_SIZE(1);
    ASSERT_EVENTS_WriteCompleted_SIZE(1);
    ASSERT_EVENTS_WriteAborted_SIZE(0);
    ASSERT_EVENTS_OpenFileError_SIZE(0);
    ASSERT_EVENTS_WriteFileError_SIZE(0);
    ASSERT_EVENTS_WriteValidationError_SIZE(0);
    ASSERT_EVENTS_WriteTimeout_SIZE(0);
}

void FileWorkerTester ::testAppending() {
    U32 n = 3;  // Number of times to append

    FwSizeType maxSize = 4096;
    FwSizeType dataSize = 1024;
    U8 data[maxSize];
    U8* dataPtr = data;
    FwSizeType amt = 0;

    // Make data
    for (FwSizeType i = 0; i < dataSize && i < maxSize; i++) {
        data[i] = static_cast<U8>(i % 256);
    }
    for (FwSizeType i = dataSize; i < maxSize; i += dataSize) {
        amt = FW_MIN(dataSize, maxSize - i);
        (void)memcpy(dataPtr + i, data, amt);
    }

    // Make buffer
    Fw::Buffer buffer(data, dataSize);
    const char* fnameChar = "testwrite.txt";
    Fw::String fname = fnameChar;
    FwSizeType offsetBytes = 0;

    // Write
    for (U32 i = 0; i < n; i++) {
        this->invoke_to_writeIn(0, fname, buffer, offsetBytes, true);
        this->component.doDispatch();
    }

    // Verify file contents
    Os::File file;
    Os::File::Status stat;
    U8 buf[maxSize];

    stat = file.open(fnameChar, Os::File::OPEN_READ);
    ASSERT_EQ(stat, Os::File::OP_OK);

    for (U32 j = 0; j < n; j++) {
        for (FwSizeType i = 0; i < dataSize; i += sizeof(buf)) {
            amt = FW_MIN(sizeof(buf), dataSize - i);
            stat = file.read(buf, amt);
            ASSERT_EQ(stat, Os::File::OP_OK);
            I32 cmp = memcmp(data + i, buf, amt);
            ASSERT_EQ(cmp, 0) << "at i=" << i << "\n";
        }
    }

    // Verify validation file
    ASSERT_EVENTS_WriteValidationError_SIZE(0);
    std::string hashFileNameStr = std::string(fnameChar) + std::string(Utils::Hash::getFileExtensionString());
    const char* hashFileName = hashFileNameStr.c_str();
    Os::ValidateFile::Status validateStat = Os::ValidateFile::validate(fnameChar, hashFileName);
    ASSERT_EQ(Os::ValidateFile::VALIDATION_OK, validateStat);

    // Verify evr
    ASSERT_EVENTS_WriteBegin_SIZE(n);
    ASSERT_EVENTS_WriteCompleted_SIZE(n);
    ASSERT_EVENTS_WriteAborted_SIZE(0);
    ASSERT_EVENTS_OpenFileError_SIZE(0);
    ASSERT_EVENTS_WriteFileError_SIZE(0);
    ASSERT_EVENTS_WriteValidationError_SIZE(0);
    ASSERT_EVENTS_WriteTimeout_SIZE(0);
}

void FileWorkerTester ::testWriteReadRoundTrip() {
    // Regression: the component must be able to read back a file it wrote itself. The write path
    // stores the checksum through Utils::Hash, while readIn_handler checks it through
    // Utils::verify_checksum, so both must agree on the on-disk layout of the .CRC32 file.
    const char* fnameChar = "testroundtrip.txt";
    const char* hashFileChar = "testroundtrip.txt.CRC32";
    const FwSizeType dataSize = 1024;
    U8 data[dataSize] = {};

    // Start from a clean slate so an earlier run cannot affect this test.
    (void)::remove(fnameChar);
    (void)::remove(hashFileChar);

    for (FwSizeType i = 0; i < dataSize; i++) {
        data[i] = static_cast<U8>(i % 256);
    }
    Fw::Buffer writeBuffer(data, dataSize);
    Fw::String fname = fnameChar;

    // Write the file and its checksum
    this->invoke_to_writeIn(0, fname, writeBuffer, 0, false);
    this->component.doDispatch();
    ASSERT_from_writeDoneOut_SIZE(1);
    ASSERT_from_writeDoneOut(0, FileWorkerStatus::FW_STATUS_DONE_WRITE, dataSize);
    ASSERT_EVENTS_WriteFileError_SIZE(0);
    ASSERT_EVENTS_WriteValidationError_SIZE(0);

    // Read the same file back through the component
    this->clearHistory();
    U8 readData[dataSize] = {};
    Fw::Buffer readBuffer(readData, dataSize);
    this->invoke_to_readIn(0, fname, readBuffer);
    this->component.doDispatch();

    ASSERT_EVENTS_CrcFailed_SIZE(0);
    ASSERT_from_readDoneOut_SIZE(1);
    ASSERT_from_readDoneOut(0, FileWorkerStatus::FW_STATUS_DONE_READ, dataSize);
    ASSERT_EQ(memcmp(readData, data, dataSize), 0);

    // The checksum the component wrote must also satisfy the component's own verify path
    this->clearHistory();
    this->invoke_to_verifyIn(0, fname, 0xB70B4C26);  // CRC-32 of the byte ramp written above
    this->component.doDispatch();
    ASSERT_EVENTS_CrcFailed_SIZE(0);
    ASSERT_EVENTS_CrcVerificationError_SIZE(0);
    ASSERT_from_verifyDoneOut_SIZE(1);
    ASSERT_from_verifyDoneOut(0, FileWorkerStatus::FW_STATUS_DONE, dataSize);

    (void)::remove(fnameChar);
    (void)::remove(hashFileChar);
}

void FileWorkerTester ::testWriteTruncatesExisting() {
    const char* fnameChar = "testtruncate.txt";
    const char* hashFileChar = "testtruncate.txt.CRC32";
    const FwSizeType staleSize = 1024;
    const FwSizeType dataSize = 256;
    U8 staleData[staleSize];
    U8 data[dataSize];

    (void)::remove(fnameChar);
    (void)::remove(hashFileChar);

    for (FwSizeType i = 0; i < staleSize; i++) {
        staleData[i] = 0xAA;
    }
    Os::File seed;
    ASSERT_EQ(seed.open(fnameChar, Os::File::Mode::OPEN_CREATE, Os::File::OverwriteType::OVERWRITE), Os::File::OP_OK);
    FwSizeType writtenSize = staleSize;
    ASSERT_EQ(seed.write(staleData, writtenSize), Os::File::OP_OK);
    ASSERT_EQ(writtenSize, staleSize);
    seed.close();

    for (FwSizeType i = 0; i < dataSize; i++) {
        data[i] = static_cast<U8>(i % 256);
    }
    Fw::Buffer buffer(data, dataSize);
    Fw::String fname = fnameChar;

    this->invoke_to_writeIn(0, fname, buffer, 0, false);
    this->component.doDispatch();
    ASSERT_from_writeDoneOut_SIZE(1);
    ASSERT_from_writeDoneOut(0, FileWorkerStatus::FW_STATUS_DONE_WRITE, dataSize);
    ASSERT_EVENTS_WriteValidationError_SIZE(0);

    FwSizeType fileSize = 0;
    ASSERT_EQ(Os::FileSystem::getFileSize(fnameChar, fileSize), Os::FileSystem::OP_OK);
    ASSERT_EQ(fileSize, dataSize);

    Os::File file;
    ASSERT_EQ(file.open(fnameChar, Os::File::OPEN_READ), Os::File::OP_OK);
    U8 readData[dataSize] = {};
    FwSizeType readSize = dataSize;
    ASSERT_EQ(file.read(readData, readSize), Os::File::OP_OK);
    ASSERT_EQ(readSize, dataSize);
    ASSERT_EQ(memcmp(readData, data, dataSize), 0);
    file.close();

    Utils::HashBuffer hashBuffer;
    Utils::Hash::hash(data, dataSize, hashBuffer);
    this->clearHistory();
    this->invoke_to_verifyIn(0, fname, hashBuffer.asBigEndianU32());
    this->component.doDispatch();
    ASSERT_EVENTS_CrcFailed_SIZE(0);
    ASSERT_EVENTS_CrcVerificationError_SIZE(0);
    ASSERT_from_verifyDoneOut_SIZE(1);
    ASSERT_from_verifyDoneOut(0, FileWorkerStatus::FW_STATUS_DONE, dataSize);

    (void)::remove(fnameChar);
    (void)::remove(hashFileChar);
}

void FileWorkerTester ::testTimeout() {
    Os::File f;
    Os::File::Status fsStat;
    const char* fnameChar = "nominalread.bin";
    Fw::String fname = fnameChar;
    FwSizeType readBytes = 0;
    FwSizeType maxSize = 4096;
    FwSizeType size = 32;
    U8 data[size];
    Fw::Buffer buf(data, maxSize);
    FileWorkerReadStatus rStat;

    fsStat = f.open(fnameChar, Os::File::OPEN_READ);
    ASSERT_EQ(fsStat, Os::File::OP_OK);
    rStat = this->component.readFileBytes(buf, size, f, readBytes);
    ASSERT_EQ(0, rStat);
    f.close();
}

void FileWorkerTester ::testWriteZeroLength() {
    // Regression: a well-formed writeIn with offsetBytes == buffer.getSize() leaves zero
    // bytes to write. writeIn_handler's `offsetBytes > buffer.getSize()` check accepts this
    // boundary, and previously the resulting size == 0 tripped FW_ASSERT(size > 0) in
    // writeToFile(), aborting the process. It must instead be handled as a successful no-op
    // that leaves the target file's contents alone.
    const char* fnameChar = "testwritezero.txt";
    const U8 preserved[] = "PRESERVE-ME";
    const FwSizeType preservedSize = sizeof(preserved);

    // Pre-seed the target file with known contents that the no-op write must leave intact.
    Os::File seed;
    ASSERT_EQ(seed.open(fnameChar, Os::File::OPEN_WRITE), Os::File::OP_OK);
    FwSizeType seedSize = preservedSize;
    ASSERT_EQ(seed.write(preserved, seedSize), Os::File::OP_OK);
    seed.close();

    // Valid, non-empty buffer with the offset pointing exactly at its end (nothing to write).
    U8 data[1024];
    for (FwSizeType i = 0; i < sizeof(data); i++) {
        data[i] = static_cast<U8>(i % 256);
    }
    Fw::Buffer buffer(data, sizeof(data));
    Fw::String fname = fnameChar;
    FwSizeType offsetBytes = sizeof(data);  // == buffer.getSize()

    // Drive the request. Pre-fix this aborts the process at FW_ASSERT(size > 0).
    this->invoke_to_writeIn(0, fname, buffer, offsetBytes, false);
    this->component.doDispatch();

    // The boundary value is valid input, not an error: no InvalidInput, no write/open errors.
    ASSERT_EVENTS_InvalidInput_SIZE(0);
    ASSERT_EVENTS_WriteFileError_SIZE(0);
    ASSERT_EVENTS_OpenFileError_SIZE(0);
    ASSERT_EVENTS_WriteValidationError_SIZE(0);

    // Reported as a successful write of zero bytes: the count is bytes actually written, so
    // it must not report the full buffer size when the offset consumed all of it.
    ASSERT_from_writeDoneOut_SIZE(1);
    ASSERT_from_writeDoneOut(0, FW_STATUS_DONE_WRITE, 0);
    ASSERT_EQ(this->component.m_state, FileWorkerState::FW_STATE_IDLE);

    // The existing file's contents must be intact.
    Os::File check;
    ASSERT_EQ(check.open(fnameChar, Os::File::OPEN_READ), Os::File::OP_OK);
    U8 readback[preservedSize];
    FwSizeType readSize = preservedSize;
    ASSERT_EQ(check.read(readback, readSize), Os::File::OP_OK);
    ASSERT_EQ(readSize, preservedSize);
    ASSERT_EQ(memcmp(readback, preserved, preservedSize), 0);
    check.close();
    (void)::remove(fnameChar);
}

void FileWorkerTester ::testPathTooLong() {
    // Fw::FileNameString holds FileNameStringSize characters. Appending the hash extension to any
    // path longer than (FileNameStringSize - extension) overflows it, which used to trip
    // FW_ASSERT inside Utils::CRCChecker / writeBufferHashToFile. Such paths are valid port
    // arguments (the port string is also FileNameStringSize), so they must be rejected as
    // InvalidInput instead.
    const FwSizeType ext = Utils::Hash::getFileExtensionLength();
    const FwSizeType longestOk = FileNameStringSize - ext;  // 234 with defaults
    const FwSizeType lengths[] = {longestOk + 1, FileNameStringSize};

    U8 data[16];
    for (FwSizeType i = 0; i < sizeof(data); i++) {
        data[i] = static_cast<U8>(i);
    }

    for (FwSizeType len : lengths) {
        std::string longName(static_cast<size_t>(len), 'p');
        Fw::String fname(longName.c_str());
        ASSERT_EQ(fname.length(), len);

        // readIn
        this->clearHistory();
        Fw::Buffer readBuf(data, sizeof(data));
        this->invoke_to_readIn(0, fname, readBuf);
        this->component.doDispatch();
        ASSERT_EVENTS_InvalidInput_SIZE(1);
        ASSERT_EVENTS_InvalidInput(0, "readIn", "path too long");
        ASSERT_from_readDoneOut_SIZE(1);
        ASSERT_from_readDoneOut(0, FW_STATUS_INVALID_INPUT, 0);
        ASSERT_EQ(this->component.m_state, FileWorkerState::FW_STATE_IDLE);

        // verifyIn
        this->clearHistory();
        this->invoke_to_verifyIn(0, fname, 0);
        this->component.doDispatch();
        ASSERT_EVENTS_InvalidInput_SIZE(1);
        ASSERT_EVENTS_InvalidInput(0, "verifyIn", "path too long");
        ASSERT_EVENTS_CrcFailed_SIZE(0);
        ASSERT_from_verifyDoneOut_SIZE(1);
        ASSERT_from_verifyDoneOut(0, FW_STATUS_INVALID_INPUT, 0);

        // writeIn
        this->clearHistory();
        Fw::Buffer writeBuf(data, sizeof(data));
        this->invoke_to_writeIn(0, fname, writeBuf, 0, false);
        this->component.doDispatch();
        ASSERT_EVENTS_InvalidInput_SIZE(1);
        ASSERT_EVENTS_InvalidInput(0, "writeIn", "path too long");
        ASSERT_from_writeDoneOut_SIZE(1);
        ASSERT_from_writeDoneOut(0, FW_STATUS_INVALID_INPUT, 0);
        ASSERT_EQ(this->component.m_state, FileWorkerState::FW_STATE_IDLE);
        ASSERT_FALSE(Os::FileSystem::exists(longName.c_str()));
    }

    // The longest path that still fits is valid input and reaches the file layer. No hash file
    // exists for it, so verify reports a CRC failure rather than InvalidInput.
    std::string okName(static_cast<size_t>(longestOk), 'q');
    Fw::String okFname(okName.c_str());
    Os::File f;
    ASSERT_EQ(f.open(okName.c_str(), Os::File::OPEN_CREATE, Os::File::OVERWRITE), Os::File::OP_OK);
    FwSizeType writeSize = sizeof(data);
    ASSERT_EQ(f.write(data, writeSize), Os::File::OP_OK);
    f.close();

    this->clearHistory();
    this->invoke_to_verifyIn(0, okFname, 0);
    this->component.doDispatch();
    ASSERT_EVENTS_InvalidInput_SIZE(0);
    ASSERT_EVENTS_CrcFailed_SIZE(1);
    ASSERT_EVENTS_CrcFailed(0, static_cast<U32>(Utils::FAILED_FILE_CRC_OPEN));
    ASSERT_from_verifyDoneOut_SIZE(1);
    ASSERT_from_verifyDoneOut(0, FW_STATUS_FAILED_CRC, sizeof(data));

    (void)Os::FileSystem::removeFile(okName.c_str());
}

}  // namespace Svc
