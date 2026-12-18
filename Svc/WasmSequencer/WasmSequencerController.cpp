// ======================================================================
// \title  WasmSequencerController.cpp
// \author tumbar
// \brief  cpp file for WasmSequencer controller state machine
// ======================================================================

#include <cstring>

#include "Fw/Cmd/CmdResponseEnumAc.hpp"
#include "Fw/Prm/ParamValid.hpp"
#include "Fw/Prm/ParamValidEnumAc.hpp"
#include "Fw/Types/Assert.hpp"
#include "Fw/Types/Serializable.hpp"
#include "Os/File.hpp"
#include "Svc/Seq/BlockStateEnumAc.hpp"
#include "Svc/WasmSequencer/WasmSequencer.hpp"
#include "Svc/WasmSequencer/WasmSequencer_ChecksumStatusEnumAc.hpp"
#include "Svc/WasmSequencer/WasmSequencer_LoadRequestSerializableAc.hpp"
#include "Svc/WasmSequencer/WasmSequencer_ModuleIdxAliasAc.hpp"
#include "Svc/WasmSequencer/WasmSequencer_SignalSourceEnumAc.hpp"
#include "config/FwAssertArgTypeAliasAc.h"
#include "config/FwSizeTypeAliasAc.h"
#include "config/WasmSequencerConfig.hpp"
#include "spacewasm.h"

namespace Svc {

// ----------------------------------------------------------------------
// Implementations for internal state machine actions
// ----------------------------------------------------------------------

void WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_action_processInvoke(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal,
    const Svc::WasmSequencer_InvokeRequest& value) {
    // Resolve the module name to its index within the engine.
    FW_ASSERT(this->m_wasm != nullptr);
    U32 moduleIdx = 0;
    const spacewasm_status_t findStatus =
        spacewasm_find_module(this->m_wasm, value.get_moduleName().toChar(), &moduleIdx);

    if (findStatus != SPACEWASM_OK) {
        this->log_WARNING_LO_ModuleNotFound(value.get_moduleName());
        this->controller_sendSignal_invokeFailed(value.get_context());
    } else {
        // A module loaded under a name runs under that name. The store holds at most one
        // unnamed module (RUN, or LOAD with no name), which runs under the file name its
        // load recorded
        if (value.get_moduleName().length() > 0) {
            this->m_tlm.sequenceName = value.get_moduleName();
        } else {
            this->m_tlm.sequenceName = this->m_unnamedSequenceName;
        }

        Svc::WasmSequencer_RequestContext context = value.get_context();
        context.set_moduleIdx(static_cast<WasmSequencer_ModuleIdx>(moduleIdx));
        this->controller_sendSignal_invoked(context);
    }
}

void WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_action_respond_noblock_OK(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal,
    const Svc::WasmSequencer_RequestContext& value) {
    // Respond only to NO_BLOCK requests
    if (value.get_block() == Svc::BlockState::NO_BLOCK) {
        // Respond to this request!
        this->respondToRequest(value, Fw::CmdResponse::OK);
    }
}

void WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_action_respond_ERROR(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal,
    const Svc::WasmSequencer_RequestContext& value) {
    this->respondToRequest(value, Fw::CmdResponse::EXECUTION_ERROR);

    // Respond to all wait requests
    this->respondToWaiting(Fw::CmdResponse::EXECUTION_ERROR);

    // Respond to port requests
    this->reportSeqAborted(value, Fw::CmdResponse::EXECUTION_ERROR);
}

void WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_action_incrementSequenceFailure(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal) {
    this->m_tlm.sequencesFailed++;
}

void WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_action_setCancelRequested(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal) {
    this->m_cancelRequested = true;
}

void WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_action_clearCancelRequested(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal) {
    this->m_cancelRequested = false;
}

void WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_action_cancelPendingRequest(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal,
    const Svc::WasmSequencer_RequestContext& value) {
    this->m_tlm.sequencesCancelled++;
    this->respondToRequest(value, Fw::CmdResponse::EXECUTION_ERROR);
    this->respondToWaiting(Fw::CmdResponse::EXECUTION_ERROR);

    // Respond to port requests
    this->reportSeqAborted(value, Fw::CmdResponse::EXECUTION_ERROR);
}

void WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_action_respondInvoke_BUSY(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal,
    const Svc::WasmSequencer_InvokeRequest& value) {
    this->log_WARNING_LO_ControllerBusy(value.get_context().get_source(), this->controller_getState());
    this->respondToRequest(value.get_context(), Fw::CmdResponse::BUSY);
}

void WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_action_respondInvoke_ERROR(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal,
    const Svc::WasmSequencer_InvokeRequest& value) {
    this->log_WARNING_LO_ControllerCannotInvoke();
    this->respondToRequest(value.get_context(), Fw::CmdResponse::EXECUTION_ERROR);
}

void WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_action_respondLoad_BUSY(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal,
    const Svc::WasmSequencer_LoadRequest& value) {
    this->log_WARNING_LO_ControllerBusy(value.get_context().get_source(), this->controller_getState());
    this->respondToRequest(value.get_context(), Fw::CmdResponse::BUSY);

    // Respond to port requests
    this->reportSeqAborted(value.get_context(), Fw::CmdResponse::BUSY);
}

void WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_action_respond_block_OK(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal,
    const Svc::WasmSequencer_RequestContext& value) {
    // Respond only to BLOCK requests
    if (value.get_block() == Svc::BlockState::BLOCK) {
        // Respond to this request!
        this->respondToRequest(value, Fw::CmdResponse::OK);
    }

    // Respond to all wait requests
    this->respondToWaiting(Fw::CmdResponse::OK);

    // If this concluded an active RUN, report the done to internal callers.
    this->reportSeqDone(value, Fw::CmdResponse::OK);
}

void WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_action_respond_block_ERROR(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal,
    const Svc::WasmSequencer_RequestContext& value) {
    // Respond only to BLOCK requests
    if (value.get_block() == Svc::BlockState::BLOCK) {
        // Respond to this request!
        this->respondToRequest(value, Fw::CmdResponse::EXECUTION_ERROR);
    }

    // Respond to all wait requests
    this->respondToWaiting(Fw::CmdResponse::EXECUTION_ERROR);

    // If this concluded an active RUN, report the done to internal callers.
    this->reportSeqDone(value, Fw::CmdResponse::EXECUTION_ERROR);
}

bool WasmSequencer ::resolveSequencePath(const Fw::StringBase& fileName, Fw::String& filePath) {
    // Resolve the requested path against the SEQ_BASE_DIR parameter
    Fw::ParamValid baseDirValid;
    const Fw::ParamString baseDir = this->paramGet_SEQ_BASE_DIR(baseDirValid);

    if (baseDir.length() == 0) {
        filePath = fileName;
        return true;
    }

    // With a base dir configured, SEQ_BASE_DIR acts as a containment boundary.
    // A ground-supplied file name containing a ".." component could escape it
    // (e.g. "../../etc/passwd"), so reject such names rather than opening a path
    // outside the configured base directory.
    if (WasmSequencer::pathHasParentTraversal(fileName)) {
        this->log_WARNING_HI_SequenceFilePathNotContained(baseDir, fileName);
        return false;
    }

    // Join the base dir and file name with exactly one '/' separator. Without an
    // explicit separator a base dir that lacks a trailing slash both mis-resolves
    // ordinary names ("seqs" + "a.wasm" -> "seqsa.wasm") and can escape the
    // containment boundary ("seqs" + "_priv/x.wasm" -> "seqs_priv/x.wasm", a sibling
    // directory). The ".." rejection above plus a guaranteed base-dir prefix keeps
    // the resolved path inside the configured directory.
    const FwSizeType baseLen = static_cast<FwSizeType>(baseDir.length());
    const char* const separator = (baseLen > 0 && baseDir.toChar()[baseLen - 1] == '/') ? "" : "/";

    const Fw::FormatStatus fmtStatus = filePath.format("%s%s%s", baseDir.toChar(), separator, fileName.toChar());
    if (fmtStatus != Fw::FormatStatus::SUCCESS) {
        FW_ASSERT(fmtStatus == Fw::FormatStatus::OVERFLOWED, static_cast<FwAssertArgType>(fmtStatus));
        this->log_WARNING_HI_SequenceFilePathTooLong(baseDir, fileName);
        return false;
    }

    return true;
}

namespace {
struct WasmFileReader {
    explicit WasmFileReader(Os::File& loadFile, bool requireCrc) : m_loadFile(loadFile), m_requireCrc(requireCrc) {}

    static constexpr U8 WASM_EXPECTED_HEADER[] = {
        // Wasm magic
        '\0', 'a', 's', 'm',

        // Wasm version magic
        0x1, 0x0, 0x0, 0x0,

        // 'fp1' custom section marker
        0x0,

        // 'fp1' Custom section length (name+payload)
        0x8,

        // 'fp1' custom section name length (LEB128 encoded)
        0x3,

        // Custom section name (UTF-8 encoded)
        'f', 'p', '1',

        // The CRC32 should live here
        // 0x00, 0x00, 0x00, 0x00

        // ... The rest of the .wasm file
        // This is what the CRC is validated against
    };

    //! How far the file has been read, and with it what is known of its fp1 checksum
    enum class State {
        START,                //!< Nothing has been read yet
        HASHING,              //!< The fp1 section was read into `m_storedHash`; the bytes after it are being hashed
        HASHED,               //!< Every byte after the fp1 section has been hashed: the checksum can be compared
        CRC_MISSING_IGNORED,  //!< No leading fp1 section, which REQUIRE_CRC == false allows; the rest is not hashed
        CRC_MISSING,          //!< No leading fp1 section, so REQUIRE_CRC refuses the module. Reads fail from here
        READ_ERROR,           //!< A read of the file failed. Reads fail from here
    };

    //! Supply the decoder with the next chunk of the file
    spacewasm_read_result_t readChunk(const U8** outBuf, std::size_t* outLen) {
        FW_ASSERT(outBuf != nullptr);
        FW_ASSERT(outLen != nullptr);
        FwSizeType size = 0;
        switch (this->m_state) {
            case State::START:
                size = this->readHeader();
                break;
            case State::HASHING:
            case State::HASHED:
            case State::CRC_MISSING_IGNORED:
                size = this->readNext();
                break;
            case State::CRC_MISSING:
            case State::READ_ERROR:
            default:
                // The load has already failed
                break;
        }

        if ((this->m_state == State::CRC_MISSING) || (this->m_state == State::READ_ERROR)) {
            *outLen = 0;
            return SPACEWASM_READ_ERROR;
        }

        // `size` is the number of bytes actually read: none at the end of the file
        *outBuf = this->m_readBuf;
        *outLen = static_cast<std::size_t>(size);
        return (size == 0) ? SPACEWASM_READ_EOF : SPACEWASM_READ_OK;
    }

    static spacewasm_read_result_t readChunkCallback(void* userdata, const U8** outBuf, size_t* outLen) {
        FW_ASSERT(userdata != nullptr);
        return static_cast<WasmFileReader*>(userdata)->readChunk(outBuf, outLen);
    }

    //! Read+hash the left-over bytes in the file.
    void readToEnd() {
        if (this->m_state != State::HASHING) {
            return;
        }

        FwSizeType fileSize = 0;
        if (this->m_loadFile.size(fileSize) != Os::File::Status::OP_OK) {
            this->m_state = State::READ_ERROR;
            return;
        }

        static_assert(Svc::WasmSequencerConfig::LOAD_READ_CHUNK_SIZE > 0, "Read chunk must hold at least one byte");
        const FwSizeType maxReads = (fileSize / sizeof(this->m_readBuf)) + 2;
        for (FwSizeType i = 0; (i < maxReads) && (this->m_state == State::HASHING); i++) {
            (void)this->readNext();
        }
    }

    //! Currently loading file handle
    Os::File& m_loadFile;

    //! The CRC32 hash embedded into the fp1 section
    U32 m_storedHash = 0x0;

    //! The computed hash which is updated on every read chunk after the fp1 section
    Utils::Hash m_computedHash{};

    bool m_requireCrc;

    State m_state = State::START;

    //! Buffer handed to the streaming loader, filled from `m_loadFile`.
    U8 m_readBuf[Svc::WasmSequencerConfig::LOAD_READ_CHUNK_SIZE]{};

  private:
    //! Read the module's leading bytes, and with them its fp1 section if it has one. Every
    //! byte read goes to the decoder, to which the fp1 section is an ordinary custom section.
    //!
    //! \return the number of bytes read
    FwSizeType readHeader() {
        constexpr FwSizeType CRC32_PAYLOAD_SIZE = 4;
        constexpr FwSizeType HEADER_SIZE = sizeof(WASM_EXPECTED_HEADER) + CRC32_PAYLOAD_SIZE;
        static_assert(Svc::WasmSequencerConfig::LOAD_READ_CHUNK_SIZE >= HEADER_SIZE,
                      "Read chunk must be at least as large as the Wasm header+fp1 section");

        FwSizeType size = HEADER_SIZE;
        const Os::File::Status readStatus = this->m_loadFile.read(this->m_readBuf, size, Os::File::WaitType::WAIT);
        if (readStatus != Os::File::Status::OP_OK) {
            this->m_state = State::READ_ERROR;
            return 0;
        }

        FW_ASSERT(size <= HEADER_SIZE, static_cast<FwAssertArgType>(size));

        // A file too short to hold the whole fp1 section has none
        if ((size == HEADER_SIZE) &&
            (std::memcmp(WASM_EXPECTED_HEADER, this->m_readBuf, sizeof(WASM_EXPECTED_HEADER)) == 0)) {
            // The final 4 bytes hold the stored CRC
            Fw::ExternalSerializeBuffer buf(this->m_readBuf, HEADER_SIZE);
            // The buffer starts out empty: mark all HEADER_SIZE bytes as holding data
            auto serStatus = buf.setBuffLen(HEADER_SIZE);
            FW_ASSERT(serStatus == Fw::FW_SERIALIZE_OK, serStatus);

            serStatus = buf.moveDeserToOffset(sizeof(WASM_EXPECTED_HEADER));
            FW_ASSERT(serStatus == Fw::FW_SERIALIZE_OK, serStatus);

            serStatus = buf.deserializeTo(this->m_storedHash);
            FW_ASSERT(serStatus == Fw::FW_SERIALIZE_OK, serStatus);

            // Every chunk read after this one is hashed
            this->m_computedHash.init();
            this->m_state = State::HASHING;
        } else if (this->m_requireCrc) {
            // The fp1 section is missing, or not the first section
            this->m_state = State::CRC_MISSING;
        } else {
            // The caller emits ModuleMissingChecksumIgnored after the load
            this->m_state = State::CRC_MISSING_IGNORED;
        }
        return size;
    }

    //! Read the next chunk of the file, hashing it once the fp1 section has been read
    //!
    //! \return the number of bytes read: none at the end of the file
    FwSizeType readNext() {
        FwSizeType size = sizeof(this->m_readBuf);
        const Os::File::Status readStatus = this->m_loadFile.read(this->m_readBuf, size);
        if (readStatus != Os::File::Status::OP_OK) {
            this->m_state = State::READ_ERROR;
            return 0;
        }

        FW_ASSERT(size <= sizeof(this->m_readBuf), static_cast<FwAssertArgType>(size));

        if (this->m_state == State::HASHING) {
            if (size == 0) {
                this->m_state = State::HASHED;
            } else {
                this->m_computedHash.update(this->m_readBuf, size);
            }
        }
        return size;
    }
};

// C++14: a static constexpr member that is odr-used (memcmp takes its address) needs a definition
constexpr U8 WasmFileReader::WASM_EXPECTED_HEADER[];
}  // namespace

void WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_action_load(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal,
    const Svc::WasmSequencer_LoadRequest& value) {
    FW_ASSERT(this->m_wasm != nullptr);
    FW_ASSERT(this->m_guest_allocator != nullptr);

    // Resolve the sequence file path against SEQ_BASE_DIR
    Fw::String filePath;
    if (!this->resolveSequencePath(value.get_fileName(), filePath)) {
        this->controller_sendSignal_loadFailed(value.get_context());
        return;
    }

    // Record the sequence name for telemetry (module name, or filename stem).
    this->setSequenceName(filePath, value.get_moduleName());

    Os::File file;
    const Os::File::Status openStatus = file.open(filePath.toChar(), Os::File::OPEN_READ);
    if (openStatus != Os::File::Status::OP_OK) {
        this->log_WARNING_HI_FileOpenError(filePath, openStatus);
        this->controller_sendSignal_loadFailed(value.get_context());
        return;
    }

    this->m_lastLoadFileName = value.get_fileName();

    this->takeAllocatorLock();

    U32 moduleIndex = 0;
    Svc::WasmSequencer_RequestContext next = value.get_context();

    Fw::ParamValid valid;
    auto requireCrc = this->paramGet_REQUIRE_CRC(valid);
    FW_ASSERT(FW_PARAM_OK(valid), static_cast<FwAssertArgType>(valid.e));

    WasmFileReader reader(file, requireCrc);

    spacewasm_decoder_stack_t decoderStack{};
    decoderStack.control_frames = this->m_decoderControlFrames;
    decoderStack.control_frames_len = static_cast<size_t>(this->m_config.maxDecoderControlFrames);
    decoderStack.operands = this->m_decoderOperands;
    decoderStack.operands_len = static_cast<size_t>(this->m_config.maxDecoderOperands);

    auto status =
        spacewasm_load_module(this->m_wasm, value.get_moduleName().toChar(), &WasmFileReader::readChunkCallback,
                              &reader, this->m_guest_allocator, decoderStack, &moduleIndex);

    next.set_moduleIdx(static_cast<WasmSequencer_ModuleIdx>(moduleIndex));

    this->releaseAllocatorLock();

    // Hash whatever the decoder left unread, so the checksum covers the whole file
    reader.readToEnd();
    file.close();

    WasmSequencer_ChecksumStatus checksumStatus = WasmSequencer_ChecksumStatus::CHECKSUM_NOT_EVALUATED;
    switch (reader.m_state) {
        case WasmFileReader::State::HASHED: {
            U32 computedHash = 0;
            reader.m_computedHash.finalize(computedHash);
            if (reader.m_storedHash == computedHash) {
                checksumStatus = WasmSequencer_ChecksumStatus::CHECKSUM_MATCH;
            } else {
                checksumStatus = WasmSequencer_ChecksumStatus::CHECKSUM_MISMATCH;
                this->log_WARNING_HI_ModuleChecksumMismatch(reader.m_storedHash, computedHash);
            }
            break;
        }
        case WasmFileReader::State::CRC_MISSING_IGNORED:
            this->log_WARNING_LO_ModuleMissingChecksumIgnored();
            checksumStatus = WasmSequencer_ChecksumStatus::CHECKSUM_MISSING_IGNORED;
            break;
        case WasmFileReader::State::CRC_MISSING:
            checksumStatus = WasmSequencer_ChecksumStatus::CHECKSUM_MISSING;
            break;
        case WasmFileReader::State::START:
        case WasmFileReader::State::HASHING:
        case WasmFileReader::State::READ_ERROR:
        default:
            // The file was not read to its end: the load failed before reading it, a read
            // failed, or the file grew while it was read
            checksumStatus = WasmSequencer_ChecksumStatus::CHECKSUM_NOT_EVALUATED;
            break;
    }

    // Nominal checksum branches
    bool checksumOk = (checksumStatus == WasmSequencer_ChecksumStatus::CHECKSUM_MATCH ||
                       checksumStatus == WasmSequencer_ChecksumStatus::CHECKSUM_MISSING_IGNORED);

    if (status == SPACEWASM_OK && checksumOk) {
        if (value.get_moduleName().length() == 0) {
            // Remember the unnamed module's name for a later INVOKE ""
            this->m_unnamedSequenceName = this->m_tlm.sequenceName;
        }
        this->controller_sendSignal_loadSucceeded(next);
    } else {
        this->log_WARNING_HI_ModuleLoadFailed(WasmSequencer_Status(status), checksumStatus);
        this->controller_sendSignal_loadFailed(value.get_context());
    }
}

void WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_action_invokeStart(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal,
    const Svc::WasmSequencer_RequestContext& value) {
    U32 start_module_idx;
    U32 start_function_idx;

    // Get the module's start function WasmRef
    auto status = spacewasm_module_start(this->m_wasm, value.get_moduleIdx(), &start_module_idx, &start_function_idx);
    FW_ASSERT(status == SPACEWASM_OK, status);

    this->m_invokeStatus = spacewasm_invoke(this->m_wasm, start_module_idx, start_function_idx, nullptr, 0);
}

void WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_action_invokeMain(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal,
    const Svc::WasmSequencer_RequestContext& value) {
    // Resolve the main function of given module index
    U32 funcIndex = 0;
    auto status = spacewasm_find_export_func(this->m_wasm, static_cast<U32>(value.get_moduleIdx()), "main", &funcIndex);

    // This should always succeed because our state machine is checking whether this module has a main/is-valid
    FW_ASSERT(status == SPACEWASM_OK, status);

    this->m_invokeStatus =
        spacewasm_invoke(this->m_wasm, static_cast<U32>(value.get_moduleIdx()), funcIndex, nullptr, 0);
}
void WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_action_reportModuleInvalidMain(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal,
    const Svc::WasmSequencer_RequestContext& value) {
    // Get the failure status of why the main module is invalid
    auto problemStatus = this->validateModuleMain(value.get_moduleIdx());
    this->log_WARNING_HI_InvalidModuleEntrypoint(value.get_moduleIdx(), WasmSequencer_Status(problemStatus));
}

void WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_action_reportModuleMainInvokeFailed(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal,
    const Svc::WasmSequencer_RequestContext& value) {
    this->log_WARNING_HI_ModuleMainInvokeFailed(WasmSequencer_Status(this->m_invokeStatus));
}

void WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_action_reportModuleStartInvokeFailed(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal,
    const Svc::WasmSequencer_RequestContext& value) {
    this->log_WARNING_HI_ModuleStartInvokeFailed(WasmSequencer_Status(this->m_invokeStatus));
}

void WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_action_reportModuleStarted(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal,
    const Svc::WasmSequencer_RequestContext& value) {
    FW_ASSERT(this->m_wasm != nullptr);
    this->log_ACTIVITY_HI_SequenceStarting(value.get_moduleIdx(), this->m_tlm.sequenceName);
    if (value.get_source() == Svc::WasmSequencer_SignalSource::COMMAND_RUN ||
        value.get_source() == Svc::WasmSequencer_SignalSource::PORT_RUN) {
        if (this->isConnected_seqStartOut_OutputPort(0)) {
            this->seqStartOut_out(0, this->m_lastLoadFileName, Svc::SeqArgs{});
        }
    }
}

void WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_action_resetStore(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal) {
    if (this->m_wasm == nullptr) {
        // The store has not been created yet.
        // This should be the initial transition
        FW_ASSERT(signal == Svc_WasmSequencer_ControllerStateMachine::Signal::__FPRIME_INITIAL_TRANSITION,
                  static_cast<FwAssertArgType>(signal));

        // `configure()` will initialize the first store
    } else {
        this->destroyStore();
        this->createStore();
    }
}

void WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_action_runEngine(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal,
    const Svc::WasmSequencer_RequestContext& value) {
    this->interpreter_sendSignal_run(value);
}

void WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_action_reportModuleSucceeded(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal,
    const Svc::WasmSequencer_RequestContext& value) {
    this->m_tlm.sequencesSucceeded++;
    this->log_ACTIVITY_HI_SequenceSucceeded(value.get_moduleIdx());
}

void WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_action_reportModuleStartFailed(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal,
    const Svc::WasmSequencer_RequestContext& value) {
    // A failure while running a module's start function (LOAD-with-start, or the
    // start phase of a RUN-with-start).
    this->reportSequenceRuntimeFailure(value.get_moduleIdx(), WasmSequencer_SequencePhase::START);
}

void WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_action_reportModuleMainFailed(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal,
    const Svc::WasmSequencer_RequestContext& value) {
    // A failure while running a module's main function.
    this->reportSequenceRuntimeFailure(value.get_moduleIdx(), WasmSequencer_SequencePhase::MAIN);
}

void WasmSequencer ::reportSequenceRuntimeFailure(WasmSequencer_ModuleIdx moduleIdx,
                                                  WasmSequencer_SequencePhase phase) {
    switch (this->m_exit.reason) {
        case WasmSequencer_ExitReason::CANCEL:
            this->m_tlm.sequencesCancelled++;
            this->log_ACTIVITY_HI_SequenceCancelled(moduleIdx, phase);
            break;
        case WasmSequencer_ExitReason::HOST_PANIC:
            this->m_tlm.sequencesFailed++;
            this->log_WARNING_HI_SequencePanic(moduleIdx, phase, this->m_exit.code, this->m_exit.pcs);
            break;
        case WasmSequencer_ExitReason::INTERPRETER_TRAP:
            this->m_tlm.sequencesFailed++;
            this->log_WARNING_HI_SequenceTrapped(moduleIdx, phase, this->m_exit.lastTrapReason, this->m_exit.pcs);
            break;
        case WasmSequencer_ExitReason::INTERPRETER_FINISHED:  // fallthrough is intended
        case WasmSequencer_ExitReason::HOST_EXIT:
            // Only reached on the failure path: a non-zero main return value or a
            // non-zero fprime.exit code.
            this->m_tlm.sequencesFailed++;
            this->log_WARNING_HI_SequenceExited(moduleIdx, phase, this->m_exit.code);
            break;
        case WasmSequencer_ExitReason::UNKNOWN:
        case WasmSequencer_ExitReason::REPLY_TIMEOUT:
        case WasmSequencer_ExitReason::HOST_FAILURE:
        case WasmSequencer_ExitReason::UNEXPECTED_REPLY:
        case WasmSequencer_ExitReason::TIMER_INCOMPARABLE:
        default:
            this->m_tlm.sequencesFailed++;
            this->log_WARNING_HI_SequenceHostFailure(moduleIdx, phase, this->m_exit.reason,
                                                     this->m_exit.lastHostFunction, this->m_exit.pcs);
            break;
    }
}

// ----------------------------------------------------------------------
// Implementations for internal state machine guards
// ----------------------------------------------------------------------

bool WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_guard_moduleHasStart(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal,
    const Svc::WasmSequencer_RequestContext& value) const {
    U32 start_module_idx;
    U32 start_function_idx;
    auto status = spacewasm_module_start(this->m_wasm, static_cast<U32>(value.get_moduleIdx()), &start_module_idx,
                                         &start_function_idx);

    switch (status) {
        case SPACEWASM_OK:
            return true;
        case SPACEWASM_ERR_NOT_FOUND:
            return false;
        default:
            // All other status means we passed the c api invalid options
            FW_ASSERT(false, status);
            return false;
    }
}

bool WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_guard_moduleHasValidMain(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal,
    const Svc::WasmSequencer_RequestContext& value) const {
    return this->validateModuleMain(value.get_moduleIdx()) == SPACEWASM_OK;
}

bool WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_guard_invokeSucceeded(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal,
    const Svc::WasmSequencer_RequestContext& value) const {
    return this->m_invokeStatus == SPACEWASM_OK;
}

bool WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_guard_interpreterSucceeded(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal) const {
    // The engine sets m_exit.reason and m_exit.code before signalling
    // engineFinished. A run succeeds only when it finished with a zero code:
    // main returned 0 (a void return reports code 0) or the guest called
    // fprime.exit(0)
    switch (this->m_exit.reason) {
        case WasmSequencer_ExitReason::INTERPRETER_FINISHED:
        case WasmSequencer_ExitReason::HOST_EXIT:
            return this->m_exit.code == 0;
        default:
            return false;
    }
}

bool WasmSequencer ::Svc_WasmSequencer_ControllerStateMachine_guard_cancelRequested(
    SmId smId,
    Svc_WasmSequencer_ControllerStateMachine::Signal signal) const {
    return this->m_cancelRequested;
}

}  // namespace Svc
