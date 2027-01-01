// ======================================================================
// \title  TransactionTx.cpp
// \brief  cpp file for CFDP TX Transaction state machine
//
// This file is a port of TX transaction state machine operations from the following files
// from the NASA Core Flight System (cFS) CFDP (CF) Application, version 3.0.0,
// adapted for use within the F-Prime (F') framework:
// - cf_cfdp_s.c (send-file transaction state handling routines)
// - cf_cfdp_dispatch.c (TX state machine dispatch functions)
//
// This file contains various state handling routines for
// transactions which are sending a file, as well as dispatch
// functions for TX state machines and top-level transaction dispatch.
//
// ======================================================================
//
// NASA Docket No. GSC-18,447-1
//
// Copyright (c) 2019 United States Government as represented by the
// Administrator of the National Aeronautics and Space Administration.
// All Rights Reserved.
//
// Licensed under the Apache License, Version 2.0 (the "License"); you may
// not use this file except in compliance with the License. You may obtain
// a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// ======================================================================

#include <stdio.h>
#include <string.h>

#include <limits>

#include <Svc/Ccsds/CfdpManager/CfdpManager.hpp>
#include <Svc/Ccsds/CfdpManager/Channel.hpp>
#include <Svc/Ccsds/CfdpManager/Chunk.hpp>
#include <Svc/Ccsds/CfdpManager/Engine.hpp>
#include <Svc/Ccsds/CfdpManager/Timer.hpp>
#include <Svc/Ccsds/CfdpManager/Transaction.hpp>
#include <Svc/Ccsds/CfdpManager/Utils.hpp>

namespace Svc {
namespace Ccsds {
namespace Cfdp {

// ======================================================================
// TX State Machine - Private Helper (anonymous namespace)
// ======================================================================

namespace {

// Helper to build dispatch tables
FileDirectiveDispatchTable makeFileDirectiveTable(StateRecvFunc fin, StateRecvFunc ack, StateRecvFunc nak) {
    FileDirectiveDispatchTable table = {};
    memset(&table, 0, sizeof(table));

    table.fdirective[static_cast<U32>(FileDirective::FILE_DIRECTIVE_FIN)] = fin;
    table.fdirective[static_cast<U32>(FileDirective::FILE_DIRECTIVE_ACK)] = ack;
    table.fdirective[static_cast<U32>(FileDirective::FILE_DIRECTIVE_NAK)] = nak;

    return table;
}

}  // anonymous namespace

// ======================================================================
// TX State Machine - Public Methods
// ======================================================================

void Transaction::s1Recv(const Fw::Buffer& buffer) {
    // s1 doesn't need to receive anything
    static const SSubstateRecvDispatchTable substate_fns = {{nullptr}};
    this->sDispatchRecv(buffer, &substate_fns);
}

void Transaction::s2Recv(const Fw::Buffer& buffer) {
    static const FileDirectiveDispatchTable s2_meta =
        makeFileDirectiveTable(&Transaction::s2EarlyFin, nullptr, nullptr);

    static const FileDirectiveDispatchTable s2_fd_or_eof =
        makeFileDirectiveTable(&Transaction::s2EarlyFin, nullptr, &Transaction::s2Nak);

    static const FileDirectiveDispatchTable s2_wait_ack =
        makeFileDirectiveTable(&Transaction::s2Fin, &Transaction::s2EofAck, &Transaction::s2NakArm);

    static const SSubstateRecvDispatchTable substate_fns = {{
        &s2_meta,      /* TxSubState::TX_SUB_STATE_METADATA */
        &s2_fd_or_eof, /* TxSubState::TX_SUB_STATE_FILEDATA */
        &s2_fd_or_eof, /* TxSubState::TX_SUB_STATE_EOF */
        &s2_wait_ack   /* TxSubState::TX_SUB_STATE_CLOSEOUT_SYNC */
    }};

    this->sDispatchRecv(buffer, &substate_fns);
}

void Transaction::initTxFile(Class::T cfdp_class, Keep::T keep, U8 chan, U8 priority) {
    m_chan_num = chan;
    m_priority = priority;
    m_keep = keep;
    m_txn_class = cfdp_class;
    m_state = (cfdp_class == Cfdp::Class::CLASS_2) ? TxnState::TXN_STATE_S2 : TxnState::TXN_STATE_S1;
    m_state_data.send.sub_state = TxSubState::TX_SUB_STATE_METADATA;
}

void Transaction::s1Tx() {
    static const SSubstateSendDispatchTable substate_fns = {{
        &Transaction::sSubstateSendMetadata,  // TxSubState::TX_SUB_STATE_METADATA
        &Transaction::sSubstateSendFileData,  // TxSubState::TX_SUB_STATE_FILEDATA
        &Transaction::s1SubstateSendEof,      // TxSubState::TX_SUB_STATE_EOF
        nullptr                               // TxSubState::TX_SUB_STATE_CLOSEOUT_SYNC
    }};

    this->sDispatchTransmit(&substate_fns);
}

void Transaction::s2Tx() {
    static const SSubstateSendDispatchTable substate_fns = {{
        &Transaction::sSubstateSendMetadata,   // TxSubState::TX_SUB_STATE_METADATA
        &Transaction::s2SubstateSendFileData,  // TxSubState::TX_SUB_STATE_FILEDATA
        &Transaction::s2SubstateSendEof,       // TxSubState::TX_SUB_STATE_EOF
        nullptr                                // TxSubState::TX_SUB_STATE_CLOSEOUT_SYNC
    }};

    this->sDispatchTransmit(&substate_fns);
}

void Transaction::sAckTimerTick() {
    U8 ack_limit = 0;

    // note: the ack timer is only ever relevant on class 2
    if (this->m_state != TxnState::TXN_STATE_S2 || !this->m_flags.com.ack_timer_armed) {
        // nothing to do
        return;
    }

    if (this->m_ack_timer.getStatus() == Timer::Status::RUNNING) {
        this->m_ack_timer.run();
    } else if (this->m_state_data.send.sub_state == TxSubState::TX_SUB_STATE_CLOSEOUT_SYNC) {
        // Check limit and handle if needed
        ack_limit = this->m_cfdpManager->getAckLimitParam(this->m_chan_num);
        if (this->m_state_data.send.s2.acknak_count >= ack_limit) {
            this->m_cfdpManager->log_WARNING_LO_TxAckLimitReached(this->getClass(), this->m_history->src_eid,
                                                                  this->m_history->seq_num);
            this->m_engine->setTxnStatus(this, TxnStatus::TXN_STATUS_ACK_LIMIT_NO_EOF);
            this->m_cfdpManager->incrementFaultAckLimit(this->m_chan_num);

            // give up on this
            this->m_engine->finishTransaction(this, true);
            this->m_flags.com.ack_timer_armed = false;
        } else {
            // Increment acknak counter
            ++this->m_state_data.send.s2.acknak_count;

            // If the peer sent FIN that is an implicit EOF ack, it is not supposed
            // to send it before EOF unless an error occurs, and either way we do not
            // re-transmit anything after FIN unless we get another FIN
            if (!this->m_flags.tx.eof_ack_recv && !this->m_flags.tx.fin_recv) {
                this->m_flags.tx.send_eof = true;
            } else {
                // no response is pending
                this->m_flags.com.ack_timer_armed = false;
            }
        }

        // reset the ack timer if still waiting on something
        if (this->m_flags.com.ack_timer_armed) {
            this->m_engine->armAckTimer(this);
        }
    } else {
        // if we are not waiting for anything, why is the ack timer armed?
        this->m_flags.com.ack_timer_armed = false;
    }
}

void Transaction::sTick(I32* cont /* unused */) {
    bool pending_send;

    pending_send = true;  // maybe; tbd, will be reset if not

    // at each tick, various timers used by S are checked
    // first, check inactivity timer
    if (!this->m_flags.com.inactivity_fired) {
        if (this->m_inactivity_timer.getStatus() == Timer::Status::RUNNING) {
            this->m_inactivity_timer.run();
            // Check if timer just expired naturally (after run())
            if (this->m_inactivity_timer.getStatus() == Timer::Status::EXPIRED) {
                this->m_flags.com.inactivity_fired = true;

                // HOLD state is the normal path to recycle transaction objects, not an error
                // Canceled transactions timing out while waiting for EOF-ACK is also normal
                // inactivity is abnormal in any other state
                if (this->m_state == TxnState::TXN_STATE_S2 && !this->m_flags.com.canceled) {
                    const bool faulted = TxnStatusIsError(this->m_history->txn_stat);

                    // a send that already declared the inactivity fault is reported and counted once
                    if (this->m_history->txn_stat != TxnStatus::TXN_STATUS_INACTIVITY_DETECTED) {
                        this->m_cfdpManager->log_WARNING_LO_TxInactivityTimeout(
                            this->getClass(), this->m_history->src_eid, this->m_history->seq_num);
                        this->m_engine->setTxnStatus(this, TxnStatus::TXN_STATUS_INACTIVITY_DETECTED);

                        this->m_cfdpManager->incrementFaultInactivityTimer(this->m_chan_num);
                    }

                    // The first fault of a send that is waiting on the peer cancels it: the EOF carrying
                    // the fault goes out under the ACK timer, which ends the transaction. A send that
                    // had already faulted is recycled below.
                    if (!faulted && this->m_state_data.send.sub_state == TxSubState::TX_SUB_STATE_CLOSEOUT_SYNC) {
                        this->s2IssueFaultEof();
                        this->m_flags.com.inactivity_fired = false;
                    }
                }
            }
        }
    }

    // tx maintenance: possibly process send_eof, or send_fin_ack
    // On ERROR, clear the flag so we do not retry forever. On NO_BUF_AVAIL, leave it set to retry.
    if (this->m_flags.tx.send_eof) {
        Status::T sret = this->sSendEof();
        if (sret == Cfdp::Status::SUCCESS) {
            this->m_flags.tx.send_eof = false;
        } else if (sret == Cfdp::Status::ERROR) {
            this->m_flags.tx.send_eof = false;
            pending_send = false;
        }
    } else if (this->m_flags.tx.send_fin_ack) {
        Status::T sret = this->sSendFinAck();
        if (sret == Cfdp::Status::SUCCESS) {
            this->m_flags.tx.send_fin_ack = false;
        } else if (sret == Cfdp::Status::ERROR) {
            this->m_flags.tx.send_fin_ack = false;
            pending_send = false;
        }
    } else {
        pending_send = false;
    }

    // if the inactivity timer ran out, then there is no sense
    // pending for responses for anything.  Send out anything
    // that we need to send (i.e. the EOF) just in case the sender
    // is still listening to us but do not expect any future ACKs
    //
    // Recycle the transaction once the inactivity timer has fired, but never while a send
    // is still pending (e.g. a throttled FIN-ACK). The send is attempted above before this
    // check, so if one is still queued we defer recycle a cycle to give it a chance to go
    // out. Once the send succeeds, pending_send clears, so this cannot strand the transaction.
    // This covers the HOLD (finished) and S2/CLOSEOUT_SYNC (stuck waiting for a FIN) cases,
    // which by then have no pending send, without dropping a FIN-ACK that has not yet been
    // transmitted.
    //
    // Bound the deferral so a send that keeps failing on a buffer shortage cannot hold the slot
    // forever: after a small retry budget, recycle regardless. A late FIN is answered statelessly.
    bool retries_exhausted = false;
    if (this->m_flags.com.inactivity_fired && pending_send) {
        if (this->m_flags.com.post_inactivity_send_retries >=
            this->m_cfdpManager->getPostInactivitySendRetriesParam()) {
            retries_exhausted = true;
        } else {
            this->m_flags.com.post_inactivity_send_retries++;
        }
    }
    bool should_recycle = this->m_flags.com.inactivity_fired && (!pending_send || retries_exhausted);

    if (should_recycle) {
        // A transaction that reaches this point in HOLD was already finished. One that timed out
        // while still waiting on the peer (S2 waiting for the EOF-ACK or the FIN) was not, so finish
        // it first. Recycling alone returns the object to the free pool without the transmit-side
        // completion work: the commanded-transfer slot, the playback count, the failure event, the
        // fileDoneOut notification and the retention handling.
        if (this->m_state != TxnState::TXN_STATE_HOLD) {
            this->m_engine->finishTransaction(this, true);
        }

        // the transaction is now recyclable - this means we will
        // no longer have a record of this transaction seq.  If the sender
        // wakes up or if the network delivers severely delayed PDUs at
        // some future point, then they will be seen as spurious.  They
        // will no longer be associable with this transaction at all
        this->m_chan->recycleTransaction(this);

        // NOTE: this must be the last thing in here.  Do not use txn after this
    } else {
        // transaction still valid so process the ACK timer, if relevant
        this->sAckTimerTick();
    }
}

void Transaction::sTickNak(I32* cont) {
    bool nakProcessed = false;
    Status::T status;

    // Only live Class 2 transactions should process NAKs. A finished transaction (HOLD) is
    // only waiting on its inactivity timer to be recycled and has nothing left to resend;
    // it may also never have been assigned a chunk list if it finished while still on PEND.
    // A send that has faulted or been canceled stops sending metadata and file data.
    if (this->m_txn_class == Cfdp::Class::CLASS_2 && this->m_state != TxnState::TXN_STATE_HOLD &&
        !TxnStatusIsError(this->m_history->txn_stat)) {
        status = this->sCheckAndRespondNak(&nakProcessed);
        if (status != Cfdp::Status::SUCCESS) {
            this->m_engine->setTxnStatus(this, TxnStatus::TXN_STATUS_NAK_RESPONSE_ERROR);
            this->m_flags.tx.send_eof = true;  // do not leave the remote hanging
            this->m_engine->finishTransaction(this, true);
        } else if (nakProcessed) {
            *cont = 1;  // cause dispatcher to re-enter this scheduler cycle
        }
    }
}

void Transaction::sCancel() {
    if (this->m_state_data.send.sub_state < TxSubState::TX_SUB_STATE_EOF) {
        // if state has not reached TxSubState::TX_SUB_STATE_EOF, then set it to TxSubState::TX_SUB_STATE_EOF now.
        this->m_state_data.send.sub_state = TxSubState::TX_SUB_STATE_EOF;
    } else if (this->m_state == TxnState::TXN_STATE_S2 &&
               this->m_state_data.send.sub_state == TxSubState::TX_SUB_STATE_CLOSEOUT_SYNC) {
        // The EOF was already issued: issue the EOF (cancel)
        this->s2IssueFaultEof();
    }
}

void Transaction::s2IssueFaultEof() {
    // set the flag, the EOF is sent by the tick handler
    this->m_flags.tx.send_eof = true;

    // an acknowledgment of the earlier EOF does not acknowledge this one
    this->m_flags.tx.eof_ack_recv = false;
    this->m_state_data.send.s2.acknak_count = 0;
    this->m_engine->armAckTimer(this);
}

// ======================================================================
// TX State Machine - Private Helper Methods
// ======================================================================

Status::T Transaction::sSendEof() {
    // note the crc is "finalized" regardless of success or failure of the txn
    // this is OK as we still need to put some value into the EOF
    if (!this->m_flags.com.crc_calc) {
        // The F' version does not have an equivalent finalize call as it
        // - Never stores a partial word internally
        // - Never needs to "flush" anything
        // - Always accounts for padding at update time
        this->m_flags.com.crc_calc = true;
    }
    return this->m_engine->sendEof(this);
}

void Transaction::s1SubstateSendEof() {
    // set the flag, the EOF is sent by the tick handler
    this->m_flags.tx.send_eof = true;

    // In class 1 this is the end of normal operation
    // NOTE: this is not always true, as class 1 can request an EOF ack.
    // In this case we could change state to CLOSEOUT_SYNC instead and wait,
    // but right now we do not request an EOF ack in S1
    this->m_engine->finishTransaction(this, true);
}

void Transaction::s2SubstateSendEof() {
    // set the flag, the EOF is sent by the tick handler
    this->m_flags.tx.send_eof = true;

    // wait for remaining responses to close out the state machine
    this->m_state_data.send.sub_state = TxSubState::TX_SUB_STATE_CLOSEOUT_SYNC;

    // always move the transaction onto the wait queue now
    this->m_chan->dequeueTransaction(this);
    this->m_chan->insertSortPrio(this, QueueId::TXW);

    // the ack timer is armed in class 2 only
    this->m_engine->armAckTimer(this);
}

Status::T Transaction::sSendFileData(FileSize foffs, FileSize bytes_to_read, U8 calc_crc, FileSize* bytes_processed) {
    FW_ASSERT(bytes_processed != nullptr);
    *bytes_processed = 0;

    Status::T status = Cfdp::Status::SUCCESS;

    // Local buffer for file data
    U8 fileDataBuffer[MaxPduSize];

    // Create File Data PDU
    FileDataPdu fdPdu;
    const Cfdp::PduDirection direction = PduDirection::DIRECTION_TOWARD_RECEIVER;
    const EntityId sourceEid = this->m_cfdpManager->getLocalEidParam();
    const TransactionSeq seqNum = this->m_history->seq_num;
    const EntityId destEid = this->m_history->peer_eid;

    // Initialize the header first: the PDU overhead depends on the encoded width of the
    // entity IDs and sequence number, so the capacity must be computed from the real values
    fdPdu.initialize(direction, this->getClass(), sourceEid, seqNum, destEid, foffs, 0, nullptr);

    // Calculate maximum data size we can send, accounting for PDU overhead
    U32 maxDataCapacity = fdPdu.getMaxFileDataSize();

    // Limited by: bytes_to_read, outgoing_file_chunk_size, and maxDataCapacity
    FileSize outgoing_file_chunk_size = this->m_cfdpManager->getOutgoingFileChunkSizeParam();
    FileSize max_data_bytes = bytes_to_read;
    if (max_data_bytes > outgoing_file_chunk_size) {
        max_data_bytes = outgoing_file_chunk_size;
    }
    if (max_data_bytes > maxDataCapacity) {
        max_data_bytes = maxDataCapacity;
    }

    // Seek to file offset if needed
    FwSizeType actual_bytes = max_data_bytes;
    if (status == Cfdp::Status::SUCCESS) {
        if (this->m_state_data.send.cached_pos != foffs) {
            Os::File::Status fileStatus = this->m_fd.seek(foffs, Os::File::SeekType::ABSOLUTE);
            if (fileStatus != Os::File::OP_OK) {
                status = Cfdp::Status::ERROR;
            }
        }
    }

    // Read file data
    if (status == Cfdp::Status::SUCCESS) {
        Os::File::Status fileStatus = this->m_fd.read(fileDataBuffer, actual_bytes, Os::File::WaitType::WAIT);
        if (fileStatus != Os::File::OP_OK) {
            status = Cfdp::Status::ERROR;
        } else if ((actual_bytes == 0) && (max_data_bytes > 0)) {
            // The read succeeded but returned nothing before the size captured when the transfer
            // started: the source file was truncated while it was being sent. Retrying would read
            // 0 bytes forever and never advance, so fail instead of sending an empty File Data PDU.
            this->m_cfdpManager->log_WARNING_LO_TxFileShortRead(
                this->getClass(), this->m_history->src_eid, this->m_history->seq_num,
                this->m_history->fnames.src_filename, foffs, this->m_fsize);
            status = Cfdp::Status::ERROR;
        }
    }

    // Initialize and send PDU
    if (status == Cfdp::Status::SUCCESS) {
        // File has been read successfully, update cached_pos to reflect new file position
        // This MUST be done before attempting to send, so if send fails (throttle/error),
        // we don't try to read the same data again on next cycle
        this->m_state_data.send.cached_pos += static_cast<FileSize>(actual_bytes);

        fdPdu.initialize(direction,
                         this->getClass(),                // transmission mode
                         sourceEid,                       // source EID
                         seqNum,                          // transaction sequence number
                         destEid,                         // destination EID
                         foffs,                           // file offset
                         static_cast<U16>(actual_bytes),  // data size
                         fileDataBuffer                   // data pointer
        );

        status = this->m_engine->sendFd(this, fdPdu);
    }

    // Update CRC and bytes_processed
    if (status == Cfdp::Status::SUCCESS) {
        FW_ASSERT((foffs + actual_bytes) <= this->m_fsize, static_cast<FwAssertArgType>(foffs),
                  static_cast<FwAssertArgType>(actual_bytes), static_cast<FwAssertArgType>(this->m_fsize));

        if (calc_crc) {
            this->m_crc.update(fileDataBuffer, foffs, static_cast<U32>(actual_bytes));
        }

        *bytes_processed = static_cast<U32>(actual_bytes);
    }

    return status;
}

void Transaction::sSubstateSendFileData() {
    FileSize bytes_processed = 0;
    Status::T status = this->sSendFileData(this->m_foffs, (this->m_fsize - this->m_foffs), 1, &bytes_processed);

    // When SEND_PDU_NO_BUF_AVAIL_ERROR is returned, it means either:
    // 1) The throttle limit (max_outgoing_pdus_per_cycle) was reached, OR
    // 2) Buffer allocation failed
    // In either case, we should stay in FILEDATA state and retry next cycle.
    // This is NOT a file I/O error, so we should NOT transition to EOF.
    // We also need to break the cycleTx loop by setting m_chan->m_currentTxn.
    if (status == Cfdp::Status::SEND_PDU_NO_BUF_AVAIL_ERROR) {
        // Throttle limit or buffer exhaustion - stay in FILEDATA, retry next cycle
        // Set m_currentTxn to break the cycleTx loop for this cycle
        this->m_chan->setCurrentTxn(this);
    } else if (status != Cfdp::Status::SUCCESS) {
        // IO error -- change state and send EOF
        this->m_engine->setTxnStatus(this, TxnStatus::TXN_STATUS_FILESTORE_REJECTION);
        this->m_state_data.send.sub_state = TxSubState::TX_SUB_STATE_EOF;
    } else if (bytes_processed > 0) {
        this->m_foffs += bytes_processed;
        if (this->m_foffs == this->m_fsize) {
            // file is done - transition to EOF state, which will be sent in next loop iteration
            this->m_state_data.send.sub_state = TxSubState::TX_SUB_STATE_EOF;
        }
    } else {
        // don't care about other cases
    }
}

Status::T Transaction::sCheckAndRespondNak(bool* nakProcessed) {
    const Chunk* chunk;
    Status::T sret;
    Status::T ret = Cfdp::Status::SUCCESS;
    FileSize bytes_processed = 0;

    FW_ASSERT(nakProcessed != nullptr);
    *nakProcessed = false;

    // Class 2 transactions must have had chunks allocated
    FW_ASSERT(this->m_chunks != nullptr);

    if (this->m_flags.tx.md_need_send) {
        sret = this->m_engine->sendMd(this);
        if (sret == Cfdp::Status::ERROR) {
            ret = Cfdp::Status::ERROR;  // serialization failure -- fail the transaction
        } else {
            if (sret == Cfdp::Status::SUCCESS) {
                this->m_flags.tx.md_need_send = false;
            } else {
                // Throttle limit or buffer exhaustion - keep md_need_send, retry next cycle
                // Set m_currentTxn to break the cycleTx loop (or tick loop) for this cycle
                this->m_chan->setCurrentTxn(this);
            }
            // On SUCCESS or SEND_PDU_NO_BUF_AVAIL_ERROR (throttled, retry next cycle),
            // mark nak processed to keep caller from sending file data this cycle
            *nakProcessed = true;  // nak processed, so don't send filedata
        }
    } else {
        // Get first chunk and process if available
        chunk = this->m_chunks->chunks.getFirstChunk();
        if (chunk != nullptr) {
            ret = this->sSendFileData(chunk->offset, chunk->size, 0, &bytes_processed);
            if (ret == Cfdp::Status::SEND_PDU_NO_BUF_AVAIL_ERROR) {
                // Throttle limit or buffer exhaustion is transient, not a NAK response failure.
                // The chunk stays on the list and is retried next cycle; set m_currentTxn to
                // break the cycleTx loop (or tick loop) for this cycle
                this->m_chan->setCurrentTxn(this);
                *nakProcessed = true;  // nak pending, so don't send filedata
                ret = Cfdp::Status::SUCCESS;
            } else if (ret != Cfdp::Status::SUCCESS) {
                // error occurred
                ret = Cfdp::Status::ERROR;  // error occurred
            } else if (bytes_processed > 0) {
                this->m_chunks->chunks.removeFromFirst(bytes_processed);
                *nakProcessed = true;  // nak processed, so caller doesn't send file data
            }
        }
    }

    return ret;
}

void Transaction::s2SubstateSendFileData() {
    Status::T status;
    bool nakProcessed = false;

    status = this->sCheckAndRespondNak(&nakProcessed);
    if (status != Cfdp::Status::SUCCESS) {
        this->m_engine->setTxnStatus(this, TxnStatus::TXN_STATUS_NAK_RESPONSE_ERROR);
        this->m_flags.tx.send_eof = true; /* do not leave the remote hanging */
        this->m_engine->finishTransaction(this, true);
        return;
    }

    if (!nakProcessed) {
        this->sSubstateSendFileData();
    } else {
        // NAK was processed, so do not send filedata
    }
}

void Transaction::sSubstateSendMetadata() {
    Status::T status;
    Os::File::Status fileStatus;
    bool success = true;

    if (false == this->m_fd.isOpen()) {
        fileStatus = this->m_fd.open(this->m_history->fnames.src_filename.toChar(), Os::File::OPEN_READ);
        if (fileStatus != Os::File::OP_OK) {
            this->m_cfdpManager->log_WARNING_LO_TxFileOpenFailed(this->getClass(), this->m_history->src_eid,
                                                                 this->m_history->seq_num,
                                                                 this->m_history->fnames.src_filename, fileStatus);
            this->m_cfdpManager->incrementFaultFileOpen(this->m_chan_num);
            success = false;
        }

        if (success) {
            FwSizeType file_size = 0;
            fileStatus = this->m_fd.size(file_size);
            if (fileStatus != Os::File::Status::OP_OK) {
                this->m_cfdpManager->log_WARNING_LO_TxFileSeekFailed(this->getClass(), this->m_history->src_eid,
                                                                     this->m_history->seq_num, fileStatus);
                this->m_cfdpManager->incrementFaultFileSeek(this->m_chan_num);
                success = false;
            } else if (file_size > static_cast<FwSizeType>(std::numeric_limits<FileSize>::max())) {
                // The source is larger than the configured Cfdp::FileSize can represent. Narrowing it with a
                // static_cast would silently truncate the transfer to a wrapped-around prefix, report that
                // prefix as a completed file, and - under DELETE retention - remove the complete original.
                // Fail the transaction here, before any PDU or completion event.
                this->m_cfdpManager->log_WARNING_HI_TxFileTooLarge(
                    this->getClass(), this->m_history->src_eid, this->m_history->seq_num,
                    this->m_history->fnames.src_filename, static_cast<U64>(file_size),
                    static_cast<U64>(std::numeric_limits<FileSize>::max()));
                this->m_cfdpManager->incrementFaultFileSizeMismatch(this->m_chan_num);
                // Save the file: a failed transfer of a polled file is otherwise moved to fail_dir or
                // deleted, and this source cannot be transferred until an operator intervenes.
                this->m_keep = Cfdp::Keep::KEEP;
                success = false;
            } else {
                this->m_fsize = static_cast<FileSize>(file_size);
                if (this->m_fsize == 0) {
                    // Zero-length file - fail transaction gracefully instead of asserting
                    this->m_cfdpManager->log_WARNING_LO_TxZeroLengthFile(this->getClass(), this->m_history->src_eid,
                                                                         this->m_history->seq_num,
                                                                         this->m_history->fnames.src_filename);
                    this->m_cfdpManager->incrementFaultFileSizeMismatch(this->m_chan_num);
                    success = false;
                }
            }
        }
    }

    if (success) {
        status = this->m_engine->sendMd(this);
        if (status == Cfdp::Status::ERROR) {
            /* failed to send md (generic ERROR from a PDU serialization failure) */
            this->m_cfdpManager->log_WARNING_LO_TxSendMetadataFailed(this->getClass(), this->m_history->src_eid,
                                                                     this->m_history->seq_num);
            success = false;
        } else if (status == Cfdp::Status::SUCCESS) {
            /* once metadata is sent, switch to filedata mode */
            this->m_state_data.send.sub_state = TxSubState::TX_SUB_STATE_FILEDATA;

            this->m_cfdpManager->log_ACTIVITY_HI_TxFileTransferStarted(
                this->getClass(), this->m_history->seq_num, this->m_history->src_eid,
                this->m_history->fnames.src_filename, this->m_history->peer_eid, this->m_history->fnames.dst_filename,
                static_cast<U32>(this->m_fsize));
        } else {
            /* status==Cfdp::Status::SEND_PDU_NO_BUF_AVAIL_ERROR, the send buffer is throttled;
               leave success==true and retry the metadata send on the next cycle. Set m_currentTxn
               to break the cycleTx loop for this cycle */
            this->m_chan->setCurrentTxn(this);
        }
    }

    if (!success) {
        this->m_engine->setTxnStatus(this, TxnStatus::TXN_STATUS_FILESTORE_REJECTION);
        this->m_engine->finishTransaction(this, true);
    }

    // don't need to reset the CRC since its taken care of by reset_cfdp()
}

Status::T Transaction::sSendFinAck() {
    Status::T ret =
        this->m_engine->sendAck(this, static_cast<AckTxnStatus>(GetTxnStatus(this)), FileDirective::FILE_DIRECTIVE_FIN,
                                static_cast<ConditionCode>(this->m_state_data.send.s2.fin_cc),
                                this->m_history->peer_eid, this->m_history->seq_num);
    return ret;
}

void Transaction::s2EarlyFin(const Fw::Buffer& buffer) {
    // Parse the FIN before committing any state. A malformed FIN must leave the transaction in its
    // current sub-state; moving to CLOSEOUT_SYNC (which has no transmit handler) without finishing
    // the transaction would leave it on TXA where cycleTxFirstActive could never make progress.
    FinPdu fin;
    if (!this->s2DeserializeFin(buffer, fin)) {
        return;
    }

    // received early fin, so just cancel
    this->m_cfdpManager->log_WARNING_LO_TxEarlyFinReceived(this->getClass(), this->m_history->src_eid,
                                                           this->m_history->seq_num);
    this->m_engine->setTxnStatus(this, TxnStatus::TXN_STATUS_EARLY_FIN);

    this->m_state_data.send.sub_state = TxSubState::TX_SUB_STATE_CLOSEOUT_SYNC;

    // otherwise do normal fin processing
    this->s2HandleFin(fin);
}

void Transaction::s2Fin(const Fw::Buffer& buffer) {
    FinPdu fin;
    if (this->s2DeserializeFin(buffer, fin)) {
        this->s2HandleFin(fin);
    }
}

bool Transaction::s2DeserializeFin(const Fw::Buffer& buffer, FinPdu& fin) {
    // const_cast: Fw::SerialBuffer requires non-const U8* even for deserialization (read-only)
    Fw::SerialBuffer sb(const_cast<U8*>(buffer.getData()), buffer.getSize());
    sb.setBuffLen(buffer.getSize());

    Fw::SerializeStatus deserStatus = fin.deserializeFrom(sb);
    if (deserStatus != Fw::FW_SERIALIZE_OK) {
        // Bad FIN PDU
        this->m_cfdpManager->log_WARNING_LO_FailFinPduDeserialization(this->getChannelId(),
                                                                      static_cast<I32>(deserStatus));
        return false;
    }
    return true;
}

void Transaction::s2HandleFin(const FinPdu& fin) {
    if (!this->m_engine->recvFin(this, fin)) {
        // Always set flag to send FIN-ACK, even if it is a retransmit
        this->m_flags.tx.send_fin_ack = true;

        // set the CC only on the first time we get the FIN.  If this is a dupe
        // then re-ack but otherwise ignore it
        if (!this->m_flags.tx.fin_recv) {
            this->m_flags.tx.fin_recv = true;
            this->m_state_data.send.s2.fin_cc = static_cast<U8>(fin.getConditionCode());
            this->m_state_data.send.s2.acknak_count = 0;  // in case retransmits had occurred

            // note this is a no-op unless the status was unset previously
            this->m_engine->setTxnStatus(this, static_cast<TxnStatus>(this->m_state_data.send.s2.fin_cc));

            // Generally FIN is the last exchange in an S2 transaction, the remote is not supposed
            // to send it until after the EOF+ACK.  So at this point we stop trying to send anything
            // to the peer, regardless of whether we got every ACK we expected.
            this->m_engine->finishTransaction(this, true);
        }
    }
}

void Transaction::s2Nak(const Fw::Buffer& buffer) {
    U8 counter;
    U8 bad_sr;

    bad_sr = 0;

    // A NAK received after the send has faulted or been canceled is ignored
    if (TxnStatusIsError(this->m_history->txn_stat)) {
        return;
    }

    // Deserialize NAK PDU from buffer
    NakPdu nak;
    // const_cast: Fw::SerialBuffer requires non-const U8* even for deserialization (read-only)
    Fw::SerialBuffer sb(const_cast<U8*>(buffer.getData()), buffer.getSize());
    sb.setBuffLen(buffer.getSize());

    Fw::SerializeStatus deserStatus = nak.deserializeFrom(sb);
    if (deserStatus != Fw::FW_SERIALIZE_OK) {
        // Bad NAK PDU
        this->m_cfdpManager->log_WARNING_LO_FailNakPduDeserialization(this->getChannelId(),
                                                                      static_cast<I32>(deserStatus));
        this->m_cfdpManager->incrementRecvErrors(this->m_chan_num);
        return;
    }

    // this function is only invoked for NAK PDU types
    if (this->m_engine->recvNak(this, nak) == Cfdp::Status::SUCCESS && nak.getNumSegments() > 0) {
        for (counter = 0; counter < nak.getNumSegments(); ++counter) {
            const Cfdp::SegmentRequest& sr = nak.getSegment(counter);

            if (sr.offsetStart == 0 && sr.offsetEnd == 0) {
                // need to re-send metadata PDU
                this->m_flags.tx.md_need_send = true;
            } else {
                if (sr.offsetEnd < sr.offsetStart) {
                    ++bad_sr;
                    continue;
                }

                // overflow probably won't be an issue
                if (sr.offsetEnd > this->m_fsize) {
                    ++bad_sr;
                    continue;
                }

                // insert gap data in chunks
                this->m_chunks->chunks.add(sr.offsetStart, sr.offsetEnd - sr.offsetStart);
            }
        }

        this->m_cfdpManager->addRecvNakSegmentRequests(this->m_chan_num, nak.getNumSegments());
        if (bad_sr) {
            this->m_cfdpManager->log_WARNING_LO_TxInvalidSegmentRequests(this->getClass(), this->m_history->src_eid,
                                                                         this->m_history->seq_num, bad_sr);
        }
    } else {
        this->m_cfdpManager->log_WARNING_LO_TxInvalidNakPdu(this->getClass(), this->m_history->src_eid,
                                                            this->m_history->seq_num);
        this->m_cfdpManager->incrementRecvErrors(this->m_chan_num);
    }
}

void Transaction::s2NakArm(const Fw::Buffer& buffer) {
    if (!TxnStatusIsError(this->m_history->txn_stat)) {
        this->m_engine->armAckTimer(this);
    }
    this->s2Nak(buffer);
}

void Transaction::s2EofAck(const Fw::Buffer& buffer) {
    // Deserialize ACK PDU from buffer
    AckPdu ack;
    // const_cast: Fw::SerialBuffer requires non-const U8* even for deserialization (read-only)
    Fw::SerialBuffer sb(const_cast<U8*>(buffer.getData()), buffer.getSize());
    sb.setBuffLen(buffer.getSize());

    Fw::SerializeStatus deserStatus = ack.deserializeFrom(sb);
    if (deserStatus != Fw::FW_SERIALIZE_OK) {
        // Bad ACK PDU
        this->m_cfdpManager->log_WARNING_LO_FailAckPduDeserialization(this->getChannelId(),
                                                                      static_cast<I32>(deserStatus));
        return;
    }

    // ACK PDU has been validated during deserialization
    // Check if this is an EOF acknowledgment
    if (ack.getDirectiveCode() == FileDirective::FILE_DIRECTIVE_END_OF_FILE) {
        // The EOF of a canceled or faulted send is acknowledged only by an ACK that carries its
        // condition code: an ACK of the earlier EOF (No error) may still arrive
        if (TxnStatusIsError(this->m_history->txn_stat) &&
            (ack.getConditionCode() != TxnStatusToConditionCode(this->m_history->txn_stat))) {
            return;
        }

        this->m_flags.tx.eof_ack_recv = true;
        this->m_flags.com.ack_timer_armed = false;    // just wait for FIN now, nothing to re-send
        this->m_state_data.send.s2.acknak_count = 0;  // in case EOF retransmits had occurred

        // For canceled and faulted transactions, finish immediately after receiving EOF-ACK
        // The remote side does not send FIN for canceled transactions per CFDP protocol
        // if FIN was also received then we are done (these can come out of order)
        if (this->m_flags.com.canceled || TxnStatusIsError(this->m_history->txn_stat) || this->m_flags.tx.fin_recv) {
            this->m_engine->finishTransaction(this, true);
        }
    }
}

// ======================================================================
// Dispatch Methods (ported from cf_cfdp_dispatch.c)
// ======================================================================

void Transaction::sDispatchRecv(const Fw::Buffer& buffer, const SSubstateRecvDispatchTable* dispatch) {
    const FileDirectiveDispatchTable* substate_tbl;
    StateRecvFunc selected_handler;

    FW_ASSERT(this->m_state_data.send.sub_state < TxSubState::TX_SUB_STATE_NUM_STATES,
              static_cast<U8>(this->m_state_data.send.sub_state), static_cast<U8>(TxSubState::TX_SUB_STATE_NUM_STATES));

    // Peek at PDU type from buffer
    Cfdp::PduTypeEnum::T pduType = Cfdp::peekPduType(buffer);

    // send state, so we only care about file directive PDU
    selected_handler = nullptr;

    if (pduType == Cfdp::PduTypeEnum::FILE_DATA) {
        this->m_cfdpManager->log_WARNING_LO_TxNonFileDirectivePduReceived(this->getClass(), this->m_history->src_eid,
                                                                          this->m_history->seq_num);
    } else {
        // Not a file-data PDU - parse as a directive PDU to get the directive code.
        // const_cast: Fw::SerialBuffer requires non-const U8* even for deserialization (read-only)
        Fw::SerialBuffer sb(const_cast<U8*>(buffer.getData()), buffer.getSize());
        sb.setBuffLen(buffer.getSize());

        Cfdp::PduHeader header;
        if (header.fromSerialBuffer(sb) == Fw::FW_SERIALIZE_OK) {
            // Read directive code (first byte after header for directive PDUs)
            U8 directiveCodeByte;
            if (sb.deserializeTo(directiveCodeByte) == Fw::FW_SERIALIZE_OK) {
                FileDirective directiveCode = static_cast<FileDirective>(directiveCodeByte);

                if (directiveCode < FileDirective::FILE_DIRECTIVE_INVALID_MAX) {
                    // This should be silent (no event) if no handler is defined in the table
                    substate_tbl = dispatch->substate[static_cast<U32>(this->m_state_data.send.sub_state)];
                    if (substate_tbl != nullptr) {
                        selected_handler = substate_tbl->fdirective[static_cast<U32>(directiveCode)];
                    }
                } else {
                    this->m_cfdpManager->log_WARNING_LO_TxInvalidDirectiveCode(
                        this->getClass(), this->m_history->src_eid, this->m_history->seq_num, directiveCodeByte,
                        static_cast<U8>(this->m_state_data.send.sub_state));
                }
            }
        }
    }

    // check that there's a valid function pointer. If there isn't,
    // then silently ignore. We may want to discuss if it's worth
    // shutting down the whole transaction if a PDU is received
    // that doesn't make sense to be received (For example,
    // class 1 CFDP receiving a NAK PDU) but for now, we silently
    // ignore the received packet and keep chugging along.
    if (selected_handler) {
        (this->*selected_handler)(buffer);
    }
}

void Transaction::sDispatchTransmit(const SSubstateSendDispatchTable* dispatch) {
    StateSendFunc selected_handler;

    selected_handler = dispatch->substate[static_cast<U32>(this->m_state_data.send.sub_state)];
    if (selected_handler != nullptr) {
        (this->*selected_handler)();
    }
}

void Transaction::txStateDispatch(const TxnSendDispatchTable* dispatch) {
    StateSendFunc selected_handler;

    FW_ASSERT(this->m_state < TxnState::TXN_STATE_INVALID, static_cast<U8>(this->m_state),
              static_cast<U8>(TxnState::TXN_STATE_INVALID));

    selected_handler = dispatch->tx[static_cast<U32>(this->m_state)];
    if (selected_handler != nullptr) {
        (this->*selected_handler)();
    }
}

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc
