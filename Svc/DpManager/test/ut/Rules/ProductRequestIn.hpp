// ======================================================================
// \title  ProductRequestIn.hpp
// \author Rob Bocchino
// \brief  ProductRequestIn class interface
//
// \copyright
// Copyright (C) 2023 California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government sponsorship
// acknowledged.
// ======================================================================

#ifndef Svc_ProductRequestIn_HPP
#define Svc_ProductRequestIn_HPP

#include "Svc/DpManager/test/ut/Rules/Rules.hpp"
#include "Svc/DpManager/test/ut/TestState/TestState.hpp"

namespace Svc {

namespace ProductRequestIn {

class Tester {
  public:
    // ----------------------------------------------------------------------
    // Tests
    // ----------------------------------------------------------------------

    //! BufferValid
    void BufferValid();

    //! BufferInvalid
    void BufferInvalid();

    //! Request the largest size that fits in a U32
    void SizeLimit();

    //! Request a size one past the largest that fits in a U32
    void SizePastLimit();

  public:
    // ----------------------------------------------------------------------
    // Rules
    // ----------------------------------------------------------------------

    //! Rule ProductRequestIn::BufferValid
    Rules::ProductRequestIn::BufferValid ruleBufferValid;

    //! Rule ProductRequestIn::BufferInvalid
    Rules::ProductRequestIn::BufferInvalid ruleBufferInvalid;

  public:
    // ----------------------------------------------------------------------
    // Public member variables
    // ----------------------------------------------------------------------

    //! Test state
    TestState testState;
};

}  // namespace ProductRequestIn

}  // namespace Svc

#endif
