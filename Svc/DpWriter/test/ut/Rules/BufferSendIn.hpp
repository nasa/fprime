// ======================================================================
// \title  BufferSendIn.hpp
// \author Rob Bocchino
// \brief  BufferSendIn class interface
//
// \copyright
// Copyright (C) 2024 California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government sponsorship
// acknowledged.
// ======================================================================

#ifndef Svc_BufferSendIn_HPP
#define Svc_BufferSendIn_HPP

#include "Svc/DpWriter/test/ut/Rules/Rules.hpp"
#include "Svc/DpWriter/test/ut/TestState/TestState.hpp"

namespace Svc {

namespace BufferSendIn {

class Tester {
  public:
    // ----------------------------------------------------------------------
    // Tests
    // ----------------------------------------------------------------------

    //! OK
    void OK();

    //! OKProcShrink
    void OKProcShrink();

    //! Invalid buffer
    void InvalidBuffer();

    //! Buffer too small for packet
    void BufferTooSmallForPacket();

    //! Invalid header hash
    void InvalidHeaderHash();

    //! Invalid header
    void InvalidHeader();

    //! Buffer too small for data
    void BufferTooSmallForData();

    //! Data size that overflows the packet size arithmetic
    void BufferTooSmallForDataOverflow();

    //! File name format error
    void FileNameFormatError();

    //! File open error
    void FileOpenError();

    //! File write error
    void FileWriteError();

    //! Routing ports
    void RoutingPorts();

  public:
    // ----------------------------------------------------------------------
    // Rules
    // ----------------------------------------------------------------------

    //! Rule BufferSendIn::OK
    Rules::BufferSendIn::OK ruleOK;

    //! Rule BufferSendIn::OKProcShrink
    Rules::BufferSendIn::OKProcShrink ruleOKProcShrink;

    //! Rule BufferSendIn::InvalidBuffer
    Rules::BufferSendIn::InvalidBuffer ruleInvalidBuffer;

    //! Rule BufferSendIn::BufferTooSmallForPacket
    Rules::BufferSendIn::BufferTooSmallForPacket ruleBufferTooSmallForPacket;

    //! Rule BufferSendIn::InvalidHeaderHash
    Rules::BufferSendIn::InvalidHeaderHash ruleInvalidHeaderHash;

    //! Rule BufferSendIn::InvalidHeader
    Rules::BufferSendIn::InvalidHeader ruleInvalidHeader;

    //! Rule BufferSendIn::BufferTooSmallForData
    Rules::BufferSendIn::BufferTooSmallForData ruleBufferTooSmallForData;

    //! Rule BufferSendIn::BufferTooSmallForDataOverflow
    Rules::BufferSendIn::BufferTooSmallForDataOverflow ruleBufferTooSmallForDataOverflow;

    //! Rule BufferSendIn::FileOpenError
    Rules::BufferSendIn::FileOpenError ruleFileOpenError;

    //! Rule BufferSendIn::FileWriteError
    Rules::BufferSendIn::FileWriteError ruleFileWriteError;

  public:
    // ----------------------------------------------------------------------
    // Public member variables
    // ----------------------------------------------------------------------

    //! Test state
    TestState testState;
};

}  // namespace BufferSendIn

}  // namespace Svc

#endif
