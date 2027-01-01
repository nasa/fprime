// ======================================================================
// \title  FpySequencer.hpp
// \author zimri.leisher
// \brief  cpp file for FpySequencer test harness implementation class
// ======================================================================

#include "FpySequencerTester.hpp"
#include "Os/FileSystem.hpp"
#include "Svc/FpySequencer/FppConstantsAc.hpp"

namespace Svc {

// ----------------------------------------------------------------------
// Construction and destruction
// ----------------------------------------------------------------------

FpySequencerTester ::FpySequencerTester()
    : FpySequencerGTestBase("FpySequencerTester", FpySequencerTester::MAX_HISTORY_SIZE),
      cmp("FpySequencer"),
      component(cmp) {
    this->connectPorts();
    this->initComponents();
    clearSeq();
}

FpySequencerTester ::~FpySequencerTester() {
    if (this->m_rulesSetUp) {
        this->rulesTearDown();
    }
    this->component.deinit();
}

void FpySequencerTester::connectPorts() {
    // Connect special input ports
    this->connect_to_cmdIn(0, this->component.get_cmdIn_InputPort(0));

    // Connect special output ports
    this->component.set_cmdRegOut_OutputPort(0, this->get_from_cmdRegOut(0));
    this->component.set_cmdResponseOut_OutputPort(0, this->get_from_cmdResponseOut(0));
    this->component.set_logOut_OutputPort(0, this->get_from_logOut(0));
#if FW_ENABLE_TEXT_LOGGING == 1
    this->component.set_logTextOut_OutputPort(0, this->get_from_logTextOut(0));
#endif
    this->component.set_prmGet_OutputPort(0, this->get_from_prmGet(0));
    this->component.set_prmSet_OutputPort(0, this->get_from_prmSet(0));
    this->component.set_timeCaller_OutputPort(0, this->get_from_timeCaller(0));
    this->component.set_tlmOut_OutputPort(0, this->get_from_tlmOut(0));

    // Connect typed input ports
    this->connect_to_checkTimers(0, this->component.get_checkTimers_InputPort(0));
    this->connect_to_cmdResponseIn(0, this->component.get_cmdResponseIn_InputPort(0));
    this->connect_to_pingIn(0, this->component.get_pingIn_InputPort(0));
    this->connect_to_seqCancelIn(0, this->component.get_seqCancelIn_InputPort(0));
    this->connect_to_seqRunIn(0, this->component.get_seqRunIn_InputPort(0));
    this->connect_to_tlmWrite(0, this->component.get_tlmWrite_InputPort(0));

    // Connect typed output ports
    this->component.set_cmdOut_OutputPort(0, this->get_from_cmdOut(0));
    this->component.set_getParam_OutputPort(0, this->get_from_getParam(0));
    this->component.set_getTlmChan_OutputPort(0, this->get_from_getTlmChan(0));
    this->component.set_pingOut_OutputPort(0, this->get_from_pingOut(0));
    this->component.set_seqDoneOut_OutputPort(0, this->get_from_seqDoneOut(0));
    this->component.set_seqStartOut_OutputPort(0, this->get_from_seqStartOut(0));

    // Connect serial output ports - SKIP port 1 for testing SERIAL_PORT_NOT_CONNECTED
    for (FwIndexType i = 0; i < 5; i++) {
        if (i == 1) {
            continue;  // Leave port 1 disconnected for testing
        }
        this->component.set_serialOut_OutputPort(i, this->get_from_serialOut(i));
    }
}

void FpySequencerTester::initComponents() {
    this->init();
    this->component.init(TEST_INSTANCE_QUEUE_DEPTH, TEST_INSTANCE_ID);
}

// dispatches events from the queue until the cmp reaches the given state
void FpySequencerTester::dispatchUntilState(State state, U32 bound) {
    U64 iters = 0;
    while (cmp.sequencer_getState() != state && iters < bound) {
        if (cmp.m_queue.getMessagesAvailable() == 0) {
            break;
        }
        cmp.doDispatch();
        iters++;
    }
    ASSERT_EQ(cmp.sequencer_getState(), state);
}

void FpySequencerTester::allocMem(FwSizeType bytes) {
    if (bytes > sizeof(internalSeqBuf)) {
        bytes = sizeof(internalSeqBuf);
    }
    cmp.m_sequenceBuffer.setExtBuffer(internalSeqBuf, bytes);
}

void FpySequencerTester::clearSeq() {
    seq = Fpy::Sequence();
    seq.get_header().set_schemaVersion(Fpy::SCHEMA_VERSION);
}

// writes the sequence we're building to a file with the given name
void FpySequencerTester::writeToFile(const char* name, FwSizeType maxBytes) {
    Os::File outputFile;
    ASSERT_EQ(outputFile.open(name, Os::FileInterface::OPEN_CREATE, Os::FileInterface::OverwriteType::OVERWRITE),
              Os::File::Status::OP_OK);

    // TODO is this okay to declare on stack? this could stack overflow, it's like 500 KB with default configs
    U8 data[Fpy::Sequence::SERIALIZED_SIZE];
    Fw::ExternalSerializeBuffer buf;
    buf.setExtBuffer(data, sizeof(data));

    // Calculate body size (arg_specs and statements)
    for (U32 ii = 0; ii < seq.get_header().get_argumentCount(); ii++) {
        ASSERT_EQ(buf.serializeFrom(seq.get_args()[ii]), Fw::SerializeStatus::FW_SERIALIZE_OK);
    }
    for (U32 ii = 0; ii < seq.get_header().get_statementCount(); ii++) {
        ASSERT_EQ(buf.serializeFrom(seq.get_statements()[ii]), Fw::SerializeStatus::FW_SERIALIZE_OK);
    }

    seq.get_header().set_bodySize(static_cast<U32>(buf.getSize()));
    buf.resetSer();

    // Write header using FPP auto-generated serialization
    ASSERT_EQ(buf.serializeFrom(seq.get_header()), Fw::SerializeStatus::FW_SERIALIZE_OK);

    // Write arg_specs in Fpy variable-length format
    for (U32 ii = 0; ii < seq.get_header().get_argumentCount(); ii++) {
        const Fpy::ArgSpec& argSpec = seq.get_args()[ii];
        ASSERT_EQ(buf.serializeFrom(argSpec.get_argName()), Fw::SerializeStatus::FW_SERIALIZE_OK);

        ASSERT_EQ(buf.serializeFrom(argSpec.get_typeName()), Fw::SerializeStatus::FW_SERIALIZE_OK);
        // Write size
        ASSERT_EQ(buf.serializeFrom(argSpec.get_argSize()), Fw::SerializeStatus::FW_SERIALIZE_OK);
    }

    // Write statements
    for (U32 ii = 0; ii < seq.get_header().get_statementCount(); ii++) {
        ASSERT_EQ(buf.serializeFrom(seq.get_statements()[ii]), Fw::SerializeStatus::FW_SERIALIZE_OK);
    }

    Utils::Hash hash;
    hash.update(buf.getBuffAddr(), buf.getSize());
    U32 crc = 0;
    hash.finalize(crc);

    seq.get_footer().set_crc(crc);

    ASSERT_EQ(buf.serializeFrom(seq.get_footer()), Fw::SerializeStatus::FW_SERIALIZE_OK);

    FwSizeType intendedWriteSize = buf.getSize();
    if (intendedWriteSize > maxBytes) {
        intendedWriteSize = maxBytes;
    }
    FwSizeType actualWriteSize = intendedWriteSize;
    ASSERT_EQ(outputFile.write(buf.getBuffAddr(), actualWriteSize), Os::File::Status::OP_OK);
    ASSERT_EQ(intendedWriteSize, actualWriteSize);

    outputFile.close();
}

void FpySequencerTester::removeFile(const char* name) {
    Os::FileSystem::removeFile(name);
}

void FpySequencerTester::addArgumentSpec(Fw::String argName, Fw::String typeName, Fpy::StackSizeType argSize) {
    U8 argCount = seq.get_header().get_argumentCount();
    FW_ASSERT(argCount < Fpy::MAX_SEQUENCE_ARG_COUNT);

    Fpy::ArgSpec& argSpec = seq.get_args()[argCount];

    // Set arg_name
    FW_ASSERT(argName.length() <= Fpy::MAX_ARG_SPEC_NAME_LEN);
    argSpec.set_argName(argName);

    // Set type_name
    FW_ASSERT(typeName.length() <= Fpy::MAX_ARG_SPEC_NAME_LEN);
    argSpec.set_typeName(typeName);

    // Set size
    argSpec.set_argSize(argSize);

    // Increment argument count
    seq.get_header().set_argumentCount(++argCount);
}

void FpySequencerTester::resetRuntime() {
    // explicitly call dtor
    cmp.m_runtime.~Runtime();
    new (&cmp.m_runtime) FpySequencer::Runtime();
}

void FpySequencerTester::addDirective(Fpy::DirectiveId id, Fw::StatementArgBuffer& buf) {
    Fpy::Statement stmt(id.e, buf);

    // if fails, cannot add a new stmt (out of space)
    FW_ASSERT(seq.get_header().get_statementCount() < std::numeric_limits<U16>::max());

    U16 stateCount = seq.get_header().get_statementCount();
    seq.get_statements()[stateCount] = stmt;
    seq.get_header().set_statementCount(static_cast<U16>(stateCount + 1));
}

void FpySequencerTester::add_WAIT_REL() {
    add_WAIT_REL(FpySequencer_WaitRelDirective());
}

void FpySequencerTester::add_WAIT_REL(FpySequencer_WaitRelDirective dir) {
    Fw::StatementArgBuffer buf;
    addDirective(Fpy::DirectiveId::WAIT_REL, buf);
}

void FpySequencerTester::add_WAIT_ABS() {
    add_WAIT_ABS(FpySequencer_WaitAbsDirective());
}

void FpySequencerTester::add_WAIT_ABS(FpySequencer_WaitAbsDirective dir) {
    Fw::StatementArgBuffer buf;
    addDirective(Fpy::DirectiveId::WAIT_ABS, buf);
}

void FpySequencerTester::add_GOTO(U32 stmtIdx) {
    add_GOTO(FpySequencer_GotoDirective(stmtIdx));
}

void FpySequencerTester::add_GOTO(FpySequencer_GotoDirective dir) {
    Fw::StatementArgBuffer buf;
    FW_ASSERT(buf.serializeFrom(dir) == Fw::SerializeStatus::FW_SERIALIZE_OK);
    addDirective(Fpy::DirectiveId::GOTO, buf);
}

void FpySequencerTester::add_IF(U32 gotoIfFalse) {
    add_IF(FpySequencer_IfDirective(gotoIfFalse));
}

void FpySequencerTester::add_IF(FpySequencer_IfDirective dir) {
    Fw::StatementArgBuffer buf;
    FW_ASSERT(buf.serializeFrom(dir) == Fw::SerializeStatus::FW_SERIALIZE_OK);
    addDirective(Fpy::DirectiveId::IF, buf);
}

void FpySequencerTester::add_NO_OP() {
    Fw::StatementArgBuffer buf;
    addDirective(Fpy::DirectiveId::NO_OP, buf);
}

void FpySequencerTester::add_PUSH_TLM_VAL(FwChanIdType id) {
    add_PUSH_TLM_VAL(FpySequencer_PushTlmValDirective(id));
}

void FpySequencerTester::add_PUSH_TLM_VAL(FpySequencer_PushTlmValDirective dir) {
    Fw::StatementArgBuffer buf;
    FW_ASSERT(buf.serializeFrom(dir) == Fw::SerializeStatus::FW_SERIALIZE_OK);
    addDirective(Fpy::DirectiveId::PUSH_TLM_VAL, buf);
}

void FpySequencerTester::add_PUSH_TLM_VAL_AND_TIME(FwChanIdType id) {
    add_PUSH_TLM_VAL_AND_TIME(FpySequencer_PushTlmValAndTimeDirective(id));
}

void FpySequencerTester::add_PUSH_TLM_VAL_AND_TIME(FpySequencer_PushTlmValAndTimeDirective dir) {
    Fw::StatementArgBuffer buf;
    FW_ASSERT(buf.serializeFrom(dir) == Fw::SerializeStatus::FW_SERIALIZE_OK);
    addDirective(Fpy::DirectiveId::PUSH_TLM_VAL_AND_TIME, buf);
}

void FpySequencerTester::add_PUSH_PRM(FwPrmIdType id) {
    add_PUSH_PRM(FpySequencer_PushPrmDirective(id));
}

void FpySequencerTester::add_PUSH_PRM(FpySequencer_PushPrmDirective dir) {
    Fw::StatementArgBuffer buf;
    FW_ASSERT(buf.serializeFrom(dir) == Fw::SerializeStatus::FW_SERIALIZE_OK);
    addDirective(Fpy::DirectiveId::PUSH_PRM, buf);
}

void FpySequencerTester::add_CONST_CMD(FwOpcodeType opcode) {
    add_CONST_CMD(FpySequencer_ConstCmdDirective(opcode, 0, 0));
}

void FpySequencerTester::add_CONST_CMD(FpySequencer_ConstCmdDirective dir) {
    Fw::StatementArgBuffer buf;
    FW_ASSERT(buf.serializeFrom(dir.get_opCode()) == Fw::SerializeStatus::FW_SERIALIZE_OK);
    FW_ASSERT(buf.serializeFrom(dir.get_argBuf(), dir.get__argBufSize(), Fw::Serialization::OMIT_LENGTH) ==
              Fw::SerializeStatus::FW_SERIALIZE_OK);
    addDirective(Fpy::DirectiveId::CONST_CMD, buf);
}

void FpySequencerTester::add_STACK_OP(Fpy::DirectiveId op) {
    Fw::StatementArgBuffer buf;
    addDirective(op, buf);
}

void FpySequencerTester::add_EXIT() {
    Fw::StatementArgBuffer buf;
    addDirective(Fpy::DirectiveId::EXIT, buf);
}
void FpySequencerTester::add_ALLOCATE(Fpy::StackSizeType size) {
    add_ALLOCATE(FpySequencer_AllocateDirective(size));
}
void FpySequencerTester::add_ALLOCATE(FpySequencer_AllocateDirective dir) {
    Fw::StatementArgBuffer buf;
    FW_ASSERT(buf.serializeFrom(dir) == Fw::SerializeStatus::FW_SERIALIZE_OK);
    addDirective(Fpy::DirectiveId::ALLOCATE, buf);
}
void FpySequencerTester::add_STORE_REL_CONST_OFFSET(Fpy::SignedStackSizeType lvarOffset, Fpy::StackSizeType size) {
    add_STORE_REL_CONST_OFFSET(FpySequencer_StoreRelConstOffsetDirective(lvarOffset, size));
}
void FpySequencerTester::add_STORE_REL_CONST_OFFSET(FpySequencer_StoreRelConstOffsetDirective dir) {
    Fw::StatementArgBuffer buf;
    FW_ASSERT(buf.serializeFrom(dir) == Fw::SerializeStatus::FW_SERIALIZE_OK);
    addDirective(Fpy::DirectiveId::STORE_REL_CONST_OFFSET, buf);
}
void FpySequencerTester::add_LOAD_REL(Fpy::SignedStackSizeType lvarOffset, Fpy::StackSizeType size) {
    add_LOAD_REL(FpySequencer_LoadRelDirective(lvarOffset, size));
}
void FpySequencerTester::add_LOAD_REL(FpySequencer_LoadRelDirective dir) {
    Fw::StatementArgBuffer buf;
    FW_ASSERT(buf.serializeFrom(dir) == Fw::SerializeStatus::FW_SERIALIZE_OK);
    addDirective(Fpy::DirectiveId::LOAD_REL, buf);
}
template <typename T>
void FpySequencerTester::add_PUSH_VAL(T val) {
    Fw::StatementArgBuffer buf;
    FW_ASSERT(buf.serializeFrom(val) == Fw::SerializeStatus::FW_SERIALIZE_OK);
    addDirective(Fpy::DirectiveId::PUSH_VAL, buf);
}

template void FpySequencerTester::add_PUSH_VAL(U8);
template void FpySequencerTester::add_PUSH_VAL(U16);
template void FpySequencerTester::add_PUSH_VAL(U32);
template void FpySequencerTester::add_PUSH_VAL(U64);
template void FpySequencerTester::add_PUSH_VAL(I8);
template void FpySequencerTester::add_PUSH_VAL(I16);
template void FpySequencerTester::add_PUSH_VAL(I32);
template void FpySequencerTester::add_PUSH_VAL(I64);
void FpySequencerTester::add_DISCARD(Fpy::StackSizeType size) {
    add_DISCARD(FpySequencer_DiscardDirective(size));
}
void FpySequencerTester::add_DISCARD(FpySequencer_DiscardDirective dir) {
    Fw::StatementArgBuffer buf;
    FW_ASSERT(buf.serializeFrom(dir) == Fw::SerializeStatus::FW_SERIALIZE_OK);
    addDirective(Fpy::DirectiveId::DISCARD, buf);
}
void FpySequencerTester::add_STACK_CMD(Fpy::StackSizeType size) {
    add_STACK_CMD(FpySequencer_StackCmdDirective(size));
}
void FpySequencerTester::add_STACK_CMD(FpySequencer_StackCmdDirective dir) {
    Fw::StatementArgBuffer buf;
    FW_ASSERT(buf.serializeFrom(dir) == Fw::SerializeStatus::FW_SERIALIZE_OK);
    addDirective(Fpy::DirectiveId::STACK_CMD, buf);
}
void FpySequencerTester::add_MEMCMP(Fpy::StackSizeType size) {
    add_MEMCMP(FpySequencer_MemCmpDirective(size));
}
void FpySequencerTester::add_MEMCMP(FpySequencer_MemCmpDirective dir) {
    Fw::StatementArgBuffer buf;
    FW_ASSERT(buf.serializeFrom(dir) == Fw::SerializeStatus::FW_SERIALIZE_OK);
    addDirective(Fpy::DirectiveId::MEMCMP, buf);
}
void FpySequencerTester::add_PUSH_TIME() {
    Fw::StatementArgBuffer buf;
    addDirective(Fpy::DirectiveId::PUSH_TIME, buf);
}
void FpySequencerTester::add_SET_SEED() {
    Fw::StatementArgBuffer buf;
    addDirective(Fpy::DirectiveId::SET_SEED, buf);
}
void FpySequencerTester::add_PUSH_RAND() {
    Fw::StatementArgBuffer buf;
    addDirective(Fpy::DirectiveId::PUSH_RAND, buf);
}
void FpySequencerTester::add_GET_FIELD(const Fpy::StackSizeType parentSize, const Fpy::StackSizeType memberSize) {
    add_GET_FIELD(FpySequencer_GetFieldDirective(parentSize, memberSize));
}

void FpySequencerTester::add_GET_FIELD(const FpySequencer_GetFieldDirective dir) {
    Fw::StatementArgBuffer buf;
    FW_ASSERT(buf.serializeFrom(dir) == Fw::SerializeStatus::FW_SERIALIZE_OK);
    addDirective(Fpy::DirectiveId::GET_FIELD, buf);
}

void FpySequencerTester::add_PEEK() {
    add_PEEK(FpySequencer_PeekDirective());
}

void FpySequencerTester::add_PEEK(const FpySequencer_PeekDirective dir) {
    Fw::StatementArgBuffer buf;
    addDirective(Fpy::DirectiveId::PEEK, buf);
}

void FpySequencerTester::add_STORE_REL(const Fpy::StackSizeType size) {
    add_STORE_REL(FpySequencer_StoreRelDirective(size));
}

void FpySequencerTester::add_STORE_REL(const FpySequencer_StoreRelDirective dir) {
    Fw::StatementArgBuffer buf;
    FW_ASSERT(buf.serializeFrom(dir) == Fw::SerializeStatus::FW_SERIALIZE_OK);
    addDirective(Fpy::DirectiveId::STORE_REL, buf);
}

void FpySequencerTester::add_CALL() {
    Fw::StatementArgBuffer buf;
    addDirective(Fpy::DirectiveId::CALL, buf);
}

void FpySequencerTester::add_CALL(FpySequencer_CallDirective dir) {
    Fw::StatementArgBuffer buf;
    addDirective(Fpy::DirectiveId::CALL, buf);
}

void FpySequencerTester::add_RETURN(Fpy::StackSizeType return_val_size, Fpy::StackSizeType call_args_size) {
    add_RETURN(FpySequencer_ReturnDirective(return_val_size, call_args_size));
}

void FpySequencerTester::add_RETURN(FpySequencer_ReturnDirective dir) {
    Fw::StatementArgBuffer buf;
    FW_ASSERT(buf.serializeFrom(dir) == Fw::SerializeStatus::FW_SERIALIZE_OK);
    addDirective(Fpy::DirectiveId::RETURN, buf);
}

void FpySequencerTester::add_LOAD_ABS(Fpy::StackSizeType globalOffset, Fpy::StackSizeType size) {
    add_LOAD_ABS(FpySequencer_LoadAbsDirective(globalOffset, size));
}

void FpySequencerTester::add_LOAD_ABS(FpySequencer_LoadAbsDirective dir) {
    Fw::StatementArgBuffer buf;
    FW_ASSERT(buf.serializeFrom(dir) == Fw::SerializeStatus::FW_SERIALIZE_OK);
    addDirective(Fpy::DirectiveId::LOAD_ABS, buf);
}

void FpySequencerTester::add_STORE_ABS(Fpy::StackSizeType size) {
    add_STORE_ABS(FpySequencer_StoreAbsDirective(size));
}

void FpySequencerTester::add_STORE_ABS(FpySequencer_StoreAbsDirective dir) {
    Fw::StatementArgBuffer buf;
    FW_ASSERT(buf.serializeFrom(dir) == Fw::SerializeStatus::FW_SERIALIZE_OK);
    addDirective(Fpy::DirectiveId::STORE_ABS, buf);
}

void FpySequencerTester::add_STORE_ABS_CONST_OFFSET(Fpy::StackSizeType globalOffset, Fpy::StackSizeType size) {
    add_STORE_ABS_CONST_OFFSET(FpySequencer_StoreAbsConstOffsetDirective(globalOffset, size));
}

void FpySequencerTester::add_STORE_ABS_CONST_OFFSET(FpySequencer_StoreAbsConstOffsetDirective dir) {
    Fw::StatementArgBuffer buf;
    FW_ASSERT(buf.serializeFrom(dir) == Fw::SerializeStatus::FW_SERIALIZE_OK);
    addDirective(Fpy::DirectiveId::STORE_ABS_CONST_OFFSET, buf);
}

void FpySequencerTester::add_POP_EVENT() {
    Fw::StatementArgBuffer buf;
    addDirective(Fpy::DirectiveId::POP_EVENT, buf);
}

void FpySequencerTester::add_POP_SERIALIZABLE(FwIndexType portIndex, Fpy::StackSizeType size) {
    add_POP_SERIALIZABLE(FpySequencer_PopSerializableDirective(portIndex, size));
}

void FpySequencerTester::add_POP_SERIALIZABLE(FpySequencer_PopSerializableDirective dir) {
    Fw::StatementArgBuffer buf;
    FW_ASSERT(buf.serializeFrom(dir) == Fw::SerializeStatus::FW_SERIALIZE_OK);
    addDirective(Fpy::DirectiveId::POP_SERIALIZABLE, buf);
}
//! Handle a text event
void FpySequencerTester::textLogIn(FwEventIdType id,                //!< The event ID
                                   const Fw::Time& timeTag,         //!< The time
                                   const Fw::LogSeverity severity,  //!< The severity
                                   const Fw::TextLogString& text    //!< The event string
) {
    // printf("%s\n", text.toChar());
}

void FpySequencerTester::writeAndRun() {
    removeFile("test.bin");
    writeToFile("test.bin");
    sendCmd_RUN(0, 0, Fw::String("test.bin"), BlockState::BLOCK);
    // dispatch cmd
    cmp.doDispatch();
    // dispatch sm sig
    cmp.doDispatch();
}

//! Default handler implementation for from_getTlmChan
Fw::TlmValid FpySequencerTester::from_getTlmChan_handler(
    FwIndexType portNum,  //!< The port number
    FwChanIdType id,      //!< Telemetry Channel ID
    Fw::Time& timeTag,    //!< Time Tag
    Fw::TlmBuffer& val    //!< Buffer containing serialized telemetry value.
                          //!< Size set to 0 if channel not found.
) {
    this->pushFromPortEntry_getTlmChan(id, timeTag, val);
    if (id != nextTlmId) {
        val.setBuffLen(0);
        return Fw::TlmValid::INVALID;
    }
    val = nextTlmValue;
    timeTag = nextTlmTime;
    return Fw::TlmValid::VALID;
}

//! Default handler implementation for from_getParam
Fw::ParamValid FpySequencerTester::from_getParam_handler(
    FwIndexType portNum,  //!< The port number
    FwPrmIdType id,       //!< Parameter ID
    Fw::ParamBuffer& val  //!< Buffer containing serialized parameter value.
                          //!< Unmodified if param not found.
) {
    this->pushFromPortEntry_getParam(id, val);
    if (id != nextPrmId) {
        return Fw::ParamValid::INVALID;
    }
    val = nextPrmValue;
    return Fw::ParamValid::VALID;
}

void FpySequencerTester::from_serialOut_handler(FwIndexType portNum, Fw::LinearBufferBase& buffer) {
    // Capture serialOut calls for verification
    SerialOutCall call;
    call.portNum = portNum;
    call.dataSize = buffer.getSize();
    FW_ASSERT(call.dataSize <= sizeof(call.data));
    memcpy(call.data, buffer.getBuffAddr(), call.dataSize);
    m_serialOutHistory.push_back(call);
}

// Access to private and protected FpySequencer methods and members for UTs

// Call cmp methods
Signal FpySequencerTester::tester_noOp_directiveHandler(const FpySequencer_NoOpDirective& directive,
                                                        DirectiveError& err) {
    return this->cmp.noOp_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_waitRel_directiveHandler(const FpySequencer_WaitRelDirective& directive,
                                                           DirectiveError& err) {
    return this->cmp.waitRel_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_waitAbs_directiveHandler(const FpySequencer_WaitAbsDirective& directive,
                                                           DirectiveError& err) {
    return this->cmp.waitAbs_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_goto_directiveHandler(const Svc::FpySequencer_GotoDirective& directive,
                                                        DirectiveError& err) {
    return this->cmp.goto_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_if_directiveHandler(const FpySequencer_IfDirective& directive, DirectiveError& err) {
    return this->cmp.if_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_pushPrm_directiveHandler(const FpySequencer_PushPrmDirective& directive,
                                                           DirectiveError& err) {
    return this->cmp.pushPrm_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_pushTlmVal_directiveHandler(const FpySequencer_PushTlmValDirective& directive,
                                                              DirectiveError& err) {
    return this->cmp.pushTlmVal_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_pushTlmValAndTime_directiveHandler(
    const FpySequencer_PushTlmValAndTimeDirective& directive,
    DirectiveError& err) {
    return this->cmp.pushTlmValAndTime_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_exit_directiveHandler(const FpySequencer_ExitDirective& directive,
                                                        DirectiveError& err) {
    return this->cmp.exit_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_constCmd_directiveHandler(const FpySequencer_ConstCmdDirective& directive,
                                                            DirectiveError& err) {
    return this->cmp.constCmd_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_stackOp_directiveHandler(const FpySequencer_StackOpDirective& directive,
                                                           DirectiveError& err) {
    return this->cmp.stackOp_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_discard_directiveHandler(const FpySequencer_DiscardDirective& directive,
                                                           DirectiveError& err) {
    return this->cmp.discard_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_stackCmd_directiveHandler(const FpySequencer_StackCmdDirective& directive,
                                                            DirectiveError& err) {
    return this->cmp.stackCmd_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_memCmp_directiveHandler(const FpySequencer_MemCmpDirective& directive,
                                                          DirectiveError& err) {
    return this->cmp.memCmp_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_getField_directiveHandler(const FpySequencer_GetFieldDirective& directive,
                                                            DirectiveError& err) {
    return this->cmp.getField_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_peek_directiveHandler(const FpySequencer_PeekDirective& directive,
                                                        DirectiveError& err) {
    return this->cmp.peek_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_storeRel_directiveHandler(const FpySequencer_StoreRelDirective& directive,
                                                            DirectiveError& err) {
    return this->cmp.storeRel_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_call_directiveHandler(const FpySequencer_CallDirective& directive,
                                                        DirectiveError& err) {
    return this->cmp.call_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_return_directiveHandler(const FpySequencer_ReturnDirective& directive,
                                                          DirectiveError& err) {
    return this->cmp.return_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_loadAbs_directiveHandler(const FpySequencer_LoadAbsDirective& directive,
                                                           DirectiveError& err) {
    return this->cmp.loadAbs_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_storeAbs_directiveHandler(const FpySequencer_StoreAbsDirective& directive,
                                                            DirectiveError& err) {
    return this->cmp.storeAbs_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_storeAbsConstOffset_directiveHandler(
    const FpySequencer_StoreAbsConstOffsetDirective& directive,
    DirectiveError& err) {
    return this->cmp.storeAbsConstOffset_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_popEvent_directiveHandler(const FpySequencer_PopEventDirective& directive,
                                                            DirectiveError& err) {
    return this->cmp.popEvent_directiveHandler(directive, err);
}

Fw::Success FpySequencerTester::tester_deserializeDirective(const Fpy::Statement& stmt,
                                                            Svc::FpySequencer::DirectiveUnion& deserializedDirective) {
    return this->cmp.deserializeDirective(stmt, deserializedDirective);
}

Signal FpySequencerTester::tester_pushTime_directiveHandler(const FpySequencer_PushTimeDirective& directive,
                                                            DirectiveError& err) {
    return this->cmp.pushTime_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_setSeed_directiveHandler(const FpySequencer_SetSeedDirective& directive,
                                                           DirectiveError& err) {
    return this->cmp.setSeed_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_pushRand_directiveHandler(const FpySequencer_PushRandDirective& directive,
                                                            DirectiveError& err) {
    return this->cmp.pushRand_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_allocate_directiveHandler(const FpySequencer_AllocateDirective& directive,
                                                            DirectiveError& err) {
    return this->cmp.allocate_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_loadRel_directiveHandler(const FpySequencer_LoadRelDirective& directive,
                                                           DirectiveError& err) {
    return this->cmp.loadRel_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_storeRelConstOffset_directiveHandler(
    const FpySequencer_StoreRelConstOffsetDirective& directive,
    DirectiveError& err) {
    return this->cmp.storeRelConstOffset_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_pushVal_directiveHandler(const FpySequencer_PushValDirective& directive,
                                                           DirectiveError& err) {
    return this->cmp.pushVal_directiveHandler(directive, err);
}

Signal FpySequencerTester::tester_popSerializable_directiveHandler(
    const FpySequencer_PopSerializableDirective& directive,
    DirectiveError& err) {
    return this->cmp.popSerializable_directiveHandler(directive, err);
}

void FpySequencerTester::tester_directive_waitRel_internalInterfaceHandler(
    const FpySequencer_WaitRelDirective& directive,
    U64 sequenceIndex) {
    this->cmp.directive_waitRel_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_waitAbs_internalInterfaceHandler(
    const FpySequencer_WaitAbsDirective& directive,
    U64 sequenceIndex) {
    this->cmp.directive_waitAbs_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_goto_internalInterfaceHandler(const FpySequencer_GotoDirective& directive,
                                                                        U64 sequenceIndex) {
    this->cmp.directive_goto_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_if_internalInterfaceHandler(const FpySequencer_IfDirective& directive,
                                                                      U64 sequenceIndex) {
    this->cmp.directive_if_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_noOp_internalInterfaceHandler(const FpySequencer_NoOpDirective& directive,
                                                                        U64 sequenceIndex) {
    this->cmp.directive_noOp_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_pushTlmVal_internalInterfaceHandler(
    const FpySequencer_PushTlmValDirective& directive,
    U64 sequenceIndex) {
    this->cmp.directive_pushTlmVal_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_pushTlmValAndTime_internalInterfaceHandler(
    const FpySequencer_PushTlmValAndTimeDirective& directive,
    U64 sequenceIndex) {
    this->cmp.directive_pushTlmValAndTime_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_pushPrm_internalInterfaceHandler(
    const FpySequencer_PushPrmDirective& directive,
    U64 sequenceIndex) {
    this->cmp.directive_pushPrm_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_constCmd_internalInterfaceHandler(
    const FpySequencer_ConstCmdDirective& directive,
    U64 sequenceIndex) {
    this->cmp.directive_constCmd_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_stackOp_internalInterfaceHandler(
    const FpySequencer_StackOpDirective& directive,
    U64 sequenceIndex) {
    this->cmp.directive_stackOp_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_exit_internalInterfaceHandler(const FpySequencer_ExitDirective& directive,
                                                                        U64 sequenceIndex) {
    this->cmp.directive_exit_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_allocate_internalInterfaceHandler(
    const FpySequencer_AllocateDirective& directive,
    U64 sequenceIndex) {
    this->cmp.directive_allocate_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_storeRelConstOffset_internalInterfaceHandler(
    const FpySequencer_StoreRelConstOffsetDirective& directive,
    U64 sequenceIndex) {
    this->cmp.directive_storeRelConstOffset_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_pushVal_internalInterfaceHandler(
    const FpySequencer_PushValDirective& directive,
    U64 sequenceIndex) {
    this->cmp.directive_pushVal_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_loadRel_internalInterfaceHandler(
    const FpySequencer_LoadRelDirective& directive,
    U64 sequenceIndex) {
    this->cmp.directive_loadRel_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_discard_internalInterfaceHandler(
    const FpySequencer_DiscardDirective& directive,
    U64 sequenceIndex) {
    this->cmp.directive_discard_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_memCmp_internalInterfaceHandler(const FpySequencer_MemCmpDirective& directive,
                                                                          U64 sequenceIndex) {
    this->cmp.directive_memCmp_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_stackCmd_internalInterfaceHandler(
    const FpySequencer_StackCmdDirective& directive,
    U64 sequenceIndex) {
    this->cmp.directive_stackCmd_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_pushTime_internalInterfaceHandler(
    const FpySequencer_PushTimeDirective& directive,
    U64 sequenceIndex) {
    this->cmp.directive_pushTime_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_setSeed_internalInterfaceHandler(
    const FpySequencer_SetSeedDirective& directive,
    U64 sequenceIndex) {
    this->cmp.directive_setSeed_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_pushRand_internalInterfaceHandler(
    const FpySequencer_PushRandDirective& directive,
    U64 sequenceIndex) {
    this->cmp.directive_pushRand_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_getField_internalInterfaceHandler(
    const FpySequencer_GetFieldDirective& directive,
    U64 sequenceIndex) {
    this->cmp.directive_getField_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_peek_internalInterfaceHandler(const FpySequencer_PeekDirective& directive,
                                                                        U64 sequenceIndex) {
    this->cmp.directive_peek_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_storeRel_internalInterfaceHandler(
    const FpySequencer_StoreRelDirective& directive,
    U64 sequenceIndex) {
    this->cmp.directive_storeRel_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_call_internalInterfaceHandler(const FpySequencer_CallDirective& directive,
                                                                        U64 sequenceIndex) {
    this->cmp.directive_call_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_return_internalInterfaceHandler(const FpySequencer_ReturnDirective& directive,
                                                                          U64 sequenceIndex) {
    this->cmp.directive_return_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_loadAbs_internalInterfaceHandler(
    const FpySequencer_LoadAbsDirective& directive,
    U64 sequenceIndex) {
    this->cmp.directive_loadAbs_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_storeAbs_internalInterfaceHandler(
    const FpySequencer_StoreAbsDirective& directive,
    U64 sequenceIndex) {
    this->cmp.directive_storeAbs_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_storeAbsConstOffset_internalInterfaceHandler(
    const FpySequencer_StoreAbsConstOffsetDirective& directive,
    U64 sequenceIndex) {
    this->cmp.directive_storeAbsConstOffset_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_popEvent_internalInterfaceHandler(
    const FpySequencer_PopEventDirective& directive,
    U64 sequenceIndex) {
    this->cmp.directive_popEvent_internalInterfaceHandler(directive, sequenceIndex);
}

void FpySequencerTester::tester_directive_popSerializable_internalInterfaceHandler(
    const FpySequencer_PopSerializableDirective& directive,
    U64 sequenceIndex) {
    this->cmp.directive_popSerializable_internalInterfaceHandler(directive, sequenceIndex);
}

Svc::Signal FpySequencerTester::tester_dispatchStatement() {
    return this->cmp.dispatchStatement();
}

Fw::Success FpySequencerTester::tester_validate() {
    return this->cmp.validate();
}

bool FpySequencerTester::tester_isRunningState(Svc::FpySequencer_SequencerStateMachineStateMachineBase::State state) {
    return this->cmp.isRunningState(state);
}

Svc::Signal FpySequencerTester::tester_checkStatementTimeout() {
    return this->cmp.checkStatementTimeout();
}

Svc::Signal FpySequencerTester::tester_checkShouldWake() {
    return this->cmp.checkShouldWake();
}

Svc::FpySequencer::Telemetry* FpySequencerTester::tester_get_m_tlm_ptr() {
    return &this->cmp.m_tlm;
}

Fw::Success FpySequencerTester::tester_readBytes(Os::File& file,
                                                 FwSizeType readLen,
                                                 FpySequencer_FileReadStage readStage,
                                                 bool updateCrc) {
    return this->cmp.readBytes(file, readLen, readStage, updateCrc);
}

Fw::Success FpySequencerTester::tester_readFooter() {
    return this->cmp.readFooter();
}

Fw::Success FpySequencerTester::tester_readBody() {
    return this->cmp.readBody();
}

Fw::Success FpySequencerTester::tester_readHeader() {
    return this->cmp.readHeader();
}

void FpySequencerTester::assertDirectiveDeserializeError(const Fpy::Statement& stmt,
                                                         Fw::SerializeStatus errorCode,
                                                         U64 buffLeft,
                                                         U32 stmtIdx) {
    ASSERT_EVENTS_DirectiveDeserializeError_SIZE(1);
    ASSERT_EVENTS_DirectiveDeserializeError(0, stmt.get_opCode(), stmtIdx, static_cast<I32>(errorCode), buffLeft,
                                            stmt.get_argBuf().getSize());
}

// Get & Set cmp variables
Fw::String FpySequencerTester::tester_get_m_sequenceFilePath() {
    return this->cmp.m_sequenceFilePath;
}

void FpySequencerTester::tester_set_m_sequenceFilePath(Fw::String str) {
    this->cmp.m_sequenceFilePath = str;
}

void FpySequencerTester::tester_setSequenceFilePath(const Svc::FpySequencer_SequenceExecutionArgs& args) {
    // the action ignores smId/signal; pass any valid values
    this->cmp.Svc_FpySequencer_SequencerStateMachine_action_setSequenceFilePath(
        FpySequencer::SmId::sequencer, Svc::FpySequencer_SequencerStateMachineStateMachineBase::Signal::cmd_VALIDATE,
        args);
}

U64 FpySequencerTester::tester_get_m_sequencesStarted() {
    return this->cmp.m_sequencesStarted;
}

void FpySequencerTester::tester_set_m_sequencesStarted(U64 val) {
    this->cmp.m_sequencesStarted = val;
}

U64 FpySequencerTester::tester_get_m_statementsDispatched() {
    return this->cmp.m_statementsDispatched;
}

void FpySequencerTester::tester_set_m_statementsDispatched(U64 val) {
    this->cmp.m_statementsDispatched = val;
}

void FpySequencerTester::tester_set_m_computedCRC(U32 crc) {
    this->cmp.m_computedCRC.setHashValue(U32(~crc));
}

void FpySequencerTester::tester_init_m_computedCRC() {
    this->cmp.m_computedCRC.init();
}

void FpySequencerTester::tester_update_m_computedCRC(const U8* buffer, FwSizeType bufferSize) {
    this->cmp.m_computedCRC.update(buffer, bufferSize);
}

U32 FpySequencerTester::tester_finalize_m_computedCRC() {
    U32 finalCrc = 0;
    this->cmp.m_computedCRC.finalize(finalCrc);
    return finalCrc;
}

void FpySequencerTester::tester_set_m_sequenceArgs(Svc::SeqArgs args) {
    this->cmp.m_sequenceArgs = args;
}

// Get cmp member pointers
FpySequencer::Runtime* FpySequencerTester::tester_get_m_runtime_ptr() {
    return &(this->cmp.m_runtime);
}

void FpySequencerTester::tester_disconnect_getParam() {
    Fw::OutputPrmGetPort& port = this->cmp.m_getParam_OutputPort[0];
    port.~OutputPrmGetPort();
    new (&port) Fw::OutputPrmGetPort();
    port.init();
}

Fpy::Sequence* FpySequencerTester::tester_get_m_sequenceObj_ptr() {
    return &(this->cmp.m_sequenceObj);
}

Fw::ExternalSerializeBuffer* FpySequencerTester::tester_get_m_sequenceBuffer_ptr() {
    return &(this->cmp.m_sequenceBuffer);
}

Svc::FpySequencer::BreakpointInfo* FpySequencerTester::tester_get_m_breakpoint_ptr() {
    return &(this->cmp.m_breakpoint);
}
DirectiveError FpySequencerTester::tester_op_or() {
    return this->cmp.op_or();
}
DirectiveError FpySequencerTester::tester_op_and() {
    return this->cmp.op_and();
}
DirectiveError FpySequencerTester::tester_op_ieq() {
    return this->cmp.op_ieq();
}
DirectiveError FpySequencerTester::tester_op_ine() {
    return this->cmp.op_ine();
}
DirectiveError FpySequencerTester::tester_op_ult() {
    return this->cmp.op_ult();
}
DirectiveError FpySequencerTester::tester_op_ule() {
    return this->cmp.op_ule();
}
DirectiveError FpySequencerTester::tester_op_ugt() {
    return this->cmp.op_ugt();
}
DirectiveError FpySequencerTester::tester_op_uge() {
    return this->cmp.op_uge();
}
DirectiveError FpySequencerTester::tester_op_slt() {
    return this->cmp.op_slt();
}
DirectiveError FpySequencerTester::tester_op_sle() {
    return this->cmp.op_sle();
}
DirectiveError FpySequencerTester::tester_op_sgt() {
    return this->cmp.op_sgt();
}
DirectiveError FpySequencerTester::tester_op_sge() {
    return this->cmp.op_sge();
}
DirectiveError FpySequencerTester::tester_op_feq() {
    return this->cmp.op_feq();
}
DirectiveError FpySequencerTester::tester_op_fne() {
    return this->cmp.op_fne();
}
DirectiveError FpySequencerTester::tester_op_flt() {
    return this->cmp.op_flt();
}
DirectiveError FpySequencerTester::tester_op_fle() {
    return this->cmp.op_fle();
}
DirectiveError FpySequencerTester::tester_op_fgt() {
    return this->cmp.op_fgt();
}
DirectiveError FpySequencerTester::tester_op_fge() {
    return this->cmp.op_fge();
}
DirectiveError FpySequencerTester::tester_op_not() {
    return this->cmp.op_not();
}
DirectiveError FpySequencerTester::tester_op_fpext() {
    return this->cmp.op_fpext();
}
DirectiveError FpySequencerTester::tester_op_fptrunc() {
    return this->cmp.op_fptrunc();
}
DirectiveError FpySequencerTester::tester_op_fptoui() {
    return this->cmp.op_fptoui();
}
DirectiveError FpySequencerTester::tester_op_fptosi() {
    return this->cmp.op_fptosi();
}
DirectiveError FpySequencerTester::tester_op_sitofp() {
    return this->cmp.op_sitofp();
}
DirectiveError FpySequencerTester::tester_op_uitofp() {
    return this->cmp.op_uitofp();
}
DirectiveError FpySequencerTester::tester_op_add() {
    return this->cmp.op_add();
}
DirectiveError FpySequencerTester::tester_op_sub() {
    return this->cmp.op_sub();
}
DirectiveError FpySequencerTester::tester_op_mul() {
    return this->cmp.op_mul();
}
DirectiveError FpySequencerTester::tester_op_udiv() {
    return this->cmp.op_udiv();
}
DirectiveError FpySequencerTester::tester_op_sdiv() {
    return this->cmp.op_sdiv();
}
DirectiveError FpySequencerTester::tester_op_umod() {
    return this->cmp.op_umod();
}
DirectiveError FpySequencerTester::tester_op_smod() {
    return this->cmp.op_smod();
}
DirectiveError FpySequencerTester::tester_op_fadd() {
    return this->cmp.op_fadd();
}
DirectiveError FpySequencerTester::tester_op_fsub() {
    return this->cmp.op_fsub();
}
DirectiveError FpySequencerTester::tester_op_fmul() {
    return this->cmp.op_fmul();
}
DirectiveError FpySequencerTester::tester_op_fdiv() {
    return this->cmp.op_fdiv();
}
DirectiveError FpySequencerTester::tester_op_fpow() {
    return this->cmp.op_fpow();
}
DirectiveError FpySequencerTester::tester_op_flog() {
    return this->cmp.op_flog();
}
DirectiveError FpySequencerTester::tester_op_fmod() {
    return this->cmp.op_fmod();
}
DirectiveError FpySequencerTester::tester_op_siext_8_64() {
    return this->cmp.op_siext_8_64();
}
DirectiveError FpySequencerTester::tester_op_siext_16_64() {
    return this->cmp.op_siext_16_64();
}
DirectiveError FpySequencerTester::tester_op_siext_32_64() {
    return this->cmp.op_siext_32_64();
}
DirectiveError FpySequencerTester::tester_op_ziext_8_64() {
    return this->cmp.op_ziext_8_64();
}
DirectiveError FpySequencerTester::tester_op_ziext_16_64() {
    return this->cmp.op_ziext_16_64();
}
DirectiveError FpySequencerTester::tester_op_ziext_32_64() {
    return this->cmp.op_ziext_32_64();
}
DirectiveError FpySequencerTester::tester_op_itrunc_64_8() {
    return this->cmp.op_itrunc_64_8();
}
DirectiveError FpySequencerTester::tester_op_itrunc_64_16() {
    return this->cmp.op_itrunc_64_16();
}
DirectiveError FpySequencerTester::tester_op_itrunc_64_32() {
    return this->cmp.op_itrunc_64_32();
}
DirectiveError FpySequencerTester::tester_op_ffloor() {
    return this->cmp.op_ffloor();
}
DirectiveError FpySequencerTester::tester_op_iabs() {
    return this->cmp.op_iabs();
}
DirectiveError FpySequencerTester::tester_op_fabs() {
    return this->cmp.op_fabs();
}
void FpySequencerTester::tester_doDispatch() {
    this->cmp.doDispatch();
}

FwSizeType FpySequencerTester::tester_getMessagesAvailable() {
    return this->cmp.m_queue.getMessagesAvailable();
}

void FpySequencerTester::tester_dispatchAllMessages(U32 bound) {
    U32 iters = 0;
    while (this->cmp.m_queue.getMessagesAvailable() > 0 && iters < bound) {
        this->cmp.doDispatch();
        iters++;
    }
    ASSERT_EQ(this->cmp.m_queue.getMessagesAvailable(), 0);
}

Svc::FpySequencer_SequencerStateMachineStateMachineBase::State FpySequencerTester::tester_getState() {
    return this->cmp.m_stateMachine_sequencer.getState();
}

void FpySequencerTester::tester_setState(Svc::FpySequencer_SequencerStateMachineStateMachineBase::State state) {
    FpySequencer_SequencerStateMachineTester::setState(this->cmp.m_stateMachine_sequencer, state);
}

void FpySequencerTester::tester_dispatchDirective(const FpySequencer::DirectiveUnion& directive,
                                                  const Fpy::DirectiveId& id) {
    this->cmp.dispatchDirective(directive, id);
}

template <typename T>
void FpySequencerTester::tester_push(T val) {
    cmp.m_runtime.stack.push<T>(val);
}
template void FpySequencerTester::tester_push(U8);
template void FpySequencerTester::tester_push(U16);
template void FpySequencerTester::tester_push(U32);
template void FpySequencerTester::tester_push(U64);
template void FpySequencerTester::tester_push(I8);
template void FpySequencerTester::tester_push(I16);
template void FpySequencerTester::tester_push(I32);
template void FpySequencerTester::tester_push(I64);
template void FpySequencerTester::tester_push(F32);
template void FpySequencerTester::tester_push(F64);
template <typename T>
T FpySequencerTester::tester_pop() {
    return cmp.m_runtime.stack.pop<T>();
}
template U8 FpySequencerTester::tester_pop();
template U16 FpySequencerTester::tester_pop();
template U32 FpySequencerTester::tester_pop();
template U64 FpySequencerTester::tester_pop();
template I8 FpySequencerTester::tester_pop();
template I16 FpySequencerTester::tester_pop();
template I32 FpySequencerTester::tester_pop();
template I64 FpySequencerTester::tester_pop();
template F32 FpySequencerTester::tester_pop();
template F64 FpySequencerTester::tester_pop();
// End UT private/protected access

}  // namespace Svc
