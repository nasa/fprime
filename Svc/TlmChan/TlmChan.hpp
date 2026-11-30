/**
 * \file
 * \author T. Canham
 * \brief Component that stores telemetry channel values
 *
 * \copyright
 * Copyright 2009-2015, by the California Institute of Technology.
 * ALL RIGHTS RESERVED.  United States Government Sponsorship
 * acknowledged.
 * <br /><br />
 */

#ifndef TELEMCHANIMPL_HPP_
#define TELEMCHANIMPL_HPP_

#include <Fw/DataStructures/RedBlackTreeMap.hpp>
#include <Fw/Tlm/TlmPacket.hpp>
#include <Svc/TlmChan/TlmChanComponentAc.hpp>
#include <config/TlmChanImplCfg.hpp>

namespace Svc {

struct TlmValue {
    Fw::Time lastUpdate;   //!< last updated time
    Fw::TlmBuffer buffer;  //!< buffer to store serialized telemetry
    bool updated;          //!< set whenever a value has been written. Used to skip if writing out values for downlinking
};

class TlmChan final : public TlmChanComponentBase {
    friend class TlmChanTester;

  public:
    TlmChan(const char* compName);
    ~TlmChan() override = default;

  private:
    // Port functions
    void TlmRecv_handler(FwIndexType portNum, FwChanIdType id, Fw::Time& timeTag, Fw::TlmBuffer& val);
    Fw::TlmValid TlmGet_handler(FwIndexType portNum, FwChanIdType id, Fw::Time& timeTag, Fw::TlmBuffer& val);
    void Run_handler(FwIndexType portNum, U32 context);
    //! Handler implementation for pingIn
    //!
    void pingIn_handler(const FwIndexType portNum, /*!< The port number*/
                        U32 key                    /*!< Value to return to pinger*/
    );
    enum class ActiveBuffer : U8 { Buffer_0 = 0, Buffer_1 = 1 };

    // Key: telemetry id
    Fw::RedBlackTreeMap<FwChanIdType, TlmValue, TLMCHAN_MAX_ENTRIES> m_tlmEntries[2];

    U32 m_procCapCount;  // !< per-epoch processing guard for Run_handler

    ActiveBuffer m_activeBuffer;  // !< which buffer is active for storing telemetry
};

}  // namespace Svc

#endif /* TELEMCHANIMPL_HPP_ */
