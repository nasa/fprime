// ======================================================================
// \title  FrameAccumulator.hpp
// \author mstarch
// \brief  hpp file for FrameAccumulator component implementation class
// ======================================================================

#ifndef Svc_FrameAccumulator_HPP
#define Svc_FrameAccumulator_HPP

#include "Fw/Time/Time.hpp"
#include "Fw/Time/TimeInterval.hpp"
#include "Fw/Types/EnabledEnumAc.hpp"
#include "Fw/Types/MemAllocator.hpp"
#include "Svc/FrameAccumulator/FrameAccumulatorComponentAc.hpp"
#include "Svc/FrameAccumulator/FrameDetector.hpp"
#include "Utils/Types/CircularBuffer.hpp"

namespace Svc {

class FrameAccumulator final : public FrameAccumulatorComponentBase {
    friend class FrameAccumulatorTester;

  public:
    // ----------------------------------------------------------------------
    // Component construction and destruction
    // ----------------------------------------------------------------------

    //! \brief Construct FrameAccumulator object
    FrameAccumulator(const char* const compName  //!< The component name
    );

    //! Default time without new data, in seconds, after which waiting data is discarded when the partial
    //! frame timeout is enabled
    static constexpr U32 DEFAULT_PARTIAL_FRAME_TIMEOUT_SECONDS = 5;

    //! \brief Destroy FrameAccumulator object
    ~FrameAccumulator();

    //! \brief configure memory allocation for the circular buffer
    //!
    //! Takes in parameters used in the Fw::MemAllocator pattern and configures a memory allocation for storing the
    //! circular buffer.
    //!
    //! The last two arguments set the partial frame timeout, which is disabled by default. When it is enabled,
    //! data that is waiting for the rest of a frame is discarded if no data arrives for longer than the
    //! timeout, and the frames held behind it are sent.
    void configure(
        const FrameDetector& detector,  //!< Frame detector helper instance
        FwEnumStoreType allocationId,   //!< Identifier used  when dealing with the Fw::MemAllocator
        Fw::MemAllocator& allocator,    //!< Fw::MemAllocator used to acquire memory
        FwSizeType store_size,          //!< Size to request for circular buffer
        Fw::Enabled partialFrameTimeoutEnable = Fw::Enabled::DISABLED,  //!< Whether the partial frame timeout applies
        const Fw::TimeInterval& partialFrameTimeout = Fw::TimeInterval(
            DEFAULT_PARTIAL_FRAME_TIMEOUT_SECONDS,
            0)  //!< Time without new data after which waiting data is discarded; used when the timeout is enabled
    );

    //! \brief Deallocate internal resources (set up by configure() call)
    void cleanup();

  private:
    // ----------------------------------------------------------------------
    // Handler implementations for user-defined typed input ports
    // ----------------------------------------------------------------------

    //! Handler implementation for dataIn
    //!
    //! Receive stream of bytes from a ComInterface component
    void dataIn_handler(FwIndexType portNum,  //!< The port number
                        Fw::Buffer& recvBuffer,
                        const ComCfg::FrameContext& context) override;

    //! Handler implementation for bufferReturnIn
    //!
    //! Port receiving ownership back of buffers sent on dataOut
    void dataReturnIn_handler(FwIndexType portNum,                 //!< The port number
                              Fw::Buffer& fwBuffer,                //!< The buffer
                              const ComCfg::FrameContext& context  //!< The context object
                              ) override;

  private:
    //! \brief process raw buffer
    void processBuffer(Fw::Buffer& buffer, const ComCfg::FrameContext& context);

    //! \brief process circular buffer
    //! \return the status of the last detection, MORE_DATA_NEEDED when the detector waits for more data
    FrameDetector::Status processRing(const ComCfg::FrameContext& context);

    //! \brief discard data that has waited for the rest of a frame for longer than the partial frame timeout
    //!
    //! Called before new data is accumulated. Does nothing unless the timeout was enabled in configure().
    //! Frames that were held behind the incomplete frame are sent.
    void discardStaleData(const Fw::Time& now, const ComCfg::FrameContext& context);

    //! Circular buffer for storing data
    Types::CircularBuffer m_inRing;

    //! Pointer to helper class that detects frames
    FrameDetector const* m_detector;

    //! Memory allocator instance used with deallocating
    Fw::MemAllocator* m_memoryAllocator;

    //! Memory pointer for allocated memory
    U8* m_memory;

    //! Identification used with the memory allocator
    FwEnumStoreType m_allocatorId;

    //! Time at which data was last accumulated
    Fw::Time m_lastDataTime;

    //! Whether the partial frame timeout applies
    Fw::Enabled m_partialFrameTimeoutEnable;

    //! Time without new data after which waiting data is discarded
    Fw::TimeInterval m_partialFrameTimeout;
};

}  // namespace Svc

#endif
