// ======================================================================
// \title  TestState.hpp
// \author Rob Bocchino
// \brief  Test state for testing DpWriter
//
// \copyright
// Copyright (C) 2024 California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government sponsorship
// acknowledged.
// ======================================================================

#ifndef Svc_TestState_HPP
#define Svc_TestState_HPP

#include "Svc/DpWriter/test/ut/DpWriterTester.hpp"

#define TEST_STATE_DEF_RULE(GROUP_NAME, RULE_NAME)          \
    bool precondition__##GROUP_NAME##__##RULE_NAME() const; \
    void action__##GROUP_NAME##__##RULE_NAME();

namespace Svc {

class TestState : public DpWriterTester {
  public:
    // ----------------------------------------------------------------------
    // Rule definitions
    // ----------------------------------------------------------------------

    TEST_STATE_DEF_RULE(BufferSendIn, BufferTooSmallForData)
    TEST_STATE_DEF_RULE(BufferSendIn, BufferTooSmallForPacket)
    TEST_STATE_DEF_RULE(BufferSendIn, FileOpenError)
    TEST_STATE_DEF_RULE(BufferSendIn, FileShortWriteError)
    TEST_STATE_DEF_RULE(BufferSendIn, FileWriteError)
    TEST_STATE_DEF_RULE(BufferSendIn, InvalidBuffer)
    TEST_STATE_DEF_RULE(BufferSendIn, InvalidHeader)
    TEST_STATE_DEF_RULE(BufferSendIn, InvalidHeaderHash)
    TEST_STATE_DEF_RULE(BufferSendIn, OK)
    TEST_STATE_DEF_RULE(BufferSendIn, OKProcShrink)
    TEST_STATE_DEF_RULE(CLEAR_EVENT_THROTTLE, OK)
    TEST_STATE_DEF_RULE(FileOpenStatus, Error)
    TEST_STATE_DEF_RULE(FileOpenStatus, OK)
    TEST_STATE_DEF_RULE(FileWriteStatus, Error)
    TEST_STATE_DEF_RULE(FileWriteStatus, OK)
    TEST_STATE_DEF_RULE(ProcOverride, State)
    TEST_STATE_DEF_RULE(ProcOverride, MaskOK)
    TEST_STATE_DEF_RULE(ProcOverride, MaskInvalid)
    TEST_STATE_DEF_RULE(ProcOverride, Add)
    TEST_STATE_DEF_RULE(ProcOverride, Remove)
    TEST_STATE_DEF_RULE(SchedIn, OK)

  public:
    // ----------------------------------------------------------------------
    // Non-rule tests
    // ----------------------------------------------------------------------

    //! Test the FileNameFormatError event and its throttle
    void testFileNameFormatError();

    //! Test that short writes of boundary sizes emit FileWriteError and remove the incomplete file
    void testFileShortWriteError();

    //! Test that a failed removeFile during write cleanup still completes write-error handling cleanly
    void testFileWriteErrorRemoveFailure();

    //! Send a valid buffer whose file write fails with the current stub write status, then check the
    //! error handling and update the model
    void sendBufferWithWriteFailure(
        Fw::Buffer buffer,           //!< The buffer to send
        FwSizeType writeSizeResult,  //!< Bytes written reported by Os::File::write
        Os::FileSystem::Status removeStatus =
            Os::FileSystem::Status::OP_OK  //!< Status returned by Os::FileSystem::removeFile
    );

    //! Test that all fused routing ports preserve the input port index
    void testRoutingPorts();

  public:
    // ----------------------------------------------------------------------
    // Test steering
    // ----------------------------------------------------------------------

    //! Check the response and ProcOverrideMaskSet event of an accepted mask command, then update the model
    void checkProcOverrideMaskAccepted(FwOpcodeType opCode,                       //!< The expected opcode
                                       U32 cmdSeq,                                //!< The command sequence number
                                       Fw::DpCfg::ProcType::SerialType procTypes  //!< The expected new mask
    );

    //! Steer the next ProcOverride::State rule to request a specific state
    void setNextProcOverrideState(Fw::Enabled::T state  //!< The override state to request
    ) {
        this->abstractState.m_nextProcOverrideStateOpt = state;
    }

    //! Steer the next ProcOverride::MaskOK or MaskInvalid rule to request a specific mask
    void setNextProcOverrideMask(Fw::DpCfg::ProcType::SerialType procTypes  //!< The override mask to request
    ) {
        this->abstractState.m_nextProcOverrideMaskOpt = procTypes;
    }

    //! Steer the next ProcOverride::Add or Remove rule to request a specific processing type
    void setNextProcType(Fw::DpCfg::ProcType::T procType  //!< The processing type to request
    ) {
        this->abstractState.m_nextProcTypeOpt = procType;
    }
};

}  // namespace Svc

#endif
