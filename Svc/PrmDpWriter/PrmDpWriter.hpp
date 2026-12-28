// ======================================================================
// \title  PrmDpWriter.hpp
// \author tcanham
// \brief  hpp file for PrmDpWriter component implementation class
// ======================================================================

#ifndef Svc_PrmDpWriter_HPP
#define Svc_PrmDpWriter_HPP

#include "Svc/PrmDpWriter/PrmDpWriterComponentAc.hpp"

namespace Svc {

//! \class PrmDpWriter
//! \brief Component class for generating parameter value data products
//!
//! This component produces a data product snapshot of the parameter values held by a
//! parameter database (e.g. Svc::PrmDb). It owns no parameter storage of its own: on
//! command, it queries the getPrm port once per parameter ID across the requested range
//! and packs the values that come back into data product containers.
//!
class PrmDpWriter final : public PrmDpWriterComponentBase {
    friend class PrmDpWriterTester;

  public:
    // ----------------------------------------------------------------------
    // Constants
    // ----------------------------------------------------------------------

    //! REQUEST_DP priority argument value selecting the EntryContainer default priority
    //! from the model (Svc::PrmDpWriterCfg::DEFAULT_DP_PRIORITY) instead of an override
    static constexpr FwDpPriorityType USE_DEFAULT_PRIORITY = 0;

    // ----------------------------------------------------------------------
    // Component construction and destruction
    // ----------------------------------------------------------------------

    //! Construct PrmDpWriter object
    explicit PrmDpWriter(const char* const compName  //!< The component name
    );

    //! Destroy PrmDpWriter object
    ~PrmDpWriter() override;

    // ----------------------------------------------------------------------
    // Public interface
    // ----------------------------------------------------------------------

    //!  \brief PrmDpWriter data product configure method
    //!
    //!  Sets the buffer size used for data product container requests made by REQUEST_DP.
    //!  This must match the size of the buffer pool (e.g. Svc::BufferManager bin) backing
    //!  productGetOut. Until called, REQUEST_DP fails with EXECUTION_ERROR.
    //!
    //!  \note Asserts bufferSize > Fw::DpContainer::MIN_PACKET_SIZE.
    //!
    //!  \param bufferSize size, in bytes, of the buffer pool backing productGetOut
    void configureDp(FwSizeType bufferSize);

  private:
    // ----------------------------------------------------------------------
    // Handler implementations for typed input ports
    // ----------------------------------------------------------------------

    //!  \brief component ping handler
    //!
    //!  The ping handler responds to messages to verify that the task
    //!  is still executing. Will call output ping port
    //!
    //!  \param portNum the number of the incoming port
    //!  \param key the key value that is returned with the ping response
    void pingIn_handler(FwIndexType portNum, U32 key) override;

    // ----------------------------------------------------------------------
    // Handler implementations for commands
    // ----------------------------------------------------------------------

    //!  \brief PrmDpWriter REQUEST_DP command handler
    //!
    //!  This function requests a data product snapshot of the parameter values whose IDs
    //!  fall within [startId, endId]. Every ID in the range is queried on the getPrm port
    //!  once; IDs the parameter database does not report as valid are skipped. Containers
    //!  are requested at the fixed size configured via configureDp(), and the snapshot is
    //!  chunked across as many containers as needed. An entry too large to fit in any
    //!  container at the configured size is dropped with a throttled warning. If a
    //!  container allocation fails, the snapshot is truncated with a warning and the
    //!  command responds EXECUTION_ERROR.
    //!
    //!  Every container the request generates carries the commanded priority, or the
    //!  EntryContainer default priority from the model when priority is
    //!  USE_DEFAULT_PRIORITY.
    //!
    //!  The range is probed in slices of at most PrmDpWriterCfg::IDS_PER_SLICE IDs, returning
    //!  to the message queue between slices so that a health ping is not held up for the
    //!  whole request. The command is answered when the last slice finishes. A request that
    //!  arrives while a snapshot is in progress is refused with a BUSY response.
    //!
    //!  The command is rejected before any parameter is queried, with a VALIDATION_ERROR
    //!  response, when the range is inverted (startId > endId, reported as InvalidRange) or
    //!  spans more than PrmDpWriterCfg::MAX_IDS_PER_REQUEST IDs (reported as RangeTooWide).
    //!  Both checks run ahead of the data product preconditions, so an unacceptable range is
    //!  rejected regardless of whether configureDp() has been called.
    //!
    //!  An acceptable range is rejected with an EXECUTION_ERROR response and a NotConfigured
    //!  event when getPrm, productGetOut or productSendOut is unconnected, or configureDp()
    //!  was never called.
    //!
    //!  \param opCode The opcode of this command
    //!  \param cmdSeq The sequence number of the command
    //!  \param startId The first parameter ID in the requested range (inclusive)
    //!  \param endId The last parameter ID in the requested range (inclusive)
    //!  \param priority The priority of every container this request generates;
    //!                  USE_DEFAULT_PRIORITY selects the container's default priority
    void REQUEST_DP_cmdHandler(FwOpcodeType opCode,
                               U32 cmdSeq,
                               FwPrmIdType startId,
                               FwPrmIdType endId,
                               FwDpPriorityType priority) override;

    //!  \brief PrmDpWriter CLEAR_EVENT_THROTTLE command handler
    //!
    //!  Clears the throttling of every throttled event this component emits, so that a
    //!  throttled condition is reported again. Event throttles count over the component's
    //!  whole lifetime and are otherwise never reset, so without this command a throttled
    //!  event goes permanently silent once its limit is reached.
    //!
    //!  \param opCode The opcode of this command
    //!  \param cmdSeq The sequence number of the command
    void CLEAR_EVENT_THROTTLE_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) override;

    //! Overflow hook implementation for REQUEST_DP - returns BUSY response
    void REQUEST_DP_cmdOverflowHook(FwOpcodeType opCode,  //!< The opcode
                                    U32 cmdSeq            //!< The command sequence number
                                    ) override;

    //! Overflow hook implementation for CLEAR_EVENT_THROTTLE - returns BUSY response
    void CLEAR_EVENT_THROTTLE_cmdOverflowHook(FwOpcodeType opCode,  //!< The opcode
                                              U32 cmdSeq            //!< The command sequence number
                                              ) override;

    //! Continue a snapshot with its next slice of IDs
    void continueDp_internalInterfaceHandler() override;

    //! The queue had no room for a continuation: finish the snapshot as truncated
    void continueDp_overflowHook() override;

    // ----------------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------------

    //! The state of the snapshot in progress. A snapshot is processed in slices of at most
    //! m_idsPerSlice IDs, returning to the message queue between slices, so this state outlives
    //! any one handler call. It is meaningful only while active is true.
    struct DpRequest {
        bool active = false;            //!< A snapshot is in progress
        FwOpcodeType opCode = 0;        //!< Opcode of the REQUEST_DP command, for the deferred response
        U32 cmdSeq = 0;                 //!< Sequence number of the REQUEST_DP command
        FwPrmIdType startId = 0;        //!< First ID of the requested range
        FwPrmIdType endId = 0;          //!< Last ID of the requested range
        FwDpPriorityType priority = 0;  //!< Commanded priority, or USE_DEFAULT_PRIORITY
        U64 numIds = 0;                 //!< Number of IDs in the range
        U64 nextOffset = 0;             //!< Offset from startId of the next ID to probe
        DpContainer container;          //!< The container being filled, valid iff haveContainer
        bool haveContainer = false;     //!< container holds a valid, unsent buffer
        bool anyInRange = false;        //!< The database reported at least one valid value
        bool truncated = false;         //!< The snapshot was cut short; stoppedId says where
        FwPrmIdType stoppedId = 0;      //!< First ID of the range not captured, when truncated
        U32 numRecords = 0;             //!< Records sent
        U32 numContainers = 0;          //!< Containers sent
        U32 numDropped = 0;             //!< Entries dropped for being too large for any container
    };

    //! \brief Probe the next slice of the snapshot in progress
    //!
    //!  Probes at most m_idsPerSlice IDs. If IDs remain it posts continueDp to the component's
    //!  own queue and returns, so other messages are serviced in between; otherwise it finishes
    //!  the request.
    void processSlice();

    //! \brief Send the open container, report the outcome and answer the command
    //!
    //!  Emits exactly one of DpComplete, DpTruncated or NoEntriesInRange, responds to the
    //!  REQUEST_DP command, and marks the request no longer active.
    void finishRequest();

    //! \brief Allocate a data product container for a snapshot
    //!
    //!  Requests a container sized to m_dpMaxDataSize via dpGet_EntryContainer. On failure,
    //!  emits BufferFailed tagged with the given call-site stage. On success, overrides the
    //!  container's default priority when a nonzero priority is given.
    //!
    //!  The return value is the only report of whether a valid container is in hand: true
    //!  exactly when container holds a valid buffer afterward. Callers record it once, in a
    //!  single flag, rather than tracking the same fact a second way.
    //!
    //!  \param container the container to allocate into (output)
    //!  \param stage which dpGet() call site this allocation is for
    //!  \param priority the priority to set, or USE_DEFAULT_PRIORITY to keep the default
    //!  \return true on success, false on allocation failure (BufferFailed already emitted)
    bool allocateDpContainer(DpContainer& container, PrmDpWriter_BufferFailStage stage, FwDpPriorityType priority);

    // ----------------------------------------------------------------------
    // Member variables
    // ----------------------------------------------------------------------

    // Maximum data product payload size per container, derived from configureDp()'s bufferSize.
    // Zero (the default) means data product generation has not been configured.
    FwSizeType m_dpMaxDataSize = 0;  //!< Maximum DP payload size per container; 0 = not configured

    //! The snapshot in progress, if any
    DpRequest m_request;

    //! Most IDs probed before returning to the message queue. Set from PrmDpWriterCfg::IDS_PER_SLICE;
    //! a member rather than the constant itself so that unit tests can shorten it.
    FwSizeType m_idsPerSlice;
};

}  // namespace Svc

#endif
