// ======================================================================
// \title  CfdpCfg.hpp
// \author Brian Campuzano
// \brief  F Prime CFDP configuration constants
// ======================================================================

#include <config/FppConstantsAc.hpp>

namespace Svc {
namespace Ccsds {
namespace Cfdp {

// ==================================================================
// Protocol Configuration
// ==================================================================

/**
 *  @brief RX chunks per transaction (per channel)
 *
 *  @par Description:
 *       Number of chunks per transaction per channel (RX).
 *
 * RX CHUNKS -
 * For Class 2 CFDP receive transactions, the receiver must track which file segments
 * have been successfully received. A chunk represents a contiguous range (offset, size)
 * of received file data. By tracking received chunks, the receiver can identify gaps
 * in the file data and generate NAK PDUs to request retransmission of missing segments.
 *
 * (one entry per channel)
 * CFDP_CHANNEL_NUM_RX_CHUNKS_PER_TRANSACTION is an array for each channel indicating
 * the number of chunks per transaction to track received file segments. This enables
 * gap detection and NAK generation for reliable Class 2 transfers.
 *
 *  @par Limits:
 *       Each entry must be 2 to 65535, and the array needs an entry for each of the
 *       NumChannels channels; both are checked at compile time. The minimum is 2: a
 *       NAK PDU built from a full list requests at most (entries - 1) gaps after the
 *       first tracked chunk, so a full 1-entry list never requests the gap after its
 *       chunk, and a lost end of file is never requested. Values above NakMaxSegments are
 *       allowed: a NAK PDU still carries at most NakMaxSegments segment requests, and
 *       the remaining gaps are requested in later NAK PDUs. A later NAK PDU is sent only
 *       after the channel's ack_timer (2 s by default) expires with no file data
 *       received, so G gaps take about G / NakMaxSegments such waits (2048 gaps: 36
 *       waits, 72 s at the default).
 *
 *       Each File Data PDU received is written to the file and then tracked here.
 *       Contiguous data joins one chunk, so each gap in the received data adds a chunk.
 *       When the list is full, new data that joins no tracked chunk replaces the
 *       smallest tracked chunk if it is larger, and otherwise is not tracked. Data that
 *       is not tracked is in the file but is requested again, so on a lossy link a list
 *       that is too small makes the sender resend much more data than was lost. Size it
 *       for the gaps one transfer is expected to have: about (file size / file data
 *       bytes per File Data PDU) x PDU loss rate, plus margin. The default
 *       (NakMaxSegments, 58) tracks up to 58 separate runs of received data.
 *
 *       Memory: each entry costs sizeof(Chunk) (2 x sizeof(FileSize)) bytes for every
 *       transaction of the channel (CFDP_NUM_TRANSACTIONS_PER_CHANNEL, 50 by default),
 *       allocated from the allocator passed to CfdpManager::configure(). With a U32
 *       FileSize, 2048 RX chunks use 800 KiB per channel and 65535 use 25 MiB.
 *
 *       CPU: each File Data PDU that starts a new chunk moves up to (entries x
 *       sizeof(Chunk)) bytes, and when the list is full each untracked PDU also scans
 *       every entry, on the component thread: up to 16 KiB and 2048 entries at 2048,
 *       512 KiB and 65535 entries at 65535.
 */
#define CFDP_CHANNEL_NUM_RX_CHUNKS_PER_TRANSACTION {NakMaxSegments, NakMaxSegments}

/**
 *  @brief TX chunks per transaction (per channel)
 *
 *  @par Description:
 *       Number of chunks per transaction per channel (TX).
 *
 * TX CHUNKS -
 * For Class 2 CFDP transmit transactions, the sender must track which file segments
 * the receiver has requested via NAK PDUs. Each chunk represents a gap (offset, size)
 * that needs to be retransmitted.
 *
 * (one entry per channel)
 * CFDP_CHANNEL_NUM_TX_CHUNKS_PER_TRANSACTION is an array for each channel indicating
 * the number of chunks to track NAK segment requests from the receiver per transaction.
 * This allows the sender to queue and retransmit the requested missing file data.
 *
 *  @par Limits:
 *       Each entry must be 1 to 65535, and the array needs an entry for each of the
 *       NumChannels channels; both are checked at compile time. Each segment request
 *       of a received NAK PDU is added to this list until it is resent. When the list is
 *       full, a request that joins no queued request replaces the smallest queued
 *       request if it is larger, and otherwise is dropped; the receiver requests data
 *       that is still missing in a later NAK PDU. The default (NakMaxSegments) holds
 *       every request of one NAK PDU. Memory per entry is the same as for RX chunks.
 */
#define CFDP_CHANNEL_NUM_TX_CHUNKS_PER_TRANSACTION {NakMaxSegments, NakMaxSegments}

// ==================================================================
// Miscellaneous
// ==================================================================

/**
 * @brief Macro type for Entity id that is used in printf style formatting
 *
 * @note This must match the size of CfdpEntityId as defined in CfdpCfg.fpp
 */
#define CFDP_PRI_ENTITY_ID PRIu32

/**
 * @brief Macro type for transaction sequences that is used in printf style formatting
 *
 * @note This must match the size of CfdpTransactionSeq as defined in CfdpCfg.fpp
 */
#define CFDP_PRI_TRANSACTION_SEQ PRIu32

}  // namespace Cfdp
}  // namespace Ccsds
}  // namespace Svc
