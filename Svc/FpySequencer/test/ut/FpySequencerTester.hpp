// ======================================================================
// \title  FpySequencer/test/ut/Tester.hpp
// \author zimri.leisher
// \brief  hpp file for FpySequencer test harness implementation class
// ======================================================================

#ifndef FPYSEQUENCER_TESTER_HPP
#define FPYSEQUENCER_TESTER_HPP

#include <cstring>
#include <vector>
#include "FpySequencerGTestBase.hpp"
#include "Fw/Types/MallocAllocator.hpp"
#include "Svc/FpySequencer/FpySequencer.hpp"
#include "TestUtils/RuleBasedTesting.hpp"

namespace Svc {

class FpySequencerTester : public FpySequencerGTestBase, public ::testing::Test {
    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

  public:
    // Maximum size of histories storing events, telemetry, and port outputs
    static const FwSizeType MAX_HISTORY_SIZE = 100;
    // Instance ID supplied to the component instance under test
    static const FwSizeType TEST_INSTANCE_ID = 0;
    // Queue depth supplied to component instance under test
    static const FwSizeType TEST_INSTANCE_QUEUE_DEPTH = 10;

    //! Construct object FpySequencerTester
    //!
    FpySequencerTester();

    //! Destroy object FpySequencerTester
    //!
    ~FpySequencerTester();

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

  protected:
    // ----------------------------------------------------------------------
    // Variables
    // ----------------------------------------------------------------------

    //! The component under test
    //!
    FpySequencer cmp;
    FpySequencer& component;  // for compatibility

    // dispatches events from the queue until the component reaches the given state
    void dispatchUntilState(State state, U32 bound = 100);
    void resetRuntime();

    //! invokes a directive's internal interface handler while the sequencer is not awaiting a statement
    //! response, and again with the index of a sequence older than the running one, and checks that the
    //! directive is dropped with the matching warning each time, without running or sending a signal
    template <typename InvokeHandler>
    void checkDirectiveDropped(Fpy::DirectiveId id, InvokeHandler invokeHandler);

    // a sequence that you can build with the following functions
    Fpy::Sequence seq;
    U8 internalSeqBuf[Fpy::Sequence::SERIALIZED_SIZE] = {0};

    FwChanIdType nextTlmId;
    Fw::Time nextTlmTime;
    Fw::TlmBuffer nextTlmValue;

    FwPrmIdType nextPrmId;
    Fw::ParamBuffer nextPrmValue;

    // clears the sequence we're currently building
    void clearSeq();
    void allocMem(FwSizeType bytes = Fpy::Sequence::SERIALIZED_SIZE);
    // writes the sequence we're building to a file with the given name
    // writes up to maxBytes bytes
    void writeToFile(const char* name, FwSizeType maxBytes = Fpy::Sequence::SERIALIZED_SIZE);
    void removeFile(const char* name);
    void addDirective(Fpy::DirectiveId id, Fw::StatementArgBuffer& buf);
    void addArgumentSpec(Fw::String argName, Fw::String typeName, Fpy::StackSizeType argSize);

    void add_WAIT_REL();
    void add_WAIT_REL(FpySequencer_WaitRelDirective dir);
    void add_WAIT_ABS();
    void add_WAIT_ABS(FpySequencer_WaitAbsDirective dir);
    void add_GOTO(U32 stmtIdx);
    void add_GOTO(FpySequencer_GotoDirective dir);
    void add_IF(U32 gotoIfFalse);
    void add_IF(FpySequencer_IfDirective dir);
    void add_NO_OP();
    void add_PUSH_TLM_VAL(FwChanIdType id);
    void add_PUSH_TLM_VAL(FpySequencer_PushTlmValDirective dir);
    void add_PUSH_TLM_VAL_AND_TIME(FwChanIdType id);
    void add_PUSH_TLM_VAL_AND_TIME(FpySequencer_PushTlmValAndTimeDirective dir);
    void add_PUSH_PRM(FwPrmIdType id);
    void add_PUSH_PRM(FpySequencer_PushPrmDirective dir);
    void add_CONST_CMD(FwOpcodeType opcode);
    void add_CONST_CMD(FpySequencer_ConstCmdDirective dir);
    void add_STACK_OP(Fpy::DirectiveId op);
    void add_EXIT();
    void add_ALLOCATE(Fpy::StackSizeType size);
    void add_ALLOCATE(FpySequencer_AllocateDirective dir);
    void add_STORE_REL_CONST_OFFSET(Fpy::SignedStackSizeType lvarOffset, Fpy::StackSizeType size);
    void add_STORE_REL_CONST_OFFSET(FpySequencer_StoreRelConstOffsetDirective directive);
    void add_LOAD_REL(Fpy::SignedStackSizeType lvarOffset, Fpy::StackSizeType size);
    void add_LOAD_REL(FpySequencer_LoadRelDirective dir);
    void add_DISCARD(Fpy::StackSizeType size);
    void add_DISCARD(FpySequencer_DiscardDirective dir);
    void add_STACK_CMD(Fpy::StackSizeType size);
    void add_STACK_CMD(FpySequencer_StackCmdDirective dir);
    void add_MEMCMP(Fpy::StackSizeType size);
    void add_MEMCMP(FpySequencer_MemCmpDirective dir);
    void add_PUSH_TIME();
    void add_SET_SEED();
    void add_PUSH_RAND();
    void add_GET_FIELD(Fpy::StackSizeType parentSize, Fpy::StackSizeType memberSize);
    void add_GET_FIELD(FpySequencer_GetFieldDirective dir);
    void add_PEEK();
    void add_PEEK(FpySequencer_PeekDirective dir);
    void add_STORE_REL(Fpy::StackSizeType size);
    void add_STORE_REL(FpySequencer_StoreRelDirective dir);
    void add_CALL();
    void add_CALL(FpySequencer_CallDirective dir);
    void add_RETURN(Fpy::StackSizeType return_val_size, Fpy::StackSizeType call_args_size);
    void add_RETURN(FpySequencer_ReturnDirective dir);
    void add_LOAD_ABS(Fpy::StackSizeType globalOffset, Fpy::StackSizeType size);
    void add_LOAD_ABS(FpySequencer_LoadAbsDirective dir);
    void add_STORE_ABS(Fpy::StackSizeType size);
    void add_STORE_ABS(FpySequencer_StoreAbsDirective dir);
    void add_STORE_ABS_CONST_OFFSET(Fpy::StackSizeType globalOffset, Fpy::StackSizeType size);
    void add_STORE_ABS_CONST_OFFSET(FpySequencer_StoreAbsConstOffsetDirective dir);
    void add_POP_EVENT();
    void add_POP_SERIALIZABLE(FwIndexType portIndex, Fpy::StackSizeType size);
    void add_POP_SERIALIZABLE(FpySequencer_PopSerializableDirective dir);
    template <typename T>
    void add_PUSH_VAL(T val);
    //! Handle a text event
    void textLogIn(FwEventIdType id,                //!< The event ID
                   const Fw::Time& timeTag,         //!< The time
                   const Fw::LogSeverity severity,  //!< The severity
                   const Fw::TextLogString& text    //!< The event string
                   ) override;

    void writeAndRun();

    //! Default handler implementation for from_getTlmChan
    Fw::TlmValid from_getTlmChan_handler(FwIndexType portNum,  //!< The port number
                                         FwChanIdType id,      //!< Telemetry Channel ID
                                         Fw::Time& timeTag,    //!< Time Tag
                                         Fw::TlmBuffer& val    //!< Buffer containing serialized telemetry value.
                                                               //!< Size set to 0 if channel not found.
                                         ) override;

    //! Default handler implementation for from_getParam
    Fw::ParamValid from_getParam_handler(FwIndexType portNum,  //!< The port number
                                         FwPrmIdType id,       //!< Parameter ID
                                         Fw::ParamBuffer& val  //!< Buffer containing serialized parameter value.
                                                               //!< Unmodified if param not found.
                                         ) override;

    // Test helpers for serialOut port
    struct SerialOutCall {
        FwIndexType portNum;
        U8 data[Fpy::MAX_STACK_SIZE];
        FwSizeType dataSize;
    };
    std::vector<SerialOutCall> m_serialOutHistory;

    // Default handler implementation for from_serialOut_handler
    void from_serialOut_handler(FwIndexType portNum, Fw::LinearBufferBase& buffer) override;

    // Access to private and protected FpySequencer methods and members for UTs
    Signal tester_noOp_directiveHandler(const FpySequencer_NoOpDirective& directive, DirectiveError& err);
    Signal tester_waitRel_directiveHandler(const FpySequencer_WaitRelDirective& directive, DirectiveError& err);
    Signal tester_waitAbs_directiveHandler(const FpySequencer_WaitAbsDirective& directive, DirectiveError& err);
    Signal tester_goto_directiveHandler(const Svc::FpySequencer_GotoDirective& directive, DirectiveError& err);
    Signal tester_if_directiveHandler(const FpySequencer_IfDirective& directive, DirectiveError& err);
    Signal tester_pushPrm_directiveHandler(const FpySequencer_PushPrmDirective& directive, DirectiveError& err);
    Signal tester_pushTlmVal_directiveHandler(const FpySequencer_PushTlmValDirective& directive, DirectiveError& err);
    Signal tester_pushTlmValAndTime_directiveHandler(const FpySequencer_PushTlmValAndTimeDirective& directive,
                                                     DirectiveError& err);
    Signal tester_exit_directiveHandler(const FpySequencer_ExitDirective& directive, DirectiveError& err);
    Signal tester_constCmd_directiveHandler(const FpySequencer_ConstCmdDirective& directive, DirectiveError& err);
    Signal tester_stackOp_directiveHandler(const FpySequencer_StackOpDirective& directive, DirectiveError& err);
    Signal tester_discard_directiveHandler(const FpySequencer_DiscardDirective& directive, DirectiveError& err);
    Signal tester_stackCmd_directiveHandler(const FpySequencer_StackCmdDirective& directive, DirectiveError& err);
    Signal tester_memCmp_directiveHandler(const FpySequencer_MemCmpDirective& directive, DirectiveError& err);
    Signal tester_getField_directiveHandler(const FpySequencer_GetFieldDirective& directive, DirectiveError& err);
    Signal tester_peek_directiveHandler(const FpySequencer_PeekDirective& directive, DirectiveError& err);
    Signal tester_storeRel_directiveHandler(const FpySequencer_StoreRelDirective& directive, DirectiveError& err);
    Signal tester_call_directiveHandler(const FpySequencer_CallDirective& directive, DirectiveError& err);
    Signal tester_return_directiveHandler(const FpySequencer_ReturnDirective& directive, DirectiveError& err);
    Signal tester_loadAbs_directiveHandler(const FpySequencer_LoadAbsDirective& directive, DirectiveError& err);
    Signal tester_storeAbs_directiveHandler(const FpySequencer_StoreAbsDirective& directive, DirectiveError& err);
    Signal tester_storeAbsConstOffset_directiveHandler(const FpySequencer_StoreAbsConstOffsetDirective& directive,
                                                       DirectiveError& err);
    Signal tester_popEvent_directiveHandler(const FpySequencer_PopEventDirective& directive, DirectiveError& err);
    Signal tester_pushTime_directiveHandler(const FpySequencer_PushTimeDirective& directive, DirectiveError& err);
    Signal tester_setSeed_directiveHandler(const FpySequencer_SetSeedDirective& directive, DirectiveError& err);
    Signal tester_pushRand_directiveHandler(const FpySequencer_PushRandDirective& directive, DirectiveError& err);
    Signal tester_allocate_directiveHandler(const FpySequencer_AllocateDirective& directive, DirectiveError& err);
    Signal tester_loadRel_directiveHandler(const FpySequencer_LoadRelDirective& directive, DirectiveError& err);
    Signal tester_storeRelConstOffset_directiveHandler(const FpySequencer_StoreRelConstOffsetDirective& directive,
                                                       DirectiveError& err);
    Signal tester_pushVal_directiveHandler(const FpySequencer_PushValDirective& directive, DirectiveError& err);
    Signal tester_popSerializable_directiveHandler(const FpySequencer_PopSerializableDirective& directive,
                                                   DirectiveError& err);
    void tester_directive_waitRel_internalInterfaceHandler(const FpySequencer_WaitRelDirective& directive,
                                                           U64 sequenceIndex);
    void tester_directive_waitAbs_internalInterfaceHandler(const FpySequencer_WaitAbsDirective& directive,
                                                           U64 sequenceIndex);
    void tester_directive_goto_internalInterfaceHandler(const FpySequencer_GotoDirective& directive, U64 sequenceIndex);
    void tester_directive_if_internalInterfaceHandler(const FpySequencer_IfDirective& directive, U64 sequenceIndex);
    void tester_directive_noOp_internalInterfaceHandler(const FpySequencer_NoOpDirective& directive, U64 sequenceIndex);
    void tester_directive_pushTlmVal_internalInterfaceHandler(const FpySequencer_PushTlmValDirective& directive,
                                                              U64 sequenceIndex);
    void tester_directive_pushTlmValAndTime_internalInterfaceHandler(
        const FpySequencer_PushTlmValAndTimeDirective& directive,
        U64 sequenceIndex);
    void tester_directive_pushPrm_internalInterfaceHandler(const FpySequencer_PushPrmDirective& directive,
                                                           U64 sequenceIndex);
    void tester_directive_constCmd_internalInterfaceHandler(const FpySequencer_ConstCmdDirective& directive,
                                                            U64 sequenceIndex);
    void tester_directive_stackOp_internalInterfaceHandler(const FpySequencer_StackOpDirective& directive,
                                                           U64 sequenceIndex);
    void tester_directive_exit_internalInterfaceHandler(const FpySequencer_ExitDirective& directive, U64 sequenceIndex);
    void tester_directive_allocate_internalInterfaceHandler(const FpySequencer_AllocateDirective& directive,
                                                            U64 sequenceIndex);
    void tester_directive_storeRelConstOffset_internalInterfaceHandler(
        const FpySequencer_StoreRelConstOffsetDirective& directive,
        U64 sequenceIndex);
    void tester_directive_pushVal_internalInterfaceHandler(const FpySequencer_PushValDirective& directive,
                                                           U64 sequenceIndex);
    void tester_directive_loadRel_internalInterfaceHandler(const FpySequencer_LoadRelDirective& directive,
                                                           U64 sequenceIndex);
    void tester_directive_discard_internalInterfaceHandler(const FpySequencer_DiscardDirective& directive,
                                                           U64 sequenceIndex);
    void tester_directive_memCmp_internalInterfaceHandler(const FpySequencer_MemCmpDirective& directive,
                                                          U64 sequenceIndex);
    void tester_directive_stackCmd_internalInterfaceHandler(const FpySequencer_StackCmdDirective& directive,
                                                            U64 sequenceIndex);
    void tester_directive_pushTime_internalInterfaceHandler(const FpySequencer_PushTimeDirective& directive,
                                                            U64 sequenceIndex);
    void tester_directive_setSeed_internalInterfaceHandler(const FpySequencer_SetSeedDirective& directive,
                                                           U64 sequenceIndex);
    void tester_directive_pushRand_internalInterfaceHandler(const FpySequencer_PushRandDirective& directive,
                                                            U64 sequenceIndex);
    void tester_directive_getField_internalInterfaceHandler(const FpySequencer_GetFieldDirective& directive,
                                                            U64 sequenceIndex);
    void tester_directive_peek_internalInterfaceHandler(const FpySequencer_PeekDirective& directive, U64 sequenceIndex);
    void tester_directive_storeRel_internalInterfaceHandler(const FpySequencer_StoreRelDirective& directive,
                                                            U64 sequenceIndex);
    void tester_directive_call_internalInterfaceHandler(const FpySequencer_CallDirective& directive, U64 sequenceIndex);
    void tester_directive_return_internalInterfaceHandler(const FpySequencer_ReturnDirective& directive,
                                                          U64 sequenceIndex);
    void tester_directive_loadAbs_internalInterfaceHandler(const FpySequencer_LoadAbsDirective& directive,
                                                           U64 sequenceIndex);
    void tester_directive_storeAbs_internalInterfaceHandler(const FpySequencer_StoreAbsDirective& directive,
                                                            U64 sequenceIndex);
    void tester_directive_storeAbsConstOffset_internalInterfaceHandler(
        const FpySequencer_StoreAbsConstOffsetDirective& directive,
        U64 sequenceIndex);
    void tester_directive_popEvent_internalInterfaceHandler(const FpySequencer_PopEventDirective& directive,
                                                            U64 sequenceIndex);
    void tester_directive_popSerializable_internalInterfaceHandler(
        const FpySequencer_PopSerializableDirective& directive,
        U64 sequenceIndex);
    DirectiveError tester_op_or();
    DirectiveError tester_op_and();
    DirectiveError tester_op_ieq();
    DirectiveError tester_op_ine();
    DirectiveError tester_op_ult();
    DirectiveError tester_op_ule();
    DirectiveError tester_op_ugt();
    DirectiveError tester_op_uge();
    DirectiveError tester_op_slt();
    DirectiveError tester_op_sle();
    DirectiveError tester_op_sgt();
    DirectiveError tester_op_sge();
    DirectiveError tester_op_feq();
    DirectiveError tester_op_fne();
    DirectiveError tester_op_flt();
    DirectiveError tester_op_fle();
    DirectiveError tester_op_fgt();
    DirectiveError tester_op_fge();
    DirectiveError tester_op_not();
    DirectiveError tester_op_fpext();
    DirectiveError tester_op_fptrunc();
    DirectiveError tester_op_fptoui();
    DirectiveError tester_op_fptosi();
    DirectiveError tester_op_sitofp();
    DirectiveError tester_op_uitofp();
    DirectiveError tester_op_add();
    DirectiveError tester_op_sub();
    DirectiveError tester_op_mul();
    DirectiveError tester_op_udiv();
    DirectiveError tester_op_sdiv();
    DirectiveError tester_op_umod();
    DirectiveError tester_op_smod();
    DirectiveError tester_op_fadd();
    DirectiveError tester_op_fsub();
    DirectiveError tester_op_fmul();
    DirectiveError tester_op_fdiv();
    DirectiveError tester_op_fpow();
    DirectiveError tester_op_flog();
    DirectiveError tester_op_fmod();
    DirectiveError tester_op_siext_8_64();
    DirectiveError tester_op_siext_16_64();
    DirectiveError tester_op_siext_32_64();
    DirectiveError tester_op_ziext_8_64();
    DirectiveError tester_op_ziext_16_64();
    DirectiveError tester_op_ziext_32_64();
    DirectiveError tester_op_itrunc_64_8();
    DirectiveError tester_op_itrunc_64_16();
    DirectiveError tester_op_itrunc_64_32();
    DirectiveError tester_op_ffloor();
    DirectiveError tester_op_iabs();
    DirectiveError tester_op_fabs();
    FpySequencer::Runtime* tester_get_m_runtime_ptr();
    //! Reset getParam to unconnected (framework has no disconnect; reconstruct port in place)
    void tester_disconnect_getParam();
    Fw::ExternalSerializeBuffer* tester_get_m_sequenceBuffer_ptr();
    void tester_set_m_sequencesStarted(U64 val);
    void tester_set_m_statementsDispatched(U64 val);
    U64 tester_get_m_sequencesStarted();
    U64 tester_get_m_statementsDispatched();
    Fw::Success tester_deserializeDirective(const Fpy::Statement& stmt,
                                            Svc::FpySequencer::DirectiveUnion& deserializedDirective);
    Fpy::Sequence* tester_get_m_sequenceObj_ptr();
    Svc::Signal tester_dispatchStatement();
    Fw::Success tester_validate();
    bool tester_isRunningState(Svc::FpySequencer_SequencerStateMachineStateMachineBase::State state);
    Fw::String tester_get_m_sequenceFilePath();
    void tester_set_m_sequenceFilePath(Fw::String str);
    // directly invokes the setSequenceFilePath state machine action, bypassing the
    // command path (which truncates string args to FW_CMD_STRING_MAX_SIZE)
    void tester_setSequenceFilePath(const Svc::FpySequencer_SequenceExecutionArgs& args);
    Fw::Success tester_readBytes(Os::File& file,
                                 FwSizeType readLen,
                                 FpySequencer_FileReadStage readStage,
                                 bool updateCrc = true);
    Fw::Success tester_readFooter();
    Fw::Success tester_readBody();
    Fw::Success tester_readHeader();
    //! Assert that the only DirectiveDeserializeError event reports this statement
    void assertDirectiveDeserializeError(const Fpy::Statement& stmt,
                                         Fw::SerializeStatus errorCode,
                                         U64 buffLeft,
                                         U32 stmtIdx = 0);
    void tester_set_m_computedCRC(U32 crc);
    void tester_init_m_computedCRC();
    void tester_update_m_computedCRC(const U8* buffer, FwSizeType bufferSize);
    U32 tester_finalize_m_computedCRC();
    void tester_set_m_sequenceArgs(Svc::SeqArgs args);
    Svc::FpySequencer::BreakpointInfo* tester_get_m_breakpoint_ptr();
    Svc::Signal tester_checkStatementTimeout();
    Svc::Signal tester_checkShouldWake();
    Svc::FpySequencer::Telemetry* tester_get_m_tlm_ptr();
    void tester_doDispatch();
    FwSizeType tester_getMessagesAvailable();
    // dispatches messages until the queue is empty, including messages enqueued while dispatching
    void tester_dispatchAllMessages(U32 bound = 100);
    void tester_setState(Svc::FpySequencer_SequencerStateMachineStateMachineBase::State state);
    Svc::FpySequencer_SequencerStateMachineStateMachineBase::State tester_getState();
    void tester_dispatchDirective(const FpySequencer::DirectiveUnion& directive, const Fpy::DirectiveId& id);
    template <typename T>
    void tester_push(T val);
    template <typename T>
    T tester_pop();

  public:
    // ----------------------------------------------------------------------
    // Static methods for accessing protected opcodes
    // ----------------------------------------------------------------------

    //! Get the OPCODE_RUN value
    static FwOpcodeType get_OPCODE_RUN() { return FpySequencerComponentBase::OPCODE_RUN; }

    //! Get the OPCODE_RUN_ARGS value
    static FwOpcodeType get_OPCODE_RUN_ARGS() { return FpySequencerComponentBase::OPCODE_RUN_ARGS; }

    //! Get the OPCODE_VALIDATE value
    static FwOpcodeType get_OPCODE_VALIDATE() { return FpySequencerComponentBase::OPCODE_VALIDATE; }

    //! Get the OPCODE_VALIDATE_ARGS value
    static FwOpcodeType get_OPCODE_VALIDATE_ARGS() { return FpySequencerComponentBase::OPCODE_VALIDATE_ARGS; }

    //! Get the OPCODE_RUN_VALIDATED value
    static FwOpcodeType get_OPCODE_RUN_VALIDATED() { return FpySequencerComponentBase::OPCODE_RUN_VALIDATED; }

    //! Get the OPCODE_CANCEL value
    static FwOpcodeType get_OPCODE_CANCEL() { return FpySequencerComponentBase::OPCODE_CANCEL; }

    //! Get the OPCODE_CLEAR_BREAKPOINT value
    static FwOpcodeType get_OPCODE_CLEAR_BREAKPOINT() { return FpySequencerComponentBase::OPCODE_CLEAR_BREAKPOINT; }

    //! Get the OPCODE_SET_BREAKPOINT value
    static FwOpcodeType get_OPCODE_SET_BREAKPOINT() { return FpySequencerComponentBase::OPCODE_SET_BREAKPOINT; }

    //! Get the OPCODE_BREAK value
    static FwOpcodeType get_OPCODE_BREAK() { return FpySequencerComponentBase::OPCODE_BREAK; }

    //! Get the OPCODE_CONTINUE value
    static FwOpcodeType get_OPCODE_CONTINUE() { return FpySequencerComponentBase::OPCODE_CONTINUE; }

    //! Get the OPCODE_STEP value
    static FwOpcodeType get_OPCODE_STEP() { return FpySequencerComponentBase::OPCODE_STEP; }

    //! Get the OPCODE_DUMP_STACK_TO_FILE value
    static FwOpcodeType get_OPCODE_DUMP_STACK_TO_FILE() { return FpySequencerComponentBase::OPCODE_DUMP_STACK_TO_FILE; }

  public:
    // ----------------------------------------------------------------------
    // Rules (group: Sequencer)
    // ----------------------------------------------------------------------

    //! Run a program of stack operations up to a breakpoint on its last statement
    FW_RBT_DEFINE_RULE(FpySequencerTester, Sequencer, RunProgram);

    //! Write the stack of a paused sequence to a file
    FW_RBT_DEFINE_RULE(FpySequencerTester, Sequencer, DumpStack);

    //! Let a paused sequence run to its end
    FW_RBT_DEFINE_RULE(FpySequencerTester, Sequencer, Continue);

    //! Cancel a sequence, by command or by port
    FW_RBT_DEFINE_RULE(FpySequencerTester, Sequencer, Cancel);

    //! Send a command that the state does not take
    FW_RBT_DEFINE_RULE(FpySequencerTester, Sequencer, InvalidCommand);

    //! Ping the component
    FW_RBT_DEFINE_RULE(FpySequencerTester, Sequencer, Ping);

  public:
    //! Apply the Sequencer rules in a random order
    void runRandomRules(U32 steps);

    // ----------------------------------------------------------------------
    // Tests with a fixed order
    // ----------------------------------------------------------------------
    //! Give the component the memory of a sequence, and a time
    void rulesSetUp();

    //! Give the memory back and remove the files of the rules
    void rulesTearDown();

    //! Statements with arguments that are cut short, or that do not make sense
    void rulesTestDirectiveArguments();

    //! Statements with a directive that the sequencer does not know
    void rulesTestUnknownDirectives();

    //! The telemetry of a paused sequence says what the next statement is
    void rulesTestDebugTelemetry();

    //! Run a sequence of two commands, up to the first command
    //! \return The context of the command, to send with the response
    void rulesRunCommands(FwOpcodeType command, U32& context);

    //! Check that the sequencer sent one command
    void rulesCheckCommand(FwOpcodeType command, U32& context);

    //! Check the ports after a file that the sequencer does not take
    void rulesCheckRejected();

    //! Check that the sequence failed, with one event
    void rulesCheckFailed();

    //! The responses of the commands of a sequence
    void rulesTestCommandResponses();

    //! Set the time that a statement may take
    void rulesSetTimeout(F32 seconds);

    //! Call the timer port, and run the component
    void rulesCheckTimers();

    //! The time that a statement may take
    void rulesTestTimeouts();

    //! A request for telemetry when the queue is full
    void rulesTestTelemetryWithFullQueue();

    //! Files that the sequencer cannot write
    void rulesTestStackFileErrors();

    //! Sequence files that the sequencer cannot take
    void rulesTestSequenceFileErrors();

  public:
    // ----------------------------------------------------------------------
    // Rules helpers and shadow model. The rules check only what leaves the
    // component: command responses, events, telemetry, commands and files.
    // ----------------------------------------------------------------------

    //! What the test makes wrong in a sequence file
    enum RulesDamage : U32 {
        DAMAGE_NONE,    //!< Nothing
        DAMAGE_COUNT,   //!< The header has one statement more than the file
        DAMAGE_CRC,     //!< The footer has another checksum
        DAMAGE_SCHEMA,  //!< The header has another version of the format
        DAMAGE_SHORT,   //!< The file has one byte less
        DAMAGE_EXTRA,   //!< The file has one byte more
        DAMAGE_OPCODE   //!< The first statement has a directive that is not one
    };

    //! The stack of the model: bytes, with the most significant byte of each value first
    class RulesStack {
      public:
        std::vector<U8> bytes;

        void pushBytes(const U8* data, FwSizeType size) { this->bytes.insert(this->bytes.end(), data, data + size); }

        void pushInt(U64 value, U32 size) {
            for (U32 i = 0; i < size; i++) {
                this->bytes.push_back(static_cast<U8>(value >> (8 * (size - 1 - i))));
            }
        }

        U64 popInt(U32 size) {
            U64 value = 0;
            const FwSizeType start = this->bytes.size() - size;
            for (U32 i = 0; i < size; i++) {
                value = (value << 8) | this->bytes[start + i];
            }
            this->bytes.resize(start);
            return value;
        }

        void pushBool(bool value) {
            this->pushInt(
                value ? static_cast<U64>(FW_SERIALIZE_TRUE_VALUE) : static_cast<U64>(FW_SERIALIZE_FALSE_VALUE), 1);
        }
        void pushU64(U64 value) { this->pushInt(value, 8); }
        void pushI64(I64 value) { this->pushInt(static_cast<U64>(value), 8); }
        void pushF64(F64 value) {
            U64 bits = 0;
            (void)memcpy(&bits, &value, sizeof(bits));
            this->pushInt(bits, 8);
        }
        void pushF32(F32 value) {
            U32 bits = 0;
            (void)memcpy(&bits, &value, sizeof(bits));
            this->pushInt(bits, 4);
        }
        U64 popU64() { return this->popInt(8); }
        I64 popI64() { return static_cast<I64>(this->popInt(8)); }
        F64 popF64() {
            const U64 bits = this->popInt(8);
            F64 value = 0.0;
            (void)memcpy(&value, &bits, sizeof(value));
            return value;
        }
        F32 popF32() {
            const U32 bits = static_cast<U32>(this->popInt(4));
            F32 value = 0.0F;
            (void)memcpy(&value, &bits, sizeof(value));
            return value;
        }
    };

  private:
    bool m_rulesSetUp = false;  //!< Whether the rules took memory for the component

    //! Where the sequencer is, when its queue is empty
    enum class RulesState {
        IDLE,   //!< No sequence
        PAUSED  //!< A sequence, paused before its last statement
    };

    // ----------------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------------
    //! Run the component task until its queue is empty
    void rulesDrain();

    //! Add a statement to the program
    void rulesAddStatement(Fpy::DirectiveId::T id, const U8* args, FwSizeType size);

    //! Add a statement that sends a command with no arguments
    void rulesAddCommand(FwOpcodeType opcode);

    //! Add a statement that pushes the top of the model stack, from a given size on
    void rulesAddPush(FwSizeType from);

    //! Pick 64 bits of integer: often a value at an end of a range
    U64 rulesPickInteger() const;

    //! Pick a finite double: often a whole number
    F64 rulesPickFinite() const;

    //! Pick any double
    F64 rulesPickDouble() const;

    //! Add an operation to the program, with statements that push its operands, and run it in the model
    //! \return The error of the operation in the model
    Fpy::DirectiveErrorCode::T rulesAddOp(Fpy::DirectiveId::T id);

    //! Write the program to the sequence file
    //! \param damage What to make wrong in the file
    void rulesWriteSequence(U32 damage = DAMAGE_NONE);

    //! Check a channel that the component sends when its value changes
    template <typename HistoryT, typename T>
    void rulesCheckChannel(const HistoryT& history, const T& expected, bool& known, T& last, bool check = true);

    //! Ask for the telemetry, and check it with the model
    void rulesCheckTelemetry();

    //! Check that the last command gave one response
    void rulesCheckResponse(FwOpcodeType opcode, U32 seqNum, Fw::CmdResponse response);

  private:
    Fw::MallocAllocator m_rulesAllocator;           //!< The memory of the sequence
    std::vector<Fpy::Statement> m_rulesStatements;  //!< The program that the test writes

    Fpy::StackSizeType m_rulesArgumentSize = 0;  //!< The size of the argument that the sequence file takes

    // The model
    RulesState m_rulesState = RulesState::IDLE;  //!< Where the sequencer is
    RulesStack m_rulesStack;                     //!< The stack of the program
    U32 m_rulesSeq = 0;                          //!< The sequence number of the last command
    bool m_rulesBlocked = false;                 //!< Whether the command that ran the sequence waits for its end
    U32 m_rulesRunSeq = 0;                       //!< The sequence number of the command that ran the sequence
    bool m_rulesRan = false;                     //!< Whether a statement has run
    U32 m_rulesLast = 0;                         //!< The index of the last statement of the sequence
    bool m_rulesAtEnd = false;                   //!< Whether the paused sequence is after its last statement
    U64 m_rulesSucceeded = 0;                    //!< The sequences that came to their end
    U64 m_rulesFailed = 0;                       //!< The sequences that failed
    U64 m_rulesCancelled = 0;                    //!< The sequences that were cancelled
    Fpy::DirectiveErrorCode::T m_rulesError = Fpy::DirectiveErrorCode::NO_ERROR;  //!< The error of the last failure
    U64 m_rulesErrorIndex = 0;                                                    //!< The statement of the last failure
    Fpy::DirectiveId::T m_rulesErrorId = Fpy::DirectiveId::NO_OP;                 //!< The directive of the last failure

    //! The last value that each channel sent: a channel sends when its value changes
    struct RulesLastTelemetry {
        bool stackKnown = false;
        Fpy::StackSizeType stack = 0;
        bool succeededKnown = false;
        U64 succeeded = 0;
        bool failedKnown = false;
        U64 failed = 0;
        bool cancelledKnown = false;
        U64 cancelled = 0;
        bool errorKnown = false;
        Fpy::DirectiveErrorCode error;
        bool errorIndexKnown = false;
        U64 errorIndex = 0;
        bool errorIdKnown = false;
        Fpy::DirectiveId errorId;
    } m_tlm;
};

class FpySequencer_SequencerStateMachineTester {
    // ----------------------------------------------------------------------
    // Construction and destruction
    // ----------------------------------------------------------------------

  public:
    //! Construct object FpySequencer_SequencerStateMachineTester
    //!
    FpySequencer_SequencerStateMachineTester();

    //! Destroy object FpySequencer_SequencerStateMachineTester
    //!
    ~FpySequencer_SequencerStateMachineTester();

    // ----------------------------------------------------------------------
    // Test access to private and protected methods and members
    // ----------------------------------------------------------------------
    static void setState(FpySequencer_SequencerStateMachineStateMachineBase& sm, State s) { sm.m_state = s; }
};

template <typename InvokeHandler>
void FpySequencerTester::checkDirectiveDropped(Fpy::DirectiveId id, InvokeHandler invokeHandler) {
    const U64 currentSequenceIndex = 2;
    const U64 oldSequenceIndex = currentSequenceIndex - 1;
    const FwSizeType messagesQueued = this->cmp.m_queue.getMessagesAvailable();
    const Fpy::StackSizeType stackSize = this->cmp.m_runtime.stack.size;
    tester_set_m_sequencesStarted(currentSequenceIndex);

    // a directive serviced after its sequence was cancelled
    this->clearHistory();
    tester_setState(State::IDLE);
    invokeHandler(currentSequenceIndex);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_DirectiveWhileNotAwaiting_SIZE(1);
    ASSERT_EVENTS_DirectiveWhileNotAwaiting(0, id, static_cast<I32>(State::IDLE));
    ASSERT_from_cmdOut_SIZE(0);
    ASSERT_EQ(this->cmp.m_queue.getMessagesAvailable(), messagesQueued);
    ASSERT_EQ(this->cmp.m_runtime.stack.size, stackSize);

    // a directive serviced while a newer sequence awaits its own statement response
    this->clearHistory();
    tester_setState(State::RUNNING_AWAITING_STATEMENT_RESPONSE);
    invokeHandler(oldSequenceIndex);
    ASSERT_EVENTS_SIZE(1);
    ASSERT_EVENTS_DirectiveFromOldSequence_SIZE(1);
    ASSERT_EVENTS_DirectiveFromOldSequence(0, id, oldSequenceIndex, currentSequenceIndex);
    ASSERT_from_cmdOut_SIZE(0);
    ASSERT_EQ(this->cmp.m_queue.getMessagesAvailable(), messagesQueued);
    ASSERT_EQ(this->cmp.m_runtime.stack.size, stackSize);
}

}  // namespace Svc

#endif
