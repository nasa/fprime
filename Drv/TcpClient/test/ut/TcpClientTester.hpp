// ======================================================================
// \title  TcpClient/test/ut/Tester.hpp
// \author mstarch
// \brief  hpp file for ByteStreamDriverModel test harness implementation class
//
// \copyright
// Copyright 2009-2015, by the California Institute of Technology.
// ALL RIGHTS RESERVED.  United States Government Sponsorship
// acknowledged.
//
// ======================================================================

#ifndef TESTER_HPP
#define TESTER_HPP

#include "Drv/Ip/TcpServerSocket.hpp"
#include "Drv/TcpClient/TcpClientComponentImpl.hpp"
#include "Os/Mutex.hpp"
#include "TcpClientGTestBase.hpp"

#include <vector>

#define SEND_DATA_BUFFER_SIZE 1024

namespace Drv {

class TcpClientTester : public TcpClientGTestBase {
    // Maximum size of histories storing events, telemetry, and port outputs
    static const FwSizeType MAX_HISTORY_SIZE = 1000;
    // Instance ID supplied to the component instance under test
    static const FwEnumStoreType TEST_INSTANCE_ID = 0;
    // Queue depth supplied to component instance under test
    static const FwSizeType TEST_INSTANCE_QUEUE_DEPTH = 100;

    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

  public:
    //! Construct object TcpClientTester
    //!
    TcpClientTester();

    //! Destroy object TcpClientTester
    //!
    ~TcpClientTester();

  public:
    // ----------------------------------------------------------------------
    // Tests
    // ----------------------------------------------------------------------

    void setup_helper(Drv::TcpServerSocket& server,
                      Drv::SocketDescriptor& server_fd,
                      bool recv_thread,
                      bool reconnect,
                      FwSizeType buffer_size = 1024);

    void test_basic_messaging();

    void test_multiple_messaging();

    void test_receive_thread();

    void test_advanced_reconnect();

    void test_no_automatic_send_connection();

    void test_no_automatic_recv_connection();

    void test_with_loop(U32 iterations, bool recv_thread = false);

    void test_buffer_deallocation();

    //! Test the send timeout microseconds at the limit (999999) and one past the limit (1000000)
    void test_send_timeout_boundary();

    //! Test messages at the receive buffer size and one byte past the receive buffer size
    void test_receive_size_boundary();

  private:
    // ----------------------------------------------------------------------
    // Handler overrides for typed from ports
    // ----------------------------------------------------------------------

    //! Handler for from_recv
    //!
    void from_recv_handler(const FwIndexType portNum, /*!< The port number*/
                           Fw::Buffer& recvBuffer,
                           const ByteStreamStatus& ByteStreamStatus) override;

    //! Handler for from_allocate
    //!
    Fw::Buffer from_allocate_handler(const FwIndexType portNum, /*!< The port number*/
                                     FwSizeType size) override;

  private:
    // ----------------------------------------------------------------------
    // Helper methods
    // ----------------------------------------------------------------------

    bool wait_on_change(Drv::IpSocket& socket, bool open, U32 iterations);

    //! Send a message from the server and check the sizes and contents of the buffers received by the component
    void send_and_check_received(Drv::TcpServerSocket& server,
                                 Drv::SocketDescriptor& server_fd,
                                 FwSizeType message_size,
                                 FwSizeType receive_size);

    //! Connect ports
    //!
    void connectPorts();

    //! Initialize components
    //!
    void initComponents();

  private:
    // ----------------------------------------------------------------------
    // Variables
    // ----------------------------------------------------------------------

    //! The component under test
    //!
    TcpClientComponentImpl component;
    Fw::Buffer m_data_buffer;
    //! Protects m_data_buffer, which is shared with the receive thread's handler
    Os::Mutex m_buffer_lock;
    Fw::Buffer m_data_buffer2;
    U8 m_data_storage[SEND_DATA_BUFFER_SIZE];
    std::atomic<bool> m_spinner;
    //! When set, from_recv_handler records received buffers instead of validating against m_data_buffer
    std::atomic<bool> m_capture;
    //! Bytes received while capturing, protected by m_buffer_lock
    std::vector<U8> m_captured_data;
    //! Size of each buffer received while capturing, protected by m_buffer_lock
    std::vector<FwSizeType> m_captured_sizes;
};

}  // end namespace Drv

#endif
