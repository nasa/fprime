// ======================================================================
// \title  DpWriterTester.cpp
// \author bocchino
// \brief  cpp file for DpWriter component test harness implementation class
// ======================================================================

#include "DpWriterTester.hpp"
#include <cstring>
namespace Svc {

//! One instance serves all testers: several exist at once (see Rules/Testers.cpp) and only one interceptor may be
//! installed at a time.
DpWriterTestFile DpWriterTestFile::data;
DpWriterTestFileSystem DpWriterTestFileSystem::data;

Os::File::Status DpWriterTestFile::open(Os::FileInterface& /*real*/,
                                        const char* /*path*/,
                                        Mode mode,
                                        OverwriteType overwrite) {
    // Removal on write failure is safe only if open refuses an existing file
    EXPECT_EQ(mode, OPEN_CREATE);
    EXPECT_EQ(overwrite, NO_OVERWRITE);
    this->pointer = 0;
    this->isOpen = (this->openStatus == Os::File::Status::OP_OK);
    return this->openStatus;
}

void DpWriterTestFile::close(Os::FileInterface& /*real*/) {
    this->isOpen = false;
}

Os::File::Status DpWriterTestFile::write(Os::FileInterface& /*real*/,
                                         const U8* buffer,
                                         FwSizeType& size,
                                         WaitType /*wait*/) {
    if (this->writeResult != nullptr) {
        FW_ASSERT(this->pointer <= this->writeResultSize);
        size = FW_MIN(size, this->writeResultSize - this->pointer);
        (void)::memcpy(this->writeResult + this->pointer, buffer, static_cast<size_t>(size));
        this->pointer += size;
    } else {
        size = this->writeSizeResult;
    }
    return this->writeStatus;
}

Os::FileSystem::Status DpWriterTestFileSystem::_removeFile(Os::FileSystemInterface& /*real*/, const char* path) {
    this->removeCount++;
    this->lastRemovedPath = path;
    this->fileWasOpenOnRemove = DpWriterTestFile::data.isOpen;
    return this->removeStatus;
}

void DpWriterTestFileSystem::reset() {
    this->removeCount = 0;
    this->lastRemovedPath = "";
    this->fileWasOpenOnRemove = false;
    this->removeStatus = Os::FileSystem::Status::OP_OK;
}

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

DpWriterTester ::DpWriterTester()
    : DpWriterGTestBase("DpWriterTester", DpWriterTester::MAX_HISTORY_SIZE), component("DpWriter") {
    this->initComponents();
    this->connectPorts();
    DpWriterTestFile::data.isOpen = false;
    DpWriterTestFile::data.openStatus = Os::File::OP_OK;
    DpWriterTestFile::data.writeStatus = Os::File::OP_OK;
    DpWriterTestFile::data.writeResult = this->abstractState.m_writeResultData;
    DpWriterTestFile::data.writeResultSize = sizeof(this->abstractState.m_writeResultData);
    DpWriterTestFile::data.pointer = 0;
    DpWriterTestFileSystem::data.reset();
}

DpWriterTester ::~DpWriterTester() {
    this->component.deinit();
}

// ----------------------------------------------------------------------
// Handlers for typed from ports
// ----------------------------------------------------------------------

void DpWriterTester::from_procBufferSendOut_handler(FwIndexType portNum, Fw::Buffer& buffer) {
    this->pushFromPortEntry_procBufferSendOut(buffer);
    this->abstractState.m_procTypes =
        static_cast<Fw::DpCfg::ProcType::SerialType>(this->abstractState.m_procTypes | (1 << portNum));

    if (this->abstractState.m_procShrinkDataSizeOpt.has_value()) {
        // Update the data size in the container
        const FwSizeType newSize = this->abstractState.m_procShrinkDataSizeOpt.value();
        Fw::DpContainer c(0, buffer);
        c.deserializeHeader();
        c.setDataSize(newSize);
        c.serializeHeader();
    }
}

void DpWriterTester::from_dpWrittenOut_handler(FwIndexType portNum,
                                               const Fw::StringBase& fileName,
                                               FwDpPriorityType priority,
                                               FwSizeType fileSize) {
    this->abstractState.m_dpWrittenOutPortNumOpt = Fw::Optional<FwIndexType>(portNum);
    this->pushFromPortEntry_dpWrittenOut(fileName, priority, fileSize);
}

void DpWriterTester::from_deallocBufferSendOut_handler(FwIndexType portNum, Fw::Buffer& buffer) {
    this->abstractState.m_deallocBufferSendOutPortNumOpt = Fw::Optional<FwIndexType>(portNum);
    this->pushFromPortEntry_deallocBufferSendOut(buffer);
}

// ----------------------------------------------------------------------
// Public member functions
// ----------------------------------------------------------------------

void DpWriterTester::printEvents() {
    this->printTextLogHistory(stdout);
}

// ----------------------------------------------------------------------
// Protected helper functions
// ----------------------------------------------------------------------

Os::File::Status DpWriterTester::pickOsFileError() {
    U32 u32Status = STest::Pick::lowerUpper(Os::File::OP_OK + 1, Os::File::MAX_STATUS - 1);
    return static_cast<Os::File::Status>(u32Status);
}

#define TESTER_CHECK_CHANNEL(NAME)                                           \
    {                                                                        \
        const auto changeStatus = this->abstractState.m_##NAME.updatePrev(); \
        if (changeStatus == TestUtils::OnChangeStatus::CHANGED) {            \
            ASSERT_TLM_##NAME##_SIZE(1);                                     \
            ASSERT_TLM_##NAME(0, this->abstractState.m_##NAME.value);        \
        } else {                                                             \
            ASSERT_TLM_##NAME##_SIZE(0);                                     \
        }                                                                    \
    }

void DpWriterTester::constructDpFileName(FwDpIdType id, const Fw::Time& timeTag, Fw::StringBase& fileName) {
    fileName.format(DP_FILENAME_FORMAT, this->component.m_dpFileNamePrefix.toChar(), id, timeTag.getSeconds(),
                    timeTag.getUSeconds());
}

void DpWriterTester::checkProcTypes(const Fw::DpContainer& container) {
    // The header must record the requested processing types with the override applied
    const Fw::DpCfg::ProcType::SerialType expectedProcTypes =
        this->abstractState.applyProcOverride(this->abstractState.m_requestedProcTypes);
    ASSERT_EQ(container.getProcTypes(), expectedProcTypes);
    // Exactly the recorded processing ports must have been invoked
    U32 expectedNumProcTypes = 0;
    for (FwIndexType i = 0; i < DpWriterNumProcPorts; i++) {
        if ((expectedProcTypes & (1U << i)) != 0) {
            ++expectedNumProcTypes;
        }
    }
    ASSERT_from_procBufferSendOut_SIZE(expectedNumProcTypes);
    ASSERT_EQ(container.getProcTypes(), this->abstractState.m_procTypes);
    // The header hash must cover the recorded processing types
    Utils::HashBuffer storedHash;
    Utils::HashBuffer computedHash;
    ASSERT_EQ(Fw::Success::SUCCESS, container.checkHeaderHash(storedHash, computedHash));
}

void DpWriterTester::checkTelemetry() {
    TESTER_CHECK_CHANNEL(NumBuffersReceived);
    TESTER_CHECK_CHANNEL(NumBytesWritten);
    TESTER_CHECK_CHANNEL(NumSuccessfulWrites);
    TESTER_CHECK_CHANNEL(NumFailedWrites);
    TESTER_CHECK_CHANNEL(NumErrors);
    TESTER_CHECK_CHANNEL(ProcOverrideState);
    TESTER_CHECK_CHANNEL(ProcOverrideMask);
}

void DpWriterTester::doDispatch() {
    this->component.doDispatch();
}

FwIndexType DpWriterTester::getBufferTooSmallForDataThrottleCount() {
    return this->component.DpWriterComponentBase::m_BufferTooSmallForDataThrottle;
}

FwIndexType DpWriterTester::getBufferTooSmallForPacketThrottleCount() {
    return this->component.DpWriterComponentBase::m_BufferTooSmallForPacketThrottle;
}

FwIndexType DpWriterTester::getFileOpenErrorThrottleCount() {
    return this->component.DpWriterComponentBase::m_FileOpenErrorThrottle;
}

FwIndexType DpWriterTester::getFileWriteErrorThrottleCount() {
    return this->component.DpWriterComponentBase::m_FileWriteErrorThrottle;
}

FwIndexType DpWriterTester::getInvalidBufferThrottleCount() {
    return this->component.DpWriterComponentBase::m_InvalidBufferThrottle;
}

FwIndexType DpWriterTester::getInvalidHeaderHashThrottleCount() {
    return this->component.DpWriterComponentBase::m_InvalidHeaderHashThrottle;
}

FwIndexType DpWriterTester::getInvalidHeaderThrottleCount() {
    return this->component.DpWriterComponentBase::m_InvalidHeaderThrottle;
}

}  // namespace Svc
