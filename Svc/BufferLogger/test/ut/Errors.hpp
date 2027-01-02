// ======================================================================
// \title  Errors.hpp
// \author bocchino, mereweth
// \brief  Interface for BufferLogger error tests
//
// \copyright
// Copyright (C) 2017 California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================

#ifndef Svc_Errors_HPP
#define Svc_Errors_HPP

#include "BufferLoggerTester.hpp"

namespace Svc {

namespace Errors {

class BufferLoggerTester : public Svc::BufferLoggerTester {
  public:
    using Svc::BufferLoggerTester::BufferLoggerTester;
    // ----------------------------------------------------------------------
    // Tests
    // ----------------------------------------------------------------------

    //! Log file open error
    void LogFileOpen();

    //! Log file write error
    void LogFileWrite();

    //! Log file validation error
    void LogFileValidation();

    //! Reject invalid BL_OpenFile base names and skip null Fw::Buffer inputs
    void PathTraversalAndInvalidBuffer();

    //! Reject log file names exceeding FileNameStringSize (accounting for hash extension)
    void LogFileNameTooLong();
};

}  // namespace Errors

}  // namespace Svc

#endif
