// ======================================================================
// \title  BufferLogger.cpp
// \author bocchino, dinkel, mereweth
// \brief  Svc BufferLogger implementation
//
// \copyright
// Copyright (C) 2015-2017 California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================

#include "Svc/BufferLogger/BufferLogger.hpp"

namespace Svc {

typedef BufferLogger_LogState LogState;
// ----------------------------------------------------------------------
// Construction, initialization, and destruction
// ----------------------------------------------------------------------

BufferLogger ::BufferLogger(const char* const compName)
    : BufferLoggerComponentBase(compName), m_state(LogState::LOGGING_ON), m_file(*this) {}

// ----------------------------------------------------------------------
// Public methods
// ----------------------------------------------------------------------

void BufferLogger ::initLog(const char* const logFilePrefix,
                            const char* const logFileSuffix,
                            const FwSizeType maxFileSize,
                            const U8 sizeOfSize) {
    m_file.init(logFilePrefix, logFileSuffix, maxFileSize, sizeOfSize);
}

// ----------------------------------------------------------------------
// Handler implementations for user-defined typed input ports
// ----------------------------------------------------------------------

namespace {
bool hasInvalidBaseName(const Fw::ConstStringBase& file) {
    const char* const str = file.toChar();
    if ((str == nullptr) || (str[0] == '\0')) {
        return true;
    }
    for (FwSizeType i = 0; str[i] != '\0'; ++i) {
        if ((str[i] == '/') || (str[i] == '\\')) {
            return true;
        }
        if ((str[i] == '.') && (str[i + 1] == '.')) {
            return true;
        }
    }
    return false;
}
}  // namespace

void BufferLogger ::bufferSendIn_handler(const FwIndexType portNum, Fw::Buffer& fwBuffer) {
    if ((m_state == LogState::LOGGING_ON) && fwBuffer.isValid()) {
        const U8* const addr = fwBuffer.getData();
        const FwSizeType size = fwBuffer.getSize();
        m_file.logBuffer(addr, size);
    }
    this->bufferSendOut_out(0, fwBuffer);
}

void BufferLogger ::comIn_handler(FwIndexType portNum, Fw::ComBuffer& data, U32 context) {
    if (m_state == LogState::LOGGING_ON) {
        const U8* const addr = data.getBuffAddr();
        const FwSizeType size = data.getSize();
        m_file.logBuffer(addr, size);
    }
}

void BufferLogger ::pingIn_handler(FwIndexType portNum, U32 key) {
    this->pingOut_out(0, key);
}

// ----------------------------------------------------------------------
// Command handler implementations
// ----------------------------------------------------------------------

void BufferLogger ::BL_OpenFile_cmdHandler(const FwOpcodeType opCode, const U32 cmdSeq, const Fw::CmdStringArg& file) {
    if (hasInvalidBaseName(file)) {
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
        return;
    }
    m_file.setBaseName(file);
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

void BufferLogger ::BL_CloseFile_cmdHandler(const FwOpcodeType opCode, const U32 cmdSeq) {
    m_file.closeAndEmitEvent();
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

void BufferLogger ::BL_SetLogging_cmdHandler(const FwOpcodeType opCode, const U32 cmdSeq, const LogState& state) {
    m_state = state;
    if (state == LogState::LOGGING_OFF) {
        m_file.closeAndEmitEvent();
    }
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

void BufferLogger ::BL_FlushFile_cmdHandler(const FwOpcodeType opCode, const U32 cmdSeq) {
    const bool status = m_file.flush();
    if (status) {
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
    } else {
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
    }
}

}  // namespace Svc
