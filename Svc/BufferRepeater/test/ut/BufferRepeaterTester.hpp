// ======================================================================
// \title  BufferRepeater/test/ut/Tester.hpp
// \author lestarch
// \brief  hpp file for GenericRepeater test harness implementation class
//
// \copyright
// Copyright 2009-2015, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================

#ifndef TESTER_HPP
#define TESTER_HPP

#include "BufferRepeaterGTestBase.hpp"
#include "Svc/BufferRepeater/BufferRepeater.hpp"

namespace Svc {

class BufferRepeaterTester : public BufferRepeaterGTestBase {
    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

  public:
    //! Construct object BufferRepeaterTester
    //!
    BufferRepeaterTester();

    //! Destroy object BufferRepeaterTester
    //!
    ~BufferRepeaterTester();

  public:
    // ----------------------------------------------------------------------
    // Tests
    // ----------------------------------------------------------------------

    //! Test the repeating capability of the buffer
    //!
    void testRepeater();

    //! Test the repeating capability of the buffer
    //!
    void testFailure(BufferRepeater::BufferRepeaterFailureOption failure_option);

    //! Test that allocations one byte smaller than the incoming buffer are rejected and returned
    //!
    void testUndersizedAllocation();

    //! Test that a zero-size buffer is dropped and returned without any allocation request
    //!
    void testEmptyBuffer(BufferRepeater::BufferRepeaterFailureOption failure_option, bool null_data);

    //! Test that the zero-size buffer warning is throttled while every buffer is still returned
    //!
    void testEmptyBufferThrottle();

    //! Test a failure response one past the last valid option
    //!
    void testResponsePastLimit();

  private:
    // ----------------------------------------------------------------------
    // Handlers for serial from ports
    // ----------------------------------------------------------------------

    //! Handler for from_allocate
    //!
    Fw::Buffer from_allocate_handler(const FwIndexType portNum, /*!< The port number*/
                                     FwSizeType size);

    //! Handler for from_deallocate
    //!
    void from_deallocate_handler(const FwIndexType portNum, /*!< The port number*/
                                 Fw::Buffer& fwBuffer);

    //! Handler for from_portOut
    //!
    void from_portOut_handler(const FwIndexType portNum, /*!< The port number*/
                              Fw::Buffer& fwBuffer);

  private:
    // ----------------------------------------------------------------------
    // Helper methods
    // ----------------------------------------------------------------------

    //! Connect ports
    //!
    void connectPorts();

    //! Initialize components
    //!
    void initComponents();

  private:
    // ----------------------------------------------------------------------
    // Variables
    // ----------------------------------------------------------------------

    //! The component under test
    //!
    BufferRepeater component;
    History<U64> m_port_index_history;
    Fw::Buffer m_initial_buffer;
    bool m_failure;
    //! Bytes by which each allocation falls short of the request
    FwSizeType m_allocation_shortfall;
};

}  // end namespace Svc

#endif
