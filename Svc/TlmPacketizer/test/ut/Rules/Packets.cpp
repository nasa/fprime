// ======================================================================
// \title  Packets.cpp
// \brief  Rule implementations for the Packets rule group
//
// The component is driven only through its ports and commands, and
// observed only through its packets, channel values, events and command
// responses. Expected behavior comes from a shadow model of the sections,
// groups, packets and channels.
// ======================================================================

#include <cstring>
#include <vector>
#include "Fw/Com/ComPacket.hpp"
#include "Fw/Test/UnitTest.hpp"
#include "Fw/Time/Time.hpp"
#include "STest/Pick/Pick.hpp"
#include "STest/Scenario/BoundedScenario.hpp"
#include "STest/Scenario/RandomScenario.hpp"
#include "Svc/TlmPacketizer/TlmPacketizerTypes.hpp"
#include "Svc/TlmPacketizer/test/ut/TlmPacketizerTester.hpp"

namespace Svc {

constexpr U32 TlmPacketizerTester::RULES_NUM_SECTIONS;
constexpr U32 TlmPacketizerTester::RULES_NUM_GROUPS;
constexpr U32 TlmPacketizerTester::RULES_NUM_PACKETS;
constexpr U32 TlmPacketizerTester::RULES_NUM_CHANNELS;
constexpr U32 TlmPacketizerTester::RULES_MAX_CHANNEL_SIZE;

namespace {

// The packets: three, of three groups. Channel 10 is in all of them.
const TlmPacketizerChannelEntry RULES_PACKET_A_CHANNELS[] = {{10, 4}, {11, 2}, {12, 1}};
const TlmPacketizerChannelEntry RULES_PACKET_B_CHANNELS[] = {{10, 4}, {20, 8}};
const TlmPacketizerChannelEntry RULES_PACKET_C_CHANNELS[] = {{30, 4}, {10, 4}};
const TlmPacketizerPacket RULES_PACKET_A = {RULES_PACKET_A_CHANNELS, 4, 0,
                                            FW_NUM_ARRAY_ELEMENTS(RULES_PACKET_A_CHANNELS)};
const TlmPacketizerPacket RULES_PACKET_B = {RULES_PACKET_B_CHANNELS, 8, 1,
                                            FW_NUM_ARRAY_ELEMENTS(RULES_PACKET_B_CHANNELS)};
const TlmPacketizerPacket RULES_PACKET_C = {RULES_PACKET_C_CHANNELS, 12, 3,
                                            FW_NUM_ARRAY_ELEMENTS(RULES_PACKET_C_CHANNELS)};
const TlmPacketizerPacket* const RULES_PACKETS[] = {&RULES_PACKET_A, &RULES_PACKET_B, &RULES_PACKET_C};
const TlmPacketizerPacketList RULES_PACKET_LIST = {{&RULES_PACKET_A, &RULES_PACKET_B, &RULES_PACKET_C},
                                                   TlmPacketizerTester::RULES_NUM_PACKETS};

// The channels that the component is told to ignore
const TlmPacketizerChannelEntry RULES_IGNORED_CHANNELS[] = {{40, 0}};
const TlmPacketizerPacket RULES_IGNORED = {RULES_IGNORED_CHANNELS, 0, 0, FW_NUM_ARRAY_ELEMENTS(RULES_IGNORED_CHANNELS)};

// The channels of the packets, with their sizes
const TlmPacketizerChannelEntry RULES_CHANNELS[] = {{10, 4}, {11, 2}, {12, 1}, {20, 8}, {30, 4}};
constexpr FwChanIdType RULES_IGNORED_CHANNEL = 40;
// Channels that the component does not know
const FwChanIdType RULES_UNKNOWN_CHANNELS[] = {50, 51};

constexpr U32 RULES_UNKNOWN_PACKET = 99;  //!< The identifier of no packet

static_assert(FW_NUM_ARRAY_ELEMENTS(RULES_PACKETS) == TlmPacketizerTester::RULES_NUM_PACKETS, "packet count");
static_assert(FW_NUM_ARRAY_ELEMENTS(RULES_CHANNELS) == TlmPacketizerTester::RULES_NUM_CHANNELS, "channel count");

}  // namespace

//! Give the component the packets of the rules and a known state
void TlmPacketizerTester::rulesSetUp() {
    this->setTestTime(this->m_rulesNow);
    this->component.setPacketList(RULES_PACKET_LIST, RULES_IGNORED, MAX_CONFIGURABLE_TLMPACKETIZER_GROUP);
    // Start from a known state: all sections enabled, all groups as their section, sent on change
    for (U32 section = 0; section < RULES_NUM_SECTIONS; section++) {
        this->sendCmd_ENABLE_SECTION(0, 0, static_cast<TelemetrySection::T>(section), Fw::Enabled::ENABLED);
        this->rulesDispatch();
        for (U32 group = 0; group < RULES_NUM_GROUPS; group++) {
            this->sendCmd_CONFIGURE_GROUP_RATES(0, 0, static_cast<TelemetrySection::T>(section), group,
                                                RateLogic::ON_CHANGE_MIN, 0, 0);
            this->rulesDispatch();
            this->sendCmd_CONFIGURE_GROUP_SEND(0, 0, static_cast<TelemetrySection::T>(section), group,
                                               TlmSendState::INHERIT_FROM_PARENT);
            this->rulesDispatch();
            this->m_rulesGroupState[section][group] = TlmSendState::INHERIT_FROM_PARENT;
        }
        this->m_rulesEnabled[section] = true;
        for (U32 packet = 0; packet < RULES_NUM_PACKETS; packet++) {
            this->m_rulesFlag[section][packet] = RulesFlag::NEVER;
            this->m_rulesOverrideSend[section][packet] = false;
            this->m_rulesOverrideRates[section][packet] = false;
            this->m_rulesOverrideState[section][packet] = TlmSendState::INHERIT_FROM_PARENT;
        }
    }
    for (U32 packet = 0; packet < RULES_NUM_PACKETS; packet++) {
        this->m_rulesUpdated[packet] = false;
    }
    for (U32 channel = 0; channel < RULES_NUM_CHANNELS; channel++) {
        this->m_rulesHasValue[channel] = false;
        (void)memset(this->m_rulesValue[channel], 0, sizeof(this->m_rulesValue[channel]));
    }
    this->clearHistory();
}

//! Apply the Packets rules in a random order
void TlmPacketizerTester::runRandomRules(U32 steps) {
    Packets__Write write;
    Packets__WriteTooLarge writeTooLarge;
    Packets__Read read;
    Packets__Run run;
    Packets__SendPacket sendPacket;
    Packets__SetLevel setLevel;
    Packets__EnableSection enableSection;
    Packets__GroupSend groupSend;
    Packets__GroupRates groupRates;
    Packets__OverrideSend overrideSend;
    Packets__OverrideRates overrideRates;
    Packets__ClearOverride clearOverride;
    Packets__GetConfig getConfig;
    Packets__Ping ping;
    STest::Rule<TlmPacketizerTester>* rules[] = {
        &write,         &write,         &write,         &write,     &writeTooLarge, &read,
        &read,          &run,           &run,           &run,       &sendPacket,    &sendPacket,
        &setLevel,      &enableSection, &enableSection, &groupSend, &groupRates,    &overrideSend,
        &overrideRates, &clearOverride, &getConfig,     &ping};
    STest::RandomScenario<TlmPacketizerTester> random("Random Packets rules", rules, FW_NUM_ARRAY_ELEMENTS(rules));
    STest::BoundedScenario<TlmPacketizerTester> bounded("Bounded random Packets rules", random, steps);
    this->rulesSetUp();
    const U32 applied = bounded.run(*this);
    ASSERT_EQ(steps, applied);
}

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------
//! Run the component task once
void TlmPacketizerTester::rulesDispatch() {
    ASSERT_EQ(Fw::QueuedComponentBase::MSG_DISPATCH_OK, this->component.doDispatch());
}

//! Check that the last command gave one response
void TlmPacketizerTester::rulesCheckResponse(FwOpcodeType opcode, U32 seq, Fw::CmdResponse response) {
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, opcode, seq, response);
}

//! Pick a section: one of the sections, or sometimes the count of the sections, which is no section
U32 TlmPacketizerTester::rulesPickSection() const {
    return STest::Pick::lowerUpper(0, 7) == 0 ? RULES_NUM_SECTIONS : STest::Pick::lowerUpper(0, RULES_NUM_SECTIONS - 1);
}

//! Pick a group: one of the groups, or sometimes the number after the last
U32 TlmPacketizerTester::rulesPickGroup() const {
    return STest::Pick::lowerUpper(0, 7) == 0 ? RULES_NUM_GROUPS : STest::Pick::lowerUpper(0, RULES_NUM_GROUPS - 1);
}

//! Pick a packet
//! \return The index of the packet, or the number of the packets for a packet that does not exist
U32 TlmPacketizerTester::rulesPickPacket() const {
    return STest::Pick::lowerUpper(0, 7) == 0 ? RULES_NUM_PACKETS : STest::Pick::lowerUpper(0, RULES_NUM_PACKETS - 1);
}

//! The identifier of a packet picked
U32 TlmPacketizerTester::rulesPacketId(U32 packet) const {
    return (packet == RULES_NUM_PACKETS) ? RULES_UNKNOWN_PACKET : RULES_PACKETS[packet]->id;
}

//! Pick when to send
TlmSendState TlmPacketizerTester::rulesPickState() const {
    const TlmSendState::T states[] = {TlmSendState::INHERIT_FROM_PARENT, TlmSendState::SEND_ALWAYS,
                                      TlmSendState::SEND_NEVER, TlmSendState::SEND_WHEN_SECTION_ENABLED};
    return states[STest::Pick::lowerUpper(0, FW_NUM_ARRAY_ELEMENTS(states) - 1)];
}

//! Whether the model lets a packet send in a section
bool TlmPacketizerTester::rulesAllowed(U32 section, U32 packet) const {
    TlmSendState state = this->m_rulesGroupState[section][RULES_PACKETS[packet]->level];
    if (this->m_rulesOverrideSend[section][packet] &&
        (this->m_rulesOverrideState[section][packet] != TlmSendState::INHERIT_FROM_PARENT)) {
        state = this->m_rulesOverrideState[section][packet];
    }
    if (state == TlmSendState::SEND_ALWAYS) {
        return true;
    }
    if (state == TlmSendState::SEND_NEVER) {
        return false;
    }
    return this->m_rulesEnabled[section];
}

//! Check a command that names a section and a packet, when one of the two is wrong
//! \return Whether the section and the packet are good
bool TlmPacketizerTester::rulesCheckPacketCommand(FwOpcodeType opcode, U32 seq, U32 section, U32 packet) {
    if (section == RULES_NUM_SECTIONS) {
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_InvalidPacketConfig_SIZE(1);
        ASSERT_EVENTS_InvalidPacketConfig(0, this->rulesPacketId(packet));
        this->rulesCheckResponse(opcode, seq, Fw::CmdResponse::VALIDATION_ERROR);
        return false;
    }
    if (packet == RULES_NUM_PACKETS) {
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_PacketNotFound_SIZE(1);
        ASSERT_EVENTS_PacketNotFound(0, RULES_UNKNOWN_PACKET);
        this->rulesCheckResponse(opcode, seq, Fw::CmdResponse::VALIDATION_ERROR);
        return false;
    }
    return true;
}

//! Check a packet that the component sent against the model
void TlmPacketizerTester::rulesCheckPacket(U32 index, U32 packet) {
    Fw::ComBuffer data = this->fromPortHistory_PktSend->at(index).data;
    FwPacketDescriptorType descriptor = 0;
    FwTlmPacketizeIdType id = 0;
    Fw::Time time;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, data.deserializeTo(descriptor));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, data.deserializeTo(id));
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, data.deserializeTo(time));
    ASSERT_EQ(static_cast<FwPacketDescriptorType>(Fw::ComPacketType::FW_PACKET_PACKETIZED_TLM), descriptor);
    ASSERT_EQ(RULES_PACKETS[packet]->id, id);
    ASSERT_EQ(this->m_rulesTime[packet], time);
    for (U32 entry = 0; entry < RULES_PACKETS[packet]->numEntries; entry++) {
        const TlmPacketizerChannelEntry& channel = RULES_PACKETS[packet]->list[entry];
        U8 bytes[RULES_MAX_CHANNEL_SIZE];
        FwSizeType size = channel.size;
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, data.deserializeTo(bytes, size, Fw::Serialization::OMIT_LENGTH));
        ASSERT_EQ(0, memcmp(bytes, this->m_rulesValue[this->rulesChannelIndex(channel.id)], channel.size));
    }
    ASSERT_EQ(0U, data.getDeserializeSizeLeft());
}

//! The index of a channel in the model
U32 TlmPacketizerTester::rulesChannelIndex(FwChanIdType id) const {
    U32 index = 0;
    while ((index < RULES_NUM_CHANNELS) && (RULES_CHANNELS[index].id != id)) {
        index++;
    }
    return index;
}

//! Whether a packet holds a channel
bool TlmPacketizerTester::rulesHolds(U32 packet, FwChanIdType id) const {
    for (U32 entry = 0; entry < RULES_PACKETS[packet]->numEntries; entry++) {
        if (RULES_PACKETS[packet]->list[entry].id == id) {
            return true;
        }
    }
    return false;
}

//! Check the event of a channel that the component does not know: one, the first time
void TlmPacketizerTester::rulesCheckUnknownChannel(FwChanIdType id) {
    if (this->m_rulesReported.count(id) == 0) {
        ASSERT_EVENTS_SIZE(1);
        ASSERT_EVENTS_NoChan_SIZE(1);
        ASSERT_EVENTS_NoChan(0, id);
        this->m_rulesReported.insert(id);
    } else {
        ASSERT_EVENTS_SIZE(0);
    }
}

//! Pick a time for a channel
Fw::Time TlmPacketizerTester::rulesPickTime() const {
    return Fw::Time(TimeBase::TB_WORKSTATION_TIME, STest::Pick::lowerUpper(0, 100000),
                    STest::Pick::lowerUpper(0, 999999));
}

// ----------------------------------------------------------------------
// Rule definitions
// ----------------------------------------------------------------------

bool TlmPacketizerTester::Packets__Write__precondition() const {
    return true;
}

void TlmPacketizerTester::Packets__Write__action() {
    this->clearHistory();
    Fw::Time time = this->rulesPickTime();
    Fw::TlmBuffer value;
    const U32 kind = STest::Pick::lowerUpper(0, 9);
    if (kind == 0) {
        // An ignored channel: nothing
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, value.serializeFrom(static_cast<U32>(STest::Pick::any())));
        this->invoke_to_TlmRecv(0, RULES_IGNORED_CHANNEL, time, value);
        ASSERT_EVENTS_SIZE(0);
        return;
    }
    if (kind == 1) {
        const FwChanIdType id = RULES_UNKNOWN_CHANNELS[STest::Pick::lowerUpper(0, 1)];
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, value.serializeFrom(static_cast<U32>(STest::Pick::any())));
        this->invoke_to_TlmRecv(0, id, time, value);
        this->rulesCheckUnknownChannel(id);
        return;
    }
    // A channel of a packet: all its bytes, or the first of them
    const U32 channel = STest::Pick::lowerUpper(0, RULES_NUM_CHANNELS - 1);
    const U32 size = STest::Pick::lowerUpper(0, static_cast<U32>(RULES_CHANNELS[channel].size));
    for (U32 i = 0; i < size; i++) {
        const U8 byte = static_cast<U8>(STest::Pick::lowerUpper(0, 255));
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, value.serializeFrom(byte));
        this->m_rulesValue[channel][i] = byte;
    }
    this->invoke_to_TlmRecv(0, RULES_CHANNELS[channel].id, time, value);
    ASSERT_EVENTS_SIZE(0);
    this->m_rulesHasValue[channel] = true;
    for (U32 packet = 0; packet < RULES_NUM_PACKETS; packet++) {
        if (this->rulesHolds(packet, RULES_CHANNELS[channel].id)) {
            this->m_rulesUpdated[packet] = true;
            this->m_rulesTime[packet] = time;
        }
    }
}

bool TlmPacketizerTester::Packets__WriteTooLarge__precondition() const {
    return true;
}

void TlmPacketizerTester::Packets__WriteTooLarge__action() {
    this->clearHistory();
    Fw::Time time = this->rulesPickTime();
    Fw::TlmBuffer value;
    const U32 channel = STest::Pick::lowerUpper(0, RULES_NUM_CHANNELS - 1);
    const U32 size = static_cast<U32>(RULES_CHANNELS[channel].size) + STest::Pick::lowerUpper(1, 4);
    for (U32 i = 0; i < size; i++) {
        ASSERT_EQ(Fw::FW_SERIALIZE_OK, value.serializeFrom(static_cast<U8>(0xFF)));
    }
    this->invoke_to_TlmRecv(0, RULES_CHANNELS[channel].id, time, value);
    // The warning has a throttle, so it is not counted. Nothing else is said, and nothing is written.
    ASSERT_EVENTS_SIZE(this->eventHistory_OversizedChannel->size());
}

bool TlmPacketizerTester::Packets__Read__precondition() const {
    return true;
}

void TlmPacketizerTester::Packets__Read__action() {
    this->clearHistory();
    Fw::Time time;
    Fw::TlmBuffer value;
    ASSERT_EQ(Fw::FW_SERIALIZE_OK, value.serializeFrom(static_cast<U32>(1)));
    const U32 kind = STest::Pick::lowerUpper(0, 9);
    if (kind == 0) {
        ASSERT_EQ(Fw::TlmValid::INVALID, this->invoke_to_TlmGet(0, RULES_IGNORED_CHANNEL, time, value));
        ASSERT_EQ(0U, value.getSize());
        ASSERT_EVENTS_SIZE(0);
        return;
    }
    if (kind == 1) {
        const FwChanIdType id = RULES_UNKNOWN_CHANNELS[STest::Pick::lowerUpper(0, 1)];
        ASSERT_EQ(Fw::TlmValid::INVALID, this->invoke_to_TlmGet(0, id, time, value));
        ASSERT_EQ(0U, value.getSize());
        this->rulesCheckUnknownChannel(id);
        return;
    }
    const U32 channel = STest::Pick::lowerUpper(0, RULES_NUM_CHANNELS - 1);
    const Fw::TlmValid valid = this->invoke_to_TlmGet(0, RULES_CHANNELS[channel].id, time, value);
    ASSERT_EVENTS_SIZE(0);
    if (!this->m_rulesHasValue[channel]) {
        ASSERT_EQ(Fw::TlmValid::INVALID, valid);
        ASSERT_EQ(0U, value.getSize());
        return;
    }
    ASSERT_EQ(Fw::TlmValid::VALID, valid);
    ASSERT_EQ(RULES_CHANNELS[channel].size, value.getSize());
    ASSERT_EQ(0, memcmp(value.getBuffAddr(), this->m_rulesValue[channel], RULES_CHANNELS[channel].size));
    // The time is the time of the first packet that holds the channel
    U32 first = 0;
    while (!this->rulesHolds(first, RULES_CHANNELS[channel].id)) {
        first++;
    }
    ASSERT_EQ(this->m_rulesTime[first], time);
}

bool TlmPacketizerTester::Packets__Run__precondition() const {
    return true;
}

void TlmPacketizerTester::Packets__Run__action() {
    this->clearHistory();
    this->invoke_to_Run(0, 0);
    this->rulesDispatch();
    ASSERT_EVENTS_SIZE(0);
    std::vector<U32> sent;
    for (U32 packet = 0; packet < RULES_NUM_PACKETS; packet++) {
        const bool updated = this->m_rulesUpdated[packet];
        this->m_rulesUpdated[packet] = false;
        for (U32 section = 0; section < RULES_NUM_SECTIONS; section++) {
            RulesFlag& flag = this->m_rulesFlag[section][packet];
            if (updated && (flag != RulesFlag::REQUESTED)) {
                flag = RulesFlag::NEW;
            }
            // Only the first section has a port
            if (section != 0) {
                continue;
            }
            // A packet asked for by command goes out, allowed or not
            const bool send =
                (flag == RulesFlag::REQUESTED) || ((flag == RulesFlag::NEW) && this->rulesAllowed(section, packet));
            if (send) {
                sent.push_back(packet);
                flag = RulesFlag::PAST;
            }
        }
    }
    ASSERT_from_PktSend_SIZE(sent.size());
    for (U32 i = 0; i < sent.size(); i++) {
        this->rulesCheckPacket(i, sent[i]);
    }
}

bool TlmPacketizerTester::Packets__SendPacket__precondition() const {
    return true;
}

void TlmPacketizerTester::Packets__SendPacket__action() {
    const U32 section = this->rulesPickSection();
    const U32 packet = this->rulesPickPacket();
    const U32 seq = ++this->m_rulesSeq;
    this->clearHistory();
    this->sendCmd_SEND_PKT(0, seq, this->rulesPacketId(packet), static_cast<TelemetrySection::T>(section));
    this->rulesDispatch();
    if (!this->rulesCheckPacketCommand(TlmPacketizer::OPCODE_SEND_PKT, seq, section, packet)) {
        return;
    }
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PacketSent_SIZE(1);
    ASSERT_EVENTS_PacketSent(0, this->rulesPacketId(packet));
    this->rulesCheckResponse(TlmPacketizer::OPCODE_SEND_PKT, seq, Fw::CmdResponse::OK);
    this->m_rulesUpdated[packet] = true;
    this->m_rulesTime[packet] = this->m_rulesNow;
    this->m_rulesFlag[section][packet] = RulesFlag::REQUESTED;
}

bool TlmPacketizerTester::Packets__SetLevel__precondition() const {
    return true;
}

void TlmPacketizerTester::Packets__SetLevel__action() {
    const U32 level = STest::Pick::lowerUpper(0, RULES_NUM_GROUPS + 1);
    const U32 seq = ++this->m_rulesSeq;
    this->clearHistory();
    this->sendCmd_SET_LEVEL(0, seq, level);
    this->rulesDispatch();
    ASSERT_EVENTS_SIZE(1);
    if (level >= RULES_NUM_GROUPS) {
        ASSERT_EVENTS_MaxLevelExceed_SIZE(1);
        ASSERT_EVENTS_MaxLevelExceed(0, level, MAX_CONFIGURABLE_TLMPACKETIZER_GROUP);
        this->rulesCheckResponse(TlmPacketizer::OPCODE_SET_LEVEL, seq, Fw::CmdResponse::VALIDATION_ERROR);
        return;
    }
    ASSERT_EVENTS_LevelSet_SIZE(1);
    ASSERT_EVENTS_LevelSet(0, level);
    this->rulesCheckResponse(TlmPacketizer::OPCODE_SET_LEVEL, seq, Fw::CmdResponse::OK);
    for (U32 section = 0; section < RULES_NUM_SECTIONS; section++) {
        for (U32 group = 0; group < RULES_NUM_GROUPS; group++) {
            this->m_rulesGroupState[section][group] =
                (group <= level) ? TlmSendState::INHERIT_FROM_PARENT : TlmSendState::SEND_NEVER;
        }
    }
}

bool TlmPacketizerTester::Packets__EnableSection__precondition() const {
    return true;
}

void TlmPacketizerTester::Packets__EnableSection__action() {
    const U32 section = this->rulesPickSection();
    const bool enable = STest::Pick::lowerUpper(0, 1) == 0;
    const Fw::Enabled enabled = enable ? Fw::Enabled::ENABLED : Fw::Enabled::DISABLED;
    this->clearHistory();
    if (STest::Pick::lowerUpper(0, 1) == 0) {
        const U32 seq = ++this->m_rulesSeq;
        this->sendCmd_ENABLE_SECTION(0, seq, static_cast<TelemetrySection::T>(section), enabled);
        this->rulesDispatch();
        ASSERT_EVENTS_SIZE(0);
        this->rulesCheckResponse(
            TlmPacketizer::OPCODE_ENABLE_SECTION, seq,
            (section == RULES_NUM_SECTIONS) ? Fw::CmdResponse::VALIDATION_ERROR : Fw::CmdResponse::OK);
    } else {
        this->invoke_to_controlIn(0, static_cast<TelemetrySection::T>(section), enabled);
        this->rulesDispatch();
        ASSERT_EVENTS_SIZE((section == RULES_NUM_SECTIONS) ? 1 : 0);
        ASSERT_EVENTS_SectionUnconfigurable_SIZE((section == RULES_NUM_SECTIONS) ? 1 : 0);
    }
    if (section != RULES_NUM_SECTIONS) {
        this->m_rulesEnabled[section] = enable;
    }
}

bool TlmPacketizerTester::Packets__GroupSend__precondition() const {
    return true;
}

void TlmPacketizerTester::Packets__GroupSend__action() {
    const U32 section = this->rulesPickSection();
    const U32 group = this->rulesPickGroup();
    const TlmSendState state = this->rulesPickState();
    const U32 seq = ++this->m_rulesSeq;
    this->clearHistory();
    this->sendCmd_CONFIGURE_GROUP_SEND(0, seq, static_cast<TelemetrySection::T>(section), group, state);
    this->rulesDispatch();
    if ((section == RULES_NUM_SECTIONS) || (group == RULES_NUM_GROUPS)) {
        ASSERT_EVENTS_SIZE(0);
        this->rulesCheckResponse(TlmPacketizer::OPCODE_CONFIGURE_GROUP_SEND, seq, Fw::CmdResponse::VALIDATION_ERROR);
        return;
    }
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_GroupSendStateSet_SIZE(1);
    this->rulesCheckResponse(TlmPacketizer::OPCODE_CONFIGURE_GROUP_SEND, seq, Fw::CmdResponse::OK);
    this->m_rulesGroupState[section][group] = state;
}

bool TlmPacketizerTester::Packets__GroupRates__precondition() const {
    return true;
}

void TlmPacketizerTester::Packets__GroupRates__action() {
    this->clearHistory();
    if (STest::Pick::lowerUpper(0, 1) == 0) {
        const U32 section = this->rulesPickSection();
        const U32 group = this->rulesPickGroup();
        const U32 seq = ++this->m_rulesSeq;
        this->sendCmd_CONFIGURE_GROUP_RATES(0, seq, static_cast<TelemetrySection::T>(section), group,
                                            RateLogic::ON_CHANGE_MIN, 0, 0);
        this->rulesDispatch();
        this->rulesCheckResponse(TlmPacketizer::OPCODE_CONFIGURE_GROUP_RATES, seq,
                                 ((section == RULES_NUM_SECTIONS) || (group == RULES_NUM_GROUPS))
                                     ? Fw::CmdResponse::VALIDATION_ERROR
                                     : Fw::CmdResponse::OK);
    } else {
        // The port takes no section and no group that does not exist
        this->invoke_to_configureSectionGroupRate(
            0, static_cast<TelemetrySection::T>(STest::Pick::lowerUpper(0, RULES_NUM_SECTIONS - 1)),
            STest::Pick::lowerUpper(0, RULES_NUM_GROUPS - 1), RateLogic::ON_CHANGE_MIN, 0, 0);
        this->rulesDispatch();
    }
    ASSERT_EVENTS_SIZE(0);
}

bool TlmPacketizerTester::Packets__OverrideSend__precondition() const {
    return true;
}

void TlmPacketizerTester::Packets__OverrideSend__action() {
    const U32 section = this->rulesPickSection();
    const U32 packet = this->rulesPickPacket();
    const TlmSendState state = this->rulesPickState();
    const U32 seq = ++this->m_rulesSeq;
    this->clearHistory();
    this->sendCmd_OVERRIDE_PACKET_SEND(0, seq, static_cast<TelemetrySection::T>(section), this->rulesPacketId(packet),
                                       state);
    this->rulesDispatch();
    if (!this->rulesCheckPacketCommand(TlmPacketizer::OPCODE_OVERRIDE_PACKET_SEND, seq, section, packet)) {
        return;
    }
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PacketOverrideSet_SIZE(1);
    this->rulesCheckResponse(TlmPacketizer::OPCODE_OVERRIDE_PACKET_SEND, seq, Fw::CmdResponse::OK);
    this->m_rulesOverrideSend[section][packet] = true;
    this->m_rulesOverrideState[section][packet] = state;
}

bool TlmPacketizerTester::Packets__OverrideRates__precondition() const {
    return true;
}

void TlmPacketizerTester::Packets__OverrideRates__action() {
    const U32 section = this->rulesPickSection();
    const U32 packet = this->rulesPickPacket();
    const U32 seq = ++this->m_rulesSeq;
    this->clearHistory();
    this->sendCmd_OVERRIDE_PACKET_RATES(0, seq, static_cast<TelemetrySection::T>(section), this->rulesPacketId(packet),
                                        RateLogic::ON_CHANGE_MIN, 0, 0);
    this->rulesDispatch();
    if (!this->rulesCheckPacketCommand(TlmPacketizer::OPCODE_OVERRIDE_PACKET_RATES, seq, section, packet)) {
        return;
    }
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PacketOverrideSet_SIZE(1);
    this->rulesCheckResponse(TlmPacketizer::OPCODE_OVERRIDE_PACKET_RATES, seq, Fw::CmdResponse::OK);
    // The packet keeps what it said of when it may send
    this->m_rulesOverrideRates[section][packet] = true;
}

bool TlmPacketizerTester::Packets__ClearOverride__precondition() const {
    return true;
}

void TlmPacketizerTester::Packets__ClearOverride__action() {
    const U32 section = this->rulesPickSection();
    const U32 packet = this->rulesPickPacket();
    const U32 seq = ++this->m_rulesSeq;
    this->clearHistory();
    this->sendCmd_CLEAR_PACKET_OVERRIDE(0, seq, static_cast<TelemetrySection::T>(section), this->rulesPacketId(packet));
    this->rulesDispatch();
    if (!this->rulesCheckPacketCommand(TlmPacketizer::OPCODE_CLEAR_PACKET_OVERRIDE, seq, section, packet)) {
        return;
    }
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PacketOverrideCleared_SIZE(1);
    this->rulesCheckResponse(TlmPacketizer::OPCODE_CLEAR_PACKET_OVERRIDE, seq, Fw::CmdResponse::OK);
    this->m_rulesOverrideSend[section][packet] = false;
    this->m_rulesOverrideRates[section][packet] = false;
    this->m_rulesOverrideState[section][packet] = TlmSendState::INHERIT_FROM_PARENT;
}

bool TlmPacketizerTester::Packets__GetConfig__precondition() const {
    return true;
}

void TlmPacketizerTester::Packets__GetConfig__action() {
    const U32 section = this->rulesPickSection();
    const U32 packet = this->rulesPickPacket();
    const U32 seq = ++this->m_rulesSeq;
    this->clearHistory();
    this->sendCmd_GET_PACKET_CONFIG(0, seq, static_cast<TelemetrySection::T>(section), this->rulesPacketId(packet));
    this->rulesDispatch();
    if (!this->rulesCheckPacketCommand(TlmPacketizer::OPCODE_GET_PACKET_CONFIG, seq, section, packet)) {
        return;
    }
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_PacketConfigReport_SIZE(1);
    this->rulesCheckResponse(TlmPacketizer::OPCODE_GET_PACKET_CONFIG, seq, Fw::CmdResponse::OK);
    // The report tells what the packet says itself, and what comes of it with its group
    const auto& report = this->eventHistory_PacketConfigReport->at(0);
    PacketOverrideType::T type = PacketOverrideType::GROUP_DEFAULT;
    if (this->m_rulesOverrideSend[section][packet] && this->m_rulesOverrideRates[section][packet]) {
        type = PacketOverrideType::OVERRIDE_SEND_AND_RATES;
    } else if (this->m_rulesOverrideSend[section][packet]) {
        type = PacketOverrideType::OVERRIDE_SEND;
    } else if (this->m_rulesOverrideRates[section][packet]) {
        type = PacketOverrideType::OVERRIDE_RATES;
    }
    ASSERT_EQ(PacketOverrideType(type), report.override.get_overrideType());
    ASSERT_EQ(this->m_rulesOverrideState[section][packet], report.override.get_sendConfig().get_sendState());
    TlmSendState effective = this->m_rulesGroupState[section][RULES_PACKETS[packet]->level];
    if (this->m_rulesOverrideSend[section][packet] &&
        (this->m_rulesOverrideState[section][packet] != TlmSendState::INHERIT_FROM_PARENT)) {
        effective = this->m_rulesOverrideState[section][packet];
    }
    ASSERT_EQ(effective, report.effective.get_sendState());
}

bool TlmPacketizerTester::Packets__Ping__precondition() const {
    return true;
}

void TlmPacketizerTester::Packets__Ping__action() {
    const U32 key = STest::Pick::any();
    this->clearHistory();
    this->invoke_to_pingIn(0, key);
    this->rulesDispatch();
    ASSERT_from_pingOut_SIZE(1);
    ASSERT_from_pingOut(0, key);
}

}  // namespace Svc
