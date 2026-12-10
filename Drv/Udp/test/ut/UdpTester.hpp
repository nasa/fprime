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
#include "Drv/Udp/UdpComponentImpl.hpp"
#include "Os/Mutex.hpp"
#include "UdpGTestBase.hpp"

#include <vector>

#define SEND_DATA_BUFFER_SIZE 1024

namespace Drv {

class UdpTester : public UdpGTestBase {
    // Maximum size of histories storing events, telemetry, and port outputs
    static const FwSizeType MAX_HISTORY_SIZE = 2000;
    // Instance ID supplied to the component instance under test
    static const FwEnumStoreType TEST_INSTANCE_ID = 0;
    // Queue depth supplied to component instance under test
    static const FwSizeType TEST_INSTANCE_QUEUE_DEPTH = 100;

    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

  public:
    //! Construct object UdpTester
    //!
    UdpTester();

    void initSetup();

    //! Destroy object UdpTester
    //!
    ~UdpTester();

  public:
    // ----------------------------------------------------------------------
    // Tests
    // ----------------------------------------------------------------------

    //! Test basic messaging
    //!
    void test_basic_messaging();

    //! Test basic reconnection behavior
    //!
    void test_multiple_messaging();

    //! Test basic messaging in unidirectional mode
    //!
    void test_basic_unidirectional_messaging();

    //! Test basic reconnection behavior in unidirectional mode
    //!
    void test_multiple_unidirectional_messaging();

    //! Test receive via thread
    //!
    void test_receive_thread();

    //! Test advanced (duration) reconnect
    //!
    void test_advanced_reconnect();

    //! Test buffer deallocation
    void test_buffer_deallocation();

    //! Test the send timeout microseconds at the limit (999999) and one past the limit (1000000)
    void test_send_timeout_boundary();

    //! Test received datagrams at the receive buffer size and one byte past the receive buffer size
    void test_receive_size_boundary();

    //! Test sent datagrams at the maximum UDP payload size and one byte past it
    void test_send_size_boundary();

    //! Test receiving on an ephemeral port and replying to the sender of the last datagram
    void test_ephemeral_receive_and_reply();

    //! Test the send status when the socket was never opened
    void test_send_unopened();

    //! Test the mapping of socket receive status to the status sent on the recv port
    void test_receive_status();

    // Helpers
    //! Send a datagram to the component and check the size and contents of the buffer received by the component
    void send_and_check_received(Drv::UdpSocket& sender,
                                 Drv::SocketDescriptor& sender_fd,
                                 FwSizeType datagram_size,
                                 FwSizeType expected_size);
    void test_with_loop(U32 iterations, bool recv_thread = false, bool send_only = false);

    bool wait_on_change(Drv::IpSocket& socket, bool open, U32 iterations);

  private:
    // ----------------------------------------------------------------------
    // Handler overrides for typed from ports
    // ----------------------------------------------------------------------

    //! Handler for from_recv
    //!
    void from_recv_handler(const FwIndexType portNum, /*!< The port number*/
                           Fw::Buffer& recvBuffer,
                           const ByteStreamStatus& recvStatus) override;

    //! Handler for from_allocate
    //!
    Fw::Buffer from_allocate_handler(const FwIndexType portNum, /*!< The port number*/
                                     FwSizeType size) override;

  private:
    // ----------------------------------------------------------------------
    // Helper methods
    // ----------------------------------------------------------------------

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
    UdpComponentImpl component;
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
