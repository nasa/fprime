// ======================================================================
// \title  PrmDpWriter.cpp
// \author tcanham
// \brief  cpp file for PrmDpWriter component implementation class
// ======================================================================

#include "Svc/PrmDpWriter/PrmDpWriter.hpp"

#include <Fw/Types/Assert.hpp>
#include <Fw/Types/LinearBufferTemplate.hpp>

#include "config/FppConstantsAc.hpp"

namespace Svc {

namespace {
//! Staging buffer for one EntryRecord payload: a serialized parameter ID followed by the raw
//! serialized parameter value bytes. Sized for the largest value the parameter database can
//! return, so staging a record into it never fails for lack of room -- the handler asserts
//! that, and the width here is what makes the assertion sound.
using EntryRecordBuffer = Fw::LinearBufferTemplate<FW_PARAM_BUFFER_MAX_SIZE + sizeof(FwPrmIdType)>;
}  // namespace

// ----------------------------------------------------------------------
// Component construction and destruction
// ----------------------------------------------------------------------

PrmDpWriter ::PrmDpWriter(const char* const compName)
    : PrmDpWriterComponentBase(compName), m_idsPerSlice(PrmDpWriterCfg::IDS_PER_SLICE) {
    static_assert(PrmDpWriterCfg::IDS_PER_SLICE > 0, "PrmDpWriterCfg::IDS_PER_SLICE must allow at least one ID");
}

PrmDpWriter ::~PrmDpWriter() {}

// ----------------------------------------------------------------------
// Public interface
// ----------------------------------------------------------------------

void PrmDpWriter ::configureDp(FwSizeType bufferSize) {
    FW_ASSERT(bufferSize > Fw::DpContainer::MIN_PACKET_SIZE, static_cast<FwAssertArgType>(bufferSize));
    this->m_dpMaxDataSize = bufferSize - Fw::DpContainer::MIN_PACKET_SIZE;
}

// ----------------------------------------------------------------------
// Handler implementations for typed input ports
// ----------------------------------------------------------------------

void PrmDpWriter ::pingIn_handler(FwIndexType portNum, U32 key) {
    this->pingOut_out(portNum, key);
}

// ----------------------------------------------------------------------
// Helpers
// ----------------------------------------------------------------------

bool PrmDpWriter ::allocateDpContainer(DpContainer& container,
                                       PrmDpWriter_BufferFailStage stage,
                                       FwDpPriorityType priority) {
    const Fw::Success::T dpStatus = this->dpGet_EntryContainer(this->m_dpMaxDataSize, container);
    if (dpStatus != Fw::Success::SUCCESS) {
        this->log_WARNING_HI_BufferFailed(Fw::DpContainer::getPacketSizeForDataSize(this->m_dpMaxDataSize), stage);
        return false;
    }
    // dpGet_EntryContainer applies the container's default priority from the model. A nonzero
    // commanded priority overrides it for this request; setting it here rather than at the call
    // sites keeps every container a request generates on the same priority. dpSend() serializes
    // the header afterward, so the override reaches the downlinked packet.
    if (priority != PrmDpWriter::USE_DEFAULT_PRIORITY) {
        container.setPriority(priority);
    }
    return true;
}

// ----------------------------------------------------------------------
// Handler implementations for commands
// ----------------------------------------------------------------------

void PrmDpWriter ::REQUEST_DP_cmdHandler(FwOpcodeType opCode,
                                         U32 cmdSeq,
                                         FwPrmIdType startId,
                                         FwPrmIdType endId,
                                         FwDpPriorityType priority) {
    // One snapshot at a time: the request state lives in the component between slices, and a
    // second request dequeued between two slices must not disturb it
    if (this->m_request.active) {
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::BUSY);
        return;
    }

    if (startId > endId) {
        this->log_WARNING_LO_InvalidRange(startId, endId);
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
        return;
    }

    // This component cannot enumerate the parameter database: it queries getPrm once per ID
    // across the whole requested range, so the work a request does is set by the width of the
    // range and not by the number of entries that exist. Cap that width so that the work of a
    // single command is bounded.
    //
    // The span is computed instead of the ID count so that nothing can wrap: endId >= startId
    // was just checked, so the subtraction is well defined, and a count of span + 1 IDs
    // exceeds the cap exactly when span reaches it. The comparison is made in U64 so that
    // neither side is narrowed to FwPrmIdType: a project that configures a cap wider than
    // FwPrmIdType would otherwise truncate it and reject ranges the cap allows.
    static_assert(PrmDpWriterCfg::MAX_IDS_PER_REQUEST > 0,
                  "PrmDpWriterCfg::MAX_IDS_PER_REQUEST must allow at least one ID");
    const FwPrmIdType span = endId - startId;
    if (static_cast<U64>(span) >= static_cast<U64>(PrmDpWriterCfg::MAX_IDS_PER_REQUEST)) {
        this->log_WARNING_LO_RangeTooWide(startId, endId, static_cast<U32>(PrmDpWriterCfg::MAX_IDS_PER_REQUEST));
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
        return;
    }

    // Every one of these is a topology or initialization fault rather than a flight condition,
    // so they cannot arise in a correctly wired deployment. Several can hold at once, but only
    // the first is reported: an integrator fixes them one at a time, and each fix surfaces the
    // next. The ports are checked before configureDp() so that a missing configureDp() call --
    // the likeliest single fault in an otherwise-wired topology -- is reported precisely when
    // the wiring is already known to be good.
    bool configured = false;
    if (!this->isConnected_getPrm_OutputPort(0)) {
        this->log_WARNING_HI_NotConfigured(PrmDpWriter_NotConfiguredReason::GET_PRM_UNCONNECTED);
    } else if (!this->isConnected_productGetOut_OutputPort(0)) {
        this->log_WARNING_HI_NotConfigured(PrmDpWriter_NotConfiguredReason::PRODUCT_GET_UNCONNECTED);
    } else if (!this->isConnected_productSendOut_OutputPort(0)) {
        this->log_WARNING_HI_NotConfigured(PrmDpWriter_NotConfiguredReason::PRODUCT_SEND_UNCONNECTED);
    } else if (this->m_dpMaxDataSize == 0) {
        this->log_WARNING_HI_NotConfigured(PrmDpWriter_NotConfiguredReason::DP_NOT_CONFIGURED);
    } else {
        configured = true;
    }
    if (!configured) {
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::EXECUTION_ERROR);
        return;
    }

    // Start the request. The command's response is deferred until the last slice finishes, so
    // the opcode and sequence number are kept with the rest of the state.
    DpRequest& request = this->m_request;
    request = DpRequest();
    request.active = true;
    request.opCode = opCode;
    request.cmdSeq = cmdSeq;
    request.startId = startId;
    request.endId = endId;
    request.priority = priority;
    request.stoppedId = startId;
    request.numIds = static_cast<U64>(span) + 1;

    this->processSlice();
}

void PrmDpWriter ::continueDp_internalInterfaceHandler() {
    FW_ASSERT(this->m_request.active);
    this->processSlice();
}

void PrmDpWriter ::continueDp_overflowHook() {
    // The queue had no room for the continuation, so the snapshot cannot proceed. Finish it
    // as truncated rather than leave it holding a container with no way to resume. The first
    // ID not captured is the next one to probe: nextOffset < numIds, because a continuation
    // is only posted when IDs remain.
    DpRequest& request = this->m_request;
    FW_ASSERT(request.active);
    FW_ASSERT(request.nextOffset < request.numIds, static_cast<FwAssertArgType>(request.nextOffset));
    request.truncated = true;
    request.stoppedId = request.startId + static_cast<FwPrmIdType>(request.nextOffset);
    this->log_WARNING_HI_ContinuationFailed(request.stoppedId);
    this->finishRequest();
}

void PrmDpWriter ::processSlice() {
    DpRequest& request = this->m_request;
    FW_ASSERT(request.active);

    // Chunk the available entries across as many containers as needed, each requested at the
    // fixed size configured via configureDp(). An entry too large to fit in any container at
    // that size is dropped with a throttled warning. A container allocation failure truncates
    // the snapshot (with a warning); any containers already sent remain valid, but the command
    // responds EXECUTION_ERROR since the requested range was not fully captured.
    //
    // At most m_idsPerSlice IDs are probed per call, so the thread returns to its message queue
    // at least that often. The loop counts passes rather than comparing an ID against endId,
    // since incrementing an ID equal to the maximum FwPrmIdType value would wrap and never
    // exceed it.
    EntryRecordBuffer buff;
    Fw::ParamBuffer value;
    const U64 remaining = request.numIds - request.nextOffset;
    const U64 count = (remaining < static_cast<U64>(this->m_idsPerSlice)) ? remaining : this->m_idsPerSlice;

    for (U64 pass = 0; pass < count; pass++) {
        // startId + nextOffset <= endId, so this cannot wrap
        const FwPrmIdType id = request.startId + static_cast<FwPrmIdType>(request.nextOffset);
        request.nextOffset++;

        // The parameter database leaves val untouched when it does not hold the ID, so reset
        // the buffer before every query rather than relying on the prior pass's contents
        value.resetSer();
        const Fw::ParamValid valid = this->getPrm_out(0, id, value);
        if (valid != Fw::ParamValid::VALID) {
            continue;
        }
        request.anyInRange = true;

        const FwSizeType recordDataSize = sizeof(FwPrmIdType) + value.getSize();
        const FwSizeType requiredSize = SIZE_OF_EntryRecord_RECORD(recordDataSize);
        if (requiredSize > this->m_dpMaxDataSize) {
            this->log_WARNING_LO_RecordTooLarge(id);
            request.numDropped++;
            continue;
        }

        buff.resetSer();
        Fw::SerializeStatus serStat = buff.serializeFrom(id);
        FW_ASSERT(Fw::FW_SERIALIZE_OK == serStat, static_cast<FwAssertArgType>(serStat));
        serStat = buff.serializeFrom(value.getBuffAddr(), value.getSize(), Fw::Serialization::OMIT_LENGTH);
        FW_ASSERT(Fw::FW_SERIALIZE_OK == serStat, static_cast<FwAssertArgType>(serStat));

        if (!request.haveContainer) {
            request.haveContainer = this->allocateDpContainer(request.container,
                                                              PrmDpWriter_BufferFailStage::FIRST_CONTAINER,
                                                              request.priority);
            if (!request.haveContainer) {
                // This entry was read but never sent, so it is the first ID not captured
                request.truncated = true;
                request.stoppedId = id;
                break;
            }
            request.numContainers++;
        }

        Fw::SerializeStatus recStat =
            request.container.serializeRecord_EntryRecord(buff.getBuffAddr(), buff.getSize());
        if (recStat == Fw::FW_SERIALIZE_NO_ROOM_LEFT) {
            // Current container is full: send it and start a fresh one for this entry.
            // dpSend invalidates the buffer, and the assignment below overwrites haveContainer
            // with the new allocation's result: if that allocation fails, the container just
            // sent cannot be sent a second time by the final dpSend.
            this->dpSend(request.container);

            request.haveContainer = this->allocateDpContainer(
                request.container, PrmDpWriter_BufferFailStage::NEXT_CONTAINER, request.priority);
            if (!request.haveContainer) {
                // The prior container was already sent, but this entry did not make it into
                // one, so it is the first ID not captured
                request.truncated = true;
                request.stoppedId = id;
                break;
            }
            request.numContainers++;

            // A fresh container has a full m_dpMaxDataSize of room, and requiredSize was
            // already checked against m_dpMaxDataSize above, so this must succeed.
            recStat = request.container.serializeRecord_EntryRecord(buff.getBuffAddr(), buff.getSize());
            FW_ASSERT(Fw::FW_SERIALIZE_OK == recStat, static_cast<FwAssertArgType>(recStat));
        } else {
            FW_ASSERT(Fw::FW_SERIALIZE_OK == recStat, static_cast<FwAssertArgType>(recStat));
        }

        request.numRecords++;
    }

    if (request.truncated || request.nextOffset >= request.numIds) {
        this->finishRequest();
        return;
    }

    // IDs remain: yield to the message queue and pick up in the next slice. Nothing may touch
    // the request after this call, because a full queue runs continueDp_overflowHook from
    // inside it, and that finishes the request.
    this->continueDp_internalInterfaceInvoke();
}

void PrmDpWriter ::finishRequest() {
    DpRequest& request = this->m_request;
    FW_ASSERT(request.active);

    if (request.haveContainer) {
        // haveContainer must never outlive the container's buffer: dpSend invalidates the
        // buffer, so a stale flag here would mean sending an already-sent container. Assert
        // it in this file rather than letting DpContainer::serializeHeader catch it, where
        // the failure points at framework code instead of at the bookkeeping that broke.
        FW_ASSERT(request.container.getBuffer().isValid());
        this->dpSend(request.container);
        request.haveContainer = false;
    }

    // The priority every container of this request carried: the commanded one, or the model's
    // default when the command selected the default
    const FwDpPriorityType appliedPriority =
        (request.priority != PrmDpWriter::USE_DEFAULT_PRIORITY)
            ? request.priority
            : static_cast<FwDpPriorityType>(PrmDpWriter::ContainerPriority::EntryContainer);

    // The three outcomes are mutually exclusive. Truncation is tested first: a snapshot cut
    // short before any value was found is still a truncated snapshot, not an empty range. The
    // warning that reported the cause (BufferFailed or ContinuationFailed) is already out;
    // DpTruncated is the accounting record of what did reach the ground, so it is an activity
    // event rather than a second warning on one condition.
    if (request.truncated) {
        this->log_ACTIVITY_HI_DpTruncated(request.startId, request.endId, request.stoppedId, request.numRecords,
                                          request.numContainers, request.numDropped, appliedPriority);
    } else if (!request.anyInRange) {
        this->log_ACTIVITY_LO_NoEntriesInRange(request.startId, request.endId);
    } else {
        this->log_ACTIVITY_HI_DpComplete(request.startId, request.endId, request.numRecords, request.numContainers,
                                         request.numDropped, appliedPriority);
    }

    // Free the component for the next request before answering, so that a command the response
    // triggers elsewhere cannot find it still busy
    const FwOpcodeType opCode = request.opCode;
    const U32 cmdSeq = request.cmdSeq;
    const bool truncated = request.truncated;
    request.active = false;
    this->cmdResponse_out(opCode, cmdSeq, truncated ? Fw::CmdResponse::EXECUTION_ERROR : Fw::CmdResponse::OK);
}

void PrmDpWriter ::REQUEST_DP_cmdOverflowHook(FwOpcodeType opCode, U32 cmdSeq) {
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::BUSY);
}

void PrmDpWriter ::CLEAR_EVENT_THROTTLE_cmdOverflowHook(FwOpcodeType opCode, U32 cmdSeq) {
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::BUSY);
}

void PrmDpWriter ::CLEAR_EVENT_THROTTLE_cmdHandler(FwOpcodeType opCode, U32 cmdSeq) {
    this->log_WARNING_LO_RecordTooLarge_ThrottleClear();
    this->log_ACTIVITY_HI_EventThrottleCleared();
    this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::OK);
}

}  // namespace Svc
