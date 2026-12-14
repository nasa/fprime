// ======================================================================
// \title  WasmSequencerHost.cpp
// \author tumbar
// \brief  cpp file for WasmSequencer Wasm Host functions
// ======================================================================

#include <limits>

#include "Fw/Cmd/CmdResponseEnumAc.hpp"
#include "Fw/Log/LogSeverityEnumAc.hpp"
#include "Fw/Prm/ParamValidEnumAc.hpp"
#include "Fw/Tlm/TlmValidEnumAc.hpp"
#include "Fw/Types/Assert.hpp"
#include "Fw/Types/PolyType.hpp"
#include "Svc/PolyIf/MeasurementStatusEnumAc.hpp"
#include "Svc/Seq/BlockStateEnumAc.hpp"
#include "Svc/WasmSequencer/WasmSequencer.hpp"
#include "Svc/WasmSequencer/WasmSequencerComponentAc.hpp"
#include "Svc/WasmSequencer/WasmSequencer_HostFunctionEnumAc.hpp"
#include "config/FppConstantsAc.hpp"
#include "config/FwChanIdTypeAliasAc.h"
#include "config/FwPacketDescriptorTypeAliasAc.h"
#include "config/FwPrmIdTypeAliasAc.h"
#include "config/PolyDbEntryEnumAc.hpp"
#include "fprime.h"
#include "spacewasm.h"

// Guest ABI cross-checks
namespace {
//! True when a guest ABI ordinal equals its framework enum counterpart. The two are
//! unrelated enumeration types, so compare their widened values rather than the
//! enumerators (which -Wenum-compare rejects).
template <typename GuestEnum, typename FrameworkEnum>
constexpr bool sameOrdinal(GuestEnum guest, FrameworkEnum framework) {
    return static_cast<I32>(guest) == static_cast<I32>(framework);
}
}  // namespace

static_assert(sameOrdinal(FPRIME_TLM_VALID, Fw::TlmValid::VALID), "guest FPRIME_TLM_* must match Fw::TlmValid");
static_assert(sameOrdinal(FPRIME_TLM_INVALID, Fw::TlmValid::INVALID), "guest FPRIME_TLM_* must match Fw::TlmValid");

static_assert(sameOrdinal(FPRIME_PARAM_UNINIT, Fw::ParamValid::UNINIT),
              "guest FPRIME_PARAM_* must match Fw::ParamValid");
static_assert(sameOrdinal(FPRIME_PARAM_VALID, Fw::ParamValid::VALID), "guest FPRIME_PARAM_* must match Fw::ParamValid");
static_assert(sameOrdinal(FPRIME_PARAM_INVALID, Fw::ParamValid::INVALID),
              "guest FPRIME_PARAM_* must match Fw::ParamValid");
static_assert(sameOrdinal(FPRIME_PARAM_DEFAULT, Fw::ParamValid::DEFAULT),
              "guest FPRIME_PARAM_* must match Fw::ParamValid");

static_assert(sameOrdinal(FPRIME_CMD_OK, Fw::CmdResponse::OK), "guest FPRIME_CMD_* must match Fw::CmdResponse");
static_assert(sameOrdinal(FPRIME_CMD_INVALID_OPCODE, Fw::CmdResponse::INVALID_OPCODE),
              "guest FPRIME_CMD_* must match Fw::CmdResponse");
static_assert(sameOrdinal(FPRIME_CMD_VALIDATION_ERROR, Fw::CmdResponse::VALIDATION_ERROR),
              "guest FPRIME_CMD_* must match Fw::CmdResponse");
static_assert(sameOrdinal(FPRIME_CMD_FORMAT_ERROR, Fw::CmdResponse::FORMAT_ERROR),
              "guest FPRIME_CMD_* must match Fw::CmdResponse");
static_assert(sameOrdinal(FPRIME_CMD_EXECUTION_ERROR, Fw::CmdResponse::EXECUTION_ERROR),
              "guest FPRIME_CMD_* must match Fw::CmdResponse");
static_assert(sameOrdinal(FPRIME_CMD_BUSY, Fw::CmdResponse::BUSY), "guest FPRIME_CMD_* must match Fw::CmdResponse");
static_assert(sameOrdinal(FPRIME_CMD_CLEARED, Fw::CmdResponse::CLEARED),
              "guest FPRIME_CMD_* must match Fw::CmdResponse");

static_assert(sameOrdinal(FPRIME_EVENT_FATAL, Fw::LogSeverity::FATAL),
              "guest FPRIME_EVENT_* must match Fw::LogSeverity");
static_assert(sameOrdinal(FPRIME_EVENT_WARNING_HI, Fw::LogSeverity::WARNING_HI),
              "guest FPRIME_EVENT_* must match Fw::LogSeverity");
static_assert(sameOrdinal(FPRIME_EVENT_WARNING_LO, Fw::LogSeverity::WARNING_LO),
              "guest FPRIME_EVENT_* must match Fw::LogSeverity");
static_assert(sameOrdinal(FPRIME_EVENT_COMMAND, Fw::LogSeverity::COMMAND),
              "guest FPRIME_EVENT_* must match Fw::LogSeverity");
static_assert(sameOrdinal(FPRIME_EVENT_ACTIVITY_HI, Fw::LogSeverity::ACTIVITY_HI),
              "guest FPRIME_EVENT_* must match Fw::LogSeverity");
static_assert(sameOrdinal(FPRIME_EVENT_ACTIVITY_LO, Fw::LogSeverity::ACTIVITY_LO),
              "guest FPRIME_EVENT_* must match Fw::LogSeverity");
static_assert(sameOrdinal(FPRIME_EVENT_DIAGNOSTIC, Fw::LogSeverity::DIAGNOSTIC),
              "guest FPRIME_EVENT_* must match Fw::LogSeverity");

static_assert(sameOrdinal(FPRIME_POLY_DB_MEASUREMENT_OK, Svc::MeasurementStatus::OK),
              "guest FPRIME_POLY_DB_MEASUREMENT_* must match Svc::MeasurementStatus");
static_assert(sameOrdinal(FPRIME_POLY_DB_MEASUREMENT_FAILURE, Svc::MeasurementStatus::FAILURE),
              "guest FPRIME_POLY_DB_MEASUREMENT_* must match Svc::MeasurementStatus");
static_assert(sameOrdinal(FPRIME_POLY_DB_MEASUREMENT_STALE, Svc::MeasurementStatus::STALE),
              "guest FPRIME_POLY_DB_MEASUREMENT_* must match Svc::MeasurementStatus");
static_assert(FPRIME_POLY_VALUE_MAX_SIZE == Fw::PolyType::SERIALIZED_SIZE,
              "guest FPRIME_POLY_VALUE_MAX_SIZE must match Fw::PolyType::SERIALIZED_SIZE");

namespace {
//! Narrow a guest 64-bit PolyDb entry id to a PolyDbEntry. Returns false when the id is
//! outside the entry enum's serial range or is not one of its constants: casting such an id
//! directly would silently alias a different, valid entry.
bool toPolyDbEntry(I64 id, Svc::PolyDbCfg::PolyDbEntry::T& entry) {
    using SerialType = Svc::PolyDbCfg::PolyDbEntry::SerialType;
    if (id < 0 || static_cast<U64>(id) > static_cast<U64>(std::numeric_limits<SerialType>::max()) ||
        !Svc::PolyDbCfg::PolyDbEntry::isValid(static_cast<SerialType>(id))) {
        return false;
    }
    entry = static_cast<Svc::PolyDbCfg::PolyDbEntry::T>(id);
    return true;
}
}  // namespace

namespace Svc {

//! Member-function signature of a spacewasm host-function handler.
using HostFn = spacewasm_hostcall_result_t (WasmSequencer::*)(struct spacewasm_caller_t*,
                                                              const struct spacewasm_value_t*,
                                                              size_t,
                                                              struct spacewasm_value_t*);

//! Named trampoline adapting spacewasm's C host-function ABI to a member handler.
template <HostFn Handler>
static spacewasm_hostcall_result_t hostFunctionTrampoline(struct spacewasm_caller_t* caller,
                                                          void* userdata,
                                                          const struct spacewasm_value_t* params,
                                                          size_t n_params,
                                                          struct spacewasm_value_t* out_result) {
    FW_ASSERT(userdata != nullptr);
    return (static_cast<WasmSequencer*>(userdata)->*Handler)(caller, params, n_params, out_result);
}

void WasmSequencer ::hostFprimeV1(spacewasm_host_t* host) {
    spacewasm_status_t status;
    U32 module_idx;
    constexpr U32 HOST_FUNCTION_COUNT = 14;
    status = spacewasm_add_host_module(host, "fprime_v1", HOST_FUNCTION_COUNT, 0, &module_idx);
    FW_ASSERT(status == SPACEWASM_OK, status);

    status = spacewasm_add_host_function(host, module_idx, "exit", "i", "",
                                         &hostFunctionTrampoline<&WasmSequencer::wasmExit>, this);
    FW_ASSERT(status == SPACEWASM_OK, status);

    status = spacewasm_add_host_function(host, module_idx, "panic", "i", "",
                                         &hostFunctionTrampoline<&WasmSequencer::wasmPanic>, this);
    FW_ASSERT(status == SPACEWASM_OK, status);

    status = spacewasm_add_host_function(host, module_idx, "args", "ii", "i",
                                         &hostFunctionTrampoline<&WasmSequencer::wasmArgs>, this);
    FW_ASSERT(status == SPACEWASM_OK, status);

    status = spacewasm_add_host_function(host, module_idx, "time", "ii", "",
                                         &hostFunctionTrampoline<&WasmSequencer::wasmTime>, this);
    FW_ASSERT(status == SPACEWASM_OK, status);

    status = spacewasm_add_host_function(host, module_idx, "tlm", "Iiiii", "i",
                                         &hostFunctionTrampoline<&WasmSequencer::wasmReadTelemetry>, this);
    FW_ASSERT(status == SPACEWASM_OK, status);

    status = spacewasm_add_host_function(host, module_idx, "prm", "Iii", "i",
                                         &hostFunctionTrampoline<&WasmSequencer::wasmReadParameter>, this);
    FW_ASSERT(status == SPACEWASM_OK, status);

    status = spacewasm_add_host_function(host, module_idx, "cmd", "ii", "i",
                                         &hostFunctionTrampoline<&WasmSequencer::wasmCommand>, this);
    FW_ASSERT(status == SPACEWASM_OK, status);

    status = spacewasm_add_host_function(host, module_idx, "event", "iii", "",
                                         &hostFunctionTrampoline<&WasmSequencer::wasmEvent>, this);
    FW_ASSERT(status == SPACEWASM_OK, status);

    status = spacewasm_add_host_function(host, module_idx, "rsleep", "I", "",
                                         &hostFunctionTrampoline<&WasmSequencer::wasmRsleep>, this);
    FW_ASSERT(status == SPACEWASM_OK, status);

    status = spacewasm_add_host_function(host, module_idx, "asleep", "I", "",
                                         &hostFunctionTrampoline<&WasmSequencer::wasmAsleep>, this);
    FW_ASSERT(status == SPACEWASM_OK, status);

    status = spacewasm_add_host_function(host, module_idx, "serial_send", "iii", "",
                                         &hostFunctionTrampoline<&WasmSequencer::wasmSerialOut>, this);
    FW_ASSERT(status == SPACEWASM_OK, status);

    status = spacewasm_add_host_function(host, module_idx, "serial_recv", "iiiii", "i",
                                         &hostFunctionTrampoline<&WasmSequencer::wasmSerialRecv>, this);
    FW_ASSERT(status == SPACEWASM_OK, status);

    status = spacewasm_add_host_function(host, module_idx, "poly_read", "Iiiii", "i",
                                         &hostFunctionTrampoline<&WasmSequencer::wasmPolyRead>, this);
    FW_ASSERT(status == SPACEWASM_OK, status);

    status = spacewasm_add_host_function(host, module_idx, "poly_write", "Iiiiii", "",
                                         &hostFunctionTrampoline<&WasmSequencer::wasmPolyWrite>, this);
    FW_ASSERT(status == SPACEWASM_OK, status);
}

spacewasm_hostcall_result_t WasmSequencer::wasmExit(spacewasm_caller_t* caller,
                                                    const spacewasm_value_t* params,
                                                    size_t n_params,
                                                    spacewasm_value_t*) {
    FW_ASSERT(!this->m_pendingHostFunction.isPending());
    FW_ASSERT(params != nullptr);
    FW_ASSERT(n_params == 1, static_cast<FwAssertArgType>(n_params));

    FW_ASSERT(params[0].tag == spacewasm_valtype_t::SPACEWASM_I32, params[0].tag);

    this->m_exit.reason = WasmSequencer_ExitReason::HOST_EXIT;
    this->m_exit.code = params[0].u.i32_;

    return SPACEWASM_TRAP;
}

spacewasm_hostcall_result_t WasmSequencer::wasmPanic(spacewasm_caller_t* caller,
                                                     const spacewasm_value_t* params,
                                                     size_t n_params,
                                                     spacewasm_value_t*) {
    FW_ASSERT(!this->m_pendingHostFunction.isPending());
    FW_ASSERT(params != nullptr);
    FW_ASSERT(n_params == 1, static_cast<FwAssertArgType>(n_params));

    FW_ASSERT(params[0].tag == spacewasm_valtype_t::SPACEWASM_I32, params[0].tag);

    this->m_exit.reason = WasmSequencer_ExitReason::HOST_PANIC;
    this->m_exit.code = params[0].u.i32_;

    return SPACEWASM_TRAP;
}

spacewasm_hostcall_result_t WasmSequencer::wasmArgs(spacewasm_caller_t* caller,
                                                    const spacewasm_value_t* params,
                                                    size_t n_params,
                                                    spacewasm_value_t* ret) {
    FW_ASSERT(!this->m_pendingHostFunction.isPending());
    FW_ASSERT(params != nullptr);
    FW_ASSERT(n_params == 2, static_cast<FwAssertArgType>(n_params));

    FW_ASSERT(params[0].tag == spacewasm_valtype_t::SPACEWASM_I32, params[0].tag);
    FW_ASSERT(params[1].tag == spacewasm_valtype_t::SPACEWASM_I32, params[1].tag);
    FW_ASSERT(ret != nullptr);

    // Deprecated: this sequencer does not pass arguments to a sequence
    ret->tag = spacewasm_valtype_t::SPACEWASM_I32;
    ret->u.i32_ = 0;

    return SPACEWASM_CONTINUE_SOME;
}

spacewasm_hostcall_result_t WasmSequencer::wasmTime(spacewasm_caller_t* caller,
                                                    const spacewasm_value_t* params,
                                                    size_t n_params,
                                                    spacewasm_value_t*) {
    FW_ASSERT(!this->m_pendingHostFunction.isPending());
    FW_ASSERT(params != nullptr);
    FW_ASSERT(n_params == 2, static_cast<FwAssertArgType>(n_params));
    FW_ASSERT(params[0].tag == spacewasm_valtype_t::SPACEWASM_I32, params[0].tag);
    FW_ASSERT(params[1].tag == spacewasm_valtype_t::SPACEWASM_I32, params[1].tag);

    const U32 time_ptr = static_cast<U32>(params[0].u.i32_);
    const U32 time_size = static_cast<U32>(params[1].u.i32_);

    spacewasm_hostcall_result_t return_status;
    if (time_size < Fw::Time::SERIALIZED_SIZE) {
        // We expect an exact match for serialized time
        this->log_WARNING_HI_BufferTooSmall(WasmSequencer_HostFunction::TIME, time_size, Fw::Time::SERIALIZED_SIZE);
        return_status = SPACEWASM_TRAP;
    } else if (time_size > Fw::Time::SERIALIZED_SIZE) {
        // We expect an exact match for serialized time
        this->log_WARNING_HI_BufferTooLarge(WasmSequencer_HostFunction::TIME, time_size, Fw::Time::SERIALIZED_SIZE);
        return_status = SPACEWASM_TRAP;
    } else {
        this->m_pendingHostFunction.kind = WasmSequencer_HostFunction::TIME;
        this->m_pendingHostFunction.caller = caller;
        this->m_pendingHostFunction.u.time.ptr = time_ptr;
        this->m_pendingHostFunction.u.time.len = time_size;

        // Always pause the interpreter to allow the state machine to process this request
        return_status = SPACEWASM_PAUSE;
    }

    return return_status;
}

spacewasm_hostcall_result_t WasmSequencer::wasmReadTelemetry(spacewasm_caller_t* caller,
                                                             const spacewasm_value_t* params,
                                                             size_t n_params,
                                                             spacewasm_value_t*) {
    FW_ASSERT(!this->m_pendingHostFunction.isPending());
    // These are automatically validated by spacewasm so it should be safe to assert them
    FW_ASSERT(params != nullptr);
    FW_ASSERT(n_params == 5, static_cast<FwAssertArgType>(n_params));

    // FwChanIdType always in 64-bits
    FW_ASSERT(params[0].tag == spacewasm_valtype_t::SPACEWASM_I64, params[0].tag);
    FW_ASSERT(params[1].tag == spacewasm_valtype_t::SPACEWASM_I32, params[1].tag);
    FW_ASSERT(params[2].tag == spacewasm_valtype_t::SPACEWASM_I32, params[2].tag);
    FW_ASSERT(params[3].tag == spacewasm_valtype_t::SPACEWASM_I32, params[3].tag);
    FW_ASSERT(params[4].tag == spacewasm_valtype_t::SPACEWASM_I32, params[4].tag);

    I64 id = params[0].u.i64_;
    const U32 time_ptr = static_cast<U32>(params[1].u.i32_);
    const U32 time_size = static_cast<U32>(params[2].u.i32_);
    const U32 value_ptr = static_cast<U32>(params[3].u.i32_);
    const U32 value_size = static_cast<U32>(params[4].u.i32_);

    // The telemetry port is a plain (not required) output port, so guard against an
    // unconnected deployment before dispatching; the generated invoker would FW_ASSERT.
    if (!this->isConnected_getTlmChan_OutputPort(0)) {
        this->log_WARNING_HI_HostFunctionInvalidPort(WasmSequencer_HostFunction::TELEMETRY, 0, 0);
        return SPACEWASM_TRAP;
    }

    spacewasm_hostcall_result_t return_status;
    if (time_size < Fw::Time::SERIALIZED_SIZE) {
        // We expect an exact match for serialized time
        this->log_WARNING_HI_BufferTooSmall(WasmSequencer_HostFunction::TELEMETRY, time_size,
                                            Fw::Time::SERIALIZED_SIZE);
        return_status = SPACEWASM_TRAP;
    } else if (time_size > Fw::Time::SERIALIZED_SIZE) {
        // We expect an exact match for serialized time
        this->log_WARNING_HI_BufferTooLarge(WasmSequencer_HostFunction::TELEMETRY, time_size,
                                            Fw::Time::SERIALIZED_SIZE);
        return_status = SPACEWASM_TRAP;
    } else if (id < 0 || static_cast<U64>(id) > static_cast<U64>(std::numeric_limits<FwChanIdType>::max())) {
        // A guest id that does not fit FwChanIdType would silently alias a different,
        // valid channel if cast directly. Reject it instead of truncating.
        this->log_WARNING_HI_HostFunctionInvalidId(WasmSequencer_HostFunction::TELEMETRY, id);
        return_status = SPACEWASM_TRAP;
    } else {
        this->m_pendingHostFunction.kind = WasmSequencer_HostFunction::TELEMETRY;
        this->m_pendingHostFunction.caller = caller;
        this->m_pendingHostFunction.u.telemetry.chanId = static_cast<FwChanIdType>(id);
        this->m_pendingHostFunction.u.telemetry.timePtr = time_ptr;
        this->m_pendingHostFunction.u.telemetry.timeLen = time_size;
        this->m_pendingHostFunction.u.telemetry.valuePtr = value_ptr;
        this->m_pendingHostFunction.u.telemetry.valueLen = value_size;

        // Always pause the interpreter to allow the state machine to process this request
        return_status = SPACEWASM_PAUSE;
    }

    return return_status;
}

spacewasm_hostcall_result_t WasmSequencer::wasmReadParameter(spacewasm_caller_t* caller,
                                                             const spacewasm_value_t* params,
                                                             size_t n_params,
                                                             spacewasm_value_t*) {
    FW_ASSERT(!this->m_pendingHostFunction.isPending());
    // These are automatically validated by spacewasm so it should be safe to assert them
    FW_ASSERT(params != nullptr);
    FW_ASSERT(n_params == 3, static_cast<FwAssertArgType>(n_params));

    // FwPrmIdType always in 64-bits
    FW_ASSERT(params[0].tag == spacewasm_valtype_t::SPACEWASM_I64, params[0].tag);
    FW_ASSERT(params[1].tag == spacewasm_valtype_t::SPACEWASM_I32, params[1].tag);
    FW_ASSERT(params[2].tag == spacewasm_valtype_t::SPACEWASM_I32, params[2].tag);

    I64 id = params[0].u.i64_;
    const U32 ptr = static_cast<U32>(params[1].u.i32_);
    const U32 len = static_cast<U32>(params[2].u.i32_);

    // The parameter port is a plain (not required) output port, so guard against an
    // unconnected deployment before dispatching; the generated invoker would FW_ASSERT.
    if (!this->isConnected_getParam_OutputPort(0)) {
        this->log_WARNING_HI_HostFunctionInvalidPort(WasmSequencer_HostFunction::PARAMETER, 0, 0);
        return SPACEWASM_TRAP;
    }

    if (id < 0 || static_cast<U64>(id) > static_cast<U64>(std::numeric_limits<FwPrmIdType>::max())) {
        // A guest id that does not fit FwPrmIdType would silently alias a different,
        // valid parameter if cast directly. Reject it instead of truncating. Compare in U64 so the
        // bound holds even if FwPrmIdType is configured wider than I64's positive range.
        this->log_WARNING_HI_HostFunctionInvalidId(WasmSequencer_HostFunction::PARAMETER, id);
        return SPACEWASM_TRAP;
    }

    this->m_pendingHostFunction.kind = WasmSequencer_HostFunction::PARAMETER;
    this->m_pendingHostFunction.caller = caller;
    this->m_pendingHostFunction.u.parameter.prmId = static_cast<FwPrmIdType>(id);
    this->m_pendingHostFunction.u.parameter.ptr = ptr;
    this->m_pendingHostFunction.u.parameter.len = len;

    // Always pause the interpreter to allow the state machine to process this request
    return SPACEWASM_PAUSE;
}

spacewasm_hostcall_result_t WasmSequencer::wasmCommand(struct spacewasm_caller_t* caller,
                                                       const struct spacewasm_value_t* params,
                                                       size_t n_params,
                                                       struct spacewasm_value_t* out_result) {
    FW_ASSERT(!this->m_pendingHostFunction.isPending());
    // These are automatically validated by spacewasm so it should be safe to assert them
    FW_ASSERT(params != nullptr);
    FW_ASSERT(n_params == 2, static_cast<FwAssertArgType>(n_params));
    FW_ASSERT(params[0].tag == spacewasm_valtype_t::SPACEWASM_I32, params[0].tag);
    FW_ASSERT(params[1].tag == spacewasm_valtype_t::SPACEWASM_I32, params[1].tag);

    const U32 ptr = static_cast<U32>(params[0].u.i32_);
    const U32 len = static_cast<U32>(params[1].u.i32_);

    // cmdOut is a plain (not required) output port, so guard against an unconnected
    // deployment before dispatching; the generated invoker would FW_ASSERT.
    if (!this->isConnected_cmdOut_OutputPort(0)) {
        this->log_WARNING_HI_HostFunctionInvalidPort(WasmSequencer_HostFunction::COMMAND, 0, 0);
        return SPACEWASM_TRAP;
    }

    constexpr const U32 maxPayload = FW_COM_BUFFER_MAX_SIZE - sizeof(FwPacketDescriptorType);
    spacewasm_hostcall_result_t return_status;
    if (len > maxPayload) {
        this->log_WARNING_HI_BufferTooLarge(WasmSequencer_HostFunction::COMMAND, len, maxPayload);
        return_status = SPACEWASM_TRAP;
    } else {
        this->m_pendingHostFunction.kind = WasmSequencer_HostFunction::COMMAND;
        this->m_pendingHostFunction.caller = caller;
        this->m_pendingHostFunction.u.command.ptr = ptr;
        this->m_pendingHostFunction.u.command.len = len;

        // Always pause the interpreter to allow the state machine to process this request
        return_status = SPACEWASM_PAUSE;
    }

    return return_status;
}

spacewasm_hostcall_result_t WasmSequencer::wasmEvent(spacewasm_caller_t* caller,
                                                     const spacewasm_value_t* params,
                                                     size_t n_params,
                                                     spacewasm_value_t*) {
    FW_ASSERT(!this->m_pendingHostFunction.isPending());
    // These are automatically validated by spacewasm so it should be safe to assert them
    FW_ASSERT(params != nullptr);
    FW_ASSERT(n_params == 3, static_cast<FwAssertArgType>(n_params));
    FW_ASSERT(params[0].tag == spacewasm_valtype_t::SPACEWASM_I32, params[0].tag);
    FW_ASSERT(params[1].tag == spacewasm_valtype_t::SPACEWASM_I32, params[1].tag);
    FW_ASSERT(params[2].tag == spacewasm_valtype_t::SPACEWASM_I32, params[2].tag);

    // The requested severity is validated when the event is dispatched (see the
    // EVENT case in dispatchPendingHostFunction). A forbidden or out-of-range
    // severity is reported (with the guest message) rather than trapping, so we
    // read the message here in all cases and stash the raw id.
    U32 ptr = static_cast<U32>(params[1].u.i32_);
    U32 len = static_cast<U32>(params[2].u.i32_);
    if (len > FW_LOG_STRING_MAX_SIZE) {
        len = FW_LOG_STRING_MAX_SIZE;
    }

    // Pend this event dispatch to be executed by the sequencer state machine
    this->m_pendingHostFunction.kind = WasmSequencer_HostFunction::EVENT;
    this->m_pendingHostFunction.caller = caller;
    this->m_pendingHostFunction.u.event.rawSeverity = static_cast<U32>(params[0].u.i32_);
    this->m_pendingHostFunction.u.event.msgPtr = ptr;
    this->m_pendingHostFunction.u.event.msgLen = len;

    return SPACEWASM_PAUSE;
}

spacewasm_hostcall_result_t WasmSequencer::wasmRsleep(spacewasm_caller_t* caller,
                                                      const spacewasm_value_t* params,
                                                      size_t n_params,
                                                      spacewasm_value_t*) {
    FW_ASSERT(!this->m_pendingHostFunction.isPending());
    FW_ASSERT(params != nullptr);
    FW_ASSERT(n_params == 1, static_cast<FwAssertArgType>(n_params));
    FW_ASSERT(params[0].tag == spacewasm_valtype_t::SPACEWASM_I64, params[0].tag);

    const U64 us = static_cast<U64>(params[0].u.i64_);

    // The seconds part of the duration must fit the U32 fields of Fw::Time; a
    // guest value large enough to overflow it would silently truncate. Reject it.
    if ((us / Fw::TimeConstants::USECONDS_PER_SECOND) > static_cast<U64>(std::numeric_limits<U32>::max())) {
        this->log_WARNING_HI_SleepDurationTooLarge(WasmSequencer_HostFunction::RSLEEP, us);
        return SPACEWASM_TRAP;
    }

    this->m_pendingHostFunction.kind = WasmSequencer_HostFunction::RSLEEP;
    this->m_pendingHostFunction.caller = caller;
    this->m_pendingHostFunction.u.rsleep.us = us;

    return SPACEWASM_PAUSE;
}

spacewasm_hostcall_result_t WasmSequencer::wasmAsleep(spacewasm_caller_t* caller,
                                                      const spacewasm_value_t* params,
                                                      size_t n_params,
                                                      spacewasm_value_t*) {
    FW_ASSERT(!this->m_pendingHostFunction.isPending());
    FW_ASSERT(params != nullptr);
    FW_ASSERT(n_params == 1, static_cast<FwAssertArgType>(n_params));
    FW_ASSERT(params[0].tag == spacewasm_valtype_t::SPACEWASM_I64, params[0].tag);

    const U64 us = static_cast<U64>(params[0].u.i64_);

    // The seconds part of the duration must fit the U32 fields of Fw::Time; a
    // guest value large enough to overflow it would silently truncate. Reject it.
    if ((us / Fw::TimeConstants::USECONDS_PER_SECOND) > static_cast<U64>(std::numeric_limits<U32>::max())) {
        this->log_WARNING_HI_SleepDurationTooLarge(WasmSequencer_HostFunction::ASLEEP, us);
        return SPACEWASM_TRAP;
    }

    this->m_pendingHostFunction.kind = WasmSequencer_HostFunction::ASLEEP;
    this->m_pendingHostFunction.caller = caller;
    this->m_pendingHostFunction.u.asleep.us = us;

    return SPACEWASM_PAUSE;
}

spacewasm_hostcall_result_t WasmSequencer::wasmSerialOut(spacewasm_caller_t* caller,
                                                         const spacewasm_value_t* params,
                                                         size_t n_params,
                                                         spacewasm_value_t*) {
    FW_ASSERT(!this->m_pendingHostFunction.isPending());
    // These are automatically validated by spacewasm so it should be safe to assert them
    FW_ASSERT(params != nullptr);
    FW_ASSERT(n_params == 3, static_cast<FwAssertArgType>(n_params));
    FW_ASSERT(params[0].tag == spacewasm_valtype_t::SPACEWASM_I32, params[0].tag);
    FW_ASSERT(params[1].tag == spacewasm_valtype_t::SPACEWASM_I32, params[1].tag);
    FW_ASSERT(params[2].tag == spacewasm_valtype_t::SPACEWASM_I32, params[2].tag);

    const I32 index = params[0].u.i32_;
    const U32 ptr = static_cast<U32>(params[1].u.i32_);
    const U32 len = static_cast<U32>(params[2].u.i32_);

    // Reject if the payload does not fit the copy-out buffer. A serialOut buffer that was never
    // configured (serialOutMaxSize == 0 in configure()) is null-backed with capacity 0; trap even a
    // zero-length send in that case rather than forwarding a null-backed buffer to serialOut_out.
    if (len > this->m_serialOutBuffer.getCapacity() || this->m_serialOutBuffer.getBuffAddr() == nullptr) {
        this->log_WARNING_HI_BufferTooLarge(WasmSequencer_HostFunction::SERIAL_OUT, len,
                                            static_cast<U32>(this->m_serialOutBuffer.getCapacity()));
        return SPACEWASM_TRAP;
    }

    if (index < 0 || index >= this->getNum_serialOut_OutputPorts() ||
        !this->isConnected_serialOut_OutputPort(static_cast<FwIndexType>(index))) {
        this->log_WARNING_HI_HostFunctionInvalidPort(WasmSequencer_HostFunction::SERIAL_OUT, index,
                                                     static_cast<U32>(this->getNum_serialOut_OutputPorts()));
        return SPACEWASM_TRAP;
    }

    this->m_pendingHostFunction.kind = WasmSequencer_HostFunction::SERIAL_OUT;
    this->m_pendingHostFunction.caller = caller;
    this->m_pendingHostFunction.u.serialOut.index = static_cast<U32>(index);
    this->m_pendingHostFunction.u.serialOut.ptr = ptr;
    this->m_pendingHostFunction.u.serialOut.len = len;

    // Always pause the interpreter to allow the state machine to process this request
    return SPACEWASM_PAUSE;
}

spacewasm_hostcall_result_t WasmSequencer::wasmSerialRecv(spacewasm_caller_t* caller,
                                                          const spacewasm_value_t* params,
                                                          size_t n_params,
                                                          spacewasm_value_t*) {
    FW_ASSERT(!this->m_pendingHostFunction.isPending());
    // These are automatically validated by spacewasm so it should be safe to assert them
    FW_ASSERT(params != nullptr);
    FW_ASSERT(n_params == 5, static_cast<FwAssertArgType>(n_params));
    FW_ASSERT(params[0].tag == spacewasm_valtype_t::SPACEWASM_I32, params[0].tag);
    FW_ASSERT(params[1].tag == spacewasm_valtype_t::SPACEWASM_I32, params[1].tag);
    FW_ASSERT(params[2].tag == spacewasm_valtype_t::SPACEWASM_I32, params[2].tag);
    FW_ASSERT(params[3].tag == spacewasm_valtype_t::SPACEWASM_I32, params[3].tag);
    FW_ASSERT(params[4].tag == spacewasm_valtype_t::SPACEWASM_I32, params[4].tag);

    const I32 index = params[0].u.i32_;
    const U32 data_ptr = static_cast<U32>(params[1].u.i32_);
    const U32 data_len = static_cast<U32>(params[2].u.i32_);
    const U32 actual_size_ptr = static_cast<U32>(params[3].u.i32_);
    const I32 block_type = params[4].u.i32_;

    if (index < 0 || index >= NUM_SERIALIN_INPUT_PORTS) {
        this->log_WARNING_HI_HostFunctionInvalidPort(WasmSequencer_HostFunction::SERIAL_RECV, index,
                                                     NUM_SERIALIN_INPUT_PORTS);
        return SPACEWASM_TRAP;
    }

    if (block_type < 0 || block_type > static_cast<I32>(std::numeric_limits<Svc::BlockState::SerialType>::max()) ||
        !Svc::BlockState::isValid(static_cast<Svc::BlockState::SerialType>(block_type))) {
        this->log_WARNING_HI_InvalidBlockingTypeValue(block_type);
        return SPACEWASM_TRAP;
    }

    this->m_pendingHostFunction.kind = WasmSequencer_HostFunction::SERIAL_RECV;
    this->m_pendingHostFunction.caller = caller;
    this->m_pendingHostFunction.u.serialRecv.index = static_cast<U32>(index);
    this->m_pendingHostFunction.u.serialRecv.dataPtr = data_ptr;
    this->m_pendingHostFunction.u.serialRecv.dataSize = data_len;
    this->m_pendingHostFunction.u.serialRecv.actualSizePtr = actual_size_ptr;
    this->m_pendingHostFunction.u.serialRecv.blockingType = static_cast<Svc::BlockState::T>(block_type);

    // Always pause the interpreter to allow the state machine to process this request
    return SPACEWASM_PAUSE;
}

spacewasm_hostcall_result_t WasmSequencer::wasmPolyRead(spacewasm_caller_t* caller,
                                                        const spacewasm_value_t* params,
                                                        size_t n_params,
                                                        spacewasm_value_t*) {
    FW_ASSERT(!this->m_pendingHostFunction.isPending());
    // These are automatically validated by spacewasm so it should be safe to assert them
    FW_ASSERT(params != nullptr);
    FW_ASSERT(n_params == 5, static_cast<FwAssertArgType>(n_params));
    FW_ASSERT(params[0].tag == spacewasm_valtype_t::SPACEWASM_I64, params[0].tag);
    FW_ASSERT(params[1].tag == spacewasm_valtype_t::SPACEWASM_I32, params[1].tag);
    FW_ASSERT(params[2].tag == spacewasm_valtype_t::SPACEWASM_I32, params[2].tag);
    FW_ASSERT(params[3].tag == spacewasm_valtype_t::SPACEWASM_I32, params[3].tag);
    FW_ASSERT(params[4].tag == spacewasm_valtype_t::SPACEWASM_I32, params[4].tag);

    const I64 entry_id = params[0].u.i64_;
    const U32 time_ptr = static_cast<U32>(params[1].u.i32_);
    const U32 time_size = static_cast<U32>(params[2].u.i32_);
    const U32 value_ptr = static_cast<U32>(params[3].u.i32_);
    const U32 value_size = static_cast<U32>(params[4].u.i32_);

    PolyDbCfg::PolyDbEntry::T entry = PolyDbCfg::PolyDbEntry::T();
    spacewasm_hostcall_result_t return_status;
    if (time_size < Fw::Time::SERIALIZED_SIZE) {
        // We expect an exact match for serialized time
        this->log_WARNING_HI_BufferTooSmall(WasmSequencer_HostFunction::POLYDB_READ, time_size,
                                            Fw::Time::SERIALIZED_SIZE);
        return_status = SPACEWASM_TRAP;
    } else if (time_size > Fw::Time::SERIALIZED_SIZE) {
        // We expect an exact match for serialized time
        this->log_WARNING_HI_BufferTooLarge(WasmSequencer_HostFunction::POLYDB_READ, time_size,
                                            Fw::Time::SERIALIZED_SIZE);
        return_status = SPACEWASM_TRAP;
    } else if (value_size < Fw::PolyType::SERIALIZED_SIZE) {
        // The value buffer must hold the largest serialized PolyType, so whether the read fits
        // does not depend on which type the entry happens to hold when the sequence runs
        this->log_WARNING_HI_BufferTooSmall(WasmSequencer_HostFunction::POLYDB_READ, value_size,
                                            Fw::PolyType::SERIALIZED_SIZE);
        return_status = SPACEWASM_TRAP;
    } else if (!toPolyDbEntry(entry_id, entry)) {
        this->log_WARNING_HI_HostFunctionInvalidId(WasmSequencer_HostFunction::POLYDB_READ, entry_id);
        return_status = SPACEWASM_TRAP;
    } else if (!this->isConnected_readPolyValue_OutputPort(0)) {
        this->log_WARNING_HI_HostFunctionInvalidPort(WasmSequencer_HostFunction::POLYDB_READ, 0, 0);
        return_status = SPACEWASM_TRAP;
    } else {
        this->m_pendingHostFunction.kind = WasmSequencer_HostFunction::POLYDB_READ;
        this->m_pendingHostFunction.caller = caller;
        this->m_pendingHostFunction.u.polydbRead.entryId = entry;
        this->m_pendingHostFunction.u.polydbRead.timePtr = time_ptr;
        this->m_pendingHostFunction.u.polydbRead.timeLen = time_size;
        this->m_pendingHostFunction.u.polydbRead.valuePtr = value_ptr;
        this->m_pendingHostFunction.u.polydbRead.valueLen = value_size;

        // Always pause the interpreter to allow the state machine to process this request
        return_status = SPACEWASM_PAUSE;
    }

    return return_status;
}

spacewasm_hostcall_result_t WasmSequencer::wasmPolyWrite(spacewasm_caller_t* caller,
                                                         const spacewasm_value_t* params,
                                                         size_t n_params,
                                                         spacewasm_value_t*) {
    FW_ASSERT(!this->m_pendingHostFunction.isPending());
    // These are automatically validated by spacewasm so it should be safe to assert them
    FW_ASSERT(params != nullptr);
    FW_ASSERT(n_params == 6, static_cast<FwAssertArgType>(n_params));
    FW_ASSERT(params[0].tag == spacewasm_valtype_t::SPACEWASM_I64, params[0].tag);
    FW_ASSERT(params[1].tag == spacewasm_valtype_t::SPACEWASM_I32, params[1].tag);
    FW_ASSERT(params[2].tag == spacewasm_valtype_t::SPACEWASM_I32, params[2].tag);
    FW_ASSERT(params[3].tag == spacewasm_valtype_t::SPACEWASM_I32, params[3].tag);
    FW_ASSERT(params[4].tag == spacewasm_valtype_t::SPACEWASM_I32, params[4].tag);
    FW_ASSERT(params[5].tag == spacewasm_valtype_t::SPACEWASM_I32, params[5].tag);

    const I64 entry_id = params[0].u.i64_;
    const I32 measurement_status = params[1].u.i32_;
    const U32 time_ptr = static_cast<U32>(params[2].u.i32_);
    const U32 time_size = static_cast<U32>(params[3].u.i32_);
    const U32 value_ptr = static_cast<U32>(params[4].u.i32_);
    const U32 value_size = static_cast<U32>(params[5].u.i32_);

    PolyDbCfg::PolyDbEntry::T entry = PolyDbCfg::PolyDbEntry::T();
    spacewasm_hostcall_result_t return_status;
    if (time_size < Fw::Time::SERIALIZED_SIZE) {
        // We expect an exact match for serialized time
        this->log_WARNING_HI_BufferTooSmall(WasmSequencer_HostFunction::POLYDB_WRITE, time_size,
                                            Fw::Time::SERIALIZED_SIZE);
        return_status = SPACEWASM_TRAP;
    } else if (time_size > Fw::Time::SERIALIZED_SIZE) {
        // We expect an exact match for serialized time
        this->log_WARNING_HI_BufferTooLarge(WasmSequencer_HostFunction::POLYDB_WRITE, time_size,
                                            Fw::Time::SERIALIZED_SIZE);
        return_status = SPACEWASM_TRAP;
    } else if (value_size > Fw::PolyType::SERIALIZED_SIZE) {
        // The value is copied into a PolyType-sized host buffer. A shorter value is allowed: a
        // serialized PolyType is only as long as the type it holds, and deserialization rejects
        // one that is truncated.
        this->log_WARNING_HI_BufferTooLarge(WasmSequencer_HostFunction::POLYDB_WRITE, value_size,
                                            Fw::PolyType::SERIALIZED_SIZE);
        return_status = SPACEWASM_TRAP;
    } else if (!toPolyDbEntry(entry_id, entry)) {
        this->log_WARNING_HI_HostFunctionInvalidId(WasmSequencer_HostFunction::POLYDB_WRITE, entry_id);
        return_status = SPACEWASM_TRAP;
    } else if (measurement_status < 0 ||
               measurement_status > static_cast<I32>(std::numeric_limits<Svc::MeasurementStatus::SerialType>::max()) ||
               !Svc::MeasurementStatus::isValid(static_cast<Svc::MeasurementStatus::SerialType>(measurement_status))) {
        // Range-check before narrowing: a status that does not fit the U8 serial type would
        // otherwise alias a valid one (e.g. 256 -> OK)
        this->log_WARNING_HI_InvalidMeasurementStatusValue(measurement_status);
        return_status = SPACEWASM_TRAP;
    } else if (!this->isConnected_writePolyValue_OutputPort(0)) {
        this->log_WARNING_HI_HostFunctionInvalidPort(WasmSequencer_HostFunction::POLYDB_WRITE, 0, 0);
        return_status = SPACEWASM_TRAP;
    } else {
        this->m_pendingHostFunction.kind = WasmSequencer_HostFunction::POLYDB_WRITE;
        this->m_pendingHostFunction.caller = caller;
        this->m_pendingHostFunction.u.polydbWrite.entryId = entry;
        this->m_pendingHostFunction.u.polydbWrite.measurementStatus =
            static_cast<Svc::MeasurementStatus::T>(measurement_status);
        this->m_pendingHostFunction.u.polydbWrite.timePtr = time_ptr;
        this->m_pendingHostFunction.u.polydbWrite.timeLen = time_size;
        this->m_pendingHostFunction.u.polydbWrite.valuePtr = value_ptr;
        this->m_pendingHostFunction.u.polydbWrite.valueLen = value_size;

        // Always pause the interpreter to allow the state machine to process this request
        return_status = SPACEWASM_PAUSE;
    }

    return return_status;
}

}  // namespace Svc
