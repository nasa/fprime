// ======================================================================
// \title  RecordSizeFile.hpp
// \brief  RecordSizeFile interface
//
// \copyright
// Copyright (C) 2026 California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
// ======================================================================

#ifndef Svc_SequenceFiles_RecordSizeFile_HPP
#define Svc_SequenceFiles_RecordSizeFile_HPP

#include "Svc/CmdSequencer/CmdSequencerImpl.hpp"
#include "Svc/CmdSequencer/test/ut/SequenceFiles/File.hpp"

namespace Svc {

namespace SequenceFiles {

//! A file with one record whose command buffer has the given size
class RecordSizeFile : public File {
  public:
    //! Construct a RecordSizeFile
    RecordSizeFile(const U32 a_recordSize,   //!< The size of the command buffer
                   const Format::t a_format  //!< The file format
    );

  public:
    //! Serialize the file in F Prime format
    void serializeFPrime(Fw::LinearBufferBase& buffer  //!< The buffer
    );

  public:
    //! The size of the command buffer
    const U32 recordSize;
};

}  // namespace SequenceFiles

}  // namespace Svc

#endif
