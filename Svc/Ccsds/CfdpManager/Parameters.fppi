@ CFDP ID to denote the current node when sending PDUs
param LocalEid: Cfdp.EntityId \
    default 42

@ Maximum number of bytes to put into a file PDU. The default keeps a File Data PDU within
@ MaxPduSize (1001) with 4-byte entity IDs and sequence numbers and 32-bit offsets:
@ 1001 - 16 (header) - 4 (offset) = 981. A value of 0 is accepted but is not an
@ operational value: no File Data PDU can be built, so each transmit emits
@ TxZeroOutgoingChunkSize, preserves the source file (Keep::KEEP), and fails with
@ FILESTORE_REJECTION (or NAK_RESPONSE_ERROR while answering a NAK).
param OutgoingFileChunkSize: U32 \
    default 981

@ The maximum number of received bytes to calculate a CRC for in a single scheduler cycle
param RxCrcCalcBytesPerCycle: U32 \
    default 65536

@ Extra scheduler cycles a pending terminal send (EOF or FIN-ACK) is retried after the
@ inactivity timer fires before the transaction is recycled regardless
param PostInactivitySendRetries: U8 \
    default 3

@ Default CFDP channel for fileIn port-initiated file transfers
param FileInDefaultChannel: U8 \
    default 0

@ Default destination entity ID for fileIn port-initiated file transfers
param FileInDefaultDestEntityId: Cfdp.EntityId \
    default 100

@ Default CFDP class for fileIn port-initiated file transfers
param FileInDefaultClass: Cfdp.Class \
    default Cfdp.Class.CLASS_2

@ Default file retention policy for fileIn port-initiated file transfers
param FileInDefaultKeep: Cfdp.Keep \
    default Cfdp.Keep.DELETE

@ Default priority for fileIn port-initiated file transfers
param FileInDefaultPriority: U8 \
    default 0

@ Parameter configuration for an array CFDP channels
param ChannelConfig: Cfdp.ChannelArrayParams \
    default [ \
        {
            ack_limit = 10, \
            nack_limit = 10, \
            ack_timer = 2, \
            inactivity_timer = 120, \
            dequeue_enabled = Fw.Enabled.ENABLED, \
            move_dir = "", \
            max_outgoing_pdus_per_cycle = 64, \
            tmp_dir = "/tmp", \
            fail_dir = "/fail", \
            rx_dir = "", \
            rx_keep_incomplete = Cfdp.Keep.KEEP \
        }, \
        {
            ack_limit = 10, \
            nack_limit = 10, \
            ack_timer = 2, \
            inactivity_timer = 120, \
            dequeue_enabled = Fw.Enabled.ENABLED, \
            move_dir = "", \
            max_outgoing_pdus_per_cycle = 64, \
            tmp_dir = "/tmp", \
            fail_dir = "/fail", \
            rx_dir = "", \
            rx_keep_incomplete = Cfdp.Keep.KEEP \
        } \
    ]