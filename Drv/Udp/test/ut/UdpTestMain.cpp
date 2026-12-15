// ----------------------------------------------------------------------
// TestMain.cpp
// ----------------------------------------------------------------------

#include "Fw/Test/UnitTest.hpp"
#include "UdpTester.hpp"

TEST(Nominal, UdpBasicMessaging) {
    REQUIREMENT("UDP-COMP-001");
    REQUIREMENT("UDP-COMP-003");
    Drv::UdpTester tester;
    tester.test_basic_messaging();
}

TEST(Nominal, UdpBasicUnidirectionalMessaging) {
    REQUIREMENT("UDP-COMP-001");
    REQUIREMENT("UDP-COMP-003");
    Drv::UdpTester tester;
    tester.test_basic_unidirectional_messaging();
}

TEST(Nominal, UdpBasicReceiveThread) {
    REQUIREMENT("UDP-COMP-002");
    REQUIREMENT("UDP-COMP-003");
    Drv::UdpTester tester;
    tester.test_receive_thread();
}

TEST(Reconnect, UdpMultiMessaging) {
    REQUIREMENT("UDP-COMP-003");
    Drv::UdpTester tester;
    tester.test_multiple_messaging();
}

TEST(Reconnect, UdpMultiUnidirectionalMessaging) {
    REQUIREMENT("UDP-COMP-003");
    Drv::UdpTester tester;
    tester.test_multiple_unidirectional_messaging();
}

TEST(Reconnect, UdpReceiveThreadReconnect) {
    REQUIREMENT("UDP-COMP-002");
    REQUIREMENT("UDP-COMP-003");
    Drv::UdpTester tester;
    tester.test_advanced_reconnect();
}

TEST(Reconnect, UdpBufferDeallocation) {
    REQUIREMENT("UDP-COMP-001");
    Drv::UdpTester tester;
    tester.test_buffer_deallocation();
}

TEST(Boundary, UdpSendTimeoutMicroseconds) {
    REQUIREMENT("UDP-COMP-003");
    COMMENT("send_timeout_microseconds at the limit (999999) and one past the limit (1000000)");
    Drv::UdpTester tester;
    tester.test_send_timeout_boundary();
}

TEST(Boundary, UdpReceiveSize) {
    REQUIREMENT("UDP-COMP-002");
    REQUIREMENT("UDP-COMP-003");
    COMMENT("Received datagram at the receive buffer size and one byte past the receive buffer size");
    Drv::UdpTester tester;
    tester.test_receive_size_boundary();
}

TEST(Boundary, UdpSendSize) {
    REQUIREMENT("UDP-COMP-003");
    COMMENT("Sent datagram at the maximum UDP payload size (65507) and one byte past it (65508)");
    Drv::UdpTester tester;
    tester.test_send_size_boundary();
}

TEST(Nominal, UdpEphemeralReceiveAndReply) {
    REQUIREMENT("UDP-COMP-003");
    COMMENT("Receive on an ephemeral port and reply to the sender of the last datagram");
    Drv::UdpTester tester;
    tester.test_ephemeral_receive_and_reply();
}

TEST(OffNominal, UdpSendUnopened) {
    REQUIREMENT("UDP-COMP-001");
    COMMENT("Send status when the socket has not been opened");
    Drv::UdpTester tester;
    tester.test_send_unopened();
}

TEST(OffNominal, UdpReceiveStatus) {
    REQUIREMENT("UDP-COMP-001");
    COMMENT("Socket receive status is reported on the recv port");
    Drv::UdpTester tester;
    tester.test_receive_status();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
