// ======================================================================
// \title  SignalGen/test/ut/Tester.hpp
// \author mstarch
// \brief  hpp file for SignalGen test harness implementation class
//
// \copyright
// Copyright 2009-2015, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================

#ifndef TESTER_HPP
#define TESTER_HPP

#include "Ref/SignalGen/SignalGen.hpp"
#include "SignalGenGTestBase.hpp"

namespace Ref {

class SignalGenTester : public SignalGenGTestBase {
    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

  public:
    // Maximum size of histories storing events, telemetry, and port outputs
    static const U32 MAX_HISTORY_SIZE = 10;
    // Instance ID supplied to the component instance under test
    static const FwEnumStoreType TEST_INSTANCE_ID = 0;
    // Queue depth supplied to component instance under test
    static const FwSizeType TEST_INSTANCE_QUEUE_DEPTH = 10;

    //! Construct object SignalGenTester
    //!
    SignalGenTester();

    //! Destroy object SignalGenTester
    //!
    ~SignalGenTester();

  public:
    // ----------------------------------------------------------------------
    // Tests
    // ----------------------------------------------------------------------

    //! To do
    //!
    void test_start();

    //! Settings accepts frequency 1 and 12 and rejects 0 and 13 (sample frequency 25)
    void test_settings_frequency_bounds();

    //! Square and triangle waveforms produce the expected sample on every tick of a period
    void test_waveforms();

    //! Skip zeroes exactly one sample and Toggle stops the output
    void test_skip_and_toggle();

    //! Dp rejects zero records and completes a product at one and two records
    void test_dp_record_bounds();

    //! Dp reports a failed buffer request and does not start a product
    void test_dp_memory_fail();

    //! Dp asynchronous request starts on a successful response and aborts on a failed one
    void test_dp_async();

    //! Dp is refused while a product is being filled, and that product completes as commanded
    void test_dp_busy_immediate();

    //! Dp is refused while an asynchronous container request is outstanding
    void test_dp_busy_async();

    //! A container that fills early is closed with the count of records it holds
    void test_dp_record_full();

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

    //! Send Settings, dispatch it and check the command response
    void sendSettings(U32 frequency, F32 amplitude, const SignalType& type, Fw::CmdResponse expected);

    //! Send Toggle and dispatch it
    void toggle();

    //! Run one schedIn cycle and check the Output channel value
    void stepAndCheckOutput(F32 expected);

    //! Check that one product was sent holding the given record count and priority
    void checkSentProduct(U32 records, U32 priority);

    //! Send Dp, dispatch it and check the command response
    void sendDp(const SignalGen_DpReqType& reqType, U32 records, U32 priority, Fw::CmdResponse expected);

  private:
    //! Handle a data product get from the component under test
    //!
    //! By default, (1) call pushProductGetEntry; (2) do not allocate a buffer
    //! and return FAILURE. You can override this behavior, e.g., to call
    //! pushProductGetEntry, allocate a buffer and return SUCCESS.
    Fw::Success::T productGet_handler(FwDpIdType id,        //!< The container ID (input)
                                      FwSizeType dataSize,  //!< The data size of the requested buffer (input)
                                      Fw::Buffer& buffer    //!< The buffer (output)
                                      ) override;

    // ----------------------------------------------------------------------
    // Variables
    // ----------------------------------------------------------------------

    //! The component under test
    //!
    SignalGen component;

    void textLogIn(FwEventIdType id,                //!< The event ID
                   const Fw::Time& timeTag,         //!< The time
                   const Fw::LogSeverity severity,  //!< The severity
                   const Fw::TextLogString& text    //!< The event string
                   ) override;

    U8 m_dpBuff[1024];
    Fw::Buffer m_reqDpBuff;
    //! Status returned by productGet_handler
    Fw::Success m_productGetStatus = Fw::Success::SUCCESS;
};

}  // end namespace Ref

#endif
