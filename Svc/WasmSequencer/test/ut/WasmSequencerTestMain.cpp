// ======================================================================
// \title  WasmSequencerTestMain.cpp
// \author tumbar
// \brief  cpp file for WasmSequencer component test main function
// ======================================================================

#include <Fw/Test/UnitTest.hpp>
#include "WasmSequencerGTestBase.hpp"
#include "WasmSequencerTester.hpp"

#include <cstring>

#include "Fw/Port/InputPortBase.hpp"
#include "Fw/Test/UnitTestAssert.hpp"
#include "Os/FileSystem.hpp"
#include "WasmSequencer_ControllerStateMachine_StateEnumAc.hpp"
#include "config/FwPacketDescriptorTypeAliasAc.h"
#include "spacewasm.h"

namespace Svc {

using ControllerState = WasmSequencerTester::ControllerState;
using InterpreterState = WasmSequencerTester::InterpreterState;

//! A serial input port stub whose invokeSerial always reports a serialization failure.
//! Connected to a serialOut[] index to drive the component's "serial port send failed"
//! error path (serialOut_out returning non-OK), which the normal tester InputSerializePort
//! -- always returning FW_SERIALIZE_OK -- cannot exercise.
class FailingSerialInputPort final : public Fw::InputPortBase {
  public:
    FailingSerialInputPort() : Fw::InputPortBase() { this->init(); }
    Fw::SerializeStatus invokeSerial(Fw::LinearBufferBase&) override { return Fw::FW_SERIALIZE_NO_ROOM_LEFT; }
};

// Convenience: the two block modes.
static const Svc::BlockState BLOCK(Svc::BlockState::BLOCK);
static const Svc::BlockState NO_BLOCK(Svc::BlockState::NO_BLOCK);

// ----------------------------------------------------------------------
// Construction / initial state
// ----------------------------------------------------------------------

// Requirement: none (harness / non-requirement robustness check)
TEST_F(WasmSequencerTester, InitialStateIsIdle) {
    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    // No pending work on a fresh component.
    ASSERT_FALSE(this->hasPendingTimer());
    ASSERT_EQ(this->getPendingHostFunctionKind(), WasmSequencer_HostFunction::NONE);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

// ----------------------------------------------------------------------
// LOAD (nominal + failures)
// ----------------------------------------------------------------------

TEST_F(WasmSequencerTester, LoadEmptyModuleReady) {
    REQUIREMENT("WASM-SEQ-001");
    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();

    this->sendCmd_LOAD(0, 10, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 10, Fw::CmdResponse::OK);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, LoadResolvesAgainstSeqBaseDir) {
    REQUIREMENT("WASM-SEQ-004");
    // With SEQ_BASE_DIR set, the base dir is prepended to the requested (bare) file
    // name. A base dir that already ends in '/' has no extra separator inserted, so a
    // base dir of "./" resolves "empty.wasm" -> "./empty.wasm" (copyAsset stages the
    // module in the CWD), which opens successfully.
    this->paramSet_SEQ_BASE_DIR(Fw::ParamString("./"), Fw::ParamValid::VALID);
    this->component.loadParameters();

    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 11, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 11, Fw::CmdResponse::OK);
    ASSERT_EVENTS_FileOpenError_SIZE(0);
}

TEST_F(WasmSequencerTester, LoadAgainstMissingBaseDirFailsToOpen) {
    REQUIREMENT("WASM-SEQ-004");
    // A non-empty base dir that does not contain the file resolves to a path that
    // cannot be opened; the load fails with FileOpenError and returns to IDLE.
    this->paramSet_SEQ_BASE_DIR(Fw::ParamString("no_such_dir/"), Fw::ParamValid::VALID);
    this->component.loadParameters();

    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 12, file, Fw::CmdStringArg(""));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_FileOpenError_SIZE(1);
    // The path that failed to open is the base dir joined with the file name.
    ASSERT_STREQ(this->eventHistory_FileOpenError->at(0).fileName.toChar(), "no_such_dir/empty.wasm");
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 12, Fw::CmdResponse::EXECUTION_ERROR);
}

TEST_F(WasmSequencerTester, LoadInsertsSeparatorForBaseDirWithoutTrailingSlash) {
    REQUIREMENT("WASM-SEQ-004");
    // A base dir without a trailing '/' must still resolve to "<base>/<file>" rather
    // than concatenating verbatim ("<base><file>"). The verbatim join both mis-resolved
    // ordinary names and could escape the containment boundary ("seqs" + "_priv/x.wasm"
    // -> "seqs_priv/x.wasm", a sibling directory). Here the same missing directory as
    // the previous test is configured without the trailing slash and must resolve to
    // the identical path.
    this->paramSet_SEQ_BASE_DIR(Fw::ParamString("no_such_dir"), Fw::ParamValid::VALID);
    this->component.loadParameters();

    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 13, file, Fw::CmdStringArg(""));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_FileOpenError_SIZE(1);
    // Exactly one '/' is inserted between the base dir and the file name.
    ASSERT_STREQ(this->eventHistory_FileOpenError->at(0).fileName.toChar(), "no_such_dir/empty.wasm");
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 13, Fw::CmdResponse::EXECUTION_ERROR);
}

TEST_F(WasmSequencerTester, LoadRejectsPathTraversalOutsideBaseDir) {
    REQUIREMENT("WASM-SEQ-004");
    // With SEQ_BASE_DIR configured it is a containment boundary: a ground-supplied
    // file name containing a ".." component could escape the base dir. The load is
    // rejected up front with SequenceFilePathNotContained (no open is attempted)
    // instead of resolving a path outside the configured base directory.
    this->paramSet_SEQ_BASE_DIR(Fw::ParamString("seqs"), Fw::ParamValid::VALID);
    this->component.loadParameters();

    this->sendCmd_LOAD(0, 20, Fw::CmdStringArg("../../etc/evil.wasm"), Fw::CmdStringArg(""));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_SequenceFilePathNotContained_SIZE(1);
    ASSERT_STREQ(this->eventHistory_SequenceFilePathNotContained->at(0).baseDir.toChar(), "seqs");
    ASSERT_STREQ(this->eventHistory_SequenceFilePathNotContained->at(0).fileName.toChar(), "../../etc/evil.wasm");
    // Rejected before any open is attempted.
    ASSERT_EVENTS_FileOpenError_SIZE(0);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 20, Fw::CmdResponse::EXECUTION_ERROR);
}

TEST_F(WasmSequencerTester, SeqRunPathTooLongEmitsEvent) {
    REQUIREMENT("WASM-SEQ-004");

    // Joining SEQ_BASE_DIR with a long file name overflows the internal file-path
    // buffer (Fw::String, 256 bytes). Command string args are too short to reach
    // that, so the RUN arrives over seqRunIn, which carries a longer file name. The
    // overflow is reported via SequenceFilePathTooLong and the load is failed back to
    // IDLE without attempting to open the (truncated) path.
    char baseChars[36];
    for (FwSizeType i = 0; i < 35; i++) {
        baseChars[i] = 'b';
    }
    baseChars[35] = '\0';
    this->paramSet_SEQ_BASE_DIR(Fw::ParamString(baseChars), Fw::ParamValid::VALID);
    this->component.loadParameters();

    char nameChars[231];
    for (FwSizeType i = 0; i < 230; i++) {
        nameChars[i] = 'a';
    }
    nameChars[230] = '\0';
    const Fw::String longName(nameChars);

    this->invoke_to_seqRunIn(0, longName, Svc::SeqArgs());
    this->dispatchAll();

    ASSERT_EVENTS_SequenceFilePathTooLong_SIZE(1);
    ASSERT_STREQ(this->eventHistory_SequenceFilePathTooLong->at(0).baseDir.toChar(), baseChars);
    // The event carries (a prefix of) the requested file name -- the event's string
    // arg may be shorter than the full requested name, so check it is a non-empty run
    // of the requested characters rather than pinning the exact truncation boundary.
    const Fw::StringBase& evtName = this->eventHistory_SequenceFilePathTooLong->at(0).fileName;
    ASSERT_GT(evtName.length(), static_cast<FwSizeType>(0));
    for (FwSizeType i = 0; i < evtName.length(); i++) {
        ASSERT_EQ(evtName.toChar()[i], 'a');
    }
    // The interpreter never starts; the controller settles back in IDLE.
    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
}

TEST_F(WasmSequencerTester, LoadNamedModuleReady) {
    REQUIREMENT("WASM-SEQ-002");
    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();

    this->sendCmd_LOAD(0, 11, file, Fw::CmdStringArg("mod"));
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 11, Fw::CmdResponse::OK);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, LoadStartModuleRespondsOk) {
    REQUIREMENT("WASM-SEQ-001");
    // A LOAD whose module carries a (running) Wasm start function drives
    // LOAD_START_CHECK -> invokeStart -> LOAD_START_INVOKE_CHECK -> LOAD_RUNNING_START
    // and spins the start to completion. The load command must be answered when the
    // start finishes and we settle in READY -- not left dangling (which previously
    // also wedged the single load-cmd slot, tripping an assert on the next load).
    StagedAsset file_asset(*this, "start.wasm");
    const Fw::String& file = file_asset.file();

    this->sendCmd_LOAD(0, 40, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 40, Fw::CmdResponse::OK);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, LoadStartModuleTrapRespondsError) {
    REQUIREMENT("WASM-SEQ-018");
    REQUIREMENT("WASM-SEQ-021");
    // The module's start function begins running then traps (unreachable). The
    // pending load command must receive EXECUTION_ERROR as we fall back to IDLE.
    StagedAsset file_asset(*this, "start_trap.wasm");
    const Fw::String& file = file_asset.file();

    this->sendCmd_LOAD(0, 41, file, Fw::CmdStringArg(""));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    // A LOAD-with-start whose start function traps fails during the start phase; a
    // trap is reported via SequenceTrapped regardless of the phase it occurred in.
    this->assertSequenceFailureCount(1);
    this->assertSequenceTrapped(0, 0, WasmSequencer_SequencePhase::START, WasmSequencer_TrapReason::UNREACHABLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 41, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);

    // Regression for the SequencesFailed double-count: a start-phase runtime failure
    // once ran both reportModuleStartFailed and respond_ERROR (each bumping the
    // counter). It must now count exactly once, and never as a cancel.
    this->flushTelemetry();
    ASSERT_TLM_SequencesFailed(0, static_cast<U64>(1));
    ASSERT_TLM_SequencesCancelled(0, static_cast<U64>(0));
}

TEST_F(WasmSequencerTester, LoadStartModuleTwiceDoesNotWedge) {
    REQUIREMENT("WASM-SEQ-001");
    // Regression: a LOAD-with-start must settle back in READY on completion so a
    // second LOAD-with-start is accepted rather than rejected as BUSY (the SM only
    // rejects load/run signals while a prior request is still in flight).
    StagedAsset file_asset(*this, "start.wasm");
    const Fw::String& file = file_asset.file();

    this->sendCmd_LOAD(0, 42, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 42, Fw::CmdResponse::OK);

    // Second load from READY reuses the store and runs the start again. The
    // component is already in READY, so drain the queue rather than waiting for a
    // state change that has effectively already happened.
    this->sendCmd_LOAD(0, 43, file, Fw::CmdStringArg(""));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_CMD_RESPONSE_SIZE(2);
    ASSERT_CMD_RESPONSE(1, OPCODE_LOAD, 43, Fw::CmdResponse::OK);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, LoadFileNotFound) {
    REQUIREMENT("WASM-SEQ-001");
    // No copyAsset: the file simply does not exist in the CWD.
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
    this->removeFile("does_not_exist.wasm");
    this->sendCmd_LOAD(0, 12, Fw::CmdStringArg("does_not_exist.wasm"), Fw::CmdStringArg(""));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    // Open failure surfaces as FileOpenError (naming the missing file) then a
    // failed load. The status arg is the Os::File open status; assert only the
    // file name here since the numeric status is platform-dependent.
    ASSERT_EVENTS_FileOpenError_SIZE(1);
    ASSERT_STREQ(this->eventHistory_FileOpenError->at(0).fileName.toChar(), "does_not_exist.wasm");
    ASSERT_EVENTS_ModuleLoadFailed_SIZE(0);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 12, Fw::CmdResponse::EXECUTION_ERROR);
}

TEST_F(WasmSequencerTester, LoadMalformedMagic) {
    REQUIREMENT("WASM-SEQ-001");
    // A file that is not a Wasm module has no fp1 header either. Let it past the
    // header check so the decoder sees it.
    this->paramSet_REQUIRE_CRC(false, Fw::ParamValid::VALID);
    this->component.loadParameters();

    StagedAsset file_asset(*this, "malformed.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 13, file, Fw::CmdStringArg(""));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_ModuleMissingChecksumIgnored_SIZE(1);
    ASSERT_EVENTS_ModuleLoadFailed_SIZE(1);
    // A bad wasm magic number decodes to ERR_MALFORMED_MAGIC.
    ASSERT_EVENTS_ModuleLoadFailed(0, WasmSequencer_Status::ERR_MALFORMED_MAGIC,
                                   WasmSequencer_ChecksumStatus::CHECKSUM_MISSING_IGNORED);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 13, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, LoadTruncated) {
    REQUIREMENT("WASM-SEQ-001");
    StagedAsset file_asset(*this, "truncated.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 14, file, Fw::CmdStringArg(""));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_ModuleLoadFailed_SIZE(1);
    // A module that ends mid-stream fails to decode with ERR_EOF. Its fp1 header
    // covers the bytes it has, so the checksum matches.
    ASSERT_EVENTS_ModuleLoadFailed(0, WasmSequencer_Status::ERR_EOF, WasmSequencer_ChecksumStatus::CHECKSUM_MATCH);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, LoadBigMemFailsAllocator) {
    REQUIREMENT("WASM-SEQ-003");
    // Requests more guest pages than the 2048-byte guest pool can back.
    StagedAsset file_asset(*this, "bigmem.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 15, file, Fw::CmdStringArg(""));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_ModuleLoadFailed_SIZE(1);
    // The oversized guest memory request fails the allocator with
    // ERR_GUEST_MEMORY_ALLOC_FAILED.
    ASSERT_EVENTS_ModuleLoadFailed(0, WasmSequencer_Status::ERR_GUEST_MEMORY_ALLOC_FAILED,
                                   WasmSequencer_ChecksumStatus::CHECKSUM_MATCH);
    // A failed load must return the guest allocator to empty (no fragmentation).
    ASSERT_EQ(this->getGuestOffset(), static_cast<FwSizeType>(0));
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, LoadBadImportNameFails) {
    REQUIREMENT("WASM-SEQ-001");
    StagedAsset file_asset(*this, "bad_import_name.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 16, file, Fw::CmdStringArg(""));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_ModuleLoadFailed_SIZE(1);
    // Importing fprime_v1.does_not_exist fails link with ERR_FUNCTION_IMPORT_NOT_FOUND.
    ASSERT_EVENTS_ModuleLoadFailed(0, WasmSequencer_Status::ERR_FUNCTION_IMPORT_NOT_FOUND,
                                   WasmSequencer_ChecksumStatus::CHECKSUM_MATCH);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, LoadBadImportModuleFails) {
    REQUIREMENT("WASM-SEQ-001");
    StagedAsset file_asset(*this, "bad_import_module.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 17, file, Fw::CmdStringArg(""));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_ModuleLoadFailed_SIZE(1);
    // Importing from module "fprime" (host is "fprime_v1") fails link with
    // ERR_FUNCTION_IMPORT_NOT_FOUND.
    ASSERT_EVENTS_ModuleLoadFailed(0, WasmSequencer_Status::ERR_FUNCTION_IMPORT_NOT_FOUND,
                                   WasmSequencer_ChecksumStatus::CHECKSUM_MATCH);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, LoadBadImportSigFails) {
    REQUIREMENT("WASM-SEQ-001");
    StagedAsset file_asset(*this, "bad_import_sig.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 18, file, Fw::CmdStringArg(""));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_ModuleLoadFailed_SIZE(1);
    // Importing fprime_v1.event with the wrong signature fails link with
    // ERR_FUNCTION_IMPORT_TYPE_MISMATCH.
    ASSERT_EVENTS_ModuleLoadFailed(0, WasmSequencer_Status::ERR_FUNCTION_IMPORT_TYPE_MISMATCH,
                                   WasmSequencer_ChecksumStatus::CHECKSUM_MATCH);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

// ----------------------------------------------------------------------
// fp1 checksum section (REQUIRE_CRC)
//
// The crc_*.wasm fixtures are derived from empty.wasm by build_wasm.py.
// The stored/computed CRC32 values asserted below are those of the
// committed fixtures; regenerating them leaves the values unchanged.
// ----------------------------------------------------------------------

//! CRC32 that empty.wasm's (and crc_not_first.wasm's) fp1 header carries, and that
//! is computed over the module after that header.
static const U32 EMPTY_MODULE_CRC = 0x3297D774;

//! CRC32 that crc_multichunk_invalid.wasm's (and crc_multichunk_invalid_corrupt.wasm's)
//! fp1 header carries
static const U32 MULTICHUNK_INVALID_STORED_CRC = 0xE9AAE04Eu;

static_assert(Svc::WasmSequencerConfig::LOAD_READ_CHUNK_SIZE < 1500,
              "crc_multichunk*.wasm must span several read chunks");

TEST_F(WasmSequencerTester, LoadMultiChunkChecksumMatchLoads) {
    REQUIREMENT("WASM-SEQ-027");
    // crc_multichunk.wasm is several LOAD_READ_CHUNK_SIZE chunks long, so the CRC is
    // accumulated across chunks rather than computed over a single read. A load whose
    // checksum matches reports no checksum events at all.
    StagedAsset file_asset(*this, "crc_multichunk.wasm");
    this->sendCmd_LOAD(0, 601, file_asset.file(), Fw::CmdStringArg(""));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 601, Fw::CmdResponse::OK);
    ASSERT_EVENTS_ModuleLoadFailed_SIZE(0);
    ASSERT_EVENTS_ModuleChecksumMismatch_SIZE(0);
    ASSERT_EVENTS_ModuleMissingChecksumIgnored_SIZE(0);
}

TEST_F(WasmSequencerTester, LoadChecksumMismatchFails) {
    REQUIREMENT("WASM-SEQ-027");
    // The stored CRC is wrong but the module itself is intact and decodes: the
    // checksum alone fails the load.
    StagedAsset file_asset(*this, "crc_bad_stored.wasm");
    this->sendCmd_LOAD(0, 602, file_asset.file(), Fw::CmdStringArg(""));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 602, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_ModuleChecksumMismatch_SIZE(1);
    ASSERT_EVENTS_ModuleChecksumMismatch(0, ~EMPTY_MODULE_CRC, EMPTY_MODULE_CRC);
    ASSERT_EVENTS_ModuleLoadFailed_SIZE(1);
    ASSERT_EVENTS_ModuleLoadFailed(0, WasmSequencer_Status::OK, WasmSequencer_ChecksumStatus::CHECKSUM_MISMATCH);
    ASSERT_EVENTS_ModuleMissingChecksumIgnored_SIZE(0);
    // The module decoded into the store before the checksum was compared; the
    // failed load must still release it.
    ASSERT_EQ(this->getGuestOffset(), static_cast<FwSizeType>(0));

    this->flushTelemetry();
    ASSERT_TLM_SequencesFailed(0, static_cast<U64>(1));
}

TEST_F(WasmSequencerTester, LoadDecodeFailureEarlyInFileChecksumMatch) {
    REQUIREMENT("WASM-SEQ-027");
    // The decoder refuses crc_multichunk_invalid.wasm (a repeated type section) in its
    // first read chunk, far short of the end of the file. The rest of the file is still
    // hashed, so an intact file is not reported as corrupted.
    StagedAsset file_asset(*this, "crc_multichunk_invalid.wasm");
    this->sendCmd_LOAD(0, 614, file_asset.file(), Fw::CmdStringArg(""));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 614, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_ModuleChecksumMismatch_SIZE(0);
    ASSERT_EVENTS_ModuleLoadFailed_SIZE(1);
    ASSERT_EVENTS_ModuleLoadFailed(0, WasmSequencer_Status::ERR_DUPLICATE_SECTION,
                                   WasmSequencer_ChecksumStatus::CHECKSUM_MATCH);
}

TEST_F(WasmSequencerTester, LoadDecodeFailureEarlyInFileChecksumMismatch) {
    REQUIREMENT("WASM-SEQ-027");
    // As above, with the last byte of the file (which the decoder never reads) flipped:
    // the corruption is still found.
    StagedAsset file_asset(*this, "crc_multichunk_invalid_corrupt.wasm");
    this->sendCmd_LOAD(0, 615, file_asset.file(), Fw::CmdStringArg(""));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 615, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_ModuleChecksumMismatch_SIZE(1);
    ASSERT_EVENTS_ModuleChecksumMismatch(0, MULTICHUNK_INVALID_STORED_CRC, 0xC4A80FC3u);
    ASSERT_EVENTS_ModuleLoadFailed_SIZE(1);
    ASSERT_EVENTS_ModuleLoadFailed(0, WasmSequencer_Status::ERR_DUPLICATE_SECTION,
                                   WasmSequencer_ChecksumStatus::CHECKSUM_MISMATCH);
}

TEST_F(WasmSequencerTester, LoadReadErrorChecksumNotEvaluated) {
    REQUIREMENT("WASM-SEQ-027");
    // A directory opens for reading but fails the first read. The fp1 section was never
    // looked for, so the checksum is reported as not evaluated rather than missing.
    static const char* const DIR_NAME = "crc_read_error_dir.wasm";
    (void)Os::FileSystem::removeDirectory(DIR_NAME);
    ASSERT_EQ(Os::FileSystem::createDirectory(DIR_NAME), Os::FileSystem::Status::OP_OK);

    this->sendCmd_LOAD(0, 616, Fw::CmdStringArg(DIR_NAME), Fw::CmdStringArg(""));
    this->dispatchAll();
    (void)Os::FileSystem::removeDirectory(DIR_NAME);

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 616, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_FileOpenError_SIZE(0);
    ASSERT_EVENTS_ModuleChecksumMismatch_SIZE(0);
    ASSERT_EVENTS_ModuleMissingChecksumIgnored_SIZE(0);
    ASSERT_EVENTS_ModuleLoadFailed_SIZE(1);
    ASSERT_EVENTS_ModuleLoadFailed(0, WasmSequencer_Status::ERR_READER_ERROR,
                                   WasmSequencer_ChecksumStatus::CHECKSUM_NOT_EVALUATED);
}

TEST_F(WasmSequencerTester, LoadChecksumMismatchFailsWhenNotRequired) {
    REQUIREMENT("WASM-SEQ-027");
    // REQUIRE_CRC only excuses a missing fp1 section; one that is present is still
    // checked.
    this->paramSet_REQUIRE_CRC(false, Fw::ParamValid::VALID);
    this->component.loadParameters();

    StagedAsset file_asset(*this, "crc_bad_stored.wasm");
    this->sendCmd_LOAD(0, 604, file_asset.file(), Fw::CmdStringArg(""));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 604, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_ModuleChecksumMismatch_SIZE(1);
    ASSERT_EVENTS_ModuleChecksumMismatch(0, ~EMPTY_MODULE_CRC, EMPTY_MODULE_CRC);
    ASSERT_EVENTS_ModuleLoadFailed_SIZE(1);
    ASSERT_EVENTS_ModuleLoadFailed(0, WasmSequencer_Status::OK, WasmSequencer_ChecksumStatus::CHECKSUM_MISMATCH);
    ASSERT_EVENTS_ModuleMissingChecksumIgnored_SIZE(0);
}

TEST_F(WasmSequencerTester, LoadMissingChecksumFailsByDefault) {
    REQUIREMENT("WASM-SEQ-027");
    // REQUIRE_CRC defaults to true: a module without an fp1 section is refused at the
    // header, before the decoder runs.
    StagedAsset file_asset(*this, "crc_missing.wasm");
    this->sendCmd_LOAD(0, 606, file_asset.file(), Fw::CmdStringArg(""));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 606, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_ModuleLoadFailed_SIZE(1);
    // The header check fails the read, which the loader reports as a reader error
    ASSERT_EVENTS_ModuleLoadFailed(0, WasmSequencer_Status::ERR_READER_ERROR,
                                   WasmSequencer_ChecksumStatus::CHECKSUM_MISSING);
    ASSERT_EVENTS_ModuleMissingChecksumIgnored_SIZE(0);
    ASSERT_EVENTS_ModuleChecksumMismatch_SIZE(0);
}

TEST_F(WasmSequencerTester, MissingChecksumAllowedWhenNotRequired) {
    REQUIREMENT("WASM-SEQ-027");
    // With REQUIRE_CRC clear, a module without an fp1 section loads with a warning. The
    // leading bytes read while looking for the section are still handed to the decoder,
    // so the module runs exactly as it would with the header.
    this->paramSet_REQUIRE_CRC(false, Fw::ParamValid::VALID);
    this->component.loadParameters();

    StagedAsset file_asset(*this, "crc_missing.wasm");
    this->sendCmd_RUN(0, 608, file_asset.file(), BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 608, Fw::CmdResponse::OK);
    ASSERT_EVENTS_ModuleMissingChecksumIgnored_SIZE(1);
    ASSERT_EVENTS_ModuleLoadFailed_SIZE(0);
    ASSERT_EVENTS_ModuleChecksumMismatch_SIZE(0);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
}

TEST_F(WasmSequencerTester, LoadChecksumNotFirstSectionIsMissing) {
    REQUIREMENT("WASM-SEQ-027");
    // A correct fp1 section that is not the module's first section is not looked for.
    StagedAsset file_asset(*this, "crc_not_first.wasm");
    this->sendCmd_LOAD(0, 609, file_asset.file(), Fw::CmdStringArg(""));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 609, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_ModuleLoadFailed_SIZE(1);
    ASSERT_EVENTS_ModuleLoadFailed(0, WasmSequencer_Status::ERR_READER_ERROR,
                                   WasmSequencer_ChecksumStatus::CHECKSUM_MISSING);

    // Without REQUIRE_CRC it loads as a module with no checksum: the misplaced fp1 is
    // an ordinary custom section to the decoder.
    this->paramSet_REQUIRE_CRC(false, Fw::ParamValid::VALID);
    this->component.loadParameters();
    this->sendCmd_LOAD(0, 610, file_asset.file(), Fw::CmdStringArg(""));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_CMD_RESPONSE(1, OPCODE_LOAD, 610, Fw::CmdResponse::OK);
    ASSERT_EVENTS_ModuleMissingChecksumIgnored_SIZE(1);
    ASSERT_EVENTS_ModuleChecksumMismatch_SIZE(0);
}

TEST_F(WasmSequencerTester, LoadTruncatedChecksumHeaderFails) {
    REQUIREMENT("WASM-SEQ-027");
    // The file ends one byte into the fp1 header's CRC. A section cut short is no fp1
    // section, so the load is refused for a missing one: no assert, and no CRC taken
    // from the bytes past the end of the file.
    StagedAsset file_asset(*this, "crc_short_header.wasm");
    this->sendCmd_LOAD(0, 613, file_asset.file(), Fw::CmdStringArg(""));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 613, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_ModuleLoadFailed_SIZE(1);
    ASSERT_EVENTS_ModuleLoadFailed(0, WasmSequencer_Status::ERR_READER_ERROR,
                                   WasmSequencer_ChecksumStatus::CHECKSUM_MISSING);
    ASSERT_EVENTS_ModuleChecksumMismatch_SIZE(0);

    // Without REQUIRE_CRC the decoder is handed exactly the bytes read, and runs out of
    // them
    this->paramSet_REQUIRE_CRC(false, Fw::ParamValid::VALID);
    this->component.loadParameters();
    this->sendCmd_LOAD(0, 617, file_asset.file(), Fw::CmdStringArg(""));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_CMD_RESPONSE(1, OPCODE_LOAD, 617, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_ModuleLoadFailed_SIZE(2);
    ASSERT_EVENTS_ModuleLoadFailed(1, WasmSequencer_Status::ERR_EOF,
                                   WasmSequencer_ChecksumStatus::CHECKSUM_MISSING_IGNORED);
    ASSERT_EVENTS_ModuleMissingChecksumIgnored_SIZE(1);
    ASSERT_EVENTS_ModuleChecksumMismatch_SIZE(0);
}

// ----------------------------------------------------------------------
// RUN (nominal completion, start functions, traps)
// ----------------------------------------------------------------------

TEST_F(WasmSequencerTester, RunEmptyNoBlock) {
    REQUIREMENT("WASM-SEQ-007");
    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();

    // NO_BLOCK responds OK once the module loads; the program then runs to
    // completion and lands in READY.
    this->sendCmd_RUN(0, 20, file, NO_BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 20, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, RunEmptyBlock) {
    REQUIREMENT("WASM-SEQ-007");
    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();

    // BLOCK holds the command response until the interpreter finishes.
    this->sendCmd_RUN(0, 21, file, BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 21, Fw::CmdResponse::OK);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, RunStartModule) {
    REQUIREMENT("WASM-SEQ-018");
    // Module with a `start` function that runs at instantiation.
    StagedAsset file_asset(*this, "start.wasm");
    const Fw::String& file = file_asset.file();

    this->sendCmd_RUN(0, 22, file, BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 22, Fw::CmdResponse::OK);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, RunNoMainFailsInvoke) {
    REQUIREMENT("WASM-SEQ-001");
    // Valid module that exports `other` but not `main`.
    StagedAsset file_asset(*this, "no_main.wasm");
    const Fw::String& file = file_asset.file();

    this->sendCmd_RUN(0, 23, file, BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_InvalidModuleEntrypoint_SIZE(1);
    // No `main` export resolves to ERR_NOT_FOUND.
    ASSERT_EVENTS_InvalidModuleEntrypoint(0, 0, WasmSequencer_Status::ERR_NOT_FOUND);
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 23, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, RunMainInvokeFails) {
    REQUIREMENT("WASM-SEQ-018");
    // A module whose `main` declares more locals than fit the guest stack. main
    // has a valid [] -> [] signature so moduleHasValidMain passes, but
    // spacewasm_invoke fails at call setup (StackOverflow), taking the
    // MAIN_INVOKE_CHECK failure branch: reportModuleMainInvokeFailed +
    // EXECUTION_ERROR responses -> IDLE. This is the main-invoke analogue of
    // RunStartOverflowTrapsToIdle.
    StagedAsset file_asset(*this, "main_overflow.wasm");
    const Fw::String& file = file_asset.file();

    this->sendCmd_RUN(0, 40, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_ModuleMainInvokeFailed_SIZE(1);
    // spacewasm_invoke traps at call setup with ERR_STACK_OVERFLOW.
    ASSERT_EVENTS_ModuleMainInvokeFailed(0, WasmSequencer_Status::ERR_STACK_OVERFLOW);
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 40, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, RunMainReturningNonZeroFails) {
    REQUIREMENT("WASM-SEQ-018");
    // main has the [] -> i32 signature (the other form validateModuleMain
    // accepts) and returns a non-zero value (42). A non-zero return value is a
    // sequence failure, reported via SequenceExited carrying the returned code --
    // the same disposition as fprime.exit(code != 0). The run lands back in IDLE.
    StagedAsset file_asset(*this, "main_i32.wasm");
    const Fw::String& file = file_asset.file();

    this->sendCmd_RUN(0, 42, file, BLOCK);
    // The run starts and ends in IDLE, so dispatchUntilControllerState(IDLE) would
    // be a no-op (already there); drain the queue instead.
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(0);
    this->assertSequenceFailureCount(1);
    ASSERT_EVENTS_SequenceExited_SIZE(1);
    ASSERT_EVENTS_SequenceExited(0, 0, WasmSequencer_SequencePhase::MAIN, 42);
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 42, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, RunUnreachableTraps) {
    REQUIREMENT("WASM-SEQ-018");
    StagedAsset file_asset(*this, "unreachable.wasm");
    const Fw::String& file = file_asset.file();

    this->sendCmd_RUN(0, 24, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    this->assertSequenceFailureCount(1);
    this->assertSequenceTrapped(0, 0, WasmSequencer_SequencePhase::MAIN, WasmSequencer_TrapReason::UNREACHABLE);
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 24, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, RunDivZeroTraps) {
    REQUIREMENT("WASM-SEQ-018");
    StagedAsset file_asset(*this, "divzero.wasm");
    const Fw::String& file = file_asset.file();

    this->sendCmd_RUN(0, 25, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    this->assertSequenceFailureCount(1);
    this->assertSequenceTrapped(0, 0, WasmSequencer_SequencePhase::MAIN, WasmSequencer_TrapReason::DIVIDE_BY_ZERO);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, RunExitNonZeroFails) {
    REQUIREMENT("WASM-SEQ-018");
    REQUIREMENT("WASM-SEQ-021");
    // exit.wasm calls fprime_v1.exit(1). A non-zero exit is a program failure,
    // surfaced as a SequenceExited event (not a trap) with an EXECUTION_ERROR.
    StagedAsset file_asset(*this, "exit.wasm");
    const Fw::String& file = file_asset.file();

    this->sendCmd_RUN(0, 26, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    this->assertSequenceFailureCount(1);
    ASSERT_EVENTS_SequenceExited(0, 0, WasmSequencer_SequencePhase::MAIN, 1);
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 26, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);

    // Pin the SequencesFailed increment on the HOST_EXIT (non-zero-exit) branch:
    // assertSequenceFailureCount above only counts the event, not the counter.
    this->flushTelemetry();
    ASSERT_TLM_SequencesFailed(0, static_cast<U64>(1));
    ASSERT_TLM_SequencesCancelled(0, static_cast<U64>(0));
}

TEST_F(WasmSequencerTester, RunPanicFails) {
    REQUIREMENT("WASM-SEQ-018");
    // panic.wasm calls fprime_v1.panic(7). A panic is a program failure, surfaced
    // as a SequencePanic event (not a trap).
    StagedAsset file_asset(*this, "panic.wasm");
    const Fw::String& file = file_asset.file();

    this->sendCmd_RUN(0, 27, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    this->assertSequenceFailureCount(1);
    this->assertSequencePanic(0, 0, WasmSequencer_SequencePhase::MAIN, 7);
    // The panic carries its call stack (main only); a fault is not a SequenceBacktrace
    ASSERT_NE(this->eventHistory_SequencePanic->at(0).pcs[0], 0u);
    for (FwSizeType i = 1; i < WasmSequencer_PcBacktrace::SIZE; i++) {
        ASSERT_EQ(this->eventHistory_SequencePanic->at(0).pcs[i], 0u);
    }
    ASSERT_EVENTS_SequenceBacktrace_SIZE(0);
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 27, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, RunExitZeroSucceeds) {
    REQUIREMENT("WASM-SEQ-018");
    // exit0.wasm calls fprime_v1.exit(0). A zero exit code is a clean success:
    // no trap, no SequenceExited event, and an OK response.
    StagedAsset file_asset(*this, "exit0.wasm");
    const Fw::String& file = file_asset.file();

    this->sendCmd_RUN(0, 29, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    this->assertSequenceFailureCount(0);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 29, Fw::CmdResponse::OK);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, RunStartTrapsToIdle) {
    REQUIREMENT("WASM-SEQ-018");
    REQUIREMENT("WASM-SEQ-021");
    // A module whose `start` function contains `unreachable`. The interpreter
    // begins the start function (runEngine -> RUNNING_START_PENDING_MAIN) and traps
    // while spinning, surfacing as a SequenceTrapped and returning to IDLE with an
    // EXECUTION_ERROR response.
    StagedAsset file_asset(*this, "start_trap.wasm");
    const Fw::String& file = file_asset.file();

    this->sendCmd_RUN(0, 28, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    this->assertSequenceFailureCount(1);
    this->assertSequenceTrapped(0, 0, WasmSequencer_SequencePhase::START, WasmSequencer_TrapReason::UNREACHABLE);
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 28, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);

    // Regression for the SequencesFailed double-count on the RUN-with-start path
    // (RUNNING_START_PENDING_MAIN): the start-phase failure counts exactly once.
    this->flushTelemetry();
    ASSERT_TLM_SequencesFailed(0, static_cast<U64>(1));
    ASSERT_TLM_SequencesCancelled(0, static_cast<U64>(0));
}

TEST_F(WasmSequencerTester, RunStartOverflowTrapsToIdle) {
    REQUIREMENT("WASM-SEQ-018");
    REQUIREMENT("WASM-SEQ-021");
    // A module whose `start` function declares more locals than fit the guest
    // stack. invokeStart's spacewasm_invoke fails at call setup with
    // ERR_STACK_OVERFLOW rather than trapping at run time, exercising the
    // start-invoke failure branch (START_CHECK_PENDING_MAIN -> invokeStart ->
    // START_INVOKE_CHECK_PENDING_CHAIN -> reportModuleStartInvokeFailed).
    // This is distinct from start_trap.wasm, whose start is set up successfully
    // and begins running (runEngine -> RUNNING_START_PENDING_MAIN), only trapping
    // while spinning.
    StagedAsset file_asset(*this, "start_overflow.wasm");
    const Fw::String& file = file_asset.file();

    this->sendCmd_RUN(0, 29, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_ModuleStartInvokeFailed_SIZE(1);
    // invokeStart records the spacewasm_invoke status, which fails at call setup
    // with ERR_STACK_OVERFLOW rather than trapping at run time.
    ASSERT_EVENTS_ModuleStartInvokeFailed(0, WasmSequencer_Status::ERR_STACK_OVERFLOW);
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 29, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);

    // This start-invoke-setup failure counts as one failed sequence (owned by the
    // countSequenceFailure action, since respond_ERROR no longer counts).
    this->flushTelemetry();
    ASSERT_TLM_SequencesFailed(0, static_cast<U64>(1));
    ASSERT_TLM_SequencesCancelled(0, static_cast<U64>(0));
}

// NOTE: the startPause branch (a start function that calls a pausing host
// function -> reportUnsupportedStartPause) is intentionally not covered here.
// It is unreachable with the current host set: start functions are validated as
// []->[], and every pausing fprime_v1 host function takes parameters, so no
// []->[] pausing host start function can be constructed.

// ----------------------------------------------------------------------
// INVOKE
// ----------------------------------------------------------------------

TEST_F(WasmSequencerTester, InvokeAfterLoad) {
    REQUIREMENT("WASM-SEQ-006");
    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();

    // Load (unnamed) then invoke "main" of the unnamed module.
    this->sendCmd_LOAD(0, 30, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);
    ASSERT_EQ(this->controllerState(), ControllerState::READY);

    // Already READY, so pump the queue to completion rather than waiting on a
    // state change (INVOKE of a trivial main returns straight back to READY).
    this->sendCmd_INVOKE(0, 31, Fw::CmdStringArg(""), BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    ASSERT_CMD_RESPONSE(1, OPCODE_INVOKE, 31, Fw::CmdResponse::OK);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, InvokeTrapAfterExitZeroIsNotMisreported) {
    REQUIREMENT("WASM-SEQ-006");
    REQUIREMENT("WASM-SEQ-018");
    // Regression: exit(0) returns the component to READY without resetting the
    // store, leaving the host exit disposition (HOST_EXIT/0) stale. A subsequent
    // invoke that genuinely traps must reset that disposition per-invoke so the
    // trap is reported as a trap, not misread as a clean completion.
    StagedAsset file_asset(*this, "exit0_then_trap.wasm");
    const Fw::String& file = file_asset.file();

    this->sendCmd_LOAD(0, 37, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);
    ASSERT_EQ(this->controllerState(), ControllerState::READY);

    // First invoke: exit(0) -> clean success -> back to READY (store not reset).
    this->sendCmd_INVOKE(0, 38, Fw::CmdStringArg(""), BLOCK);
    this->dispatchAll();
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    ASSERT_CMD_RESPONSE(1, OPCODE_INVOKE, 38, Fw::CmdResponse::OK);

    // Second invoke on the same store: unreachable -> genuine trap. Without the
    // per-invoke reset this would surface as another SequenceSucceeded + OK.
    this->sendCmd_INVOKE(0, 39, Fw::CmdStringArg(""), BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    this->assertSequenceFailureCount(1);
    this->assertSequenceTrapped(0, 0, WasmSequencer_SequencePhase::MAIN, WasmSequencer_TrapReason::UNREACHABLE);
    // Still exactly one success (from the first invoke); the trap did not add one.
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    ASSERT_CMD_RESPONSE(2, OPCODE_INVOKE, 39, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, InvokeNoBlockRespondsImmediately) {
    REQUIREMENT("WASM-SEQ-006");
    REQUIREMENT("WASM-SEQ-007");
    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();

    this->sendCmd_LOAD(0, 35, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    // NO_BLOCK INVOKE responds OK as soon as the module resolves, before the
    // function actually runs (INVOKE_cmdHandler NO_BLOCK path).
    this->sendCmd_INVOKE(0, 36, Fw::CmdStringArg(""), NO_BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_CMD_RESPONSE(1, OPCODE_INVOKE, 36, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, InvokeUnknownModule) {
    REQUIREMENT("WASM-SEQ-006");
    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();

    this->sendCmd_LOAD(0, 32, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    // A module name that was never loaded resolves to not-found.
    this->sendCmd_INVOKE(0, 33, Fw::CmdStringArg("nope"), NO_BLOCK);
    this->dispatchAll();

    ASSERT_EVENTS_ModuleNotFound_SIZE(1);
    ASSERT_EVENTS_ModuleNotFound(0, "nope");
    ASSERT_CMD_RESPONSE(1, OPCODE_INVOKE, 33, Fw::CmdResponse::EXECUTION_ERROR);
    // State is unchanged (still READY).
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, InvokeFromIdleInvalid) {
    REQUIREMENT("WASM-SEQ-006");
    // INVOKE is only valid from READY. From IDLE the controller rejects it as BUSY
    // (ControllerBusy for the COMMAND_INVOKE signal in the IDLE state).
    this->sendCmd_INVOKE(0, 34, Fw::CmdStringArg(""), NO_BLOCK);
    this->dispatchAll();

    ASSERT_EVENTS_ControllerCannotInvoke_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_INVOKE, 34, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

// ----------------------------------------------------------------------
// WAIT
// ----------------------------------------------------------------------

TEST_F(WasmSequencerTester, WaitFromIdleRespondsImmediately) {
    REQUIREMENT("WASM-SEQ-007");
    this->sendCmd_WAIT(0, 40);
    this->dispatchAll();
    ASSERT_CMD_RESPONSE(0, OPCODE_WAIT, 40, Fw::CmdResponse::OK);
    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, WaitFromReadyRespondsImmediately) {
    REQUIREMENT("WASM-SEQ-007");
    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 41, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    this->sendCmd_WAIT(0, 42);
    this->dispatchAll();
    ASSERT_CMD_RESPONSE(1, OPCODE_WAIT, 42, Fw::CmdResponse::OK);
    // WAIT from READY responds immediately without changing state.
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, WaitDuringLoadRespondsOnLoadComplete) {
    REQUIREMENT("WASM-SEQ-007");
    // A WAIT that queues while a LOAD is in flight must be answered when the load settles to
    // READY, so a second sequence engine can synchronize on the staged module being ready.
    // respond_block_OK is the LOAD's settle-to-READY action on both LOAD paths (directly from
    // LOAD_START_CHECK when the module has no start, or from LOAD_RUNNING_START once the start
    // function finishes), and it drains m_waiting. start.wasm has a start function, so this
    // LOAD parks in LOAD_RUNNING_START running it -- a busy state in which a WAIT queues
    // rather than answering immediately.
    StagedAsset file_asset(*this, "start.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 60, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::LOAD_RUNNING_START);
    ASSERT_EQ(this->controllerState(), ControllerState::LOAD_RUNNING_START);

    // Controller is busy (RUNNING_START), so WAIT queues into m_waiting.
    this->sendCmd_WAIT(0, 61);

    // The start function finishes and the load settles to READY, which must answer both the
    // NO_BLOCK LOAD and the queued WAIT with OK.
    this->dispatchUntilControllerState(ControllerState::READY);
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 60, Fw::CmdResponse::OK);
    ASSERT_CMD_RESPONSE(1, OPCODE_WAIT, 61, Fw::CmdResponse::OK);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

// ----------------------------------------------------------------------
// Invalid-state command rejections
// ----------------------------------------------------------------------

TEST_F(WasmSequencerTester, ContinueFromIdleInvalid) {
    REQUIREMENT("WASM-SEQ-009");
    this->sendCmd_CONTINUE(0, 50);
    this->dispatchAll();
    ASSERT_EVENTS_SequenceNotRunning_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_CONTINUE, 50, Fw::CmdResponse::EXECUTION_ERROR);
    // The rejected command leaves the component in IDLE.
    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, PauseFromIdleInvalid) {
    REQUIREMENT("WASM-SEQ-009");
    this->sendCmd_PAUSE(0, 51);
    this->dispatchAll();
    ASSERT_EVENTS_SequenceNotRunning_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_PAUSE, 51, Fw::CmdResponse::EXECUTION_ERROR);
    // The rejected command leaves the component in IDLE.
    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

// ----------------------------------------------------------------------
// Static mapping helpers (direct unit tests)
// ----------------------------------------------------------------------

TEST_F(WasmSequencerTester, MapTrapReasonAllCases) {
    REQUIREMENT("WASM-SEQ-020");
    using TR = WasmSequencer_TrapReason;
    ASSERT_EQ(mapTrapReason(SPACEWASM_TRAP_UNREACHABLE), TR::UNREACHABLE);
    ASSERT_EQ(mapTrapReason(SPACEWASM_TRAP_HOST), TR::HOST);
    ASSERT_EQ(mapTrapReason(SPACEWASM_TRAP_DIVIDE_BY_ZERO), TR::DIVIDE_BY_ZERO);
    ASSERT_EQ(mapTrapReason(SPACEWASM_TRAP_INVALID_TABLE_INDEX), TR::INVALID_TABLE_INDEX);
    ASSERT_EQ(mapTrapReason(SPACEWASM_TRAP_INVALID_TABLE_FUNCTION_TYPE), TR::INVALID_TABLE_FUNCTION_TYPE);
    ASSERT_EQ(mapTrapReason(SPACEWASM_TRAP_UNINITIALIZED_TABLE_ELEMENT), TR::UNINITIALIZED_TABLE_ELEMENT);
    ASSERT_EQ(mapTrapReason(SPACEWASM_TRAP_GLOBAL_GET_FAILED), TR::GLOBAL_GET_FAILED);
    ASSERT_EQ(mapTrapReason(SPACEWASM_TRAP_GLOBAL_SET_FAILED), TR::GLOBAL_SET_FAILED);
    ASSERT_EQ(mapTrapReason(SPACEWASM_TRAP_OUT_OF_MEMORY), TR::OUT_OF_MEMORY);
    ASSERT_EQ(mapTrapReason(SPACEWASM_TRAP_MEMORY_REF_NOT_UNIQUE), TR::MEMORY_REF_NOT_UNIQUE);
    ASSERT_EQ(mapTrapReason(SPACEWASM_TRAP_MEMORY_OUT_OF_BOUNDS), TR::MEMORY_OUT_OF_BOUNDS);
    ASSERT_EQ(mapTrapReason(SPACEWASM_TRAP_STACK_OVERFLOW), TR::STACK_OVERFLOW);
    ASSERT_EQ(mapTrapReason(SPACEWASM_TRAP_UNREPRESENTABLE_RESULT), TR::UNREPRESENTABLE_RESULT);
    ASSERT_EQ(mapTrapReason(SPACEWASM_TRAP_INTEGER_OVERFLOW), TR::INTEGER_OVERFLOW);
    ASSERT_EQ(mapTrapReason(SPACEWASM_TRAP_BAD_CONVERSION_TO_INTEGER), TR::BAD_CONVERSION_TO_INTEGER);
    // Anything unmapped (e.g. TRAP_NONE) falls through to HOST.
    ASSERT_EQ(mapTrapReason(SPACEWASM_TRAP_NONE), TR::HOST);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

// ----------------------------------------------------------------------
// Host functions: EVENT
// ----------------------------------------------------------------------

TEST_F(WasmSequencerTester, EventActivityHi) {
    REQUIREMENT("WASM-SEQ-014");
    StagedAsset file_asset(*this, "event.wasm");
    const Fw::String& file = file_asset.file();

    this->sendCmd_RUN(0, 60, file, BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_LogActivityHi_SIZE(1);
    ASSERT_EVENTS_LogActivityHi(0, "hello wasm");
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, EventAllSeverities) {
    REQUIREMENT("WASM-SEQ-014");
    REQUIREMENT("WASM-SEQ-019");
    StagedAsset file_asset(*this, "event_all_sev.wasm");
    const Fw::String& file = file_asset.file();

    this->sendCmd_RUN(0, 61, file, BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    // The fixture emits severities 1..7. FATAL (1) and COMMAND (4) are forbidden
    // for guest programs, so each is reported via HostFunctionInvalidSeverity
    // (carrying the raw id and the guest message) instead of a Log* event. The
    // remaining five map to their matching guest-severity events. Every emitted
    // event carries the fixture's "sev" message, so assert the payload too.
    ASSERT_EVENTS_LogWarningHi_SIZE(1);
    ASSERT_EVENTS_LogWarningHi(0, "sev");
    ASSERT_EVENTS_LogWarningLo_SIZE(1);
    ASSERT_EVENTS_LogWarningLo(0, "sev");
    ASSERT_EVENTS_LogActivityHi_SIZE(1);
    ASSERT_EVENTS_LogActivityHi(0, "sev");
    ASSERT_EVENTS_LogActivityLo_SIZE(1);
    ASSERT_EVENTS_LogActivityLo(0, "sev");
    ASSERT_EVENTS_LogDiagnostic_SIZE(1);
    ASSERT_EVENTS_LogDiagnostic(0, "sev");
    // FATAL (1) and COMMAND (4) rejected, message preserved.
    ASSERT_EVENTS_HostFunctionInvalidSeverity_SIZE(2);
    ASSERT_EVENTS_HostFunctionInvalidSeverity(0, Fw::LogSeverity::FATAL, "sev");
    ASSERT_EVENTS_HostFunctionInvalidSeverity(1, Fw::LogSeverity::COMMAND, "sev");
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, EventMessageTruncatedToMax) {
    REQUIREMENT("WASM-SEQ-014");
    REQUIREMENT("WASM-SEQ-019");
    // The guest passes a 250-byte message length; the host clamps it to
    // FW_LOG_STRING_MAX_SIZE (200) before reading (wasmEvent len clamp). The
    // emitted event string is exactly 200 'A' characters.
    StagedAsset file_asset(*this, "event_toobig.wasm");
    const Fw::String& file = file_asset.file();

    this->sendCmd_RUN(0, 63, file, BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_LogActivityHi_SIZE(1);

    // The host reads at most FW_LOG_STRING_MAX_SIZE (200) bytes; the LogActivityHi
    // event string arg further caps at its declared `string size 128`. So the
    // observed message is 128 'A' characters -- all identical, so truncation at
    // either bound yields the same run of 'A's, confirming the clamp fired.
    const std::string expected(128, 'A');
    ASSERT_EVENTS_LogActivityHi(0, expected.c_str());
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, EventBadSeverityReported) {
    REQUIREMENT("WASM-SEQ-019");
    StagedAsset file_asset(*this, "event_bad_sev.wasm");
    const Fw::String& file = file_asset.file();

    this->sendCmd_RUN(0, 62, file, BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);

    // The guest requested severity id 99, which is not a valid Fw::LogSeverity.
    // Rather than trap, the host reports it (with the guest message) and lets the
    // guest continue, so the sequence runs to completion.
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_HostFunctionInvalidSeverity_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidSeverity(0, 99, "x");
    this->assertSequenceFailureCount(0);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

// ----------------------------------------------------------------------
// Host functions: TELEMETRY
// ----------------------------------------------------------------------

TEST_F(WasmSequencerTester, TelemetryRead) {
    REQUIREMENT("WASM-SEQ-012");
    REQUIREMENT("WASM-SEQ-026");
    U8 raw[4] = {0x11, 0x22, 0x33, 0x44};
    this->nextTlmValue = Fw::TlmBuffer(raw, sizeof raw);
    this->nextTlmTime = Fw::Time(1000, 2000);
    this->nextTlmId = 42;

    this->paramSet_READ_BACKTRACE_ENABLED(true, Fw::ParamValid::VALID);
    this->component.loadParameters();  // refresh the component's cached parameter value

    StagedAsset file_asset(*this, "tlm.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 70, file, BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_from_getTlmChan_SIZE(1);
    ASSERT_EQ(this->fromPortHistory_getTlmChan->at(0).id, static_cast<FwChanIdType>(42));
    this->assertSequenceFailureCount(0);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    ASSERT_FROM_PORT_HISTORY_SIZE(1);
    // The read reports its calling frame (main only)
    ASSERT_EVENTS_SequenceBacktrace_SIZE(1);
    ASSERT_EQ(this->eventHistory_SequenceBacktrace->at(0).hostFunction, WasmSequencer_HostFunction::TELEMETRY);
    ASSERT_EQ(this->eventHistory_SequenceBacktrace->at(0).depth, 1u);
    ASSERT_NE(this->eventHistory_SequenceBacktrace->at(0).pcs[0], 0u);
    for (FwSizeType i = 1; i < WasmSequencer_PcBacktrace::SIZE; i++) {
        ASSERT_EQ(this->eventHistory_SequenceBacktrace->at(0).pcs[i], 0u);
    }
}

TEST_F(WasmSequencerTester, TelemetryReadPortNotConnectedTraps) {
    REQUIREMENT("WASM-SEQ-019");
    // getTlmChan is a plain (not-required) output port. With it disconnected, tlm()
    // must not invoke the generated invoker (which would FW_ASSERT); instead it logs
    // HostFunctionInvalidPort(TELEMETRY) and traps the sequence.
    this->disconnectGetTlmChan(0);

    StagedAsset file_asset(*this, "tlm.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 74, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_HostFunctionInvalidPort_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidPort(0, WasmSequencer_HostFunction::TELEMETRY, 0, 0);
    this->assertSequenceFailureCount(1);
    // The port was never invoked.
    ASSERT_from_getTlmChan_SIZE(0);
}

TEST_F(WasmSequencerTester, ParameterReadPortNotConnectedTraps) {
    REQUIREMENT("WASM-SEQ-019");
    // getParam disconnected: prm() logs HostFunctionInvalidPort(PARAMETER) and traps.
    this->disconnectGetParam(0);

    StagedAsset file_asset(*this, "prm.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 75, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_HostFunctionInvalidPort_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidPort(0, WasmSequencer_HostFunction::PARAMETER, 0, 0);
    this->assertSequenceFailureCount(1);
    ASSERT_from_getParam_SIZE(0);
}

TEST_F(WasmSequencerTester, TelemetryReadIdNegativeTraps) {
    REQUIREMENT("WASM-SEQ-019");
    // A negative channel id cannot fit FwChanIdType (unsigned); tlm() must reject it
    // with HostFunctionInvalidId instead of truncating/aliasing another channel.
    StagedAsset file_asset(*this, "tlm_badid_negative.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 77, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_HostFunctionInvalidId_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidId(0, WasmSequencer_HostFunction::TELEMETRY, -1);
    this->assertSequenceFailureCount(1);
    // The port was never invoked: the id is rejected before dispatch.
    ASSERT_from_getTlmChan_SIZE(0);
}

TEST_F(WasmSequencerTester, TelemetryReadIdTooLargeTraps) {
    REQUIREMENT("WASM-SEQ-019");
    // A channel id one past FwChanIdType's (U32) range must be rejected with
    // HostFunctionInvalidId rather than silently wrapping to alias id 0.
    StagedAsset file_asset(*this, "tlm_badid_toolarge.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 78, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_HostFunctionInvalidId_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidId(0, WasmSequencer_HostFunction::TELEMETRY, static_cast<I64>(0x100000000LL));
    this->assertSequenceFailureCount(1);
    ASSERT_from_getTlmChan_SIZE(0);
}

TEST_F(WasmSequencerTester, ParameterReadIdNegativeTraps) {
    REQUIREMENT("WASM-SEQ-019");
    // A negative parameter id cannot fit FwPrmIdType (unsigned); prm() must reject it
    // with HostFunctionInvalidId instead of truncating/aliasing another parameter.
    StagedAsset file_asset(*this, "prm_badid_negative.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 79, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_HostFunctionInvalidId_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidId(0, WasmSequencer_HostFunction::PARAMETER, -1);
    this->assertSequenceFailureCount(1);
    ASSERT_from_getParam_SIZE(0);
}

TEST_F(WasmSequencerTester, ParameterReadIdTooLargeTraps) {
    REQUIREMENT("WASM-SEQ-019");
    // A parameter id one past FwPrmIdType's (U32) range must be rejected with
    // HostFunctionInvalidId rather than silently wrapping to alias id 0.
    StagedAsset file_asset(*this, "prm_badid_toolarge.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 80, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_HostFunctionInvalidId_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidId(0, WasmSequencer_HostFunction::PARAMETER, static_cast<I64>(0x100000000LL));
    this->assertSequenceFailureCount(1);
    ASSERT_from_getParam_SIZE(0);
}

TEST_F(WasmSequencerTester, CommandPortNotConnectedTraps) {
    REQUIREMENT("WASM-SEQ-019");
    // cmdOut disconnected: cmd() logs HostFunctionInvalidPort(COMMAND) and traps.
    this->disconnectCmdOut(0);

    StagedAsset file_asset(*this, "cmd.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 76, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_HostFunctionInvalidPort_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidPort(0, WasmSequencer_HostFunction::COMMAND, 0, 0);
    this->assertSequenceFailureCount(1);
    ASSERT_from_cmdOut_SIZE(0);
}

TEST_F(WasmSequencerTester, TelemetryReadValueMismatchTraps) {
    REQUIREMENT("WASM-SEQ-012");
    U8 raw[4] = {0xDE, 0xAD, 0xBE, 0xEF};
    this->nextTlmValue = Fw::TlmBuffer(raw, sizeof raw);
    this->nextTlmTime = Fw::Time(1000, 2000);
    this->nextTlmId = 42;

    StagedAsset file_asset(*this, "tlm.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 73, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_from_getTlmChan_SIZE(1);
    ASSERT_EQ(this->fromPortHistory_getTlmChan->at(0).id, static_cast<FwChanIdType>(42));
    this->assertSequenceFailureCount(1);
    this->assertSequenceTrapped(0, 0, WasmSequencer_SequencePhase::MAIN, WasmSequencer_TrapReason::UNREACHABLE);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(0);
    ASSERT_FROM_PORT_HISTORY_SIZE(1);
}

TEST_F(WasmSequencerTester, TelemetryBadTimeSizeTraps) {
    REQUIREMENT("WASM-SEQ-019");
    StagedAsset file_asset(*this, "tlm_badtime.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 71, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    // A time_size of 8 < Fw::Time::SERIALIZED_SIZE cannot hold the serialized time and
    // is rejected as too small; the reported valueSize is the required serialized size.
    ASSERT_EVENTS_BufferTooSmall_SIZE(1);
    ASSERT_EVENTS_BufferTooSmall(0, WasmSequencer_HostFunction::TELEMETRY, 8, Fw::Time::SERIALIZED_SIZE);
    this->assertSequenceFailureCount(1);
    this->assertSequenceTrapped(0, 0, WasmSequencer_SequencePhase::MAIN, WasmSequencer_TrapReason::HOST);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, TelemetryBadTimeSizeTooLargeTraps) {
    REQUIREMENT("WASM-SEQ-019");
    StagedAsset file_asset(*this, "tlm_bigtime.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 74, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    // A time_size of 16 > Fw::Time::SERIALIZED_SIZE must match exactly and is
    // rejected as too large; the reported maxSize is the required serialized size.
    ASSERT_EVENTS_BufferTooLarge_SIZE(1);
    ASSERT_EVENTS_BufferTooLarge(0, WasmSequencer_HostFunction::TELEMETRY, 16, Fw::Time::SERIALIZED_SIZE);
    this->assertSequenceFailureCount(1);
    this->assertSequenceTrapped(0, 0, WasmSequencer_SequencePhase::MAIN, WasmSequencer_TrapReason::HOST);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, TelemetryOversizedRequestWritesOnlyValueBytes) {
    REQUIREMENT("WASM-SEQ-012");
    REQUIREMENT("WASM-SEQ-019");
    U8 raw[4] = {0x11, 0x22, 0x33, 0x44};
    this->nextTlmValue = Fw::TlmBuffer(raw, sizeof raw);
    this->nextTlmTime = Fw::Time(1000, 2000);
    this->nextTlmId = 42;

    StagedAsset file_asset(*this, "tlm_largebuf.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 72, file, BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_from_getTlmChan_SIZE(1);
    ASSERT_EQ(this->fromPortHistory_getTlmChan->at(0).id, static_cast<FwChanIdType>(42));
    this->assertSequenceFailureCount(0);
    ASSERT_EVENTS_BufferTooLarge_SIZE(0);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    ASSERT_FROM_PORT_HISTORY_SIZE(1);
}

TEST_F(WasmSequencerTester, TelemetryUndersizedRequestFails) {
    REQUIREMENT("WASM-SEQ-019");
    // A value_size (2) smaller than the actual serialized value (4) is rejected at
    // dispatch with BufferTooSmall; nothing is written into guest memory.
    U8 raw[4] = {0x11, 0x22, 0x33, 0x44};
    this->nextTlmValue = Fw::TlmBuffer(raw, sizeof raw);
    this->nextTlmTime = Fw::Time(1000, 2000);
    this->nextTlmId = 42;

    StagedAsset file_asset(*this, "tlm_toosmall.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 74, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_from_getTlmChan_SIZE(1);
    ASSERT_EQ(this->fromPortHistory_getTlmChan->at(0).id, static_cast<FwChanIdType>(42));
    ASSERT_EVENTS_BufferTooSmall_SIZE(1);
    // value_size 2 smaller than the 4-byte serialized value.
    ASSERT_EVENTS_BufferTooSmall(0, WasmSequencer_HostFunction::TELEMETRY, 2, static_cast<U32>(sizeof raw));
    this->assertSequenceFailureCount(1);
    ASSERT_FROM_PORT_HISTORY_SIZE(1);
}

TEST_F(WasmSequencerTester, ReadBacktraceDisabledByDefault) {
    REQUIREMENT("WASM-SEQ-026");
    // READ_BACKTRACE_ENABLED defaults to false: reads succeed but report no call stack
    U8 tlmRaw[4] = {0x11, 0x22, 0x33, 0x44};
    this->nextTlmValue = Fw::TlmBuffer(tlmRaw, sizeof tlmRaw);
    this->nextTlmId = 42;
    U8 prmRaw[4] = {0xAA, 0xBB, 0xCC, 0xDD};
    this->nextPrmValue = Fw::ParamBuffer(prmRaw, sizeof prmRaw);
    this->nextPrmId = 7;

    StagedAsset tlm_asset(*this, "tlm.wasm");
    this->sendCmd_RUN(0, 71, tlm_asset.file(), BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);
    StagedAsset prm_asset(*this, "prm.wasm");
    this->sendCmd_RUN(0, 81, prm_asset.file(), BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_from_getTlmChan_SIZE(1);
    ASSERT_from_getParam_SIZE(1);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(2);
    ASSERT_EVENTS_SequenceBacktrace_SIZE(0);
}

// ----------------------------------------------------------------------
// Host functions: PARAMETER
// ----------------------------------------------------------------------

TEST_F(WasmSequencerTester, ParameterRead) {
    REQUIREMENT("WASM-SEQ-012");
    REQUIREMENT("WASM-SEQ-026");
    U8 raw[4] = {0xAA, 0xBB, 0xCC, 0xDD};
    this->nextPrmValue = Fw::ParamBuffer(raw, sizeof raw);
    this->nextPrmId = 7;

    this->paramSet_READ_BACKTRACE_ENABLED(true, Fw::ParamValid::VALID);
    this->component.loadParameters();  // refresh the component's cached parameter value

    StagedAsset file_asset(*this, "prm.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 80, file, BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_from_getParam_SIZE(1);
    ASSERT_EQ(this->fromPortHistory_getParam->at(0).id, static_cast<FwPrmIdType>(7));
    this->assertSequenceFailureCount(0);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    ASSERT_FROM_PORT_HISTORY_SIZE(1);
    // The read reports its calling frame (main only)
    ASSERT_EVENTS_SequenceBacktrace_SIZE(1);
    ASSERT_EQ(this->eventHistory_SequenceBacktrace->at(0).hostFunction, WasmSequencer_HostFunction::PARAMETER);
    ASSERT_EQ(this->eventHistory_SequenceBacktrace->at(0).depth, 1u);
    ASSERT_NE(this->eventHistory_SequenceBacktrace->at(0).pcs[0], 0u);
    for (FwSizeType i = 1; i < WasmSequencer_PcBacktrace::SIZE; i++) {
        ASSERT_EQ(this->eventHistory_SequenceBacktrace->at(0).pcs[i], 0u);
    }
}

TEST_F(WasmSequencerTester, ParameterReadValueMismatchTraps) {
    REQUIREMENT("WASM-SEQ-012");
    U8 raw[4] = {0x00, 0x11, 0x22, 0x33};
    this->nextPrmValue = Fw::ParamBuffer(raw, sizeof raw);
    this->nextPrmId = 7;

    StagedAsset file_asset(*this, "prm.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 82, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_from_getParam_SIZE(1);
    ASSERT_EQ(this->fromPortHistory_getParam->at(0).id, static_cast<FwPrmIdType>(7));
    this->assertSequenceFailureCount(1);
    this->assertSequenceTrapped(0, 0, WasmSequencer_SequencePhase::MAIN, WasmSequencer_TrapReason::UNREACHABLE);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(0);
    ASSERT_FROM_PORT_HISTORY_SIZE(1);
}

TEST_F(WasmSequencerTester, ParameterOversizedRequestWritesOnlyValueBytes) {
    REQUIREMENT("WASM-SEQ-012");
    REQUIREMENT("WASM-SEQ-019");
    // Mirror of TelemetryOversizedRequestWritesOnlyValueBytes: an oversized len (64)
    // for a 4-byte value writes only the real value bytes. prm_toobig poisons the byte
    // past the value and traps unless it survives, so success proves no stack leak.
    U8 raw[4] = {0xAA, 0xBB, 0xCC, 0xDD};
    this->nextPrmValue = Fw::ParamBuffer(raw, sizeof raw);
    this->nextPrmId = 7;

    StagedAsset file_asset(*this, "prm_largebuf.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 81, file, BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_from_getParam_SIZE(1);
    ASSERT_EQ(this->fromPortHistory_getParam->at(0).id, static_cast<FwPrmIdType>(7));
    this->assertSequenceFailureCount(0);
    ASSERT_EVENTS_BufferTooLarge_SIZE(0);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    ASSERT_FROM_PORT_HISTORY_SIZE(1);
}

TEST_F(WasmSequencerTester, ParameterUndersizedRequestFails) {
    REQUIREMENT("WASM-SEQ-019");
    // A len (2) smaller than the actual serialized value (4) is rejected at dispatch
    // with BufferTooSmall; nothing is written into guest memory.
    U8 raw[4] = {0xAA, 0xBB, 0xCC, 0xDD};
    this->nextPrmValue = Fw::ParamBuffer(raw, sizeof raw);
    this->nextPrmId = 7;

    StagedAsset file_asset(*this, "prm_toosmall.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 83, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_from_getParam_SIZE(1);
    ASSERT_EQ(this->fromPortHistory_getParam->at(0).id, static_cast<FwPrmIdType>(7));
    ASSERT_EVENTS_BufferTooSmall_SIZE(1);
    ASSERT_EVENTS_BufferTooSmall(0, WasmSequencer_HostFunction::PARAMETER, 2, static_cast<U32>(sizeof raw));
    this->assertSequenceFailureCount(1);
    ASSERT_FROM_PORT_HISTORY_SIZE(1);
}

// ----------------------------------------------------------------------
// Host functions: ARGS (deprecated no-op)
// ----------------------------------------------------------------------

TEST_F(WasmSequencerTester, ArgsAlwaysReportsZeroBytes) {
    REQUIREMENT("WASM-SEQ-005");
    // The sequencer does not pass arguments to a sequence. The `args` import is retained
    // only so guests built against the old header keep linking, and it must behave as a
    // strict no-op: args_deprecated.wasm poisons the destination byte, calls args() with an
    // ample 64-byte buffer, and traps (UNREACHABLE) unless the returned count is 0 AND the
    // poison byte is untouched. A clean SequenceSucceeded therefore proves the host neither
    // reported bytes nor wrote any into guest memory.
    StagedAsset file_asset(*this, "args_deprecated.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 202, file, BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    this->assertSequenceFailureCount(0);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

// ----------------------------------------------------------------------
// Time host function (fprime.time)
// ----------------------------------------------------------------------

TEST_F(WasmSequencerTester, TimeRead) {
    REQUIREMENT("WASM-SEQ-012");
    // The guest calls time(0, SERIALIZED_SIZE) into a valid buffer. The host
    // getTime()s the injected test time, serializes it into guest memory, and
    // resumes. A clean SequenceSucceeded proves the TIME host function round trip.
    this->setTestTime(Fw::Time(1000, 2000));

    StagedAsset file_asset(*this, "time.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 210, file, BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    this->assertSequenceFailureCount(0);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, TimeBadPointerFails) {
    REQUIREMENT("WASM-SEQ-019");
    // The guest requests a valid time_size but points time() at an out-of-bounds
    // address. The size guards pass; the service block's mem_write then fails ->
    // HostFunctionInvalidPointer(TIME) -> SequenceTrapped.
    StagedAsset file_asset(*this, "time_badptr.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 211, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_HostFunctionInvalidPointer_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidPointer(0, WasmSequencer_HostFunction::TIME,
                                             WasmSequencer_Status::ERR_MEM_OUT_OF_BOUNDS);
    this->assertSequenceFailureCount(1);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, TimeBadSizeTraps) {
    REQUIREMENT("WASM-SEQ-019");
    // The guest requests a time_size of 8 < Fw::Time::SERIALIZED_SIZE (11), which
    // cannot hold the serialized time. wasmTime rejects it up front with
    // BufferTooSmall(TIME, 8, 11) -> TRAP (HOST trap reason); nothing is written.
    StagedAsset file_asset(*this, "time_toosmall.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 212, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_BufferTooSmall_SIZE(1);
    ASSERT_EVENTS_BufferTooSmall(0, WasmSequencer_HostFunction::TIME, 8, Fw::Time::SERIALIZED_SIZE);
    this->assertSequenceFailureCount(1);
    this->assertSequenceTrapped(0, 0, WasmSequencer_SequencePhase::MAIN, WasmSequencer_TrapReason::HOST);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, TimeBadSizeTooLargeTraps) {
    REQUIREMENT("WASM-SEQ-019");
    // The guest requests a time_size of 16 > Fw::Time::SERIALIZED_SIZE (11), which
    // must match exactly. wasmTime rejects it up front with
    // BufferTooLarge(TIME, 16, 11) -> TRAP (HOST trap reason); nothing is written.
    StagedAsset file_asset(*this, "time_toobig.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 213, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_BufferTooLarge_SIZE(1);
    ASSERT_EVENTS_BufferTooLarge(0, WasmSequencer_HostFunction::TIME, 16, Fw::Time::SERIALIZED_SIZE);
    this->assertSequenceFailureCount(1);
    this->assertSequenceTrapped(0, 0, WasmSequencer_SequencePhase::MAIN, WasmSequencer_TrapReason::HOST);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

// ----------------------------------------------------------------------
// Telemetry channels (populated by the counters, flushed via writeTelemetry)
// ----------------------------------------------------------------------

TEST_F(WasmSequencerTester, TelemetryInitialDefaults) {
    REQUIREMENT("WASM-SEQ-020");
    REQUIREMENT("WASM-SEQ-021");
    // A fresh component reports zeroed counters, IDLE state, no trap, empty name.
    this->flushTelemetry();

    ASSERT_TLM_ControllerState(0, ControllerState::IDLE);
    ASSERT_TLM_SequencesSucceeded(0, static_cast<U64>(0));
    ASSERT_TLM_SequencesFailed(0, static_cast<U64>(0));
    ASSERT_TLM_SequencesCancelled(0, static_cast<U64>(0));
    ASSERT_TLM_CommandsDispatched(0, static_cast<U64>(0));
    ASSERT_TLM_CommandsFailed(0, static_cast<U64>(0));
    ASSERT_TLM_LastTrapReason(0, WasmSequencer_TrapReason::NONE);
    ASSERT_TLM_SeqName(0, "");

    // All channels are `update on change`: flushing again without any state change
    // must emit nothing the second time.
    this->clearHistory();
    this->flushTelemetry();
    ASSERT_TLM_ControllerState_SIZE(0);
    ASSERT_TLM_InterpreterState_SIZE(0);
    ASSERT_TLM_SequencesSucceeded_SIZE(0);
    ASSERT_TLM_CommandsDispatched_SIZE(0);
    ASSERT_TLM_LastTrapReason_SIZE(0);
    ASSERT_TLM_SeqName_SIZE(0);
}

TEST_F(WasmSequencerTester, TelemetryInterpreterStateReflectsEngine) {
    REQUIREMENT("WASM-SEQ-020");
    // The InterpreterState channel must report the *interpreter* state machine's
    // state, which is distinct from ControllerState. Guard against a copy-paste
    // transpose (writing controller_getState() into the InterpreterState channel, or
    // vice versa) by asserting both at a moment they necessarily differ: mid-run the
    // controller is RUNNING_MAIN while the interpreter is RUNNING_SPINNING.
    this->paramSet_INSTRUCTION_FUEL(static_cast<FwSizeType>(10), Fw::ParamValid::VALID);

    StagedAsset file_asset(*this, "loop.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 310, file, NO_BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_SPINNING);

    this->flushTelemetry();
    ASSERT_TLM_ControllerState(0, ControllerState::RUNNING_MAIN);
    ASSERT_TLM_InterpreterState(0, InterpreterState::RUNNING_SPINNING);

    // Clean up the still-running sequence.
    this->sendCmd_CANCEL(0, 311);
    this->dispatchUntilControllerState(ControllerState::IDLE);
}

TEST_F(WasmSequencerTester, TelemetrySuccessCountAndName) {
    REQUIREMENT("WASM-SEQ-020");
    REQUIREMENT("WASM-SEQ-021");
    // A completed RUN increments SequencesSucceeded, leaves the component READY, and
    // records the sequence name as the filename stem (empty.wasm -> "empty").
    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 300, file, BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);

    this->flushTelemetry();

    ASSERT_TLM_ControllerState(0, ControllerState::READY);
    ASSERT_TLM_SequencesSucceeded(0, static_cast<U64>(1));
    ASSERT_TLM_SequencesFailed(0, static_cast<U64>(0));
    ASSERT_TLM_SequencesCancelled(0, static_cast<U64>(0));
    ASSERT_TLM_LastTrapReason(0, WasmSequencer_TrapReason::NONE);
    ASSERT_TLM_SeqName(0, "empty");

    // SequenceStarting fires exactly once per RUN and carries the started module's
    // index (module 0 here) and its SeqName.
    ASSERT_EVENTS_SequenceStarting_SIZE(1);
    ASSERT_EVENTS_SequenceStarting(0, 0, "empty");
}

TEST_F(WasmSequencerTester, TelemetrySuccessCountAccumulates) {
    REQUIREMENT("WASM-SEQ-021");
    // Counters are cumulative across sequences: two successful runs -> 2.
    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 301, file, BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);

    // The second RUN starts from READY, so drain the queue rather than waiting for a
    // state change that has effectively already happened.
    this->sendCmd_RUN(0, 302, file, BLOCK);
    this->dispatchAll();
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(2);

    this->flushTelemetry();

    ASSERT_TLM_SequencesSucceeded(0, static_cast<U64>(2));
    ASSERT_TLM_SequencesFailed(0, static_cast<U64>(0));
}

TEST_F(WasmSequencerTester, TelemetryLoadNameRecordsModuleName) {
    REQUIREMENT("WASM-SEQ-020");
    // LOAD records the user-provided module name verbatim (not the filename).
    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 303, file, Fw::CmdStringArg("mod"));
    this->dispatchUntilControllerState(ControllerState::READY);

    this->flushTelemetry();

    ASSERT_TLM_SeqName(0, "mod");
}

TEST_F(WasmSequencerTester, InvokeStartsUnderInvokedModuleName) {
    REQUIREMENT("WASM-SEQ-020");
    // Two modules in the store: INVOKE names the one that runs, in SequenceStarting
    // and SeqName, rather than whichever was loaded last.
    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 310, file, Fw::CmdStringArg("first"));
    this->dispatchUntilControllerState(ControllerState::READY);
    this->sendCmd_LOAD(0, 311, file, Fw::CmdStringArg("second"));
    this->dispatchAll();

    this->sendCmd_INVOKE(0, 312, Fw::CmdStringArg("first"), BLOCK);
    this->dispatchAll();

    ASSERT_EVENTS_SequenceStarting_SIZE(1);
    ASSERT_EVENTS_SequenceStarting(0, 0, "first");
    this->flushTelemetry();
    ASSERT_TLM_SeqName(0, "first");
}

TEST_F(WasmSequencerTester, InvokeUnnamedStartsUnderItsFileName) {
    REQUIREMENT("WASM-SEQ-020");
    // An unnamed module keeps its file name after a later named load, and after a
    // named INVOKE, rather than reporting whichever name was recorded last.
    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 320, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);
    this->sendCmd_LOAD(0, 321, file, Fw::CmdStringArg("lib"));
    this->dispatchAll();

    this->sendCmd_INVOKE(0, 322, Fw::CmdStringArg(""), BLOCK);
    this->dispatchAll();
    this->sendCmd_INVOKE(0, 323, Fw::CmdStringArg("lib"), BLOCK);
    this->dispatchAll();
    this->sendCmd_INVOKE(0, 324, Fw::CmdStringArg(""), BLOCK);
    this->dispatchAll();

    ASSERT_EVENTS_SequenceStarting_SIZE(3);
    ASSERT_EVENTS_SequenceStarting(0, 0, "empty");
    ASSERT_EVENTS_SequenceStarting(1, 1, "lib");
    ASSERT_EVENTS_SequenceStarting(2, 0, "empty");
    this->flushTelemetry();
    ASSERT_TLM_SeqName(0, "empty");
}

TEST_F(WasmSequencerTester, TelemetryFailedCount) {
    REQUIREMENT("WASM-SEQ-021");
    // A no-main module fails to invoke -> SequencesFailed increments, others stay 0.
    StagedAsset file_asset(*this, "no_main.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 304, file, BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);

    this->flushTelemetry();

    ASSERT_TLM_SequencesFailed(0, static_cast<U64>(1));
    ASSERT_TLM_SequencesSucceeded(0, static_cast<U64>(0));
    ASSERT_TLM_LastTrapReason(0, WasmSequencer_TrapReason::NONE);
}

TEST_F(WasmSequencerTester, TelemetryTrapRecordsReasonAndFails) {
    REQUIREMENT("WASM-SEQ-020");
    REQUIREMENT("WASM-SEQ-021");
    // A trap records LastTrapReason and counts as a failed sequence.
    StagedAsset file_asset(*this, "unreachable.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 305, file, BLOCK);
    this->dispatchAll();

    this->flushTelemetry();

    ASSERT_TLM_ControllerState(0, ControllerState::IDLE);
    ASSERT_TLM_SequencesFailed(0, static_cast<U64>(1));
    ASSERT_TLM_SequencesSucceeded(0, static_cast<U64>(0));
    ASSERT_TLM_LastTrapReason(0, WasmSequencer_TrapReason::UNREACHABLE);
}

TEST_F(WasmSequencerTester, LastTrapReasonClearedAcrossSequences) {
    REQUIREMENT("WASM-SEQ-020");
    // LastTrapReason must reflect only the current sequence. A trap records UNREACHABLE;
    // a subsequent clean run must reset it to NONE (clearExitStatus at RUNNING entry),
    // so stale trap telemetry never leaks from a prior sequence into a later one.
    StagedAsset trap_asset(*this, "unreachable.wasm");
    this->sendCmd_RUN(0, 600, trap_asset.file(), BLOCK);
    this->dispatchAll();
    this->flushTelemetry();
    ASSERT_TLM_LastTrapReason(0, WasmSequencer_TrapReason::UNREACHABLE);

    // A later successful run clears the recorded trap reason.
    StagedAsset ok_asset(*this, "empty.wasm");
    this->sendCmd_RUN(0, 601, ok_asset.file(), BLOCK);
    this->dispatchAll();
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    this->flushTelemetry();
    ASSERT_TLM_LastTrapReason(0, WasmSequencer_TrapReason::NONE);
}

TEST_F(WasmSequencerTester, LastHostFunctionClearedAcrossSequences) {
    REQUIREMENT("WASM-SEQ-018");
    // lastHostFunction (reported in SequenceHostFailure) must reflect only the current
    // sequence. Sequence A fails inside the COMMAND host function, leaving
    // lastHostFunction = COMMAND. Sequence B then fails via an unexpected reply while
    // spinning -- it awaited no host function, so it must report NONE, not the stale
    // COMMAND. clearExitStatus resets lastHostFunction at RUNNING entry.
    {
        StagedAsset bad(*this, "cmd_badptr.wasm");
        this->sendCmd_RUN(0, 610, bad.file(), BLOCK);
        this->dispatchAll();
        this->assertSequenceHostFailure(0, 0, WasmSequencer_SequencePhase::MAIN, WasmSequencer_ExitReason::HOST_FAILURE,
                                        WasmSequencer_HostFunction::COMMAND);
    }
    this->clearHistory();

    this->paramSet_INSTRUCTION_FUEL(static_cast<FwSizeType>(10), Fw::ParamValid::VALID);
    StagedAsset loopmod(*this, "loop.wasm");
    this->sendCmd_RUN(0, 611, loopmod.file(), NO_BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_SPINNING);
    this->invoke_to_cmdResponseIn(0, 0, this->currentCmdUid(), Fw::CmdResponse::OK);
    this->dispatchUntilControllerState(ControllerState::IDLE);
    this->assertSequenceHostFailure(0, 0, WasmSequencer_SequencePhase::MAIN, WasmSequencer_ExitReason::UNEXPECTED_REPLY,
                                    WasmSequencer_HostFunction::NONE);
}

TEST_F(WasmSequencerTester, TelemetryCancelledCount) {
    REQUIREMENT("WASM-SEQ-010");
    REQUIREMENT("WASM-SEQ-021");
    this->paramSet_INSTRUCTION_FUEL(static_cast<FwSizeType>(10), Fw::ParamValid::VALID);

    StagedAsset file_asset(*this, "loop.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 306, file, NO_BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_SPINNING);
    this->sendCmd_CANCEL(0, 307);
    this->dispatchUntilControllerState(ControllerState::IDLE);

    this->flushTelemetry();

    ASSERT_TLM_SequencesCancelled(0, static_cast<U64>(1));
    ASSERT_TLM_SequencesSucceeded(0, static_cast<U64>(0));
    ASSERT_TLM_SequencesFailed(0, static_cast<U64>(0));
}

TEST_F(WasmSequencerTester, TelemetryCommandsDispatchedAndFailed) {
    REQUIREMENT("WASM-SEQ-013");
    REQUIREMENT("WASM-SEQ-021");
    // cmd.wasm dispatches one command out cmdOut; feeding a non-OK response bumps
    // CommandsFailed while CommandsDispatched counts the dispatch.
    StagedAsset file_asset(*this, "cmd.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 308, file, BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_AWAITING_RESPONSE_WAITING);

    this->invoke_to_cmdResponseIn(0, 0, this->lastCmdContext(), Fw::CmdResponse::EXECUTION_ERROR);
    this->dispatchUntilControllerState(ControllerState::READY);

    this->flushTelemetry();

    ASSERT_TLM_CommandsDispatched(0, static_cast<U64>(1));
    ASSERT_TLM_CommandsFailed(0, static_cast<U64>(1));
    // The guest still ran to completion after the failed command response.
    ASSERT_TLM_SequencesSucceeded(0, static_cast<U64>(1));
}

TEST_F(WasmSequencerTester, TelemetryCommandOkDoesNotCountFailed) {
    REQUIREMENT("WASM-SEQ-013");
    REQUIREMENT("WASM-SEQ-021");
    // An OK command response dispatches but does not increment CommandsFailed.
    StagedAsset file_asset(*this, "cmd.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 309, file, BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_AWAITING_RESPONSE_WAITING);

    this->invoke_to_cmdResponseIn(0, 0, this->lastCmdContext(), Fw::CmdResponse::OK);
    this->dispatchUntilControllerState(ControllerState::READY);

    this->flushTelemetry();

    ASSERT_TLM_CommandsDispatched(0, static_cast<U64>(1));
    ASSERT_TLM_CommandsFailed(0, static_cast<U64>(0));
}

// ----------------------------------------------------------------------
// Host functions: COMMAND (byte-fidelity of guest bytes -> cmdOut ComBuffer)
// ----------------------------------------------------------------------

TEST_F(WasmSequencerTester, CommandByteFidelityAndResume) {
    REQUIREMENT("WASM-SEQ-013");
    StagedAsset file_asset(*this, "cmd.wasm");
    const Fw::String& file = file_asset.file();

    // RUN pauses when the guest calls cmd, dispatches the command out cmdOut,
    // and parks in AWAITING_RESPONSE until we feed a cmdResponseIn.
    this->sendCmd_RUN(0, 90, file, BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_AWAITING_RESPONSE_WAITING);
    ASSERT_EQ(this->interpreterState(), InterpreterState::RUNNING_AWAITING_RESPONSE_WAITING);
    ASSERT_EQ(this->getPendingHostFunctionKind(), WasmSequencer_HostFunction::COMMAND);

    // The ComBuffer is a packet descriptor (FW_PACKET_COMMAND) followed by the
    // exact 8 guest bytes.
    ASSERT_from_cmdOut_SIZE(1);
    const Fw::ComBuffer& out = this->fromPortHistory_cmdOut->at(0).data;

    const U8 expectedPattern[8] = {0xde, 0xad, 0xbe, 0xef, 0x01, 0x02, 0x03, 0x04};
    const FwSizeType descSize = static_cast<FwSizeType>(sizeof(FwPacketDescriptorType));
    ASSERT_EQ(out.getSize(), descSize + sizeof expectedPattern);

    const U8* bytes = out.getBuffAddr();
    // Descriptor prefix is FW_PACKET_COMMAND (0), big-endian.
    for (FwSizeType i = 0; i < descSize; i++) {
        ASSERT_EQ(bytes[i], 0);
    }
    // The guest payload round-trips verbatim.
    for (FwSizeType i = 0; i < sizeof expectedPattern; i++) {
        ASSERT_EQ(bytes[descSize + i], expectedPattern[i]) << "payload byte " << i;
    }

    // Feed the command response; the interpreter resumes and finishes.
    this->invoke_to_cmdResponseIn(0, 0, this->lastCmdContext(), Fw::CmdResponse::OK);
    this->dispatchUntilControllerState(ControllerState::READY);
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    ASSERT_FROM_PORT_HISTORY_SIZE(1);
}

TEST_F(WasmSequencerTester, CommandTooBigTraps) {
    REQUIREMENT("WASM-SEQ-019");
    StagedAsset file_asset(*this, "cmd_toobig.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 91, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_BufferTooLarge_SIZE(1);
    // len 600 + packet descriptor > FW_COM_BUFFER_MAX_SIZE; the reported maxSize
    // is the payload budget after reserving the descriptor prefix.
    ASSERT_EVENTS_BufferTooLarge(0, WasmSequencer_HostFunction::COMMAND, 600,
                                 FW_COM_BUFFER_MAX_SIZE - sizeof(FwPacketDescriptorType));
    this->assertSequenceFailureCount(1);
    this->assertSequenceTrapped(0, 0, WasmSequencer_SequencePhase::MAIN, WasmSequencer_TrapReason::HOST);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, UnexpectedCmdResponseFromIdle) {
    REQUIREMENT("WASM-SEQ-013");
    // A cmdResponseIn while not awaiting a response is "unexpected". From IDLE
    // the state machine raises stmtUnexpected; it must not crash.
    this->invoke_to_cmdResponseIn(0, 0, 0, Fw::CmdResponse::OK);
    this->dispatchAll();
    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

// ----------------------------------------------------------------------
// Host-function invalid-pointer error paths (guest passes an OOB pointer)
// ----------------------------------------------------------------------

TEST_F(WasmSequencerTester, CommandBadPointerFails) {
    REQUIREMENT("WASM-SEQ-019");
    // cmd() with an out-of-bounds buffer pointer: spacewasm_mem_read fails ->
    // HostFunctionInvalidPointer(COMMAND) -> stmtFailure -> IDLE.
    StagedAsset file_asset(*this, "cmd_badptr.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 92, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_HostFunctionInvalidPointer_SIZE(1);
    // The OOB buffer read fails with ERR_MEM_OUT_OF_BOUNDS in the COMMAND path.
    ASSERT_EVENTS_HostFunctionInvalidPointer(0, WasmSequencer_HostFunction::COMMAND,
                                             WasmSequencer_Status::ERR_MEM_OUT_OF_BOUNDS);
    this->assertSequenceFailureCount(1);
    // The guest-memory read failure aborts the sequence as a HOST_FAILURE, naming the
    // COMMAND host function (pins the HOST_FAILURE exit-reason and its payload).
    this->assertSequenceHostFailure(0, 0, WasmSequencer_SequencePhase::MAIN, WasmSequencer_ExitReason::HOST_FAILURE,
                                    WasmSequencer_HostFunction::COMMAND);
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 92, Fw::CmdResponse::EXECUTION_ERROR);
    // No command was actually dispatched.
    ASSERT_from_cmdOut_SIZE(0);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, EventBadPointerFails) {
    REQUIREMENT("WASM-SEQ-019");
    StagedAsset file_asset(*this, "event_badptr.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 93, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_HostFunctionInvalidPointer_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidPointer(0, WasmSequencer_HostFunction::EVENT,
                                             WasmSequencer_Status::ERR_MEM_OUT_OF_BOUNDS);
    this->assertSequenceFailureCount(1);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, ParameterBadPointerFails) {
    REQUIREMENT("WASM-SEQ-019");
    U8 raw[4] = {0xAA, 0xBB, 0xCC, 0xDD};
    this->nextPrmValue = Fw::ParamBuffer(raw, sizeof raw);
    this->nextPrmId = 7;

    StagedAsset file_asset(*this, "prm_badptr.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 94, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    // getParam was queried, but writing the value into guest memory failed.
    ASSERT_from_getParam_SIZE(1);
    ASSERT_EQ(this->fromPortHistory_getParam->at(0).id, static_cast<FwPrmIdType>(7));
    ASSERT_EVENTS_HostFunctionInvalidPointer_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidPointer(0, WasmSequencer_HostFunction::PARAMETER,
                                             WasmSequencer_Status::ERR_MEM_OUT_OF_BOUNDS);
    this->assertSequenceFailureCount(1);
    ASSERT_FROM_PORT_HISTORY_SIZE(1);
}

TEST_F(WasmSequencerTester, TelemetryBadTimePointerFails) {
    REQUIREMENT("WASM-SEQ-019");
    // The time write (first mem_write) fails on an OOB time pointer.
    U8 raw[4] = {0x11, 0x22, 0x33, 0x44};
    this->nextTlmValue = Fw::TlmBuffer(raw, sizeof raw);
    this->nextTlmTime = Fw::Time(1000, 2000);
    this->nextTlmId = 42;

    StagedAsset file_asset(*this, "tlm_badtimeptr.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 95, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_from_getTlmChan_SIZE(1);
    ASSERT_EQ(this->fromPortHistory_getTlmChan->at(0).id, static_cast<FwChanIdType>(42));
    ASSERT_EVENTS_HostFunctionInvalidPointer_SIZE(1);
    // The time (first) mem_write fails on the OOB pointer in the TELEMETRY path.
    ASSERT_EVENTS_HostFunctionInvalidPointer(0, WasmSequencer_HostFunction::TELEMETRY,
                                             WasmSequencer_Status::ERR_MEM_OUT_OF_BOUNDS);
    this->assertSequenceFailureCount(1);
    ASSERT_FROM_PORT_HISTORY_SIZE(1);
}

TEST_F(WasmSequencerTester, TelemetryBadValuePointerFails) {
    REQUIREMENT("WASM-SEQ-012");
    REQUIREMENT("WASM-SEQ-019");
    // The time write succeeds but the value write (second mem_write) fails on an
    // OOB value pointer.
    U8 raw[4] = {0x11, 0x22, 0x33, 0x44};
    this->nextTlmValue = Fw::TlmBuffer(raw, sizeof raw);
    this->nextTlmTime = Fw::Time(1000, 2000);
    this->nextTlmId = 42;

    StagedAsset file_asset(*this, "tlm_badvalptr.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 96, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_from_getTlmChan_SIZE(1);
    ASSERT_EQ(this->fromPortHistory_getTlmChan->at(0).id, static_cast<FwChanIdType>(42));
    ASSERT_EVENTS_HostFunctionInvalidPointer_SIZE(1);
    // The value (second) mem_write fails on the OOB pointer in the TELEMETRY path.
    ASSERT_EVENTS_HostFunctionInvalidPointer(0, WasmSequencer_HostFunction::TELEMETRY,
                                             WasmSequencer_Status::ERR_MEM_OUT_OF_BOUNDS);
    this->assertSequenceFailureCount(1);
    ASSERT_FROM_PORT_HISTORY_SIZE(1);
}

// ----------------------------------------------------------------------
// Sleep host functions + checkTimers wake path
// ----------------------------------------------------------------------

TEST_F(WasmSequencerTester, RelativeSleepWakes) {
    REQUIREMENT("WASM-SEQ-015");
    StagedAsset file_asset(*this, "rsleep.wasm");
    const Fw::String& file = file_asset.file();

    // Start at t=0. rsleep asks for a 1s relative timer.
    this->setTestTime(Fw::Time(0, 0));
    this->sendCmd_RUN(0, 100, file, BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_AWAITING_RESPONSE_SLEEPING);

    ASSERT_EQ(this->interpreterState(), InterpreterState::RUNNING_AWAITING_RESPONSE_SLEEPING);
    ASSERT_TRUE(this->hasPendingTimer());

    // A checkTimers tick before the deadline does not wake it.
    this->setTestTime(Fw::Time(0, 500000));
    this->invoke_to_checkTimers(0, 0);
    this->dispatchAll();
    ASSERT_EQ(this->interpreterState(), InterpreterState::RUNNING_AWAITING_RESPONSE_SLEEPING);

    // Past the deadline, the timer fires and the interpreter resumes/finishes.
    this->setTestTime(Fw::Time(2, 0));
    this->invoke_to_checkTimers(0, 0);
    this->dispatchUntilControllerState(ControllerState::READY);
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, RelativeSleepDeadlineOverflowDoesNotWakeEarly) {
    REQUIREMENT("WASM-SEQ-015");
    // Regression for the relative-sleep deadline overflow: a duration whose whole-seconds
    // part is U32_MAX passes the wasmRsleep gate but, added to a non-zero current time,
    // overflows the U32 seconds field of Fw::Time. The deadline must saturate to the far
    // future instead of wrapping into the past, so the guest stays asleep.
    StagedAsset file_asset(*this, "rsleep_near_max.wasm");
    const Fw::String& file = file_asset.file();

    // Non-zero epoch so now + U32_MAX overflows the U32 seconds field.
    this->setTestTime(Fw::Time(10, 0));
    this->sendCmd_RUN(0, 104, file, BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_AWAITING_RESPONSE_SLEEPING);
    ASSERT_EQ(this->interpreterState(), InterpreterState::RUNNING_AWAITING_RESPONSE_SLEEPING);
    ASSERT_TRUE(this->hasPendingTimer());
    // The gate must NOT have rejected this sleep; it passes in isolation.
    ASSERT_EVENTS_SleepDurationTooLarge_SIZE(0);

    // A checkTimers tick far in the future but well below U32_MAX seconds must NOT wake the
    // guest. Pre-fix, the wrapped deadline (~9 s) is in the past, so the guest would resume
    // here and the sequence would finish.
    this->setTestTime(Fw::Time(1000000, 0));
    this->invoke_to_checkTimers(0, 0);
    this->dispatchAll();
    ASSERT_EQ(this->interpreterState(), InterpreterState::RUNNING_AWAITING_RESPONSE_SLEEPING);
    ASSERT_TRUE(this->hasPendingTimer());
}

TEST_F(WasmSequencerTester, AbsoluteSleepWakes) {
    REQUIREMENT("WASM-SEQ-015");
    StagedAsset file_asset(*this, "asleep.wasm");
    const Fw::String& file = file_asset.file();

    this->setTestTime(Fw::Time(0, 0));
    this->sendCmd_RUN(0, 101, file, BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_AWAITING_RESPONSE_SLEEPING);
    ASSERT_TRUE(this->hasPendingTimer());

    // asleep target is 10s from epoch.
    this->setTestTime(Fw::Time(20, 0));
    this->invoke_to_checkTimers(0, 0);
    this->dispatchUntilControllerState(ControllerState::READY);
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, SleepTimeBaseMismatchFails) {
    REQUIREMENT("WASM-SEQ-015");
    StagedAsset file_asset(*this, "rsleep.wasm");
    const Fw::String& file = file_asset.file();

    // Set the timer using a specific time base.
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 0, 0, 0));
    this->sendCmd_RUN(0, 102, file, BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_AWAITING_RESPONSE_SLEEPING);
    ASSERT_TRUE(this->hasPendingTimer());

    // Change the time base: comparison becomes INCOMPARABLE -> timeOpFailed.
    this->setTestTime(Fw::Time(TimeBase::TB_SC_TIME, 0, 5, 0));
    this->invoke_to_checkTimers(0, 0);
    this->dispatchUntilControllerState(ControllerState::IDLE);

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    this->assertSequenceFailureCount(1);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, SleepDurationOverflowFails) {
    REQUIREMENT("WASM-SEQ-019");
    // A guest sleep whose whole-seconds part (micros / 1e6) overflows the U32
    // seconds field of Fw::Time is rejected up front by wasmRsleep with
    // SleepDurationTooLarge -> TRAP (HOST trap reason), rather than silently
    // truncating the timer. The sequence fails to IDLE.
    StagedAsset file_asset(*this, "sleep_overflow.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 103, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_SleepDurationTooLarge_SIZE(1);
    ASSERT_EVENTS_SleepDurationTooLarge(0, WasmSequencer_HostFunction::RSLEEP, static_cast<U64>(0x7FFFFFFFFFFFFFFFULL));
    this->assertSequenceFailureCount(1);
    this->assertSequenceTrapped(0, 0, WasmSequencer_SequencePhase::MAIN, WasmSequencer_TrapReason::HOST);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, AbsoluteSleepDurationOverflowFails) {
    REQUIREMENT("WASM-SEQ-019");
    // Absolute-sleep analogue of SleepDurationOverflowFails: an asleep() whose
    // whole-seconds part (micros / 1e6) overflows the U32 seconds field of Fw::Time
    // is rejected by wasmAsleep with SleepDurationTooLarge(ASLEEP) -> TRAP; the
    // sequence fails to IDLE. (Exercises the ASLEEP guard distinct from the RSLEEP one.)
    StagedAsset file_asset(*this, "asleep_overflow.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 104, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_SleepDurationTooLarge_SIZE(1);
    ASSERT_EVENTS_SleepDurationTooLarge(0, WasmSequencer_HostFunction::ASLEEP, static_cast<U64>(0x7FFFFFFFFFFFFFFFULL));
    this->assertSequenceFailureCount(1);
    this->assertSequenceTrapped(0, 0, WasmSequencer_SequencePhase::MAIN, WasmSequencer_TrapReason::HOST);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

// ----------------------------------------------------------------------
// PAUSE / CONTINUE / CANCEL across the run state machine (loop.wasm)
// ----------------------------------------------------------------------

TEST_F(WasmSequencerTester, PauseThenContinueCompletes) {
    REQUIREMENT("WASM-SEQ-009");
    // Tiny fuel makes the busy-loop span many OUT_OF_FUEL cycles so PAUSE can
    // land between host-function dispatches deterministically.
    this->paramSet_INSTRUCTION_FUEL(static_cast<FwSizeType>(10), Fw::ParamValid::VALID);

    StagedAsset file_asset(*this, "loop.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 110, file, NO_BLOCK);
    // Advance into the running loop.
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_SPINNING);

    // Request a pause; the machine pauses before the next spin.
    this->sendCmd_PAUSE(0, 111);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_PAUSED);
    ASSERT_EQ(this->interpreterState(), InterpreterState::RUNNING_PAUSED);
    ASSERT_EVENTS_SequencePaused_SIZE(1);

    // Continue: it resumes spinning and eventually finishes.
    this->sendCmd_CONTINUE(0, 112);
    this->dispatchUntilControllerState(ControllerState::READY);
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    // CONTINUE from PAUSED answers OK (RUN OK index 0, PAUSE OK index 1, CONTINUE index 2).
    ASSERT_CMD_RESPONSE(2, OPCODE_CONTINUE, 112, Fw::CmdResponse::OK);
    // Value-assert the success event's module index (not just its presence).
    ASSERT_EVENTS_SequenceSucceeded(0, 0);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, CancelWhileSpinning) {
    REQUIREMENT("WASM-SEQ-008");
    REQUIREMENT("WASM-SEQ-010");
    this->paramSet_INSTRUCTION_FUEL(static_cast<FwSizeType>(10), Fw::ParamValid::VALID);

    StagedAsset file_asset(*this, "loop.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 120, file, NO_BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_SPINNING);

    // CANCEL is synchronous (responds OK immediately) and returns to IDLE.
    this->sendCmd_CANCEL(0, 121);
    this->dispatchUntilControllerState(ControllerState::IDLE);

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    // Value-assert the cancel event's module index and phase (cancelled while in main).
    ASSERT_EVENTS_SequenceCancelled(0, 0, WasmSequencer_SequencePhase::MAIN);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, CancelWhilePaused) {
    REQUIREMENT("WASM-SEQ-010");
    this->paramSet_INSTRUCTION_FUEL(static_cast<FwSizeType>(10), Fw::ParamValid::VALID);

    StagedAsset file_asset(*this, "loop.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 122, file, NO_BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_SPINNING);

    this->sendCmd_PAUSE(0, 123);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_PAUSED);

    this->sendCmd_CANCEL(0, 124);
    this->dispatchUntilControllerState(ControllerState::IDLE);
    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_SequenceCancelled_SIZE(1);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, CancelWhileAwaitingResponse) {
    REQUIREMENT("WASM-SEQ-010");
    StagedAsset file_asset(*this, "cmd.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 125, file, BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_AWAITING_RESPONSE_WAITING);

    // CANCEL from AWAITING_RESPONSE clears the pending host function and returns
    // to IDLE.
    this->sendCmd_CANCEL(0, 126);
    this->dispatchUntilControllerState(ControllerState::IDLE);
    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_SequenceCancelled_SIZE(1);
    ASSERT_EQ(this->getPendingHostFunctionKind(), WasmSequencer_HostFunction::NONE);
    ASSERT_FROM_PORT_HISTORY_SIZE(1);
}

TEST_F(WasmSequencerTester, CancelFromReadyReturnsIdle) {
    REQUIREMENT("WASM-SEQ-010");
    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 130, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    this->sendCmd_CANCEL(0, 131);
    this->dispatchUntilControllerState(ControllerState::IDLE);
    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, CancelFromIdleStaysIdle) {
    REQUIREMENT("WASM-SEQ-003");
    REQUIREMENT("WASM-SEQ-010");
    // CANCEL from IDLE is a self-transition back to IDLE (cmd_CANCEL IDLE branch): it
    // re-enters IDLE (resetStore) without emitting a cancellation and does not crash.
    this->sendCmd_CANCEL(0, 132);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_SequenceCancelled_SIZE(0);
    // Re-entering IDLE reallocated the store; the diagnostic event reports the
    // configured module capacity. (The construction-time store allocation from
    // configure() is cleared from the history by the tester ctor, so the single
    // event asserted here is the one produced by this CANCEL's store reset.)
    ASSERT_EVENTS_StoreAllocationSucceeded_SIZE(1);
    ASSERT_EVENTS_StoreAllocationSucceeded(0, static_cast<U16>(this->standardConfig().maxGuestModules));
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, CancelCommandFromIdleRespondsOk) {
    REQUIREMENT("WASM-SEQ-010");
    // The CANCEL command is answered by the interpreter state machine (signal cmdCancel -> action
    // cmdReplyOK). From IDLE, cmdCancel replies OK without leaving IDLE. This guards that the operator
    // receives a response for CANCEL (a dropped/unhandled signal would hang the command).
    this->sendCmd_CANCEL(0, 400);
    this->dispatchAll();

    ASSERT_EQ(this->interpreterState(), InterpreterState::IDLE);
    ASSERT_CMD_RESPONSE_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_CANCEL, 400, Fw::CmdResponse::OK);
}

TEST_F(WasmSequencerTester, CancelCommandWhileRunningRespondsOk) {
    REQUIREMENT("WASM-SEQ-010");
    // From RUNNING, the interpreter cmdCancel transition sets the CANCEL exit reason, replies OK via
    // cmdReplyOK, and returns to IDLE. Asserts the operator's CANCEL is acknowledged with OK, in
    // addition to the sequence emitting a cancellation.
    this->paramSet_INSTRUCTION_FUEL(static_cast<FwSizeType>(10), Fw::ParamValid::VALID);
    StagedAsset file_asset(*this, "loop.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 401, file, NO_BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_SPINNING);

    this->sendCmd_CANCEL(0, 402);
    this->dispatchUntilControllerState(ControllerState::IDLE);

    ASSERT_EQ(this->interpreterState(), InterpreterState::IDLE);
    // RUN(NO_BLOCK) already replied OK at start (index 0); CANCEL replies OK via cmdReplyOK (index 1).
    ASSERT_CMD_RESPONSE_SIZE(2);
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 401, Fw::CmdResponse::OK);
    ASSERT_CMD_RESPONSE(1, OPCODE_CANCEL, 402, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SequenceCancelled_SIZE(1);
}

// ----------------------------------------------------------------------
// CANCEL during the load/start window (before the engine runs)
//
// A CANCEL that lands while the controller is still loading/resolving (engine
// not yet RUNNING) used to be dropped by both state machines while the operator
// still received OK, and the sequence ran anyway. The deferred-cancel latch now
// records such a cancel and honors it at the next decision point: the sequence
// does not run, the pending request is answered EXECUTION_ERROR, and CANCEL's OK
// becomes truthful. Ordering note: enqueuing the request and CANCEL back-to-back
// makes the FIFO record the cancel before the queued loadSucceeded/invoked, so
// the divert fires deterministically.
// ----------------------------------------------------------------------

TEST_F(WasmSequencerTester, RunCancelledDuringLoadDiverts) {
    REQUIREMENT("WASM-SEQ-010");
    REQUIREMENT("WASM-SEQ-021");
    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();

    // RUN is async (a queued command); CANCEL is sync (its handler runs immediately).
    // Dispatch the RUN command first so the `run` signal is queued and the controller
    // begins loading; the CANCEL then latches while the controller is LOADING_TO_RUN,
    // ahead of the queued loadSucceeded, so the post-load cancel-check diverts.
    this->sendCmd_RUN(0, 140, file, BLOCK);
    this->dispatchOne();
    this->sendCmd_CANCEL(0, 141);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    // CANCEL replies OK immediately; the RUN is answered EXECUTION_ERROR at the divert.
    ASSERT_CMD_RESPONSE(0, OPCODE_CANCEL, 141, Fw::CmdResponse::OK);
    ASSERT_CMD_RESPONSE(1, OPCODE_RUN, 140, Fw::CmdResponse::EXECUTION_ERROR);
    // The sequence never began executing.
    ASSERT_EVENTS_SequenceStarting_SIZE(0);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(0);
    this->flushTelemetry();
    ASSERT_TLM_SequencesCancelled(0, static_cast<U64>(1));
    ASSERT_TLM_SequencesFailed(0, static_cast<U64>(0));
    ASSERT_TLM_SequencesSucceeded(0, static_cast<U64>(0));
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, LoadCancelledDuringLoadDiverts) {
    REQUIREMENT("WASM-SEQ-010");
    REQUIREMENT("WASM-SEQ-021");
    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();

    this->sendCmd_LOAD(0, 142, file, Fw::CmdStringArg(""));
    this->dispatchOne();  // dispatch async LOAD so the load signal is queued before sync CANCEL
    this->sendCmd_CANCEL(0, 143);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_CMD_RESPONSE(0, OPCODE_CANCEL, 143, Fw::CmdResponse::OK);
    ASSERT_CMD_RESPONSE(1, OPCODE_LOAD, 142, Fw::CmdResponse::EXECUTION_ERROR);
    this->flushTelemetry();
    ASSERT_TLM_SequencesCancelled(0, static_cast<U64>(1));
    ASSERT_TLM_SequencesFailed(0, static_cast<U64>(0));
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, InvokeCancelledDuringInvokingDiverts) {
    REQUIREMENT("WASM-SEQ-010");
    REQUIREMENT("WASM-SEQ-021");
    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();

    // Load a module so INVOKE has something to resolve, landing in READY.
    this->sendCmd_LOAD(0, 144, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    // INVOKE then CANCEL back-to-back: the cancel is latched in INVOKING and honored
    // at the post-resolve cancel-check, before main runs.
    this->sendCmd_INVOKE(0, 145, Fw::CmdStringArg(""), BLOCK);
    this->dispatchOne();  // dispatch async INVOKE so the invoke signal is queued before sync CANCEL
    this->sendCmd_CANCEL(0, 146);
    this->dispatchUntilControllerState(ControllerState::IDLE);

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 144, Fw::CmdResponse::OK);
    ASSERT_CMD_RESPONSE(1, OPCODE_CANCEL, 146, Fw::CmdResponse::OK);
    ASSERT_CMD_RESPONSE(2, OPCODE_INVOKE, 145, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EVENTS_SequenceStarting_SIZE(0);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(0);
    this->flushTelemetry();
    ASSERT_TLM_SequencesCancelled(0, static_cast<U64>(1));
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, RunWithStartCancelledInStartMainGapDiverts) {
    REQUIREMENT("WASM-SEQ-010");
    REQUIREMENT("WASM-SEQ-021");
    // start.wasm has both a start function and a main. A CANCEL latched after the
    // start finishes but before main is invoked (the interpreter-idle start->main gap)
    // must prevent main from running. Regression guard for the RUNNING_START_PENDING_MAIN
    // cancel-check.
    StagedAsset file_asset(*this, "start.wasm");
    const Fw::String& file = file_asset.file();

    this->sendCmd_RUN(0, 147, file, BLOCK);
    // Controller waits in RUNNING_START_PENDING_MAIN; drive the interpreter to spin the
    // start (entry `entered` still queued), then run that spin so the (empty) start
    // finishes -- interpreterFinished is now queued and the interpreter is about to
    // return to IDLE. A cancel injected here is dropped by the idle interpreter, so the
    // RUNNING_START_PENDING_MAIN latch + START_MAIN_CANCEL_CHECK is the only thing that
    // can keep main from running.
    this->dispatchUntilControllerState(ControllerState::RUNNING_START_PENDING_MAIN);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_SPINNING);
    this->dispatchOne();  // run the start spin -> interpreterFinished queued

    this->sendCmd_CANCEL(0, 148);
    this->dispatchUntilControllerState(ControllerState::IDLE);

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_CMD_RESPONSE(0, OPCODE_CANCEL, 148, Fw::CmdResponse::OK);
    ASSERT_CMD_RESPONSE(1, OPCODE_RUN, 147, Fw::CmdResponse::EXECUTION_ERROR);
    // main never started or completed.
    ASSERT_EVENTS_SequenceStarting_SIZE(0);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(0);
    this->flushTelemetry();
    ASSERT_TLM_SequencesCancelled(0, static_cast<U64>(1));
    ASSERT_TLM_SequencesSucceeded(0, static_cast<U64>(0));
    // A cancel during the start->main window is counted as cancelled only, never failed.
    ASSERT_TLM_SequencesFailed(0, static_cast<U64>(0));
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, CancelAfterEngineRunningCountsOnce) {
    REQUIREMENT("WASM-SEQ-010");
    REQUIREMENT("WASM-SEQ-021");
    // A CANCEL after the engine is already RUNNING is handled by the interpreter path
    // (not the load-window latch); it must still count exactly once.
    this->paramSet_INSTRUCTION_FUEL(static_cast<FwSizeType>(10), Fw::ParamValid::VALID);

    StagedAsset file_asset(*this, "loop.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 149, file, NO_BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_SPINNING);

    this->sendCmd_CANCEL(0, 150);
    this->dispatchUntilControllerState(ControllerState::IDLE);

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_SequenceCancelled_SIZE(1);
    this->flushTelemetry();
    ASSERT_TLM_SequencesCancelled(0, static_cast<U64>(1));
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, CancelLatchDoesNotLeak) {
    REQUIREMENT("WASM-SEQ-010");
    REQUIREMENT("WASM-SEQ-021");
    // After a divert, the cancel latch is cleared by the next attempt: a subsequent
    // RUN of a good module runs to success rather than being spuriously diverted.
    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();

    // First: divert a RUN during load.
    this->sendCmd_RUN(0, 151, file, BLOCK);
    this->dispatchOne();  // dispatch async RUN before the sync CANCEL so the cancel latches while loading
    this->sendCmd_CANCEL(0, 152);
    this->dispatchAll();
    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_CMD_RESPONSE(0, OPCODE_CANCEL, 152, Fw::CmdResponse::OK);
    ASSERT_CMD_RESPONSE(1, OPCODE_RUN, 151, Fw::CmdResponse::EXECUTION_ERROR);

    // Second: a fresh RUN with no cancel must run to completion.
    this->sendCmd_RUN(0, 153, file, BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_CMD_RESPONSE(2, OPCODE_RUN, 153, Fw::CmdResponse::OK);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);

    this->flushTelemetry();
    ASSERT_TLM_SequencesCancelled(0, static_cast<U64>(1));  // only the first attempt
    ASSERT_TLM_SequencesSucceeded(0, static_cast<U64>(1));  // the second attempt
}

TEST_F(WasmSequencerTester, SeqCancelInDuringLoadDiverts) {
    REQUIREMENT("WASM-SEQ-010");
    REQUIREMENT("WASM-SEQ-021");
    // The seqCancelIn port latches a cancel during load like the CANCEL command. A
    // port-sourced RUN cancelled before it runs emits no cmdResponse and no seqStartOut
    // (it never started), but it must still report a done: the caller reserved a
    // sequencer slot when it drove seqRunIn and only releases it on seqDoneOut.
    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();

    // seqCancelIn is a SYNC port: its handler (and thus its `cancel` signal) runs the instant
    // invoke_to_seqCancelIn is called. seqRunIn is async, so its `run` signal is only queued when
    // the queued port message is dispatched. Dispatch the RUN port message first so the controller
    // is in LOADING_TO_RUN when the cancel signal is processed (where it latches); otherwise the
    // cancel would be processed in IDLE (a no-op) ahead of the run and the sequence would not divert.
    this->invoke_to_seqRunIn(0, file, Svc::SeqArgs());
    this->dispatchOne();
    this->invoke_to_seqCancelIn(0);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_SequenceStarting_SIZE(0);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(0);
    ASSERT_EQ(this->seqStartOutCount, 0u);
    ASSERT_EQ(this->seqDoneOutCount, 1u);
    ASSERT_EQ(this->lastSeqDoneResponse, Fw::CmdResponse::EXECUTION_ERROR);
    this->flushTelemetry();
    ASSERT_TLM_SequencesCancelled(0, static_cast<U64>(1));
}

TEST_F(WasmSequencerTester, CancelDuringFailedInvokeDoesNotLeakToNextInvoke) {
    REQUIREMENT("WASM-SEQ-010");
    REQUIREMENT("WASM-SEQ-021");
    // A cancel latched during an invoke that then FAILS to resolve returns the
    // controller to READY (not IDLE), bypassing the cancel-check. Entering READY must
    // acknowledge/clear the latch, so a subsequent uncancelled INVOKE runs normally
    // instead of being spuriously diverted. Guards against narrowing the clear to
    // IDLE-only (which would leak the latch across the invokeFailed -> READY edge).
    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();

    this->sendCmd_LOAD(0, 154, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    // INVOKE an unknown module (async) then CANCEL (sync) latched during INVOKING; the
    // invoke fails to resolve -> READY, so only READY's entry clears the latch.
    this->sendCmd_INVOKE(0, 155, Fw::CmdStringArg("nope"), BLOCK);
    this->dispatchOne();
    this->sendCmd_CANCEL(0, 156);
    this->dispatchAll();
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_ModuleNotFound_SIZE(1);

    // A fresh, uncancelled INVOKE of the loaded module must run to success (not diverted).
    this->sendCmd_INVOKE(0, 157, Fw::CmdStringArg(""), BLOCK);
    this->dispatchAll();
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);

    this->flushTelemetry();
    // The failed invoke counts as failed; the second invoke succeeds; nothing was
    // actually cancelled (the latched cancel was acknowledged at READY, not consumed).
    ASSERT_TLM_SequencesSucceeded(0, static_cast<U64>(1));
    ASSERT_TLM_SequencesCancelled(0, static_cast<U64>(0));
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, UnexpectedCmdResponseWhilePausedFails) {
    REQUIREMENT("WASM-SEQ-013");
    // A cmdResponseIn while RUNNING_PAUSED (not awaiting a host command) is unexpected
    // and fails the sequence (stmtUnexpected from RUNNING_PAUSED -> IDLE).
    this->paramSet_INSTRUCTION_FUEL(static_cast<FwSizeType>(10), Fw::ParamValid::VALID);

    StagedAsset file_asset(*this, "loop.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 133, file, NO_BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_SPINNING);

    this->sendCmd_PAUSE(0, 134);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_PAUSED);

    // Tag the response with the current sequence's cmdUid so it isn't dismissed as
    // a late reply from an old sequence; it is unexpected here and fails.
    this->invoke_to_cmdResponseIn(0, 0, this->currentCmdUid(), Fw::CmdResponse::OK);
    this->dispatchUntilControllerState(ControllerState::IDLE);

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    this->assertSequenceFailureCount(1);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

// ----------------------------------------------------------------------
// seqRunIn / seqCancelIn ports and seqStartOut / seqDoneOut reporting
// (mirrors the FpySequencer port contract)
// ----------------------------------------------------------------------

TEST_F(WasmSequencerTester, SeqStartDoneEmittedOnRunCommandSuccess) {
    REQUIREMENT("WASM-SEQ-018");
    // A RUN command that runs to completion reports a start (echoing the file) and then
    // a done with OK to internal callers.
    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 200, file, NO_BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 200, Fw::CmdResponse::OK);

    // Exactly one start (with the run's file) and one done with OK. This sequencer does
    // not pass arguments to a sequence, so the reported args are always empty.
    ASSERT_EQ(this->seqStartOutCount, 1u);
    ASSERT_EQ(this->lastSeqStartFilename, file);
    ASSERT_EQ(this->seqDoneOutCount, 1u);
    ASSERT_EQ(this->lastSeqDoneResponse, Fw::CmdResponse::OK);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, SeqDoneEmittedWithErrorOnRunFailure) {
    REQUIREMENT("WASM-SEQ-018");
    // A RUN whose module traps reports a start, then a done with EXECUTION_ERROR.
    StagedAsset file_asset(*this, "unreachable.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 201, file, BLOCK);
    // The run both starts and ends in IDLE (it traps), so pump the whole queue
    // rather than dispatching "until IDLE" (which would be an immediate no-op).
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 201, Fw::CmdResponse::EXECUTION_ERROR);

    ASSERT_EQ(this->seqStartOutCount, 1u);
    ASSERT_EQ(this->seqDoneOutCount, 1u);
    ASSERT_EQ(this->lastSeqDoneResponse, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, SeqDoneEmittedWithErrorOnRunCancel) {
    REQUIREMENT("WASM-SEQ-010");
    // Cancelling a running RUN reports the start, then a done with EXECUTION_ERROR.
    this->paramSet_INSTRUCTION_FUEL(static_cast<FwSizeType>(10), Fw::ParamValid::VALID);

    StagedAsset file_asset(*this, "loop.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 202, file, NO_BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_SPINNING);

    ASSERT_EQ(this->seqStartOutCount, 1u);
    ASSERT_EQ(this->seqDoneOutCount, 0u);

    this->sendCmd_CANCEL(0, 203);
    this->dispatchUntilControllerState(ControllerState::IDLE);

    ASSERT_EVENTS_SequenceCancelled_SIZE(1);
    ASSERT_EQ(this->seqDoneOutCount, 1u);
    ASSERT_EQ(this->lastSeqDoneResponse, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, InvokeDoesNotEmitSeqStartOrDone) {
    REQUIREMENT("WASM-SEQ-006");
    // seqStart/seqDone are RUN-scoped. An INVOKE (which also exercises the engine)
    // must not report a start or done to internal callers.
    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 204, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    this->sendCmd_INVOKE(0, 205, Fw::CmdStringArg(""), BLOCK);
    // INVOKE starts and ends in READY; pump the queue rather than waiting for a
    // state change that already holds.
    this->dispatchAll();

    ASSERT_CMD_RESPONSE(1, OPCODE_INVOKE, 205, Fw::CmdResponse::OK);
    ASSERT_EQ(this->seqStartOutCount, 0u);
    ASSERT_EQ(this->seqDoneOutCount, 0u);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, SeqRunInPortRunsSequence) {
    REQUIREMENT("WASM-SEQ-005");
    REQUIREMENT("WASM-SEQ-018");

    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();
    this->invoke_to_seqRunIn(0, file, Svc::SeqArgs());
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);

    ASSERT_EQ(this->seqStartOutCount, 1u);
    ASSERT_EQ(this->lastSeqStartFilename, file);
    ASSERT_EQ(this->seqDoneOutCount, 1u);
    ASSERT_EQ(this->lastSeqDoneResponse, Fw::CmdResponse::OK);

    // No command was involved: nothing on cmdResponse, no stray external calls.
    ASSERT_CMD_RESPONSE_SIZE(0);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, SeqRunInFromReadyRuns) {
    REQUIREMENT("WASM-SEQ-018");
    // seqRunIn is valid from READY (a prior LOAD left a store). It resets the
    // store, loads, and runs the new module.
    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 206, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    this->invoke_to_seqRunIn(0, file, Svc::SeqArgs());
    // A RUN from READY resets the store, loads, runs, and settles back in READY;
    // pump the queue rather than waiting for a state change that already holds.
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EQ(this->seqStartOutCount, 1u);
    ASSERT_EQ(this->seqDoneOutCount, 1u);
    ASSERT_EQ(this->lastSeqDoneResponse, Fw::CmdResponse::OK);
}

TEST_F(WasmSequencerTester, SeqRunInWhileRunningRejected) {
    REQUIREMENT("WASM-SEQ-024");
    // seqRunIn is only valid from IDLE or READY. A run request while already
    // running is rejected as BUSY (ControllerBusy for the PORT_RUN signal in the
    // RUNNING_MAIN state) and leaves the run untouched. The rejection is still reported
    // on seqDoneOut so the port caller releases the sequencer slot it reserved for the
    // request that was turned away.
    this->paramSet_INSTRUCTION_FUEL(static_cast<FwSizeType>(10), Fw::ParamValid::VALID);

    StagedAsset file_asset(*this, "loop.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 207, file, NO_BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_SPINNING);

    const U32 startsBefore = this->seqStartOutCount;

    // The rejected call is handled asynchronously; dispatch one message at a time and
    // stop as soon as the rejection lands. Pumping the whole queue would also run the
    // original sequence to completion, and its own (correct) done report would mask the
    // one the rejection owes.
    this->invoke_to_seqRunIn(0, file, Svc::SeqArgs());
    const U32 bound = 100;
    U32 iters = 0;
    while (this->eventHistory_ControllerBusy->size() == 0 && iters < bound) {
        this->dispatchOne();
        iters++;
    }
    ASSERT_LT(iters, bound) << "the port request was never rejected";

    ASSERT_EVENTS_ControllerBusy_SIZE(1);
    ASSERT_EVENTS_ControllerBusy(0, WasmSequencer_SignalSource::PORT_RUN, ControllerState::RUNNING_MAIN);
    // No new start was reported; the original run is still active.
    ASSERT_EQ(this->seqStartOutCount, startsBefore);
    // ...but the rejected request was answered, carrying the BUSY it was rejected with.
    ASSERT_EQ(this->seqDoneOutCount, 1u);
    ASSERT_EQ(this->lastSeqDoneResponse, Fw::CmdResponse::BUSY);

    // Clean up: cancel the still-running sequence.
    this->sendCmd_CANCEL(0, 208);
    this->dispatchUntilControllerState(ControllerState::IDLE);
}

TEST_F(WasmSequencerTester, SeqRunInLoadFailureEmitsSeqDone) {
    REQUIREMENT("WASM-SEQ-025");
    // A port-driven RUN whose file cannot be opened fails in LOADING_TO_RUN before it
    // ever starts, so there is no seqStartOut. It must still report a done: the caller
    // reserved a sequencer slot when it drove seqRunIn and only releases it on
    // seqDoneOut, so an unreported load failure retires that sequencer permanently.
    this->removeFile("does_not_exist.wasm");

    this->invoke_to_seqRunIn(0, Fw::String("does_not_exist.wasm"), Svc::SeqArgs());
    // The run both starts and ends in IDLE, so pump the queue rather than dispatching
    // "until IDLE" (which would be an immediate no-op).
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_FileOpenError_SIZE(1);
    ASSERT_EQ(this->seqStartOutCount, 0u);
    ASSERT_EQ(this->seqDoneOutCount, 1u);
    ASSERT_EQ(this->lastSeqDoneResponse, Fw::CmdResponse::EXECUTION_ERROR);
    // The request came from a port, so nothing is owed on cmdResponse.
    ASSERT_CMD_RESPONSE_SIZE(0);
}

TEST_F(WasmSequencerTester, SeqRunInNoMainEmitsSeqDone) {
    REQUIREMENT("WASM-SEQ-025");
    // A port-driven RUN of a module that loads cleanly but exports no `main` is rejected
    // at the entrypoint check, which settles in READY (the store is valid) rather than
    // IDLE. That branch must report a done too.
    StagedAsset file_asset(*this, "no_main.wasm");
    const Fw::String& file = file_asset.file();

    this->invoke_to_seqRunIn(0, file, Svc::SeqArgs());
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_InvalidModuleEntrypoint_SIZE(1);
    ASSERT_EQ(this->seqStartOutCount, 0u);
    ASSERT_EQ(this->seqDoneOutCount, 1u);
    ASSERT_EQ(this->lastSeqDoneResponse, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_CMD_RESPONSE_SIZE(0);
}

TEST_F(WasmSequencerTester, SeqRunInStartInvokeFailureEmitsSeqDone) {
    REQUIREMENT("WASM-SEQ-025");
    // A port-driven RUN whose `start` function fails at call setup (more locals than fit
    // the guest stack) never reaches main, so no seqStartOut is emitted. The done report
    // still has to go out.
    StagedAsset file_asset(*this, "start_overflow.wasm");
    const Fw::String& file = file_asset.file();

    this->invoke_to_seqRunIn(0, file, Svc::SeqArgs());
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_ModuleStartInvokeFailed_SIZE(1);
    ASSERT_EQ(this->seqStartOutCount, 0u);
    ASSERT_EQ(this->seqDoneOutCount, 1u);
    ASSERT_EQ(this->lastSeqDoneResponse, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_CMD_RESPONSE_SIZE(0);
}

TEST_F(WasmSequencerTester, SeqRunInStartTrapEmitsSeqDone) {
    REQUIREMENT("WASM-SEQ-025");
    // A port-driven RUN whose `start` function begins running and then traps fails in
    // RUNNING_START_PENDING_MAIN -- the engine ran, but main never did, so again no
    // seqStartOut. This is the one pre-start failure that goes through the interpreter.
    StagedAsset file_asset(*this, "start_trap.wasm");
    const Fw::String& file = file_asset.file();

    this->invoke_to_seqRunIn(0, file, Svc::SeqArgs());
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    this->assertSequenceTrapped(0, 0, WasmSequencer_SequencePhase::START, WasmSequencer_TrapReason::UNREACHABLE);
    ASSERT_EQ(this->seqStartOutCount, 0u);
    ASSERT_EQ(this->seqDoneOutCount, 1u);
    ASSERT_EQ(this->lastSeqDoneResponse, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_CMD_RESPONSE_SIZE(0);
}

TEST_F(WasmSequencerTester, SeqRunInMainInvokeFailureEmitsSeqDone) {
    REQUIREMENT("WASM-SEQ-025");
    // A port-driven RUN whose `main` has a valid signature but fails at call setup takes
    // the last pre-start failure branch (MAIN_INVOKE_CHECK). reportModuleStarted sits on
    // the other side of that choice, so there is no seqStartOut -- but there is a done.
    StagedAsset file_asset(*this, "main_overflow.wasm");
    const Fw::String& file = file_asset.file();

    this->invoke_to_seqRunIn(0, file, Svc::SeqArgs());
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_ModuleMainInvokeFailed_SIZE(1);
    ASSERT_EQ(this->seqStartOutCount, 0u);
    ASSERT_EQ(this->seqDoneOutCount, 1u);
    ASSERT_EQ(this->lastSeqDoneResponse, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_CMD_RESPONSE_SIZE(0);
}

TEST_F(WasmSequencerTester, RunCommandFailureBeforeStartEmitsNoSeqDone) {
    REQUIREMENT("WASM-SEQ-025");
    // The counterpart to the seqRunIn tests above: a RUN *command* that fails before it
    // starts reports neither port. Its requester is answered on cmdResponse and holds no
    // sequencer reservation to unwind, so an unpaired seqDoneOut would only draw an
    // UnknownSequenceFinished warning from a connected dispatcher.
    this->removeFile("does_not_exist.wasm");

    this->sendCmd_RUN(0, 209, Fw::CmdStringArg("does_not_exist.wasm"), BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_FileOpenError_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 209, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EQ(this->seqStartOutCount, 0u);
    ASSERT_EQ(this->seqDoneOutCount, 0u);
}

TEST_F(WasmSequencerTester, RunReportsSkippedWhenPortsUnconnected) {
    REQUIREMENT("WASM-SEQ-025");
    // seqStartOut and seqDoneOut are plain (not-required) output ports, so a deployment
    // that wires no dispatcher leaves them unconnected. Every report site must check
    // isConnected first; without those guards the generated invoker FW_ASSERTs and a
    // sequence run takes the whole deployment down. Covers the reportModuleStarted and
    // reportSeqDone sites, which a run to completion drives.
    this->disconnectSeqStartOut(0);
    this->disconnectSeqDoneOut(0);

    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 210, file, BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);

    // The run completes normally; the reports are simply skipped.
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 210, Fw::CmdResponse::OK);
    ASSERT_EQ(this->seqStartOutCount, 0u);
    ASSERT_EQ(this->seqDoneOutCount, 0u);
}

TEST_F(WasmSequencerTester, PortRunAbortReportSkippedWhenSeqDoneOutUnconnected) {
    REQUIREMENT("WASM-SEQ-025");
    // The reportSeqAborted counterpart of RunReportsSkippedWhenPortsUnconnected: a
    // port-driven RUN that fails before it starts owes a done report, but must still
    // check isConnected before making it. A caller can drive seqRunIn while leaving
    // seqDoneOut unwired, and the abort path must not FW_ASSERT.
    this->disconnectSeqDoneOut(0);
    this->removeFile("does_not_exist.wasm");

    this->invoke_to_seqRunIn(0, Fw::String("does_not_exist.wasm"), Svc::SeqArgs());
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_FileOpenError_SIZE(1);
    ASSERT_EQ(this->seqDoneOutCount, 0u);
}

TEST_F(WasmSequencerTester, SeqCancelInCancelsRunningSequence) {
    REQUIREMENT("WASM-SEQ-010");
    // The seqCancelIn port cancels a running sequence just like the CANCEL command,
    // driving it back to IDLE and reporting a done with EXECUTION_ERROR.
    this->paramSet_INSTRUCTION_FUEL(static_cast<FwSizeType>(10), Fw::ParamValid::VALID);

    StagedAsset file_asset(*this, "loop.wasm");
    const Fw::String& file = file_asset.file();
    this->invoke_to_seqRunIn(0, file, Svc::SeqArgs());
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_SPINNING);

    this->invoke_to_seqCancelIn(0);
    this->dispatchUntilControllerState(ControllerState::IDLE);

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_SequenceCancelled_SIZE(1);
    ASSERT_EQ(this->seqDoneOutCount, 1u);
    ASSERT_EQ(this->lastSeqDoneResponse, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, PauseAtHostFunctionThenContinueResumes) {
    REQUIREMENT("WASM-SEQ-009");
    // cmd.wasm reaches the cmd host function on its very first spin. dispatchUntilState
    // stops at RUNNING_SPINNING with the entry `entered` signal still queued (before that
    // first spin runs), so a PAUSE queued now is processed right after the spin that hits
    // the host function: RUNNING_SPINNING_HOST_FUNCTION sees pendingPause and enters
    // RUNNING_PAUSED with the host function still pending, rather than dispatching it.
    StagedAsset file_asset(*this, "cmd.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 135, file, NO_BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_SPINNING);

    this->sendCmd_PAUSE(0, 136);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_PAUSED);
    ASSERT_EQ(this->interpreterState(), InterpreterState::RUNNING_PAUSED);
    ASSERT_EVENTS_SequencePaused_SIZE(1);
    // The command has not been dispatched: the pause pre-empted the host-function
    // dispatch, and the pending host function is retained across the pause.
    ASSERT_from_cmdOut_SIZE(0);
    ASSERT_EQ(this->getPendingHostFunctionKind(), WasmSequencer_HostFunction::COMMAND);

    // CONTINUE resumes into the pending host function (PAUSED_RESUME host-function
    // branch): the command is dispatched and the machine awaits its response.
    this->sendCmd_CONTINUE(0, 137);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_AWAITING_RESPONSE_WAITING);
    ASSERT_EQ(this->interpreterState(), InterpreterState::RUNNING_AWAITING_RESPONSE_WAITING);
    ASSERT_from_cmdOut_SIZE(1);

    // Feed the response so the sequence finishes cleanly.
    this->invoke_to_cmdResponseIn(0, 0, this->lastCmdContext(), Fw::CmdResponse::OK);
    this->dispatchUntilControllerState(ControllerState::READY);
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    ASSERT_from_cmdOut_SIZE(1);
}

TEST_F(WasmSequencerTester, CheckTimersWhileAwaitingWithoutTimer) {
    REQUIREMENT("WASM-SEQ-013");
    // A COMMAND host function parks in AWAITING_RESPONSE with NO pending timer (unlike
    // sleep). A checkTimers tick there takes the CHECK_TIMERS else branch
    // (guard_pendingTimer false -> checkTimeout only) and stays awaiting.
    StagedAsset file_asset(*this, "cmd.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 138, file, BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_AWAITING_RESPONSE_WAITING);
    ASSERT_FALSE(this->hasPendingTimer());

    this->invoke_to_checkTimers(0, 0);
    this->dispatchAll();
    // No timer to wake it: it remains awaiting the command response.
    ASSERT_EQ(this->interpreterState(), InterpreterState::RUNNING_AWAITING_RESPONSE_WAITING);

    // Response still resumes it to completion.
    this->invoke_to_cmdResponseIn(0, 0, this->lastCmdContext(), Fw::CmdResponse::OK);
    this->dispatchUntilControllerState(ControllerState::READY);
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
}

// ----------------------------------------------------------------------
// Host-function timeout for blocking async host functions
// ----------------------------------------------------------------------

TEST_F(WasmSequencerTester, HostFunctionTimeoutFailsAwaitingCommand) {
    REQUIREMENT("WASM-SEQ-011");
    REQUIREMENT("WASM-SEQ-021");
    // With HOST_FUNCTION_TIMEOUT_SECS set, a command that never gets a response times
    // out on a checkTimers tick past the deadline and fails the sequence.
    this->paramSet_HOST_FUNCTION_TIMEOUT_SECS(5.0f, Fw::ParamValid::VALID);
    this->component.loadParameters();  // refresh the component's cached parameter value
    this->setTestTime(Fw::Time(0, 0));

    StagedAsset file_asset(*this, "cmd.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 400, file, BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_AWAITING_RESPONSE_WAITING);

    // A tick before the deadline keeps it awaiting.
    this->setTestTime(Fw::Time(3, 0));
    this->invoke_to_checkTimers(0, 0);
    this->dispatchAll();
    ASSERT_EQ(this->interpreterState(), InterpreterState::RUNNING_AWAITING_RESPONSE_WAITING);

    // A tick past the deadline times the host function out.
    this->setTestTime(Fw::Time(10, 0));
    this->invoke_to_checkTimers(0, 0);
    this->dispatchUntilControllerState(ControllerState::IDLE);

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    this->assertSequenceFailureCount(1);
    // A reply timeout aborts as a host failure naming the awaited COMMAND, and counts
    // one failed sequence (pins the REPLY_TIMEOUT exit-reason and the counter).
    this->assertSequenceHostFailure(0, 0, WasmSequencer_SequencePhase::MAIN, WasmSequencer_ExitReason::REPLY_TIMEOUT,
                                    WasmSequencer_HostFunction::COMMAND);
    // The command never got a response, so the failure carries its call stack (main only)
    ASSERT_EVENTS_CommandComplete_SIZE(0);
    ASSERT_EVENTS_CommandError_SIZE(0);
    ASSERT_EVENTS_SequenceBacktrace_SIZE(0);
    ASSERT_NE(this->eventHistory_SequenceHostFailure->at(0).pcs[0], 0u);
    for (FwSizeType i = 1; i < WasmSequencer_PcBacktrace::SIZE; i++) {
        ASSERT_EQ(this->eventHistory_SequenceHostFailure->at(0).pcs[i], 0u);
    }
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 400, Fw::CmdResponse::EXECUTION_ERROR);
    this->flushTelemetry();
    ASSERT_TLM_SequencesFailed(0, static_cast<U64>(1));
}

TEST_F(WasmSequencerTester, HostFunctionTimeoutTimeIncomparableFails) {
    REQUIREMENT("WASM-SEQ-011");
    REQUIREMENT("WASM-SEQ-021");
    // While AWAITING_RESPONSE for a COMMAND (WAITING, not sleeping), a checkTimers
    // tick runs checkTimeout. If the current time is incomparable to the host function
    // start (the time base/context changed), the deadline cannot be evaluated:
    // checkTimeout raises hostResponseTimeIncomparable -> TIMER_INCOMPARABLE exit
    // and the sequence fails to IDLE. This is the host-function-timeout analogue of
    // SleepTimeBaseMismatchFails (which exercises the SLEEPING/checkSleepTimers path).
    this->paramSet_HOST_FUNCTION_TIMEOUT_SECS(5.0f, Fw::ParamValid::VALID);
    this->component.loadParameters();
    this->setTestTime(Fw::Time(TimeBase::TB_WORKSTATION_TIME, 0, 0, 0));

    StagedAsset file_asset(*this, "cmd.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 401, file, BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_AWAITING_RESPONSE_WAITING);

    // Change the time base: comparison against the host-function-start deadline becomes
    // INCOMPARABLE.
    this->setTestTime(Fw::Time(TimeBase::TB_SC_TIME, 0, 10, 0));
    this->invoke_to_checkTimers(0, 0);
    this->dispatchUntilControllerState(ControllerState::IDLE);

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    this->assertSequenceFailureCount(1);
    this->assertSequenceHostFailure(0, 0, WasmSequencer_SequencePhase::MAIN,
                                    WasmSequencer_ExitReason::TIMER_INCOMPARABLE, WasmSequencer_HostFunction::COMMAND);
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 401, Fw::CmdResponse::EXECUTION_ERROR);
    // Pins the SequencesFailed increment on the default/host-failure branch.
    this->flushTelemetry();
    ASSERT_TLM_SequencesFailed(0, static_cast<U64>(1));
}

TEST_F(WasmSequencerTester, HostFunctionTimeoutDisabledByZero) {
    REQUIREMENT("WASM-SEQ-011");
    // With HOST_FUNCTION_TIMEOUT_SECS explicitly set to 0 (disabled), no amount of elapsed
    // time times out an awaiting command. The shipped default is now 60s, so a test that
    // wants the disabled behavior must set the parameter to 0 rather than rely on the default.
    this->paramSet_HOST_FUNCTION_TIMEOUT_SECS(0.0f, Fw::ParamValid::VALID);
    this->component.loadParameters();
    this->setTestTime(Fw::Time(0, 0));

    StagedAsset file_asset(*this, "cmd.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 401, file, BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_AWAITING_RESPONSE_WAITING);

    // Advance well past any plausible timeout and tick: still awaiting.
    this->setTestTime(Fw::Time(100000, 0));
    this->invoke_to_checkTimers(0, 0);
    this->dispatchAll();
    ASSERT_EQ(this->interpreterState(), InterpreterState::RUNNING_AWAITING_RESPONSE_WAITING);

    // The response still resumes it cleanly.
    this->invoke_to_cmdResponseIn(0, 0, this->lastCmdContext(), Fw::CmdResponse::OK);
    this->dispatchUntilControllerState(ControllerState::READY);
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
}

TEST_F(WasmSequencerTester, HostFunctionTimeoutFailsBlockingSerialRecv) {
    REQUIREMENT("WASM-SEQ-011");
    REQUIREMENT("WASM-SEQ-017");
    // The host-function timeout applies equally to a blocking serial_recv parked waiting for a
    // message that never arrives: dispatchPendingHostFunction arms the host-function timeout clock in the
    // BLOCKING/empty-queue branch, so checkTimeout eventually fails the sequence.
    this->paramSet_HOST_FUNCTION_TIMEOUT_SECS(2.0f, Fw::ParamValid::VALID);
    this->component.loadParameters();  // refresh the component's cached parameter value
    this->setTestTime(Fw::Time(0, 0));

    StagedAsset file_asset(*this, "serial_recv.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 402, file, BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_AWAITING_RESPONSE_WAITING);
    ASSERT_EQ(this->getPendingHostFunctionKind(), WasmSequencer_HostFunction::SERIAL_RECV);

    this->setTestTime(Fw::Time(30, 0));
    this->invoke_to_checkTimers(0, 0);
    this->dispatchUntilControllerState(ControllerState::IDLE);

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    this->assertSequenceFailureCount(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 402, Fw::CmdResponse::EXECUTION_ERROR);
}

// ----------------------------------------------------------------------
// Command context (cmdUid): late-reply and wrong-instance detection
// ----------------------------------------------------------------------

TEST_F(WasmSequencerTester, LateCmdResponseFromOldSequenceIgnored) {
    REQUIREMENT("WASM-SEQ-013");
    // A response tagged with a previous sequence's cmdUid is a nominal late reply
    // (e.g. after a CANCEL). It is reported, not failed, and does not disturb the
    // sequence currently awaiting its own response.
    StagedAsset file_asset(*this, "cmd.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 410, file, BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_AWAITING_RESPONSE_WAITING);

    // Craft a cmdUid from an older sequence index (current - 1).
    const U32 currentUid = this->currentCmdUid();
    const U16 oldSeq = static_cast<U16>(((currentUid >> 16) & 0xFFFF) - 1);
    const U32 staleUid = static_cast<U32>((static_cast<U32>(oldSeq) << 16) | (currentUid & 0xFFFF));

    this->invoke_to_cmdResponseIn(0, 0, staleUid, Fw::CmdResponse::OK);
    this->dispatchAll();

    // Still awaiting; the stale reply was ignored with a warning.
    ASSERT_EQ(this->interpreterState(), InterpreterState::RUNNING_AWAITING_RESPONSE_WAITING);
    ASSERT_EVENTS_CmdResponseFromOldSequence_SIZE(1);
    // The event must carry the perturbed opcode/response and the old-vs-current
    // sequence indices, not just fire.
    ASSERT_EVENTS_CmdResponseFromOldSequence(0, 0, Fw::CmdResponse::OK, oldSeq,
                                             static_cast<U16>((currentUid >> 16) & 0xFFFF));

    // The correct reply still completes the sequence.
    this->invoke_to_cmdResponseIn(0, 0, this->lastCmdContext(), Fw::CmdResponse::OK);
    this->dispatchUntilControllerState(ControllerState::READY);
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
}

TEST_F(WasmSequencerTester, WrongCmdResponseIndexFails) {
    REQUIREMENT("WASM-SEQ-013");
    // A response from the current sequence but a different command instance (wrong
    // low-half index) is an integrity error and fails the sequence.
    StagedAsset file_asset(*this, "cmd.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 411, file, BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_AWAITING_RESPONSE_WAITING);

    // Keep the current sequence index, but perturb the command index.
    const U32 currentUid = this->currentCmdUid();
    const U32 wrongUid = static_cast<U32>((currentUid & 0xFFFF0000) | ((currentUid + 1) & 0xFFFF));

    this->invoke_to_cmdResponseIn(0, 0, wrongUid, Fw::CmdResponse::OK);
    this->dispatchUntilControllerState(ControllerState::IDLE);

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_WrongCmdResponseIndex_SIZE(1);
    // The event must carry the opcode/response and the actual-vs-expected command
    // indices, not just fire.
    ASSERT_EVENTS_WrongCmdResponseIndex(0, 0, Fw::CmdResponse::OK, static_cast<U16>((wrongUid) & 0xFFFF),
                                        static_cast<U16>(currentUid & 0xFFFF));
    this->assertSequenceFailureCount(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 411, Fw::CmdResponse::EXECUTION_ERROR);
}

TEST_F(WasmSequencerTester, SequenceIndexIncrementsAcrossRuns) {
    REQUIREMENT("WASM-SEQ-013");
    // Regression for the cmdUid sequence-index counter (m_sequencesStarted): each
    // freshly-invoked program must stamp a DISTINCT sequence index into the high half
    // of the cmdUid it attaches to dispatched commands. If the counter never advanced
    // (the original defect) both runs would stamp sequence index 0 and the
    // cross-sequence late-reply detection below would be silently dead. Unlike
    // LateCmdResponseFromOldSequenceIgnored (which synthesizes a stale uid within one
    // run), this drives two real runs so it fails if the counter is stuck.
    StagedAsset file_asset(*this, "cmd.wasm");
    const Fw::String& file = file_asset.file();

    // First run: park awaiting its command response and capture the dispatched cmdUid.
    this->sendCmd_RUN(0, 420, file, BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_AWAITING_RESPONSE_WAITING);
    const U32 firstUid = this->lastCmdContext();
    const U16 firstSeqIdx = static_cast<U16>((firstUid >> 16) & 0xFFFF);

    // Tear the first run down without ever giving it its response.
    this->sendCmd_CANCEL(0, 421);
    this->dispatchUntilControllerState(ControllerState::IDLE);

    // Second run: park again and capture its cmdUid.
    this->sendCmd_RUN(0, 422, file, BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_AWAITING_RESPONSE_WAITING);
    const U32 secondUid = this->lastCmdContext();
    const U16 secondSeqIdx = static_cast<U16>((secondUid >> 16) & 0xFFFF);

    // The sequence index advanced between runs (would both be 0 with the counter bug),
    // by exactly one for two back-to-back single-window runs.
    ASSERT_NE(firstSeqIdx, secondSeqIdx) << "sequence index did not advance across runs";
    ASSERT_EQ(static_cast<U16>(firstSeqIdx + 1), secondSeqIdx)
        << "expected the sequence index to advance by one (first=" << firstSeqIdx << " second=" << secondSeqIdx << ")";

    // Complete the second run so the component ends cleanly.
    this->invoke_to_cmdResponseIn(0, 0, this->lastCmdContext(), Fw::CmdResponse::OK);
    this->dispatchUntilControllerState(ControllerState::READY);
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
}

TEST_F(WasmSequencerTester, LateCmdResponseFromPreviousRunIgnored) {
    REQUIREMENT("WASM-SEQ-013");
    // End-to-end companion to LateCmdResponseFromOldSequenceIgnored. Rather than
    // synthesizing a stale cmdUid, this runs two real sequences and delivers the
    // ACTUAL cmdUid dispatched by the first (cancelled) run to the live second run.
    // This only classifies as an old-sequence reply because m_sequencesStarted
    // advanced between the runs; with the counter stuck the two runs would share a
    // sequence index and the old reply's low-half command index would instead be
    // treated as a wrong-instance integrity error that FAILS the live sequence.
    StagedAsset file_asset(*this, "cmd.wasm");
    const Fw::String& file = file_asset.file();

    // First run parks awaiting its command response; capture its real cmdUid, then
    // cancel it before it is ever answered.
    this->sendCmd_RUN(0, 423, file, BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_AWAITING_RESPONSE_WAITING);
    const U32 firstRunUid = this->lastCmdContext();

    this->sendCmd_CANCEL(0, 424);
    this->dispatchUntilControllerState(ControllerState::IDLE);
    ASSERT_EVENTS_SequenceCancelled_SIZE(1);

    // Second run parks awaiting its own (distinct) command response.
    this->sendCmd_RUN(0, 425, file, BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_AWAITING_RESPONSE_WAITING);
    const U32 secondRunUid = this->lastCmdContext();
    ASSERT_NE(firstRunUid, secondRunUid);

    // Deliver the FIRST run's now-stale response to the live second run. It is
    // recognized as coming from an old sequence: reported, ignored, and the live
    // sequence keeps awaiting its own response (it must NOT be failed).
    this->invoke_to_cmdResponseIn(0, 0, firstRunUid, Fw::CmdResponse::OK);
    this->dispatchAll();

    ASSERT_EQ(this->interpreterState(), InterpreterState::RUNNING_AWAITING_RESPONSE_WAITING);
    ASSERT_EVENTS_CmdResponseFromOldSequence_SIZE(1);
    ASSERT_EVENTS_CmdResponseFromOldSequence(0, 0, Fw::CmdResponse::OK, static_cast<U16>((firstRunUid >> 16) & 0xFFFF),
                                             static_cast<U16>((secondRunUid >> 16) & 0xFFFF));

    // The second run's own response still completes it normally.
    this->invoke_to_cmdResponseIn(0, 0, secondRunUid, Fw::CmdResponse::OK);
    this->dispatchUntilControllerState(ControllerState::READY);
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
}

// ----------------------------------------------------------------------
// Commands rejected / queued while a sequence is running
// ----------------------------------------------------------------------

TEST_F(WasmSequencerTester, RunWhileRunningRejected) {
    REQUIREMENT("WASM-SEQ-024");
    this->paramSet_INSTRUCTION_FUEL(static_cast<FwSizeType>(10), Fw::ParamValid::VALID);

    StagedAsset file_asset(*this, "loop.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 150, file, NO_BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_SPINNING);

    // RUN is only valid from IDLE/READY; from RUNNING it is rejected as BUSY
    // (ControllerBusy for the COMMAND_RUN signal) without disturbing the running
    // loop. The original NO_BLOCK RUN already responded OK at load (index 0); the
    // rejected RUN lands as a BUSY (index 1). The loop still finishes.
    this->sendCmd_RUN(0, 151, file, NO_BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_ControllerBusy_SIZE(1);
    ASSERT_EVENTS_ControllerBusy(0, WasmSequencer_SignalSource::COMMAND_RUN,
                                 WasmSequencer_ControllerStateMachine_State::RUNNING_MAIN);
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 150, Fw::CmdResponse::OK);
    ASSERT_CMD_RESPONSE(1, OPCODE_RUN, 151, Fw::CmdResponse::BUSY);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, LoadWhileRunningRejected) {
    REQUIREMENT("WASM-SEQ-024");
    this->paramSet_INSTRUCTION_FUEL(static_cast<FwSizeType>(10), Fw::ParamValid::VALID);

    StagedAsset file_asset(*this, "loop.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 152, file, NO_BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_SPINNING);

    // LOAD is only valid from IDLE/READY; from RUNNING it is rejected as BUSY
    // (ControllerBusy for the COMMAND_LOAD signal). The original NO_BLOCK RUN
    // responded OK at load (index 0); the rejected LOAD is BUSY (index 1). The
    // loop still finishes.
    this->sendCmd_LOAD(0, 153, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_ControllerBusy_SIZE(1);
    ASSERT_EVENTS_ControllerBusy(0, WasmSequencer_SignalSource::COMMAND_LOAD,
                                 WasmSequencer_ControllerStateMachine_State::RUNNING_MAIN);
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 152, Fw::CmdResponse::OK);
    ASSERT_CMD_RESPONSE(1, OPCODE_LOAD, 153, Fw::CmdResponse::BUSY);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, InvokeWhileRunningRejected) {
    REQUIREMENT("WASM-SEQ-024");
    this->paramSet_INSTRUCTION_FUEL(static_cast<FwSizeType>(10), Fw::ParamValid::VALID);

    StagedAsset file_asset(*this, "loop.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 154, file, NO_BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_SPINNING);

    // INVOKE is only valid from READY; from a running sequence it is rejected as
    // BUSY (respondInvoke_BUSY -> ControllerBusy for the COMMAND_INVOKE signal in
    // the RUNNING_MAIN state) without disturbing the running loop. This is the
    // distinct busy-state path, versus respondInvoke_ERROR which handles an INVOKE
    // from IDLE (see InvokeFromIdleInvalid). The original NO_BLOCK RUN already
    // responded OK at load (index 0); the rejected INVOKE lands as a BUSY (index 1).
    // The loop still finishes.
    this->sendCmd_INVOKE(0, 155, Fw::CmdStringArg(""), NO_BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_ControllerBusy_SIZE(1);
    ASSERT_EVENTS_ControllerBusy(0, WasmSequencer_SignalSource::COMMAND_INVOKE,
                                 WasmSequencer_ControllerStateMachine_State::RUNNING_MAIN);
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 154, Fw::CmdResponse::OK);
    ASSERT_CMD_RESPONSE(1, OPCODE_INVOKE, 155, Fw::CmdResponse::BUSY);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, WaitWhileRunningQueuesUntilFinish) {
    REQUIREMENT("WASM-SEQ-007");
    this->paramSet_INSTRUCTION_FUEL(static_cast<FwSizeType>(10), Fw::ParamValid::VALID);

    StagedAsset file_asset(*this, "loop.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 160, file, NO_BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_SPINNING);

    // WAIT while running enqueues on the finish queue (default branch of
    // WAIT_cmdHandler) and only responds once the loop completes.
    this->sendCmd_WAIT(0, 161);
    this->dispatchUntilControllerState(ControllerState::READY);

    // The RUN already responded OK at load (NO_BLOCK); the WAIT responds OK on
    // finish. Both land in the cmd-response history.
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 160, Fw::CmdResponse::OK);
    ASSERT_CMD_RESPONSE(1, OPCODE_WAIT, 161, Fw::CmdResponse::OK);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, UnexpectedCmdResponseWhileSpinningFails) {
    REQUIREMENT("WASM-SEQ-013");
    this->paramSet_INSTRUCTION_FUEL(static_cast<FwSizeType>(10), Fw::ParamValid::VALID);

    StagedAsset file_asset(*this, "loop.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 170, file, NO_BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_SPINNING);

    // A cmdResponseIn while spinning (not awaiting a host command) is "unexpected"
    // and fails the running sequence (stmtUnexpected -> report_seqFailed). Tag it
    // with the current sequence's cmdUid so it is not dismissed as a late reply.
    this->invoke_to_cmdResponseIn(0, 0, this->currentCmdUid(), Fw::CmdResponse::OK);
    this->dispatchUntilControllerState(ControllerState::IDLE);

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    this->assertSequenceFailureCount(1);
    // An unexpected reply while spinning aborts as UNEXPECTED_REPLY; no host function
    // was awaited, so the reported host function is NONE (pins the exit-reason payload).
    this->assertSequenceHostFailure(0, 0, WasmSequencer_SequencePhase::MAIN, WasmSequencer_ExitReason::UNEXPECTED_REPLY,
                                    WasmSequencer_HostFunction::NONE);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, UnexpectedCmdResponseWhileAwaitingSleepFails) {
    REQUIREMENT("WASM-SEQ-013");
    // While AWAITING_RESPONSE for a NON-command host function (a sleep), an incoming
    // cmdResponseIn is unexpected: cmdResponseIn_handler sees the pending kind is not
    // COMMAND and raises stmtUnexpected from RUNNING_AWAITING_RESPONSE -> IDLE.
    StagedAsset file_asset(*this, "rsleep.wasm");
    const Fw::String& file = file_asset.file();
    this->setTestTime(Fw::Time(0, 0));
    this->sendCmd_RUN(0, 172, file, BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_AWAITING_RESPONSE_SLEEPING);
    ASSERT_TRUE(this->hasPendingTimer());

    // Tag with the current sequence's cmdUid so it reaches the "unexpected" path
    // (the pending host function is a sleep, not a COMMAND) rather than being
    // dismissed as a late reply.
    this->invoke_to_cmdResponseIn(0, 0, this->currentCmdUid(), Fw::CmdResponse::OK);
    this->dispatchUntilControllerState(ControllerState::IDLE);

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    this->assertSequenceFailureCount(1);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, LoadWhileReadyReloads) {
    REQUIREMENT("WASM-SEQ-001");
    // A LOAD from READY is accepted (cmd_LOAD READY branch: pendLoad + enter LOADING)
    // and reloads the module, ending back in READY.
    StagedAsset file_asset(*this, "empty.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 173, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    this->sendCmd_LOAD(0, 174, file, Fw::CmdStringArg(""));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 173, Fw::CmdResponse::OK);
    ASSERT_CMD_RESPONSE(1, OPCODE_LOAD, 174, Fw::CmdResponse::OK);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, LoadMemorylessModuleSucceeds) {
    REQUIREMENT("WASM-SEQ-001");
    // The memory-less fixture is a valid module and a single LOAD of it works.
    StagedAsset nomem_asset(*this, "nomem.wasm");
    this->sendCmd_LOAD(0, 180, nomem_asset.file(), Fw::CmdStringArg("lib"));
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 180, Fw::CmdResponse::OK);
    ASSERT_EVENTS_ModuleLoadFailed_SIZE(0);
}

TEST_F(WasmSequencerTester, LoadAfterMemorylessModuleSucceeds) {
    REQUIREMENT("WASM-SEQ-001");
    // LOAD a memory-less module, then LOAD another module from READY.
    StagedAsset nomem_asset(*this, "nomem.wasm");
    StagedAsset empty_asset(*this, "empty.wasm");
    this->sendCmd_LOAD(0, 181, nomem_asset.file(), Fw::CmdStringArg("lib"));
    this->dispatchUntilControllerState(ControllerState::READY);
    ASSERT_EQ(this->controllerState(), ControllerState::READY);

    this->sendCmd_LOAD(0, 182, empty_asset.file(), Fw::CmdStringArg("app"));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 181, Fw::CmdResponse::OK);
    ASSERT_CMD_RESPONSE(1, OPCODE_LOAD, 182, Fw::CmdResponse::OK);
    ASSERT_EVENTS_ModuleLoadFailed_SIZE(0);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, PauseWhileAwaitingResponseIsPending) {
    REQUIREMENT("WASM-SEQ-009");
    // PAUSE from RUNNING_AWAITING_RESPONSE records a pending pause (cmd_PAUSE
    // AWAITING_RESPONSE branch: action_pendPause) without leaving the state. When the
    // command response arrives, the pending pause takes effect at PAUSE_CHECK.
    StagedAsset file_asset(*this, "cmd.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 175, file, BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_AWAITING_RESPONSE_WAITING);

    this->sendCmd_PAUSE(0, 176);
    this->dispatchAll();
    // Still awaiting the response; the pause is only pending.
    ASSERT_EQ(this->interpreterState(), InterpreterState::RUNNING_AWAITING_RESPONSE_WAITING);

    // Feeding the response now resolves the pending pause -> RUNNING_PAUSED.
    this->invoke_to_cmdResponseIn(0, 0, this->lastCmdContext(), Fw::CmdResponse::OK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_PAUSED);
    ASSERT_EQ(this->interpreterState(), InterpreterState::RUNNING_PAUSED);
    ASSERT_EVENTS_SequencePaused_SIZE(1);

    // Continue to completion.
    this->sendCmd_CONTINUE(0, 177);
    this->dispatchUntilControllerState(ControllerState::READY);
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
}

TEST_F(WasmSequencerTester, PauseWhilePausedIsIdempotent) {
    REQUIREMENT("WASM-SEQ-009");
    // PAUSE from RUNNING_PAUSED is a self-transition that just re-records the pending
    // pause (cmd_PAUSE RUNNING_PAUSED branch: action_pendPause); it stays paused.
    this->paramSet_INSTRUCTION_FUEL(static_cast<FwSizeType>(10), Fw::ParamValid::VALID);

    StagedAsset file_asset(*this, "loop.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 178, file, NO_BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_SPINNING);

    this->sendCmd_PAUSE(0, 179);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_PAUSED);

    this->sendCmd_PAUSE(0, 180);
    this->dispatchAll();
    // The duplicate PAUSE is a self-transition: still paused, no extra broken event.
    ASSERT_EQ(this->interpreterState(), InterpreterState::RUNNING_PAUSED);
    ASSERT_EVENTS_SequencePaused_SIZE(1);

    // CANCEL cleanly tears down the paused sequence.
    this->sendCmd_CANCEL(0, 181);
    this->dispatchUntilControllerState(ControllerState::IDLE);
    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_SequenceCancelled_SIZE(1);
}

TEST_F(WasmSequencerTester, WaitFinishQueueOverflow) {
    REQUIREMENT("WASM-SEQ-007");
    // The WAIT queue (m_waiting) is 8 deep. Fill it with WAITs while a sequence is
    // running; the 9th overflows and is rejected with TooManyBlockingCommands +
    // EXECUTION_ERROR (WAIT_cmdHandler enqueue-failure).
    this->paramSet_INSTRUCTION_FUEL(static_cast<FwSizeType>(10), Fw::ParamValid::VALID);

    StagedAsset file_asset(*this, "loop.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 180, file, NO_BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_SPINNING);

    // Queue nine WAITs up front (test queue depth is 20) so they are all handled
    // while the loop is still spinning: eight enqueue, the ninth overflows.
    for (U32 i = 0; i < 9; i++) {
        this->sendCmd_WAIT(0, 181 + i);
    }
    this->dispatchUntilControllerState(ControllerState::READY);

    // All queued WAITs are drained on finish and the sequence returns to READY.
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_TooManyBlockingCommands_SIZE(1);
    // The overflowing (9th) WAIT is rejected immediately with EXECUTION_ERROR. It is
    // handled while spinning, so its response lands right after the RUN's load-time OK
    // (index 0) and before the eight enqueued WAITs drain OK on finish.
    ASSERT_CMD_RESPONSE(1, OPCODE_WAIT, 189, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, WaitDrainedWithErrorWhenRunningSequenceCancelled) {
    REQUIREMENT("WASM-SEQ-007");
    REQUIREMENT("WASM-SEQ-010");
    // A WAIT queued while a sequence runs is answered EXECUTION_ERROR when that
    // sequence is cancelled: respond_block_ERROR drains m_waiting on the main-phase
    // failure path.
    this->paramSet_INSTRUCTION_FUEL(static_cast<FwSizeType>(10), Fw::ParamValid::VALID);

    StagedAsset file_asset(*this, "loop.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 500, file, NO_BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_SPINNING);

    this->sendCmd_WAIT(0, 501);  // queues: controller busy in RUNNING_MAIN
    this->sendCmd_CANCEL(0, 502);
    this->dispatchUntilControllerState(ControllerState::IDLE);

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    // RUN answered OK at load (0); CANCEL answers OK synchronously (1); the queued
    // WAIT is drained EXECUTION_ERROR when the cancel fails the sequence (2).
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 500, Fw::CmdResponse::OK);
    ASSERT_CMD_RESPONSE(1, OPCODE_CANCEL, 502, Fw::CmdResponse::OK);
    ASSERT_CMD_RESPONSE(2, OPCODE_WAIT, 501, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, WaitDrainedWithErrorWhenRunWithStartCancelled) {
    REQUIREMENT("WASM-SEQ-007");
    REQUIREMENT("WASM-SEQ-010");
    // A WAIT queued while a RUN-with-start runs its start function is answered
    // EXECUTION_ERROR when a cancel latched in RUNNING_START_PENDING_MAIN diverts the
    // sequence to IDLE at START_MAIN_CANCEL_CHECK: cancelPendingRequest drains m_waiting.
    // The dispatch sequence mirrors RunWithStartCancelledInStartMainGapDiverts so the
    // cancel is honored via the load-window latch (not the running-engine path).
    StagedAsset file_asset(*this, "start.wasm");
    const Fw::String& file = file_asset.file();

    this->sendCmd_RUN(0, 510, file, BLOCK);
    this->dispatchUntilControllerState(ControllerState::RUNNING_START_PENDING_MAIN);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_SPINNING);
    this->dispatchOne();  // run the (empty) start spin -> interpreterFinished queued

    this->sendCmd_WAIT(0, 511);    // queues: controller still RUNNING_START_PENDING_MAIN
    this->sendCmd_CANCEL(0, 512);  // latched, honored at START_MAIN_CANCEL_CHECK
    this->dispatchUntilControllerState(ControllerState::IDLE);

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    // CANCEL answers OK synchronously (0); cancelPendingRequest answers the diverted
    // RUN (1) and the queued WAIT (2) both with EXECUTION_ERROR.
    ASSERT_CMD_RESPONSE(0, OPCODE_CANCEL, 512, Fw::CmdResponse::OK);
    ASSERT_CMD_RESPONSE(1, OPCODE_RUN, 510, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_CMD_RESPONSE(2, OPCODE_WAIT, 511, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, WaitDrainedWithErrorWhenStartFails) {
    REQUIREMENT("WASM-SEQ-007");
    REQUIREMENT("WASM-SEQ-018");
    // A WAIT queued while a LOAD-with-start runs is answered EXECUTION_ERROR when the
    // start function traps: respond_ERROR drains m_waiting on the start-phase failure.
    StagedAsset file_asset(*this, "start_trap.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 520, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::LOAD_RUNNING_START);

    this->sendCmd_WAIT(0, 521);  // queues: controller busy running the start function
    this->dispatchUntilControllerState(ControllerState::IDLE);

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    // The failed LOAD (0) and the queued WAIT (1) are both answered EXECUTION_ERROR.
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 520, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_CMD_RESPONSE(1, OPCODE_WAIT, 521, Fw::CmdResponse::EXECUTION_ERROR);
}

// ----------------------------------------------------------------------
// Continue is a no-op while already running
// ----------------------------------------------------------------------

TEST_F(WasmSequencerTester, ContinueWhileSpinningIsOk) {
    REQUIREMENT("WASM-SEQ-009");
    this->paramSet_INSTRUCTION_FUEL(static_cast<FwSizeType>(10), Fw::ParamValid::VALID);

    StagedAsset file_asset(*this, "loop.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 140, file, NO_BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_SPINNING);

    this->sendCmd_CONTINUE(0, 141);
    this->dispatchUntilControllerState(ControllerState::READY);
    // CONTINUE while running just responds OK; the loop still finishes.
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    // The RUN (NO_BLOCK) answered OK at load (index 0); CONTINUE answers OK (index 1).
    ASSERT_CMD_RESPONSE(1, OPCODE_CONTINUE, 141, Fw::CmdResponse::OK);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

// ----------------------------------------------------------------------
// Host functions: SERIAL_OUT (fire-and-forget: guest bytes -> serialOut buffer)
// ----------------------------------------------------------------------

TEST_F(WasmSequencerTester, SerialOutByteFidelityAndResume) {
    REQUIREMENT("WASM-SEQ-016");
    StagedAsset file_asset(*this, "serial_out.wasm");
    const Fw::String& file = file_asset.file();

    // The guest calls serial_send on port index 1 with an 8-byte pattern. The host copies
    // the payload out, emits it on serialOut[1], and resumes immediately (fire-and-forget,
    // no reply awaited), so the sequence runs straight to completion.
    this->sendCmd_RUN(0, 200, file, BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);

    // The payload round-trips verbatim on the requested port.
    ASSERT_EQ(this->serialOutCount, static_cast<U32>(1));
    ASSERT_EQ(this->lastSerialOutPort, static_cast<FwIndexType>(1));
    const U8 expectedPattern[8] = {0xde, 0xad, 0xbe, 0xef, 0x01, 0x02, 0x03, 0x04};
    ASSERT_EQ(this->lastSerialOutSize, static_cast<FwSizeType>(sizeof expectedPattern));
    for (FwSizeType i = 0; i < sizeof expectedPattern; i++) {
        ASSERT_EQ(this->lastSerialOutData[i], expectedPattern[i]) << "payload byte " << i;
    }
}

TEST_F(WasmSequencerTester, SerialOutInvalidPortTraps) {
    REQUIREMENT("WASM-SEQ-019");
    // serial_send with an out-of-range port index is rejected in the host function with a
    // trap before any port invocation.
    StagedAsset file_asset(*this, "serial_out_badport.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 201, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_HostFunctionInvalidPort_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidPort(0, WasmSequencer_HostFunction::SERIAL_OUT, 5, 5);
    this->assertSequenceFailureCount(1);
    ASSERT_EQ(this->serialOutCount, static_cast<U32>(0));
}

TEST_F(WasmSequencerTester, SerialOutPayloadTooLargeTraps) {
    REQUIREMENT("WASM-SEQ-019");
    // serial_send with a payload larger than MAX_SERIAL_OUT_SIZE is rejected in the host
    // function with a trap (BufferTooLarge) before any port invocation.
    StagedAsset file_asset(*this, "serial_out_toobig.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 202, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_BufferTooLarge_SIZE(1);
    ASSERT_EVENTS_BufferTooLarge(0, WasmSequencer_HostFunction::SERIAL_OUT, 300, SERIAL_OUT_MAX_SIZE);
    this->assertSequenceFailureCount(1);
    ASSERT_EQ(this->serialOutCount, static_cast<U32>(0));
}

TEST_F(WasmSequencerTester, SerialOutBadPointerFails) {
    REQUIREMENT("WASM-SEQ-019");
    // serial_send with an out-of-bounds data pointer: spacewasm_mem_read fails ->
    // HostFunctionInvalidPointer(SERIAL_OUT) -> stmtFailure -> IDLE. The port is
    // never invoked.
    StagedAsset file_asset(*this, "serial_out_badptr.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 206, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_HostFunctionInvalidPointer_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidPointer(0, WasmSequencer_HostFunction::SERIAL_OUT,
                                             WasmSequencer_Status::ERR_MEM_OUT_OF_BOUNDS);
    this->assertSequenceFailureCount(1);
    ASSERT_EQ(this->serialOutCount, static_cast<U32>(0));
}

TEST_F(WasmSequencerTester, SerialOutDisconnectedPortTraps) {
    REQUIREMENT("WASM-SEQ-019");
    // serial_send to an in-range but DISCONNECTED port is rejected in the host function with a
    // trap (HostFunctionInvalidPort) before any invocation. The guest targets port index 3,
    // which we leave unconnected.
    this->disconnectSerialOut(3);

    StagedAsset file_asset(*this, "serial_out_port3.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 210, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_HostFunctionInvalidPort_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidPort(0, WasmSequencer_HostFunction::SERIAL_OUT, 3, 5);
    this->assertSequenceFailureCount(1);
    ASSERT_EQ(this->serialOutCount, static_cast<U32>(0));
}

TEST_F(WasmSequencerTester, SerialOutSendFailureFailsSequence) {
    REQUIREMENT("WASM-SEQ-016");
    // If the connected serial output port reports a serialization failure, the host emits
    // SerialPortSendFailed and fails the sequence. The normal tester InputSerializePort always
    // returns OK, so we re-point serialOut[3] at a stub that returns FW_SERIALIZE_NO_ROOM_LEFT.
    FailingSerialInputPort failingPort;
    this->connectSerialOutTo(3, failingPort);

    StagedAsset file_asset(*this, "serial_out_port3.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 211, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_SerialPortSendFailed_SIZE(1);
    ASSERT_EVENTS_SerialPortSendFailed(0, WasmSequencer_HostFunction::SERIAL_OUT,
                                       static_cast<I32>(Fw::FW_SERIALIZE_NO_ROOM_LEFT));
    this->assertSequenceFailureCount(1);
}

// ----------------------------------------------------------------------
// Host functions: SERIAL_RECV (read from the inbound serialIn queue)
// ----------------------------------------------------------------------

TEST_F(WasmSequencerTester, SerialRecvBlockingDeliversMessageAtDataPtr) {
    REQUIREMENT("WASM-SEQ-017");
    // Pre-load a 4-byte message on serialIn[2], then RUN a guest that blocking-receives it.
    // The guest asserts (via unreachable) that the payload lands exactly at data_ptr (not
    // data_ptr+4), that actual_size_ptr holds 4, and that the bytes just before/after are
    // untouched -- a clean SequenceSucceeded proves the round trip with correct offsets.
    const U8 msg[4] = {0xAA, 0xBB, 0xCC, 0xDD};
    this->enqueueSerialIn(2, msg, sizeof msg);

    StagedAsset file_asset(*this, "serial_recv.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 300, file, BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
}

TEST_F(WasmSequencerTester, SerialRecvBlocksThenWakesOnMessage) {
    REQUIREMENT("WASM-SEQ-017");
    // With an empty queue, a blocking serial_recv parks in AWAITING_RESPONSE.WAITING. When a
    // message subsequently arrives on serialIn[2], the serialInMessage signal wakes the
    // engine, the payload is dequeued into guest memory, and the sequence completes.
    StagedAsset file_asset(*this, "serial_recv.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 301, file, BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_AWAITING_RESPONSE_WAITING);
    ASSERT_EQ(this->getPendingHostFunctionKind(), WasmSequencer_HostFunction::SERIAL_RECV);

    // Deliver the message the guest is waiting for.
    const U8 msg[4] = {0xAA, 0xBB, 0xCC, 0xDD};
    Fw::LinearBufferTemplate<SERIAL_OUT_MAX_SIZE> in(msg, sizeof msg);
    this->invoke_to_serialIn(2, in);
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
}

TEST_F(WasmSequencerTester, SerialRecvMultiChunkMessage) {
    REQUIREMENT("WASM-SEQ-017");
    // A 40-byte message exercises the chunked copy path in dequeueSerialAndResume (one full
    // 32-byte chunk + an 8-byte partial). The guest validates the ramp payload landed at
    // data_ptr with the correct length, proving the multi-chunk copy is byte-accurate.
    U8 msg[40];
    for (FwSizeType i = 0; i < sizeof msg; i++) {
        msg[i] = static_cast<U8>(i + 1);
    }
    this->enqueueSerialIn(2, msg, sizeof msg);

    StagedAsset file_asset(*this, "serial_recv_big.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 302, file, BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
}

TEST_F(WasmSequencerTester, SerialRecvExactChunkMultipleMessage) {
    REQUIREMENT("WASM-SEQ-017");
    // A message whose payload is exactly CHUNK_SIZE (32 bytes) is the boundary case for the
    // chunked copy loop: the full-chunk loop must consume all 32 bytes, leaving zero for the
    // partial-chunk branch. A clean finish proves the loop bound handles the exact multiple.
    U8 msg[32];
    for (FwSizeType i = 0; i < sizeof msg; i++) {
        msg[i] = static_cast<U8>(i + 1);
    }
    this->enqueueSerialIn(2, msg, sizeof msg);

    StagedAsset file_asset(*this, "serial_recv_chunk32.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 303, file, BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
}

TEST_F(WasmSequencerTester, SerialRecvNonBlockingEmptyReturnsEmptyStatus) {
    REQUIREMENT("WASM-SEQ-017");
    // A NONBLOCKING serial_recv on an empty queue does not park: the host resumes the guest
    // immediately with status 1 (EMPTY) and writes nothing into the data buffer. The guest
    // asserts both, so a clean finish proves the empty-nonblocking fast path.
    StagedAsset file_asset(*this, "serial_recv_nonblock_empty.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 304, file, BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
}

TEST_F(WasmSequencerTester, SerialRecvInvalidPortTraps) {
    REQUIREMENT("WASM-SEQ-019");
    // serial_recv with an out-of-range port index is rejected in the host function with a
    // trap before parking to wait.
    StagedAsset file_asset(*this, "serial_recv_badport.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 305, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_HostFunctionInvalidPort_SIZE(1);
    // Requested index 5 is out of range; numPorts == NUM_SERIALIN_INPUT_PORTS == 5.
    ASSERT_EVENTS_HostFunctionInvalidPort(0, WasmSequencer_HostFunction::SERIAL_RECV, 5, 5);
    this->assertSequenceFailureCount(1);
}

TEST_F(WasmSequencerTester, SerialRecvInvalidBlockingTypeTraps) {
    REQUIREMENT("WASM-SEQ-019");
    // serial_recv with an out-of-range block_type (256) must trap. 256's low byte is 0, so a
    // truncated-U8 validation would wrongly accept it as BLOCKING; the host must validate the
    // full-width value and emit InvalidBlockingTypeValue instead.
    StagedAsset file_asset(*this, "serial_recv_badblock.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 306, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_InvalidBlockingTypeValue_SIZE(1);
    ASSERT_EVENTS_InvalidBlockingTypeValue(0, 256);
    this->assertSequenceFailureCount(1);
}

TEST_F(WasmSequencerTester, SerialRecvMessageLargerThanGuestBufferFails) {
    REQUIREMENT("WASM-SEQ-019");
    // The guest declares an 8-byte buffer (data_size = 4 in the module) but the injected
    // message is 8 bytes -- larger than the guest buffer. The host must fail the host call
    // (BufferTooSmall) rather than overflow guest memory, and leave the message on the queue.
    const U8 msg[8] = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88};
    this->enqueueSerialIn(2, msg, sizeof msg);

    StagedAsset file_asset(*this, "serial_recv_toobig.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 307, file, BLOCK);
    // The sequence starts and ends in IDLE (it fails on recv), so dispatchUntilControllerState
    // would be a no-op; drain the queue explicitly instead.
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_BufferTooSmall_SIZE(1);
    // Guest buffer capacity (4) is smaller than the queued message (8).
    ASSERT_EVENTS_BufferTooSmall(0, WasmSequencer_HostFunction::SERIAL_RECV, 4, 8);
    this->assertSequenceFailureCount(1);
}

TEST_F(WasmSequencerTester, SerialRecvBadPointerFails) {
    REQUIREMENT("WASM-SEQ-019");
    // A blocking serial_recv with an out-of-bounds actual_size_ptr: when the host dequeues a
    // delivered message, the first spacewasm_mem_write (of the size to actual_size_ptr) fails
    // -> HostFunctionInvalidPointer(SERIAL_RECV, ERR_MEM_OUT_OF_BOUNDS) -> stmtFailure -> IDLE.
    // This also proves the failure event reports the real spacewasm status, not a stale OK.
    const U8 msg[4] = {0x11, 0x22, 0x33, 0x44};
    this->enqueueSerialIn(2, msg, sizeof msg);

    StagedAsset file_asset(*this, "serial_recv_badptr.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 308, file, BLOCK);
    // The sequence starts and ends in IDLE (it fails on recv), so dispatchUntilControllerState
    // would be a no-op; drain the queue explicitly instead.
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_HostFunctionInvalidPointer_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidPointer(0, WasmSequencer_HostFunction::SERIAL_RECV,
                                             WasmSequencer_Status::ERR_MEM_OUT_OF_BOUNDS);
    this->assertSequenceFailureCount(1);
}

TEST_F(WasmSequencerTester, SerialRecvBadDataPointerPartialChunkFails) {
    REQUIREMENT("WASM-SEQ-019");
    // actual_size_ptr is valid, so the size write succeeds, but data_ptr is out of bounds.
    // With a small (4-byte) message the payload copy runs through the final partial-chunk
    // branch, whose spacewasm_mem_write fails -> HostFunctionInvalidPointer(SERIAL_RECV) ->
    // stmtFailure -> IDLE. Covers the partial-chunk write-failure path (distinct from the
    // actual_size_ptr write failure above).
    const U8 msg[4] = {0x11, 0x22, 0x33, 0x44};
    this->enqueueSerialIn(2, msg, sizeof msg);

    StagedAsset file_asset(*this, "serial_recv_baddata.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 309, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_HostFunctionInvalidPointer_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidPointer(0, WasmSequencer_HostFunction::SERIAL_RECV,
                                             WasmSequencer_Status::ERR_MEM_OUT_OF_BOUNDS);
    this->assertSequenceFailureCount(1);
}

TEST_F(WasmSequencerTester, SerialRecvBadDataPointerFullChunkFails) {
    REQUIREMENT("WASM-SEQ-019");
    // Same as above but with a 40-byte message so the copy takes the multi-chunk path: the
    // FIRST full 32-byte chunk write to the OOB data_ptr fails, covering the full-chunk
    // write-failure branch (distinct from the final partial-chunk branch).
    U8 msg[40];
    for (FwSizeType i = 0; i < sizeof msg; i++) {
        msg[i] = static_cast<U8>(i + 1);
    }
    this->enqueueSerialIn(2, msg, sizeof msg);

    StagedAsset file_asset(*this, "serial_recv_baddata_big.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 310, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_HostFunctionInvalidPointer_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidPointer(0, WasmSequencer_HostFunction::SERIAL_RECV,
                                             WasmSequencer_Status::ERR_MEM_OUT_OF_BOUNDS);
    this->assertSequenceFailureCount(1);
}

// ----------------------------------------------------------------------
// serialIn inbound queue: enqueue framing and queue-full behavior (white-box)
// ----------------------------------------------------------------------

TEST_F(WasmSequencerTester, SerialInEnqueueFramesRawSizePrefixedMessages) {
    REQUIREMENT("WASM-SEQ-017");
    // serialIn_handler must enqueue each message as a raw [U32 size][payload] frame using the
    // raw CircularBuffer::serialize overload (no length token). Enqueue two messages and
    // verify the queue holds exactly (4 + size) bytes per frame and the raw big-endian size
    // prefix of the first frame reads back correctly -- catching a wrong serialize overload.
    const U8 msgA[5] = {0x01, 0x02, 0x03, 0x04, 0x05};
    const U8 msgB[3] = {0xAA, 0xBB, 0xCC};

    Fw::LinearBufferTemplate<SERIAL_OUT_MAX_SIZE> a(msgA, sizeof msgA);
    Fw::LinearBufferTemplate<SERIAL_OUT_MAX_SIZE> b(msgB, sizeof msgB);
    this->invoke_to_serialIn(0, a);
    this->invoke_to_serialIn(0, b);
    this->dispatchAll();

    Types::CircularBuffer& queue = this->serialInQueue(0);
    const FwSizeType expected = (sizeof(U32) + sizeof msgA) + (sizeof(U32) + sizeof msgB);
    ASSERT_EQ(queue.get_allocated_size(), expected);

    // The first frame's size prefix (big-endian U32, matching peek(U32)) reads back as msgA's
    // length, and the first payload byte follows immediately after the 4-byte prefix.
    U32 firstSize = 0;
    ASSERT_EQ(queue.peek(firstSize), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(firstSize, static_cast<U32>(sizeof msgA));
    U8 firstPayloadByte = 0;
    ASSERT_EQ(queue.peek(firstPayloadByte, sizeof(U32)), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(firstPayloadByte, msgA[0]);
}

TEST_F(WasmSequencerTester, SerialInQueueFullDropsOldest) {
    REQUIREMENT("WASM-SEQ-017");
    // The tester configures serialIn[0] with DROP_OLDEST (see WasmSequencerTester ctor). Fill the
    // queue near capacity, then push a message that does not fit; the handler drops whole frames
    // from the front until the new message fits. Verify the newest message survives and the total
    // never exceeds capacity.
    Types::CircularBuffer& queue = this->serialInQueue(0);
    const FwSizeType capacity = queue.get_capacity();

    // Each frame is (4 + payload) bytes. Use ~1/3-capacity payloads so three frames nearly
    // fill the queue and a fourth forces at least one drop.
    const FwSizeType payload = (capacity / 3) - sizeof(U32);
    U8 buf[SERIAL_OUT_MAX_SIZE];

    for (U32 n = 0; n < 3; n++) {
        for (FwSizeType i = 0; i < payload; i++) {
            buf[i] = static_cast<U8>(n);  // frame n filled with byte value n
        }
        Fw::LinearBufferTemplate<SERIAL_OUT_MAX_SIZE> m(buf, payload);
        this->invoke_to_serialIn(0, m);
        this->dispatchAll();
    }
    const FwSizeType beforeFree = queue.get_free_size();

    // Push a fourth frame (byte value 3) that cannot fit alongside all three -> DROP_OLDEST.
    for (FwSizeType i = 0; i < payload; i++) {
        buf[i] = static_cast<U8>(3);
    }
    Fw::LinearBufferTemplate<SERIAL_OUT_MAX_SIZE> m(buf, payload);
    this->invoke_to_serialIn(0, m);
    this->dispatchAll();

    // The frame did not fit before the drop, but the queue still holds it now and stays within
    // capacity -- the oldest frame(s) were dropped to make room.
    ASSERT_LT(beforeFree, sizeof(U32) + payload);
    ASSERT_LE(queue.get_allocated_size(), capacity);

    // The oldest surviving frame is no longer frame 0: its size prefix is intact and its first
    // payload byte identifies which frame now sits at the front (frame 1 or later, never 0).
    U32 frontSize = 0;
    ASSERT_EQ(queue.peek(frontSize), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(frontSize, static_cast<U32>(payload));
    U8 frontByte = 0;
    ASSERT_EQ(queue.peek(frontByte, sizeof(U32)), Fw::FW_SERIALIZE_OK);
    ASSERT_GT(frontByte, static_cast<U8>(0)) << "oldest frame (byte 0) should have been dropped";
}

TEST_F(WasmSequencerTester, SerialInOversizedFrameDroppedNotAsserted) {
    REQUIREMENT("WASM-SEQ-017");
    // serialIn is fed by external hardware/ground data, so a frame larger than the
    // queue could EVER hold (payload > capacity minus the 4-byte length header) must be
    // dropped with a warning rather than asserting and crashing flight software.
    Types::CircularBuffer& queue = this->serialInQueue(0);
    const FwSizeType capacity = queue.get_capacity();
    const FwSizeType headerSize = sizeof(U32);
    const FwSizeType maxPayload = capacity - headerSize;

    // One byte too large to ever fit, so this is a reject (not a DROP_OLDEST eviction).
    const FwSizeType oversized = maxPayload + 1;
    ASSERT_LE(oversized, static_cast<FwSizeType>(SERIAL_OUT_MAX_SIZE));
    U8 payload[SERIAL_OUT_MAX_SIZE];
    for (FwSizeType i = 0; i < oversized; i++) {
        payload[i] = static_cast<U8>(i);
    }

    this->enqueueSerialIn(0, payload, oversized);

    // Nothing was enqueued and the component did not assert; the oversized frame was
    // reported and dropped.
    ASSERT_EQ(queue.get_allocated_size(), static_cast<FwSizeType>(0));
    ASSERT_EVENTS_SerialInFrameTooLarge_SIZE(1);
    ASSERT_EVENTS_SerialInFrameTooLarge(0, 0, static_cast<U32>(oversized), static_cast<U32>(maxPayload));

    // The queue is still usable: a normally-sized frame enqueues afterward and no
    // further drop is reported.
    const U8 ok[4] = {0x01, 0x02, 0x03, 0x04};
    this->enqueueSerialIn(0, ok, sizeof ok);
    ASSERT_EQ(queue.get_allocated_size(), static_cast<FwSizeType>(sizeof(U32) + sizeof ok));
    ASSERT_EVENTS_SerialInFrameTooLarge_SIZE(1);
}

TEST_F(WasmSequencerTester, SerialInMaxSizeFrameEnqueued) {
    REQUIREMENT("WASM-SEQ-017");
    // The exact-fit boundary: a payload of (capacity - header) is the largest frame
    // that fits and MUST be enqueued, not dropped. Guards the '>' drop guard against
    // regressing to '>=' (which would reject the maximum legal frame).
    Types::CircularBuffer& queue = this->serialInQueue(0);
    const FwSizeType capacity = queue.get_capacity();
    const FwSizeType headerSize = sizeof(U32);
    const FwSizeType maxPayload = capacity - headerSize;

    U8 payload[SERIAL_OUT_MAX_SIZE];
    for (FwSizeType i = 0; i < maxPayload; i++) {
        payload[i] = static_cast<U8>(i);
    }

    this->enqueueSerialIn(0, payload, maxPayload);

    // Enqueued as a single [U32 size][payload] frame that fills the queue exactly, with
    // no oversized-frame warning.
    ASSERT_EVENTS_SerialInFrameTooLarge_SIZE(0);
    ASSERT_EQ(queue.get_allocated_size(), capacity);
    U32 framedSize = 0;
    ASSERT_EQ(queue.peek(framedSize), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(framedSize, static_cast<U32>(maxPayload));
}

TEST_F(WasmSequencerTester, SerialInQueueFullDropsNewest) {
    REQUIREMENT("WASM-SEQ-017");
    // Per-instance queue-full behavior: override serialIn[1] to DROP_NEWEST (the tester configures
    // every port as DROP_OLDEST). Fill the queue near capacity,
    // then push a frame that does not fit; DROP_NEWEST discards the NEW frame and leaves the
    // existing frames (and their order) untouched -- the opposite of the DROP_OLDEST test above.
    this->setSerialInFullBehavior(1, WasmSequencer::SerialInQueueFullBehavior::DROP_NEWEST);

    Types::CircularBuffer& queue = this->serialInQueue(1);
    const FwSizeType capacity = queue.get_capacity();

    // Three ~1/3-capacity frames (byte values 0,1,2) nearly fill the queue; a fourth cannot fit.
    const FwSizeType payload = (capacity / 3) - sizeof(U32);
    U8 buf[SERIAL_OUT_MAX_SIZE];
    for (U32 n = 0; n < 3; n++) {
        for (FwSizeType i = 0; i < payload; i++) {
            buf[i] = static_cast<U8>(n);
        }
        Fw::LinearBufferTemplate<SERIAL_OUT_MAX_SIZE> m(buf, payload);
        this->invoke_to_serialIn(1, m);
        this->dispatchAll();
    }
    const FwSizeType allocatedBefore = queue.get_allocated_size();

    // Push a fourth frame (byte value 3) that cannot fit alongside the three -> DROP_NEWEST.
    for (FwSizeType i = 0; i < payload; i++) {
        buf[i] = static_cast<U8>(3);
    }
    Fw::LinearBufferTemplate<SERIAL_OUT_MAX_SIZE> m(buf, payload);
    this->invoke_to_serialIn(1, m);
    this->dispatchAll();

    // Nothing evicted, nothing added: the queue is byte-for-byte what it was before the 4th frame.
    ASSERT_EQ(queue.get_allocated_size(), allocatedBefore);
    // The oldest surviving frame is still frame 0 (DROP_OLDEST would have evicted it here).
    U32 frontSize = 0;
    ASSERT_EQ(queue.peek(frontSize), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(frontSize, static_cast<U32>(payload));
    U8 frontByte = 0xFF;
    ASSERT_EQ(queue.peek(frontByte, sizeof(U32)), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(frontByte, static_cast<U8>(0)) << "DROP_NEWEST must not evict the oldest frame";
    // A frame that fits the empty queue is not the oversized-frame path, so no warning is emitted.
    ASSERT_EVENTS_SerialInFrameTooLarge_SIZE(0);
}

TEST_F(WasmSequencerTester, SerialInZeroSizeQueueDropsFramesWithoutCrashing) {
    REQUIREMENT("WASM-SEQ-017");
    // A serialIn port configured with size 0 gets no queue (configure() skips setup()), leaving a
    // capacity-0 CircularBuffer. Inbound frames on that index -- which come from external hardware
    // or ground -- must be dropped with a warning, never asserting or dereferencing a null store.
    this->unsetupSerialInQueue(3);
    Types::CircularBuffer& queue = this->serialInQueue(3);
    ASSERT_EQ(queue.get_capacity(), static_cast<FwSizeType>(0));

    const U8 msg[4] = {0x01, 0x02, 0x03, 0x04};
    this->enqueueSerialIn(3, msg, sizeof msg);  // invokes serialIn[3] + dispatches; must not crash

    // Nothing was enqueued and the frame was reported too large for the (zero) capacity. The
    // reported max-payload is clamped to 0 (a capacity-0 queue holds nothing); it must NOT wrap to
    // a huge value via unsigned (capacity - headerSize) underflow.
    ASSERT_EQ(queue.get_allocated_size(), static_cast<FwSizeType>(0));
    ASSERT_EVENTS_SerialInFrameTooLarge_SIZE(1);
    ASSERT_EVENTS_SerialInFrameTooLarge(0, /* portNum */ 3, /* payloadSize */ 4, /* maxPayload */ 0);
}

// ----------------------------------------------------------------------
// configure() config-space coverage (WasmSequencerConfigTester defers configure()
// so each test supplies its own WasmSequencer::Config (via standardConfig())). Exercises the per-config branches --
// distinct serialIn sizes/behaviors, serialOut buffer sizing -- and the
// misconfiguration assert paths (death tests).
// ----------------------------------------------------------------------

TEST_F(WasmSequencerConfigTester, SerialInPerPortBehaviorsWiredByConfigure) {
    REQUIREMENT("WASM-SEQ-017");
    // configure() must wire each serialIn port index to its own size + full behavior. Configure
    // port 1 = DROP_NEWEST, port 2 = DROP_OLDEST (both 256 B), and port 3 = size 0 (no queue), then
    // confirm each port obeys its own configured policy.
    WasmSequencer::Config cfg = this->standardConfig();
    cfg.serialIn[1].fullBehavior = WasmSequencer::SerialInQueueFullBehavior::DROP_NEWEST;
    cfg.serialIn[2].fullBehavior = WasmSequencer::SerialInQueueFullBehavior::DROP_OLDEST;
    cfg.serialIn[3].size = 0;
    this->configureWith(cfg);
    this->clearHistory();

    const FwSizeType capacity = this->serialInQueue(1).get_capacity();
    const FwSizeType payload = (capacity / 3) - sizeof(U32);
    U8 buf[256];

    // Fill ports 1 and 2 identically: three frames (bytes 0,1,2) that nearly fill, then a fourth
    // (byte 3) that cannot fit.
    for (FwIndexType port = 1; port <= 2; port++) {
        for (U8 n = 0; n < 4; n++) {
            for (FwSizeType i = 0; i < payload; i++) {
                buf[i] = n;
            }
            this->enqueueSerialIn(port, buf, payload);
        }
    }

    // Port 1 (DROP_NEWEST) discarded the 4th frame; its oldest frame (byte 0) survives at the front.
    U8 front1 = 0xFF;
    ASSERT_EQ(this->serialInQueue(1).peek(front1, sizeof(U32)), Fw::FW_SERIALIZE_OK);
    ASSERT_EQ(front1, static_cast<U8>(0)) << "port 1 (DROP_NEWEST) must keep its oldest frame";

    // Port 2 (DROP_OLDEST) evicted its oldest frame(s); the front advanced past byte 0.
    U8 front2 = 0xFF;
    ASSERT_EQ(this->serialInQueue(2).peek(front2, sizeof(U32)), Fw::FW_SERIALIZE_OK);
    ASSERT_GT(front2, static_cast<U8>(0)) << "port 2 (DROP_OLDEST) must evict its oldest frame";

    // Port 3 (size 0) has no queue: an inbound frame is dropped with a too-large warning.
    const U8 msg[4] = {0xAA, 0xBB, 0xCC, 0xDD};
    this->enqueueSerialIn(3, msg, sizeof msg);
    ASSERT_EQ(this->serialInQueue(3).get_allocated_size(), static_cast<FwSizeType>(0));
    ASSERT_EVENTS_SerialInFrameTooLarge_SIZE(1);
}

TEST_F(WasmSequencerConfigTester, SerialOutUnconfiguredTrapsSend) {
    REQUIREMENT("WASM-SEQ-019");
    // A component configured with serialOutMax == 0 has no serialOut copy buffer; any serial_send
    // from a guest must trap (BufferTooLarge, capacity 0) rather than forward a null-backed buffer.
    WasmSequencer::Config cfg = this->standardConfig();
    cfg.serialOutMax = 0;
    this->configureWith(cfg);
    this->clearHistory();

    StagedAsset file_asset(*this, "serial_out.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 500, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_BufferTooLarge_SIZE(1);
    ASSERT_EVENTS_BufferTooLarge(0, WasmSequencer_HostFunction::SERIAL_OUT, 8, 0);
    this->assertSequenceFailureCount(1);
    ASSERT_EQ(this->serialOutCount, static_cast<U32>(0));
}

TEST_F(WasmSequencerConfigTester, SerialOutBufferSizeFromConfig) {
    REQUIREMENT("WASM-SEQ-019");
    // The serialOut copy-buffer size (the BufferTooLarge threshold) comes from per-instance config.
    // Configure a 4-byte serialOut buffer; the guest's 8-byte serial_send is rejected.
    WasmSequencer::Config cfg = this->standardConfig();
    cfg.serialOutMax = 4;
    this->configureWith(cfg);
    this->clearHistory();

    StagedAsset file_asset(*this, "serial_out.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 501, file, BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_BufferTooLarge_SIZE(1);
    ASSERT_EVENTS_BufferTooLarge(0, WasmSequencer_HostFunction::SERIAL_OUT, 8, 4);
    ASSERT_EQ(this->serialOutCount, static_cast<U32>(0));
}

TEST_F(WasmSequencerConfigTester, DecoderControlFramesBoundBlockNesting) {
    REQUIREMENT("WASM-SEQ-003");
    // deep_blocks.wasm nests 16 blocks and so needs 17 validator control frames (the function body
    // counts as one). One frame short, the load is rejected gracefully (ERR_OUT_OF_MEMORY, store
    // rebuilt) rather than overrunning the scratch storage; a shallow module still loads afterwards
    // on the rebuilt store.
    WasmSequencer::Config cfg = this->standardConfig();
    cfg.maxDecoderControlFrames = 16;
    this->configureWith(cfg);
    this->clearHistory();

    StagedAsset deep_asset(*this, "deep_blocks.wasm");
    this->sendCmd_LOAD(0, 510, deep_asset.file(), Fw::CmdStringArg(""));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_ModuleLoadFailed_SIZE(1);
    ASSERT_EVENTS_ModuleLoadFailed(0, WasmSequencer_Status::ERR_OUT_OF_MEMORY,
                                   WasmSequencer_ChecksumStatus::CHECKSUM_MATCH);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 510, Fw::CmdResponse::EXECUTION_ERROR);

    StagedAsset empty_asset(*this, "empty.wasm");
    this->sendCmd_LOAD(0, 511, empty_asset.file(), Fw::CmdStringArg(""));
    this->dispatchAll();
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_CMD_RESPONSE(1, OPCODE_LOAD, 511, Fw::CmdResponse::OK);
}

TEST_F(WasmSequencerConfigTester, DecoderControlFramesExactFitLoads) {
    REQUIREMENT("WASM-SEQ-003");
    // Exactly the 17 control frames deep_blocks.wasm needs is enough to load it.
    WasmSequencer::Config cfg = this->standardConfig();
    cfg.maxDecoderControlFrames = 17;
    this->configureWith(cfg);
    this->clearHistory();

    StagedAsset deep_asset(*this, "deep_blocks.wasm");
    this->sendCmd_LOAD(0, 517, deep_asset.file(), Fw::CmdStringArg(""));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_ModuleLoadFailed_SIZE(0);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 517, Fw::CmdResponse::OK);
}

TEST_F(WasmSequencerConfigTester, DecoderOperandsBoundOperandStack) {
    REQUIREMENT("WASM-SEQ-003");
    // deep_operands.wasm holds 40 operands live at once. One operand slot short, the load is
    // rejected gracefully with ERR_OUT_OF_MEMORY.
    WasmSequencer::Config cfg = this->standardConfig();
    cfg.maxDecoderOperands = 39;
    this->configureWith(cfg);
    this->clearHistory();

    StagedAsset file_asset(*this, "deep_operands.wasm");
    this->sendCmd_LOAD(0, 512, file_asset.file(), Fw::CmdStringArg(""));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_ModuleLoadFailed_SIZE(1);
    ASSERT_EVENTS_ModuleLoadFailed(0, WasmSequencer_Status::ERR_OUT_OF_MEMORY,
                                   WasmSequencer_ChecksumStatus::CHECKSUM_MATCH);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 512, Fw::CmdResponse::EXECUTION_ERROR);
}

TEST_F(WasmSequencerConfigTester, DecoderOperandsExactFitLoads) {
    REQUIREMENT("WASM-SEQ-003");
    // Exactly the 40 operand slots deep_operands.wasm needs is enough to load it.
    WasmSequencer::Config cfg = this->standardConfig();
    cfg.maxDecoderOperands = 40;
    this->configureWith(cfg);
    this->clearHistory();

    StagedAsset file_asset(*this, "deep_operands.wasm");
    this->sendCmd_LOAD(0, 518, file_asset.file(), Fw::CmdStringArg(""));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_ModuleLoadFailed_SIZE(0);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 518, Fw::CmdResponse::OK);
}

TEST_F(WasmSequencerConfigTester, ZeroDecoderOperandsAsserts) {
    REQUIREMENT("WASM-SEQ-003");
    // Zero operand slots is a misconfiguration; configure() rejects it up front with an assert
    // instead of leaving the operand storage unallocated.
    WasmSequencer::Config cfg = this->standardConfig();
    cfg.maxDecoderOperands = 0;
    ASSERT_DEATH_IF_SUPPORTED(this->configureWith(cfg), "Assert: ");
}

TEST_F(WasmSequencerConfigTester, ZeroDecoderControlFramesAsserts) {
    REQUIREMENT("WASM-SEQ-003");
    // Every function body needs one control frame, so zero frames could never load a module; configure()
    // rejects the misconfiguration up front.
    WasmSequencer::Config cfg = this->standardConfig();
    cfg.maxDecoderControlFrames = 0;
    ASSERT_DEATH_IF_SUPPORTED(this->configureWith(cfg), "Assert: ");
}

TEST_F(WasmSequencerConfigTester, DefaultDecoderLimitsLoadDeepModules) {
    REQUIREMENT("WASM-SEQ-001");
    // The default decoder limits (64 control frames / 256 operands, matching spacewasm's own
    // defaults) accept both deep fixtures.
    this->configureWith(this->standardConfig());
    this->clearHistory();

    StagedAsset blocks_asset(*this, "deep_blocks.wasm");
    this->sendCmd_LOAD(0, 513, blocks_asset.file(), Fw::CmdStringArg("blocks"));
    this->dispatchAll();
    StagedAsset operands_asset(*this, "deep_operands.wasm");
    this->sendCmd_LOAD(0, 514, operands_asset.file(), Fw::CmdStringArg("operands"));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_ModuleLoadFailed_SIZE(0);
    ASSERT_CMD_RESPONSE(0, OPCODE_LOAD, 513, Fw::CmdResponse::OK);
    ASSERT_CMD_RESPONSE(1, OPCODE_LOAD, 514, Fw::CmdResponse::OK);
}

// Requirement: none (harness / non-requirement robustness check)
TEST_F(WasmSequencerConfigTester, ConfigureTwiceAsserts) {
    // configure() is one-shot: a second call (which would leak the first pools and rebind a live
    // store) trips the FW_ASSERT(m_wasm == nullptr) guard.
    this->configureWith(this->standardConfig());
    ASSERT_DEATH_IF_SUPPORTED(this->configureWith(this->standardConfig()), "Assert: ");
}

TEST_F(WasmSequencerConfigTester, ConfigureTooManyDynamicPagesAsserts) {
    REQUIREMENT("WASM-SEQ-003");
    // Requesting more dynamic pages than the process-wide maximum (SPACEWASM_MAX_PAGES backs the
    // per-instance page-pointer array) is a misconfiguration caught up front by configure().
    WasmSequencer::Config cfg = this->standardConfig();
    cfg.heapPages = Svc::WasmSequencerConfig::SPACEWASM_MAX_PAGES + 1;
    ASSERT_DEATH_IF_SUPPORTED(this->configureWith(cfg), "Assert: ");
}

TEST_F(WasmSequencerConfigTester, ConfigureStackTooLargeForPoolAsserts) {
    REQUIREMENT("WASM-SEQ-003");
    // A Wasm stack far larger than the dynamic pool can back makes store creation fail, tripping
    // the "dynamic memory too small" assertion in createStore().
    WasmSequencer::Config cfg = this->standardConfig();
    cfg.stackSize = 1u << 20;  // 1 MiB stack vs a 4-page (32 KiB) dynamic pool
    ASSERT_DEATH_IF_SUPPORTED(this->configureWith(cfg), "Assert: ");
}

TEST_F(WasmSequencerConfigTester, PageFreeThenReAllocPoisonAsserts) {
    REQUIREMENT("WASM-SEQ-003");
    // Verifies the dynamic-page allocator's safety guard: because spacewasm frees pages in
    // forward-scan (non-LIFO) order, the bump allocator poisons the pool on any free so a later
    // allocation aborts (fail-fast) instead of potentially handing back a still-live page. This is
    // the mechanism that prevents the live-page aliasing / heap-corruption class of bug.
    this->configureWith(this->standardConfig());
    ASSERT_DEATH_IF_SUPPORTED(this->pokePageFreeThenReAlloc(), "Assert: ");
}

TEST_F(WasmSequencerConfigTester, SerialInQueueFullBehaviorAssertAborts) {
    REQUIREMENT("WASM-SEQ-017");
    // A serialIn port configured with the ASSERT full-behavior fails fast (aborts) when a frame
    // cannot fit, instead of dropping it (DROP_OLDEST/DROP_NEWEST).
    WasmSequencer::Config cfg = this->standardConfig();
    cfg.serialIn[2].size = 32;
    cfg.serialIn[2].fullBehavior = WasmSequencer::SerialInQueueFullBehavior::ASSERT;
    this->configureWith(cfg);

    // One 24-byte frame (4-byte header + 20-byte payload) fits the 32-byte queue.
    const U8 frame[20] = {0};
    this->enqueueSerialIn(2, frame, sizeof frame);

    // A second identical frame cannot fit the remaining 8 bytes -> ASSERT behavior aborts.
    ASSERT_DEATH_IF_SUPPORTED(this->enqueueSerialIn(2, frame, sizeof frame), "Assert: ");
}

// ----------------------------------------------------------------------
// memory.grow (guest linear-memory realloc). The guest allocator is a bump pool; guestRealloc grows
// the top-of-bump allocation in place if it fits, else fails (guest sees memory.grow -> -1, no trap).
// End-to-end tests drive real guest modules; white-box tests exercise guestRealloc's branches directly.
// ----------------------------------------------------------------------

TEST_F(WasmSequencerTester, MemoryGrowSucceedsAndRegionUsable) {
    REQUIREMENT("WASM-SEQ-022");
    // A guest whose linear memory is the sole (last) guest allocation grows it in place, checks the
    // grow reported the previous size (1 page), writes/reads the new region, and exits cleanly.
    StagedAsset file_asset(*this, "mem_grow.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 600, file, BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 600, Fw::CmdResponse::OK);
    this->assertSequenceFailureCount(0);
}

TEST_F(WasmSequencerTester, MemoryGrowBeyondPoolReturnsMinusOneGracefully) {
    REQUIREMENT("WASM-SEQ-022");
    // A grow the guest pool cannot satisfy must fail gracefully: guestRealloc returns null and
    // memory.grow yields -1 to the guest (no trap). The module asserts it received -1 and exits clean.
    StagedAsset file_asset(*this, "mem_grow_toobig.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 601, file, BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 601, Fw::CmdResponse::OK);
    this->assertSequenceFailureCount(0);
    // The rejected grow is diagnosed: last allocation, but 1 + 4096 = 4097 B exceeds the pool.
    ASSERT_EVENTS_MemoryGrowRejected_SIZE(1);
    ASSERT_EVENTS_MemoryGrowRejected(0, WasmSequencer_MemoryGrowFailReason::INSUFFICIENT_POOL_SPACE,
                                     static_cast<U64>(4097));
}

TEST_F(WasmSequencerTester, GuestReallocGrowsLastAllocationInPlace) {
    REQUIREMENT("WASM-SEQ-022");
    // The top-of-bump allocation grows in place: same base pointer, offset advances by the delta.
    U8* a = this->wbGuestAlloc(100, 1);
    ASSERT_NE(a, nullptr);
    ASSERT_EQ(this->getGuestOffset(), static_cast<FwSizeType>(100));

    U8* grown = this->wbGuestRealloc(a, 100, 200, 1);
    ASSERT_EQ(grown, a);
    ASSERT_EQ(this->getGuestOffset(), static_cast<FwSizeType>(200));
    ASSERT_EVENTS_MemoryGrowRejected_SIZE(0);  // a successful grow emits no rejection event
}

TEST_F(WasmSequencerTester, GuestReallocRejectsNonLastAllocation) {
    REQUIREMENT("WASM-SEQ-022");
    // Only the top-of-bump allocation may grow. With another allocation after `a`, growing `a` must
    // fail (null) and leave the bump offset untouched.
    U8* a = this->wbGuestAlloc(100, 1);
    U8* b = this->wbGuestAlloc(50, 1);
    ASSERT_NE(a, nullptr);
    ASSERT_NE(b, nullptr);
    const FwSizeType offsetBefore = this->getGuestOffset();

    ASSERT_EQ(this->wbGuestRealloc(a, 100, 120, 1), nullptr);
    ASSERT_EQ(this->getGuestOffset(), offsetBefore);
    ASSERT_EVENTS_MemoryGrowRejected_SIZE(1);
    ASSERT_EVENTS_MemoryGrowRejected(0, WasmSequencer_MemoryGrowFailReason::NOT_LAST_ALLOCATION, static_cast<U64>(120));
}

TEST_F(WasmSequencerTester, GuestReallocRejectsGrowBeyondPool) {
    REQUIREMENT("WASM-SEQ-022");
    // Growing the last allocation past the end of the pool must fail (null) without moving the offset.
    U8* a = this->wbGuestAlloc(100, 1);
    ASSERT_NE(a, nullptr);
    const FwSizeType offsetBefore = this->getGuestOffset();
    const U32 tooBig = static_cast<U32>(this->guestPoolSize()) + 1;

    ASSERT_EQ(this->wbGuestRealloc(a, 100, tooBig, 1), nullptr);
    ASSERT_EQ(this->getGuestOffset(), offsetBefore);
    ASSERT_EVENTS_MemoryGrowRejected_SIZE(1);
    ASSERT_EVENTS_MemoryGrowRejected(0, WasmSequencer_MemoryGrowFailReason::INSUFFICIENT_POOL_SPACE,
                                     static_cast<U64>(tooBig));
}

TEST_F(WasmSequencerTester, GuestReallocExactFitToPoolEndSucceeds) {
    REQUIREMENT("WASM-SEQ-022");
    // Growing the last allocation to exactly fill the pool is allowed (the bound is <=, not <).
    U8* a = this->wbGuestAlloc(100, 1);
    ASSERT_NE(a, nullptr);
    const U32 exact = static_cast<U32>(this->guestPoolSize());

    U8* grown = this->wbGuestRealloc(a, 100, exact, 1);
    ASSERT_EQ(grown, a);
    ASSERT_EQ(this->getGuestOffset(), this->guestPoolSize());
    ASSERT_EVENTS_MemoryGrowRejected_SIZE(0);  // exact fit succeeds; no rejection event
}

TEST_F(WasmSequencerTester, GuestReallocRejectsFourGiBGrowWithoutTruncation) {
    REQUIREMENT("WASM-SEQ-022");
    // A wasm32 memory can grow to exactly 2^32 bytes. The realloc callback must NOT narrow the size
    // to U32 -- 2^32 aliases to 0, which would falsely succeed and make spacewasm zero-fill ~4 GiB
    // past the pool. Drive the raw size_t callback and require it to reject the request outright.
    U8* a = this->wbGuestAlloc(100, 1);
    ASSERT_NE(a, nullptr);
    const FwSizeType offsetBefore = this->getGuestOffset();

    // 2^32 exactly -- the value that narrows to 0 under a U32 cast. size_t must be 64-bit to hold it;
    // on a 32-bit host the truncation cannot occur, so there is nothing to guard against.
    if (sizeof(size_t) >= 8) {
        const size_t fourGiB = static_cast<size_t>(1ULL << 32);
        ASSERT_EQ(this->wbGuestReallocCallback(a, 100, fourGiB, 1), nullptr);
        ASSERT_EQ(this->getGuestOffset(), offsetBefore);  // bump cursor untouched
        ASSERT_EVENTS_MemoryGrowRejected_SIZE(1);
        ASSERT_EVENTS_MemoryGrowRejected(0, WasmSequencer_MemoryGrowFailReason::INSUFFICIENT_POOL_SPACE,
                                         static_cast<U64>(fourGiB));
    }
}

TEST_F(WasmSequencerTester, MemoryGrowFailsWhenNotLastAllocation) {
    REQUIREMENT("WASM-SEQ-022");
    // End-to-end multi-module scenario: module "a"'s linear memory is allocated first, then loading
    // module "b" allocates guest memory after it, so "a" is no longer the last bump allocation.
    // Invoking "a" (whose main does memory.grow) must fail the grow -- the guest sees -1 and exits
    // cleanly -- and the component emits MemoryGrowRejected(NOT_LAST_ALLOCATION) to diagnose it.
    StagedAsset a_asset(*this, "mem_grow_notlast.wasm");
    StagedAsset b_asset(*this, "mem_holder.wasm");

    // dispatchAll (not dispatchUntilControllerState(READY)) because the 2nd LOAD and the INVOKE both
    // start and end in READY -- dispatchUntilControllerState is a no-op there and would leave them
    // queued/undispatched.
    this->sendCmd_LOAD(0, 700, a_asset.file(), Fw::CmdStringArg("a"));
    this->dispatchAll();
    this->sendCmd_LOAD(0, 701, b_asset.file(), Fw::CmdStringArg("b"));
    this->dispatchAll();

    // Invoke "a": its memory (offset 0) is behind "b", so guestRealloc rejects the grow -> guest -1.
    this->sendCmd_INVOKE(0, 702, Fw::CmdStringArg("a"), BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);  // "a" received -1 and exited cleanly (no trap)
    this->assertSequenceFailureCount(0);
    // Diagnosed as not-the-last-allocation; "a" requested growth to 1 + 63 = 64 bytes.
    ASSERT_EVENTS_MemoryGrowRejected_SIZE(1);
    ASSERT_EVENTS_MemoryGrowRejected(0, WasmSequencer_MemoryGrowFailReason::NOT_LAST_ALLOCATION, static_cast<U64>(64));
}

// ----------------------------------------------------------------------
// End-to-end lifecycle: many loads/runs with failures interspersed, driving
// the controller through IDLE <-> READY <-> RUNNING repeatedly and checking
// that the store recovers from every failure mode and the cumulative counters
// track correctly across the whole session.
// ----------------------------------------------------------------------

TEST_F(WasmSequencerTester, LifecycleMultipleLoadsWithFailures) {
    REQUIREMENT("WASM-SEQ-003");
    REQUIREMENT("WASM-SEQ-021");
    // Tiny fuel so loop.wasm spins across many cycles and CANCEL lands mid-run.
    this->paramSet_INSTRUCTION_FUEL(static_cast<FwSizeType>(10), Fw::ParamValid::VALID);

    StagedAsset empty_asset(*this, "empty.wasm");
    const Fw::String& empty = empty_asset.file();
    StagedAsset unreachable_asset(*this, "unreachable.wasm");
    const Fw::String& unreachable = unreachable_asset.file();
    StagedAsset malformed_asset(*this, "malformed.wasm");
    const Fw::String& malformed = malformed_asset.file();
    StagedAsset loop_asset(*this, "loop.wasm");
    const Fw::String& loop = loop_asset.file();
    StagedAsset exit0_asset(*this, "exit0.wasm");
    const Fw::String& exit0 = exit0_asset.file();
    StagedAsset panic_asset(*this, "panic.wasm");
    const Fw::String& panic = panic_asset.file();

    // Sequence-success/cancel events map 1:1 with those modes, but the "failed"
    // telemetry counter aggregates two kinds of failure: an execution-failure event
    // (SequenceExited / SequencePanic / SequenceTrapped / SequenceHostFailure) and
    // ModuleLoadFailed (a load failure). Track the execution-failure event count
    // separately from the cumulative counter.
    U32 succeeded = 0;
    U32 cancelled = 0;
    U32 seqFailedEvents = 0;
    U32 failedCount = 0;  // telemetry SequencesFailed (execution + load failures)

    // 1. RUN empty -> success, land READY.
    this->sendCmd_RUN(0, 1, empty, BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);
    succeeded++;
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(succeeded);

    // 2. RUN unreachable from READY -> traps, store is torn down to IDLE. Proves a
    //    failure after a prior success returns to a clean IDLE (not a wedged store).
    this->sendCmd_RUN(0, 2, unreachable, BLOCK);
    this->dispatchUntilControllerState(ControllerState::IDLE);
    seqFailedEvents++;
    failedCount++;
    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    this->assertSequenceFailureCount(seqFailedEvents);

    // 3. LOAD empty from IDLE -> READY, but no run: counters unchanged.
    this->sendCmd_LOAD(0, 3, empty, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);
    ASSERT_EQ(this->controllerState(), ControllerState::READY);

    // 4. RUN malformed from READY -> load fails (resetStore then load). A failed
    //    load invalidates the store and returns to IDLE. It reports ModuleLoadFailed
    //    (not an execution-failure event) but still counts toward SequencesFailed.
    this->sendCmd_RUN(0, 4, malformed, BLOCK);
    this->dispatchUntilControllerState(ControllerState::IDLE);
    failedCount++;
    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_ModuleLoadFailed_SIZE(1);
    this->assertSequenceFailureCount(seqFailedEvents);  // unchanged: a load failure is not an execution-failure event

    // 5. RUN loop NO_BLOCK, then CANCEL mid-spin -> cancelled, back to IDLE.
    this->sendCmd_RUN(0, 5, loop, NO_BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_SPINNING);
    this->sendCmd_CANCEL(0, 6);
    this->dispatchUntilControllerState(ControllerState::IDLE);
    cancelled++;
    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_EVENTS_SequenceCancelled_SIZE(cancelled);

    // 6. RUN exit0 -> clean exit(0) counts as success, land READY. Proves the
    //    store recovered from the cancel.
    this->sendCmd_RUN(0, 7, exit0, BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);
    succeeded++;
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(succeeded);

    // 7. RUN panic from READY -> host panic, back to IDLE.
    this->sendCmd_RUN(0, 8, panic, BLOCK);
    this->dispatchUntilControllerState(ControllerState::IDLE);
    seqFailedEvents++;
    failedCount++;
    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    this->assertSequenceFailureCount(seqFailedEvents);

    // Cumulative counters across the whole session line up with the per-phase
    // tallies, and every command got exactly one response.
    this->flushTelemetry();
    ASSERT_TLM_SequencesSucceeded(0, static_cast<U64>(succeeded));
    ASSERT_TLM_SequencesFailed(0, static_cast<U64>(failedCount));
    ASSERT_TLM_SequencesCancelled(0, static_cast<U64>(cancelled));

    // Every RUN/LOAD command issued got an OK or EXECUTION_ERROR response.
    ASSERT_CMD_RESPONSE(0, OPCODE_RUN, 1, Fw::CmdResponse::OK);
    ASSERT_CMD_RESPONSE(1, OPCODE_RUN, 2, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_CMD_RESPONSE(2, OPCODE_LOAD, 3, Fw::CmdResponse::OK);
    ASSERT_CMD_RESPONSE(3, OPCODE_RUN, 4, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_CMD_RESPONSE(4, OPCODE_RUN, 5, Fw::CmdResponse::OK);  // NO_BLOCK: OK at load
    ASSERT_CMD_RESPONSE(5, OPCODE_CANCEL, 6, Fw::CmdResponse::OK);
    ASSERT_CMD_RESPONSE(6, OPCODE_RUN, 7, Fw::CmdResponse::OK);
    ASSERT_CMD_RESPONSE(7, OPCODE_RUN, 8, Fw::CmdResponse::EXECUTION_ERROR);
}

// spacewasm_panic is the #[panic_handler] the whole fprime_spacewasm staticlib
// registers (see spacewasm_c_api's "provide-panic-handler" feature): it fires on
// any internal Rust panic in the engine, not on a guest trap (that's the separate
// fprime_v1.panic host import exercised by panic.wasm above). It is declared
// `-> !` -- it must not return -- so its only contract to verify is that it
// reports the panic and maps it to an FSW assertion.
//
// A death test (fork + expect abort) would exercise this too, but the forked
// child's coverage counters are lost on abort() before gcov's atexit flush
// runs -- the lines would execute but never show as covered. Swap in the
// non-aborting ::Test::UnitTestAssert hook instead so the assert fires in this
// process and gcov sees it.
// Requirement: none (harness / non-requirement robustness check)
TEST_F(WasmSequencerTester, SpacewasmPanicBridgeAssertsFsw) {
    ::Test::UnitTestAssert assertHook;
    const char filename[] = "engine.rs";
    const char msg[] = "internal invariant violated";
    spacewasm_panic(reinterpret_cast<const U8*>(filename), sizeof(filename) - 1, 42, reinterpret_cast<const U8*>(msg),
                    sizeof(msg) - 1);
    ASSERT_TRUE(assertHook.assertFailed());

    ::Test::UnitTestAssert::File file;
    FwSizeType lineNo = 0, numArgs = 0;
    FwAssertArgType arg1 = 0, arg2 = 0, arg3 = 0, arg4 = 0, arg5 = 0, arg6 = 0;
    assertHook.retrieveAssert(file, lineNo, numArgs, arg1, arg2, arg3, arg4, arg5, arg6);
    ASSERT_NE(strstr(file.toChar(), "WasmSequencerHelpers.cpp"), nullptr);
}

// ----------------------------------------------------------------------
// GLOBAL_SET_* / GLOBAL_GET
//
// The global commands operate directly on the loaded store (they are plain
// async command handlers, not routed through the controller state machine).
// `globals.wasm` exports one mutable global of each Wasm 1.0 value type
// (g_i32=100, g_i64=1000, g_f32=1.5, g_f64=2.5) plus an immutable const
// (c_i32=7). The float initial/set values are all exactly representable so the
// generated ASSERT_EVENTS_GlobalValue{F32,F64} exact-equality checks hold.
//
// Status codes come straight from spacewasm_c_api::spacewasm_set_global /
// _get_global / _find_global / _find_module:
//   * unknown module / global / out-of-range index -> ERR_NOT_FOUND (7)
//   * set with a value tag != the global's type     -> ERR_GLOBAL_TYPE_MISMATCH (164)
//   * set an immutable (const) global (type matches) -> ERR_GLOBAL_IS_NOT_MUTABLE (150)
// Note set_global checks the type BEFORE mutability, so a const global written
// with a mismatched type surfaces the type-mismatch error, not the mutability one.
// ----------------------------------------------------------------------

// --- GLOBAL_GET: read the declared initial value of each typed global -------

TEST_F(WasmSequencerTester, GlobalGetReadsInitialI32) {
    REQUIREMENT("WASM-SEQ-023");
    StagedAsset file_asset(*this, "globals.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 60, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    // Unnamed LOAD -> module name is "" (see LOAD_cmdHandler). GET reads the
    // declared init value (100) and emits the typed value event.
    this->sendCmd_GLOBAL_GET(0, 61, Fw::CmdStringArg(""), Fw::CmdStringArg("g_i32"));
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_GlobalValueI32_SIZE(1);
    ASSERT_EVENTS_GlobalValueI32(0, "", "g_i32", 100);
    ASSERT_EVENTS_GlobalGetFailed_SIZE(0);
    ASSERT_CMD_RESPONSE(1, OPCODE_GLOBAL_GET, 61, Fw::CmdResponse::OK);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, GlobalGetReadsInitialI64) {
    REQUIREMENT("WASM-SEQ-023");
    StagedAsset file_asset(*this, "globals.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 62, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    this->sendCmd_GLOBAL_GET(0, 63, Fw::CmdStringArg(""), Fw::CmdStringArg("g_i64"));
    this->dispatchAll();

    ASSERT_EVENTS_GlobalValueI64_SIZE(1);
    ASSERT_EVENTS_GlobalValueI64(0, "", "g_i64", static_cast<I64>(1000));
    ASSERT_CMD_RESPONSE(1, OPCODE_GLOBAL_GET, 63, Fw::CmdResponse::OK);
}

TEST_F(WasmSequencerTester, GlobalGetReadsInitialF32) {
    REQUIREMENT("WASM-SEQ-023");
    StagedAsset file_asset(*this, "globals.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 64, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    this->sendCmd_GLOBAL_GET(0, 65, Fw::CmdStringArg(""), Fw::CmdStringArg("g_f32"));
    this->dispatchAll();

    ASSERT_EVENTS_GlobalValueF32_SIZE(1);
    ASSERT_EVENTS_GlobalValueF32(0, "", "g_f32", 1.5f);
    ASSERT_CMD_RESPONSE(1, OPCODE_GLOBAL_GET, 65, Fw::CmdResponse::OK);
}

TEST_F(WasmSequencerTester, GlobalGetReadsInitialF64) {
    REQUIREMENT("WASM-SEQ-023");
    StagedAsset file_asset(*this, "globals.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 66, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    this->sendCmd_GLOBAL_GET(0, 67, Fw::CmdStringArg(""), Fw::CmdStringArg("g_f64"));
    this->dispatchAll();

    ASSERT_EVENTS_GlobalValueF64_SIZE(1);
    ASSERT_EVENTS_GlobalValueF64(0, "", "g_f64", 2.5);
    ASSERT_CMD_RESPONSE(1, OPCODE_GLOBAL_GET, 67, Fw::CmdResponse::OK);
}

TEST_F(WasmSequencerTester, GlobalGetReadsConstGlobal) {
    REQUIREMENT("WASM-SEQ-023");
    // A const (immutable) global is still readable via GET.
    StagedAsset file_asset(*this, "globals.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 68, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    this->sendCmd_GLOBAL_GET(0, 69, Fw::CmdStringArg(""), Fw::CmdStringArg("c_i32"));
    this->dispatchAll();

    ASSERT_EVENTS_GlobalValueI32_SIZE(1);
    ASSERT_EVENTS_GlobalValueI32(0, "", "c_i32", 7);
    ASSERT_CMD_RESPONSE(1, OPCODE_GLOBAL_GET, 69, Fw::CmdResponse::OK);
}

// --- GLOBAL_SET_* then GLOBAL_GET: full round trip per type -----------------

TEST_F(WasmSequencerTester, GlobalSetGetRoundTripI32) {
    REQUIREMENT("WASM-SEQ-023");
    StagedAsset file_asset(*this, "globals.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 70, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    this->sendCmd_GLOBAL_SET_I32(0, 71, Fw::CmdStringArg(""), Fw::CmdStringArg("g_i32"), -12345);
    this->dispatchAll();
    ASSERT_CMD_RESPONSE(1, OPCODE_GLOBAL_SET_I32, 71, Fw::CmdResponse::OK);
    ASSERT_EVENTS_GlobalSetFailed_SIZE(0);

    // GET observes the value the SET just wrote.
    this->sendCmd_GLOBAL_GET(0, 72, Fw::CmdStringArg(""), Fw::CmdStringArg("g_i32"));
    this->dispatchAll();
    ASSERT_EVENTS_GlobalValueI32_SIZE(1);
    ASSERT_EVENTS_GlobalValueI32(0, "", "g_i32", -12345);
    ASSERT_CMD_RESPONSE(2, OPCODE_GLOBAL_GET, 72, Fw::CmdResponse::OK);
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
}

TEST_F(WasmSequencerTester, GlobalSetGetRoundTripI64) {
    REQUIREMENT("WASM-SEQ-023");
    StagedAsset file_asset(*this, "globals.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 73, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    // A value that does not fit in 32 bits, to prove the full i64 round-trips.
    const I64 big = static_cast<I64>(0x0123456789ABCDEFLL);
    this->sendCmd_GLOBAL_SET_I64(0, 74, Fw::CmdStringArg(""), Fw::CmdStringArg("g_i64"), big);
    this->dispatchAll();
    ASSERT_CMD_RESPONSE(1, OPCODE_GLOBAL_SET_I64, 74, Fw::CmdResponse::OK);

    this->sendCmd_GLOBAL_GET(0, 75, Fw::CmdStringArg(""), Fw::CmdStringArg("g_i64"));
    this->dispatchAll();
    ASSERT_EVENTS_GlobalValueI64_SIZE(1);
    ASSERT_EVENTS_GlobalValueI64(0, "", "g_i64", big);
    ASSERT_CMD_RESPONSE(2, OPCODE_GLOBAL_GET, 75, Fw::CmdResponse::OK);
}

TEST_F(WasmSequencerTester, GlobalSetGetRoundTripF32) {
    REQUIREMENT("WASM-SEQ-023");
    StagedAsset file_asset(*this, "globals.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 76, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    this->sendCmd_GLOBAL_SET_F32(0, 77, Fw::CmdStringArg(""), Fw::CmdStringArg("g_f32"), 3.25f);
    this->dispatchAll();
    ASSERT_CMD_RESPONSE(1, OPCODE_GLOBAL_SET_F32, 77, Fw::CmdResponse::OK);

    this->sendCmd_GLOBAL_GET(0, 78, Fw::CmdStringArg(""), Fw::CmdStringArg("g_f32"));
    this->dispatchAll();
    ASSERT_EVENTS_GlobalValueF32_SIZE(1);
    ASSERT_EVENTS_GlobalValueF32(0, "", "g_f32", 3.25f);
    ASSERT_CMD_RESPONSE(2, OPCODE_GLOBAL_GET, 78, Fw::CmdResponse::OK);
}

TEST_F(WasmSequencerTester, GlobalSetGetRoundTripF64) {
    REQUIREMENT("WASM-SEQ-023");
    StagedAsset file_asset(*this, "globals.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 79, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    this->sendCmd_GLOBAL_SET_F64(0, 80, Fw::CmdStringArg(""), Fw::CmdStringArg("g_f64"), 6.5);
    this->dispatchAll();
    ASSERT_CMD_RESPONSE(1, OPCODE_GLOBAL_SET_F64, 80, Fw::CmdResponse::OK);

    this->sendCmd_GLOBAL_GET(0, 81, Fw::CmdStringArg(""), Fw::CmdStringArg("g_f64"));
    this->dispatchAll();
    ASSERT_EVENTS_GlobalValueF64_SIZE(1);
    ASSERT_EVENTS_GlobalValueF64(0, "", "g_f64", 6.5);
    ASSERT_CMD_RESPONSE(2, OPCODE_GLOBAL_GET, 81, Fw::CmdResponse::OK);
}

// --- Named-module addressing ------------------------------------------------

TEST_F(WasmSequencerTester, GlobalSetGetNamedModule) {
    REQUIREMENT("WASM-SEQ-023");
    // LOAD gives the module an explicit name; the global commands must
    // resolve globals by that same name rather than the empty string.
    StagedAsset file_asset(*this, "globals.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 82, file, Fw::CmdStringArg("mod"));
    this->dispatchUntilControllerState(ControllerState::READY);

    this->sendCmd_GLOBAL_SET_I32(0, 83, Fw::CmdStringArg("mod"), Fw::CmdStringArg("g_i32"), 555);
    this->dispatchAll();
    ASSERT_CMD_RESPONSE(1, OPCODE_GLOBAL_SET_I32, 83, Fw::CmdResponse::OK);

    this->sendCmd_GLOBAL_GET(0, 84, Fw::CmdStringArg("mod"), Fw::CmdStringArg("g_i32"));
    this->dispatchAll();
    ASSERT_EVENTS_GlobalValueI32_SIZE(1);
    ASSERT_EVENTS_GlobalValueI32(0, "mod", "g_i32", 555);
    ASSERT_CMD_RESPONSE(2, OPCODE_GLOBAL_GET, 84, Fw::CmdResponse::OK);

    // The empty-string name no longer resolves (module was loaded as "mod").
    this->sendCmd_GLOBAL_GET(0, 85, Fw::CmdStringArg(""), Fw::CmdStringArg("g_i32"));
    this->dispatchAll();
    ASSERT_EVENTS_GlobalGetFailed_SIZE(1);
    ASSERT_EVENTS_GlobalGetFailed(0, "", "g_i32", WasmSequencer_Status::ERR_NOT_FOUND);
    ASSERT_CMD_RESPONSE(3, OPCODE_GLOBAL_GET, 85, Fw::CmdResponse::EXECUTION_ERROR);
}

// --- Failure: type mismatch (set the wrong-typed value) ---------------------

TEST_F(WasmSequencerTester, GlobalSetTypeMismatchI64OnI32) {
    REQUIREMENT("WASM-SEQ-023");
    // g_i32 is an i32 global; setting it via the I64 command is a type mismatch.
    // set_global checks type before mutability, so the code is TYPE_MISMATCH.
    StagedAsset file_asset(*this, "globals.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 86, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    this->sendCmd_GLOBAL_SET_I64(0, 87, Fw::CmdStringArg(""), Fw::CmdStringArg("g_i32"), static_cast<I64>(1));
    this->dispatchAll();

    ASSERT_EVENTS_GlobalSetFailed_SIZE(1);
    ASSERT_EVENTS_GlobalSetFailed(0, "", "g_i32", WasmSequencer_Status::ERR_GLOBAL_TYPE_MISMATCH);
    ASSERT_CMD_RESPONSE(1, OPCODE_GLOBAL_SET_I64, 87, Fw::CmdResponse::EXECUTION_ERROR);
    // The failed set left the global untouched: it still reads its init value.
    this->sendCmd_GLOBAL_GET(0, 88, Fw::CmdStringArg(""), Fw::CmdStringArg("g_i32"));
    this->dispatchAll();
    ASSERT_EVENTS_GlobalValueI32(0, "", "g_i32", 100);
}

TEST_F(WasmSequencerTester, GlobalSetTypeMismatchF32OnI32) {
    REQUIREMENT("WASM-SEQ-023");
    // Setting the i32 global via the F32 command is likewise a type mismatch.
    StagedAsset file_asset(*this, "globals.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 89, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    this->sendCmd_GLOBAL_SET_F32(0, 90, Fw::CmdStringArg(""), Fw::CmdStringArg("g_i32"), 1.0f);
    this->dispatchAll();

    ASSERT_EVENTS_GlobalSetFailed_SIZE(1);
    ASSERT_EVENTS_GlobalSetFailed(0, "", "g_i32", WasmSequencer_Status::ERR_GLOBAL_TYPE_MISMATCH);
    ASSERT_CMD_RESPONSE(1, OPCODE_GLOBAL_SET_F32, 90, Fw::CmdResponse::EXECUTION_ERROR);
}

// --- Failure: immutable global ----------------------------------------------

TEST_F(WasmSequencerTester, GlobalSetConstIsNotMutable) {
    REQUIREMENT("WASM-SEQ-023");
    // c_i32 is a const i32. Setting it with a matching-typed value passes the
    // type check and then fails the mutability check.
    StagedAsset file_asset(*this, "globals.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 91, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    this->sendCmd_GLOBAL_SET_I32(0, 92, Fw::CmdStringArg(""), Fw::CmdStringArg("c_i32"), 999);
    this->dispatchAll();

    ASSERT_EVENTS_GlobalSetFailed_SIZE(1);
    ASSERT_EVENTS_GlobalSetFailed(0, "", "c_i32", WasmSequencer_Status::ERR_GLOBAL_NOT_MUTABLE);
    ASSERT_CMD_RESPONSE(1, OPCODE_GLOBAL_SET_I32, 92, Fw::CmdResponse::EXECUTION_ERROR);
    // The const global is unchanged.
    this->sendCmd_GLOBAL_GET(0, 93, Fw::CmdStringArg(""), Fw::CmdStringArg("c_i32"));
    this->dispatchAll();
    ASSERT_EVENTS_GlobalValueI32(0, "", "c_i32", 7);
}

// --- Failure: unknown global / unknown module -------------------------------

TEST_F(WasmSequencerTester, GlobalSetUnknownGlobalNotFound) {
    REQUIREMENT("WASM-SEQ-023");
    StagedAsset file_asset(*this, "globals.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 94, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    this->sendCmd_GLOBAL_SET_I32(0, 95, Fw::CmdStringArg(""), Fw::CmdStringArg("nope"), 1);
    this->dispatchAll();

    ASSERT_EVENTS_GlobalSetFailed_SIZE(1);
    ASSERT_EVENTS_GlobalSetFailed(0, "", "nope", WasmSequencer_Status::ERR_NOT_FOUND);
    ASSERT_CMD_RESPONSE(1, OPCODE_GLOBAL_SET_I32, 95, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
}

TEST_F(WasmSequencerTester, GlobalGetUnknownGlobalNotFound) {
    REQUIREMENT("WASM-SEQ-023");
    StagedAsset file_asset(*this, "globals.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 96, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    this->sendCmd_GLOBAL_GET(0, 97, Fw::CmdStringArg(""), Fw::CmdStringArg("nope"));
    this->dispatchAll();

    ASSERT_EVENTS_GlobalGetFailed_SIZE(1);
    ASSERT_EVENTS_GlobalGetFailed(0, "", "nope", WasmSequencer_Status::ERR_NOT_FOUND);
    ASSERT_EVENTS_GlobalValueI32_SIZE(0);
    ASSERT_CMD_RESPONSE(1, OPCODE_GLOBAL_GET, 97, Fw::CmdResponse::EXECUTION_ERROR);
}

TEST_F(WasmSequencerTester, GlobalSetUnknownModuleNotFound) {
    REQUIREMENT("WASM-SEQ-023");
    StagedAsset file_asset(*this, "globals.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 98, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    // Module loaded as "" (unnamed); a different name does not resolve.
    this->sendCmd_GLOBAL_SET_I32(0, 99, Fw::CmdStringArg("other"), Fw::CmdStringArg("g_i32"), 1);
    this->dispatchAll();

    ASSERT_EVENTS_GlobalSetFailed_SIZE(1);
    ASSERT_EVENTS_GlobalSetFailed(0, "other", "g_i32", WasmSequencer_Status::ERR_NOT_FOUND);
    ASSERT_CMD_RESPONSE(1, OPCODE_GLOBAL_SET_I32, 99, Fw::CmdResponse::EXECUTION_ERROR);
}

TEST_F(WasmSequencerTester, GlobalGetUnknownModuleNotFound) {
    REQUIREMENT("WASM-SEQ-023");
    StagedAsset file_asset(*this, "globals.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 100, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    this->sendCmd_GLOBAL_GET(0, 101, Fw::CmdStringArg("other"), Fw::CmdStringArg("g_i32"));
    this->dispatchAll();

    ASSERT_EVENTS_GlobalGetFailed_SIZE(1);
    ASSERT_EVENTS_GlobalGetFailed(0, "other", "g_i32", WasmSequencer_Status::ERR_NOT_FOUND);
    ASSERT_CMD_RESPONSE(1, OPCODE_GLOBAL_GET, 101, Fw::CmdResponse::EXECUTION_ERROR);
}

// --- From IDLE (empty store, no modules loaded) -----------------------------

TEST_F(WasmSequencerTester, GlobalSetFromIdleModuleNotFound) {
    REQUIREMENT("WASM-SEQ-023");
    // From IDLE the store exists (IDLE's entry action creates an empty store)
    // but has no modules, so the lookup fails cleanly with NOT_FOUND rather than
    // crashing. State is unaffected.
    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);

    this->sendCmd_GLOBAL_SET_I32(0, 102, Fw::CmdStringArg(""), Fw::CmdStringArg("g_i32"), 1);
    this->dispatchAll();

    ASSERT_EVENTS_GlobalSetFailed_SIZE(1);
    ASSERT_EVENTS_GlobalSetFailed(0, "", "g_i32", WasmSequencer_Status::ERR_NOT_FOUND);
    ASSERT_CMD_RESPONSE(0, OPCODE_GLOBAL_SET_I32, 102, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_FROM_PORT_HISTORY_SIZE(0);
}

TEST_F(WasmSequencerTester, GlobalGetFromIdleModuleNotFound) {
    REQUIREMENT("WASM-SEQ-023");
    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);

    this->sendCmd_GLOBAL_GET(0, 103, Fw::CmdStringArg(""), Fw::CmdStringArg("g_i32"));
    this->dispatchAll();

    ASSERT_EVENTS_GlobalGetFailed_SIZE(1);
    ASSERT_EVENTS_GlobalGetFailed(0, "", "g_i32", WasmSequencer_Status::ERR_NOT_FOUND);
    ASSERT_EVENTS_GlobalValueI32_SIZE(0);
    ASSERT_CMD_RESPONSE(0, OPCODE_GLOBAL_GET, 103, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
}

// --- Interaction with execution ---------------------------------------------

TEST_F(WasmSequencerTester, GlobalSetPersistsIntoInvoke) {
    REQUIREMENT("WASM-SEQ-023");
    // global_incr.wasm's main does g_i32 += 10. LOAD keeps the store, so a
    // GLOBAL_SET before INVOKE is observed by main, and a GLOBAL_GET after sees
    // main's write-back. This proves the set mutates the same store the engine
    // runs against (not a throwaway copy).
    StagedAsset file_asset(*this, "global_incr.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 104, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    // Seed the global to 100.
    this->sendCmd_GLOBAL_SET_I32(0, 105, Fw::CmdStringArg(""), Fw::CmdStringArg("g_i32"), 100);
    this->dispatchAll();
    ASSERT_CMD_RESPONSE(1, OPCODE_GLOBAL_SET_I32, 105, Fw::CmdResponse::OK);

    // INVOKE main (BLOCK) -> reads 100, writes 110. Store is retained after INVOKE.
    this->sendCmd_INVOKE(0, 106, Fw::CmdStringArg(""), BLOCK);
    this->dispatchAll();
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    ASSERT_CMD_RESPONSE(2, OPCODE_INVOKE, 106, Fw::CmdResponse::OK);

    // GET now reflects main's mutation.
    this->sendCmd_GLOBAL_GET(0, 107, Fw::CmdStringArg(""), Fw::CmdStringArg("g_i32"));
    this->dispatchAll();
    ASSERT_EVENTS_GlobalValueI32_SIZE(1);
    ASSERT_EVENTS_GlobalValueI32(0, "", "g_i32", 110);
    ASSERT_CMD_RESPONSE(3, OPCODE_GLOBAL_GET, 107, Fw::CmdResponse::OK);
}

TEST_F(WasmSequencerTester, GlobalSetOverwrittenAfterRunResetsStore) {
    REQUIREMENT("WASM-SEQ-023");
    // RUN (unlike INVOKE) does resetStore before load, so any pre-RUN global
    // state is discarded and the module comes back at its declared init. Here
    // main runs once as part of RUN (g_i32: 0 -> 10); a GET afterward reads 10,
    // and a fresh RUN resets to 0 then runs main again (-> 10), NOT 20.
    StagedAsset file_asset(*this, "global_incr.wasm");
    const Fw::String& file = file_asset.file();

    this->sendCmd_RUN(0, 108, file, BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);

    this->sendCmd_GLOBAL_GET(0, 109, Fw::CmdStringArg(""), Fw::CmdStringArg("g_i32"));
    this->dispatchAll();
    ASSERT_EVENTS_GlobalValueI32(0, "", "g_i32", 10);

    // Second RUN resets the store: main sees the init 0 again, not the prior 10.
    // The component is already in READY and the RUN returns to READY, so drain the
    // queue rather than waiting on a state change that has effectively already
    // happened (cf. LoadStartModuleTwiceDoesNotWedge).
    this->sendCmd_RUN(0, 110, file, BLOCK);
    this->dispatchAll();
    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(2);

    this->sendCmd_GLOBAL_GET(0, 111, Fw::CmdStringArg(""), Fw::CmdStringArg("g_i32"));
    this->dispatchAll();
    ASSERT_EVENTS_GlobalValueI32_SIZE(2);
    ASSERT_EVENTS_GlobalValueI32(1, "", "g_i32", 10);
}

TEST_F(WasmSequencerTester, GlobalSetAllTypesIndependent) {
    REQUIREMENT("WASM-SEQ-023");
    // Setting each typed global does not disturb the others: set all four, then
    // read all four back and confirm each holds exactly what was written.
    StagedAsset file_asset(*this, "globals.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 112, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    this->sendCmd_GLOBAL_SET_I32(0, 113, Fw::CmdStringArg(""), Fw::CmdStringArg("g_i32"), 11);
    this->sendCmd_GLOBAL_SET_I64(0, 114, Fw::CmdStringArg(""), Fw::CmdStringArg("g_i64"), static_cast<I64>(22));
    this->sendCmd_GLOBAL_SET_F32(0, 115, Fw::CmdStringArg(""), Fw::CmdStringArg("g_f32"), 0.5f);
    this->sendCmd_GLOBAL_SET_F64(0, 116, Fw::CmdStringArg(""), Fw::CmdStringArg("g_f64"), 0.25);
    this->dispatchAll();
    ASSERT_EVENTS_GlobalSetFailed_SIZE(0);

    this->sendCmd_GLOBAL_GET(0, 117, Fw::CmdStringArg(""), Fw::CmdStringArg("g_i32"));
    this->sendCmd_GLOBAL_GET(0, 118, Fw::CmdStringArg(""), Fw::CmdStringArg("g_i64"));
    this->sendCmd_GLOBAL_GET(0, 119, Fw::CmdStringArg(""), Fw::CmdStringArg("g_f32"));
    this->sendCmd_GLOBAL_GET(0, 120, Fw::CmdStringArg(""), Fw::CmdStringArg("g_f64"));
    this->dispatchAll();

    ASSERT_EVENTS_GlobalValueI32_SIZE(1);
    ASSERT_EVENTS_GlobalValueI32(0, "", "g_i32", 11);
    ASSERT_EVENTS_GlobalValueI64_SIZE(1);
    ASSERT_EVENTS_GlobalValueI64(0, "", "g_i64", static_cast<I64>(22));
    ASSERT_EVENTS_GlobalValueF32_SIZE(1);
    ASSERT_EVENTS_GlobalValueF32(0, "", "g_f32", 0.5f);
    ASSERT_EVENTS_GlobalValueF64_SIZE(1);
    ASSERT_EVENTS_GlobalValueF64(0, "", "g_f64", 0.25);
}

// --- F64 set failure (symmetry with the I32/I64/F32 failure-event fix) -------

TEST_F(WasmSequencerTester, GlobalSetF64TypeMismatchEmitsFailure) {
    REQUIREMENT("WASM-SEQ-023");

    // Rounds out the SET-failure coverage: the F64 command must also emit
    // GlobalSetFailed on error, matching the I32/I64/F32 handlers. g_i32 is an
    // i32 global, so the F64 command's SPACEWASM_F64 tag is a type mismatch.
    StagedAsset file_asset(*this, "globals.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_LOAD(0, 121, file, Fw::CmdStringArg(""));
    this->dispatchUntilControllerState(ControllerState::READY);

    this->sendCmd_GLOBAL_SET_F64(0, 122, Fw::CmdStringArg(""), Fw::CmdStringArg("g_i32"), 1.0);
    this->dispatchAll();

    ASSERT_EVENTS_GlobalSetFailed_SIZE(1);
    ASSERT_EVENTS_GlobalSetFailed(0, "", "g_i32", WasmSequencer_Status::ERR_GLOBAL_TYPE_MISMATCH);
    ASSERT_CMD_RESPONSE(1, OPCODE_GLOBAL_SET_F64, 122, Fw::CmdResponse::EXECUTION_ERROR);
}

// --- Dispatched mid-sequence (engine RUNNING) -------------------------------

TEST_F(WasmSequencerTester, GlobalGetSetWhileSequencePaused) {
    REQUIREMENT("WASM-SEQ-009");
    REQUIREMENT("WASM-SEQ-023");
    // The GLOBAL_* commands are plain async handlers that touch the live store
    // directly; unlike RUN/LOAD/INVOKE they are NOT gated by the controller and
    // are never rejected with BUSY while a sequence is in flight. Drive
    // global_loop.wasm (a long busy-loop that also exports g_i32) into
    // RUNNING_PAUSED with tiny fuel, then GET and SET the global mid-run.
    this->paramSet_INSTRUCTION_FUEL(static_cast<FwSizeType>(10), Fw::ParamValid::VALID);

    StagedAsset file_asset(*this, "global_loop.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 123, file, NO_BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_SPINNING);

    // Pause so the engine parks quiescently (no self-posted spin messages),
    // making the global command the only work dispatchAll() advances.
    this->sendCmd_PAUSE(0, 124);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_PAUSED);
    ASSERT_EQ(this->controllerState(), ControllerState::RUNNING_MAIN);

    // GET reads the live global (its declared init 42) without disturbing the run.
    // The RUN (NO_BLOCK -> OK at load) and PAUSE responses already occupy cmd
    // response history indices 0 and 1, so the global responses start at index 2.
    this->sendCmd_GLOBAL_GET(0, 125, Fw::CmdStringArg(""), Fw::CmdStringArg("g_i32"));
    this->dispatchAll();
    ASSERT_EVENTS_GlobalValueI32_SIZE(1);
    ASSERT_EVENTS_GlobalValueI32(0, "", "g_i32", 42);
    ASSERT_CMD_RESPONSE(2, OPCODE_GLOBAL_GET, 125, Fw::CmdResponse::OK);
    // Still paused mid-sequence: the global command did not advance or end the run.
    ASSERT_EQ(this->interpreterState(), InterpreterState::RUNNING_PAUSED);
    ASSERT_EQ(this->controllerState(), ControllerState::RUNNING_MAIN);

    // SET is likewise accepted mid-run and mutates the live store.
    this->sendCmd_GLOBAL_SET_I32(0, 126, Fw::CmdStringArg(""), Fw::CmdStringArg("g_i32"), 7);
    this->dispatchAll();
    ASSERT_CMD_RESPONSE(3, OPCODE_GLOBAL_SET_I32, 126, Fw::CmdResponse::OK);
    ASSERT_EVENTS_GlobalSetFailed_SIZE(0);
    ASSERT_EQ(this->interpreterState(), InterpreterState::RUNNING_PAUSED);

    this->sendCmd_GLOBAL_GET(0, 127, Fw::CmdStringArg(""), Fw::CmdStringArg("g_i32"));
    this->dispatchAll();
    ASSERT_EVENTS_GlobalValueI32_SIZE(2);
    ASSERT_EVENTS_GlobalValueI32(1, "", "g_i32", 7);

    // Let the sequence finish so the component tears down cleanly.
    this->sendCmd_CANCEL(0, 128);
    this->dispatchUntilControllerState(ControllerState::IDLE);
}

TEST_F(WasmSequencerTester, BacktraceAtCommandAndTrap) {
    REQUIREMENT("WASM-SEQ-026");
    // main -> outer -> inner: inner sends a command, then traps.
    StagedAsset file_asset(*this, "backtrace.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 400, file, BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_AWAITING_RESPONSE_WAITING);

    // A command reports its call stack when its response comes back, not on dispatch
    ASSERT_EVENTS_CommandComplete_SIZE(0);

    // A non-zero opcode, so a dropped or defaulted one cannot pass
    const FwOpcodeType opcode = 0x1234;
    this->invoke_to_cmdResponseIn(0, opcode, this->lastCmdContext(), Fw::CmdResponse::OK);
    this->dispatchAll();

    ASSERT_EVENTS_CommandComplete_SIZE(1);
    ASSERT_EVENTS_CommandError_SIZE(0);
    const auto& atCmd = this->eventHistory_CommandComplete->at(0);
    ASSERT_EQ(atCmd.opcode, opcode);
    // Three distinct frames, and the unused slots are zero
    ASSERT_NE(atCmd.pcs[0], 0u);
    ASSERT_NE(atCmd.pcs[0], atCmd.pcs[1]);
    ASSERT_NE(atCmd.pcs[1], atCmd.pcs[2]);
    for (FwSizeType i = 3; i < WasmSequencer_PcBacktrace::SIZE; i++) {
        ASSERT_EQ(atCmd.pcs[i], 0u);
    }

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    this->assertSequenceTrapped(0, 0, WasmSequencer_SequencePhase::MAIN, WasmSequencer_TrapReason::UNREACHABLE);
    // The trap carries its own call stack; SequenceBacktrace is only for reads
    ASSERT_EVENTS_SequenceBacktrace_SIZE(0);
    const auto& atTrap = this->eventHistory_SequenceTrapped->at(0);
    for (FwSizeType i = 3; i < WasmSequencer_PcBacktrace::SIZE; i++) {
        ASSERT_EQ(atTrap.pcs[i], 0u);
    }
    // The trap is later in the same function; the callers are the same call sites
    ASSERT_GT(atTrap.pcs[0], atCmd.pcs[0]);
    ASSERT_EQ(atTrap.pcs[1], atCmd.pcs[1]);
    ASSERT_EQ(atTrap.pcs[2], atCmd.pcs[2]);
}

TEST_F(WasmSequencerTester, CommandErrorCarriesResponseAndBacktrace) {
    REQUIREMENT("WASM-SEQ-026");
    StagedAsset file_asset(*this, "backtrace.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 403, file, BLOCK);
    this->dispatchUntilInterpreterState(InterpreterState::RUNNING_AWAITING_RESPONSE_WAITING);

    // A non-zero opcode, so a dropped or defaulted one cannot pass
    const FwOpcodeType opcode = 0x1234;
    this->invoke_to_cmdResponseIn(0, opcode, this->lastCmdContext(), Fw::CmdResponse::EXECUTION_ERROR);
    this->dispatchAll();

    ASSERT_EVENTS_CommandComplete_SIZE(0);
    ASSERT_EVENTS_CommandError_SIZE(1);
    const auto& error = this->eventHistory_CommandError->at(0);
    ASSERT_EQ(error.opcode, opcode);
    ASSERT_EQ(error.response, Fw::CmdResponse::EXECUTION_ERROR);
    ASSERT_NE(error.pcs[0], 0u);
    ASSERT_NE(error.pcs[2], 0u);
}

TEST_F(WasmSequencerTester, BacktraceTruncatesDeepStack) {
    REQUIREMENT("WASM-SEQ-026");
    // 13 frames deep (main + 12 recursions) at the trap; the event holds the innermost BACKTRACE_DEPTH
    StagedAsset file_asset(*this, "backtrace_deep.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 401, file, BLOCK);
    this->dispatchAll();

    this->assertSequenceTrapped(0, 0, WasmSequencer_SequencePhase::MAIN, WasmSequencer_TrapReason::UNREACHABLE);
    ASSERT_EVENTS_SequenceBacktrace_SIZE(0);
    const auto& bt = this->eventHistory_SequenceTrapped->at(0);
    // Every slot is filled, and every recursive frame is called from the same call site
    ASSERT_NE(bt.pcs[0], 0u);
    ASSERT_NE(bt.pcs[1], 0u);
    for (FwSizeType i = 2; i < WasmSequencer_PcBacktrace::SIZE; i++) {
        ASSERT_EQ(bt.pcs[i], bt.pcs[1]);
    }
}

TEST_F(WasmSequencerTester, ReadBacktraceReportsFullDepth) {
    REQUIREMENT("WASM-SEQ-026");
    // A telemetry read 13 frames deep (main + 12 recursions): depth reports all of them,
    // pcs holds the innermost BACKTRACE_DEPTH
    U8 raw[4] = {0x11, 0x22, 0x33, 0x44};
    this->nextTlmValue = Fw::TlmBuffer(raw, sizeof raw);
    this->nextTlmTime = Fw::Time(1000, 2000);
    this->nextTlmId = 42;

    this->paramSet_READ_BACKTRACE_ENABLED(true, Fw::ParamValid::VALID);
    this->component.loadParameters();  // refresh the component's cached parameter value

    StagedAsset file_asset(*this, "tlm_deep.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 403, file, BLOCK);
    this->dispatchAll();

    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    this->assertSequenceFailureCount(0);
    ASSERT_EVENTS_SequenceBacktrace_SIZE(1);
    const auto& bt = this->eventHistory_SequenceBacktrace->at(0);
    ASSERT_EQ(bt.hostFunction, WasmSequencer_HostFunction::TELEMETRY);
    ASSERT_EQ(bt.depth, 13u);
    // Every slot is filled, and every recursive frame is called from the same call site
    ASSERT_NE(bt.pcs[0], 0u);
    ASSERT_NE(bt.pcs[1], 0u);
    ASSERT_NE(bt.pcs[0], bt.pcs[1]);
    for (FwSizeType i = 2; i < WasmSequencer_PcBacktrace::SIZE; i++) {
        ASSERT_EQ(bt.pcs[i], bt.pcs[1]);
    }
}

TEST_F(WasmSequencerTester, NoBacktraceOnCleanExit) {
    REQUIREMENT("WASM-SEQ-026");
    StagedAsset file_asset(*this, "exit0.wasm");
    const Fw::String& file = file_asset.file();
    this->sendCmd_RUN(0, 402, file, BLOCK);
    this->dispatchAll();

    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    ASSERT_EVENTS_SequenceBacktrace_SIZE(0);
    this->assertSequenceFailureCount(0);
}

// ----------------------------------------------------------------------
// Host functions: POLYDB_READ / POLYDB_WRITE
// ----------------------------------------------------------------------

//! The time poly_write_args.wasm serializes at offset 0: TB_WORKSTATION_TIME, context 7, 1000 s, 2000 us
static const Fw::Time POLY_WRITE_TIME(TimeBase::TB_WORKSTATION_TIME, 7, 1000, 2000);

//! Assert the arguments and the full time of a recorded writePolyValue invocation. The generated
//! ASSERT_from_writePolyValue compares Fw::Time with operator==, which ignores the time context.
#define ASSERT_POLY_WRITE(index, _entry, _status, _time, _val)            \
    {                                                                     \
        ASSERT_LT(index, this->fromPortHistory_writePolyValue->size());   \
        const auto& _e = this->fromPortHistory_writePolyValue->at(index); \
        ASSERT_EQ(_e.entry, _entry);                                      \
        ASSERT_EQ(_e.status, _status);                                    \
        ASSERT_EQ(_e.time.getTimeBase(), (_time).getTimeBase());          \
        ASSERT_EQ(_e.time.getContext(), (_time).getContext());            \
        ASSERT_EQ(_e.time.getSeconds(), (_time).getSeconds());            \
        ASSERT_EQ(_e.time.getUSeconds(), (_time).getUSeconds());          \
        ASSERT_EQ(_e.val, _val);                                          \
    }

//! Fixture for the PolyDb host functions. The *_args.wasm modules take each host-function
//! argument from an exported mutable global, so a test LOADs one, overrides an argument with
//! GLOBAL_SET_*, then INVOKEs it. Command responses are cumulative: LOAD is index 0 and each
//! GLOBAL_SET adds one.
class WasmSequencerPolyTester : public WasmSequencerTester {
  protected:
    //! LOAD a module (unnamed) and drive it to READY
    void loadPolyModule(const Fw::String& file) {
        this->sendCmd_LOAD(0, 1, file, Fw::CmdStringArg(""));
        this->dispatchUntilControllerState(ControllerState::READY);
    }

    void setGlobalI32(const char* name, I32 value) {
        this->sendCmd_GLOBAL_SET_I32(0, 2, Fw::CmdStringArg(""), Fw::CmdStringArg(name), value);
        this->dispatchAll();
        ASSERT_EVENTS_GlobalSetFailed_SIZE(0);
    }

    void setGlobalI64(const char* name, I64 value) {
        this->sendCmd_GLOBAL_SET_I64(0, 2, Fw::CmdStringArg(""), Fw::CmdStringArg(name), value);
        this->dispatchAll();
        ASSERT_EVENTS_GlobalSetFailed_SIZE(0);
    }

    //! INVOKE the loaded module's main and run it to completion. It starts and ends in READY (or
    //! ends in IDLE on failure), so pump the queue rather than waiting on a state change.
    void invokePolyModule() {
        this->sendCmd_INVOKE(0, 3, Fw::CmdStringArg(""), BLOCK);
        this->dispatchAll();
    }

    //! Assert the sequence trapped in a host function before any PolyDb port was invoked
    void assertTrappedBeforeDispatch() {
        ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
        this->assertSequenceFailureCount(1);
        this->assertSequenceTrapped(0, 0, WasmSequencer_SequencePhase::MAIN, WasmSequencer_TrapReason::HOST);
        ASSERT_from_readPolyValue_SIZE(0);
        ASSERT_from_writePolyValue_SIZE(0);
    }

    //! Assert the sequence failed in the dispatched host function `kind`
    void assertHostFailure(WasmSequencer_HostFunction kind) {
        ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
        this->assertSequenceFailureCount(1);
        this->assertSequenceHostFailure(0, 0, WasmSequencer_SequencePhase::MAIN, WasmSequencer_ExitReason::HOST_FAILURE,
                                        kind);
    }
};

TEST_F(WasmSequencerPolyTester, PolyReadRoundTrip) {
    REQUIREMENT("WASM-SEQ-028");
    REQUIREMENT("WASM-SEQ-026");
    // poly_read.wasm checks, in the guest, the returned status, all 11 time bytes, the serialized
    // I32 value, and that only the value's 8 serialized bytes of its 12-byte buffer were written
    this->nextPolyStatus = Svc::MeasurementStatus::STALE;
    this->nextPolyTime = POLY_WRITE_TIME;
    this->nextPolyValue = Fw::PolyType(static_cast<I32>(0x11223344));

    this->paramSet_READ_BACKTRACE_ENABLED(true, Fw::ParamValid::VALID);
    this->component.loadParameters();

    StagedAsset file_asset(*this, "poly_read.wasm");
    this->sendCmd_RUN(0, 500, file_asset.file(), BLOCK);
    this->dispatchUntilControllerState(ControllerState::READY);

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    this->assertSequenceFailureCount(0);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    ASSERT_from_readPolyValue_SIZE(1);
    ASSERT_EQ(this->fromPortHistory_readPolyValue->at(0).entry, Svc::PolyDbCfg::PolyDbEntry::POLYDB_ENTRY_03);
    ASSERT_from_writePolyValue_SIZE(0);
    ASSERT_EVENTS_SequenceBacktrace_SIZE(1);
    ASSERT_EQ(this->eventHistory_SequenceBacktrace->at(0).hostFunction, WasmSequencer_HostFunction::POLYDB_READ);
    ASSERT_EQ(this->eventHistory_SequenceBacktrace->at(0).depth, 1u);
    ASSERT_NE(this->eventHistory_SequenceBacktrace->at(0).pcs[0], 0u);
}

TEST_F(WasmSequencerPolyTester, PolyReadValueMismatchTraps) {
    REQUIREMENT("WASM-SEQ-028");
    // Guards PolyReadRoundTrip against passing vacuously: a different value fails the guest's check
    this->nextPolyStatus = Svc::MeasurementStatus::STALE;
    this->nextPolyTime = POLY_WRITE_TIME;
    this->nextPolyValue = Fw::PolyType(static_cast<I32>(0x11223345));

    StagedAsset file_asset(*this, "poly_read.wasm");
    this->sendCmd_RUN(0, 501, file_asset.file(), BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    ASSERT_from_readPolyValue_SIZE(1);
    this->assertSequenceFailureCount(1);
    this->assertSequenceTrapped(0, 0, WasmSequencer_SequencePhase::MAIN, WasmSequencer_TrapReason::UNREACHABLE);
}

TEST_F(WasmSequencerPolyTester, PolyReadWrongTypeTraps) {
    REQUIREMENT("WASM-SEQ-028");
    // A U32 with the same bits serializes with a different type tag, so the guest's tag check fails
    this->nextPolyStatus = Svc::MeasurementStatus::STALE;
    this->nextPolyTime = POLY_WRITE_TIME;
    this->nextPolyValue = Fw::PolyType(static_cast<U32>(0x11223344));

    StagedAsset file_asset(*this, "poly_read.wasm");
    this->sendCmd_RUN(0, 502, file_asset.file(), BLOCK);
    this->dispatchAll();

    ASSERT_EQ(this->controllerState(), ControllerState::IDLE);
    this->assertSequenceTrapped(0, 0, WasmSequencer_SequencePhase::MAIN, WasmSequencer_TrapReason::UNREACHABLE);
}

TEST_F(WasmSequencerPolyTester, PolyReadUnwrittenEntryFails) {
    REQUIREMENT("WASM-SEQ-019");
    // An entry PolyDb has never written holds a PolyType with no type, which cannot be serialized
    this->nextPolyStatus = Svc::MeasurementStatus::STALE;
    this->nextPolyValue = Fw::PolyType();

    StagedAsset file_asset(*this, "poly_read_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->invokePolyModule();

    this->assertHostFailure(WasmSequencer_HostFunction::POLYDB_READ);
    ASSERT_from_readPolyValue_SIZE(1);
    ASSERT_EVENTS_PolyValueRejected_SIZE(1);
    ASSERT_EVENTS_PolyValueRejected(0, WasmSequencer_HostFunction::POLYDB_READ,
                                    Svc::PolyDbCfg::PolyDbEntry::POLYDB_ENTRY_03,
                                    WasmSequencer_PolyValueRejectReason::NO_VALUE);
}

TEST_F(WasmSequencerPolyTester, PolyReadPointerValueFails) {
    REQUIREMENT("WASM-SEQ-019");
    // A pointer value is refused rather than disclosing a host address to the guest
    int hostObject = 0;
    this->nextPolyValue = Fw::PolyType(static_cast<void*>(&hostObject));

    StagedAsset file_asset(*this, "poly_read_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->invokePolyModule();

    this->assertHostFailure(WasmSequencer_HostFunction::POLYDB_READ);
    ASSERT_EVENTS_PolyValueRejected_SIZE(1);
    ASSERT_EVENTS_PolyValueRejected(0, WasmSequencer_HostFunction::POLYDB_READ,
                                    Svc::PolyDbCfg::PolyDbEntry::POLYDB_ENTRY_03,
                                    WasmSequencer_PolyValueRejectReason::POINTER);
}

TEST_F(WasmSequencerPolyTester, PolyReadValueBufferTooSmallTraps) {
    REQUIREMENT("WASM-SEQ-019");
    // The value buffer must hold the largest serialized value, whatever the entry holds now
    StagedAsset file_asset(*this, "poly_read_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->setGlobalI32("value_size", Fw::PolyType::SERIALIZED_SIZE - 1);
    this->invokePolyModule();

    this->assertTrappedBeforeDispatch();
    ASSERT_EVENTS_BufferTooSmall_SIZE(1);
    ASSERT_EVENTS_BufferTooSmall(0, WasmSequencer_HostFunction::POLYDB_READ, Fw::PolyType::SERIALIZED_SIZE - 1,
                                 Fw::PolyType::SERIALIZED_SIZE);
}

TEST_F(WasmSequencerPolyTester, PolyReadLargeValueBufferAccepted) {
    REQUIREMENT("WASM-SEQ-028");
    // A value buffer larger than any value is accepted (PolyReadRoundTrip checks the write is
    // sized by the value)
    this->nextPolyValue = Fw::PolyType(static_cast<U8>(0x7F));

    StagedAsset file_asset(*this, "poly_read_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->setGlobalI32("value_size", 40);
    this->invokePolyModule();

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    this->assertSequenceFailureCount(0);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    ASSERT_from_readPolyValue_SIZE(1);
}

TEST_F(WasmSequencerPolyTester, PolyReadTimeSizeTooSmallTraps) {
    REQUIREMENT("WASM-SEQ-019");
    StagedAsset file_asset(*this, "poly_read_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->setGlobalI32("time_size", 8);
    this->invokePolyModule();

    this->assertTrappedBeforeDispatch();
    ASSERT_EVENTS_BufferTooSmall_SIZE(1);
    ASSERT_EVENTS_BufferTooSmall(0, WasmSequencer_HostFunction::POLYDB_READ, 8, Fw::Time::SERIALIZED_SIZE);
}

TEST_F(WasmSequencerPolyTester, PolyReadTimeSizeTooLargeTraps) {
    REQUIREMENT("WASM-SEQ-019");
    StagedAsset file_asset(*this, "poly_read_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->setGlobalI32("time_size", 16);
    this->invokePolyModule();

    this->assertTrappedBeforeDispatch();
    ASSERT_EVENTS_BufferTooLarge_SIZE(1);
    ASSERT_EVENTS_BufferTooLarge(0, WasmSequencer_HostFunction::POLYDB_READ, 16, Fw::Time::SERIALIZED_SIZE);
}

TEST_F(WasmSequencerPolyTester, PolyReadIdNotAnEntryTraps) {
    REQUIREMENT("WASM-SEQ-019");
    // In range for the U32 serial type but not a PolyDbEntry constant (there are 9)
    StagedAsset file_asset(*this, "poly_read_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->setGlobalI64("id", Svc::PolyDbCfg::PolyDbEntry::NUM_CONSTANTS);
    this->invokePolyModule();

    this->assertTrappedBeforeDispatch();
    ASSERT_EVENTS_HostFunctionInvalidId_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidId(0, WasmSequencer_HostFunction::POLYDB_READ,
                                        static_cast<I64>(Svc::PolyDbCfg::PolyDbEntry::NUM_CONSTANTS));
}

TEST_F(WasmSequencerPolyTester, PolyReadIdNegativeTraps) {
    REQUIREMENT("WASM-SEQ-019");
    StagedAsset file_asset(*this, "poly_read_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->setGlobalI64("id", -1);
    this->invokePolyModule();

    this->assertTrappedBeforeDispatch();
    ASSERT_EVENTS_HostFunctionInvalidId_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidId(0, WasmSequencer_HostFunction::POLYDB_READ, -1);
}

TEST_F(WasmSequencerPolyTester, PolyReadIdTooLargeDoesNotAlias) {
    REQUIREMENT("WASM-SEQ-019");
    // 2^32 + 2 would narrow to the valid entry 2 if the id were cast before the range check
    const I64 aliasing = static_cast<I64>(0x100000002LL);
    StagedAsset file_asset(*this, "poly_read_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->setGlobalI64("id", aliasing);
    this->invokePolyModule();

    this->assertTrappedBeforeDispatch();
    ASSERT_EVENTS_HostFunctionInvalidId_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidId(0, WasmSequencer_HostFunction::POLYDB_READ, aliasing);
}

TEST_F(WasmSequencerPolyTester, PolyReadPortNotConnectedTraps) {
    REQUIREMENT("WASM-SEQ-019");
    this->disconnectReadPolyValue(0);

    StagedAsset file_asset(*this, "poly_read_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->invokePolyModule();

    this->assertTrappedBeforeDispatch();
    ASSERT_EVENTS_HostFunctionInvalidPort_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidPort(0, WasmSequencer_HostFunction::POLYDB_READ, 0, 0);
}

TEST_F(WasmSequencerPolyTester, PolyReadBadTimePointerFails) {
    REQUIREMENT("WASM-SEQ-019");
    this->nextPolyValue = Fw::PolyType(static_cast<I32>(1));

    StagedAsset file_asset(*this, "poly_read_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->setGlobalI32("time_ptr", 10000);
    this->invokePolyModule();

    this->assertHostFailure(WasmSequencer_HostFunction::POLYDB_READ);
    ASSERT_from_readPolyValue_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidPointer_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidPointer(0, WasmSequencer_HostFunction::POLYDB_READ,
                                             WasmSequencer_Status::ERR_MEM_OUT_OF_BOUNDS);
}

TEST_F(WasmSequencerPolyTester, PolyReadBadValuePointerFails) {
    REQUIREMENT("WASM-SEQ-019");
    // The time write succeeds, then the value write fails
    this->nextPolyValue = Fw::PolyType(static_cast<I32>(1));

    StagedAsset file_asset(*this, "poly_read_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->setGlobalI32("value_ptr", 10000);
    this->invokePolyModule();

    this->assertHostFailure(WasmSequencer_HostFunction::POLYDB_READ);
    ASSERT_from_readPolyValue_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidPointer_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidPointer(0, WasmSequencer_HostFunction::POLYDB_READ,
                                             WasmSequencer_Status::ERR_MEM_OUT_OF_BOUNDS);
}

TEST_F(WasmSequencerPolyTester, PolyWriteForwardsEntry) {
    REQUIREMENT("WASM-SEQ-028");
    REQUIREMENT("WASM-SEQ-026");
    this->paramSet_READ_BACKTRACE_ENABLED(true, Fw::ParamValid::VALID);
    this->component.loadParameters();

    StagedAsset file_asset(*this, "poly_write_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->invokePolyModule();

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    this->assertSequenceFailureCount(0);
    ASSERT_EVENTS_SequenceSucceeded_SIZE(1);
    ASSERT_from_writePolyValue_SIZE(1);
    ASSERT_POLY_WRITE(0, Svc::PolyDbCfg::PolyDbEntry::POLYDB_ENTRY_03, Svc::MeasurementStatus::STALE, POLY_WRITE_TIME,
                      Fw::PolyType(static_cast<I32>(0x11223344)));
    ASSERT_from_readPolyValue_SIZE(0);
    ASSERT_EVENTS_SequenceBacktrace_SIZE(1);
    ASSERT_EQ(this->eventHistory_SequenceBacktrace->at(0).hostFunction, WasmSequencer_HostFunction::POLYDB_WRITE);
}

TEST_F(WasmSequencerPolyTester, PolyWriteLargestValue) {
    REQUIREMENT("WASM-SEQ-028");
    // An F64 is the largest serialized value, exactly FPRIME_POLY_VALUE_MAX_SIZE bytes
    StagedAsset file_asset(*this, "poly_write_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->setGlobalI32("value_ptr", 80);
    this->setGlobalI32("value_size", Fw::PolyType::SERIALIZED_SIZE);
    this->setGlobalI32("status", Svc::MeasurementStatus::OK);
    this->invokePolyModule();

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    this->assertSequenceFailureCount(0);
    ASSERT_from_writePolyValue_SIZE(1);
    const auto& e = this->fromPortHistory_writePolyValue->at(0);
    ASSERT_EQ(e.status, Svc::MeasurementStatus::OK);
    // PolyType's operator== never matches floating point, so compare the value directly
    ASSERT_TRUE(e.val.isF64());
    ASSERT_EQ(static_cast<F64>(e.val), 1.5);
}

TEST_F(WasmSequencerPolyTester, PolyWriteIgnoresBytesPastValue) {
    REQUIREMENT("WASM-SEQ-028");
    // value_size may cover more than the value (here the whole 12-byte maximum): the type tag
    // sizes the value and the trailing bytes are ignored
    StagedAsset file_asset(*this, "poly_write_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->setGlobalI32("value_size", Fw::PolyType::SERIALIZED_SIZE);
    this->invokePolyModule();

    ASSERT_EQ(this->controllerState(), ControllerState::READY);
    this->assertSequenceFailureCount(0);
    ASSERT_from_writePolyValue_SIZE(1);
    ASSERT_POLY_WRITE(0, Svc::PolyDbCfg::PolyDbEntry::POLYDB_ENTRY_03, Svc::MeasurementStatus::STALE, POLY_WRITE_TIME,
                      Fw::PolyType(static_cast<I32>(0x11223344)));
}

TEST_F(WasmSequencerPolyTester, PolyWriteTruncatedValueFails) {
    REQUIREMENT("WASM-SEQ-019");
    // 6 of an I32's 8 serialized bytes: the tag promises more than the guest supplied
    StagedAsset file_asset(*this, "poly_write_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->setGlobalI32("value_size", 6);
    this->invokePolyModule();

    this->assertHostFailure(WasmSequencer_HostFunction::POLYDB_WRITE);
    ASSERT_from_writePolyValue_SIZE(0);
    ASSERT_EVENTS_HostFunctionDeserializeFailed_SIZE(1);
    ASSERT_EVENTS_HostFunctionDeserializeFailed(0, WasmSequencer_HostFunction::POLYDB_WRITE,
                                                WasmSequencer_GuestBuffer::VALUE,
                                                static_cast<I32>(Fw::FW_DESERIALIZE_SIZE_MISMATCH));
}

TEST_F(WasmSequencerPolyTester, PolyWriteUnknownTypeTagFails) {
    REQUIREMENT("WASM-SEQ-019");
    StagedAsset file_asset(*this, "poly_write_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->setGlobalI32("value_ptr", 64);
    this->invokePolyModule();

    this->assertHostFailure(WasmSequencer_HostFunction::POLYDB_WRITE);
    ASSERT_from_writePolyValue_SIZE(0);
    ASSERT_EVENTS_HostFunctionDeserializeFailed_SIZE(1);
    ASSERT_EVENTS_HostFunctionDeserializeFailed(0, WasmSequencer_HostFunction::POLYDB_WRITE,
                                                WasmSequencer_GuestBuffer::VALUE,
                                                static_cast<I32>(Fw::FW_DESERIALIZE_FORMAT_ERROR));
}

TEST_F(WasmSequencerPolyTester, PolyWriteNoTypeValueFails) {
    REQUIREMENT("WASM-SEQ-019");
    // The no-type tag deserializes to an error rather than writing an empty value to PolyDb
    StagedAsset file_asset(*this, "poly_write_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->setGlobalI32("value_ptr", 72);
    this->setGlobalI32("value_size", 4);
    this->invokePolyModule();

    this->assertHostFailure(WasmSequencer_HostFunction::POLYDB_WRITE);
    ASSERT_from_writePolyValue_SIZE(0);
    ASSERT_EVENTS_HostFunctionDeserializeFailed_SIZE(1);
    ASSERT_EVENTS_HostFunctionDeserializeFailed(0, WasmSequencer_HostFunction::POLYDB_WRITE,
                                                WasmSequencer_GuestBuffer::VALUE,
                                                static_cast<I32>(Fw::FW_DESERIALIZE_FORMAT_ERROR));
}

TEST_F(WasmSequencerPolyTester, PolyWriteEmptyValueFails) {
    REQUIREMENT("WASM-SEQ-019");
    StagedAsset file_asset(*this, "poly_write_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->setGlobalI32("value_size", 0);
    this->invokePolyModule();

    this->assertHostFailure(WasmSequencer_HostFunction::POLYDB_WRITE);
    ASSERT_from_writePolyValue_SIZE(0);
    ASSERT_EVENTS_HostFunctionDeserializeFailed_SIZE(1);
    ASSERT_EVENTS_HostFunctionDeserializeFailed(0, WasmSequencer_HostFunction::POLYDB_WRITE,
                                                WasmSequencer_GuestBuffer::VALUE,
                                                static_cast<I32>(Fw::FW_DESERIALIZE_BUFFER_EMPTY));
}

TEST_F(WasmSequencerPolyTester, PolyWritePointerValueFails) {
    REQUIREMENT("WASM-SEQ-019");
    // A guest-chosen pointer is refused so it never reaches a PolyDb consumer
    StagedAsset file_asset(*this, "poly_write_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->setGlobalI32("value_ptr", 48);
    this->setGlobalI32("value_size", Fw::PolyType::SERIALIZED_SIZE);
    this->invokePolyModule();

    this->assertHostFailure(WasmSequencer_HostFunction::POLYDB_WRITE);
    ASSERT_from_writePolyValue_SIZE(0);
    ASSERT_EVENTS_PolyValueRejected_SIZE(1);
    ASSERT_EVENTS_PolyValueRejected(0, WasmSequencer_HostFunction::POLYDB_WRITE,
                                    Svc::PolyDbCfg::PolyDbEntry::POLYDB_ENTRY_03,
                                    WasmSequencer_PolyValueRejectReason::POINTER);
}

TEST_F(WasmSequencerPolyTester, PolyWriteInvalidTimeFails) {
    REQUIREMENT("WASM-SEQ-019");
    // A microseconds field of a whole second is rejected rather than asserting in Fw::Time later
    StagedAsset file_asset(*this, "poly_write_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->setGlobalI32("time_ptr", 32);
    this->invokePolyModule();

    this->assertHostFailure(WasmSequencer_HostFunction::POLYDB_WRITE);
    ASSERT_from_writePolyValue_SIZE(0);
    ASSERT_EVENTS_HostFunctionDeserializeFailed_SIZE(1);
    ASSERT_EVENTS_HostFunctionDeserializeFailed(0, WasmSequencer_HostFunction::POLYDB_WRITE,
                                                WasmSequencer_GuestBuffer::TIME,
                                                static_cast<I32>(Fw::FW_DESERIALIZE_FORMAT_ERROR));
}

TEST_F(WasmSequencerPolyTester, PolyWriteValueTooLargeTraps) {
    REQUIREMENT("WASM-SEQ-019");
    StagedAsset file_asset(*this, "poly_write_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->setGlobalI32("value_size", Fw::PolyType::SERIALIZED_SIZE + 1);
    this->invokePolyModule();

    this->assertTrappedBeforeDispatch();
    ASSERT_EVENTS_BufferTooLarge_SIZE(1);
    ASSERT_EVENTS_BufferTooLarge(0, WasmSequencer_HostFunction::POLYDB_WRITE, Fw::PolyType::SERIALIZED_SIZE + 1,
                                 Fw::PolyType::SERIALIZED_SIZE);
}

TEST_F(WasmSequencerPolyTester, PolyWriteTimeSizeTooSmallTraps) {
    REQUIREMENT("WASM-SEQ-019");
    StagedAsset file_asset(*this, "poly_write_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->setGlobalI32("time_size", 8);
    this->invokePolyModule();

    this->assertTrappedBeforeDispatch();
    ASSERT_EVENTS_BufferTooSmall_SIZE(1);
    ASSERT_EVENTS_BufferTooSmall(0, WasmSequencer_HostFunction::POLYDB_WRITE, 8, Fw::Time::SERIALIZED_SIZE);
}

TEST_F(WasmSequencerPolyTester, PolyWriteTimeSizeTooLargeTraps) {
    REQUIREMENT("WASM-SEQ-019");
    StagedAsset file_asset(*this, "poly_write_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->setGlobalI32("time_size", 16);
    this->invokePolyModule();

    this->assertTrappedBeforeDispatch();
    ASSERT_EVENTS_BufferTooLarge_SIZE(1);
    ASSERT_EVENTS_BufferTooLarge(0, WasmSequencer_HostFunction::POLYDB_WRITE, 16, Fw::Time::SERIALIZED_SIZE);
}

TEST_F(WasmSequencerPolyTester, PolyWriteIdNotAnEntryTraps) {
    REQUIREMENT("WASM-SEQ-019");
    StagedAsset file_asset(*this, "poly_write_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->setGlobalI64("id", Svc::PolyDbCfg::PolyDbEntry::NUM_CONSTANTS);
    this->invokePolyModule();

    this->assertTrappedBeforeDispatch();
    ASSERT_EVENTS_HostFunctionInvalidId_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidId(0, WasmSequencer_HostFunction::POLYDB_WRITE,
                                        static_cast<I64>(Svc::PolyDbCfg::PolyDbEntry::NUM_CONSTANTS));
}

TEST_F(WasmSequencerPolyTester, PolyWriteIdTooLargeDoesNotAlias) {
    REQUIREMENT("WASM-SEQ-019");
    const I64 aliasing = static_cast<I64>(0x100000002LL);
    StagedAsset file_asset(*this, "poly_write_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->setGlobalI64("id", aliasing);
    this->invokePolyModule();

    this->assertTrappedBeforeDispatch();
    ASSERT_EVENTS_HostFunctionInvalidId_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidId(0, WasmSequencer_HostFunction::POLYDB_WRITE, aliasing);
}

TEST_F(WasmSequencerPolyTester, PolyWriteInvalidStatusTraps) {
    REQUIREMENT("WASM-SEQ-019");
    StagedAsset file_asset(*this, "poly_write_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->setGlobalI32("status", 3);
    this->invokePolyModule();

    this->assertTrappedBeforeDispatch();
    ASSERT_EVENTS_InvalidMeasurementStatusValue_SIZE(1);
    ASSERT_EVENTS_InvalidMeasurementStatusValue(0, 3);
}

TEST_F(WasmSequencerPolyTester, PolyWriteStatusDoesNotAlias) {
    REQUIREMENT("WASM-SEQ-019");
    // 256 would narrow to OK (0) if the status were cast to its U8 serial type before checking
    StagedAsset file_asset(*this, "poly_write_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->setGlobalI32("status", 256);
    this->invokePolyModule();

    this->assertTrappedBeforeDispatch();
    ASSERT_EVENTS_InvalidMeasurementStatusValue_SIZE(1);
    ASSERT_EVENTS_InvalidMeasurementStatusValue(0, 256);
}

TEST_F(WasmSequencerPolyTester, PolyWritePortNotConnectedTraps) {
    REQUIREMENT("WASM-SEQ-019");
    this->disconnectWritePolyValue(0);

    StagedAsset file_asset(*this, "poly_write_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->invokePolyModule();

    this->assertTrappedBeforeDispatch();
    ASSERT_EVENTS_HostFunctionInvalidPort_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidPort(0, WasmSequencer_HostFunction::POLYDB_WRITE, 0, 0);
}

TEST_F(WasmSequencerPolyTester, PolyWriteBadTimePointerFails) {
    REQUIREMENT("WASM-SEQ-019");
    StagedAsset file_asset(*this, "poly_write_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->setGlobalI32("time_ptr", 10000);
    this->invokePolyModule();

    this->assertHostFailure(WasmSequencer_HostFunction::POLYDB_WRITE);
    ASSERT_from_writePolyValue_SIZE(0);
    ASSERT_EVENTS_HostFunctionInvalidPointer_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidPointer(0, WasmSequencer_HostFunction::POLYDB_WRITE,
                                             WasmSequencer_Status::ERR_MEM_OUT_OF_BOUNDS);
}

TEST_F(WasmSequencerPolyTester, PolyWriteBadValuePointerFails) {
    REQUIREMENT("WASM-SEQ-019");
    StagedAsset file_asset(*this, "poly_write_args.wasm");
    this->loadPolyModule(file_asset.file());
    this->setGlobalI32("value_ptr", 10000);
    this->invokePolyModule();

    this->assertHostFailure(WasmSequencer_HostFunction::POLYDB_WRITE);
    ASSERT_from_writePolyValue_SIZE(0);
    ASSERT_EVENTS_HostFunctionInvalidPointer_SIZE(1);
    ASSERT_EVENTS_HostFunctionInvalidPointer(0, WasmSequencer_HostFunction::POLYDB_WRITE,
                                             WasmSequencer_Status::ERR_MEM_OUT_OF_BOUNDS);
}

}  // namespace Svc

int main(int argc, char** argv) {
    ::testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
