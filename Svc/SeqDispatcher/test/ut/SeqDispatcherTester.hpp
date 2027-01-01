// ======================================================================
// \title  SeqDispatcher/test/ut/Tester.hpp
// \author zimri.leisher
// \brief  hpp file for SeqDispatcher test harness implementation class
// ======================================================================

#ifndef TESTER_HPP
#define TESTER_HPP

#include <string>
#include <vector>
#include "SeqDispatcherGTestBase.hpp"
#include "Svc/SeqDispatcher/SeqDispatcher.hpp"
#include "TestUtils/RuleBasedTesting.hpp"

namespace Svc {

class SeqDispatcherTester : public SeqDispatcherGTestBase {
    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

  public:
    // Maximum size of histories storing events, telemetry, and port outputs
    static const U32 MAX_HISTORY_SIZE = 10;
    // Instance ID supplied to the component instance under test
    static const FwEnumStoreType TEST_INSTANCE_ID = 0;
    // Queue depth supplied to component instance under test
    static const FwSizeType TEST_INSTANCE_QUEUE_DEPTH = 10;

    //! Construct object SeqDispatcherTester
    //!
    SeqDispatcherTester();

    //! Destroy object SeqDispatcherTester
    //!
    ~SeqDispatcherTester();

  public:
    // ----------------------------------------------------------------------
    // Tests
    // ----------------------------------------------------------------------

    void testDispatch();
    void testLogStatus();
    void testRunArgsWithValidArguments();
    void testRunArgsWithMaxSizedArguments();
    void testRunArgsOnePastMaxSize();
    void testRunArgsNoSequencersAvailable();
    void testRunArgsBlockingVsNonBlocking();
    void testCancelName();
    void testCancelNameNotFound();
    void testCancelAll();
    void testCancelAllNoneRunning();
    void testPing();
    void testPingQueueFull();

  private:
    // ----------------------------------------------------------------------
    // Handlers for typed from ports
    // ----------------------------------------------------------------------

    void seqRunOut_handler(FwIndexType portNum,             //!< The port number
                           const Fw::StringBase& filename,  //!< The sequence file
                           const Svc::SeqArgs& args         //!< Sequence arguments
    );

    void seqCancelOut_handler(FwIndexType portNum  //!< The port number
    );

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
    SeqDispatcher component;

    // ----------------------------------------------------------------------
    // Rules-based tests: rules, helpers and shadow state
    // ----------------------------------------------------------------------

  public:
    //! Reset the shadow state used by the rules
    void rulesSetUp();

  public:
    // ----------------------------------------------------------------------
    // Rules (group: Dispatch)
    // ----------------------------------------------------------------------

    //! Dispatch a sequence with the RUN command
    FW_RBT_DEFINE_RULE(SeqDispatcherTester, Dispatch, RunCmd);

    //! Dispatch a sequence with the RUN_ARGS command
    FW_RBT_DEFINE_RULE(SeqDispatcherTester, Dispatch, RunArgsCmd);

    //! Dispatch a sequence through the seqRunIn port
    FW_RBT_DEFINE_RULE(SeqDispatcherTester, Dispatch, RunPort);

    //! A sequencer reports that it started a sequence
    FW_RBT_DEFINE_RULE(SeqDispatcherTester, Dispatch, SeqStart);

    //! A sequencer reports that it finished a sequence
    FW_RBT_DEFINE_RULE(SeqDispatcherTester, Dispatch, SeqDone);

    //! LOG_STATUS command
    FW_RBT_DEFINE_RULE(SeqDispatcherTester, Dispatch, LogStatus);

    //! CANCEL_NAME command
    FW_RBT_DEFINE_RULE(SeqDispatcherTester, Dispatch, CancelName);

    //! CANCEL_ALL command
    FW_RBT_DEFINE_RULE(SeqDispatcherTester, Dispatch, CancelAll);

  public:
    //! Apply the Dispatch rules in a random order
    void runRandomScenario(U32 steps);

  private:
    // ----------------------------------------------------------------------
    // Handlers for typed from ports
    // ----------------------------------------------------------------------

    void from_seqRunOut_handler(FwIndexType portNum, const Fw::StringBase& filename, const Svc::SeqArgs& args) override;

    void from_seqCancelOut_handler(FwIndexType portNum) override;

  private:
    // Command opcodes as declared in SeqDispatcherCommands.fppi (the component's own constants are not public)
    static constexpr FwOpcodeType OPCODE_RUN = 0;
    static constexpr FwOpcodeType OPCODE_RUN_ARGS = 1;
    static constexpr FwOpcodeType OPCODE_LOG_STATUS = 2;
    static constexpr FwOpcodeType OPCODE_CANCEL_NAME = 3;
    static constexpr FwOpcodeType OPCODE_CANCEL_ALL = 4;

  private:
    // ----------------------------------------------------------------------
    // Shadow model
    // ----------------------------------------------------------------------

    //! Expected view of one sequencer
    struct Slot {
        SeqDispatcher_CmdSequencerState state = SeqDispatcher_CmdSequencerState::AVAILABLE;
        std::string sequence = "<no seq>";
        FwOpcodeType opCode = 0;
        U32 cmdSeq = 0;
    };

    // ----------------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------------

    //! Expected number of available sequencers
    U32 available() const;

    //! First sequencer a dispatch would use, or -1
    FwIndexType nextAvailable() const;

    //! Pick a sequence name from a small pool so names collide
    static Fw::String pickName();

    //! Pick random sequence arguments
    static Svc::SeqArgs pickArgs();

    //! Dispatch one queued message
    void dispatch();

    //! Check a dispatch request and update the model
    //! \param isCommand: whether the request was a command (expects a response) or a port call
    void checkRun(bool isCommand,
                  FwOpcodeType opCode,
                  U32 cmdSeq,
                  const Fw::String& name,
                  Svc::BlockState block,
                  const Svc::SeqArgs& args);

    //! Check a cancel request applied to the given sequencers
    //! \return the number of sequencers canceled
    U32 checkCancel(const std::vector<FwIndexType>& candidates);

  private:
    Slot m_slots[SeqDispatcherSequencerPorts];  //!< Shadow sequencer table
    U32 m_dispatched;                           //!< Expected dispatchedCount
    U32 m_errors;                               //!< Expected errorCount
    U32 m_canceled;                             //!< Expected canceledCount
    U32 m_nextCmdSeq;                           //!< Command sequence number generator
    std::vector<FwIndexType> m_runPorts;        //!< Port numbers of captured seqRunOut calls
    std::vector<FwIndexType> m_cancelPorts;     //!< Port numbers of captured seqCancelOut calls
};

}  // namespace Svc

#endif
