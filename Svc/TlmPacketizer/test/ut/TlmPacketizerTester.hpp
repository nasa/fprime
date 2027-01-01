// ======================================================================
// \title  TlmPacketizer/test/ut/Tester.hpp
// \author tcanham
// \brief  hpp file for TlmPacketizer test harness implementation class
//
// \copyright
// Copyright 2009-2015, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.

#ifndef TESTER_HPP
#define TESTER_HPP

#include <set>
#include "Svc/TlmPacketizer/TlmPacketizer.hpp"
#include "TestUtils/RuleBasedTesting.hpp"
#include "TlmPacketizerGTestBase.hpp"

namespace Svc {

class TlmPacketizerTester : public TlmPacketizerGTestBase {
    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

  public:
    //! Construct object TlmPacketizerTester
    //!
    //! \param connectAllPktSend Whether every PktSend port is connected, or only the first
    explicit TlmPacketizerTester(bool connectAllPktSend = true);

    //! Destroy object TlmPacketizerTester
    //!
    ~TlmPacketizerTester(void);

  public:
    // ----------------------------------------------------------------------
    // Tests
    // ----------------------------------------------------------------------

    //! Initialization test
    //!
    void initTest(void);

    //! push telemetry test
    //!
    void pushTlmTest(void);

    //! send packets test
    //!
    void sendPacketsTest(void);

    //! send packets with levels test
    //!
    void sendPacketLevelsTest(void);

    //! update packets test
    //!
    void updatePacketsTest(void);

    //! non-packetized channel test
    //!
    void nonPacketizedChannelTest(void);

    //! ping test
    //!
    void pingTest(void);

    //! ignore test
    //!
    void ignoreTest(void);

    //! manually send packet test
    //!
    void sendManualPacketTest(void);

    //! set packet level test
    //!
    void setPacketLevelTest(void);

    //! get channel value test
    //!
    void getChannelValueTest(void);

    //! Configured tlm groups test
    //!
    void configuredTelemetryGroupsTests(void);

    //! Configure telemetry enable logic
    //!
    void advancedControlGroupTests(void);

    //! Parameter test: SECTIONS_ENABLED
    //!
    void sectionEnabledParameterTest(void);

    //! Parameter test: SECTIONS_CONFIG
    //!
    void sectionConfigParameterTest(void);

    //! Commanding test: verify SET_LEVEL invalid-level returns VALIDATION_ERROR
    void setLevelInvalidTest(void);

    //! Duplicate channel ID across packets with identical size is accepted
    void duplicateChannelIdMatchingSizeTest(void);

    //! Duplicate channel ID across packets with conflicting size asserts
    void duplicateChannelIdConflictingSizeTest(void);

    //! One channel present in MAX_PACKETIZER_PACKETS packets fills every packet and reads back
    void channelInMaxPacketsTest(void);

    //! A packet filling the com buffer exactly: last-offset channel round-trips through TlmRecv/TlmGet/Run
    void fullComBufferPacketTest(void);

    //! A packet one byte larger than the com buffer trips the configuration-time assert
    void oversizedPacketTest(void);

    //! A packet level one past MAX_CONFIGURABLE_TLMPACKETIZER_GROUP asserts at setPacketList; the limit is accepted
    void packetLevelLimitTest();

    //! SET_LEVEL at MAX_CONFIGURABLE_TLMPACKETIZER_GROUP is accepted
    void setLevelLimitTest();

    //! Oversized channel value is rejected with a warning event
    void oversizedChannelTest(void);

    //! Packet specification with no channels is accepted and can be sent header-only
    void emptyPacketTest(void);

    //! Non-empty packet with a nullptr channel list is still rejected by the configuration assert
    void nullChannelListTest(void);

    //! Per-packet override test: a OVERRIDE_PACKET_SEND(SEND_NEVER) override silences one packet/section
    //! while the rest of its group still sends (per-packet control)
    void perPacketOverrideTest(void);

    //! Per-packet command test: OVERRIDE_PACKET_SEND / OVERRIDE_PACKET_RATES update
    //! the override table + mirror one entry out packetOverrideOut; bad args/id -> VALIDATION_ERROR
    void perPacketCommandsTest(void);

    //! packetOverrideIn reload test: a batch pushed over packetOverrideIn is applied to the volatile table
    //! (unknown ids warned + skipped) and is not echoed back out packetOverrideOut
    void configInReloadTest(void);

    //! GET_PACKET_CONFIG test: effective config reported for a known id; unknown id warns
    void getPacketConfigTest(void);

    //! Follow-through test: a send-state override leaves the rate fields following the group, so a later
    //! CONFIGURE_GROUP_RATES still reaches the overridden packet (no seeding)
    void groupRatesFollowThroughSendOverrideTest(void);

    //! Send-state resolution test: packet -> group -> section enable for every TlmSendState combination
    void sendStateResolutionTest(void);

    //! Stored-parameter shape test: a SECTION_CONFIGS value of a different serialized size is rejected
    //! rather than loaded as a scrambled table
    void staleParameterShapeTest(void);

    //! CONFIGURE_GROUP_SEND test: nominal response/event/telemetry and the out-of-range group rejection
    void groupSendCommandTest(void);

    //! CLEAR_PACKET_OVERRIDE test: an override is cleared back to group behavior and the cleared
    //! state is mirrored out packetOverrideOut; unknown id -> VALIDATION_ERROR + warning
    void clearPacketOverrideTest(void);

    //! Mirror allocation failure test: when allocate yields no buffer, the command answers
    //! EXECUTION_ERROR, ConfigMirrorAllocFailed is emitted, and the override is NOT applied locally
    void mirrorAllocFailTest(void);
    //! Mirror return test: a packetOverrideOut buffer handed back on packetOverrideReturnIn is freed
    //! through deallocate without touching the override table or packetOverrideReturnOut
    void mirrorReturnTest(void);

    //! packetOverrideIn clear reload test: a GROUP_DEFAULT record reverts an overridden packet to group behavior
    void configInClearReloadTest(void);

    //! packetOverrideIn malformed reload test: a truncated/invalid record ends the reload with ConfigReloadFailed,
    //! records before it still apply, and an invalid buffer is still returned via packetOverrideReturnOut
    void configInMalformedReloadTest(void);

    //! Exactly MAX_PACKETIZER_MEMBERSHIPS channel entries are accepted
    void membershipCapacityExactTest(void);

    //! One channel entry more than MAX_PACKETIZER_MEMBERSHIPS asserts, reporting the total needed
    void membershipOverflowTest(void);

    //! MAX_PACKETIZER_PACKETS packets are accepted and one packet more asserts
    void packetsPastLimitTest(void);

    //! MAX_PACKETIZER_CHANNELS distinct channels are accepted and one channel more asserts
    void channelsPastLimitTest(void);

    //! Omitted channels take a channel slot and no membership
    void omittedChannelsUseNoPoolEntryTest(void);

    //! A channel listed in two packets is written to both
    void channelInTwoPacketsTest(void);

    //! A channel listed twice in one packet is written at both offsets
    void channelTwiceInOnePacketTest(void);

    //! TlmGet reads from the channel's first membership
    void tlmGetFirstMembershipTest(void);

    //! TlmGet of an omitted channel is invalid and raises no NoChan
    void tlmGetOmittedChannelTest(void);

    //! With IGNORE_OMIT_LIST omitted channels take no channel slot
    void ignoreOmitListTest(void);

    //! The deprecated setPacketList overload configures as the two-argument overload does
    void deprecatedSetPacketListTest(void);

    //! TlmRecv, TlmGet and Run assert before setPacketList
    void portsBeforeSetPacketListAssertTest(void);

    //! Helper to set the component into a stock-configuration regardless of default config
    //!
    void stockConfiguration();

    //! Helper to populate the six channels backing packets id 4 and id 8 ahead of a Run
    void fillPacketChannels();

  private:
    // ----------------------------------------------------------------------
    // Handlers for typed from ports
    // ----------------------------------------------------------------------

    //! Handler for from_PktSend
    //!
    void from_PktSend_handler(const FwIndexType portNum, /*!< The port number*/
                              Fw::ComBuffer& data,       /*!< Buffer containing packet data*/
                              U32 context                /*!< Call context value; meaning chosen by user*/
                              ) override;

    //! Handler for from_pingOut
    //!
    void from_pingOut_handler(const FwIndexType portNum, /*!< The port number*/
                              U32 key                    /*!< Value to return to pinger*/
                              ) override;

    //! Handler for from_packetOverrideOut: captures the per-packet override mirror sent to external component
    void from_packetOverrideOut_handler(FwIndexType portNum,  //!< The port number
                                        Fw::Buffer& fwBuffer  //!< The mirrored override (serialized)
                                        ) override;

    //! Handler for from_allocate: hand back tester-owned storage (mocked BufferManager)
    Fw::Buffer from_allocate_handler(FwIndexType portNum,  //!< The port number
                                     FwSizeType size       //!< The requested size
                                     ) override;

    virtual void textLogIn(const FwEventIdType id,         /*!< The event ID*/
                           const Fw::Time& timeTag,        /*!< The time*/
                           const Fw::LogSeverity severity, /*!< The severity*/
                           const Fw::TextLogString& text   /*!< The event string*/
                           ) override;

  private:
    // ----------------------------------------------------------------------
    // Helper methods
    // ----------------------------------------------------------------------

    void pushAllChannels(Fw::Time& ts, Fw::TlmBuffer& buff);
    //! Fill both packets, run one cycle, return the send count on the REALTIME level-1 port
    FwSizeType runAndCountRealtime();
    //! Build a per-packet override value
    static Svc::PacketOverrideConfig sendOverride(Svc::PacketOverrideType::T type,
                                                  Svc::TlmSendState::T sendState,
                                                  const Svc::RateConfig& rates);
    //! Serialize records into m_reloadSlot and return a buffer over them
    Fw::Buffer reloadBuffer(const Svc::PacketConfigEntry* entries, FwSizeType count);

    //! Connect ports
    //!
    void connectPorts(void);

    //! Initialize components
    //!
    void initComponents(void);

    //! Reset Counter
    //!
    void resetCounter(void);

    //! Packet list of one-byte channel entries spread evenly over the packets
    struct SizedPacketList {
        //! One entry more than the membership pool holds, for the overflow test
        static constexpr FwSizeType MAX_ENTRIES = MAX_PACKETIZER_MEMBERSHIPS + 1;
        TlmPacketizerChannelEntry entries[MAX_ENTRIES];
        TlmPacketizerPacket packets[MAX_PACKETIZER_PACKETS];
        TlmPacketizerPacketList list;
    };

    //! Fill a packet list with numEntries channel entries cycling through numChannels channel ids (1..numChannels)
    static void fillSizedPacketList(SizedPacketList& sized, FwSizeType numEntries, FwSizeType numChannels);

    //! Sum of the membership counts of all channel slots
    FwSizeType membershipsInUse() const;

  private:
    // ----------------------------------------------------------------------
    // Variables
    // ----------------------------------------------------------------------

    //! The component under test
    //!
    TlmPacketizer component;

    Fw::Time m_testTime;  //!< store test time for packets

    // bool m_primaryTestLock{true};  //! Lock limited to entries from port 0 PktSend
    FwSizeType m_portOutInvokes[Svc::TELEMETRY_SEND_PORTS]{};

    //! packetOverrideOut mirror capture (per-packet override sent to an external component)
    U32 m_configOutInvokes{0};                   //!< Number of packetOverrideOut invocations
    Svc::PacketConfigEntry m_lastConfigEntry{};  //!< Entry deserialized from the most recent mirror buffer

    //! Backing storage for the mocked allocate port (stands in for a BufferManager pool)
    static constexpr FwSizeType CONFIG_BUF_SLOT_SIZE = 256;
    U8 m_configBufSlot[CONFIG_BUF_SLOT_SIZE]{};
    Fw::Buffer m_configBuf;
    bool m_allocFail{false};  //!< When set, allocate returns an invalid buffer (pool exhausted)
    U8 m_reloadSlot[4 * Svc::PacketConfigEntry::SERIALIZED_SIZE]{};  //!< Backing storage for reload buffers

  public:
    // ----------------------------------------------------------------------
    // Rules (group: Packets)
    // ----------------------------------------------------------------------

    //! Write a channel: of a packet, ignored, or not known
    FW_RBT_DEFINE_RULE(TlmPacketizerTester, Packets, Write);

    //! Write a channel with more bytes than it has
    FW_RBT_DEFINE_RULE(TlmPacketizerTester, Packets, WriteTooLarge);

    //! Read a channel: of a packet, ignored, or not known
    FW_RBT_DEFINE_RULE(TlmPacketizerTester, Packets, Read);

    //! Run a cycle: the packets that changed and may be sent are sent
    FW_RBT_DEFINE_RULE(TlmPacketizerTester, Packets, Run);

    //! Ask for a packet to be sent
    FW_RBT_DEFINE_RULE(TlmPacketizerTester, Packets, SendPacket);

    //! Set the level: the groups above it send no more
    FW_RBT_DEFINE_RULE(TlmPacketizerTester, Packets, SetLevel);

    //! Enable or disable a section, by command or by port
    FW_RBT_DEFINE_RULE(TlmPacketizerTester, Packets, EnableSection);

    //! Say when a group may send
    FW_RBT_DEFINE_RULE(TlmPacketizerTester, Packets, GroupSend);

    //! Set the rates of a group, by command or by port, to the same rates
    FW_RBT_DEFINE_RULE(TlmPacketizerTester, Packets, GroupRates);

    //! Say when a packet may send, whatever its group
    FW_RBT_DEFINE_RULE(TlmPacketizerTester, Packets, OverrideSend);

    //! Give a packet its own rates, the same as the rates of its group
    FW_RBT_DEFINE_RULE(TlmPacketizerTester, Packets, OverrideRates);

    //! Give a packet back to its group
    FW_RBT_DEFINE_RULE(TlmPacketizerTester, Packets, ClearOverride);

    //! Ask for the configuration of a packet
    FW_RBT_DEFINE_RULE(TlmPacketizerTester, Packets, GetConfig);

    //! Ping the component
    FW_RBT_DEFINE_RULE(TlmPacketizerTester, Packets, Ping);

  public:
    //! Apply the Packets rules in a random order
    void runRandomRules(U32 steps);

  public:
    // Sizes of the rules model
    static constexpr U32 RULES_NUM_SECTIONS = TelemetrySection::NUM_SECTIONS;
    static constexpr U32 RULES_NUM_GROUPS = NUM_CONFIGURABLE_TLMPACKETIZER_GROUPS;
    static constexpr U32 RULES_NUM_PACKETS = 3;
    static constexpr U32 RULES_NUM_CHANNELS = 5;
    static constexpr U32 RULES_MAX_CHANNEL_SIZE = 8;

  private:
    // ----------------------------------------------------------------------
    // Rules helpers and shadow model. The rules check only what leaves the
    // component: packets, channel values, events and command responses.
    // ----------------------------------------------------------------------

    //! What the component knows of a packet in a section
    enum class RulesFlag {
        NEVER,     //!< No channel of the packet was ever written
        NEW,       //!< A channel was written since the packet was sent
        PAST,      //!< The packet was sent, and no channel was written since
        REQUESTED  //!< A command asked for the packet
    };

    // ----------------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------------
    //! Run the component task once
    void rulesDispatch();

    //! Give the component the packets of the rules and a known state
    void rulesSetUp();

    //! Check that the last command gave one response
    void rulesCheckResponse(FwOpcodeType opcode, U32 seq, Fw::CmdResponse response);

    //! Pick a section: one of the sections, or sometimes the count of the sections, which is no section
    U32 rulesPickSection() const;

    //! Pick a group: one of the groups, or sometimes the number after the last
    U32 rulesPickGroup() const;

    //! Pick a packet
    //! \return The index of the packet, or the number of the packets for a packet that does not exist
    U32 rulesPickPacket() const;

    //! The identifier of a packet picked
    U32 rulesPacketId(U32 packet) const;

    //! Pick when to send
    TlmSendState rulesPickState() const;

    //! Whether the model lets a packet send in a section
    bool rulesAllowed(U32 section, U32 packet) const;

    //! Check a command that names a section and a packet, when one of the two is wrong
    //! \return Whether the section and the packet are good
    bool rulesCheckPacketCommand(FwOpcodeType opcode, U32 seq, U32 section, U32 packet);

    //! Check a packet that the component sent against the model
    void rulesCheckPacket(U32 index, U32 packet);

    //! The index of a channel in the model
    U32 rulesChannelIndex(FwChanIdType id) const;

    //! Whether a packet holds a channel
    bool rulesHolds(U32 packet, FwChanIdType id) const;

    //! Check the event of a channel that the component does not know: one, the first time
    void rulesCheckUnknownChannel(FwChanIdType id);

    //! Pick a time for a channel
    Fw::Time rulesPickTime() const;

  private:
    // The model
    bool m_connectAllPktSend;                                              //!< Whether every PktSend port is connected
    bool m_rulesEnabled[RULES_NUM_SECTIONS];                               //!< Whether each section is enabled
    TlmSendState m_rulesGroupState[RULES_NUM_SECTIONS][RULES_NUM_GROUPS];  //!< When each group may send
    bool m_rulesOverrideSend[RULES_NUM_SECTIONS]
                            [RULES_NUM_PACKETS];  //!< Whether each packet says itself when it may send
    bool m_rulesOverrideRates[RULES_NUM_SECTIONS][RULES_NUM_PACKETS];  //!< Whether each packet has its own rates
    TlmSendState m_rulesOverrideState[RULES_NUM_SECTIONS]
                                     [RULES_NUM_PACKETS];          //!< When each packet may send, if it says so itself
    RulesFlag m_rulesFlag[RULES_NUM_SECTIONS][RULES_NUM_PACKETS];  //!< What the component knows of each packet
    bool m_rulesUpdated[RULES_NUM_PACKETS];                        //!< Whether each packet changed since the last cycle
    Fw::Time m_rulesTime[RULES_NUM_PACKETS];                       //!< The time of each packet
    bool m_rulesHasValue[RULES_NUM_CHANNELS];                      //!< Whether each channel was written
    U8 m_rulesValue[RULES_NUM_CHANNELS][RULES_MAX_CHANNEL_SIZE];   //!< The bytes of each channel
    std::set<FwChanIdType> m_rulesReported;                        //!< The channels not known that were reported
    Fw::Time m_rulesNow = Fw::Time(TimeBase::TB_WORKSTATION_TIME, 7, 7);  //!< The time of the test clock
    U32 m_rulesSeq = 0;                                                   //!< The sequence number of the last command
};

}  // end namespace Svc

#endif
