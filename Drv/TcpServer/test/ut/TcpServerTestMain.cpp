// ----------------------------------------------------------------------
// TestMain.cpp
// ----------------------------------------------------------------------

#include "Fw/Test/UnitTest.hpp"
#include "TcpServerTester.hpp"

TEST(Nominal, TcpServerBufferDeallocation) {
    REQUIREMENT("TCP-SERVER-COMP-001");
    Drv::TcpServerTester tester;
    tester.test_buffer_deallocation();
}

TEST(Nominal, TcpServerBasicMessaging) {
    REQUIREMENT("TCP-SERVER-COMP-001");
    REQUIREMENT("TCP-SERVER-COMP-003");
    Drv::TcpServerTester tester;
    tester.test_basic_messaging();
}

TEST(Nominal, TcpServerBasicReceiveThread) {
    REQUIREMENT("TCP-SERVER-COMP-002");
    REQUIREMENT("TCP-SERVER-COMP-003");
    Drv::TcpServerTester tester;
    tester.test_receive_thread();
}

TEST(Reconnect, TcpServerMultiMessaging) {
    REQUIREMENT("TCP-SERVER-COMP-003");
    Drv::TcpServerTester tester;
    tester.test_multiple_messaging();
}

TEST(Reconnect, TcpServerReceiveThreadReconnect) {
    REQUIREMENT("TCP-SERVER-COMP-002");
    REQUIREMENT("TCP-SERVER-COMP-003");
    Drv::TcpServerTester tester;
    tester.test_advanced_reconnect();
}

TEST(AutoConnect, AutoConnectOnSendOff) {
    REQUIREMENT("TCP-SERVER-COMP-003");
    Drv::TcpServerTester tester;
    tester.test_no_automatic_send_connection();
}

TEST(AutoConnect, AutoConnectOnRecvOff) {
    REQUIREMENT("TCP-SERVER-COMP-003");
    Drv::TcpServerTester tester;
    tester.test_no_automatic_recv_connection();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
