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
    // Component construction and destruction
    // ----------------------------------------------------------------------

    //! Construct PrmDpWriter object
    PrmDpWriter(const char* const compName  //!< The component name
    );

    //! Destroy PrmDpWriter object
    ~PrmDpWriter();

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
    //!  \param opCode The opcode of this command
    //!  \param cmdSeq The sequence number of the command
    //!  \param startId The first parameter ID in the requested range (inclusive)
    //!  \param endId The last parameter ID in the requested range (inclusive)
    void REQUEST_DP_cmdHandler(FwOpcodeType opCode, U32 cmdSeq, FwPrmIdType startId, FwPrmIdType endId) override;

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

    // ----------------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------------

    //! \brief Allocate a data product container for a snapshot
    //!
    //!  Requests a container sized to m_dpMaxDataSize via dpGet_EntryContainer. On failure,
    //!  emits BufferFailed tagged with the given call-site stage.
    //!
    //!  \param container the container to allocate into (output)
    //!  \param stage which dpGet() call site this allocation is for
    //!  \return true on success, false on allocation failure (BufferFailed already emitted)
    bool allocateDpContainer(DpContainer& container, PrmDpWriter_BufferFailStage stage);

    // ----------------------------------------------------------------------
    // Member variables
    // ----------------------------------------------------------------------

    // Maximum data product payload size per container, derived from configureDp()'s bufferSize.
    // Zero (the default) means data product generation has not been configured.
    FwSizeType m_dpMaxDataSize = 0;  //!< Maximum DP payload size per container; 0 = not configured
};

}  // namespace Svc

#endif
