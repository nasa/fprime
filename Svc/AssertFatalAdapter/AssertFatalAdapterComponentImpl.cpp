// ======================================================================
// \title  AssertFatalAdapterImpl.cpp
// \author tcanham
// \brief  cpp file for AssertFatalAdapter component implementation class
//
// \copyright
// Copyright 2009-2015, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================

#include <Fw/FPrimeBasicTypes.hpp>
#include <Fw/Logger/Logger.hpp>
#include <Fw/Types/Assert.hpp>
#include <Fw/Types/StringUtils.hpp>
#include <Fw/Types/assert_hook.hpp>
#include <Svc/AssertFatalAdapter/AssertFatalAdapterComponentImpl.hpp>
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <limits>

namespace Svc {

namespace {
//! Number of FW_ASSERT arguments reported with an assertion; selects the AF_ASSERT_<n> event
enum AssertArgCount : FwSizeType {
    NO_ARGS = 0,
    ONE_ARG = 1,
    TWO_ARGS = 2,
    THREE_ARGS = 3,
    FOUR_ARGS = 4,
    FIVE_ARGS = 5,
    SIX_ARGS = 6
};
}  // namespace

// ----------------------------------------------------------------------
// Construction, initialization, and destruction
// ----------------------------------------------------------------------

AssertFatalAdapterComponentImpl ::AssertFatalAdapterComponentImpl(const char* const compName)
    : AssertFatalAdapterComponentBase(compName) {
    // register component with adapter
    this->m_adapter.regAssertReporter(this);
    // register adapter
    this->m_adapter.registerHook();
    // Initialize the assert counter
    this->m_assertCount = 0;
}

AssertFatalAdapterComponentImpl ::~AssertFatalAdapterComponentImpl() {}

void AssertFatalAdapterComponentImpl::AssertFatalAdapter::reportAssert(FILE_NAME_ARG file,
                                                                       FwSizeType lineNo,
                                                                       FwSizeType numArgs,
                                                                       FwAssertArgType arg1,
                                                                       FwAssertArgType arg2,
                                                                       FwAssertArgType arg3,
                                                                       FwAssertArgType arg4,
                                                                       FwAssertArgType arg5,
                                                                       FwAssertArgType arg6) {
    if (m_compPtr) {
        m_compPtr->reportAssert(file, lineNo, numArgs, arg1, arg2, arg3, arg4, arg5, arg6);
    } else {
        // Can't assert, what else can we do? Maybe somebody will see it.
        Fw::Logger::log("Svc::AssertFatalAdapter not registered!\n");
        assert(false);
    }
}

void AssertFatalAdapterComponentImpl::AssertFatalAdapter::regAssertReporter(AssertFatalAdapterComponentImpl* compPtr) {
    this->m_compPtr = compPtr;
}

AssertFatalAdapterComponentImpl::AssertFatalAdapter::AssertFatalAdapter() : m_compPtr(nullptr) {}

AssertFatalAdapterComponentImpl::AssertFatalAdapter::~AssertFatalAdapter() {}

void AssertFatalAdapterComponentImpl::AssertFatalAdapter::doAssert() {
    // do nothing since there will be a FATAL
}

void AssertFatalAdapterComponentImpl::formatFileArg(U32 fileId, Fw::LogStringArg& fileArg) {
    // "0x" and eight hexadecimal digits always fit: no status to act on
    (void)fileArg.format("0x%08" PRIX32, fileId);
}

void AssertFatalAdapterComponentImpl::formatFileArg(const CHAR* fileName, Fw::LogStringArg& fileArg) {
    const FwSizeType outputSize = std::min(static_cast<FwSizeType>(AssertFatalAdapterEventFileSize),
                                           static_cast<FwSizeType>(FW_LOG_STRING_MAX_SIZE));
    // File name argument is derived from a compiler string literal. Per the C++ standard, string literals are
    // guaranteed to be null-terminated and whose maximum length is from U16_MAX to available system memory size. Thus,
    // we choose a bound of the lowest allowed maximum literal length.
    fileArg = Fw::StringUtils::string_last_n(fileName, outputSize, std::numeric_limits<U16>::max());
}

void AssertFatalAdapterComponentImpl::reportAssert(FILE_NAME_ARG file,
                                                   FwSizeType lineNo,
                                                   FwSizeType numArgs,
                                                   FwAssertArgType arg1,
                                                   FwAssertArgType arg2,
                                                   FwAssertArgType arg3,
                                                   FwAssertArgType arg4,
                                                   FwAssertArgType arg5,
                                                   FwAssertArgType arg6) {
    // Get file arg for events: overload resolution selects the file ID or the file name form
    Fw::LogStringArg fileArg;
    AssertFatalAdapterComponentImpl::formatFileArg(file, fileArg);

    CHAR msg[Fw::StringBase::BUFFER_SIZE(FW_ASSERT_TEXT_SIZE)] = {0};
    Fw::formatAssertMessage(file, lineNo, numArgs, arg1, arg2, arg3, arg4, arg5, arg6, msg,
                            static_cast<FwSizeType>(sizeof(msg)));
    Fw::Logger::log("%s\n", msg);

    // Increment active assert counter
    this->m_assertCount++;

    // Handle the case where the ports aren't connected yet or we've surpassed the maximum cascading FW_ASSERT failures
    if (not this->isConnected_Log_OutputPort(0) || this->m_assertCount > FW_ASSERT_COUNT_MAX) {
        // assert() is a no-op when NDEBUG is defined, so this counter must be released here as it
        // is on the normal path below. Otherwise unreported asserts accumulate until the count
        // exceeds FW_ASSERT_COUNT_MAX permanently and no further assert is ever reported.
        this->m_assertCount--;
        assert(false);
        return;
    }

    switch (numArgs) {
        case NO_ARGS:
            this->log_FATAL_AF_ASSERT_0(fileArg, static_cast<U32>(lineNo));
            break;
        case ONE_ARG:
            this->log_FATAL_AF_ASSERT_1(fileArg, static_cast<U32>(lineNo), static_cast<U32>(arg1));
            break;
        case TWO_ARGS:
            this->log_FATAL_AF_ASSERT_2(fileArg, static_cast<U32>(lineNo), static_cast<U32>(arg1),
                                        static_cast<U32>(arg2));
            break;
        case THREE_ARGS:
            this->log_FATAL_AF_ASSERT_3(fileArg, static_cast<U32>(lineNo), static_cast<U32>(arg1),
                                        static_cast<U32>(arg2), static_cast<U32>(arg3));
            break;
        case FOUR_ARGS:
            this->log_FATAL_AF_ASSERT_4(fileArg, static_cast<U32>(lineNo), static_cast<U32>(arg1),
                                        static_cast<U32>(arg2), static_cast<U32>(arg3), static_cast<U32>(arg4));
            break;
        case FIVE_ARGS:
            this->log_FATAL_AF_ASSERT_5(fileArg, static_cast<U32>(lineNo), static_cast<U32>(arg1),
                                        static_cast<U32>(arg2), static_cast<U32>(arg3), static_cast<U32>(arg4),
                                        static_cast<U32>(arg5));
            break;
        case SIX_ARGS:
            this->log_FATAL_AF_ASSERT_6(fileArg, static_cast<U32>(lineNo), static_cast<U32>(arg1),
                                        static_cast<U32>(arg2), static_cast<U32>(arg3), static_cast<U32>(arg4),
                                        static_cast<U32>(arg5), static_cast<U32>(arg6));
            break;
        default:
            this->log_FATAL_AF_UNEXPECTED_ASSERT(fileArg, static_cast<U32>(lineNo), static_cast<U32>(numArgs));
            break;
    }
    // Assert processing complete, decrement active assert counter
    this->m_assertCount--;
}
}  // end namespace Svc
