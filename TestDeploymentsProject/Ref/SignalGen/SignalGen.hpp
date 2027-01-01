// ======================================================================
// \title  SignalGen.hpp
// \author bocchino
// \brief  hpp file for SequenceFileLoader component implementation class
//
// \copyright
// Copyright (C) 2009-2016 California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================

#ifndef Svc_SignalGen_HPP
#define Svc_SignalGen_HPP

#include <Fw/Types/ByteArray.hpp>
#include <Fw/Types/ConstByteArray.hpp>
#include <Os/File.hpp>
#include <Os/ValidateFile.hpp>
#include <Ref/SignalGen/SignalGenComponentAc.hpp>
#include <cmath>

namespace Ref {

class SignalGen final : public SignalGenComponentBase {
  private:
    void schedIn_handler(FwIndexType portNum, /*!< The port number*/
                         U32 context          /*!< The call order*/
                         ) final;

    void Settings_cmdHandler(FwOpcodeType opCode, /*!< The opcode*/
                             U32 cmdSeq,          /*!< The command sequence number*/
                             U32 Frequency,
                             F32 Amplitude,
                             F32 Phase,
                             const Ref::SignalType& SigType) final;

    void Toggle_cmdHandler(FwOpcodeType opCode, /*!< The opcode*/
                           U32 cmdSeq           /*!< The command sequence number*/
                           ) final;

    void Skip_cmdHandler(FwOpcodeType opCode, /*!< The opcode*/
                         U32 cmdSeq           /*!< The command sequence number*/
                         ) final;

    //! Handler implementation for command Dp
    //!
    //! Signal Generator Settings
    void Dp_cmdHandler(FwOpcodeType opCode,  //!< The opcode
                       U32 cmdSeq,           //!< The command sequence number
                       const Ref::SignalGen_DpReqType& reqType,
                       U32 records,
                       U32 priority) final;

    // ----------------------------------------------------------------------
    // Handler implementations for data products
    // ----------------------------------------------------------------------

    //! Receive a container of type DataContainer
    void dpRecv_DataContainer_handler(DpContainer& container,  //!< The container
                                      Fw::Success::T status    //!< The container status
                                      ) final;

  public:
    //! Construct a SignalGen
    SignalGen(const char* compName  //!< The component name
    );

    //! Destroy a SignalGen
    ~SignalGen();

  private:
    // Generate the next sample internal helper
    F32 generateSample(U32 ticks);

    // DP cleanup helper
    void cleanupAndSendDp();

    //! Sample frequency assumed by the waveform computation: one sample is produced per schedIn call
    static constexpr U32 DEFAULT_SAMPLE_FREQUENCY_HZ = 25;

    // Member variables
    U32 sampleFrequencyHz;  //!< Assumed schedIn rate in Hz
    //! SINE waveform frequency in Hz when schedIn runs at sampleFrequencyHz; otherwise the produced frequency is
    //! signalFrequencyHz x schedIn rate / sampleFrequencyHz. Valid range 1 to sampleFrequencyHz / 2. TRIANGLE
    //! repeats every half period, SQUARE uses a whole number of samples per period and NOISE does not use it
    U32 signalFrequencyHz;
    F32 signalAmplitude;
    F32 signalPhase;  //!< Phase offset as a fraction of a cycle, applied to the SINE waveform only
    U32 ticks;
    SignalType sigType;
    SignalSet sigHistory;
    SignalPairSet sigPairHistory;
    bool running;
    bool skipOne;
    DpContainer m_dpContainer;
    bool m_dpInProgress;            //!< flag to indicate data products are being generated
    bool m_dpRequested;             //!< flag to indicate an asynchronous container request is outstanding
    U32 m_numDps;                   //!< number of DPs to store
    U32 m_currDp;                   //!< current DP number
    U32 m_dpBytes;                  //!< currently serialized records
    FwDpPriorityType m_dpPriority;  //!< stored priority for current DP
};
}  // namespace Ref
#endif
