// ======================================================================
// \title  WasmSequencer.cpp
// \author tumbar
// \brief  cpp file for WasmSequencer component implementation class
// ======================================================================

#include "Svc/WasmSequencer/WasmSequencer.hpp"

#include "Fw/Cmd/CmdResponseEnumAc.hpp"
#include "Fw/Types/Assert.hpp"
#include "Fw/Types/LinearBufferTemplate.hpp"
#include "Fw/Types/Serializable.hpp"
#include "Fw/Types/SuccessEnumAc.hpp"
#include "Svc/Seq/BlockStateEnumAc.hpp"
#include "Svc/Seq/SeqArgsSerializableAc.hpp"
#include "Svc/WasmSequencer/WasmSequencer_CommandRequestSerializableAc.hpp"
#include "Svc/WasmSequencer/WasmSequencer_ControllerStateMachine_StateEnumAc.hpp"
#include "Svc/WasmSequencer/WasmSequencer_HostFunctionEnumAc.hpp"
#include "Svc/WasmSequencer/WasmSequencer_InvokeRequestSerializableAc.hpp"
#include "Svc/WasmSequencer/WasmSequencer_LoadRequestSerializableAc.hpp"
#include "Svc/WasmSequencer/WasmSequencer_SignalSourceEnumAc.hpp"
#include "Svc/WasmSequencer/fprime_spacewasm/include/fprime_spacewasm.h"
#include "Svc/WasmSequencer/spacewasm_include/spacewasm.h"
#include "config/CommandDispatcherImplCfg.hpp"
#include "config/FwAssertArgTypeAliasAc.h"
#include "config/FwIndexTypeAliasAc.h"
#include "config/FwSizeTypeAliasAc.h"

namespace Svc {

U8* WasmSequencer ::globalAllocCallback(void* userdata, size_t size, size_t align) {
    if (userdata == nullptr) {
        return nullptr;
    }
    return static_cast<WasmSequencer*>(userdata)->globalAlloc(static_cast<U32>(size), static_cast<U32>(align));
}

void WasmSequencer ::globalDeallocCallback(void* userdata, U8* ptr, size_t size, size_t align) {
    (void)size;
    (void)align;
    if (userdata != nullptr) {
        static_cast<WasmSequencer*>(userdata)->globalDealloc(ptr);
    }
}

// ----------------------------------------------------------------------
// Component construction and destruction
// ----------------------------------------------------------------------

WasmSequencer ::WasmSequencer(const char* const compName)
    : WasmSequencerComponentBase(compName),
      m_heapPages(nullptr),
      m_heapPagesUsed(0),
      m_heapPoisoned(false),
      m_guestPool(nullptr),
      m_guestPoolOffset(0),
      m_decoderControlFrames(nullptr),
      m_decoderOperands(nullptr),
      m_wasm(nullptr),
      m_guest_allocator(nullptr),
      m_hasExecutingContext(false),
      m_pendingTimer(),
      m_hasPendingTimer(false),
      m_hostFunctionStart(),
      m_hasHostFunctionStart(false),
      m_dequeueSucceeded(false),
      m_invokeStatus(SPACEWASM_OK),
      m_pendingPause(false),
      m_cancelRequested(false),
      m_writeTelemetryQueued(false),
      m_sequencesStarted(0) {}

void WasmSequencer ::configure(const Config& cfg, Fw::MemAllocator& mallocator) {
    FW_ASSERT(this->m_wasm == nullptr);
    FW_ASSERT(this->m_allocator == nullptr);

    getGlobalAllocatorLock()->lock();
    const auto status = spacewasm_fprime_register_global_allocator(&globalAllocCallback, &globalDeallocCallback, this);
    getGlobalAllocatorLock()->unlock();

    FW_ASSERT(status == SPACEWASM_OK, status);

    this->m_config = cfg;

    // Allocate the heap memory pool
    {
        FW_ASSERT(
            this->m_config.heapPages > 0 && this->m_config.heapPages <= Svc::WasmSequencerConfig::SPACEWASM_MAX_PAGES,
            static_cast<FwAssertArgType>(this->m_config.heapPages), Svc::WasmSequencerConfig::SPACEWASM_MAX_PAGES);

        // Allocate the heap page list
        {
            FwSizeType actualSize = sizeof(U8*) * this->m_config.heapPages;
            auto ptr = mallocator.checkedAllocate(MEM_ID_HEAP_PAGE_LIST, actualSize);
            this->m_heapPages = reinterpret_cast<U8**>(ptr);
        }

        // Allocate each heap page
        for (FwSizeType i = 0; i < this->m_config.heapPages; i++) {
            auto actualSize = Svc::WasmSequencerConfig::SPACEWASM_PAGE_SIZE;
            auto ptr = mallocator.checkedAllocate(heapPageMemId(i), actualSize, SPACEWASM_MEMORY_ALIGNMENT);
            this->m_heapPages[i] = reinterpret_cast<U8*>(ptr);
        }
        this->m_heapPagesUsed = 0;
    }

    // Allocate the guest memory pool
    {
        auto actualSize = this->m_config.guestMemorySize;
        auto ptr = mallocator.checkedAllocate(MEM_ID_GUEST_POOL, actualSize, SPACEWASM_MEMORY_ALIGNMENT);
        this->m_guestPoolOffset = 0;
        this->m_guestPool = reinterpret_cast<U8*>(ptr);
    }

    // Allocate the serialOut buffer
    if (this->m_config.serialOutMax > 0) {
        auto actualSize = this->m_config.serialOutMax;
        auto ptr = mallocator.checkedAllocate(MEM_ID_SERIAL_OUT, actualSize);
        this->m_serialOutBuffer.setExtBuffer(reinterpret_cast<U8*>(ptr), actualSize);
    }

    // Allocate the serialIn queues
    {
        Os::ScopeLock scopeLock(this->m_serialInMutex);
        for (FwIndexType i = 0; i < NUM_SERIALIN_INPUT_PORTS; i++) {
            if (this->m_config.serialIn[i].size > 0) {
                auto actualSize = this->m_config.serialIn[i].size;
                auto ptr = mallocator.checkedAllocate(serialInMemId(i), actualSize);
                this->m_serialInQueue[i].setup(reinterpret_cast<U8*>(ptr), actualSize);
            }
        }
    }

    // Allocate the module-load validator scratch storage
    {
        // Every function body needs one control frame, so zero frames could never load a module
        FW_ASSERT(this->m_config.maxDecoderControlFrames > 0);
        FwSizeType controlFramesSize = sizeof(spacewasm_control_frame_t) * this->m_config.maxDecoderControlFrames;
        auto controlFramesPtr = mallocator.checkedAllocate(MEM_ID_DECODER_CONTROL_FRAMES, controlFramesSize,
                                                           alignof(spacewasm_control_frame_t));
        this->m_decoderControlFrames = static_cast<spacewasm_control_frame_t*>(controlFramesPtr);

        FW_ASSERT(this->m_config.maxDecoderOperands > 0);
        FwSizeType actualSize = sizeof(spacewasm_operand_t) * this->m_config.maxDecoderOperands;
        auto ptr = mallocator.checkedAllocate(MEM_ID_DECODER_OPERANDS, actualSize, alignof(spacewasm_operand_t));
        this->m_decoderOperands = static_cast<spacewasm_operand_t*>(ptr);
    }

    // Allocate the initial store
    this->m_allocator = &mallocator;
    this->createStore();
}

FwEnumStoreType WasmSequencer ::serialInMemId(FwIndexType portNum) {
    FW_ASSERT(portNum >= 0 && portNum < NUM_SERIALIN_INPUT_PORTS, static_cast<FwAssertArgType>(portNum));
    return static_cast<FwEnumStoreType>(MEM_ID_SERIAL_IN_BASE + portNum);
}

FwEnumStoreType WasmSequencer ::heapPageMemId(FwSizeType page) {
    FW_ASSERT(page < Svc::WasmSequencerConfig::SPACEWASM_MAX_PAGES, static_cast<FwAssertArgType>(page));
    return static_cast<FwEnumStoreType>(MEM_ID_HEAP_PAGE_BASE + page);
}

void WasmSequencer ::deinit() {
    if (this->m_wasm != nullptr) {
        this->destroyStore();
    }

    if (this->m_allocator != nullptr) {
        // configure() allocated the page list before setting m_allocator
        FW_ASSERT(this->m_heapPages != nullptr);
        // Deallocate each heap page
        for (FwSizeType i = 0; i < this->m_config.heapPages; i++) {
            this->m_allocator->deallocate(heapPageMemId(i), this->m_heapPages[i]);
            this->m_heapPages[i] = nullptr;
        }

        // Deallocate the heap page pool
        this->m_allocator->deallocate(MEM_ID_HEAP_PAGE_LIST, this->m_heapPages);

        // Deallocate the guest memory pool
        if (this->m_guestPool != nullptr) {
            this->m_allocator->deallocate(MEM_ID_GUEST_POOL, this->m_guestPool);
        }

        // Deallocate the serialOut buffer
        if (this->m_serialOutBuffer.getBuffAddr() != nullptr) {
            this->m_allocator->deallocate(MEM_ID_SERIAL_OUT, this->m_serialOutBuffer.getBuffAddr());
        }

        // Deallocate the serialIn queues
        for (FwIndexType i = 0; i < NUM_SERIALIN_INPUT_PORTS; i++) {
            if (this->m_serialInQueue[i].get_capacity() > 0) {
                this->m_allocator->deallocate(serialInMemId(i), this->m_serialInQueue[i].get_buffer());
            }
        }

        // Deallocate the module-load validator scratch storage
        if (this->m_decoderControlFrames != nullptr) {
            this->m_allocator->deallocate(MEM_ID_DECODER_CONTROL_FRAMES, this->m_decoderControlFrames);
            this->m_decoderControlFrames = nullptr;
        }
        if (this->m_decoderOperands != nullptr) {
            this->m_allocator->deallocate(MEM_ID_DECODER_OPERANDS, this->m_decoderOperands);
            this->m_decoderOperands = nullptr;
        }
    }

    // Release our slot in the process-wide global-allocator registry so it can
    // be reused by a later sequencer instance.
    getGlobalAllocatorLock()->lock();
    (void)spacewasm_fprime_deregister_global_allocator(this);
    getGlobalAllocatorLock()->unlock();

    // Clean up dangling pointers
    this->m_allocator = nullptr;
    this->m_wasm = nullptr;

    WasmSequencerComponentBase::deinit();
}

// ----------------------------------------------------------------------
// Handler implementations for typed input ports
// ----------------------------------------------------------------------

void WasmSequencer ::checkTimers_handler(FwIndexType portNum, U32 context) {
    // Drive the sleep-wake / host-function-timeout checks in the state machine.
    this->interpreter_sendSignal_checkTimers();
}

void WasmSequencer ::cmdResponseIn_handler(FwIndexType portNum,
                                           FwOpcodeType opCode,
                                           U32 cmdSeq,
                                           const Fw::CmdResponse& response) {
    FW_ASSERT(this->m_wasm != nullptr);

    // The CmdDisp echoes back the context we sent, not a real cmdSeq. We packed
    // our cmdUid into that context (see makeCmdUid); rename for clarity.
    const U32 cmdUid = cmdSeq;
    const U16 sequenceIndex =
        static_cast<U16>((cmdUid & SeqCmdUid::SEQUENCE_INDEX_MASK) >> SeqCmdUid::SEQUENCE_INDEX_SHIFT);
    const U16 cmdIndex = static_cast<U16>(cmdUid & SeqCmdUid::INDEX_MASK);
    const U16 currentSequenceIndex = static_cast<U16>(this->m_sequencesStarted & SeqCmdUid::INDEX_MASK);
    const U16 currentCmdIndex = static_cast<U16>(this->m_tlm.commandsDispatched & SeqCmdUid::INDEX_MASK);

    // If the response is from a previous execution window, treat it as a nominal
    // late reply (e.g. a command that returned after a CANCEL) and just report it
    // without failing the current sequence.
    if (sequenceIndex != currentSequenceIndex) {
        this->log_WARNING_LO_CmdResponseFromOldSequence(CmdDispatcherCfg::getEventOpcode(opCode), response,
                                                        sequenceIndex, currentSequenceIndex);
        return;
    }

    // From here on the response claims to be from the current sequence, so any
    // inconsistency is a genuine error that should fail the sequence.
    if (this->interpreter_getState() !=
            WasmSequencer_InterpreterStateMachine_State::RUNNING_AWAITING_RESPONSE_WAITING ||
        this->m_pendingHostFunction.kind != WasmSequencer_HostFunction::COMMAND) {
        this->interpreter_sendSignal_hostResponseUnexpected(WasmSequencer_HostFunction::COMMAND);
        return;
    }

    // Awaiting a command response, but was it for this exact dispatch instance, or
    // an earlier one in this sequence with the same opcode?
    if (cmdIndex != currentCmdIndex) {
        this->log_WARNING_HI_WrongCmdResponseIndex(CmdDispatcherCfg::getEventOpcode(opCode), response, cmdIndex,
                                                   currentCmdIndex);
        this->interpreter_sendSignal_hostResponseUnexpected(WasmSequencer_HostFunction::COMMAND);
        return;
    }

    // The engine is still paused on the guest's `cmd` call, so its call stack names
    // the source line that sent this command. The command events carry only the PCs:
    // `depth` is deliberately dropped, and a stack deeper than BACKTRACE_DEPTH keeps
    // its innermost frames
    WasmSequencer_PcBacktrace pcs;
    U32 depth = 0;
    const bool haveBacktrace = this->readBacktrace(pcs, depth);
    FW_ASSERT(haveBacktrace);

    this->m_pendingHostFunction.clear();

    if (response == Fw::CmdResponse::OK) {
        this->log_ACTIVITY_LO_CommandComplete(CmdDispatcherCfg::getEventOpcode(opCode), pcs);
    } else {
        // Track commands that came back with a non-OK response.
        this->m_tlm.commandsFailed++;
        this->log_WARNING_HI_CommandError(CmdDispatcherCfg::getEventOpcode(opCode), response, pcs);
    }

    this->interpreter_sendSignal_hostResumeI32(static_cast<I32>(response.e));
}

void WasmSequencer ::writeTelemetry_handler(FwIndexType portNum, U32 context) {
    bool expected = false;
    if (this->m_writeTelemetryQueued.compare_exchange_strong(expected, true)) {
        this->writeTelemetryInternal_internalInterfaceInvoke();
    }
}

void WasmSequencer ::writeTelemetryInternal_overflowHook() {
    this->m_writeTelemetryQueued = false;
}

void WasmSequencer ::writeTelemetryInternal_internalInterfaceHandler() {
    this->m_writeTelemetryQueued = false;
    FW_ASSERT(this->m_wasm != nullptr);

    auto now = this->getTime();

    this->tlmWrite_ControllerState(this->controller_getState(), now);
    this->tlmWrite_InterpreterState(this->interpreter_getState(), now);
    this->tlmWrite_SequencesSucceeded(this->m_tlm.sequencesSucceeded, now);
    this->tlmWrite_SequencesFailed(this->m_tlm.sequencesFailed, now);
    this->tlmWrite_SequencesCancelled(this->m_tlm.sequencesCancelled, now);
    this->tlmWrite_CommandsDispatched(this->m_tlm.commandsDispatched, now);
    this->tlmWrite_CommandsFailed(this->m_tlm.commandsFailed, now);
    this->tlmWrite_LastTrapReason(this->m_exit.lastTrapReason, now);
    this->tlmWrite_SeqName(this->m_tlm.sequenceName, now);
}

void WasmSequencer ::seqRunIn_handler(FwIndexType portNum, const Fw::StringBase& filename, const Svc::SeqArgs& args) {
    FW_ASSERT(this->m_wasm != nullptr);

    Fw::String runModuleName = "";

    this->controller_sendSignal_run(Svc::WasmSequencer_LoadRequest(
        filename, runModuleName,
        Svc::WasmSequencer_RequestContext(WasmSequencer_SignalSource::PORT_RUN, WasmSequencer_CommandRequest(0, 0),
                                          BlockState::NO_BLOCK,
                                          /* moduleIdx */ 0  // placeholder, gets filled in after load
                                          )));
}

void WasmSequencer ::seqCancelIn_handler(FwIndexType portNum) {
    this->controller_sendSignal_cancel();
    this->interpreter_sendSignal_cancel();
}

// ----------------------------------------------------------------------
// Handler implementations for serial input ports
// ----------------------------------------------------------------------

void WasmSequencer ::serialIn_handler(FwIndexType portNum, Fw::LinearBufferBase& buffer) {
    FW_ASSERT(portNum < NUM_SERIALIN_INPUT_PORTS, portNum, NUM_SERIALIN_INPUT_PORTS);
    Os::ScopeLock scopeLock(this->m_serialInMutex);
    auto& queue = this->m_serialInQueue[portNum];
    auto fullFullBehavior = this->m_config.serialIn[portNum].fullBehavior;

    // Each message is framed on the queue as [U32 length][payload]
    const FwSizeType headerSize = sizeof(U32);
    const FwSizeType payloadSize = buffer.getSize();
    const FwSizeType capacity = queue.get_capacity();

    // Make sure the queue is sized to hold this framed message at all. This does
    // not check free space, only that the queue's capacity is large enough.
    if (headerSize + payloadSize > capacity) {
        // The largest payload this queue could ever hold is capacity - headerSize. A queue smaller
        // than the header (including a port left un-configured with capacity 0) can hold nothing.
        const FwSizeType maxPayload = (capacity > headerSize) ? (capacity - headerSize) : 0;
        this->log_WARNING_HI_SerialInFrameTooLarge(static_cast<U32>(portNum), static_cast<U32>(payloadSize),
                                                   static_cast<U32>(maxPayload));
        return;
    }

    // Total framed size; <= capacity by the assertions above, so it cannot overflow.
    const FwSizeType frameSize = headerSize + payloadSize;
    const FwSizeType maxDrops = capacity / headerSize;

    // Check if we _can_ push the data to the queue
    if (frameSize > queue.get_free_size()) {
        // The queue is full and cannot push this data
        switch (fullFullBehavior) {
            case SerialInQueueFullBehavior::DROP_OLDEST:
                // Drop oldest messages until this one fits. Each drop frees at least a header,
                // so the queue is empty after at most capacity / headerSize drops.
                for (FwSizeType drops = 0; (drops < maxDrops) && (frameSize > queue.get_free_size()); drops++) {
                    U32 nextMsgSize;
                    auto status = queue.peek(nextMsgSize);
                    FW_ASSERT(status == Fw::FW_SERIALIZE_OK, portNum, status);

                    const FwSizeType allocated = queue.get_allocated_size();
                    FW_ASSERT(allocated >= headerSize, portNum, static_cast<FwAssertArgType>(allocated));
                    FW_ASSERT(static_cast<FwSizeType>(nextMsgSize) <= allocated - headerSize, portNum,
                              static_cast<FwAssertArgType>(nextMsgSize), static_cast<FwAssertArgType>(allocated));

                    status = queue.rotate(headerSize + nextMsgSize);

                    FW_ASSERT(status == Fw::FW_SERIALIZE_OK, portNum, status);
                }
                FW_ASSERT(frameSize <= queue.get_free_size(), portNum, static_cast<FwAssertArgType>(frameSize),
                          static_cast<FwAssertArgType>(queue.get_free_size()));

                // Now it fits, fall through to push the data to the queue
                break;
            case SerialInQueueFullBehavior::DROP_NEWEST:
                // Drop this message
                return;

            case SerialInQueueFullBehavior::ASSERT:
                FW_ASSERT(false, portNum, static_cast<FwAssertArgType>(frameSize),
                          static_cast<FwAssertArgType>(queue.get_free_size()), static_cast<FwAssertArgType>(capacity));
                break;
            default:
                FW_ASSERT(false, static_cast<FwAssertArgType>(fullFullBehavior));
        }
    }

    // The message should be able to be put into the queue.
    // Enqueue it as a raw [U32 size][payload] frame. We use the raw (const U8*, size)
    Fw::LinearBufferTemplate<sizeof(U32)> sizeSer;
    auto status = sizeSer.serializeFrom(static_cast<U32>(payloadSize));
    FW_ASSERT(status == Fw::FW_SERIALIZE_OK, status);

    status = queue.serialize(sizeSer.getBuffAddr(), headerSize);
    FW_ASSERT(status == Fw::FW_SERIALIZE_OK, status);

    status = queue.serialize(buffer.getBuffAddr(), payloadSize);
    FW_ASSERT(status == Fw::FW_SERIALIZE_OK, status);

    // Wake up any blocking recv calls
    this->interpreter_sendSignal_serialInMessage(portNum);
}

// ----------------------------------------------------------------------
// Handler implementations for commands
// ----------------------------------------------------------------------

void WasmSequencer ::RUN_cmdHandler(FwOpcodeType opCode,
                                    U32 cmdSeq,
                                    const Fw::CmdStringArg& fileName,
                                    const Svc::BlockState& block) {
    FW_ASSERT(this->m_wasm != nullptr);

    Fw::String runModuleName = "";
    this->controller_sendSignal_run(Svc::WasmSequencer_LoadRequest(
        fileName, runModuleName,
        Svc::WasmSequencer_RequestContext(WasmSequencer_SignalSource::COMMAND_RUN,
                                          WasmSequencer_CommandRequest(opCode, cmdSeq), block,
                                          /* moduleIdx */ 0  // placeholder, gets filled in after load
                                          )));
}

void WasmSequencer ::WAIT_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) {
    FW_ASSERT(this->m_wasm != nullptr);

    switch (this->controller_getState()) {
        case WasmSequencer_ControllerStateMachine_State::IDLE:
        case WasmSequencer_ControllerStateMachine_State::READY:
            // Nothing is executing, respond immediately
            this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
            break;
        default: {
            const auto status = this->m_waiting.enqueue(WaitingCmd(opCode, cmdSeq));
            if (status != Fw::Success::SUCCESS) {
                this->log_WARNING_HI_TooManyBlockingCommands();
                this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
            }
        }
    }
}

void WasmSequencer ::LOAD_cmdHandler(FwOpcodeType opCode,
                                     U32 cmdSeq,
                                     const Fw::CmdStringArg& fileName,
                                     const Fw::CmdStringArg& name) {
    FW_ASSERT(this->m_wasm != nullptr);

    this->controller_sendSignal_load(Svc::WasmSequencer_LoadRequest(
        fileName, name,
        Svc::WasmSequencer_RequestContext(WasmSequencer_SignalSource::COMMAND_LOAD,
                                          WasmSequencer_CommandRequest(opCode, cmdSeq), Svc::BlockState::BLOCK,
                                          /* moduleIdx */ 0  // placeholder, gets filled in after load
                                          )));
}

void WasmSequencer ::INVOKE_cmdHandler(FwOpcodeType opCode,
                                       U32 cmdSeq,
                                       const Fw::CmdStringArg& module,
                                       const Svc::BlockState& block) {
    FW_ASSERT(this->m_wasm != nullptr);

    this->controller_sendSignal_invoke(Svc::WasmSequencer_InvokeRequest(
        module, Svc::WasmSequencer_RequestContext(WasmSequencer_SignalSource::COMMAND_INVOKE,
                                                  WasmSequencer_CommandRequest(opCode, cmdSeq), block,
                                                  /* moduleIdx */ 0  // placeholder, gets filled in after invoke
                                                  )));
}

void WasmSequencer ::CANCEL_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) {
    this->controller_sendSignal_cancel();
    this->interpreter_sendSignal_cmdCancel(WasmSequencer_CommandRequest(opCode, cmdSeq));
}

void WasmSequencer ::PAUSE_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) {
    if (this->interpreter_getState() == WasmSequencer_InterpreterStateMachine_State::IDLE) {
        this->log_WARNING_LO_SequenceNotRunning();
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
        return;
    }

    this->m_pendingPause = true;
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

void WasmSequencer ::CONTINUE_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) {
    FW_ASSERT(this->m_wasm != nullptr);

    switch (this->interpreter_getState()) {
        case WasmSequencer_InterpreterStateMachine_State::RUNNING_AWAITING_RESPONSE_SLEEPING:
        case WasmSequencer_InterpreterStateMachine_State::RUNNING_AWAITING_RESPONSE_WAITING:
        case WasmSequencer_InterpreterStateMachine_State::RUNNING_SPINNING:
            // Already running
            this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
            break;
        case WasmSequencer_InterpreterStateMachine_State::RUNNING_PAUSED:
            this->interpreter_sendSignal_cmd_CONTINUE();
            this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
            break;
        case WasmSequencer_InterpreterStateMachine_State::IDLE:
            this->log_WARNING_LO_SequenceNotRunning();
            this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
            break;
        default:
            FW_ASSERT(false, this->interpreter_getState());
    }
}

void WasmSequencer ::GLOBAL_SET_I32_cmdHandler(FwOpcodeType opCode,
                                               U32 cmdSeq,
                                               const Fw::CmdStringArg& moduleName,
                                               const Fw::CmdStringArg& name,
                                               I32 value) {
    FW_ASSERT(this->m_wasm != nullptr);

    spacewasm_value_t s_value;
    s_value.tag = SPACEWASM_I32;
    s_value.u.i32_ = value;

    auto status = this->setGlobal(moduleName, name, s_value);
    if (status == SPACEWASM_OK) {
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
    } else {
        this->log_WARNING_LO_GlobalSetFailed(moduleName, name, status);
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
    }
}

void WasmSequencer ::GLOBAL_SET_I64_cmdHandler(FwOpcodeType opCode,
                                               U32 cmdSeq,
                                               const Fw::CmdStringArg& moduleName,
                                               const Fw::CmdStringArg& name,
                                               I64 value) {
    FW_ASSERT(this->m_wasm != nullptr);

    spacewasm_value_t s_value;
    s_value.tag = SPACEWASM_I64;
    s_value.u.i64_ = value;

    auto status = this->setGlobal(moduleName, name, s_value);
    if (status == SPACEWASM_OK) {
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
    } else {
        this->log_WARNING_LO_GlobalSetFailed(moduleName, name, status);
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
    }
}

void WasmSequencer ::GLOBAL_SET_F32_cmdHandler(FwOpcodeType opCode,
                                               U32 cmdSeq,
                                               const Fw::CmdStringArg& moduleName,
                                               const Fw::CmdStringArg& name,
                                               F32 value) {
    FW_ASSERT(this->m_wasm != nullptr);

    spacewasm_value_t s_value;
    s_value.tag = SPACEWASM_F32;
    s_value.u.f32_ = value;

    auto status = this->setGlobal(moduleName, name, s_value);
    if (status == SPACEWASM_OK) {
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
    } else {
        this->log_WARNING_LO_GlobalSetFailed(moduleName, name, status);
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
    }
}

void WasmSequencer ::GLOBAL_SET_F64_cmdHandler(FwOpcodeType opCode,
                                               U32 cmdSeq,
                                               const Fw::CmdStringArg& moduleName,
                                               const Fw::CmdStringArg& name,
                                               F64 value) {
    FW_ASSERT(this->m_wasm != nullptr);

    spacewasm_value_t g_value;
    g_value.tag = SPACEWASM_F64;
    g_value.u.f64_ = value;

    auto status = this->setGlobal(moduleName, name, g_value);
    if (status == SPACEWASM_OK) {
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
    } else {
        this->log_WARNING_LO_GlobalSetFailed(moduleName, name, status);
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
    }
}

void WasmSequencer ::GLOBAL_GET_cmdHandler(FwOpcodeType opCode,
                                           U32 cmdSeq,
                                           const Fw::CmdStringArg& moduleName,
                                           const Fw::CmdStringArg& name) {
    FW_ASSERT(this->m_wasm != nullptr);

    spacewasm_value_t g_value;
    auto status = this->getGlobal(moduleName, name, g_value);
    if (status == SPACEWASM_OK) {
        switch (g_value.tag) {
            case SPACEWASM_I32:
                this->log_ACTIVITY_LO_GlobalValueI32(moduleName, name, g_value.u.i32_);
                break;
            case SPACEWASM_I64:
                this->log_ACTIVITY_LO_GlobalValueI64(moduleName, name, g_value.u.i64_);
                break;
            case SPACEWASM_F32:
                this->log_ACTIVITY_LO_GlobalValueF32(moduleName, name, g_value.u.f32_);
                break;
            case SPACEWASM_F64:
                this->log_ACTIVITY_LO_GlobalValueF64(moduleName, name, g_value.u.f64_);
                break;
            default:
                FW_ASSERT(false, g_value.tag);
        }

        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
    } else {
        this->log_WARNING_LO_GlobalGetFailed(moduleName, name, status);
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
    }
}

}  // namespace Svc
