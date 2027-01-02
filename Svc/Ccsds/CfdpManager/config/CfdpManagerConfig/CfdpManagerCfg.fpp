# ======================================================================
# CfdpManagerCfg.fpp
# Configuration constants for Svc.Ccsds.Cfdp.CfdpManager
# ======================================================================

module Svc {
    module Ccsds {
        module Cfdp {
            @ Default ACK retry limit per channel
            constant DefaultAckLimit = 10

            @ Default NAK retry limit per channel
            constant DefaultNackLimit = 10

            @ Default ACK timer in seconds per channel
            constant DefaultAckTimer = 2

            @ Default inactivity timer in seconds per channel
            constant DefaultInactivityTimer = 120

            @ Default maximum outgoing PDUs per cycle per channel
            constant DefaultMaxOutgoingPdusPerCycle = 64

            @ Default configuration for a single CFDP channel
            constant DefaultChannelParams = {
                ack_limit = DefaultAckLimit,
                nack_limit = DefaultNackLimit,
                ack_timer = DefaultAckTimer,
                inactivity_timer = DefaultInactivityTimer,
                dequeue_enabled = Fw.Enabled.ENABLED,
                move_dir = "",
                max_outgoing_pdus_per_cycle = DefaultMaxOutgoingPdusPerCycle,
                tmp_dir = "/tmp",
                fail_dir = "/fail",
                rx_dir = "",
                rx_keep_incomplete = Keep.KEEP
            }

            @ Default parameter configuration for all NumChannels CFDP channels.
            @ Must have exactly NumChannels entries; override this configuration
            @ alongside CfdpCfg.fpp when changing NumChannels.
            constant DefaultChannelConfig = [
                DefaultChannelParams,
                DefaultChannelParams
            ]
        }
    }
}
