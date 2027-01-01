// ======================================================================
// \title  ComQueue/test/ut/Tester.hpp
// \author vbai
// \brief  hpp file for ComQueue test harness implementation class
// ======================================================================

#ifndef TESTER_HPP
#define TESTER_HPP

#include "ComQueueGTestBase.hpp"
#include "Fw/Com/ComPacket.hpp"
#include "Svc/ComQueue/ComQueue.hpp"

#define BUFFER_LENGTH 7u
#define BUFFER_DATA {0x00, 0x00, 0x00, 0x01, 0xad, 0xbe, 0xde}  // First 4 bytes are the ComPacketType
#define BUFFER_DATA_OFFSET sizeof(Fw::ComPacketType)

namespace Svc {

class ComQueueTester : public ComQueueGTestBase {
  public:
    // ----------------------------------------------------------------------
    // Constants
    // ----------------------------------------------------------------------

    // Instance ID supplied to the component instance under test
    static const FwEnumStoreType TEST_INSTANCE_ID = 0;

    // Queue depth supplied to the component instance under test
    static const FwSizeType TEST_INSTANCE_QUEUE_DEPTH = 10;

    static const U32 CONCURRENT_INGRESS_TASKS = 4;
    static const U32 CONCURRENT_INGRESS_DROPS_PER_TASK = 5000;

  private:
    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

  public:
    //! Construct object ComQueueTester
    //!
    ComQueueTester();

    //! Destroy object ComQueueTester
    //!
    ~ComQueueTester();

    //! Dispatch all component messages
    //!
    void dispatchAll();

  public:
    // ----------------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------------
    void configure();

    void sendByQueueNumber(Fw::Buffer& buffer, FwIndexType queueNumber, FwIndexType& portNum, QueueType& queueType);

    void emitOne();

    void emitOneAndCheck(FwIndexType expectedIndex, U8* expectedData, FwSizeType expectedDataSize);

    // ----------------------------------------------------------------------
    // Tests
    // ----------------------------------------------------------------------

    void testQueueSend();

    void testQueueFlush();

    void testQueueFlushInvalidIndex();

    void testQueueFlushAll();

    void testQueuePause();

    void testPrioritySend();

    void testExternalQueueOverflow();

    void testInternalQueueOverflow();

    void testComPacketAsyncIngressDrop();

    void testBufferAsyncIngressDrop();

    void testConcurrentComAsyncIngressDrop();

    void testFifoDropNewestAccounting();

    void testFifoDropOldestAccounting();

    void testDepthZeroQueue();

    void testAllQueuesDisabled();

    void testSetEnabledParameter();

    void testDisableRetainsQueuedData();

    void testLoadDisabledParameter();

    void testDisabledIgnoresQueueConfiguration();

    void testReadyFirst();

    void testContextData();

    void testFIFOMode();

    void testLIFOMode();

    void testDropNewestMode();

    void testDropOldestMode();

    void testLIFOWithDropOldest();

    void testBufferQueueFIFOMode();

    void testBufferQueueLIFOMode();

    void testBufferQueueDropOldestMode();

    void testSetQueuePriorityCommand();

    void testSetQueuePriorityInvalidIndex();

    void testSetQueuePriorityInvalidBufferIndex();

    void testSetQueuePriorityNegativeIndex();

    void testSetQueuePriorityInvalidPriority();

    void testSetQueuePriorityNegativePriority();

  private:
    // ----------------------------------------------------------------------
    // Helper methods
    // ----------------------------------------------------------------------

    //! Invoke run once and assert that every drop-counter channel reports all zeros
    void assertZeroDropTelemetry();

    //! Set the ENABLED parameter by command and assert the command response and the state change event
    void setEnabledAndCheck(Fw::Enabled enabled);

    //! Send more messages than the queue depth to every port and assert that none is sent or raises an overflow
    //! event and that every Fw::Buffer is returned to its sender
    void sendToAllPortsAndCheckDropped();

    //! With the component in READY, send one Fw::ComBuffer and one Fw::Buffer, assert that each is sent out, and
    //! leave the component in READY
    void sendAndCheckForwarded();

    //! Producer for the concurrent async ingress test
    static void concurrentComAsyncProducerTask(void* context);

    //! Connect ports
    //!
    void connectPorts();

    //! Initialize components
    //!
    void initComponents();

    //! Intercept from data out to return the call
    void from_dataOut_handler(FwIndexType portNum, Fw::Buffer& data, const ComCfg::FrameContext& context) override;

  private:
    // ----------------------------------------------------------------------
    // Variables
    // ----------------------------------------------------------------------

    //! The component under test
    //!
    ComQueue component;
};

}  // end namespace Svc

#endif
