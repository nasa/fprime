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

    //! Cancel the sequence when a relative delay overflows the seconds of the current time
    void DelayOverflow();

    //! Send one error response to a BLOCK run whose first relative delay overflows
    void DelayOverflowBlock();

    //! Cancel the sequence when the microseconds of a relative delay carry out of the seconds
    void DelayOverflowCarry();

    //! Cancel a sequence run through the seqRunIn port when its relative delay overflows
    void DelayOverflowByPort();

    //! Cancel a sequence in MANUAL step mode when the relative delay of a stepped record overflows
    void DelayOverflowManual();

    //! Arm the command timer when a relative delay ends at the largest representable time
    void DelayAtLimit();

  private:
    // ----------------------------------------------------------------------
    // Private helper methods
    // ----------------------------------------------------------------------

    //! Execute sequence commands for an automatic sequence
    void executeCommandsAuto(const char* const fileName,  //!< The file name
                             const U32 numCommands,       //!< The number of commands in the sequence
                             const U32 bound,             //!< The number of commands to run
                             const CmdExecMode::t mode    //!< The mode
    );

    //! Assert that the run of a sequence was cancelled at record 0 for an overflowing delay
    void assertDelayOverflow(const char* const fileName  //!< The file name
    );

    //! Assert that a sequence was cancelled at record 0 without sending a command
    void assertDelayOverflowCancel(const char* const fileName  //!< The file name
    );
};

}  // namespace Relative

}  // namespace Svc

#endif
