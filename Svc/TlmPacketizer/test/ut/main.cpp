// \copyright
// Copyright 2009-2015, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.

#include <gtest/gtest.h>
#include <Fw/Test/UnitTest.hpp>
#include "STest/Random/Random.hpp"
#include "TlmPacketizerTester.hpp"

TEST(TestNominal, Initialization) {
    TEST_CASE(100.1.1, "Initialization");
    Svc::TlmPacketizerTester tester;
    tester.initTest();
}

TEST(TestNominal, PushTlm) {
    REQUIREMENT("TPK-001");
    TEST_CASE(100.1.2, "Push Telemetry");
    Svc::TlmPacketizerTester tester;
    tester.pushTlmTest();
}

TEST(TestNominal, SendPackets) {
    REQUIREMENT("TPK-006");
    REQUIREMENT("TPK-002");
    REQUIREMENT("TPK-004");
    REQUIREMENT("TPK-005");
    TEST_CASE(100.1.2, "Send Packets");
    Svc::TlmPacketizerTester tester;
    tester.sendPacketsTest();
}

TEST(TestNominal, UpdatePacketsTest) {
    REQUIREMENT("TPK-006");
    REQUIREMENT("TPK-003");
    REQUIREMENT("TPK-005");
    TEST_CASE(100.1.4, "Update Packets");
    Svc::TlmPacketizerTester tester;
    tester.updatePacketsTest();
}

TEST(TestNominal, PingTest) {
    TEST_CASE(100.1.5, "Ping");
    Svc::TlmPacketizerTester tester;
    tester.pingTest();
}

TEST(TestNominal, IgnoredChannelTest) {
    REQUIREMENT("TPK-001");
    TEST_CASE(100.1.6, "Ignored Channels");
    Svc::TlmPacketizerTester tester;
    tester.ignoreTest();
}

TEST(TestNominal, SendPacketTest) {
    REQUIREMENT("TPK-004");
    TEST_CASE(100.1.7, "Manually sent packets");
    Svc::TlmPacketizerTester tester;
    tester.sendManualPacketTest();
}
#if 0
TEST(TestNominal,SetPacketLevelTest) {
    REQUIREMENT("TPK-005");

    TEST_CASE(100.1.78,"Set packet level");
    Svc::TlmPacketizerTester tester;
    tester.setPacketLevelTest();
}
#endif
TEST(TestOffNominal, NonPacketizedChannelTest) {
    REQUIREMENT("TPK-001");
    TEST_CASE(100.2.1, "Non-packetized Channels");
    Svc::TlmPacketizerTester tester;
    tester.nonPacketizedChannelTest();
}

TEST(TestOffNominal, SetLevelInvalidTest) {
    REQUIREMENT("TPK-005");
    TEST_CASE(100.2.2, "SET_LEVEL with out-of-range level");
    Svc::TlmPacketizerTester tester;
    tester.setLevelInvalidTest();
}

TEST(TestNominal, DuplicateChannelIdMatchingSizeTest) {
    REQUIREMENT("TPK-001");
    TEST_CASE(100.1.13, "Duplicate channel ID across packets with identical size");
    Svc::TlmPacketizerTester tester;
    tester.duplicateChannelIdMatchingSizeTest();
}

TEST(TestNominal, ChannelInMaxPacketsTest) {
    REQUIREMENT("TPK-001");
    TEST_CASE(100.1.79, "Channel present in MAX_PACKETIZER_PACKETS packets fills every packet and reads back");
    Svc::TlmPacketizerTester tester;
    tester.channelInMaxPacketsTest();
}

TEST(TestNominal, FullComBufferPacketTest) {
    REQUIREMENT("TPK-005");
    TEST_CASE(100.1.80, "Packet filling the com buffer exactly round-trips its last-offset channel");
    Svc::TlmPacketizerTester tester;
    tester.fullComBufferPacketTest();
}

TEST(TestOffNominal, OversizedPacketTest) {
    TEST_CASE(100.2.7, "Packet one byte larger than the com buffer asserts at setPacketList");
    Svc::TlmPacketizerTester tester;
    tester.oversizedPacketTest();
}

TEST(TestOffNominal, PacketLevelLimitTest) {
    REQUIREMENT("TPK-005");
    TEST_CASE(100.2.12, "Packet level one past the highest configurable group asserts at setPacketList");
    Svc::TlmPacketizerTester tester;
    tester.packetLevelLimitTest();
}

TEST(TestNominal, SetLevelLimitTest) {
    REQUIREMENT("TPK-005");
    TEST_CASE(100.1.81, "SET_LEVEL with the highest configurable group");
    Svc::TlmPacketizerTester tester;
    tester.setLevelLimitTest();
}

TEST(TestOffNominal, DuplicateChannelIdConflictingSizeTest) {
    TEST_CASE(100.2.3, "Duplicate channel ID across packets with conflicting size");
    Svc::TlmPacketizerTester tester;
    tester.duplicateChannelIdConflictingSizeTest();
}

TEST(TestOffNominal, OversizedChannelTest) {
    TEST_CASE(100.2.4, "Oversized channel value is rejected with a warning event");
    Svc::TlmPacketizerTester tester;
    tester.oversizedChannelTest();
}

TEST(TestNominal, EmptyPacketTest) {
    REQUIREMENT("TPK-007");
    TEST_CASE(100.1.14, "Packet specification with no channels is accepted");
    Svc::TlmPacketizerTester tester;
    tester.emptyPacketTest();
}

TEST(TestOffNominal, NullChannelListTest) {
    TEST_CASE(100.2.5, "Non-empty packet with nullptr channel list is rejected");
    Svc::TlmPacketizerTester tester;
    tester.nullChannelListTest();
}

TEST(TestNominal, TlmGetTest) {
    REQUIREMENT("TPK-003");
    TEST_CASE(100.1.8, "Get telemetry channel");
    Svc::TlmPacketizerTester tester;
    tester.getChannelValueTest();
}
TEST(TestNominal, configuredTelemetryGroupsTests) {
    REQUIREMENT("TPK-006");
    REQUIREMENT("TPK-005");
    TEST_CASE(100.1.9, "Configure Telem Send Levels and Rates");
    Svc::TlmPacketizerTester tester;
    tester.configuredTelemetryGroupsTests();
}
TEST(TestNominal, advancedControlGroupTests) {
    REQUIREMENT("TPK-005");
    TEST_CASE(100.1.10, "Control enable sections and groups");
    Svc::TlmPacketizerTester tester;
    tester.advancedControlGroupTests();
}

TEST(TestNominal, sectionEnabledParameterTest) {
    REQUIREMENT("TPK-005");
    TEST_CASE(100.1.11, "Test Section Enabled Parameter");
    Svc::TlmPacketizerTester tester;
    tester.sectionEnabledParameterTest();
}

TEST(TestNominal, sectionConfigParameterTest) {
    REQUIREMENT("TPK-005");
    TEST_CASE(100.1.12, "Test Section Config Parameter");
    Svc::TlmPacketizerTester tester;
    tester.sectionConfigParameterTest();
}

TEST(TestNominal, PerPacketOverrideTest) {
    REQUIREMENT("TPK-008");
    TEST_CASE(100.1.15, "Per-packet OVERRIDE_PACKET_SEND(SEND_NEVER) override silences a single packet/section");
    Svc::TlmPacketizerTester tester;
    tester.perPacketOverrideTest();
}

TEST(TestNominal, PerPacketCommandsTest) {
    REQUIREMENT("TPK-008");
    REQUIREMENT("TPK-012");
    TEST_CASE(100.1.16, "Per-packet commands update overrides + mirror out packetOverrideOut");
    Svc::TlmPacketizerTester tester;
    tester.perPacketCommandsTest();
}

TEST(TestNominal, ConfigInReloadTest) {
    REQUIREMENT("TPK-010");
    TEST_CASE(100.1.17, "packetOverrideIn reload applies overrides to the volatile table without echo");
    Svc::TlmPacketizerTester tester;
    tester.configInReloadTest();
}

TEST(TestNominal, GetPacketConfigTest) {
    REQUIREMENT("TPK-008");
    TEST_CASE(100.1.18, "GET_PACKET_CONFIG reports effective config; unknown id warns");
    Svc::TlmPacketizerTester tester;
    tester.getPacketConfigTest();
}

TEST(TestNominal, GroupRatesFollowThroughSendOverrideTest) {
    REQUIREMENT("TPK-005");
    TEST_CASE(100.1.19, "Send-state override leaves rates following the group (no seeding)");
    Svc::TlmPacketizerTester tester;
    tester.groupRatesFollowThroughSendOverrideTest();
}

TEST(TestNominal, ClearPacketOverrideTest) {
    REQUIREMENT("TPK-009");
    REQUIREMENT("TPK-012");
    TEST_CASE(100.1.20, "CLEAR_PACKET_OVERRIDE reverts to group behavior and mirrors the clear");
    Svc::TlmPacketizerTester tester;
    tester.clearPacketOverrideTest();
}

TEST(TestNominal, MirrorAllocFailTest) {
    REQUIREMENT("TPK-012");
    TEST_CASE(100.1.21, "Mirror allocation failure answers EXECUTION_ERROR and leaves the override untouched");
    Svc::TlmPacketizerTester tester;
    tester.mirrorAllocFailTest();
}

TEST(TestNominal, MirrorReturnTest) {
    REQUIREMENT("TPK-010");
    TEST_CASE(100.2.6, "A packetOverrideOut mirror buffer returned on packetOverrideReturnIn is deallocated");
    Svc::TlmPacketizerTester tester;
    tester.mirrorReturnTest();
}

TEST(TestNominal, ConfigInClearReloadTest) {
    REQUIREMENT("TPK-010");
    TEST_CASE(100.1.22, "packetOverrideIn GROUP_DEFAULT reload reverts a packet to group behavior");
    Svc::TlmPacketizerTester tester;
    tester.configInClearReloadTest();
}

TEST(TestNominal, ConfigInMalformedReloadTest) {
    REQUIREMENT("TPK-011");
    TEST_CASE(
        100.1.23,
        "Malformed packetOverrideIn reload emits ConfigReloadFailed; buffer is returned on packetOverrideReturnOut");
    Svc::TlmPacketizerTester tester;
    tester.configInMalformedReloadTest();
}

TEST(TestNominal, SendStateResolutionTest) {
    REQUIREMENT("TPK-008");
    TEST_CASE(100.1.24, "SEND_NEVER packet override stays silent in a SEND_ALWAYS group");
    Svc::TlmPacketizerTester tester;
    tester.sendStateResolutionTest();
}

TEST(TestNominal, StaleParameterShapeTest) {
    TEST_CASE(100.1.25, "SECTION_CONFIGS value of a different serialized shape is rejected at load");
    Svc::TlmPacketizerTester tester;
    tester.staleParameterShapeTest();
}

TEST(TestNominal, GroupSendCommandTest) {
    REQUIREMENT("TPK-005");
    TEST_CASE(100.1.26, "CONFIGURE_GROUP_SEND responds, events and telemeters; out-of-range group is rejected");
    Svc::TlmPacketizerTester tester;
    tester.groupSendCommandTest();
}

TEST(TestNominal, MembershipCapacityExactTest) {
    REQUIREMENT("TPK-013");
    TEST_CASE(100.1.27, "Exactly MAX_PACKETIZER_MEMBERSHIPS channel entries are accepted");
    Svc::TlmPacketizerTester tester;
    tester.membershipCapacityExactTest();
}

TEST(TestOffNominal, MembershipOverflowTest) {
    REQUIREMENT("TPK-013");
    TEST_CASE(100.2.8, "One channel entry over MAX_PACKETIZER_MEMBERSHIPS asserts with the total needed");
    Svc::TlmPacketizerTester tester;
    tester.membershipOverflowTest();
}

TEST(TestOffNominal, PacketsPastLimitTest) {
    TEST_CASE(100.2.10, "MAX_PACKETIZER_PACKETS packets are accepted; one packet more asserts");
    Svc::TlmPacketizerTester tester;
    tester.packetsPastLimitTest();
}

TEST(TestOffNominal, ChannelsPastLimitTest) {
    TEST_CASE(100.2.11, "MAX_PACKETIZER_CHANNELS distinct channels are accepted; one channel more asserts");
    Svc::TlmPacketizerTester tester;
    tester.channelsPastLimitTest();
}

TEST(TestNominal, OmittedChannelsUseNoPoolEntryTest) {
    TEST_CASE(100.1.28, "Omitted channels take a channel slot and no membership");
    Svc::TlmPacketizerTester tester;
    tester.omittedChannelsUseNoPoolEntryTest();
}

TEST(TestNominal, ChannelInTwoPacketsTest) {
    REQUIREMENT("TPK-001");
    TEST_CASE(100.1.29, "A channel listed in two packets is written to both");
    Svc::TlmPacketizerTester tester;
    tester.channelInTwoPacketsTest();
}

TEST(TestNominal, ChannelTwiceInOnePacketTest) {
    REQUIREMENT("TPK-001");
    TEST_CASE(100.1.30, "A channel listed twice in one packet is written at both offsets");
    Svc::TlmPacketizerTester tester;
    tester.channelTwiceInOnePacketTest();
}

TEST(TestNominal, TlmGetFirstMembershipTest) {
    REQUIREMENT("TPK-003");
    TEST_CASE(100.1.31, "TlmGet reads from the first packet listing the channel");
    Svc::TlmPacketizerTester tester;
    tester.tlmGetFirstMembershipTest();
}

TEST(TestNominal, TlmGetOmittedChannelTest) {
    REQUIREMENT("TPK-003");
    TEST_CASE(100.1.32, "TlmGet of an omitted channel is invalid without NoChan");
    Svc::TlmPacketizerTester tester;
    tester.tlmGetOmittedChannelTest();
}

TEST(TestNominal, IgnoreOmitListTest) {
    TEST_CASE(100.1.33, "IGNORE_OMIT_LIST gives omitted channels no channel slot");
    Svc::TlmPacketizerTester tester;
    tester.ignoreOmitListTest();
}

TEST(TestNominal, DeprecatedSetPacketListTest) {
    TEST_CASE(100.1.34, "Deprecated setPacketList overload with startLevel configures the same packets");
    Svc::TlmPacketizerTester tester;
    tester.deprecatedSetPacketListTest();
}

TEST(TestOffNominal, PortsBeforeSetPacketListAssertTest) {
    TEST_CASE(100.2.9, "TlmRecv, TlmGet and Run assert before setPacketList");
    Svc::TlmPacketizerTester tester;
    tester.portsBeforeSetPacketListAssertTest();
}

TEST(TlmPacketizerRules, Random) {
    COMMENT("Random dispatch of the Packets rules against a shadow model, with only the first PktSend port connected");
    REQUIREMENT("TPK-001");
    REQUIREMENT("TPK-002");
    REQUIREMENT("TPK-003");
    REQUIREMENT("TPK-004");
    REQUIREMENT("TPK-008");
    REQUIREMENT("TPK-009");
    REQUIREMENT("TPK-012");
    STest::Random::seed();
    Svc::TlmPacketizerTester tester(false);
    tester.runRandomRules(20000);
}

int main(int argc, char* argv[]) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
