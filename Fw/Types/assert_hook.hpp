// ======================================================================
// \title  assert_hook.hpp
// \author Andrei Tumbar
// \brief  link-time selected default assert handling functions (Fw_AssertHook implementations)
//
// \copyright
// Copyright (C) 2025 California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
// ======================================================================
#ifndef FW_TYPES_ASSERT_HOOK_HPP_
#define FW_TYPES_ASSERT_HOOK_HPP_
#include <Fw/FPrimeBasicTypes.hpp>
#include <Fw/Types/Assert.hpp>

namespace Fw {

//! \brief format an assert message
//!
//! Formats the location of a failed assertion and its arguments into destBuffer. Called by the
//! framework when no Fw::AssertHook is registered, by the default Fw::AssertHook::reportAssert, and
//! by Svc::AssertFatalAdapter. Implementations must leave destBuffer null-terminated whenever
//! buffSize is greater than zero; an empty string is acceptable.
//!
//! \param file: file name or file ID (depending on FW_ASSERT_LEVEL)
//! \param lineNo: line number where the assert occurred
//! \param numArgs: number of additional arguments (0-6)
//! \param arg1: assert argument 1 (used when numArgs >= 1)
//! \param arg2: assert argument 2 (used when numArgs >= 2)
//! \param arg3: assert argument 3 (used when numArgs >= 3)
//! \param arg4: assert argument 4 (used when numArgs >= 4)
//! \param arg5: assert argument 5 (used when numArgs >= 5)
//! \param arg6: assert argument 6 (used when numArgs >= 6)
//! \param destBuffer: buffer to write the formatted message to
//! \param buffSize: size of destBuffer
void formatAssertMessage(FILE_NAME_ARG file,
                         FwSizeType lineNo,
                         FwSizeType numArgs,
                         FwAssertArgType arg1,
                         FwAssertArgType arg2,
                         FwAssertArgType arg3,
                         FwAssertArgType arg4,
                         FwAssertArgType arg5,
                         FwAssertArgType arg6,
                         CHAR* destBuffer,
                         FwSizeType buffSize);

//! \brief print an assert message
//!
//! Outputs a message formatted by formatAssertMessage. Called by the framework when no
//! Fw::AssertHook is registered and by the default Fw::AssertHook::printAssert. Implementations
//! must read at most FW_ASSERT_TEXT_SIZE characters of msg, the size of the buffer the framework
//! formats into, so that a message missing its terminator does not cause an unbounded read.
//!
//! \param msg: formatted assert message, null-terminated within FW_ASSERT_TEXT_SIZE characters
void printAssertMessage(const CHAR* msg);

//! \brief terminate after a failed assertion
//!
//! Called by the framework after printAssertMessage when no Fw::AssertHook is registered, and by
//! the default Fw::AssertHook::doAssert. Implementations typically call `assert(false)`, which is
//! compiled out when NDEBUG is defined; FW_ASSERTIONS_ALWAYS_ABORT then decides whether execution
//! may continue.
void terminateOnAssert();

}  // namespace Fw
#endif  // FW_TYPES_ASSERT_HOOK_HPP_
