// ======================================================================
// \title  Relative.hpp
// \author Canham/Bocchino
// \brief  Test relative command sequences
//
// \copyright
// Copyright (C) 2009-2018 California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
// ======================================================================

#ifndef Svc_Relative_HPP
#define Svc_Relative_HPP

#include "Svc/CmdSequencer/test/ut/MixedRelativeBase.hpp"

namespace Svc {

namespace Relative {

//! Test sequences with immediate commands followed by a marker
class CmdSequencerTester : public MixedRelativeBase::CmdSequencerTester {
  public:
    // ----------------------------------------------------------------------
    // Constructors
    // ----------------------------------------------------------------------

    //! Construct object CmdSequencerTester
    CmdSequencerTester(const SequenceFiles::File::Format::t a_format =
                           SequenceFiles::File::Format::F_PRIME  //!< The file format to use
    );

  public:
    // ----------------------------------------------------------------------
    // Tests
    // ----------------------------------------------------------------------

    //! Run an automatic sequence by command
    void AutoByCommand();

    //! Validate a sequence file
    void Validate();

    //! Reject CS_STEP while the stepped record waits for its time tag
    void StepWhileRecordPending();

    //! Ignore a command response that does not answer the dispatched command
    void StaleCommandResponse();

    //! Fail the sequence when the dispatcher rejects a record that is not a decodable command packet
    void MalformedCommandResponse(const bool truncated  //!< Record ends before the opcode; otherwise wrong packet type
    );

    //! Cancel the sequence when the time base changes under a pending time tag
    void TimeBaseChangeWhileRecordPending();

    //! Cancel the sequence when the time base changes under a running command timeout
    void TimeBaseChangeWhileCommandRunning();

    //! Cancel the sequence on the next schedIn call when the time base changes between commands
    void TimeBaseChangeBetweenCommands();

    //! Answer a blocking CS_RUN with an error when the time base change cancels the sequence
    void TimeBaseChangeWhileBlocking();

    //! Ignore a second response to a stepped command in manual mode
    void DuplicateResponseInManualMode();

    //! Ignore responses while a record stepped over an unanswered command waits for its time tag
    void ResponseWhileSteppedRecordPending();

  private:
    // ----------------------------------------------------------------------
    // Private helper methods
    // ----------------------------------------------------------------------

    //! Start an automatic sequence of relative records; the first record arms the command timer
    void runRelativeSequence(SequenceFiles::File& file  //!< The sequence file
    );

    //! Advance the clock to the pending time tag and check that record 0 is dispatched
    void dispatchFirstRecord();

    //! Check that the sequence was canceled for a time base change and nothing was dispatched
    void assertCanceledForTimeBase(const char* const fileName,  //!< The file name
                                   const TimeBase newTimeBase   //!< The time base the clock changed to
    );

    //! Execute sequence commands for an automatic sequence
    void executeCommandsAuto(const char* const fileName,  //!< The file name
                             const U32 numCommands,       //!< The number of commands in the sequence
                             const U32 bound,             //!< The number of commands to run
                             const CmdExecMode::t mode    //!< The mode
    );
};

}  // namespace Relative

}  // namespace Svc

#endif
