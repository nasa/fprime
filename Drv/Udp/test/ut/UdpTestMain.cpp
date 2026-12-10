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

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
