// ======================================================================
// \title  ComQueue.hpp
// \author vbai
// \brief  hpp file for ComQueue component implementation class
// ======================================================================

#ifndef Svc_ComQueue_HPP
#define Svc_ComQueue_HPP

#include <Fw/Buffer/Buffer.hpp>
#include <Fw/Com/ComBuffer.hpp>
#include <Svc/ComQueue/ComQueueComponentAc.hpp>
#include <Utils/Types/Queue.hpp>
#include <atomic>
#include <limits>
#include "Fw/Types/MemAllocator.hpp"
#include "Os/Mutex.hpp"

namespace Svc {

// ----------------------------------------------------------------------
// Types
// ----------------------------------------------------------------------

class ComQueue final : public ComQueueComponentBase {
    // Added to enable easy testing of set queue priority command
    friend class ComQueueTester;

    //! State of the currently transmitted buffer
    enum BufferState { OWNED, UNOWNED };

  public:
    //!< Count of Fw::Com input ports and thus Fw::Com queues
    static const FwIndexType COM_PORT_COUNT = ComQueueComponentBase::NUM_COMPACKETQUEUEIN_INPUT_PORTS;

    //!< Count of Fw::Buffer input ports and thus Fw::Buffer queues
    static const FwIndexType BUFFER_PORT_COUNT = ComQueueComponentBase::NUM_BUFFERQUEUEIN_INPUT_PORTS;

    static_assert((COM_PORT_COUNT + BUFFER_PORT_COUNT) <= std::numeric_limits<FwIndexType>::max(),
                  "FwIndexType not large enough to hold com and buffer ports");
    //!< Total count of input buffer ports and thus total queues
    static const FwIndexType TOTAL_PORT_COUNT = COM_PORT_COUNT + BUFFER_PORT_COUNT;

    /**
     * \brief configuration data for each queue
     *
     * Each queue must be configured to specify the depth of the queue and the priority of the queue. Depth must be a
     * non-negative integer indicating the number of messages before overflow. A depth of 0 disables the given queue and
     * any message sent to it will overflow.
     *
     * Priority is an integer between 0 (inclusive) and TOTAL_PORT_COUNT (exclusive). Queues with lower priority values
     * will be serviced first. Priorities may be repeated and queues sharing priorities will be serviced in a balanced
     * manner.
     *
     * Queue mode determines whether messages are dequeued in FIFO or LIFO order.
     *
     * Overflow mode determines whether the newest or oldest message is dropped when the queue is full.
     */
    struct QueueConfigurationEntry {
        FwSizeType depth;                       //!< Depth of the queue [0, infinity)
        FwIndexType priority;                   //!< Priority of the queue [0, TOTAL_PORT_COUNT)
        Types::QueueMode mode;                  //!< Queue mode (FIFO or LIFO)
        Types::QueueOverflowMode overflowMode;  //!< Overflow handling mode (DROP_NEWEST or DROP_OLDEST)
    };

    /**
     * \brief configuration table for each queue
     *
     * This table should be filled-out and passed to the configure method of this component. It represents the
     * port-by-port configuration information for the associated queue. Each entry specifies the queue's depth and
     * priority.
     *
     * Entries are specified in-order first addressing Fw::Com ports then Fw::Buffer ports.
     */
    struct QueueConfigurationTable {
        QueueConfigurationEntry entries[TOTAL_PORT_COUNT];
        /**
         * \brief constructs a basic un-prioritized table with depth 0
         */
        QueueConfigurationTable();
    };

  private:
    // ----------------------------------------------------------------------
    // Internal data structures
    // ----------------------------------------------------------------------

    /**
     * Storage for internal queue metadata. This is stored in the prioritized list and contains indices to the the
     * un-prioritized queue objects. Depth and priority is copied from the configuration supplied by the configure
     * method. Index and message size are calculated by the configuration call.
     */
    struct QueueMetadata {
        FwSizeType depth;                       //!< Depth of the queue in messages
        FwIndexType priority;                   //!< Priority of the queue
        Types::QueueMode mode;                  //!< Queue mode (FIFO or LIFO)
        Types::QueueOverflowMode overflowMode;  //!< Overflow handling mode
        FwIndexType index;                      //!< Index of this queue in m_queues
        FwSizeType msgSize;                     //!< Message size of messages in this queue
    };

    /**
     * State of the component.
     */
    enum SendState {
        READY,   //!< Component is ready to send next priority message
        WAITING  //!< Component is waiting for status of the last sent message
    };

  public:
    // ----------------------------------------------------------------------
    // Construction, initialization, and destruction
    // ----------------------------------------------------------------------

    //! Construct object ComQueue
    //!
    ComQueue(const char* const compName /*!< The component name */
    );

    //! Destroy object ComQueue
    //!
    ~ComQueue();

    //! Configure the queue depths, priorities, and memory allocation for the component
    //!
    //! Takes in the queue depth and priority per-port in order from Fw::Com through Fw::Buffer ports. Calculates the
    //! queue metadata stored `m_prioritizedList` and then sorts that list by priority. The initial state selects
    //! whether incoming data is queued (ENABLED) or dropped (DISABLED) until changed by the SET_ENABLED command.
    void configure(
        const QueueConfigurationTable& queueConfig,      //!< Table of the configuration properties for the component
        FwEnumStoreType allocationId,                    //!< Identifier used  when dealing with the Fw::MemAllocator
        Fw::MemAllocator& allocator,                     //!< Fw::MemAllocator used to acquire memory
        Fw::Enabled initialState = Fw::Enabled::ENABLED  //!< Initial state: DISABLED drops all incoming data
    );

    //! Deallocate resources and cleanup ComQueue
    //!
    void cleanup();

  private:
    // ----------------------------------------------------------------------
    // Handler implementations for commands
    // ----------------------------------------------------------------------

    //! Handler implementation for command FLUSH_QUEUE
    //!
    //! Flush a specific queue. This will discard all queued data in the specified queue removing it from eventual
    //! downlink. Buffers requiring ownership return will be returned via the bufferReturnOut port.
    void FLUSH_QUEUE_cmdHandler(FwOpcodeType opCode,              //!< The opcode
                                U32 cmdSeq,                       //!< The command sequence number
                                const Svc::QueueType& queueType,  //!< The Queue data type
                                FwIndexType indexType  //!< The index of the queue (within the supplied type) to flush
                                ) override;

    //! Handler implementation for command FLUSH_ALL_QUEUES
    //!
    //! Flush all queues. This will discard all queued data removing it from eventual downlink. Buffers requiring
    //! ownership return will be returned via the bufferReturnOut port.
    void FLUSH_ALL_QUEUES_cmdHandler(FwOpcodeType opCode,  //!< The opcode
                                     U32 cmdSeq            //!< The command sequence number
                                     ) override;

    //! Handler for SET_QUEUE_PRIORITY command
    //!
    void SET_QUEUE_PRIORITY_cmdHandler(
        FwOpcodeType opCode,              //!< The opcode
        U32 cmdSeq,                       //!< The command sequence number
        const Svc::QueueType& queueType,  //!< The Queue data type
        FwIndexType indexType,            //!< The index of the queue (within the supplied type) to modify
        FwIndexType newPriority           //!< New priority value for the queue
        ) override;

    //! Handler implementation for command SET_ENABLED
    //!
    //! Enable or disable the queues. While disabled, all incoming data is dropped without overflow events; buffers
    //! requiring ownership return are returned via the bufferReturnOut port. Already queued data is retained.
    void SET_ENABLED_cmdHandler(FwOpcodeType opCode,        //!< The opcode
                                U32 cmdSeq,                 //!< The command sequence number
                                const Fw::Enabled& enabled  //!< ENABLED to queue incoming data, DISABLED to drop it
                                ) override;

  private:
    // ----------------------------------------------------------------------
    // Handler implementations for user-defined typed input ports
    // ----------------------------------------------------------------------

    //! Receive and queue a Fw::Buffer
    //!
    void bufferQueueIn_handler(const FwIndexType portNum, /*!< The port number*/
                               Fw::Buffer& fwBuffer /*!< Buffer containing packet data*/) override;

    //! Receive and queue a Fw::ComBuffer
    //!
    void comPacketQueueIn_handler(const FwIndexType portNum, /*!< The port number*/
                                  Fw::ComBuffer& data,       /*!< Buffer containing packet data*/
                                  U32 context                /*!< Call context value; meaning chosen by user*/
                                  ) override;

    //! Handle the status of the last sent message
    //!
    void comStatusIn_handler(const FwIndexType portNum, /*!< The port number*/
                             Fw::Success& condition     /*!<Status of communication state*/
                             ) override;

    //! Schedules the transmission of telemetry
    //!
    void run_handler(const FwIndexType portNum, /*!< The port number*/
                     U32 context                /*!<The call order*/
                     ) override;

    //! Internal interface handler for runInternal
    void runInternal_internalInterfaceHandler() override;

    //! Overflow hook for runInternal
    void runInternal_overflowHook() override;

    //! Handler implementation for dataReturnIn
    //!
    //! Port for returning ownership of Fw::Buffer to its sender
    void dataReturnIn_handler(FwIndexType portNum,  //!< The port number
                              Fw::Buffer& data,
                              const ComCfg::FrameContext& context) override;

    // ----------------------------------------------------------------------
    // Hook implementations for typed async input ports
    // ----------------------------------------------------------------------

    //! Records an Fw::ComBuffer rejected by the async input queue
    void comPacketQueueIn_overflowHook(FwIndexType portNum, Fw::ComBuffer& data, U32 context) override;

    //! Returns an Fw::Buffer rejected by the async input queue to its sender
    void bufferQueueIn_overflowHook(FwIndexType portNum,  //!< The port number
                                    Fw::Buffer& fwBuffer  //!< The buffer
                                    ) override;

    // ----------------------------------------------------------------------
    // Helper Functions
    // ----------------------------------------------------------------------

    //! Enqueues an Fw::ComBuffer on the appropriate com queue
    //!
    bool enqueue(const FwIndexType queueNum,  //!< Index of the queue to enqueue the message
                 const Fw::ComBuffer& data    //!< Com buffer to enqueue
    );

    //! Enqueues an Fw::Buffer on the appropriate buffer queue
    //!
    bool enqueue(const FwIndexType queueNum,  //!< Index of the queue to enqueue the message
                 const Fw::Buffer& data       //!< Buffer to enqueue
    );

    //! Handles overflow events, throttling, and queue processing after an enqueue attempt
    //! \return true when the message was accepted onto the queue, false otherwise
    //!
    bool handleEnqueueStatus(const FwIndexType queueNum,       //!< Index of the queue enqueued to
                             QueueType queueType,              //!< Type of the queue and message data
                             const FwIndexType portNum,        //!< Port number associated with the queue
                             const bool preEmptiveOverflow,    //!< Whether an entry was pre-emptively dropped
                             const Fw::SerializeStatus status  //!< Status of the enqueue attempt
    );

    //! Send a chosen Fw::ComBuffer
    //!
    void sendComBuffer(Fw::ComBuffer& comBuffer,  //!< Reference to buffer to send
                       FwIndexType queueIndex     //!< Index of the queue emitting the message
    );

    //! Send a chosen Fw::Buffer
    //!
    void sendBuffer(Fw::Buffer& buffer,     //!< Reference to buffer to send
                    FwIndexType queueIndex  //!< Index of the queue emitting the message
    );

    void drainQueue(FwIndexType queueNum  //!< Index of the queue to drain
    );

    //! Process the queues to select the next priority message
    //!
    void processQueue();

    //! Convert Queue Type & Index into single queueIndex; returns -1 when portNum is out of range for queueType
    FwIndexType getQueueNum(Svc::QueueType queueType, FwIndexType portNum);

    //! Look up the configured depth of a queue; a depth of 0 means the queue is disabled
    FwSizeType getQueueDepth(const FwIndexType queueNum  //!< Index of the queue in m_queues
    ) const;

  private:
    // ----------------------------------------------------------------------
    // Member variables
    // ----------------------------------------------------------------------
    Fw::ComBuffer m_dequeued_com_buffer;                     //!< Store a dequeued com buffer so it does not leave scope
    Types::Queue m_queues[TOTAL_PORT_COUNT];                 //!< Stores queued data waiting for transmission
    QueueMetadata m_prioritizedList[TOTAL_PORT_COUNT];       //!< Priority sorted list of queue metadata
    std::atomic<U32> m_comIngressDrops[COM_PORT_COUNT];      //!< Async ingress drops per Com port
    std::atomic<U32> m_buffIngressDrops[BUFFER_PORT_COUNT];  //!< Async ingress drops per buffer port
    U32 m_managedDrops[TOTAL_PORT_COUNT];     //!< Managed queue overflow drops, single writer (dispatch thread)
    bool m_throttle[TOTAL_PORT_COUNT];        //!< Per-queue EVR throttles
    SendState m_state;                        //!< State of the component
    bool m_enabled;                           //!< False while incoming data is dropped instead of queued
    std::atomic<BufferState> m_buffer_state;  //!< Ownership state of buffer, shared with the sync dataReturnIn caller
    std::atomic<bool> m_runQueued;            //!< True while a runInternal message is on the queue

    // Storage for Fw::MemAllocator properties
    FwEnumStoreType m_allocationId;  //!< Component's allocation ID
    Fw::MemAllocator* m_allocator;   //!< Pointer to Fw::MemAllocator instance for deallocation
    void* m_allocation;              //!< Pointer to allocated memory
};

}  // end namespace Svc

#endif
