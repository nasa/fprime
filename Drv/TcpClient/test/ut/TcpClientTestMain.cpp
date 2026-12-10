// ----------------------------------------------------------------------
// TestMain.cpp
// ----------------------------------------------------------------------

#include "Fw/Test/UnitTest.hpp"
#include "TcpClientTester.hpp"

TEST(Nominal, TcpClientBasicMessaging) {
    REQUIREMENT("TCP-CLIENT-COMP-001");
    REQUIREMENT("TCP-CLIENT-COMP-003");
    Drv::TcpClientTester tester;
    tester.test_basic_messaging();
}

TEST(Nominal, TcpClientBasicReceiveThread) {
    REQUIREMENT("TCP-CLIENT-COMP-002");
    REQUIREMENT("TCP-CLIENT-COMP-003");
    Drv::TcpClientTester tester;
    tester.test_receive_thread();
}

TEST(Nominal, TcpClientBufferDeallocation) {
    REQUIREMENT("TCP-CLIENT-COMP-001");
    Drv::TcpClientTester tester;
    tester.test_buffer_deallocation();
}

TEST(Reconnect, TcpClientMultiMessaging) {
    REQUIREMENT("TCP-CLIENT-COMP-003");
    Drv::TcpClientTester tester;
    tester.test_multiple_messaging();
}

TEST(Reconnect, TcpClientReceiveThreadReconnect) {
    REQUIREMENT("TCP-CLIENT-COMP-002");
    REQUIREMENT("TCP-CLIENT-COMP-003");
    Drv::TcpClientTester tester;
    tester.test_advanced_reconnect();
}

TEST(AutoConnect, AutoConnectOnSendOff) {
    REQUIREMENT("TCP-CLIENT-COMP-003");
    Drv::TcpClientTester tester;
    tester.test_no_automatic_send_connection();
}

TEST(AutoConnect, AutoConnectOnRecvOff) {
    REQUIREMENT("TCP-CLIENT-COMP-003");
    Drv::TcpClientTester tester;
    tester.test_no_automatic_recv_connection();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
