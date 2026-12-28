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

PrmDpWriter ::PrmDpWriter(const char* const compName) : PrmDpWriterComponentBase(compName) {}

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
    if (startId > endId) {
        this->log_WARNING_LO_InvalidRange(startId, endId);
        this->cmdResponse_out(opCode, cmdSeq, Fw::CmdResponse::VALIDATION_ERROR);
        return;
    }

    // This component cannot enumerate the parameter database: it queries getPrm once per ID
    // across the whole requested range, so the work a request does is set by the width of the
    // range and not by the number of entries that exist. Cap that width so that a single
    // command cannot occupy this component's thread for an unbounded time.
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

    // Chunk the available entries across as many containers as needed, each requested at the
    // fixed size configured via configureDp(). An entry too large to fit in any container at
    // that size is dropped with a throttled warning. A container allocation failure truncates
    // the snapshot (with a warning); any containers already sent remain valid, but the command
    // responds EXECUTION_ERROR since the requested range was not fully captured.
    DpContainer container;
    // The one record of whether `container` holds a valid, unsent buffer. It is set only from
    // allocateDpContainer()'s result. Sending the container does not clear it: after the
    // mid-loop dpSend it is stale until the next allocation's result overwrites it.
    bool haveContainer = false;
    bool anyInRange = false;
    bool bufferFailed = false;
    FwPrmIdType stoppedId = startId;
    U32 numRecords = 0;
    U32 numContainers = 0;
    U32 numDropped = 0;
    EntryRecordBuffer buff;
    Fw::ParamBuffer value;

    // Terminates after exactly span + 1 passes, which the cap above bounds by
    // PrmDpWriterCfg::MAX_IDS_PER_REQUEST. The loop counts passes rather than comparing an ID
    // against endId, since incrementing an ID equal to the maximum FwPrmIdType value would
    // wrap and never exceed it.
    for (FwPrmIdType offset = 0; offset <= span; offset++) {
        const FwPrmIdType id = startId + offset;

        // The parameter database leaves val untouched when it does not hold the ID, so reset
        // the buffer before every query rather than relying on the prior pass's contents
        value.resetSer();
        const Fw::ParamValid valid = this->getPrm_out(0, id, value);
        if (valid != Fw::ParamValid::VALID) {
            continue;
        }
        anyInRange = true;

        const FwSizeType recordDataSize = sizeof(FwPrmIdType) + value.getSize();
        const FwSizeType requiredSize = SIZE_OF_EntryRecord_RECORD(recordDataSize);
        if (requiredSize > this->m_dpMaxDataSize) {
            this->log_WARNING_LO_RecordTooLarge(id);
            numDropped++;
            continue;
        }

        buff.resetSer();
        Fw::SerializeStatus serStat = buff.serializeFrom(id);
        FW_ASSERT(Fw::FW_SERIALIZE_OK == serStat, static_cast<FwAssertArgType>(serStat));
        serStat = buff.serializeFrom(value.getBuffAddr(), value.getSize(), Fw::Serialization::OMIT_LENGTH);
        FW_ASSERT(Fw::FW_SERIALIZE_OK == serStat, static_cast<FwAssertArgType>(serStat));

        if (!haveContainer) {
            haveContainer =
                this->allocateDpContainer(container, PrmDpWriter_BufferFailStage::FIRST_CONTAINER, priority);
            if (!haveContainer) {
                // This entry was read but never sent, so it is the first ID not captured
                bufferFailed = true;
                stoppedId = id;
                break;
            }
            numContainers++;
        }

        Fw::SerializeStatus recStat = container.serializeRecord_EntryRecord(buff.getBuffAddr(), buff.getSize());
        if (recStat == Fw::FW_SERIALIZE_NO_ROOM_LEFT) {
            // Current container is full: send it and start a fresh one for this entry.
            // dpSend invalidates the buffer, and the assignment below overwrites haveContainer
            // with the new allocation's result: if that allocation fails, the container just
            // sent cannot be sent a second time by the trailing dpSend.
            this->dpSend(container);

            haveContainer = this->allocateDpContainer(container, PrmDpWriter_BufferFailStage::NEXT_CONTAINER, priority);
            if (!haveContainer) {
                // The prior container was already sent, but this entry did not make it into
                // one, so it is the first ID not captured
                bufferFailed = true;
                stoppedId = id;
                break;
            }
            numContainers++;

            // A fresh container has a full m_dpMaxDataSize of room, and requiredSize was
            // already checked against m_dpMaxDataSize above, so this must succeed.
            recStat = container.serializeRecord_EntryRecord(buff.getBuffAddr(), buff.getSize());
            FW_ASSERT(Fw::FW_SERIALIZE_OK == recStat, static_cast<FwAssertArgType>(recStat));
        } else {
            FW_ASSERT(Fw::FW_SERIALIZE_OK == recStat, static_cast<FwAssertArgType>(recStat));
        }

        numRecords++;
    }

    if (haveContainer) {
        // haveContainer must never outlive the container's buffer: dpSend invalidates the
        // buffer, so a stale flag here would mean sending an already-sent container. Assert
        // it in this file rather than letting DpContainer::serializeHeader catch it, where
        // the failure points at framework code instead of at the bookkeeping that broke.
        FW_ASSERT(container.getBuffer().isValid());
        this->dpSend(container);
    }

    // The priority every container of this request carried: the commanded one, or the model's
    // default when the command selected the default
    const FwDpPriorityType appliedPriority =
        (priority != PrmDpWriter::USE_DEFAULT_PRIORITY)
            ? priority
            : static_cast<FwDpPriorityType>(PrmDpWriter::ContainerPriority::EntryContainer);

    // The three outcomes are mutually exclusive. Truncation is tested first because it implies
    // anyInRange: reaching an allocation at all requires a VALID lookup, so a truncated
    // snapshot can never also be an empty range. BufferFailed already reported the cause of
    // the failure as a warning; DpTruncated is the accounting record of what did reach the
    // ground, so it is an activity event rather than a second warning on one condition.
    if (bufferFailed) {
        this->log_ACTIVITY_HI_DpTruncated(startId, endId, stoppedId, numRecords, numContainers, numDropped,
                                          appliedPriority);
    } else if (!anyInRange) {
        this->log_ACTIVITY_LO_NoEntriesInRange(startId, endId);
    } else {
        this->log_ACTIVITY_HI_DpComplete(startId, endId, numRecords, numContainers, numDropped, appliedPriority);
    }
    this->cmdResponse_out(opCode, cmdSeq, bufferFailed ? Fw::CmdResponse::EXECUTION_ERROR : Fw::CmdResponse::OK);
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
