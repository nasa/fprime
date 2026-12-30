// ======================================================================
// \title  DpWriterTester.hpp
// \author bocchino
// \brief  hpp file for DpWriter component test harness implementation class
// ======================================================================

#ifndef Svc_DpWriterTester_HPP
#define Svc_DpWriterTester_HPP

#include "Os/FileSystem.hpp"
#include "Os/test/ut/interceptors/FileSystemTestInterceptor.hpp"
#include "Os/test/ut/interceptors/FileTestInterceptor.hpp"
#include "Svc/DpWriter/DpWriter.hpp"
#include "Svc/DpWriter/DpWriterGTestBase.hpp"
#include "Svc/DpWriter/test/ut/AbstractState.hpp"

namespace Svc {

//! Replaces the Os::File calls DpWriter makes (open, write, close) with injectable results; never calls `real`
class DpWriterTestFile : public Os::Test::FileTestInterceptor {
  public:
    Status open(Os::FileInterface& real, const char* path, Mode mode, OverwriteType overwrite) override;
    void close(Os::FileInterface& real) override;
    Status write(Os::FileInterface& real, const U8* buffer, FwSizeType& size, WaitType wait) override;

    //! The one instance, installed for the whole test program
    static DpWriterTestFile data;

    //! Whether the intercepted file is currently open
    bool isOpen = false;
    //! File pointer
    FwSizeType pointer = 0;
    //! Status to return from open
    Os::File::Status openStatus = Os::File::Status::OP_OK;
    //! Status to return from write
    Os::File::Status writeStatus = Os::File::Status::OP_OK;
    //! Buffer filled by write calls; when null, write reports writeSizeResult bytes written
    U8* writeResult = nullptr;
    //! Size of the writeResult buffer
    FwSizeType writeResultSize = 0;
    //! Size reported by write when writeResult is null
    FwSizeType writeSizeResult = 0;
};

//! Intercepts Os::FileSystem::removeFile calls so unit tests record removals without touching disk
class DpWriterTestFileSystem : public Os::Test::FileSystemTestInterceptor {
  public:
    Status _removeFile(Os::FileSystemInterface& real, const char* path) override;

    //! Reset recorded removal state
    void reset();

    //! The one instance, installed for the whole test program
    static DpWriterTestFileSystem data;

    //! Number of removeFile calls observed since last reset
    FwSizeType removeCount = 0;
    //! Path passed to the most recent removeFile call
    Fw::FileNameString lastRemovedPath;
    //! Whether DpWriterTestFile::data.isOpen was true when removeFile ran
    bool fileWasOpenOnRemove = false;
    //! Status to return from removeFile
    Os::FileSystem::Status removeStatus = Os::FileSystem::Status::OP_OK;
};

class DpWriterTester : public DpWriterGTestBase {
  public:
    // ----------------------------------------------------------------------
    // Constants
    // ----------------------------------------------------------------------

    // Maximum size of histories storing events, telemetry, and port outputs
    static const U32 MAX_HISTORY_SIZE = 10;

    // Instance ID supplied to the component instance under test
    static const FwEnumStoreType TEST_INSTANCE_ID = 0;

    // Queue depth supplied to the component instance under test
    static const FwSizeType TEST_INSTANCE_QUEUE_DEPTH = 10;

  public:
    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

    //! Construct object DpWriterTester
    DpWriterTester();

    //! Destroy object DpWriterTester
    ~DpWriterTester();

  private:
    // ----------------------------------------------------------------------
    // Handlers for typed from ports
    // ----------------------------------------------------------------------

    //! Handler implementation for procBufferSendOut
    void from_procBufferSendOut_handler(FwIndexType portNum,  //!< The port number
                                        Fw::Buffer& fwBuffer  //!< The buffer
                                        ) final;

    //! Handler implementation for dpWrittenOut
    void from_dpWrittenOut_handler(FwIndexType portNum,             //!< The port number
                                   const Fw::StringBase& fileName,  //!< The file name
                                   FwDpPriorityType priority,       //!< The priority
                                   FwSizeType fileSize              //!< The file size
                                   ) final;

    //! Handler implementation for deallocBufferSendOut
    void from_deallocBufferSendOut_handler(FwIndexType portNum,  //!< The port number
                                           Fw::Buffer& buffer    //!< The buffer
                                           ) final;

  public:
    // ----------------------------------------------------------------------
    // Public member functions
    // ----------------------------------------------------------------------

    //! Print events
    void printEvents();

  protected:
    // ----------------------------------------------------------------------
    // Protected helper functions
    // ----------------------------------------------------------------------

    //! Pick an Os status other than OP_OK
    //! \return The status
    static Os::File::Status pickOsFileError();

    //! Construct a DP file name
    void constructDpFileName(FwDpIdType id,            //!< The container ID (input)
                             const Fw::Time& timeTag,  //!< The time tag (input)
                             Fw::StringBase& fileName  //!< The file name (output)
    );

    //! Check processing types
    void checkProcTypes(const Fw::DpContainer& container  //!< The container
    );

    //! Check telemetry
    void checkTelemetry();

  private:
    // ----------------------------------------------------------------------
    // Private helper functions
    // ----------------------------------------------------------------------

    //! Connect ports
    void connectPorts();

    //! Initialize components
    void initComponents();

  protected:
    // ----------------------------------------------------------------------
    // Member variables
    // ----------------------------------------------------------------------

    //! The abstract state for testing
    AbstractState abstractState;

    //! The component under test
    DpWriter component;

  public:
    // ----------------------------------------------------------------------
    // Accessor methods for protected/private members
    // ----------------------------------------------------------------------

    //! Dispatch a message
    void doDispatch();

    //! Get the EVENTID_INVALIDBUFFER_THROTTLE value
    static FwSizeType getInvalidBufferThrottle() { return DpWriterComponentBase::EVENTID_INVALIDBUFFER_THROTTLE; }

    //! Get the EVENTID_BUFFERTOOSMALLFORPACKET_THROTTLE value
    static FwSizeType getBufferTooSmallForPacketThrottle() {
        return DpWriterComponentBase::EVENTID_BUFFERTOOSMALLFORPACKET_THROTTLE;
    }

    //! Get the EVENTID_INVALIDHEADERHASH_THROTTLE value
    static FwSizeType getInvalidHeaderHashThrottle() {
        return DpWriterComponentBase::EVENTID_INVALIDHEADERHASH_THROTTLE;
    }

    //! Get the EVENTID_INVALIDHEADER_THROTTLE value
    static FwSizeType getInvalidHeaderThrottle() { return DpWriterComponentBase::EVENTID_INVALIDHEADER_THROTTLE; }

    //! Get the EVENTID_FILENAMEFORMATERROR_THROTTLE value
    static FwSizeType getFileNameFormatErrorThrottle() {
        return DpWriterComponentBase::EVENTID_FILENAMEFORMATERROR_THROTTLE;
    }

    //! Get the EVENTID_FILEOPENERROR_THROTTLE value
    static FwSizeType getFileOpenErrorThrottle() { return DpWriterComponentBase::EVENTID_FILEOPENERROR_THROTTLE; }

    //! Get the EVENTID_FILEWRITEERROR_THROTTLE value
    static FwSizeType getFileWriteErrorThrottle() { return DpWriterComponentBase::EVENTID_FILEWRITEERROR_THROTTLE; }

    //! Get the OPCODE_CLEAR_EVENT_THROTTLE value
    static FwOpcodeType getOpCodeClearEventThrottle() { return DpWriterComponentBase::OPCODE_CLEAR_EVENT_THROTTLE; }

    //! Get the OPCODE_SET_PROC_OVERRIDE_STATE value
    static FwOpcodeType getOpCodeSetProcOverrideState() {
        return DpWriterComponentBase::OPCODE_SET_PROC_OVERRIDE_STATE;
    }

    //! Get the OPCODE_ADD_PROC_OVERRIDE value
    static FwOpcodeType getOpCodeAddProcOverride() { return DpWriterComponentBase::OPCODE_ADD_PROC_OVERRIDE; }

    //! Get the OPCODE_REMOVE_PROC_OVERRIDE value
    static FwOpcodeType getOpCodeRemoveProcOverride() { return DpWriterComponentBase::OPCODE_REMOVE_PROC_OVERRIDE; }

    //! Get the OPCODE_SET_PROC_OVERRIDE_MASK value
    static FwOpcodeType getOpCodeSetProcOverrideMask() { return DpWriterComponentBase::OPCODE_SET_PROC_OVERRIDE_MASK; }

    //! Get the m_BufferTooSmallForDataThrottle value
    FwIndexType getBufferTooSmallForDataThrottleCount();

    //! Get the m_BufferTooSmallForPacketThrottle value
    FwIndexType getBufferTooSmallForPacketThrottleCount();

    //! Get the m_FileOpenErrorThrottle value
    FwIndexType getFileOpenErrorThrottleCount();

    //! Get the m_FileWriteErrorThrottle value
    FwIndexType getFileWriteErrorThrottleCount();

    //! Get the m_InvalidBufferThrottle value
    FwIndexType getInvalidBufferThrottleCount();

    //! Get the m_InvalidHeaderHashThrottle value
    FwIndexType getInvalidHeaderHashThrottleCount();

    //! Get the m_InvalidHeaderThrottle value
    FwIndexType getInvalidHeaderThrottleCount();
};

}  // namespace Svc

#endif
