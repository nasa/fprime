// ======================================================================
// \title  TlmPacketizerImpl.hpp
// \author tcanham
// \brief  hpp file for TlmPacketizer component implementation class
//
// \copyright
// Copyright 2009-2015, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.

#ifndef TlmPacketizer_HPP
#define TlmPacketizer_HPP

#include "Fw/Buffer/Buffer.hpp"
#include "Fw/DataStructures/Array.hpp"
#include "Fw/DataStructures/RedBlackTreeMap.hpp"
#include "Fw/Deprecate.hpp"
#include "Fw/Prm/PrmExternalTypes.hpp"
#include "Fw/Types/EnabledEnumAc.hpp"
#include "Os/Mutex.hpp"
#include "Svc/TlmPacketizer/PacketConfigEntrySerializableAc.hpp"
#include "Svc/TlmPacketizer/TlmPacketizerComponentAc.hpp"
#include "Svc/TlmPacketizer/TlmPacketizerTypes.hpp"
#include "Svc/TlmPacketizer/TlmPacketizer_SectionPacketOverridesArrayAc.hpp"
#include "Svc/TlmPacketizer/TlmPacketizer_TelemetrySendPortMapArrayAc.hpp"
#include "TlmPacketizerConfig/FppConstantsAc.hpp"
#include "TlmPacketizerConfig/FwTlmPacketizeOffsetTypeAliasAc.h"
#include "TlmPacketizerConfig/FwTlmPacketizePacketIndexTypeAliasAc.h"
#include "TlmPacketizerConfig/FwTlmPacketizePoolIndexTypeAliasAc.h"
#include "TlmPacketizerConfig/TlmPacketizerCfg.hpp"

#include <limits>

namespace Svc {

//! Constant allowing users to ignore the omit list allowing a reduction in required buckets and thus storage
constexpr Svc::TlmPacketizerPacket IGNORE_OMIT_LIST = {nullptr, 0, 0, 0};

class TlmPacketizer final : public TlmPacketizerComponentBase, public Fw::ParamExternalDelegate {
    friend class TlmPacketizerTester;

  public:
    // ----------------------------------------------------------------------
    // Construction, initialization, and destruction
    // ----------------------------------------------------------------------

    //! Construct object TlmPacketizer
    //!
    TlmPacketizer(const char* const compName /*!< The component name*/
    );

    //! Configure the packets. Must complete before the component's ports are invoked.
    //!
    //! The channel entries summed over all packets of packetList (the memberships) must not exceed
    //! MAX_PACKETIZER_MEMBERSHIPS; this is asserted, with the number needed as the first assert argument.
    //! A channel listed more than once, in one packet or in several, is written at every listing.
    void setPacketList(
        const TlmPacketizerPacketList& packetList,  // channels to packetize
        const Svc::TlmPacketizerPacket& ignoreList  // channels to ignore (i.e. no warning event if not packetized)
    );

    //! Configure the packets. startLevel is unused.
    DEPRECATED(void setPacketList(const TlmPacketizerPacketList& packetList,
                                  const Svc::TlmPacketizerPacket& ignoreList,
                                  const FwChanIdType startLevel),
               "Use setPacketList(packetList, ignoreList) instead; startLevel is unused");

    //! Destroy object TlmPacketizer
    //!
    ~TlmPacketizer();

  private:
    // ----------------------------------------------------------------------
    // Handler implementations for user-defined typed input ports
    // ----------------------------------------------------------------------

    //! Handler implementation for TlmRecv
    //!
    void TlmRecv_handler(const FwIndexType portNum, /*!< The port number*/
                         FwChanIdType id,           /*!< Telemetry Channel ID*/
                         Fw::Time& timeTag,         /*!< Time Tag*/
                         Fw::TlmBuffer& val         /*!< Buffer containing serialized telemetry value*/
                         ) override;

    //! Handler implementation for configureSectionGroupRate
    //!
    //! Input configuration port
    void configureSectionGroupRate_handler(
        FwIndexType portNum,                   //!< The port number
        const Svc::TelemetrySection& section,  //!< Section grouping
        FwChanIdType tlmGroup,                 //!< Group Identifier
        const Svc::RateLogic& rateLogic,       //!< Rate Logic
        U32 minDelta,  //!< Minimum Sched Ticks to send packets on updates when using ON_CHANGE logic
        U32 maxDelta   //!< Maximum Sched Ticks between packets to send when using EVERY_MAX logic
        ) override;

    //! Handler implementation for Run
    //!
    void Run_handler(const FwIndexType portNum, /*!< The port number*/
                     U32 context                /*!< The call order*/
                     ) override;

    //! Handler implementation for controlIn
    void controlIn_handler(FwIndexType portNum,                   //!< The port number
                           const Svc::TelemetrySection& section,  //!< Section to enable (Primary, Secondary, etc...)
                           const Fw::Enabled& enabled             //!< Enable / Disable Section
                           ) override;

    //! Handler implementation for pingIn
    //!
    void pingIn_handler(const FwIndexType portNum, /*!< The port number*/
                        U32 key                    /*!< Value to return to pinger*/
                        ) override;

    //! Handler for input port packetOverrideIn
    void packetOverrideIn_handler(FwIndexType portNum,  //!< The port number
                                  Fw::Buffer& fwBuffer  //!< Serialized PacketConfigEntry records to apply
                                  ) override;

    //! Handler for input port packetOverrideReturnIn
    void packetOverrideReturnIn_handler(FwIndexType portNum,  //!< The port number
                                        Fw::Buffer& fwBuffer  //!< packetOverrideOut mirror buffer being returned
                                        ) override;

    //! Handler for input port TlmGet
    Fw::TlmValid TlmGet_handler(FwIndexType portNum,  //!< The port number
                                FwChanIdType id,      //!< Telemetry Channel ID
                                Fw::Time& timeTag,    //!< Time Tag
                                Fw::TlmBuffer& val    //!< Buffer containing serialized telemetry value.
                                                      //!< Size set to 0 if channel not found.
                                ) override;

    //! Implementation for SET_LEVEL command handler
    //! Set telemetry send level
    void SET_LEVEL_cmdHandler(FwOpcodeType opCode,  //!< The opcode
                              U32 cmdSeq,           //!< The command sequence number
                              FwChanIdType level    //!< The I32 command argument
                              ) override;

    //! Implementation for SEND_PKT command handler
    //! Force a packet to be sent
    void SEND_PKT_cmdHandler(FwOpcodeType opCode,                  //!< The opcode
                             U32 cmdSeq,                           //!< The command sequence number
                             U32 id,                               //!< The packet ID
                             const Svc::TelemetrySection& section  //!< Section to emit packet
                             ) override;

    //! Handler implementation for command ENABLE_SECTION
    void ENABLE_SECTION_cmdHandler(FwOpcodeType opCode,                   //!< The opcode
                                   U32 cmdSeq,                            //!< The command sequence number
                                   const Svc::TelemetrySection& section,  //!< Section grouping to configure
                                   const Fw::Enabled& enable              //!< Section enabled or disabled
                                   ) override;

    //! Handler implementation for command CONFIGURE_GROUP_SEND
    //!
    //! Set the send state of a group on a section
    void CONFIGURE_GROUP_SEND_cmdHandler(FwOpcodeType opCode,                   //!< The opcode
                                         U32 cmdSeq,                            //!< The command sequence number
                                         const Svc::TelemetrySection& section,  //!< Section grouping
                                         FwChanIdType tlmGroup,                 //!< Group Identifier
                                         const Svc::TlmSendState& sendState     //!< Send state
                                         ) override;

    void CONFIGURE_GROUP_RATES_cmdHandler(
        FwOpcodeType opCode,                   //!< The opcode
        U32 cmdSeq,                            //!< The command sequence number
        const Svc::TelemetrySection& section,  //!< Section grouping
        FwChanIdType tlmGroup,                 //!< Group Identifier
        const Svc::RateLogic& rateLogic,       //!< Rate Logic
        U32 minDelta,  //!< Minimum Sched Ticks to send packets on updates when using ON_CHANGE logic
        U32 maxDelta   //!< Maximum Sched Ticks between packets to send when using EVERY_MAX logic
        ) override;

    //! Handler implementation for command GET_PACKET_CONFIG
    //!
    //! Emits the effective per-packet configuration as the PacketConfigReport event.
    void GET_PACKET_CONFIG_cmdHandler(FwOpcodeType opCode,                   //!< The opcode
                                      U32 cmdSeq,                            //!< The command sequence number
                                      const Svc::TelemetrySection& section,  //!< Section to query
                                      U32 packetId                           //!< Packet identifier
                                      ) override;

    //! Handler implementation for command OVERRIDE_PACKET_SEND
    //!
    //! Override the send state of a single packet in a section, then mirror to packetOverrideOut.
    void OVERRIDE_PACKET_SEND_cmdHandler(FwOpcodeType opCode,                   //!< The opcode
                                         U32 cmdSeq,                            //!< The command sequence number
                                         const Svc::TelemetrySection& section,  //!< Section to configure
                                         U32 packetId,                          //!< Packet identifier
                                         const Svc::TlmSendState& sendState     //!< Send state
                                         ) override;

    //! Override the rate logic and thresholds of a single packet, then mirror to packetOverrideOut.
    void OVERRIDE_PACKET_RATES_cmdHandler(
        FwOpcodeType opCode,                   //!< The opcode
        U32 cmdSeq,                            //!< The command sequence number
        const Svc::TelemetrySection& section,  //!< Section to configure
        U32 packetId,                          //!< Packet identifier
        const Svc::RateLogic& rateLogic,       //!< Rate logic
        U32 minDelta,                          //!< Minimum Sched ticks between sends when using ON_CHANGE_MIN logic
        U32 maxDelta                           //!< Maximum Sched ticks between sends when using EVERY_MAX logic
        ) override;

    //! Handler implementation for command CLEAR_PACKET_OVERRIDE
    //!
    //! Clear a single packet's per-packet override, reverting it to group-derived behavior,
    //! then mirror the cleared state to packetOverrideOut.
    void CLEAR_PACKET_OVERRIDE_cmdHandler(FwOpcodeType opCode,                   //!< The opcode
                                          U32 cmdSeq,                            //!< The command sequence number
                                          const Svc::TelemetrySection& section,  //!< Section to clear
                                          U32 packetId                           //!< Packet identifier
                                          ) override;

    // number of packets to fill
    FwChanIdType m_numPackets;
    // Array of packet buffers to send
    // Double-buffered to fill one while sending one

    struct BufferEntry {
        Fw::ComBuffer buffer;  //!< buffer for packetized channels
        Fw::Time latestTime;   //!< latest update time
        FwChanIdType id;       //!< channel id
        FwChanIdType level;    //!< channel level
        bool updated;          //!< if packet had any updates during last cycle
    };

    // buffers for filling with telemetry
    BufferEntry m_fillBuffers[MAX_PACKETIZER_PACKETS];

    struct TlmEntry {
        FwChanIdType id;                    //!< telemetry id stored in slot
        FwSizeType channelSize;             //!< max serialized size of the channel in bytes
        FwTlmPacketizePoolIndexType first;  //!< index in m_memberships of the channel's first membership
        //! number of memberships of the channel; 0 for an omitted channel. While setPacketList fills the pool it
        //! is the channel's fill cursor, and ends at the number of memberships again
        FwTlmPacketizePoolIndexType count;
        bool ignored;   //!< ignored channel id
        bool hasValue;  //!< if the entry has received a value at least once
    };

    //! One listing of a channel in a packet
    struct Membership {
        FwTlmPacketizeOffsetType offset;       //!< byte offset of the channel's value in the packet buffer
        FwTlmPacketizePacketIndexType packet;  //!< index of the packet in the packet list
    };

    Os::Mutex m_lock;  //!< used to lock access to packet buffers

    bool m_configured;  //!< indicates a table has been passed and packets configured

    struct MissingTlmChan {
        FwChanIdType id;
        bool checked;
    } m_missTlmCheck[TLMPACKETIZER_MAX_MISSING_TLM_CHECK];

    void missingChannel(FwChanIdType id);  //!< Helper to check to see if missing channel warning was sent

    TlmPacketizer_SectionEnabled m_sectionEnabled{};

    TlmPacketizer_SectionConfigs m_groupConfigs{};

    //! Per-packet overrides; GROUP_DEFAULT entries carry no policy of their own
    TlmPacketizer_SectionPacketOverrides m_packetOverrides{};

    enum UpdateFlag : U8 {
        NEVER_UPDATED = 0,  //!< Packet has never been updated (NO DATA)
        PAST = 1,           //!< Packet has been sent and has old data
        NEW = 2,            //!< Packet has been updated - use for ON_CHANGE_MIN logic
        REQUESTED = 3,      //!< Packet has been requested - bypass all rate and enabled checks
    };

    struct PktSendCounters {
        U32 ticksSincePrevSend = std::numeric_limits<U32>::max();  // Prevent Start up spam
        UpdateFlag updateFlag = UpdateFlag::NEVER_UPDATED;
    } m_packetFlags[TelemetrySection::NUM_SECTIONS][MAX_PACKETIZER_PACKETS]{};

    //! Mapping of section/group to the output port used to send telemetry
    static const TlmPacketizer_TelemetrySendPortMap TELEMETRY_SEND_PORT_MAP;

  private:
    Fw::SerializeStatus serializeParam(const FwPrmIdType base_id,
                                       const FwPrmIdType local_id,
                                       Fw::SerialBufferBase& buff) const override;

    Fw::SerializeStatus deserializeParam(const FwPrmIdType base_id,
                                         const FwPrmIdType local_id,
                                         const Fw::ParamValid prmStat,
                                         Fw::SerialBufferBase& buff) override;

  private:
    //! Handler implementation for configureSectionGroupRate
    //!
    //! Input configuration port
    void configureSectionGroupRate(
        const Svc::TelemetrySection& section,  //!< Section grouping
        FwChanIdType tlmGroup,                 //!< Group Identifier
        const Svc::RateLogic& rateLogic,       //!< Rate Logic
        U32 minDelta,  //!< Minimum Sched Ticks to send packets on updates when using ON_CHANGE logic
        U32 maxDelta   //!< Maximum Sched Ticks between packets to send when using EVERY_MAX logic
    );

    //! \brief Helper function to get output port index from section and group
    //!
    //! Invokes the mapping defined in TELEMETRY_SEND_PORT_MAP to get the output port index for a given section and
    //! group.
    //! \param section The telemetry section (e.g., PRIMARY, SECONDARY, etc.)
    //! \param group The telemetry group number
    //! \return The output port index to send telemetry for the given section and group
    static FwIndexType sectionGroupToPort(const FwIndexType section, const FwSizeType group);

    //! Outcome of a per-packet operation; mapped to a command response by the command handlers
    enum class PacketStatus : U8 {
        OK,               //!< Operation applied
        INVALID_SECTION,  //!< Section out of range
        UNKNOWN_PACKET,   //!< Packet id not in this deployment
        MIRROR_FAILED     //!< Override applied locally but could not be mirrored; state rolled back
    };
    static Fw::CmdResponse toCmdResponse(PacketStatus status);
    //! Group policy with the packet's overridden fields copied in
    Svc::TlmSendConfig effectiveConfig(FwIndexType section, FwChanIdType pkt) const;
    //! Resolve a send state against the section enable (INHERIT_FROM_PARENT follows the section)
    bool sendAllowed(const Svc::TlmSendState& sendState, FwIndexType section) const;
    Fw::Success findPacketIndexById(U32 packetId, FwChanIdType& pkt) const;
    //! Validate the section and look up the packet; emits the matching warning event on failure
    PacketStatus resolvePacket(const Svc::TelemetrySection& section, U32 packetId, FwChanIdType& pkt);
    static Svc::PacketOverrideType mergeOverrideType(const Svc::PacketOverrideType& current,
                                                     const Svc::PacketOverrideType& requested);
    //! Merge the requested fields into the stored override and mirror it; rolls back if the mirror fails
    PacketStatus applyPacketOverride(const Svc::TelemetrySection& section,
                                     FwChanIdType pkt,
                                     const Svc::PacketOverrideConfig& requested);
    //! Command path shared by the per-packet override commands: resolve, apply, report
    PacketStatus overridePacket(const Svc::TelemetrySection& section,
                                U32 packetId,
                                const Svc::PacketOverrideConfig& requested);
    Fw::Success mirrorOverride(const Svc::TelemetrySection& section, FwChanIdType pkt);

  private:
    FwSizeType m_numChannels;  //!< number of channels being packetized
    Fw::RedBlackTreeMap<FwChanIdType, FwSizeType, MAX_PACKETIZER_CHANNELS> m_channelIndices;
    Fw::Array<TlmEntry, MAX_PACKETIZER_CHANNELS>
        m_channels;  //!< flat storage for channel entries indexed by m_channelIndices
    //! Memberships of all channels; a channel's memberships are contiguous, in packet-list order
    Fw::Array<Membership, MAX_PACKETIZER_MEMBERSHIPS> m_memberships;
};

}  // end namespace Svc

#endif
