// ======================================================================
// \title  FprimeRouterTestMain.cpp
// \author thomas-bc
// \brief  cpp file for FprimeRouter component test main function
// ======================================================================

#include "FprimeRouterTester.hpp"

#include <Fw/Test/UnitTest.hpp>

TEST(FprimeRouter, TestComInterface) {
    REQUIREMENT("SVC-ROUTER-001");
    REQUIREMENT("SVC-ROUTER-002");
    REQUIREMENT("SVC-ROUTER-007");
    COMMENT("Route a com packet");
    Svc::FprimeRouterTester tester;
    tester.testRouteComInterface();
}
TEST(FprimeRouter, TestFileInterface) {
    REQUIREMENT("SVC-ROUTER-001");
    REQUIREMENT("SVC-ROUTER-003");
    REQUIREMENT("SVC-ROUTER-006");
    COMMENT("Route a file packet");
    Svc::FprimeRouterTester tester;
    tester.testRouteFileInterface();
}
TEST(FprimeRouter, TestCommandSerializationError) {
    REQUIREMENT("SVC-ROUTER-005");
    REQUIREMENT("SVC-ROUTER-007");
    Svc::FprimeRouterTester tester;
    tester.testCommandSerializationError();
}

TEST(FprimeRouter, TestUnknownInterface) {
    REQUIREMENT("SVC-ROUTER-001");
    REQUIREMENT("SVC-ROUTER-004");
    REQUIREMENT("SVC-ROUTER-006");
    COMMENT("Route a packet of unknown type");
    Svc::FprimeRouterTester tester;
    tester.testRouteUnknownPacket();
}
TEST(FprimeRouter, TestRouteUnknownPacketUnconnected) {
    REQUIREMENT("SVC-ROUTER-004");
    REQUIREMENT("SVC-ROUTER-007");
    COMMENT("Attempt to route a packet of unknown type with no port connected");
    Svc::FprimeRouterTester tester(true);
    tester.testRouteUnknownPacketUnconnected();
}
TEST(FprimeRouter, TestBufferReturn) {
    REQUIREMENT("SVC-ROUTER-006");
    REQUIREMENT("SVC-ROUTER-007");
    COMMENT("Return a buffer via fileBufferReturnIn");
    Svc::FprimeRouterTester tester;
    tester.testBufferReturn();
}
TEST(FprimeRouter, TestCommandResponse) {
    COMMENT("Handle a command response (no-op)");
    Svc::FprimeRouterTester tester;
    tester.testCommandResponse();
}
TEST(FprimeRouter, TestFileContextRoundTrip) {
    REQUIREMENT("SVC-ROUTER-008");
    COMMENT("A file buffer's context is restored on fileBufferReturnIn");
    Svc::FprimeRouterTester tester;
    tester.testFileContextRoundTrip();
}
TEST(FprimeRouter, TestMultiBufferContextRoundTrip) {
    REQUIREMENT("SVC-ROUTER-008");
    COMMENT("Multiple outstanding buffers each restore their own context, out of order");
    Svc::FprimeRouterTester tester;
    tester.testMultiBufferContextRoundTrip();
}
TEST(FprimeRouter, TestFileOutContextTableFull) {
    REQUIREMENT("SVC-ROUTER-009");
    COMMENT("Overflowing the context table on the fileOut path emits an event and degrades gracefully");
    Svc::FprimeRouterTester tester;
    tester.testContextTableFull(Fw::ComPacketType::FW_PACKET_FILE);
}
TEST(FprimeRouter, TestUnknownDataOutContextTableFull) {
    REQUIREMENT("SVC-ROUTER-009");
    COMMENT("Overflowing the context table on the unknownDataOut path emits an event and degrades gracefully");
    Svc::FprimeRouterTester tester;
    tester.testContextTableFull(Fw::ComPacketType::FW_PACKET_UNKNOWN);
}
TEST(FprimeRouter, TestFileOutReturnDuringCall) {
    REQUIREMENT("SVC-ROUTER-006");
    REQUIREMENT("SVC-ROUTER-007");
    REQUIREMENT("SVC-ROUTER-008");
    COMMENT("A receiver returns the buffer from within the fileOut call");
    Svc::FprimeRouterTester tester;
    tester.testReturnDuringCall(Fw::ComPacketType::FW_PACKET_FILE);
}
TEST(FprimeRouter, TestUnknownDataOutReturnDuringCall) {
    REQUIREMENT("SVC-ROUTER-006");
    REQUIREMENT("SVC-ROUTER-007");
    REQUIREMENT("SVC-ROUTER-008");
    COMMENT("A receiver returns the buffer from within the unknownDataOut call");
    Svc::FprimeRouterTester tester;
    tester.testReturnDuringCall(Fw::ComPacketType::FW_PACKET_UNKNOWN);
}
TEST(FprimeRouter, TestFileOutContextTableLocked) {
    REQUIREMENT("SVC-ROUTER-008");
    COMMENT("The fileOut path and the buffer return lock the same mutex to access the context table");
    Svc::FprimeRouterTester tester;
    tester.testContextTableLocked(Fw::ComPacketType::FW_PACKET_FILE);
}
TEST(FprimeRouter, TestUnknownDataOutContextTableLocked) {
    REQUIREMENT("SVC-ROUTER-008");
    COMMENT("The unknownDataOut path and the buffer return lock the same mutex to access the context table");
    Svc::FprimeRouterTester tester;
    tester.testContextTableLocked(Fw::ComPacketType::FW_PACKET_UNKNOWN);
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
