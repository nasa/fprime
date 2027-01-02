// ======================================================================
// \title  BufferLoggerFile.cpp
// \author bocchino, dinkel, mereweth
// \brief  Implementation for Svc::BufferLogger::BufferLoggerFile
//
// \copyright
// Copyright (C) 2015-2017 California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================

#include "Os/ValidatedFile.hpp"
#include "Svc/BufferLogger/BufferLogger.hpp"
#include "Utils/Hash/Hash.hpp"

namespace Svc {

// ----------------------------------------------------------------------
// Constructors and destructors
// ----------------------------------------------------------------------

BufferLogger::File ::File(BufferLogger& bufferLogger)
    : m_bufferLogger(bufferLogger),
      m_prefix(""),
      m_suffix(""),
      m_baseName(""),
      m_fileCounter(0),
      m_maxSize(0),
      m_sizeOfSize(0),
      m_mode(Mode::CLOSED),
      m_bytesWritten(0) {}

BufferLogger::File ::~File() {
    this->close();
}

// ----------------------------------------------------------------------
// Public functions
// ----------------------------------------------------------------------

void BufferLogger::File ::init(const char* const logFilePrefix,
                               const char* const logFileSuffix,
                               const FwSizeType maxFileSize,
                               const U8 sizeOfSize) {
    // NOTE(mereweth) - only call this before opening the file
    FW_ASSERT(this->m_mode == File::Mode::CLOSED);

    this->m_prefix = logFilePrefix;
    this->m_suffix = logFileSuffix;
    this->m_maxSize = maxFileSize;
    this->m_sizeOfSize = sizeOfSize;

    FW_ASSERT(sizeOfSize <= sizeof(FwSizeType), static_cast<FwAssertArgType>(sizeOfSize));
    FW_ASSERT(m_maxSize > sizeOfSize, static_cast<FwAssertArgType>(m_maxSize));
}

bool BufferLogger::File ::wouldExceedMaxNameLength(const Fw::ConstStringBase& baseName) const {
    const FwSizeType nameLen = this->m_prefix.length() + baseName.length() + this->m_suffix.length();
    const FwSizeType totalLenWithHash = nameLen + Utils::Hash::getFileExtensionLength();
    return (nameLen > this->m_name.maxLength()) || (totalLenWithHash > static_cast<FwSizeType>(FileNameStringSize));
}

void BufferLogger::File ::setBaseName(const Fw::ConstStringBase& baseName) {
    if (this->m_mode == File::Mode::OPEN) {
        this->closeAndEmitEvent();
    }
    this->m_baseName = baseName;
    this->m_fileCounter = 0;
    this->open();
}

void BufferLogger::File ::logBuffer(const U8* const data, const FwSizeType size) {
    FW_ASSERT(data != nullptr);
    // Close the file if it will be too big
    if (this->m_mode == File::Mode::OPEN) {
        const FwSizeType projectedByteCount = this->m_bytesWritten + this->m_sizeOfSize + size;
        if (projectedByteCount > this->m_maxSize) {
            this->closeAndEmitEvent();
        }
    }
    // Open a file if necessary
    if (this->m_mode == File::Mode::CLOSED) {
        this->open();
    }
    // Write to the file if it is open
    if (this->m_mode == File::Mode::OPEN) {
        (void)this->writeBuffer(data, size);
    }
}

void BufferLogger::File ::closeAndEmitEvent() {
    if (this->m_mode == File::Mode::OPEN) {
        this->close();
        Fw::LogStringArg logStringArg(this->m_name.toChar());
        this->m_bufferLogger.log_DIAGNOSTIC_BL_LogFileClosed(logStringArg);
    }
}

// ----------------------------------------------------------------------
// Private functions
// ----------------------------------------------------------------------

void BufferLogger::File ::open() {
    FW_ASSERT(this->m_mode == File::Mode::CLOSED);

    // NOTE(mereweth) - check that file path has been set and that initLog has been called
    if ((this->m_baseName.toChar()[0] == '\0') || (this->m_sizeOfSize > sizeof(FwSizeType)) ||
        (this->m_maxSize <= this->m_sizeOfSize)) {
        this->m_bufferLogger.log_WARNING_HI_BL_NoLogFileOpenInitError();
        return;
    }

    Fw::FormatStatus formatStatus;
    if (this->m_fileCounter == 0) {
        formatStatus =
            this->m_name.format("%s%s%s", this->m_prefix.toChar(), this->m_baseName.toChar(), this->m_suffix.toChar());
    } else {
        formatStatus = this->m_name.format("%s%s%" PRI_FwSizeType "%s", this->m_prefix.toChar(),
                                           this->m_baseName.toChar(), this->m_fileCounter, this->m_suffix.toChar());
    }
    if (formatStatus != Fw::FormatStatus::SUCCESS) {
        this->m_bufferLogger.log_WARNING_HI_BL_LogFileNameError(static_cast<Fw::StringFormatStatus::T>(formatStatus));
        return;
    }
    // m_name can hold more than FileNameStringSize characters, and close() opens
    // <name><hash extension>, which Os::File::open asserts to be <= FileNameStringSize.
    const FwSizeType totalLenWithHash = this->m_name.length() + Utils::Hash::getFileExtensionLength();
    if (totalLenWithHash > static_cast<FwSizeType>(FileNameStringSize)) {
        this->m_bufferLogger.log_WARNING_HI_BL_LogFileNameTooLong(static_cast<U32>(totalLenWithHash),
                                                                  static_cast<U32>(FileNameStringSize));
        return;
    }

    const Os::File::Status status =
        this->m_osFile.open(this->m_name.toChar(), Os::File::OPEN_CREATE, Os::File::OVERWRITE);
    if (status == Os::File::OP_OK) {
        this->m_fileCounter++;
        // Reset bytes written
        this->m_bytesWritten = 0;
        // Initialize incremental hash
        this->m_hash.init();
        // Set mode
        this->m_mode = File::Mode::OPEN;
    } else {
        Fw::LogStringArg string(this->m_name.toChar());
        this->m_bufferLogger.log_WARNING_HI_BL_LogFileOpenError(status, string);
    }
}

bool BufferLogger::File ::writeBuffer(const U8* const data, const FwSizeType size) {
    bool status = this->writeSize(size);
    if (status) {
        status = this->writeBytes(data, size);
    }
    return status;
}

bool BufferLogger::File ::writeSize(const FwSizeType size) {
    FW_ASSERT(this->m_sizeOfSize <= sizeof(FwSizeType));
    // Reject sizes that do not fit in sizeOfSize bytes; writing the low bytes would corrupt the log
    if ((this->m_sizeOfSize < sizeof(FwSizeType)) && ((size >> (8 * this->m_sizeOfSize)) != 0)) {
        Fw::LogStringArg string(this->m_name.toChar());
        this->m_bufferLogger.log_WARNING_HI_BL_LogFileWriteError(Os::File::INVALID_ARGUMENT, 0, static_cast<U32>(size),
                                                                 string);
        return false;
    }
    U8 sizeBuffer[sizeof(FwSizeType)];
    FwSizeType sizeRegister = size;
    for (U8 i = 0; i < this->m_sizeOfSize; ++i) {
        sizeBuffer[this->m_sizeOfSize - i - 1] = sizeRegister & 0xFF;
        sizeRegister >>= 8;
    }
    const bool status = this->writeBytes(sizeBuffer, this->m_sizeOfSize);
    return status;
}

bool BufferLogger::File ::writeBytes(const void* const data, const FwSizeType length) {
    FwSizeType size = length;
    const Os::File::Status fileStatus = this->m_osFile.write(reinterpret_cast<const U8*>(data), size);
    bool status;
    if (fileStatus == Os::File::OP_OK && static_cast<FwSizeType>(size) == length) {
        this->m_bytesWritten += length;
        this->m_hash.update(data, length);
        status = true;
    } else {
        Fw::LogStringArg string(this->m_name.toChar());

        this->m_bufferLogger.log_WARNING_HI_BL_LogFileWriteError(fileStatus, static_cast<U32>(size),
                                                                 static_cast<U32>(length), string);
        status = false;
    }
    return status;
}

void BufferLogger::File ::writeHashFile() {
    // Finalize the incrementally computed hash
    Utils::HashBuffer hashBuffer;
    this->m_hash.finalize(hashBuffer);

    // Write hash file via ValidatedFile
    Os::ValidatedFile validatedFile(this->m_name.toChar());
    const Os::ValidateFile::Status status = validatedFile.createHashFile(hashBuffer);
    if (status != Os::ValidateFile::VALIDATION_OK) {
        Fw::LogStringArg logStringArg(validatedFile.getHashFileName().toChar());
        this->m_bufferLogger.log_WARNING_HI_BL_LogFileValidationError(logStringArg, status);
    }
}

bool BufferLogger::File ::flush() {
    // Unbuffered file I/O requires no flush; flush the Os::File here if using buffered I/O
    return true;
}

void BufferLogger::File ::close() {
    if (this->m_mode == File::Mode::OPEN) {
        // Close file
        this->m_osFile.close();
        // Write out the hash file to disk
        this->writeHashFile();
        // Update mode
        this->m_mode = File::Mode::CLOSED;
    }
}

}  // namespace Svc
