// ======================================================================
// \title  TcpClientTester.cpp
// \author mstarch
// \brief  cpp file for TcpClientTester of TcpClient
//
// \copyright
// Copyright 2009-2015, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================
#include "TcpClientTester.hpp"
#include <Drv/Ip/test/ut/PortSelector.hpp>
#include <Drv/Ip/test/ut/SocketTestHelper.hpp>
#include <Os/Console.hpp>
#include "STest/Pick/Pick.hpp"

#include <sys/socket.h>
#include <sys/time.h>

Os::Console logger;

namespace Drv {

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

void TcpClientTester ::setup_helper(Drv::TcpServerSocket& server,
                                    Drv::SocketDescriptor& server_fd,
                                    bool recv_thread,
                                    bool reconnect,
                                    FwSizeType buffer_size) {
    Drv::SocketIpStatus serverStat = Drv::SOCK_SUCCESS;

    U16 port = 0;
    server.configure("127.0.0.1", port, 0, 100);

    serverStat = server.startup(server_fd);
    this->component.configure("127.0.0.1", server.getListenPort(), 0, 100, buffer_size);

    ASSERT_EQ(serverStat, SOCK_SUCCESS) << "TCP server startup error: " << strerror(errno) << std::endl
                                        << "Port: " << port << std::endl;

    // Start up a receive thread
    if (recv_thread) {
        Os::TaskString name("receiver thread");
        this->component.setAutomaticOpen(reconnect);
        this->component.start(name, Os::Task::TASK_PRIORITY_DEFAULT, Os::Task::TASK_DEFAULT);
    }
}

void TcpClientTester ::test_with_loop(U32 iterations, bool recv_thread) {
    U8 buffer[sizeof(m_data_storage)] = {};
    Drv::SocketIpStatus status1 = Drv::SOCK_SUCCESS;
    Drv::SocketIpStatus status2 = Drv::SOCK_SUCCESS;

    Drv::TcpServerSocket server;
    Drv::SocketDescriptor server_fd;
    setup_helper(server, server_fd, recv_thread, true);

    // Loop through a bunch of client disconnects
    for (U32 i = 0; i < iterations; i++) {
        FwSizeType size = sizeof(m_data_storage);

        // Not testing with reconnect thread, we will need to open ourselves
        if (not recv_thread) {
            status1 = this->component.open();
        } else {
            EXPECT_TRUE(this->wait_on_change(this->component.getSocketHandler(), true,
                                             Drv::Test::get_configured_delay_ms() / 10 + 1));
        }
        EXPECT_TRUE(this->component.isOpened());
        // fd has now been updated to be a value we need to keep track of
        status2 = server.open(server_fd);

        EXPECT_EQ(status1, Drv::SOCK_SUCCESS);
        EXPECT_EQ(status2, Drv::SOCK_SUCCESS);

        // If all the opens worked, then run this
        if ((Drv::SOCK_SUCCESS == status1) && (Drv::SOCK_SUCCESS == status2) && (this->component.isOpened())) {
            // Force the sockets not to hang, if at all possible
            Drv::Test::force_recv_timeout(this->component.m_descriptor.fd, this->component.getSocketHandler());
            Drv::Test::force_recv_timeout(server_fd.serverFd, server);
            m_data_buffer.setSize(sizeof(m_data_storage));
            size = Drv::Test::fill_random_buffer(m_data_buffer);
            Drv::ByteStreamStatus status = invoke_to_send(0, m_data_buffer);
            EXPECT_EQ(status, ByteStreamStatus::OP_OK);
            Drv::Test::receive_all(server, server_fd, buffer, size);
            Drv::Test::validate_random_buffer(m_data_buffer, buffer);
            // If receive thread is live, try the other way
            if (recv_thread) {
                m_spinner = false;
                U8* send_data = nullptr;
                FwSizeType send_size = 0;
                {
                    Os::ScopeLock lock(m_buffer_lock);
                    m_data_buffer.setSize(sizeof(m_data_storage));
                    send_data = m_data_buffer.getData();
                    send_size = m_data_buffer.getSize();
                }
                status2 = server.send(server_fd, send_data, send_size);
                EXPECT_EQ(status2, Drv::SOCK_SUCCESS);
                while (not m_spinner) {
                }
            }
        }
        // Properly stop the client on the last iteration
        if (((1 + i) == iterations) && recv_thread) {
            this->component.stop();
            this->component.join();
        } else {
            // Client should shut down to initiate a clean disconnect
            // This is because the server "can't know" if the client is done until
            // this shutdown is hit, or the server initiates the shutdown.
            this->component.shutdown();
            if (recv_thread) {
                // The receive thread owns the descriptor while running: it will close the
                // socket once it observes the disconnect. Wait for that close here.
                (void)this->wait_on_change(this->component.getSocketHandler(), false,
                                           Drv::Test::get_configured_delay_ms() / 10 + 1);
            } else {
                this->component.close();
            }
        }
        // Safe server shutdown after client
        Drv::Test::drain(server, server_fd);
        server.close(server_fd);
    }
    server.terminate(server_fd);
    ASSERT_from_ready_SIZE(iterations);
}

TcpClientTester ::TcpClientTester()
    : TcpClientGTestBase("Tester", MAX_HISTORY_SIZE),
      component("TcpClient"),
      m_data_buffer(m_data_storage, sizeof(m_data_storage)),
      m_spinner(true),
      m_capture(false) {
    this->initComponents();
    this->connectPorts();
    ::memset(m_data_storage, 0, sizeof(m_data_storage));
}

TcpClientTester ::~TcpClientTester() {}

bool TcpClientTester::wait_on_change(Drv::IpSocket& socket, bool open, U32 iterations) {
    for (U32 i = 0; i < iterations; i++) {
        if (open == this->component.isOpened()) {
            return true;
        }
        Os::Task::delay(Fw::TimeInterval(0, 10000));
    }
    return false;
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void TcpClientTester ::test_basic_messaging() {
    test_with_loop(1);
}

void TcpClientTester ::test_multiple_messaging() {
    test_with_loop(100);
}

void TcpClientTester ::test_receive_thread() {
    test_with_loop(1, true);
}

void TcpClientTester ::test_advanced_reconnect() {
    test_with_loop(10, true);  // Up to 10 * RECONNECT_MS
}

void TcpClientTester ::test_no_automatic_send_connection() {
    Drv::TcpServerSocket server;
    Drv::SocketDescriptor server_fd;
    this->setup_helper(server, server_fd, false, false);
    this->component.setAutomaticOpen(false);
    ASSERT_EQ(this->component.send(reinterpret_cast<const U8*>("a"), 1), Drv::SOCK_AUTO_CONNECT_DISABLED);
    ASSERT_FALSE(this->component.isOpened());
    // Clean-up even if the send worked
    Drv::Test::drain(server, server_fd);
    server.terminate(server_fd);
}

void TcpClientTester ::test_no_automatic_recv_connection() {
    Drv::TcpServerSocket server;
    Drv::SocketDescriptor server_fd;
    this->setup_helper(server, server_fd, true, false);
    // Wait for connection to not start
    EXPECT_FALSE(
        this->wait_on_change(this->component.getSocketHandler(), true, Drv::Test::get_configured_delay_ms() / 10 + 1));
    ASSERT_FALSE(this->component.isOpened());
    // Clean-up even if the thread (incorrectly) started
    this->component.stop();
    this->component.join();
    Drv::Test::drain(server, server_fd);
    server.terminate(server_fd);
}

void TcpClientTester ::test_buffer_deallocation() {
    U8 data[1];
    Fw::Buffer buffer(data, sizeof(data));
    this->invoke_to_recvReturnIn(0, buffer);
    ASSERT_from_deallocate_SIZE(1);  // incoming buffer should be deallocated
    ASSERT_EQ(this->fromPortHistory_deallocate->at(0).fwBuffer.getData(), data);
    ASSERT_EQ(this->fromPortHistory_deallocate->at(0).fwBuffer.getSize(), sizeof(data));
}

void TcpClientTester ::test_send_timeout_boundary() {
    // Largest microseconds value accepted by configure
    const U32 MAX_TIMEOUT_MICROSECONDS = 999999;
    U8 received[sizeof(m_data_storage)] = {};
    Drv::TcpServerSocket server;
    Drv::SocketDescriptor server_fd;
    server.configure("127.0.0.1", 0, 0, 100);
    ASSERT_EQ(server.startup(server_fd), Drv::SOCK_SUCCESS);

    // At the limit: configuration is accepted and applied to the opened socket
    ASSERT_EQ(this->component.configure("127.0.0.1", server.getListenPort(), 0, MAX_TIMEOUT_MICROSECONDS),
              Drv::SOCK_SUCCESS);
    ASSERT_EQ(this->component.open(), Drv::SOCK_SUCCESS);
    ASSERT_EQ(server.open(server_fd), Drv::SOCK_SUCCESS);
    ASSERT_from_ready_SIZE(1);

    struct timeval timeout = {};
    socklen_t timeout_size = sizeof(timeout);
    ASSERT_EQ(::getsockopt(this->component.m_descriptor.fd, SOL_SOCKET, SO_SNDTIMEO, &timeout, &timeout_size), 0);
    // The operating system may round the timeout up to its clock tick, allow up to 10ms (100Hz tick)
    const U64 timeout_microseconds = (static_cast<U64>(timeout.tv_sec) * 1000000) + static_cast<U64>(timeout.tv_usec);
    ASSERT_GE(timeout_microseconds, MAX_TIMEOUT_MICROSECONDS);
    ASSERT_LE(timeout_microseconds, MAX_TIMEOUT_MICROSECONDS + 10000);

    // The socket configured at the limit carries data
    Drv::Test::force_recv_timeout(server_fd.serverFd, server);
    m_data_buffer.setSize(sizeof(m_data_storage));
    const FwSizeType size = Drv::Test::fill_random_buffer(m_data_buffer);
    ASSERT_EQ(invoke_to_send(0, m_data_buffer), ByteStreamStatus::OP_OK);
    Drv::Test::receive_all(server, server_fd, received, size);
    Drv::Test::validate_random_buffer(m_data_buffer, received);

    this->component.shutdown();
    this->component.close();
    Drv::Test::drain(server, server_fd);
    server.close(server_fd);
    server.terminate(server_fd);

    // One past the limit: configuration is rejected with an assertion
    ASSERT_DEATH_IF_SUPPORTED(this->component.configure("127.0.0.1", 50000, 0, MAX_TIMEOUT_MICROSECONDS + 1),
                              "Assert: .*IpSocket");
}

void TcpClientTester ::send_and_check_received(Drv::TcpServerSocket& server,
                                               Drv::SocketDescriptor& server_fd,
                                               FwSizeType message_size,
                                               FwSizeType receive_size) {
    std::vector<U8> message(message_size);
    Drv::Test::fill_random_data(message.data(), message_size);
    {
        Os::ScopeLock lock(m_buffer_lock);
        m_captured_data.clear();
        m_captured_sizes.clear();
    }
    ASSERT_EQ(server.send(server_fd, message.data(), message_size), Drv::SOCK_SUCCESS);
    // Wait for the receive thread to deliver the whole message
    bool complete = false;
    for (U32 wait = 0; (wait < 1000) && (not complete); wait++) {
        Os::Task::delay(Fw::TimeInterval(0, 10000));
        Os::ScopeLock lock(m_buffer_lock);
        complete = m_captured_data.size() >= message_size;
    }
    Os::ScopeLock lock(m_buffer_lock);
    ASSERT_TRUE(complete) << "Timed out waiting for " << message_size << " bytes";
    // A stream may be split anywhere, so check the buffer limit rather than the exact split
    FwSizeType total = 0;
    for (FwSizeType size : m_captured_sizes) {
        ASSERT_GT(size, 0U);
        ASSERT_LE(size, receive_size);
        total += size;
    }
    ASSERT_EQ(total, message_size);
    ASSERT_GE(m_captured_sizes.size(), (message_size + receive_size - 1) / receive_size);
    ASSERT_EQ(m_captured_data, message);
}

void TcpClientTester ::test_receive_size_boundary() {
    // Receive buffer size configured for this test
    const FwSizeType RECEIVE_SIZE = 64;
    Drv::TcpServerSocket server;
    Drv::SocketDescriptor server_fd;
    m_capture = true;
    this->setup_helper(server, server_fd, true, true, RECEIVE_SIZE);
    ASSERT_TRUE(
        this->wait_on_change(this->component.getSocketHandler(), true, Drv::Test::get_configured_delay_ms() / 10 + 1));
    ASSERT_EQ(server.open(server_fd), Drv::SOCK_SUCCESS);

    // At the limit: a message of exactly the receive size arrives without overrunning a buffer
    this->send_and_check_received(server, server_fd, RECEIVE_SIZE, RECEIVE_SIZE);
    // One past the limit: no buffer is overrun, so the message needs at least two buffers
    this->send_and_check_received(server, server_fd, RECEIVE_SIZE + 1, RECEIVE_SIZE);

    this->component.stop();
    this->component.join();
    Drv::Test::drain(server, server_fd);
    server.close(server_fd);
    server.terminate(server_fd);

    // Every receive buffer was requested at the configured receive size
    ASSERT_GE(this->fromPortHistory_allocate->size(), 2U);
    for (FwSizeType i = 0; i < this->fromPortHistory_allocate->size(); i++) {
        ASSERT_EQ(this->fromPortHistory_allocate->at(i).size, RECEIVE_SIZE);
    }
}

// ----------------------------------------------------------------------
// Handler overrides for typed from ports
// ----------------------------------------------------------------------

void TcpClientTester ::from_recv_handler(const FwIndexType portNum,
                                         Fw::Buffer& recvBuffer,
                                         const ByteStreamStatus& ByteStreamStatus) {
    this->pushFromPortEntry_recv(recvBuffer, ByteStreamStatus);
    if (m_capture) {
        if (ByteStreamStatus == ByteStreamStatus::OP_OK) {
            Os::ScopeLock lock(m_buffer_lock);
            m_captured_sizes.push_back(recvBuffer.getSize());
            m_captured_data.insert(m_captured_data.end(), recvBuffer.getData(),
                                   recvBuffer.getData() + recvBuffer.getSize());
        }
    } else if (ByteStreamStatus == ByteStreamStatus::OP_OK) {
        // Make sure we can get to unblocking the spinner
        Os::ScopeLock lock(m_buffer_lock);
        EXPECT_EQ(m_data_buffer.getSize(), recvBuffer.getSize()) << "Invalid transmission size";
        Drv::Test::validate_random_buffer(m_data_buffer, recvBuffer.getData());
        m_data_buffer.setSize(0);
        m_spinner = true;
    }
    delete[] recvBuffer.getData();
}

Fw::Buffer TcpClientTester ::from_allocate_handler(const FwIndexType portNum, FwSizeType size) {
    this->pushFromPortEntry_allocate(size);
    Fw::Buffer buffer(new U8[size], size);
    m_data_buffer2 = buffer;
    return buffer;
}

}  // end namespace Drv
