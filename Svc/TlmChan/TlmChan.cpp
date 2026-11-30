/**
 * \file
 * \author T. Canham
 * \brief Implementation file for channelized telemetry storage component
 *
 * \copyright
 * Copyright 2009-2015, by the California Institute of Technology.
 * ALL RIGHTS RESERVED.  United States Government Sponsorship
 * acknowledged.
 * <br /><br />
 */
#include <Fw/Com/ComBuffer.hpp>
#include <Fw/FPrimeBasicTypes.hpp>
#include <Fw/Time/Time.hpp>
#include <Fw/Types/Assert.hpp>
#include <Svc/TlmChan/TlmChan.hpp>

namespace Svc {

// Definition of TLMCHAN_MAX_ENTRIES is >= number of telemetry ids
static_assert(std::numeric_limits<FwChanIdType>::max() >= TLMCHAN_MAX_ENTRIES,
              "Cannot have more entries than maximum telemetry ids in the system");

// TLMCHAN_MAX_ENTRIES_PER_RUN must be defined in TlmChanImplCfg.hpp.
// It caps the number of updated telemetry entries that Run_handler will
// serialize and downlink in a single invocation.  Any entries beyond this
// limit are skipped (deferred) for the current cycle and will be cleared
// by the next buffer swap, so they are effectively dropped rather than
// queued.  Choose a value that keeps Run_handler's worst-case execution
// time within its rate-group budget.
static_assert(TLMCHAN_MAX_ENTRIES_PER_RUN > 0, "TLMCHAN_MAX_ENTRIES_PER_RUN must be greater than zero");
static_assert(TLMCHAN_MAX_ENTRIES_PER_RUN <= TLMCHAN_MAX_ENTRIES,
              "TLMCHAN_MAX_ENTRIES_PER_RUN cannot exceed TLMCHAN_MAX_ENTRIES");
static_assert(TLMCHAN_MAX_ENTRIES >= 3, "TLMCHAN_MAX_ENTRIES must be at least 3 for RedBlackTreeMap to function safely");

TlmChan::TlmChan(const char* name)
    : TlmChanComponentBase(name), m_procCapCount(0), m_activeBuffer(ActiveBuffer::Buffer_0) {
    FW_ASSERT(name != nullptr);
}

void TlmChan::pingIn_handler(const FwIndexType portNum, U32 key) {
    static_assert(NUM_PINGIN_INPUT_PORTS == 1, "pingIn_handler expects exactly one input port");
    // return key
    this->pingOut_out(0, key);
}

Fw::TlmValid TlmChan::TlmGet_handler(FwIndexType portNum, FwChanIdType id, Fw::Time& timeTag, Fw::TlmBuffer& val) {
    static_assert(NUM_TLMGET_INPUT_PORTS == 1, "TlmGet_handler expects exactly one input port");

    TlmValue activeValue;
    TlmValue inactiveValue;
    // Search to see if channel has been stored
    // check both buffers
    // don't need to lock because this port is guarded
    bool activeFound =
        (this->m_tlmEntries[static_cast<U8>(this->m_activeBuffer)].find(id, activeValue) == Fw::Success::SUCCESS);
    bool inactiveFound =
        (this->m_tlmEntries[1 - static_cast<U8>(this->m_activeBuffer)].find(id, inactiveValue) == Fw::Success::SUCCESS);

    if (activeFound && inactiveFound) {
        Fw::TimeComparison cmp = Fw::Time::compare(inactiveValue.lastUpdate, activeValue.lastUpdate);
        if (cmp == Fw::TimeComparison::GT) {
            val = inactiveValue.buffer;
            timeTag = inactiveValue.lastUpdate;
        } else if (cmp != Fw::TimeComparison::INCOMPARABLE) {
            val = activeValue.buffer;
            timeTag = activeValue.lastUpdate;
        } else {
            if (inactiveValue.updated) {
                val = inactiveValue.buffer;
                timeTag = inactiveValue.lastUpdate;
            } else {
                val = activeValue.buffer;
                timeTag = activeValue.lastUpdate;
            }
        }
        return Fw::TlmValid::VALID;
    } else if (activeFound) {
        val = activeValue.buffer;
        timeTag = activeValue.lastUpdate;
        return Fw::TlmValid::VALID;
    } else if (inactiveFound) {
        val = inactiveValue.buffer;
        timeTag = inactiveValue.lastUpdate;
        return Fw::TlmValid::VALID;
    }

    val.resetSer();
    return Fw::TlmValid::INVALID;
}

void TlmChan::TlmRecv_handler(FwIndexType portNum, FwChanIdType id, Fw::Time& timeTag, Fw::TlmBuffer& val) {
    static_assert(NUM_TLMRECV_INPUT_PORTS == 1, "TlmRecv_handler expects exactly one input port");

    auto& activeMap = this->m_tlmEntries[static_cast<U8>(this->m_activeBuffer)];

    TlmValue newVal{timeTag, val, true};
    if (activeMap.insert(id, newVal) != Fw::Success::SUCCESS) {
        this->log_WARNING_HI_TlmChanBucketPoolExhausted(id);
        return;
    }
}

void TlmChan::Run_handler(FwIndexType portNum, U32 context) {
    static_assert(NUM_RUN_INPUT_PORTS == 1, "Run_handler expects exactly one input port");
    // Only write packets if connected
    if (not this->isConnected_PktSend_OutputPort(0)) {
        return;
    }

    // Lock mutex long enough to swap the active buffer so the inactive buffer
    // can be read without worrying about concurrent updates.
    this->lock();
    this->m_activeBuffer =
        (this->m_activeBuffer == ActiveBuffer::Buffer_0) ? ActiveBuffer::Buffer_1 : ActiveBuffer::Buffer_0;
    // Clear the new active buffer's updated flags so it is clean for incoming
    // writes.  Any entries that were deferred (skipped) in the previous cycle
    // and still carry updated=true in this buffer are also cleared here.
    // This is intentional: deferred entries are dropped rather than re-queued,
    // which preserves Run_handler's bounded execution-time guarantee.
    for (auto& entry : this->m_tlmEntries[static_cast<U8>(this->m_activeBuffer)]) {
        const_cast<TlmValue&>(entry.getValue()).updated = false;
    }
    this->m_tlmEntries[static_cast<U8>(this->m_activeBuffer)].clear();
    this->unLock();

    // -----------------------------------------------------------------------
    // CPU processing guard
    //
    // entriesProcessed — updated entries serialized into downlink packets this
    //                    invocation.  Hard-capped at TLMCHAN_MAX_ENTRIES_PER_RUN.
    // entriesDeferred  — updated entries skipped because the cap was already
    //                    reached.  These samples are dropped for this cycle.
    //                    A non-zero value means the system is producing
    //                    telemetry faster than Run_handler can drain it.
    // -----------------------------------------------------------------------
    U32 entriesProcessed = 0;
    U32 entriesDeferred = 0;

    Fw::TlmPacket pkt;
    Fw::SerializeStatus resetStat = pkt.resetPktSer();
    FW_ASSERT(Fw::FW_SERIALIZE_OK == resetStat, static_cast<FwAssertArgType>(resetStat));

    auto& inactiveMap = this->m_tlmEntries[1 - static_cast<U8>(this->m_activeBuffer)];

    for (const auto& entry : inactiveMap) {
        TlmValue val = entry.getValue();
        if (val.updated) {
            // ------------------------------------------------------------------
            // CPU guard check: once the per-run cap is reached, count this entry
            // as deferred and skip serialization.  The entry's updated flag will
            // be cleared by the next buffer swap (see lock section above), so
            // the sample is intentionally dropped for this cycle.  This bounds
            // Run_handler's worst-case execution time and prevents it from
            // starving higher-priority tasks during a telemetry burst caused by
            // a hardware anomaly, runaway component, software fault, or
            // cyber-attack.
            // ------------------------------------------------------------------
            if (entriesProcessed >= TLMCHAN_MAX_ENTRIES_PER_RUN) {
                entriesDeferred++;
                continue;
            }
            FwChanIdType id = entry.getKey();
            Fw::SerializeStatus stat = pkt.addValue(id, val.lastUpdate, val.buffer);

            if (Fw::FW_SERIALIZE_NO_ROOM_LEFT == stat) {
                this->PktSend_out(0, pkt.getBuffer(), 0);
                resetStat = pkt.resetPktSer();
                FW_ASSERT(Fw::FW_SERIALIZE_OK == resetStat, static_cast<FwAssertArgType>(resetStat));
                stat = pkt.addValue(id, val.lastUpdate, val.buffer);
                // If a single channel doesn't fit in an empty packet the packet
                // is misconfigured; assert so the error is visible immediately.
                FW_ASSERT(Fw::FW_SERIALIZE_OK == stat, static_cast<FwAssertArgType>(stat));
            } else if (Fw::FW_SERIALIZE_OK == stat) {
                // room available, continue filling packet
            } else {
                FW_ASSERT(false, static_cast<FwAssertArgType>(stat));
            }
            this->lock();
            const_cast<TlmValue&>(entry.getValue()).updated = false;
            this->unLock();
            entriesProcessed++;
        }
    }

    // send remnant entries
    if (pkt.getNumEntries() > 0) {
        this->PktSend_out(0, pkt.getBuffer(), 0);
    }

    // Emit a WARNING_HI event when the processing cap was reached this cycle.
    // Using an event rather than injecting a reserved telemetry channel into
    // the downlink stream is the correct F-Prime anomaly reporting mechanism.
    if (entriesDeferred > 0) {
        this->m_procCapCount++;
        this->log_WARNING_HI_TlmChanEpochProcessingCapReached(entriesDeferred, this->m_procCapCount);
    }
}

}  // namespace Svc
