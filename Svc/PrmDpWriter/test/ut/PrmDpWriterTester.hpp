// ======================================================================
// \title  PrmDpWriterTester.hpp
// \author tcanham
// \brief  hpp file for PrmDpWriter component test harness implementation class
// ======================================================================

#ifndef Svc_PrmDpWriterTester_HPP
#define Svc_PrmDpWriterTester_HPP

#include "Svc/PrmDpWriter/PrmDpWriter.hpp"
#include "Svc/PrmDpWriter/PrmDpWriterGTestBase.hpp"
#include "config/FppConstantsAc.hpp"

namespace Svc {

class PrmDpWriterTester final : public PrmDpWriterGTestBase {
  public:
    // ----------------------------------------------------------------------
    // Constants
    // ----------------------------------------------------------------------

    // Maximum size of histories storing events, telemetry, and port outputs. Must hold one
    // getPrm entry per ID of the widest request the component accepts, since a request probes
    // every ID in its range.
    static constexpr FwSizeType MAX_HISTORY_SIZE = PrmDpWriterCfg::MAX_IDS_PER_REQUEST + 10;

    // Instance ID supplied to the component instance under test
    static const FwEnumStoreType TEST_INSTANCE_ID = 0;

    // Queue depth supplied to the component instance under test
    static const FwSizeType TEST_INSTANCE_QUEUE_DEPTH = 10;

    // The priority EntryContainer carries when a request selects the default, as reported in
    // the DpComplete and DpTruncated events
    static constexpr FwDpPriorityType DEFAULT_PRIORITY =
        static_cast<FwDpPriorityType>(PrmDpWriter::ContainerPriority::EntryContainer);

    // Number of entries the tester's fake parameter store holds
    static constexpr FwSizeType MAX_STORE_ENTRIES = 25;

  public:
    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

    //! Construct object PrmDpWriterTester
    //!
    //! \param connectGetPrm whether to connect the getPrm output port
    //! \param connectProductGetOut whether to connect the productGetOut output port
    //! \param connectProductSendOut whether to connect the productSendOut output port
    explicit PrmDpWriterTester(bool connectGetPrm = true,
                               bool connectProductGetOut = true,
                               bool connectProductSendOut = true);

    //! Destroy object PrmDpWriterTester
    ~PrmDpWriterTester();

  public:
    // ----------------------------------------------------------------------
    // Tests
    // ----------------------------------------------------------------------

    //! Test a nominal snapshot of the values within the requested range
    void testRequestDp();

    //! Test that an inverted range is rejected before anything else happens
    void testInvalidRange();

    //! Test that the widest range FwPrmIdType can express is rejected without probing
    void testWidestPossibleRange();

    //! Test that a range ending at the FwPrmIdType maximum terminates and probes every ID
    void testRangeAtTypeMaximum();

    //! Test that a range wider than PrmDpWriterCfg::MAX_IDS_PER_REQUEST is rejected
    void testRangeTooWide();

    //! Test that the widest permitted range is accepted
    void testMaxWidthRange();

    //! Test a range in which the parameter database holds no valid value
    void testEmptyRange();

    //! Test a failure to allocate the first container
    void testBufferFailure();

    //! Test chunking a snapshot across several containers
    void testChunking();

    //! Test that an entry too large for any container is dropped
    void testRecordTooLarge();

    //! Test a failure to allocate a replacement container mid-snapshot
    void testMidStreamBufferFailure();

    //! Test that a snapshot is refused when configureDp() was never called
    void testNotConfigured();

    //! Test that a snapshot is refused when getPrm is unconnected
    void testNotConfiguredGetPrmUnconnected();

    //! Test that a snapshot is refused when productGetOut is unconnected
    void testNotConfiguredProductGetOutUnconnected();

    //! Test that a snapshot is refused when productSendOut is unconnected
    void testNotConfiguredProductSendOutUnconnected();

    //! Verify that with several preconditions failing at once, the first in the documented
    //! check order is the one reported
    void testNotConfiguredPrecedence();

    //! Test that the RecordTooLarge warning throttles but numDropped does not
    void testRecordTooLargeThrottle();

    //! Test that the throttle persists across commands and CLEAR_EVENT_THROTTLE resets it
    void testClearEventThrottle();

    //! Verify that commands sent to a full queue are refused with BUSY, without an assert
    void testCommandsRejectedWhenQueueFull();

    //! Verify that a priority argument of 0 keeps the container's default priority
    void testDefaultPriority();

    //! Verify that a nonzero priority argument overrides the default on every container
    void testCommandedPriority();

    //! Verify that a snapshot covering exactly one slice, one slice and one ID, and several
    //! slices each probes every ID once, in order, and finishes with one completion event
    void testSliceBoundaries();

    //! Verify that a health ping queued during a snapshot is answered before the snapshot
    //! finishes, rather than after every ID has been probed
    void testPingServicedBetweenSlices();

    //! Verify that a second REQUEST_DP during a snapshot is refused with BUSY and does not
    //! disturb the snapshot in progress
    void testRequestBusyDuringSnapshot();

    //! Verify that a snapshot whose continuation cannot be queued finishes as truncated
    void testContinuationFailure();

    //! Test that the ping port echoes its key
    void testPing();

  private:
    // ----------------------------------------------------------------------
    // Helper functions
    // ----------------------------------------------------------------------

    //! Connect ports
    void connectPorts();

    //! Initialize components
    void initComponents();

    //! Add one entry to the tester's fake parameter store
    //!
    //! \param id the parameter ID
    //! \param value the serialized parameter value
    void addPrm(FwPrmIdType id, const Fw::ParamBuffer& value);

    //! Build a parameter value holding one U32
    static Fw::ParamBuffer makeU32Prm(U32 value);

    //! Build a parameter value holding the largest payload a ParamBuffer can carry
    static Fw::ParamBuffer makeMaxSizePrm();

    //! Configure the component for a buffer that holds exactly one record of the given
    //! parameter value, so that each in-range entry lands in its own container
    //!
    //! \param value the parameter value sizing the container
    //! \return the configured buffer size
    FwSizeType configureForOneRecordPerContainer(const Fw::ParamBuffer& value);

    //! Send REQUEST_DP and assert that it fails because exactly the given precondition is unmet
    //!
    //! \param cmdSeq the command sequence number to use
    //! \param reason the NotConfigured reason expected
    void checkNotConfigured(U32 cmdSeq, PrmDpWriter_NotConfiguredReason reason);

    //! Dispatch a queued REQUEST_DP and every continuation it posts, until the snapshot finishes
    void dispatchRequest();

    //! Dispatch one queued message and assert that the dispatch succeeded
    void dispatchOne();

    //! Assert that exactly the IDs in [startId, endId] were probed on getPrm, in ascending order
    //!
    //! \param startId the first ID expected
    //! \param endId the last ID expected
    void assertProbedRange(FwPrmIdType startId, FwPrmIdType endId);

    // ----------------------------------------------------------------------
    // Handler overrides
    // ----------------------------------------------------------------------

    //! Serve parameter values out of the tester's fake parameter store
    Fw::ParamValid from_getPrm_handler(FwIndexType portNum, FwPrmIdType id, Fw::ParamBuffer& val) override;

    //! Override productGet_handler to control allocation behavior and buffer backing
    Fw::Success::T productGet_handler(FwDpIdType id, FwSizeType dataSize, Fw::Buffer& buffer) override;

    //! Override productSend_handler to decode each sent container's records immediately,
    //! since the backing buffer memory is reused by subsequent dpGet calls
    void productSend_handler(FwDpIdType id, const Fw::Buffer& buffer) override;

  private:
    // ----------------------------------------------------------------------
    // Member variables
    // ----------------------------------------------------------------------

    //! The component under test
    PrmDpWriter component;

    //! Which output ports connectPorts() connects
    const bool m_connectGetPrm;
    const bool m_connectProductGetOut;
    const bool m_connectProductSendOut;

    //! One entry in the tester's fake parameter store
    struct StoreEntry {
        FwPrmIdType id = 0;
        Fw::ParamBuffer value;
    };

    //! The tester's fake parameter store, standing in for a parameter database
    StoreEntry m_store[MAX_STORE_ENTRIES];

    //! Number of valid entries in m_store
    FwSizeType m_numStoreEntries = 0;

    //! Backing storage for the data product buffer returned by productGet_handler. Reused for
    //! every dpGet call, so productSend_handler must decode a sent container's records before
    //! the next dpGet call overwrites this memory.
    U8 m_dpBuffer[FW_PARAM_BUFFER_MAX_SIZE + sizeof(FwPrmIdType) + 2 * sizeof(FwDpIdType)] = {};

    //! Size of the buffer passed to configureDp() in the current test; productGet_handler
    //! validates that every requested dataSize fits within this buffer once header/hash
    //! overhead is subtracted
    FwSizeType m_dpBufferSize = sizeof(m_dpBuffer);

    //! Set by tests to force every productGet_handler call to report an allocation failure
    bool m_dpGetShouldFail = false;

    //! If nonzero, the Nth productGet_handler call (1-indexed) reports an allocation failure;
    //! all other calls succeed.
    U32 m_dpGetFailOnCall = 0;

    //! Count of productGet_handler calls made so far in the current test
    U32 m_dpGetCallCount = 0;

    //! One decoded data product record, captured by productSend_handler
    struct DecodedRecord {
        FwPrmIdType id = 0;
        Fw::ParamBuffer value;
    };

    //! Records decoded from sent containers, in the order they were sent
    DecodedRecord m_decodedRecords[MAX_STORE_ENTRIES];

    //! Set by a test to have the next getPrm call fill the component's queue, standing in for
    //! other traffic that arrives while a slice is running. Cleared once it has done so.
    bool m_fillQueueOnGetPrm = false;

    //! Number of valid entries in m_decodedRecords
    FwSizeType m_numDecodedRecords = 0;

    //! Priority read out of each sent container's serialized header, in send order. Read from
    //! the header rather than from the container object, so the assertion covers what actually
    //! reaches the ground rather than only what was set in memory.
    FwDpPriorityType m_sentPriorities[MAX_STORE_ENTRIES] = {};

    //! Number of valid entries in m_sentPriorities
    FwSizeType m_numSentPriorities = 0;
};

}  // namespace Svc

#endif
