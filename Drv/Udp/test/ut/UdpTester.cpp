// ======================================================================
// \title  UdpTester.cpp
// \author mstarch
// \brief  cpp file for UdpTester for Udp
//
// \copyright
// Copyright 2009-2015, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================
#include "UdpTester.hpp"
#include <sys/socket.h>
#include <sys/time.h>
#include <Drv/Ip/test/ut/PortSelector.hpp>
#include <Drv/Ip/test/ut/SocketTestHelper.hpp>
#include "Os/Console.hpp"
#include "STest/Pick/Pick.hpp"

Os::Console logger;

namespace Drv {

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

void UdpTester::test_with_loop(U32 iterations, bool recv_thread, bool send_only) {
    U8 buffer[sizeof(m_data_storage)] = {};
    Drv::SocketIpStatus status1 = Drv::SOCK_SUCCESS;
    Drv::SocketIpStatus status2 = Drv::SOCK_SUCCESS;
    Drv::SocketDescriptor udp2_fd;

    U16 port1 = Drv::Test::get_free_port(true);
    ASSERT_NE(0, port1);
    U16 port2 = port1;
    uint8_t attempt_to_find_available_port = std::numeric_limits<uint8_t>::max();

    while ((port1 == port2) && attempt_to_find_available_port > 0) {
        port2 = Drv::Test::get_free_port(true);
        ASSERT_NE(0, port2);
        --attempt_to_find_available_port;
    }
    if (port2 == port1) {
        GTEST_SKIP() << "Could not find two unique and available UDP ports. SKipping test.";
    }
    ASSERT_NE(port1, port2);

    // Configure the component
    this->component.configureSend("127.0.0.1", port1, 0, 100);
    if (not send_only) {
        this->component.configureRecv("127.0.0.1", port2);
    }
    // Start up a receive thread
    if (recv_thread) {
        Os::TaskString name("receiver thread");
        this->component.start(name, Os::Task::TASK_PRIORITY_DEFAULT, Os::Task::TASK_DEFAULT);
    }

    // Loop through a bunch of client disconnects
    for (U32 i = 0; i < iterations; i++) {
        Drv::UdpSocket udp2;
        FwSizeType size = sizeof(m_data_storage);

        // Not testing with reconnect thread, we will need to open ourselves
        if (not recv_thread) {
            status1 = this->component.open();

            EXPECT_EQ(status1, Drv::SOCK_SUCCESS)
                << "UDP socket open error: " << strerror(errno) << "Port1: " << port1 << "Port2: " << port2;

        } else {
            EXPECT_TRUE(this->wait_on_change(this->component.getSocketHandler(), true,
                                             Drv::Test::get_configured_delay_ms() / 10 + 1));
        }
        EXPECT_TRUE(this->component.isOpened());
        // Other side socket only receives when component is send-only
        if (not send_only) {
            udp2.configureSend("127.0.0.1", port2, 0, 100);
        }
        udp2.configureRecv("127.0.0.1", port1);
        status2 = udp2.open(udp2_fd);

        EXPECT_EQ(status2, Drv::SOCK_SUCCESS) << "UDP socket open error: " << strerror(errno) << std::endl
                                              << "Port1: " << port1 << std::endl
                                              << "Port2: " << port2 << std::endl;

        // If all the opens worked, then run this
        if ((Drv::SOCK_SUCCESS == status1) && (Drv::SOCK_SUCCESS == status2) && (this->component.isOpened())) {
            // Force the sockets not to hang, if at all possible
            Drv::Test::force_recv_timeout(this->component.m_descriptor.fd, this->component.getSocketHandler());
            Drv::Test::force_recv_timeout(udp2_fd.fd, udp2);
            m_data_buffer.setSize(sizeof(m_data_storage));
            size = Drv::Test::fill_random_buffer(m_data_buffer);
            Drv::ByteStreamStatus status = invoke_to_send(0, m_data_buffer);
            EXPECT_EQ(status, ByteStreamStatus::OP_OK);
            Drv::Test::receive_all(udp2, udp2_fd, buffer, size);
            Drv::Test::validate_random_buffer(m_data_buffer, buffer);
            // If receive thread is live, try the other way
            if (recv_thread and not send_only) {
                m_spinner = false;
                U8* send_data = nullptr;
                FwSizeType send_size = 0;
                {
                    Os::ScopeLock lock(m_buffer_lock);
                    m_data_buffer.setSize(sizeof(m_data_storage));
                    send_data = m_data_buffer.getData();
                    send_size = m_data_buffer.getSize();
                }
                status2 = udp2.send(udp2_fd, send_data, send_size);
                EXPECT_EQ(status2, Drv::SOCK_SUCCESS) << "On iteration: " << i;
                for (U32 wait = 0; (wait < 1000) && (not m_spinner); wait++) {
                    Os::Task::delay(Fw::TimeInterval(0, 10000));
                }
                EXPECT_TRUE(m_spinner) << "Timed out waiting for receive";
            }
        }
        // Properly stop the client on the last iteration
        if (((1 + i) == iterations) && recv_thread) {
            this->component.stop();
            this->component.join();
        } else {
            this->component.close();
        }
        udp2.close(udp2_fd);
    }
    ASSERT_from_ready_SIZE(iterations);
}

bool UdpTester::wait_on_change(Drv::IpSocket& socket, bool open, U32 iterations) {
    for (U32 i = 0; i < iterations; i++) {
        if (open == this->component.isOpened()) {
            return true;
        }
        Os::Task::delay(Fw::TimeInterval(0, 10000));
    }
    return false;
}

UdpTester ::UdpTester()
    : UdpGTestBase("Tester", MAX_HISTORY_SIZE),
      component("Udp"),
      m_data_buffer(m_data_storage, sizeof(m_data_storage)),
      m_spinner(true),
      m_capture(false) {
    this->initComponents();
    this->connectPorts();
    ::memset(m_data_storage, 0, sizeof(m_data_storage));
}

UdpTester ::~UdpTester() {}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void UdpTester ::test_basic_messaging() {
    test_with_loop(1);
}

void UdpTester ::test_multiple_messaging() {
    test_with_loop(100);
}

void UdpTester ::test_basic_unidirectional_messaging() {
    test_with_loop(1, false, true);
}

void UdpTester ::test_multiple_unidirectional_messaging() {
    test_with_loop(100, false, true);
}

void UdpTester ::test_receive_thread() {
    test_with_loop(1, true);
}

void UdpTester ::test_advanced_reconnect() {
    test_with_loop(10, true);  // Up to 10 * RECONNECT_MS
}

void UdpTester ::test_buffer_deallocation() {
    U8 data[1];
    Fw::Buffer buffer(data, sizeof(data));
    this->invoke_to_recvReturnIn(0, buffer);
    ASSERT_from_deallocate_SIZE(1);  // incoming buffer should be deallocated
    ASSERT_EQ(this->fromPortHistory_deallocate->at(0).fwBuffer.getData(), data);
    ASSERT_EQ(this->fromPortHistory_deallocate->at(0).fwBuffer.getSize(), sizeof(data));
}

void UdpTester ::test_send_timeout_boundary() {
    // Largest microseconds value accepted by configureSend
    const U32 MAX_TIMEOUT_MICROSECONDS = 999999;
    U8 received[sizeof(m_data_storage)] = {};
    Drv::UdpSocket receiver;
    Drv::SocketDescriptor receiver_fd;
    ASSERT_EQ(receiver.configureRecv("127.0.0.1", 0), Drv::SOCK_SUCCESS);
    ASSERT_EQ(receiver.open(receiver_fd), Drv::SOCK_SUCCESS);

    // At the limit: configuration is accepted and applied to the opened socket
    ASSERT_EQ(this->component.configureSend("127.0.0.1", receiver.getRecvPort(), 0, MAX_TIMEOUT_MICROSECONDS),
              Drv::SOCK_SUCCESS);
    ASSERT_EQ(this->component.open(), Drv::SOCK_SUCCESS);
    ASSERT_from_ready_SIZE(1);

    struct timeval timeout = {};
    socklen_t timeout_size = sizeof(timeout);
    ASSERT_EQ(::getsockopt(this->component.m_descriptor.fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, &timeout_size), 0);
    // The operating system may round the timeout up to its clock tick, allow up to 10ms (100Hz tick)
    const U64 timeout_microseconds = (static_cast<U64>(timeout.tv_sec) * 1000000) + static_cast<U64>(timeout.tv_usec);
    ASSERT_GE(timeout_microseconds, MAX_TIMEOUT_MICROSECONDS);
    ASSERT_LE(timeout_microseconds, MAX_TIMEOUT_MICROSECONDS + 10000);

    // The socket configured at the limit carries data
    Drv::Test::force_recv_timeout(receiver_fd.fd, receiver);
    m_data_buffer.setSize(sizeof(m_data_storage));
    const FwSizeType size = Drv::Test::fill_random_buffer(m_data_buffer);
    ASSERT_EQ(invoke_to_send(0, m_data_buffer), ByteStreamStatus::OP_OK);
    Drv::Test::receive_all(receiver, receiver_fd, received, size);
    Drv::Test::validate_random_buffer(m_data_buffer, received);

    this->component.close();
    receiver.close(receiver_fd);

    // One past the limit: configuration is rejected with an assertion
    ASSERT_DEATH_IF_SUPPORTED(this->component.configureSend("127.0.0.1", 50000, 0, MAX_TIMEOUT_MICROSECONDS + 1),
                              "Assert: .*UdpSocket");
}

void UdpTester ::send_and_check_received(Drv::UdpSocket& sender,
                                         Drv::SocketDescriptor& sender_fd,
                                         FwSizeType datagram_size,
                                         FwSizeType expected_size) {
    std::vector<U8> datagram(datagram_size);
    Drv::Test::fill_random_data(datagram.data(), datagram_size);
    {
        Os::ScopeLock lock(m_buffer_lock);
        m_captured_data.clear();
        m_captured_sizes.clear();
    }
    ASSERT_EQ(sender.send(sender_fd, datagram.data(), datagram_size), Drv::SOCK_SUCCESS);
    // Wait for the receive thread to deliver the datagram
    bool complete = false;
    for (U32 wait = 0; (wait < 1000) && (not complete); wait++) {
        Os::Task::delay(Fw::TimeInterval(0, 10000));
        Os::ScopeLock lock(m_buffer_lock);
        complete = not m_captured_sizes.empty();
    }
    Os::ScopeLock lock(m_buffer_lock);
    ASSERT_TRUE(complete) << "Timed out waiting for a datagram of " << datagram_size << " bytes";
    ASSERT_EQ(m_captured_sizes, std::vector<FwSizeType>({expected_size}));
    datagram.resize(expected_size);
    ASSERT_EQ(m_captured_data, datagram);
}

void UdpTester ::test_receive_size_boundary() {
    // Receive buffer size configured for this test
    const FwSizeType RECEIVE_SIZE = 64;
    Drv::UdpSocket sender;
    Drv::SocketDescriptor sender_fd;
    m_capture = true;
    ASSERT_EQ(this->component.configureRecv("127.0.0.1", 0, RECEIVE_SIZE), Drv::SOCK_SUCCESS);
    Os::TaskString name("receiver thread");
    this->component.start(name, Os::Task::TASK_PRIORITY_DEFAULT, Os::Task::TASK_DEFAULT);
    ASSERT_TRUE(
        this->wait_on_change(this->component.getSocketHandler(), true, Drv::Test::get_configured_delay_ms() / 10 + 1));
    ASSERT_EQ(sender.configureSend("127.0.0.1", this->component.getRecvPort(), 0, 100), Drv::SOCK_SUCCESS);
    ASSERT_EQ(sender.open(sender_fd), Drv::SOCK_SUCCESS);

    // At the limit: a datagram of exactly the receive size arrives whole
    this->send_and_check_received(sender, sender_fd, RECEIVE_SIZE, RECEIVE_SIZE);
    // One past the limit: the buffer is filled but not overrun, the byte that does not fit is discarded
    this->send_and_check_received(sender, sender_fd, RECEIVE_SIZE + 1, RECEIVE_SIZE);

    this->component.stop();
    this->component.join();
    sender.close(sender_fd);

    // Every receive buffer was requested at the configured receive size
    ASSERT_GE(this->fromPortHistory_allocate->size(), 2U);
    for (FwSizeType i = 0; i < this->fromPortHistory_allocate->size(); i++) {
        ASSERT_EQ(this->fromPortHistory_allocate->at(i).size, RECEIVE_SIZE);
    }
}

void UdpTester ::test_send_size_boundary() {
#if defined TGT_OS_TYPE_LINUX
    // Largest UDP payload: 65535 less the IPv4 header (20 bytes) and the UDP header (8 bytes)
    const FwSizeType MAX_DATAGRAM_SIZE = 65507;
    std::vector<U8> datagram(MAX_DATAGRAM_SIZE + 1);
    std::vector<U8> received(MAX_DATAGRAM_SIZE + 1);
    Drv::Test::fill_random_data(datagram.data(), datagram.size());
    Drv::UdpSocket receiver;
    Drv::SocketDescriptor receiver_fd;
    ASSERT_EQ(receiver.configureRecv("127.0.0.1", 0), Drv::SOCK_SUCCESS);
    ASSERT_EQ(receiver.open(receiver_fd), Drv::SOCK_SUCCESS);
    Drv::Test::force_recv_timeout(receiver_fd.fd, receiver);
    ASSERT_EQ(this->component.configureSend("127.0.0.1", receiver.getRecvPort(), 0, 100), Drv::SOCK_SUCCESS);
    ASSERT_EQ(this->component.open(), Drv::SOCK_SUCCESS);

    // At the limit: the datagram is sent and arrives whole
    Fw::Buffer at_limit(datagram.data(), MAX_DATAGRAM_SIZE);
    ASSERT_EQ(invoke_to_send(0, at_limit), ByteStreamStatus::OP_OK);
    FwSizeType received_size = received.size();
    ASSERT_EQ(receiver.recv(receiver_fd, received.data(), received_size), Drv::SOCK_SUCCESS);
    ASSERT_EQ(received_size, MAX_DATAGRAM_SIZE);
    Drv::Test::validate_random_data(received.data(), datagram.data(), MAX_DATAGRAM_SIZE);

    // One past the limit: the send is refused and nothing is transmitted
    Fw::Buffer past_limit(datagram.data(), MAX_DATAGRAM_SIZE + 1);
    ASSERT_EQ(invoke_to_send(0, past_limit), ByteStreamStatus::OTHER_ERROR);
    received_size = received.size();
    ASSERT_EQ(receiver.recv(receiver_fd, received.data(), received_size), Drv::SOCK_NO_DATA_AVAILABLE);

    this->component.close();
    receiver.close(receiver_fd);
#else
    GTEST_SKIP() << "Maximum loopback datagram size is only known on Linux";
#endif
}

void UdpTester ::test_ephemeral_receive_and_reply() {
    U8 request[] = {0xDE, 0xAD, 0xBE, 0xEF};
    U8 reply[] = {0xC0, 0xFF, 0xEE};
    U8 received[sizeof(request)] = {};
    Drv::UdpSocket peer;
    Drv::SocketDescriptor peer_fd;

    // Receive on an ephemeral port, reply to the source of the last datagram received
    ASSERT_EQ(this->component.configureSend("127.0.0.1", 0, 0, 100), Drv::SOCK_SUCCESS);
    ASSERT_EQ(this->component.configureRecv("127.0.0.1", 0), Drv::SOCK_SUCCESS);
    ASSERT_EQ(this->component.getRecvPort(), 0);
    ASSERT_EQ(this->component.open(), Drv::SOCK_SUCCESS);
    const U16 port = this->component.getRecvPort();
    ASSERT_NE(port, 0) << "Ephemeral port was not reported after open";
    Drv::Test::force_recv_timeout(this->component.m_descriptor.fd, this->component.getSocketHandler());

    ASSERT_EQ(peer.configureSend("127.0.0.1", port, 0, 100), Drv::SOCK_SUCCESS);
    ASSERT_EQ(peer.configureRecv("127.0.0.1", 0), Drv::SOCK_SUCCESS);
    ASSERT_EQ(peer.open(peer_fd), Drv::SOCK_SUCCESS);
    Drv::Test::force_recv_timeout(peer_fd.fd, peer);

    // Nothing has been received: there is no destination for a send
    Fw::Buffer reply_buffer(reply, sizeof(reply));
    ASSERT_EQ(invoke_to_send(0, reply_buffer), ByteStreamStatus::OTHER_ERROR);

    // A datagram sent to the reported port is received
    ASSERT_EQ(peer.send(peer_fd, request, sizeof(request)), Drv::SOCK_SUCCESS);
    FwSizeType size = sizeof(received);
    ASSERT_EQ(this->component.recv(received, size), Drv::SOCK_SUCCESS);
    ASSERT_EQ(size, sizeof(request));
    Drv::Test::validate_random_data(received, request, sizeof(request));

    // The reply goes to the sender of that datagram
    ASSERT_EQ(invoke_to_send(0, reply_buffer), ByteStreamStatus::OP_OK);
    size = sizeof(received);
    ASSERT_EQ(peer.recv(peer_fd, received, size), Drv::SOCK_SUCCESS);
    ASSERT_EQ(size, sizeof(reply));
    Drv::Test::validate_random_data(received, reply, sizeof(reply));

    this->component.close();
    peer.close(peer_fd);
}

void UdpTester ::test_send_unopened() {
    U8 data[] = {1, 2, 3};
    Fw::Buffer buffer(data, sizeof(data));
    ASSERT_EQ(this->component.configureSend("127.0.0.1", 50000, 0, 100), Drv::SOCK_SUCCESS);

    // Automatic open disabled: the send cannot succeed until the user opens the socket
    this->component.setAutomaticOpen(false);
    ASSERT_EQ(invoke_to_send(0, buffer), ByteStreamStatus::OTHER_ERROR);
    ASSERT_FALSE(this->component.isOpened());

    // Automatic open enabled but not yet complete: the caller is told to retry
    this->component.setAutomaticOpen(true);
    ASSERT_EQ(invoke_to_send(0, buffer), ByteStreamStatus::SEND_RETRY);
    ASSERT_FALSE(this->component.isOpened());
    ASSERT_from_ready_SIZE(0);
}

void UdpTester ::test_receive_status() {
    const struct {
        Drv::SocketIpStatus socketStatus;
        ByteStreamStatus::T expected;
    } cases[] = {
        {Drv::SOCK_SUCCESS, ByteStreamStatus::OP_OK},
        {Drv::SOCK_NO_DATA_AVAILABLE, ByteStreamStatus::RECV_NO_DATA},
        {Drv::SOCK_READ_ERROR, ByteStreamStatus::OTHER_ERROR},
        {Drv::SOCK_DISCONNECTED, ByteStreamStatus::OTHER_ERROR},
    };
    m_capture = true;
    for (FwSizeType i = 0; i < FW_NUM_ARRAY_ELEMENTS(cases); i++) {
        // Ownership passes to from_recv_handler
        U8* data = new U8[1];
        Fw::Buffer buffer(data, 1);
        this->component.sendBuffer(buffer, cases[i].socketStatus);
        ASSERT_from_recv_SIZE(i + 1);
        ASSERT_EQ(this->fromPortHistory_recv->at(i).status, cases[i].expected);
        ASSERT_EQ(this->fromPortHistory_recv->at(i).buffer.getData(), data);
    }
}

// ----------------------------------------------------------------------
// Handlers for typed from ports
// ----------------------------------------------------------------------

void UdpTester ::from_recv_handler(const FwIndexType portNum,
                                   Fw::Buffer& recvBuffer,
                                   const ByteStreamStatus& recvStatus) {
    this->pushFromPortEntry_recv(recvBuffer, recvStatus);
    if (m_capture) {
        if (recvStatus == ByteStreamStatus::OP_OK) {
            Os::ScopeLock lock(m_buffer_lock);
            m_captured_sizes.push_back(recvBuffer.getSize());
            m_captured_data.insert(m_captured_data.end(), recvBuffer.getData(),
                                   recvBuffer.getData() + recvBuffer.getSize());
        }
    }
    // Make sure we can get to unblocking the spinner
    else if (recvStatus == ByteStreamStatus::OP_OK) {
        Os::ScopeLock lock(m_buffer_lock);
        EXPECT_EQ(m_data_buffer.getSize(), recvBuffer.getSize()) << "Invalid transmission size";
        Drv::Test::validate_random_buffer(m_data_buffer, recvBuffer.getData());
        m_spinner = true;
    }
    delete[] recvBuffer.getData();
}

Fw::Buffer UdpTester ::from_allocate_handler(const FwIndexType portNum, FwSizeType size) {
    this->pushFromPortEntry_allocate(size);
    Fw::Buffer buffer(new U8[size], size);
    m_data_buffer2 = buffer;
    return buffer;
}

}  // end namespace Drv
