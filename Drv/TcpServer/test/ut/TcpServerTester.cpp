// ======================================================================
// \title  TcpServerTester.cpp
// \author mstarch
// \brief  cpp file for TcpServerTester for TcpServer
//
// \copyright
// Copyright 2009-2015, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================
#include "TcpServerTester.hpp"
#include <Drv/Ip/test/ut/PortSelector.hpp>
#include <Drv/Ip/test/ut/SocketTestHelper.hpp>
#include "Os/Console.hpp"
#include "Os/test/ut/interceptors/MutexTestInterceptor.hpp"
#include "STest/Pick/Pick.hpp"

#include <sys/socket.h>
#include <sys/time.h>

Os::Console logger;

namespace Drv {

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

void TcpServerTester ::setup_helper(bool recv_thread, bool reconnect, bool expect_started, FwSizeType buffer_size) {
    Drv::SocketIpStatus status1 = Drv::SOCK_SUCCESS;
    U16 port = 0;
    EXPECT_FALSE(component.isStarted());
    status1 = this->component.configure("127.0.0.1", port, 0, 100, buffer_size);
    EXPECT_EQ(status1, Drv::SOCK_SUCCESS);
    // Start up a receive thread
    if (recv_thread) {
        Os::TaskString name("receiver thread");
        this->component.setAutomaticOpen(reconnect);
        this->component.start(name, Os::Task::TASK_PRIORITY_DEFAULT, Os::Task::TASK_DEFAULT);
    }
    // Component should always launch the listening server on configure
    // The thread will retry if the configure fails. When we do not expect it to be started, we must wait for it to
    // stop.
    if (expect_started) {
        EXPECT_TRUE(this->wait_on_started(true, Drv::Test::get_configured_delay_ms() / 10 + 1));
        EXPECT_TRUE(component.isStarted());
    }
}

void TcpServerTester ::test_with_loop(U32 iterations, bool recv_thread) {
    U8 buffer[sizeof(m_data_storage)] = {};
    Drv::SocketIpStatus status1 = Drv::SOCK_SUCCESS;
    Drv::SocketIpStatus status2 = Drv::SOCK_SUCCESS;
    Drv::SocketDescriptor client_fd;

    this->setup_helper(recv_thread, recv_thread);

    // Loop through a bunch of client disconnects
    for (U32 i = 0; i < iterations && status1 == SOCK_SUCCESS; i++) {
        Drv::TcpClientSocket client;
        client.configure("127.0.0.1", this->component.getListenPort(), 0, 100);
        status2 = client.open(client_fd);
        EXPECT_EQ(status2, Drv::SocketIpStatus::SOCK_SUCCESS) << "Failed to connect client";
        FwSizeType size = sizeof(m_data_storage);

        // Not testing with reconnect thread, we will need to open ourselves
        if (not recv_thread) {
            status1 = this->component.open();
        } else {
            EXPECT_TRUE(this->wait_on_change(true, Drv::Test::get_configured_delay_ms() / 10 + 1))
                << "On iteration: " << i << " and receive thread: " << recv_thread;
        }
        EXPECT_TRUE(this->component.isOpened()) << "On iteration: " << i << " and receive thread: " << recv_thread;

        EXPECT_EQ(status1, Drv::SOCK_SUCCESS) << "On iteration: " << i << " and receive thread: " << recv_thread;
        EXPECT_EQ(status2, Drv::SOCK_SUCCESS) << "On iteration: " << i << " and receive thread: " << recv_thread;

        // If all the opens worked, then run this
        if ((Drv::SOCK_SUCCESS == status1) && (Drv::SOCK_SUCCESS == status2) && (this->component.isOpened())) {
            // Force the sockets not to hang, if at all possible
            Drv::Test::force_recv_timeout(this->component.m_descriptor.fd, this->component.getSocketHandler());
            Drv::Test::force_recv_timeout(client_fd.fd, client);
            m_data_buffer.setSize(sizeof(m_data_storage));
            size = Drv::Test::fill_random_buffer(m_data_buffer);
            Drv::ByteStreamStatus status = invoke_to_send(0, m_data_buffer);
            EXPECT_EQ(status, ByteStreamStatus::OP_OK)
                << "On iteration: " << i << " and receive thread: " << recv_thread;
            Drv::Test::receive_all(client, client_fd, buffer, size);
            EXPECT_EQ(status2, Drv::SOCK_SUCCESS)
                << "On iteration: " << i << " and receive thread: " << recv_thread << " and errno " << errno;
            EXPECT_EQ(size, m_data_buffer.getSize()) << "On iteration: " << i << " and receive thread: " << recv_thread;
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
                status2 = client.send(client_fd, send_data, send_size);
                EXPECT_EQ(status2, Drv::SOCK_SUCCESS)
                    << "On iteration: " << i << " and receive thread: " << recv_thread;
                if (status2 == Drv::SOCK_SUCCESS) {
                    for (U32 wait = 0; (wait < 1000) && (not m_spinner); wait++) {
                        Os::Task::delay(Fw::TimeInterval(0, 10000));
                    }
                    EXPECT_TRUE(m_spinner) << "Timed out waiting for receive";
                }
            }
        }

        // Properly stop the client on the last iteration
        if (((1 + i) == iterations) && recv_thread) {
            this->component.stop();
            this->component.join();
        } else {
            // Server initiates shutdown. It thus must drain its data until it receives
            // a socket disconnection. Then it can safely close.
            this->component.shutdown();
            if (recv_thread) {
                // The receive thread owns the descriptor while running: it drains the socket
                // and closes it once it observes the disconnect. Wait for that close here.
                (void)this->wait_on_change(false, Drv::Test::get_configured_delay_ms() / 10 + 1);
            } else {
                Drv::Test::drain(this->component.m_socket, this->component.m_descriptor);
                this->component.close();
            }
        }
        // Server should have shutdown cleanly and waited for this to be shut down.  It is safe
        // to release the file descriptor.
        client.close(client_fd);
    }
    this->component.terminate();
    ASSERT_from_ready_SIZE(iterations);
}

bool TcpServerTester::wait_on_change(bool open, U32 iterations) {
    for (U32 i = 0; i < iterations; i++) {
        if (open == this->component.isOpened()) {
            return true;
        }
        Os::Task::delay(Fw::TimeInterval(0, 10000));
    }
    return false;
}

bool TcpServerTester::wait_on_started(bool open, U32 iterations) {
    for (U32 i = 0; i < iterations; i++) {
        if (open == this->component.isStarted()) {
            return true;
        }
        Os::Task::delay(Fw::TimeInterval(0, 10000));
    }
    return false;
}

TcpServerTester ::TcpServerTester()
    : TcpServerGTestBase("Tester", MAX_HISTORY_SIZE),
      component("TcpServer"),
      m_data_buffer(m_data_storage, sizeof(m_data_storage)),
      m_spinner(true),
      m_capture(false) {
    this->initComponents();
    this->connectPorts();
    ::memset(m_data_storage, 0, sizeof(m_data_storage));
}

TcpServerTester ::~TcpServerTester() {
    this->component.stop();
    this->component.join();
}

// ----------------------------------------------------------------------
// Tests
// ----------------------------------------------------------------------

void TcpServerTester ::test_basic_messaging() {
    test_with_loop(1);
}

void TcpServerTester ::test_multiple_messaging() {
    test_with_loop(100);
}

void TcpServerTester ::test_receive_thread() {
    test_with_loop(1, true);
}

void TcpServerTester ::test_advanced_reconnect() {
    test_with_loop(10, true);  // Up to 10 * RECONNECT_MS
}

void TcpServerTester ::test_no_automatic_send_connection() {
    Drv::TcpClientSocket client;
    Drv::SocketDescriptor client_fd;

    // Set up the server without automatic connection, and don't expect it to stay started
    this->setup_helper(false, true, false);
    this->component.setAutomaticOpen(false);
    Drv::Test::force_recv_timeout(client_fd.fd, client);

    // Connect a client to the server so it is waiting in the "listen" queue
    client.configure("127.0.0.1", this->component.getListenPort(), 0, 100);
    ASSERT_EQ(client.open(client_fd), Drv::SOCK_SUCCESS);

    // Send a message from the server and ensure that the server is not opened
    ASSERT_EQ(this->component.send(reinterpret_cast<const U8*>("a"), 1), Drv::SOCK_AUTO_CONNECT_DISABLED);
    ASSERT_FALSE(this->component.isOpened());

    // Clean-up even if the send worked
    client.close(client_fd);
    this->component.terminate();
}

void TcpServerTester ::test_no_automatic_recv_connection() {
    Drv::TcpClientSocket client;
    Drv::SocketDescriptor client_fd;

    // Set up the server without automatic connection, and don't expect it to stay started
    this->setup_helper(true, false, false);

    // Connect a client to the server so it is waiting in the "listen" queue
    // The read thread should not automatically connect and will thus exit with a failure
    client.configure("127.0.0.1", this->component.getListenPort(), 0, 100);
    ASSERT_TRUE(this->wait_on_started(false, Drv::Test::get_configured_delay_ms() / 10 + 1));
    ASSERT_EQ(client.open(client_fd), Drv::SOCK_FAILED_TO_CONNECT);
    ASSERT_FALSE(this->component.isOpened());

    // Clean-up even if the receive worked
    client.close(client_fd);
    this->component.terminate();
}

void TcpServerTester ::test_automatic_open_after_loop_exit() {
    //! Turns automatic open on as soon as the read loop has read that it is off
    class SwitchOn : public Os::Test::MutexTestInterceptor {
      public:
        explicit SwitchOn(TcpServerComponentImpl& component) : m_component(component) {}
        Status release(Os::MutexInterface& real) override {
            const Status status = real.release();
            this->m_releases++;
            // One release each in startup(), running() and getAutomaticOpen()
            if (this->m_releases == 3) {
                this->m_component.setAutomaticOpen(true);
            } else if (this->m_releases == RELEASE_LIMIT) {
                // The read loop did not end as expected: stop it so the test fails instead of hanging
                this->m_stopped = true;
                this->m_component.stop();
            }
            return status;
        }
        //! More releases than a read loop that ends after one pass makes
        enum : U32 { RELEASE_LIMIT = 16 };
        TcpServerComponentImpl& m_component;
        U32 m_releases = 0;
        bool m_stopped = false;
    };

    // Startup fails because another server listens on the port
    Drv::TcpServerSocket other;
    Drv::SocketDescriptor other_fd;
    ASSERT_EQ(other.configure("127.0.0.1", 0, 0, 100), Drv::SOCK_SUCCESS);
    ASSERT_EQ(other.startup(other_fd), Drv::SOCK_SUCCESS);
    ASSERT_NE(this->component.configure("127.0.0.1", other.getListenPort(), 0, 100), Drv::SOCK_SUCCESS);

    // Run the read loop on this thread, in the state in which start() leaves it
    this->component.m_stop = false;
    this->component.setAutomaticOpen(false);
    bool stopped = false;
    {
        SwitchOn interceptor(this->component);
        this->component.readLoop();
        stopped = interceptor.m_stopped;
    }
    other.terminate(other_fd);
    ASSERT_FALSE(stopped);
    ASSERT_TRUE(this->component.getAutomaticOpen());
    ASSERT_FALSE(this->component.isStarted());
}

void TcpServerTester ::test_buffer_deallocation() {
    U8 data[1];
    Fw::Buffer buffer(data, sizeof(data));
    this->invoke_to_recvReturnIn(0, buffer);
    ASSERT_from_deallocate_SIZE(1);  // incoming buffer should be deallocated
    ASSERT_EQ(this->fromPortHistory_deallocate->at(0).fwBuffer.getData(), data);
    ASSERT_EQ(this->fromPortHistory_deallocate->at(0).fwBuffer.getSize(), sizeof(data));
}

void TcpServerTester ::test_send_timeout_boundary() {
    // Largest microseconds value accepted by configure
    const U32 MAX_TIMEOUT_MICROSECONDS = 999999;
    U8 received[sizeof(m_data_storage)] = {};
    Drv::TcpClientSocket client;
    Drv::SocketDescriptor client_fd;

    // At the limit: configuration is accepted and applied to the accepted client socket
    ASSERT_EQ(this->component.configure("127.0.0.1", 0, 0, MAX_TIMEOUT_MICROSECONDS), Drv::SOCK_SUCCESS);
    ASSERT_TRUE(this->component.isStarted());
    client.configure("127.0.0.1", this->component.getListenPort(), 0, 100);
    ASSERT_EQ(client.open(client_fd), Drv::SOCK_SUCCESS);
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
    Drv::Test::force_recv_timeout(this->component.m_descriptor.fd, this->component.getSocketHandler());
    Drv::Test::force_recv_timeout(client_fd.fd, client);
    m_data_buffer.setSize(sizeof(m_data_storage));
    const FwSizeType size = Drv::Test::fill_random_buffer(m_data_buffer);
    ASSERT_EQ(invoke_to_send(0, m_data_buffer), ByteStreamStatus::OP_OK);
    Drv::Test::receive_all(client, client_fd, received, size);
    Drv::Test::validate_random_buffer(m_data_buffer, received);

    this->component.shutdown();
    Drv::Test::drain(this->component.m_socket, this->component.m_descriptor);
    this->component.close();
    client.close(client_fd);
    this->component.terminate();

    // One past the limit: configuration is rejected with an assertion
    ASSERT_DEATH_IF_SUPPORTED(this->component.configure("127.0.0.1", 0, 0, MAX_TIMEOUT_MICROSECONDS + 1),
                              "Assert: .*IpSocket");
}

void TcpServerTester ::send_and_check_received(Drv::TcpClientSocket& client,
                                               Drv::SocketDescriptor& client_fd,
                                               FwSizeType message_size,
                                               FwSizeType receive_size) {
    std::vector<U8> message(message_size);
    Drv::Test::fill_random_data(message.data(), message_size);
    {
        Os::ScopeLock lock(m_buffer_lock);
        m_captured_data.clear();
        m_captured_sizes.clear();
    }
    ASSERT_EQ(client.send(client_fd, message.data(), message_size), Drv::SOCK_SUCCESS);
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

void TcpServerTester ::test_receive_size_boundary() {
    // Receive buffer size configured for this test
    const FwSizeType RECEIVE_SIZE = 64;
    Drv::TcpClientSocket client;
    Drv::SocketDescriptor client_fd;
    m_capture = true;
    this->setup_helper(true, true, true, RECEIVE_SIZE);
    client.configure("127.0.0.1", this->component.getListenPort(), 0, 100);
    ASSERT_EQ(client.open(client_fd), Drv::SOCK_SUCCESS);
    ASSERT_TRUE(this->wait_on_change(true, Drv::Test::get_configured_delay_ms() / 10 + 1));

    // At the limit: a message of exactly the receive size arrives without overrunning a buffer
    this->send_and_check_received(client, client_fd, RECEIVE_SIZE, RECEIVE_SIZE);
    // One past the limit: no buffer is overrun, so the message needs at least two buffers
    this->send_and_check_received(client, client_fd, RECEIVE_SIZE + 1, RECEIVE_SIZE);

    this->component.stop();
    this->component.join();
    client.close(client_fd);
    this->component.terminate();

    // Every receive buffer was requested at the configured receive size
    ASSERT_GE(this->fromPortHistory_allocate->size(), 2U);
    for (FwSizeType i = 0; i < this->fromPortHistory_allocate->size(); i++) {
        ASSERT_EQ(this->fromPortHistory_allocate->at(i).size, RECEIVE_SIZE);
    }
}

// ----------------------------------------------------------------------
// Handlers for typed from ports
// ----------------------------------------------------------------------

void TcpServerTester ::from_recv_handler(const FwIndexType portNum,
                                         Fw::Buffer& recvBuffer,
                                         const ByteStreamStatus& recvStatus) {
    // this function will still receive a status of error because the recv port is always called
    this->pushFromPortEntry_recv(recvBuffer, recvStatus);
    if (m_capture) {
        if (recvStatus == ByteStreamStatus::OP_OK) {
            Os::ScopeLock lock(m_buffer_lock);
            m_captured_sizes.push_back(recvBuffer.getSize());
            m_captured_data.insert(m_captured_data.end(), recvBuffer.getData(),
                                   recvBuffer.getData() + recvBuffer.getSize());
        }
    } else if (recvStatus == ByteStreamStatus::OP_OK) {
        // Make sure we can get to unblocking the spinner
        Os::ScopeLock lock(m_buffer_lock);
        EXPECT_EQ(m_data_buffer.getSize(), recvBuffer.getSize()) << "Invalid transmission size";
        Drv::Test::validate_random_buffer(m_data_buffer, recvBuffer.getData());
        m_spinner = true;
    }
    delete[] recvBuffer.getData();
}

Fw::Buffer TcpServerTester ::from_allocate_handler(const FwIndexType portNum, FwSizeType size) {
    this->pushFromPortEntry_allocate(size);
    Fw::Buffer buffer(new U8[size], size);
    return buffer;
}

}  // end namespace Drv
