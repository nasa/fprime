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

TEST(AutoConnect, AutoConnectOnAfterLoopExit) {
    REQUIREMENT("TCP-SERVER-COMP-002");
    REQUIREMENT("TCP-SERVER-COMP-016");
    Drv::TcpServerTester tester;
    tester.test_automatic_open_after_loop_exit();
}

TEST(Boundary, TcpServerSendTimeoutMicroseconds) {
    REQUIREMENT("TCP-SERVER-COMP-003");
    COMMENT("send_timeout_microseconds at the limit (999999) and one past the limit (1000000)");
    Drv::TcpServerTester tester;
    tester.test_send_timeout_boundary();
}

TEST(Boundary, TcpServerReceiveSize) {
    REQUIREMENT("TCP-SERVER-COMP-002");
    REQUIREMENT("TCP-SERVER-COMP-003");
    COMMENT("Message at the receive buffer size and one byte past the receive buffer size");
    Drv::TcpServerTester tester;
    tester.test_receive_size_boundary();
}

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
