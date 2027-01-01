# Ccsds::CfdpManager

## 1. Introduction

`Svc::Ccsds::Cfdp::CfdpManager` is an active component. It implements the CCSDS File Delivery Protocol (CFDP) for F Prime: it sends and receives files as CFDP Protocol Data Units in Class 1 (unacknowledged) and Class 2 (acknowledged) modes, on commands, on the `fileIn` port, and from directory playback and polling.

#### CFDP Introduction

The CCSDS File Delivery Protocol (CFDP) is a space communication standard designed for reliable, autonomous file transfer in space missions. CFDP provides a robust mechanism for transferring files between ground systems and spacecraft even in environments with long propagation delays, intermittent connectivity, or high error rates.

CFDP is particularly well-suited for:
- Spacecraft-to-ground file transfers: Downlinking F' event logs, telemetry data files, science data products, and diagnostic files
- Ground-to-spacecraft file transfers: Uplinking F' flight software updates, parameter files, and command sequences
- Delay-tolerant and disruption-tolerant delivery: Automatic retry and recovery mechanisms for challenging communication links

The protocol supports two operational modes:
- Class 1 (Unacknowledged): Unreliable transfer with no acknowledgments, suitable for real-time or non-critical data where speed is prioritized
- Class 2 (Acknowledged): Reliable transfer with acknowledgments, retransmissions, and gap detection, ensuring complete and verified file delivery

##### Protocol Data Units (PDUs)

CFDP uses Protocol Data Units (PDUs) - structured messages with a common header and type-specific payloads:

 - Metadata: Initiates transfer with filenames, file size, and options
 - File Data: Carries file content segments with offset information
 - EOF: Signals completion of file transmission with checksum
 - FIN: Reports final delivery status (Class 2 only)
 - ACK: Confirms receipt of EOF or FIN (Class 2 only)
 - NAK: Requests retransmission of missing segments (Class 2 only)

For complete protocol details, refer to the [CCSDS 727.0-B-5 - CCSDS File Delivery Protocol (CFDP)](https://ccsds.org/Pubs/727x0b5e1.pdf) Blue Book specification.

#### CFDP as an F' Component

The CfdpManager component provides an F' implementation of the CFDP protocol and is designed to replace the standard F' [FileUplink](../../../FileUplink/docs/sdd.md) and [FileDownlink](../../../FileDownlink/docs/sdd.md) components with the addition of guaranteed file delivery. CfdpManager implements both CFDP Class 1 and Class 2 protocols, providing options for both unacknowledged and acknowledged transfers with retransmissions, gap detection, and reliable file delivery even over lossy or intermittent communication links.

Substantial portions of this implementation were ported from [NASA's CF (CFDP) Application in the Core Flight System (cFS) version 3.0.0](https://github.com/nasa/CF/releases/tag/v3.0.0). The ported code includes:
- Core CFDP engine and transaction management logic
- Protocol state machines for transmit and receive operations
- Utility functions for file handling and resource management
- Chunk and gap tracking for Class 2 transfers

The F' implementation adds new components built specifically for the F' ecosystem:
- CfdpManager component wrapper: Integrates CFDP into F' architecture with standard port interfaces, commands, events, telemetry, and parameters
- Object-oriented PDU encoding/decoding: Type-safe PDU classes based on F' `Serializable` interface for consistent serialization
- F' timer implementation: Uses F' time primitives for protocol timers

For detailed attribution, licensing information, and a breakdown of ported vs. new code, see [ATTRIBUTION.md](../ATTRIBUTION.md).

## 2. Requirements

| Requirement | Description | Rationale | Verification Method |
|---|---|---|---|
| CFDP-001 | `CfdpManager` shall support CFDP Class 1 (unacknowledged) file transfers | Provides unreliable but low-overhead file transfer for non-critical data where speed is prioritized over guaranteed delivery | Unit Test, System Test |
| CFDP-002 | `CfdpManager` shall support CFDP Class 2 (acknowledged) file transfers with automatic retransmission | Ensures reliable file delivery with guaranteed completion even over lossy communication links | Unit Test, System Test |
| CFDP-003 | `CfdpManager` shall detect missing file segments using gap tracking and request retransmission via NAK PDUs | Provides the mechanism to recover from lost file data PDUs in Class 2 transfers | Unit Test |
| CFDP-004 | `CfdpManager` shall verify file integrity using CRC checksums and reject files with checksum mismatches | Ensures data corruption is detected and prevents accepting corrupted files | Unit Test |
| CFDP-005 | `CfdpManager` shall support multiple simultaneous file transfers across configurable channels | Allows concurrent file operations to maximize throughput and operational flexibility | Unit Test, System Test |
| CFDP-006 | `CfdpManager` shall support directory playback operations to transfer all files from a specified directory | Provides batch file transfer capability for operational efficiency | Unit Test |
| CFDP-007 | `CfdpManager` shall support directory polling operations to automatically detect and transfer new files at configurable intervals | Enables autonomous file downlink without ground intervention | Unit Test |
| CFDP-008 | `CfdpManager` shall enforce configurable ACK and NAK retry limits and abandon transactions that exceed these limits | Prevents infinite retry loops and ensures forward progress when peer becomes unresponsive | Unit Test |
| CFDP-009 | `CfdpManager` shall detect transaction inactivity using configurable timeout values and abandon inactive transactions | Reclaims resources from stalled transactions and prevents resource exhaustion | Unit Test |
| CFDP-010 | `CfdpManager` shall support configurable file archiving to move completed files instead of deletion | Preserves files for audit trails and operational analysis while managing storage | Unit Test |
| CFDP-011 | `CfdpManager` shall support both command-initiated and port-initiated file transfers | Allows both ground operators and onboard components to initiate file transfers | Unit Test, System Test |
| CFDP-012 | `CfdpManager` shall support flow control to freeze and resume channel operations | Provides mechanism to temporarily halt file transfers during critical spacecraft operations | Unit Test |
| CFDP-013 | `CfdpManager` shall process malformed or degenerate received PDUs, including zero-length FileData segments, without raising a FATAL assertion | Preserves deployment availability against untrusted link input and prevents a single crafted PDU from terminating the process ([GHSA-mh5x-2m6h-8267](https://github.com/nasa/fprime/security/advisories/GHSA-mh5x-2m6h-8267)) | Unit Test |
| CFDP-014 | `CfdpManager` shall skip and report a playback or poll directory entry whose combined source or destination path exceeds `MaxFilePathSize`, continuing with the remaining entries without raising a FATAL assertion | Directory contents and the `PlaybackDirectory` arguments are ground-controlled and must not be able to assert the flight software ([#5890](https://github.com/nasa/fprime/issues/5890)) | Unit Test |
| CFDP-015 | `CfdpManager` shall treat an `ack_timer` or `inactivity_timer` of zero as expiring on the first 1 Hz cycle after it is armed, without raising a FATAL assertion | `ChannelConfig` is a ground-settable parameter and must not be able to assert the flight software ([#5890](https://github.com/nasa/fprime/issues/5890)) | Unit Test |
| CFDP-016 | `CfdpManager` shall refuse to transmit a source file whose size is not representable in the configured `FileSize` type, without sending any PDU, reporting completion, or deleting or moving the source file | A truncated size would send a prefix of the file, report it as a complete transfer, and remove the only complete copy under `DELETE` retention | Unit Test |
| CFDP-017 | `CfdpManager` shall implement the CFDP Class 1 and Class 2 procedures and PDU formats per CCSDS 727.0-B-5 (CCSDS File Delivery Protocol, Blue Book, Issue 5, July 2020) | Fixes the standard and issue that peer CFDP entities must interoperate with, and that deviations are judged against | Inspection |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| [CCSDS File Delivery Protocol (CFDP)](https://ccsds.org/Pubs/727x0b5e1.pdf) | CCSDS 727.0-B-5, Issue 5, July 2020 (with Editorial Change 1) | Standard | CFDP PDU formats and the Class 1 / Class 2 copy-file procedures implemented by `CfdpManager` |

## 3. Design

### 3.1. Component Diagram

The CfdpManager component diagram shows the port organization by functional grouping:

![CfdpManager Component Diagram](img/CfdpManager.png)

![Component Svc.Ccsds.Cfdp.CfdpManager](img/CfdpManager.svg)

Ports are organized as follows:
- **Top (System Ports)**: Scheduling and system health - `run1Hz`, `pingIn`, `pingOut`
- **Left (Uplink Ports)**: Receive CFDP PDUs from remote entities - `dataIn`, `dataInReturn`
- **Right (Downlink Ports)**: Send CFDP PDUs to remote entities - `dataOut`, `dataReturnIn`, `bufferAllocate`, `bufferDeallocate`
- **Bottom (File Transfer Ports)**: Port-based file send interface - `fileIn`, `fileDoneOut`

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `run1Hz` | `async input` | `Svc.Sched` | Scheduler port that must be invoked at 1 Hz to drive CFDP protocol timer logic, transaction processing, and state machine execution | CFDP-009, CFDP-015 |
| `pingIn` | `async input` | `Svc.Ping` | Health check input port for liveness monitoring | - |
| `pingOut` | `output` | `Svc.Ping` | Health check output port for responding to pings | - |
| `dataOut` | `output [NumChannels]` | `Fw.BufferSend` | Send encoded CFDP PDU data buffers to downstream components. One port (`N`) per CFDP channel. | CFDP-001, CFDP-002, CFDP-003, CFDP-005, CFDP-017 |
| `dataReturnIn` | `async input [NumChannels]` | `Fw.BufferSend` | Receive buffers previously sent via `dataOut` after downstream processing is complete. One port per CFDP channel. | - |
| `bufferAllocate` | `output [NumChannels]` | `Fw.BufferGet` | Request allocation of buffers for constructing outgoing CFDP PDUs. One port (`N`) per CFDP channel. | - |
| `bufferDeallocate` | `output [NumChannels]` | `Fw.BufferSend` | Return/deallocate buffers that were allocated but not sent (e.g., due to errors). One port (`N`) per CFDP channel. | - |
| `dataIn` | `async input [NumChannels]` | `Fw.BufferSend` | Receive incoming CFDP PDU data buffers from upstream components (e.g., deframing, radio). One port (`N`) per CFDP channel. | CFDP-001, CFDP-002, CFDP-003, CFDP-004, CFDP-005, CFDP-013, CFDP-017 |
| `dataInReturn` | `output [NumChannels]` | `Fw.BufferSend` | Return buffers received via `dataIn` after PDU processing is complete. One port (`N`) per CFDP channel. | - |
| `fileIn` | `guarded input` | `Svc.SendFileRequest` | Programmatic file send request interface. Allows other components to initiate CFDP file transfers without using commands. The handler runs on the caller's thread and only validates the request and copies it into an internal queue; the transfer is initiated later on the component's active thread when `run1Hz` drains the queue, so all engine state is mutated on a single thread. The synchronous response therefore reports only acceptance: `STATUS_OK` if the request was queued, `STATUS_BUSY` if the queue (depth set by the `fileQueueDepth` argument to `configure()`) is full, or `STATUS_INVALID` if `offset`/`length` are non-zero (unsupported, must be `0`) or the filenames do not fit. The final transfer result is delivered later via `fileDoneOut`. Transaction arguments are populated from component parameters: `FileInDefaultChannel`, `FileInDefaultDestEntityId`, `FileInDefaultClass`, `FileInDefaultKeep`, and `FileInDefaultPriority`. | CFDP-011 |
| `fileDoneOut` | `output` | `Svc.SendFileComplete` | Asynchronous notification of file transfer completion for transfers initiated via `fileIn` port. Provides final transfer status. Only invoked for port-initiated transactions (not command-initiated). | CFDP-011 |
| `cmdIn` | `command recv` | `Fw.Cmd` | Receive commands | CFDP-001, CFDP-002, CFDP-006, CFDP-007, CFDP-011, CFDP-012, CFDP-014 |
| `cmdRegOut` | `command reg` | `Fw.CmdReg` | Register commands | - |
| `cmdResponseOut` | `command resp` | `Fw.CmdResponse` | Report command completion status | CFDP-001, CFDP-002, CFDP-006, CFDP-007, CFDP-011, CFDP-012, CFDP-014 |
| `logOut` | `event` | `Fw.Log` | Send events | CFDP-004, CFDP-008, CFDP-009, CFDP-014, CFDP-016 |
| `logTextOut` | `text event` | `Fw.LogText` | Send events as text | - |
| `tlmOut` | `telemetry` | `Fw.Tlm` | Send telemetry channels | - |
| `prmGetOut` | `param get` | `Fw.PrmGet` | Load parameter values | CFDP-005, CFDP-008, CFDP-009, CFDP-010, CFDP-015 |
| `prmSetOut` | `param set` | `Fw.PrmSet` | Save parameter values | CFDP-005, CFDP-008, CFDP-009, CFDP-010, CFDP-015 |
| `timeCaller` | `time get` | `Fw.Time` | Time-tag events and telemetry | - |

### 3.3. State

State is held in the member variables declared in [`CfdpManager.hpp`](../CfdpManager.hpp).

### 3.4. Configuration and Setup

`CfdpManager` uses compile-time configuration defined in two files:
- **[CfdpCfg.fpp](../../../../default/config/CfdpCfg.fpp)**: FPP constants and types visible to both FPP and C++ code
- **[CfdpCfg.hpp](../../../../default/config/CfdpCfg.hpp)**: C++ preprocessor definitions for implementation details

#### FPP Constants (CfdpCfg.fpp)

These constants are defined in the `Svc.Ccsds.Cfdp` module and must be configured at compile time:

| Constant | Purpose |
|----------|---------|
| `NumChannels` | Number of CFDP channels to instantiate. Determines the size of channel-specific port arrays and the number of independent CFDP channel instances. Each channel has its own transaction pool, configuration, and state. |
| `MaxFilePathSize` | Maximum length for file path strings. Used to size string parameters (`ChannelConfig.tmp_dir`, `ChannelConfig.fail_dir`, `ChannelConfig.move_dir`, `ChannelConfig.rx_dir`) and internal file path buffers. |
| `MaxPduSize` | Maximum PDU size in bytes. Limits the maximum possible TX PDU size. Must respect any CCSDS packet size limits on the system. The default of 1001 is the largest PDU the stock `Svc.ComCcsds` downlink carries without packet spanning: TM data field (1016 with the default 1024-byte frame) minus a minimum idle packet (7), the Space Packet header (6) and the packet descriptor (2). |

#### FPP Types (CfdpCfg.fpp)

These types define the size of CFDP protocol fields:

| Type | Purpose |
|------|---------|
| `EntityId` | Entity ID size. Maximum size of entity IDs in CFDP packets. The protocol supports variable-size entity IDs at runtime, but this establishes the maximum. Must be one of: U8, U16, U32, U64. |
| `TransactionSeq` | Transaction sequence number size. Maximum size of transaction sequence numbers in CFDP packets. The protocol supports variable sizes at runtime, but this establishes the maximum. Must be one of: U8, U16, U32, U64. |
| `FileSize` | File size and offset type. Used for file sizes and offsets in CFDP operations. The protocol permits 64-bit values, but the current implementation uses 32-bit. A source file larger than this type can represent (4,294,967,295 bytes for `U32`) cannot be sent and is refused with `TxFileTooLarge`. Must be one of: U8, U16, U32, U64. |

#### C++ Configuration Constants (CfdpCfg.hpp)

##### Protocol Configuration

| Constant | Purpose |
|----------|---------|
| `NakMaxSegments` | Maximum NAK segments supported in a NAK PDU. When sending or receiving NAK PDUs, this is the maximum number of segment requests supported. Should match ground CFDP engine configuration. |
| `MaxTlv` | Maximum TLVs (Type-Length-Value) per PDU. Limits the number of TLV metadata fields in EOF and FIN PDUs for diagnostic information (entity IDs, fault handler overrides, messages). A received EOF or FIN PDU with more TLVs than this, or with a malformed TLV, is rejected. |
| `R2CrcChunkSize` | Class 2 CRC calculation chunk size. Buffer size for CRC calculation upon file completion. Larger values use more stack but complete faster. Total bytes per scheduler cycle controlled by `RxCrcCalcBytesPerCycle` parameter. |
| `CFDP_CHANNEL_NUM_RX_CHUNKS_PER_TRANSACTION` | RX chunks per transaction per channel (array). For Class 2 receive transactions, each chunk tracks a contiguous received file segment. Used for gap detection and NAK generation. Needs an entry for each of the `NumChannels` channels, each 2 to 65535 (checked at compile time). The minimum is 2 because a NAK PDU built from a full list requests at most (entries - 1) gaps after the first tracked chunk, so a full 1-entry list never requests a lost end of file. Each gap in the received data adds a chunk. When the list is full, new data that joins no tracked chunk replaces the smallest tracked chunk if it is larger, and otherwise is not tracked; that data is in the file but is requested again, so on a lossy link a list that is too small makes the sender resend much more than was lost. Size it for about (file size / file data bytes per File Data PDU) × PDU loss rate gaps, plus margin. The default, `NakMaxSegments` (58), tracks up to 58 separate runs of received data. Values above `NakMaxSegments` are allowed: a NAK PDU carries at most `NakMaxSegments` segment requests and later NAK PDUs request the remaining gaps. A later NAK PDU is sent only after the channel's `ack_timer` (2 s by default) expires with no file data received, so G gaps take about G / `NakMaxSegments` such waits (2048 gaps: 36 waits, 72 s at the default). Memory: `sizeof(Chunk)` (8 bytes with a `U32` `FileSize`) per entry for each of the channel's `CFDP_NUM_TRANSACTIONS_PER_CHANNEL` (50 by default) transactions, allocated at `configure()`; 2048 RX chunks use 800 KiB per channel and 65535 use 25 MiB. CPU: each File Data PDU that starts a new chunk moves up to (entries × `sizeof(Chunk)`) bytes, and when the list is full each untracked PDU also scans every entry, on the component thread: up to 16 KiB and 2048 entries at 2048, 512 KiB and 65535 entries at 65535. |
| `CFDP_CHANNEL_NUM_TX_CHUNKS_PER_TRANSACTION` | TX chunks per transaction per channel (array). For Class 2 transmit transactions, each chunk tracks a gap requested via NAK that needs retransmission. Needs an entry for each of the `NumChannels` channels, each 1 to 65535 (checked at compile time). When the list is full, a request that joins no queued request replaces the smallest queued request if it is larger, and otherwise is dropped; the receiver requests data that is still missing in a later NAK PDU. The default, `NakMaxSegments`, holds every request of one NAK PDU. Memory per entry is the same as for RX chunks. |

##### Resource Pool Configuration

| Constant | Purpose |
|----------|---------|
| `MaxRxFileSize` | Largest file a receive transaction accepts, in bytes. File Data PDUs received before the Metadata PDU must end at or below it, and a Metadata PDU declaring a larger file fails the transaction. Clamped to the `FileSize` range; the default (`0xFFFFFFFF`) leaves the `FileSize` maximum as the only limit. |
| `MaxSimultaneousRx` | Maximum simultaneous file receives. Each channel can support this many active/concurrent receive transactions. Contributes to total transaction pool size. |
| `MaxCommandedPlaybackFilesPerChan` | Maximum commanded playback files per channel. Maximum number of outstanding ground-commanded file transmits per channel. |
| `MaxCommandedPlaybackDirectoriesPerChan` | Maximum commanded playback directories per channel. Each channel can support this many ground-commanded directory playbacks. |
| `MaxPollingDirPerChan` | Maximum polling directories per channel. Determines the size of the per-channel polling directory array. |
| `NumTransactionsPerPlayback` | Number of transactions per playback directory. Each playback/polling directory operation can have this many active transfers pending or active at once. |
| `NumHistoriesPerChannel` | Number of history entries per channel. Each channel maintains a circular buffer of completed transaction records for debugging and reference. Maximum value is 65536. |

### 3.5. Port Handlers

The Ports table states what each handler does.

### 3.6. Security Considerations

CfdpManager follows a layered security architecture where authentication and authorization are enforced at lower network protocol layers rather than at the application layer:

- **Physical/Network Layer Security**: Hardware encryption at the radio level, or network-layer protocols like Bundle Protocol Security or IPsec
- **Application Layer**: CfdpManager assumes CFDP traffic originates from authenticated sources validated at lower layers

The destination file path carried in an incoming CFDP Metadata PDU is supplied by the remote entity. Deserialization enforces only structural limits (non-empty, at most `MaxFilePathSize` octets). Beyond that, CfdpManager offers an optional per-channel receive directory, `ChannelConfig.rx_dir`. It is built on the same textual path-resolution and containment primitives (`Os::FilePathUtils`) as the `Os::SandboxedFile` used by `Svc::FileUplink`, `Svc::FileDownlink`, and `Svc::PrmDb`, and shares that class's threat model, but it is a distinct mechanism with a different guarantee: the check runs once, when the Metadata PDU is handled, on the path that is then stored in the transaction, rather than at every `open()`. That is what lets it cover the `moveFile` and `removeFile` operations the receive path performs, which `Os::SandboxedFile` does not wrap.

- When `rx_dir` is **empty (the default)** destination paths are accepted as-is, consistent with the CCSDS 727.0-B-5 CFDP standard's assumption of operation over authenticated channels. This is a fail-open default chosen for backward compatibility.
- When `rx_dir` is **set**, every received destination path is canonicalized with `Os::FilePathUtils::resolvePath` (relative paths are resolved against `rx_dir`; `.` and `..` segments are collapsed textually, without following symlinks) and must remain inside `rx_dir` per `Os::FilePathUtils::checkContainment`. The check is applied once, in `Engine::recvMd`, before anything from the Metadata PDU is committed to the transaction, so every downstream file operation (`open`, `moveFile`, `removeFile`) only ever sees a validated path and nothing from a rejected PDU is committed to the transaction (only its status changes, see below). A rejected path raises the `RxDestPathRejected` warning (which carries the reason), increments the channel's `faultFileOpen` counter, marks the transaction `FILESTORE_REJECTION` so it is reported locally as a failed reception, and terminates it without opening, moving, or removing any file at the rejected path (a temporary file the reception already created is disposed of per `rx_keep_incomplete`, see Received File Disposal). What the sender learns depends on when the Metadata PDU arrived. For a Class 2 transfer whose temporary file was already open (File Data before Metadata), the transaction is finished against the temporary file only and the FIN carries `FILESTORE_REJECTION` to the sender. For a transfer rejected on its first PDU, the transaction is finished from the initial state without sending a FIN and parked in HOLD for 2 × `ack_timer` (4 s at the defaults); every further PDU from the sender is logged as spurious and restarts that hold. As long as the sender's PDUs keep arriving less than 2 × `ack_timer` apart (an F Prime Class 2 sender retransmits EOF every `ack_timer`, 2 s by default) the sender is never told: it transmits the file, retries EOF until its ACK limit (10 × 2 s = 20 s at the defaults), and fails with `ACK_LIMIT_NO_EOF`. Only when the sender's traffic pauses for longer than 2 × `ack_timer` (a peer with a retransmission interval at least that long, or a link outage) does the hold expire and the sequence number get forgotten; a Class 2 sender still transmitting after that gets a fresh transaction for the same sequence number: its File Data PDUs open a temporary file under `tmp_dir` and trigger a NAK for Metadata, the retransmitted Metadata PDU is rejected again (a second `RxDestPathRejected`), and that FIN carries `FILESTORE_REJECTION` to the sender; EOF-only retransmissions after the hold are logged as `UnhandledPduInIdleState`. This keeps a mistyped or unexpected destination from writing outside the area the mission has set aside for received files.
- **Rejection causes and length bound.** Four conditions produce the `RxDestPathRejected` event and `faultFileOpen` increment, distinguished by the event's `reason` argument: `rx_dir` itself cannot be resolved (`RX_DIR_UNRESOLVABLE`), the received path cannot be resolved or the joined path is too long to resolve (`PATH_UNRESOLVABLE`), the resolved path lies outside `rx_dir` (`OUTSIDE_RX_DIR`), or the resolved path is longer than `MaxFilePathSize` (`TOO_LONG`). Because the stored path is `rx_dir` joined with the received name, the longest accepted name is roughly `MaxFilePathSize` minus the length of the resolved `rx_dir`; size `rx_dir` accordingly when filenames approach the PDU limit.
- **Symlinks are not followed.** Containment is textual, exactly as for `Os::SandboxedFile`: the assumption is that untrusted actors cannot create symlinks inside `rx_dir`. On POSIX targets where an untrusted local process has write access to `rx_dir`, a symlink placed there could redirect a contained path outside it; additional platform measures (for example `O_NOFOLLOW` or `realpath()` integration) are needed for that threat model.

Deployments are encouraged to set `rx_dir` on every receiving channel, as an absolute path: a relative `rx_dir` is resolved against the process working directory at each Metadata PDU, and every reception on that channel is rejected on platforms where `Os::FileSystem::getWorkingDirectory` is unsupported. In all deployments, ensure radio links employ hardware encryption or cryptographic authentication, ground systems implement proper authentication and authorization controls, and operational procedures include verification of file paths before commanding transfers.

#### Input Robustness

Because CfdpManager processes PDUs received from an external link, it must remain available even when the received bytes are malformed, degenerate, or hostile. The receive path treats structural properties of an incoming PDU as untrusted input and rejects or safely ignores them rather than relying on an `FW_ASSERT`, which would raise a FATAL and remove the deployment from service. Assertions in the CFDP code are reserved for internal invariants that cannot be influenced by received data.

A specific case handled here is a syntactically valid FileData PDU that declares a file offset but carries zero file-data octets (its PDU payload length equals the encoded offset length). Such an empty segment conveys no data: the receive handler treats it as a successful no-op — no file write and no gap-tracking update — so it can never produce a zero-length interval in the chunk tracker. This closes the denial-of-service reported in [GHSA-mh5x-2m6h-8267](https://github.com/nasa/fprime/security/advisories/GHSA-mh5x-2m6h-8267), where a single zero-length Class 2 FileData PDU could reach a gap-tracking assertion and terminate the process. Note that this is an availability hardening measure; it does not by itself remove the need for the authenticated lower layers described above.

The PDU header is validated before any body decoder runs. `PduHeader::fromSerialBuffer` returns `FW_DESERIALIZE_FORMAT_ERROR` for headers that announce protocol features the body decoders do not implement — a CFDP version other than 1, the CRC-present flag (the body decoders do not strip a trailing CRC), or the 64-bit large-file flag when `FileSize` is narrower than 64 bits (Metadata, EOF, and NAK bodies are decoded with `sizeof(FileSize)`) — and for entity ID or transaction sequence number values that do not fit the configured `EntityId`/`TransactionSeq` types. Peers may still encode those fields in any width from 1 to 8 octets, as the standard permits, as long as the value fits. The engine reports every such rejection with the `FailPduHeaderDeserialization` warning and drops the PDU rather than decoding its body against the wrong layout or silently truncating the identifiers used to route it to a transaction. The NAK PDU segment-request array is sized by `NakMaxSegments`, so raising that constant cannot overrun it.

A related case is a Class 2 FileData PDU whose header declares more file-data octets than the PDU carries, following a Metadata PDU with an oversized `fileSize`. Such a PDU fails deserialization; the receive handler faults the transaction with `PROTOCOL_ERROR` (the same status used for other unsupported FileData PDUs) and tears it down instead of leaving it eligible for FIN/CRC processing. Independently, the CRC pass over the received file treats an end-of-file short read — fewer bytes returned than requested while `rx_crc_calc_bytes` is still below the declared file size — as a `FILE_SIZE_ERROR` (`RxReadCrcFailed`) rather than as progress, so a file shorter than its declared size can never keep the CRC loop spinning on zero-byte reads and pin the `CfdpManager` thread.

The same care applies to local input on the transmit side. A source file's size is read from the filesystem as an `FwSizeType`, which can be wider than the configured `FileSize` (64 bits against the default `U32`). Before any PDU is built, the transmit path checks that the size is representable in `FileSize`. A larger source is refused: the transaction raises the `TxFileTooLarge` warning (which carries the actual size and the configured maximum), increments the channel's `faultFileSizeMismatch` counter, and finishes with `FILESTORE_REJECTION` without sending a Metadata PDU or reporting completion. The refused source is always left in place, whatever retention was requested: it is not deleted under `DELETE`, not moved to `move_dir`, and, for a polled file, not moved to `fail_dir` or deleted. Without this check the size would be narrowed silently: a source of 4 GiB + 1 byte would be sent as a one-byte file, reported as completed, and removed under `DELETE` retention.

On the transmit side, a FIN that arrives before a Class 2 send has finished transmitting is parsed before any transaction state changes. If the FIN fails deserialization, the event `FailFinPduDeserialization` is emitted and the transaction continues in its current sub-state. The transmit cycle also bounds its per-transaction dispatch loop: every dispatch must send a PDU, change the transaction's state or sub-state, or yield the cycle. A transaction whose dispatch does none of these is failed with `PROTOCOL_ERROR` instead of being dispatched again, so no PDU sequence can leave the `run1Hz` cycle spinning.

#### Received File Disposal

A reception whose checksum has been verified (Class 1 once the EOF and all file data have arrived, Class 2 after the CRC pass over the stored file) is moved from its temporary file to the destination and always keeps its file. The file of a reception that ends any other way is retained or discarded according to the per-channel parameter `ChannelConfig.rx_keep_incomplete`, the CCSDS 727.0-B-5 MIB option "disposition of incomplete received file on transaction cancellation" (sections 4.11.1.2.2 and 8.3). `KEEP` (the default) leaves the file, holding whatever data was received, where the reception stored it: the temporary file `<tmp_dir>/<source entity ID>:<sequence number>.tmp`. `DELETE` removes that file. The parameter is read when the reception starts, so a change applies to receptions that start after it.

In both settings such a reception is reported with `RxFileTransferFailed` instead of `RxFileTransferCompleted`; the parameter governs only the file. This covers a Class 1 checksum mismatch (`FILE_CHECKSUM_FAILURE`), an EOF whose file size differs from the Metadata PDU (`FILE_SIZE_ERROR`), a Class 1 File Data or EOF PDU that fails to deserialize (`PROTOCOL_ERROR`), a Class 1 reception whose file data is still missing when its Check timer has expired `ChannelConfig.check_limit` times after the EOF (`CHECK_LIMIT_REACHED`), a temporary file that cannot be created (`FILESTORE_REJECTION`, no file exists to dispose of), a verified file that cannot be moved to its destination (`FILESTORE_REJECTION`), the Class 2 failures reported in the FIN, a reception ended by its inactivity timer (`INACTIVITY_DETECTED`), which is finished like any other failed reception before its slot is recycled, and a reception ended by the `AbandonTransaction` command (`CANCEL_REQUEST_RECEIVED`). A Class 2 reception whose checksum was verified but whose FIN was never acknowledged is also reported failed, and keeps its file in both settings because the file is complete.

With `DELETE`, the file removed is always the temporary file the reception itself created; the destination named by the sender is never removed.

Every reception writes its data to the temporary file and the destination is written only by the move that follows a verified checksum. An earlier file of the same name at the destination is therefore left untouched by a reception that fails, and is replaced by one that succeeds. The FIN sent for a failed Class 2 reception reports the file status as discarded in both settings.

A Class 1 reception records the extents of the file data it has received. File data received again is not added to the checksum a second time, and an EOF (No error) that arrives while file data is missing does not end the reception: it starts the Check timer of CCSDS 727.0-B-5 4.6.3.3 (`ChannelConfig.check_timer` seconds) and completes when the missing data arrives. Each time the timer expires with data still missing it is restarted, until it has expired `ChannelConfig.check_limit` times: the reception then fails with `CHECK_LIMIT_REACHED`, reported by `RxFileTransferFailed`. The inactivity timer keeps running during this wait, so a `check_timer` x `check_limit` longer than `inactivity_timer` ends the reception with `INACTIVITY_DETECTED` instead. During the wait a repeated EOF (No error) is ignored, and an EOF with any other condition code (e.g. Cancel) ends the reception. The extents are held in the channel's receive chunk list (`CFDP_CHANNEL_NUM_RX_CHUNKS_PER_TRANSACTION`); a reception with more disjoint extents than the list holds loses track of the smallest and fails with `CHECK_LIMIT_REACHED` or `FILE_CHECKSUM_FAILURE`. A Class 1 reception whose first PDU is File Data is discarded and reported with `RxFileDataBeforeMetadata`.

### 3.7. Main Class Hierarchy

CfdpManager ([CfdpManager.hpp](../CfdpManager.hpp))
- Top-level F' component that integrates CFDP into the F' framework
- Provides F' port handlers for commands, data input/output, and periodic execution
- Owns a single Engine instance and delegates all protocol operations to it
- Manages component parameters and provides events/telemetry to the F' system

Engine ([Engine.hpp](../Engine.hpp))
- Core protocol engine that manages CFDP lifecycle and operations
- Owns multiple Channel instances (one per configured CFDP channel)
- Handles PDU routing and dispatching to appropriate transactions
- Manages transaction creation, initialization, and cleanup
- Implements top-level protocol state machine coordination

Channel ([Channel.hpp](../Channel.hpp))
- Encapsulates channel-specific operations and configuration
- Owns a pool of Transaction instances for that channel
- Manages playback directories and polling directories
- Handles transaction queuing with priority-based scheduling
- Controls flow state (normal/frozen) and PDU throttling

Transaction ([Transaction.hpp](../Transaction.hpp))
- Represents individual file transfer operations
- Implements both TX (transmit) and RX (receive) state machines
- Handles Class 1 (unacknowledged) and Class 2 (acknowledged) protocol states
- Implementation split across [TransactionTx.cpp](../TransactionTx.cpp) and [TransactionRx.cpp](../TransactionRx.cpp)
- Manages file I/O, checksums, timers, and retry logic for each transaction

### 3.8. PDU Type Hierarchy

PduBase ([Types/PduBase.hpp](../Types/PduBase.hpp))
- Abstract base class for all CFDP Protocol Data Units
- Inherits from F' `Fw::Serializable` for consistent encoding/decoding
- Contains common `PduHeader` with transaction identification

Concrete PDU types (all in [Types/](../Types/) directory):
- MetadataPdu ([MetadataPdu.hpp](../Types/MetadataPdu.hpp)): Initiates file transfer with filename, size, and options
- FileDataPdu ([FileDataPdu.hpp](../Types/FileDataPdu.hpp)): Carries file data segments with offset information
- EofPdu ([EofPdu.hpp](../Types/EofPdu.hpp)): Signals end of file transmission with checksum and final size
- FinPdu ([FinPdu.hpp](../Types/FinPdu.hpp)): Indicates transaction completion with delivery status (Class 2 only)
- AckPdu ([AckPdu.hpp](../Types/AckPdu.hpp)): Acknowledges receipt of EOF or FIN directives (Class 2 only)
- NakPdu ([NakPdu.hpp](../Types/NakPdu.hpp)): Requests retransmission of missing file segments (Class 2 only)

### 3.9. Supporting Types and Utilities

**Classes:**
- Timer ([Timer.hpp](../Timer.hpp)): CFDP timer implementation using F' time primitives for ACK timeouts and inactivity detection
- CfdpChunkList ([Chunk.hpp](../Chunk.hpp)): Gap tracking for Class 2 transfers; tracks received file segments and identifies missing data for NAK generation
- Clist ([Clist.hpp](../Clist.hpp)): Intrusive circular linked list for efficient transaction queue management

**Structs (defined in [Types.hpp](../Types/Types.hpp)):**
- History: Transaction history records for completed transfers; stores filenames, direction, status, and entity IDs
- Playback: Playback request state for directory playback and polling operations; manages directory iteration and transaction parameters
- CfdpChunkWrapper: Wrapper around CfdpChunkList for pooling and reuse across transactions

**Utilities:**
- Utils ([Utils.hpp](../Utils.hpp)): Utility functions for transaction traversal, status conversion, and protocol helpers

### 3.10. Transmission and Receive Throttling

#### Transmission Throttling

Transmission throttling governs how many outgoing PDUs can be sent in a single execution cycle of the component. This mechanism prevents the CFDP engine from overwhelming downstream components (such as communication queues or radio interfaces) with excessive PDU traffic in a single scheduler invocation.

**Configuration:**

Transmission throttling is controlled by the `ChannelConfig.max_outgoing_pdus_per_cycle` parameter, which specifies the maximum number of outgoing PDUs that can be transmitted per channel per execution cycle. This limit applies to all outgoing PDU types including Metadata, File Data, EOF, ACK, NAK, and FIN PDUs.

**Implementation:**

The transmission throttling mechanism is implemented through a per-channel outgoing PDU counter that is reset at the beginning of each execution cycle. When a transaction requests a buffer to send a PDU, the implementation checks if the counter has reached the configured limit. If under the limit, the buffer is allocated and the counter is incremented. If the limit is reached, buffer allocation is denied and the transaction is deferred to the next cycle, with processing resuming from where it left off.

**Buffer Management:**

The transmission throttling mechanism works in conjunction with buffer allocation from downstream components. Two failure modes can occur: throttling limit reached (the `max_outgoing_pdus_per_cycle` limit is reached and no buffer allocation is attempted) or buffer exhaustion (the downstream buffer pool is exhausted and buffer allocation fails even when under the throttling limit). In both cases, the transaction defers PDU transmission until the next cycle by returning to a pending state and resuming processing in the next execution cycle. This applies equally to the initial Metadata PDU, File Data PDUs, and Metadata or File Data PDUs resent in response to a NAK. A throttled resend in response to a NAK is retried on the next cycle and is not treated as a NAK response failure. For Class 2 transactions, protocol timers (ACK, NAK, inactivity) continue running and will eventually trigger retransmissions or transaction abandonment if PDUs cannot be sent.

#### Receive Throttling

Unlike transmit operations that are driven by the periodic `run1Hz` scheduler port, receive operations in CfdpManager are driven by the `dataIn` async input port. Incoming CFDP PDUs arrive via this port and are processed immediately by the component's thread when the port handler is invoked, without per-cycle limits. Receive throttling was implemented in NASA's CF (CFDP) application because CF processes received PDUs during scheduled execution cycles. In contrast, CfdpManager processes incoming PDUs asynchronously as they arrive, so there is no architectural reason to throttle incoming PDUs.

### 3.11. Directory Playback and Polling

CfdpManager supports two related mechanisms for transferring the contents of a directory:

- **Directory playback** (`PlaybackDirectory` command): a one-shot operation that sends every file currently in the source directory as individual CFDP transactions and completes when the directory has been fully processed. An entry whose combined `<directory>/<entry>` source or destination path would exceed `MaxFilePathSize` is skipped and reported with `PlaybackSourcePathTooLong` or `PlaybackDestinationPathTooLong` (path length, maximum, directory, and entry); the playback continues with the remaining entries.
- **Directory polling** (`PollDirectory` command): a recurring operation that re-checks the source directory on a fixed interval and automatically sends any new files found. Each channel supports up to `MaxPollingDirPerChan` independent polling slots, identified by a poll index. The file is deleted from the directory after a successful transfer. The same `MaxFilePathSize` check applies to polled entries: an over-long entry is skipped with the same events, is not deleted or moved to `fail_dir`, and is reported again on every poll cycle until an operator removes or renames it. A polled file larger than `FileSize` can represent is handled the same way: it is refused with `TxFileTooLarge`, left in the directory, and reported again on every poll cycle until an operator removes it.

**Poll cycle behavior:**

Each polling slot owns an interval timer that is evaluated once per `run1Hz` cycle:

1. A poll slot is armed by the `PollDirectory` command with a non-zero interval (in seconds). A zero interval is rejected at command validation with an `InvalidPollInterval` event.
2. The interval timer only counts down while the slot's playback is **not** busy. While a directory playback triggered by a previous poll is still in progress (transactions pending or active), the timer is held so polls do not stack up.
3. When the timer expires, the slot initiates a playback of the source directory and re-arms the timer for the next interval. Re-arming happens regardless of whether the playback started successfully — `playbackDirInitiate` emits its own event on failure, and re-arming ensures the poll retries on the next interval rather than stalling.

Polling continues until stopped with the `StopPollDirectory` command. Stopping is only honored for a slot that is currently enabled; stopping an inactive slot produces a `PollDirNotActive` event.

## 4. Ground Interface

### 4.1. Commands

| Command | Kind | Description | Requirements |
|---|---|---|---|
| `SendFile` | async | Initiates a CFDP file transaction to send a file to a remote entity. Specifies channel, destination entity ID, CFDP class (1 or 2), file retention policy, priority, source filename, and destination filename. | CFDP-001, CFDP-002, CFDP-011 |
| `PlaybackDirectory` | async | Starts a directory playback operation to send all files from a source directory to a destination directory on a remote entity. Files are sent sequentially as individual CFDP transactions. Completes when all files in the directory have been processed. | CFDP-006, CFDP-014 |
| `PollDirectory` | async | Establishes a recurring directory poll that periodically checks a source directory for new files and automatically sends them to a destination directory on a remote entity. Poll interval is configurable in seconds and must be non-zero (a zero interval is rejected with a `VALIDATION_ERROR` response and an `InvalidPollInterval` event). | CFDP-007, CFDP-014 |
| `StopPollDirectory` | async | Stops an active directory poll operation identified by channel ID and poll ID. | - |
| `SetChannelFlow` | async | Sets the flow control state for a specific CFDP channel. Can freeze (pause) or resume PDU transmission on the channel. | CFDP-012 |
| `SuspendResumeTransaction` | async | Suspend or resume a transaction. When suspended, the transaction remains in memory but stops making progress (no PDUs sent or processed, no timers tick). Useful during critical spacecraft operations. A suspend of a Class 1 reception is refused with `SuspendRejected` and an execution error (CCSDS 727.0-B-5 4.11.2.5.2): only its inactivity and Check timers end such a reception, and a suspended transaction is not ticked. Takes an action parameter (SUSPEND or RESUME). Transactions are identified by channel ID, transaction sequence number, and entity ID. | - |
| `CancelTransaction` | async | Gracefully cancel a transaction with protocol close-out. Sends FIN/ACK PDUs as appropriate for the transaction type and state. Transaction is removed from memory. Transactions are identified by channel ID, transaction sequence number, and entity ID. | - |
| `AbandonTransaction` | async | Immediately terminate a transaction without protocol close-out. No FIN/ACK sent. Transaction is immediately removed from memory. Used for stuck or unresponsive transactions. An abandoned reception is reported with `RxFileTransferFailed` and its file is disposed of per `ChannelConfig.rx_keep_incomplete`. Transactions are identified by channel ID, transaction sequence number, and entity ID. A transaction that has already finished and is waiting to be recycled is rejected with `EXECUTION_ERROR` and `TransactionNotFound`. | - |
| `ResetCounters` | async | Resets telemetry counters for the specified CFDP channel. Pass `channelId` 0xFF to reset all channels. | - |

### 4.2. Parameters

| Parameter | Type | Description | Requirements |
|---|---|---|---|
| `LocalEid` | `EntityId` | Local CFDP entity ID used in PDU headers to identify this node in the CFDP network | - |
| `OutgoingFileChunkSize` | `U32` | Maximum number of bytes to include in each File Data PDU. Limits PDU size for transmission. The default of 981 keeps a File Data PDU within the default `MaxPduSize` with 4-byte entity IDs and sequence number: 1001 - 16 (header) - 4 (offset). Independently of this value, each File Data PDU is capped at `MaxPduSize` using the header size computed from the transaction's actual entity IDs and sequence number. | - |
| `RxCrcCalcBytesPerCycle` | `U32` | Maximum number of received file bytes to process for CRC calculation in a single scheduler cycle. Prevents blocking during large file verification | - |
| `PostInactivitySendRetries` | `U8` | Extra scheduler cycles a pending terminal send (EOF or FIN-ACK) is retried after the inactivity timer fires before the transaction is recycled regardless | - |
| `FileInDefaultChannel` | `U8` | CFDP channel ID used for file transfers initiated via the `fileIn` port interface (not commands) | - |
| `FileInDefaultDestEntityId` | `EntityId` | Destination entity ID used for file transfers initiated via the `fileIn` port interface | - |
| `FileInDefaultClass` | `Class` | CFDP class (CLASS_1 or CLASS_2) for file transfers initiated via the `fileIn` port interface | - |
| `FileInDefaultKeep` | `Keep` | File retention policy (KEEP or DELETE) for file transfers initiated via the `fileIn` port interface | - |
| `FileInDefaultPriority` | `U8` | Priority (0-255, where 0 is highest) for file transfers initiated via the `fileIn` port interface | - |
| `ChannelConfig` | `ChannelArrayParams` | Parameter configuration for an array CFDP channels | CFDP-005, CFDP-008, CFDP-009, CFDP-010, CFDP-015 |

The fields of `ChannelConfig`:

| Field | Description |
|---|---|
| ChannelConfig.ack_limit | Maximum number of ACK retransmission attempts before abandoning a transaction. Applies when waiting for ACK(EOF) or ACK(FIN) acknowledgments |
| ChannelConfig.nack_limit | Maximum number of NAK retransmission attempts before abandoning a transaction. Applies when waiting for retransmitted file data after sending NAK |
| ChannelConfig.ack_timer | ACK timeout duration in seconds. Determines how long to wait for ACK(EOF) or ACK(FIN) before retransmitting. A value of 0 is accepted and expires on the first 1 Hz cycle after the timer is armed, so every wait for an acknowledgment retransmits once per cycle until `ack_limit` is reached; 0 is not an operational value (see [Deep Space Timer Configuration](#deep-space-timer-configuration)) |
| ChannelConfig.inactivity_timer | Inactivity timeout duration in seconds. Transaction is abandoned if no PDUs are received within this period. A value of 0 is accepted and expires on the first 1 Hz cycle after the timer is armed, so every receive transaction (Class 1 and Class 2) and every Class 2 transmit transaction on the channel is abandoned with an inactivity timeout; 0 is not an operational value (see [Deep Space Timer Configuration](#deep-space-timer-configuration)) |
| ChannelConfig.check_timer | Check timer duration in seconds of a Class 1 reception (CCSDS 727.0-B-5 4.6.3.3). Started by an EOF (No error) that arrives while file data is missing, and restarted at each expiration below `check_limit`. A value of 0 expires on the first 1 Hz cycle after the timer is armed |
| ChannelConfig.check_limit | Number of Check timer expirations after which a Class 1 reception still missing file data fails with `CHECK_LIMIT_REACHED`. 0 behaves as 1. Keep `check_timer` x `check_limit` below `inactivity_timer` |
| ChannelConfig.dequeue_enabled | Enable or disable transaction dequeuing and processing for this channel. Can be used to pause channel activity. Transactions already in progress are still ticked while it is disabled |
| ChannelConfig.move_dir | Directory path to move source files after successful TX (transmit) transactions when keep is set to DELETE. If set, provides an archive mechanism to preserve files instead of deleting them: the source file is moved to `<move_dir>/<basename>`. If empty or if the move fails (e.g. the directory does not exist), source files are deleted from the filesystem. Only applies to sending files, not receiving |
| ChannelConfig.max_outgoing_pdus_per_cycle | Maximum number of outgoing PDUs to transmit per execution cycle. Throttles transmission rate to prevent overwhelming downstream components |
| ChannelConfig.tmp_dir | Directory path for temporary files during receive (RX) transactions. Every reception is written to `<tmp_dir>/<source entity ID>:<sequence number>.tmp` and moved to the final destination once its checksum is verified |
| ChannelConfig.fail_dir | Directory path for storing files from polling operations that failed to transfer successfully; the file is moved to `<fail_dir>/<basename>`. If empty or if the move fails (e.g. the directory does not exist), files are deleted from the filesystem |
| ChannelConfig.rx_dir | Receive sandbox directory. If non-empty, destination paths from incoming Metadata PDUs are resolved against this directory and rejected if they resolve outside it (see Security Considerations). If empty (default), destination paths are accepted as-is |
| ChannelConfig.rx_keep_incomplete | Disposition of the file of a reception that does not complete (`Cfdp.Keep`). `KEEP` (default) retains the partial file; `DELETE` removes it. The reception is reported with `RxFileTransferFailed` either way (see Received File Disposal) |

#### Deep Space Timer Configuration

The timer parameters (`ack_timer`, `inactivity_timer`, `ack_limit`, `nack_limit`) must be configured appropriately for the communication delay environment:

- **Near-Earth Operations**: Default values (ack_timer=2s, inactivity_timer=120s) are appropriate for round-trip light times well under 2 seconds. The timer counts 1 Hz scheduler ticks, so `ack_timer=2` expires 1-2 seconds of wall-clock time after arming, and the configured value must stay clearly longer than the expected round-trip light time (see the Critical Relationship below)
- **Lunar Operations**: Increases recommended (ack_timer=5-10s, inactivity_timer=300s) for ~2.5 second round-trip light times. The inactivity value leaves room for a full `ack_limit`=10 retry sequence plus NAK retransmission gaps before the transaction is abandoned
- **Deep Space Operations**: Significant increases required (ack_timer and inactivity_timer scaled to mission-specific round-trip light times, which can range from minutes to hours)

**Critical Relationship**: The `ack_timer` must be **longer than the round-trip light time** to avoid premature retransmissions. The `inactivity_timer` should be **several times larger than ack_timer** to account for file segmentation and processing delays.

CfdpManager's per-channel parameter architecture supports multiple mission profiles simultaneously. Different channels can be configured for near-Earth, lunar, and deep space operations, allowing the system to communicate with multiple destinations concurrently.

### 4.3. Telemetry

| Channel | Type | Mirrors Parameter | Description | Requirements |
|---|---|---|---|---|
| `ChannelTelemetry` | `ChannelTelemetryArray` | - | Array of per-channel telemetry counters. Each element contains receive counters, sent counters, fault counters, queue depths, and activity counters for one CFDP channel. | - |
| `PRM_LOCAL_EID` | `EntityId` | LocalEid | Reports the current value of parameter `LocalEid` | - |
| `PRM_OUTGOING_FILE_CHUNK_SIZE` | U32 | OutgoingFileChunkSize | Reports the current value of parameter `OutgoingFileChunkSize` | - |
| `PRM_RX_CRC_CALC_BYTES_PER_CYCLE` | U32 | RxCrcCalcBytesPerCycle | Reports the current value of parameter `RxCrcCalcBytesPerCycle` | - |
| `PRM_POST_INACTIVITY_SEND_RETRIES` | U8 | PostInactivitySendRetries | Reports the current value of parameter `PostInactivitySendRetries` | - |
| `PRM_FILE_IN_DEFAULT_CHANNEL` | U8 | FileInDefaultChannel | Reports the current value of parameter `FileInDefaultChannel` | - |
| `PRM_FILE_IN_DEFAULT_DEST_ENTITY_ID` | `EntityId` | FileInDefaultDestEntityId | Reports the current value of parameter `FileInDefaultDestEntityId` | - |
| `PRM_FILE_IN_DEFAULT_CLASS` | `Class` | FileInDefaultClass | Reports the current value of parameter `FileInDefaultClass` | - |
| `PRM_FILE_IN_DEFAULT_KEEP` | `Keep` | FileInDefaultKeep | Reports the current value of parameter `FileInDefaultKeep` | - |
| `PRM_FILE_IN_DEFAULT_PRIORITY` | U8 | FileInDefaultPriority | Reports the current value of parameter `FileInDefaultPriority` | - |
| `PRM_CHANNEL_CONFIG` | `ChannelArrayParams` | ChannelConfig | Reports the current value of parameter `ChannelConfig` | - |

Telemetry is emitted as the `ChannelTelemetry` array, one `ChannelTelemetry` struct per CFDP channel. Each struct contains the following fields:

#### Receive Counters
| Field | Type | Description |
|---|---|---|
| recvErrors | U32 | Number of PDU receive errors. Incremented when malformed or invalid PDUs are received |
| recvDropped | U32 | Number of PDUs dropped due to lack of resources (buffers, transactions) |
| recvSpurious | U32 | Number of spurious PDUs received (PDUs for nonexistent or completed transactions) |
| recvFileDataBytes | U64 | Total file data bytes received across all transactions |
| recvNakSegmentRequests | U32 | Number of NAK segment requests received from peer entity |
| recvPdu | U32 | Number of PDUs received with valid headers |
| recvEofCanceled | U32 | Number of EOF PDUs received with cancellation condition code |

#### Sent Counters
| Field | Type | Description |
|---|---|---|
| sentNakSegmentRequests | U32 | Number of NAK segment requests sent to peer entity |
| sentFileDataBytes | U64 | Total file data bytes sent across all transactions |
| sentPdu | U32 | Number of PDUs sent with valid headers |
| sentEofCanceled | U32 | Number of EOF PDUs sent with cancellation condition code |

#### Fault Counters
| Field | Type | Description |
|---|---|---|
| faultAckLimit | U32 | Number of transactions abandoned due to ACK limit exceeded (no ACK(EOF) or ACK(FIN) received) |
| faultNakLimit | U32 | Number of transactions abandoned due to NAK limit exceeded (retransmitted data not received) |
| faultInactivityTimer | U32 | Number of transactions abandoned due to inactivity timeout. Each such TX transaction is also reported with `TxFileTransferFailed` |
| faultCrcMismatch | U32 | Number of CRC mismatches detected in received files |
| faultFileSizeMismatch | U32 | Number of file size mismatches detected (EOF size vs actual received size), plus source files refused for transmission because they are zero-length or larger than `FileSize` can represent |
| faultFileOpen | U32 | Number of file open failures, plus Metadata PDU destination paths rejected by `rx_dir` |
| faultFileRead | U32 | Number of file read failures |
| faultFileWrite | U32 | Number of file write failures |
| faultFileSeek | U32 | Number of file seek failures |
| faultFileRename | U32 | Number of file rename failures |
| faultDirectoryRead | U32 | Number of directory read failures during playback/poll operations |
| faultRxEofError | U32 | Number of EOF PDUs received with error condition code (other than cancel) |
| faultTxEofError | U32 | Number of EOF PDUs sent with error condition code (other than cancel) |

#### Queue Depths
| Field | Type | Description |
|---|---|---|
| queueFree | U16 | Number of transactions in FREE queue (available for allocation) |
| queueTxActive | U16 | Number of transactions in active transmit queue (TXA) |
| queueTxWaiting | U16 | Number of transactions in waiting transmit queue (TXW) |
| queueRx | U16 | Number of transactions in receive queue (RX) |
| queueHistory | U16 | Number of completed transactions in history queue |

#### Activity Counters
| Field | Type | Description |
|---|---|---|
| playbackCounter | U8 | Number of active directory playback operations |
| pollCounter | U8 | Number of active directory poll operations |

#### Parameter Telemetry

In addition to `ChannelTelemetry`, `CfdpManager` mirrors every parameter to a
telemetry channel so ground operators can verify the active configuration
without relying on parameter-set confirmations alone. The component overrides
`parameterUpdated()`, which the framework invokes both at load — `loadParameters()`
calls `parameterLoaded()` for each parameter, which in turn calls
`parameterUpdated()` — and whenever a parameter is set at runtime. Every channel
therefore emits an initial sample on load; thereafter only the channel for the
parameter that changed is re-emitted. Channel names carry a `PRM_` prefix to mark them
as parameter mirrors, and each is declared `update on change` so a value is only
reported when it differs from the last sample. Descriptions and units are
documented once at the parameter definitions in the [Parameters](#42-parameters)
section above.


### 4.4. Events

The CFDP Manager provides comprehensive event reporting covering all aspects of file transfer operations, organized by functional category. Most events are warning-level to alert operators of potential issues, while activity-high events mark significant milestones like transfer start/completion and transaction control operations.

| Event | Severity | Category | Description | Requirements |
|---|---|---|---|---|
| `TxFileQueued` | activity low | Command/Control Events | TX file queued for source file (transaction sequence number) | - |
| `SendFileInitiateFail` | warning low | Command/Control Events | Failed to initiate file send transfer for source file | - |
| `UnsupportedSendFileArguments` | warning low | Command/Control Events | Invalid send file port request with offset and length | - |
| `InvalidChannel` | warning low | Command/Control Events | Invalid channel ID, maximum channel ID is specified | - |
| `PlaybackInitiated` | activity low | Command/Control Events | Successfully initiated directory playback for source directory | - |
| `PollDirInitiated` | activity low | Command/Control Events | Successfully initiated directory poll for source directory (identified by channel poll index) | - |
| `PollDirStopped` | activity low | Command/Control Events | Successfully stopped directory poll for channel and poll index | - |
| `PollDirBusy` | warning low | Command/Control Events | Cannot start directory poll - channel poll already in use | - |
| `PollDirNotActive` | warning low | Command/Control Events | Cannot stop directory poll - channel poll is not active | - |
| `InvalidChannelPoll` | warning low | Command/Control Events | Invalid poll ID, maximum poll ID is specified | - |
| `InvalidPollInterval` | warning low | Command/Control Events | Invalid poll interval requested (must be non-zero) | - |
| `SetFlowState` | activity low | Command/Control Events | Set channel to specified flow state | - |
| `ResetCounters` | activity high | Command/Control Events | Reset telemetry counters for channel (0xFF indicates all channels) | - |
| `FailPduHeaderDeserialization` | warning low | PDU Serialization/Deserialization Errors | Failed to deserialize PDU header on channel | - |
| `FailPduSerialization` | warning low | PDU Serialization/Deserialization Errors | Failed to serialize PDU type on channel | - |
| `FailMetadataPduDeserialization` | warning low | PDU Serialization/Deserialization Errors | Failed to deserialize Metadata PDU on channel | - |
| `FailFileDataPduDeserialization` | warning low | PDU Serialization/Deserialization Errors | Failed to deserialize File Data PDU on channel | - |
| `FailEofPduDeserialization` | warning low | PDU Serialization/Deserialization Errors | Failed to deserialize EOF PDU on channel | - |
| `FailAckPduDeserialization` | warning low | PDU Serialization/Deserialization Errors | Failed to deserialize ACK PDU on channel | - |
| `FailFinPduDeserialization` | warning low | PDU Serialization/Deserialization Errors | Failed to deserialize FIN PDU on channel | - |
| `FailNakPduDeserialization` | warning low | PDU Serialization/Deserialization Errors | Failed to deserialize NAK PDU on channel | - |
| `RxAckLimitReached` | warning low | RX Transaction Events | RX ACK limit reached for transaction, no fin-ack sent | CFDP-008 |
| `RxTempFileCreated` | activity low | RX Transaction Events | RX Class 2 transaction started without metadata; carries the temp file name | - |
| `RxFileDataBeforeMetadata` | warning low | RX Transaction Events | Class 1 reception discarded: its first PDU was File Data, not Metadata | - |
| `RxFileCreateFailed` | warning low | RX Transaction Events | RX transaction failed to create file | - |
| `RxDestPathRejected` | warning high | RX Transaction Events | RX transaction rejected a Metadata PDU destination path; carries the path, the channel's `rx_dir`, and the reason (see Security Considerations) | - |
| `RxCrcMismatch` | warning low | RX Transaction Events | RX transaction CRC mismatch: expected vs actual | CFDP-004 |
| `RxNakLimitReached` | warning low | RX Transaction Events | RX transaction NAK limit reached | CFDP-008 |
| `RxSeekFailed` | warning low | RX Transaction Events | RX transaction failed to seek to offset | - |
| `RxWriteFailed` | warning low | RX Transaction Events | RX transaction write failed: expected bytes vs actual bytes | - |
| `RxFileDataOutOfBounds` | warning low | - | RX file data exceeds the file size bound, PDU rejected | - |
| `RxFileSizeMismatch` | warning low | RX Transaction Events | RX transaction EOF file size mismatch: expected vs actual | - |
| `RxEofCancelReceived` | activity high | RX Transaction Events | RX transaction cancelled by sender | - |
| `RxEofWithError` | warning low | RX Transaction Events | RX transaction received EOF with error condition code | - |
| `RxSeekCrcFailed` | warning low | RX Transaction Events | RX transaction failed to seek during CRC calculation | - |
| `RxReadCrcFailed` | warning low | RX Transaction Events | RX transaction failed to read, or read fewer bytes than expected, during CRC calculation | - |
| `RxEofMdSizeMismatch` | warning low | RX Transaction Events | RX transaction EOF/metadata size mismatch | - |
| `RxFileTooLarge` | warning low | RX Transaction Events | RX metadata declares a file larger than `MaxRxFileSize` | - |
| `RxDataPastMdSize` | warning low | RX Transaction Events | RX file data received before metadata extends past the declared file size | - |
| `RxFileRenameFailed` | warning low | RX Transaction Events | RX transaction failed to move its verified temp file to the destination | - |
| `RxInactivityTimeout` | warning low | RX Transaction Events | RX transaction inactivity timer expired | CFDP-009 |
| `RxInvalidDirectiveCode` | warning low | RX Transaction Events | RX transaction received invalid directive code for substate | - |
| `RxTransactionLimitReached` | warning low | RX Transaction Events | Dropping packet due to max RX transactions reached | - |
| `TxAckLimitReached` | warning low | TX Transaction Events | TX transaction ACK limit reached, no eof-ack received | CFDP-008 |
| `TxInactivityTimeout` | warning low | TX Transaction Events | TX transaction inactivity timer expired while waiting on the peer; the transaction is then finished as failed (see below) | CFDP-009 |
| `TxZeroLengthFile` | warning low | TX Transaction Events | TX transaction cannot transfer zero-length file | - |
| `TxFileTooLarge` | warning high | TX Transaction Events | TX transaction cannot transfer a file larger than the configured `FileSize` can represent; the file is left in place | CFDP-016 |
| `TxFileOpenFailed` | warning low | TX Transaction Events | TX transaction failed to open file | - |
| `TxFileSeekFailed` | warning low | TX Transaction Events | TX transaction failed to seek to beginning of file | - |
| `TxFileShortRead` | warning low | TX Transaction Events | TX source file ended before its starting size (truncated while being sent); transfer failed | - |
| `TxSendMetadataFailed` | warning low | TX Transaction Events | TX transaction failed to send metadata PDU | - |
| `TxEarlyFinReceived` | warning low | TX Transaction Events | TX transaction received early FIN, cancelling transfer | - |
| `TxInvalidNakPdu` | warning low | TX Transaction Events | TX transaction received invalid NAK PDU | - |
| `TxInvalidSegmentRequests` | warning low | TX Transaction Events | TX transaction received invalid NAK segment requests | - |
| `TxNonFileDirectivePduReceived` | warning low | TX Transaction Events | TX transaction received non-file-directive PDU | - |
| `TxInvalidDirectiveCode` | warning low | TX Transaction Events | TX transaction received invalid directive code for substate | - |
| `TxLateFinAcked` | diagnostic | TX Transaction Events | Retransmitted FIN acknowledged statelessly for an already-completed/recycled TX transaction (source EID, transaction sequence number) | - |
| `TxFileTransferStarted` | activity high | File Transfer Complete Events | TX starting file transfer: source file -> dest file | - |
| `TxFileTransferCompleted` | activity high | File Transfer Complete Events | TX completed file transfer: source file -> dest file | - |
| `TxFileTransferFailed` | warning low | File Transfer Complete Events | TX transaction FAILED: source file -> dest file, error code | - |
| `RxFileTransferCompleted` | activity high | File Transfer Complete Events | RX completed file transfer: source file -> dest file | - |
| `RxFileTransferFailed` | warning low | File Transfer Complete Events | RX transaction FAILED: source file -> dest file, error code | - |
| `MetadataReceived` | activity low | File Transfer Complete Events | Metadata received for source and destination files | - |
| `TransactionSuspended` | activity low | Transaction Control Events | Transaction suspended | - |
| `TransactionResumed` | activity low | Transaction Control Events | Transaction resumed | - |
| `SuspendRejected` | warning low | Transaction Control Events | Suspend of a Class 1 reception refused | - |
| `TransactionCanceled` | activity high | Transaction Control Events | Transaction canceled | - |
| `TransactionAbandoned` | activity high | Transaction Control Events | Transaction abandoned | - |
| `TransactionNotFound` | warning low | Transaction Control Events | Transaction not found | - |
| `BuffersExhausted` | warning low | Miscellaneous/Diagnostic Events | Unable to allocate a PDU buffer. Throttled to 10; the throttle is cleared by the next successful PDU buffer allocation | - |
| `FailKeepFileMove` | warning low | Miscellaneous/Diagnostic Events | Failed to move source file to move directory | - |
| `FailPollFileMove` | warning low | Miscellaneous/Diagnostic Events | Failed to move source file to fail directory | - |
| `FileDataSegmentMetadata` | warning low | Miscellaneous/Diagnostic Events | File data PDU with unsupported segment metadata received | - |
| `ChunklistUnavailable` | warning low | Miscellaneous/Diagnostic Events | Cannot get chunklist, abandoning transaction | - |
| `UnhandledPduInIdleState` | warning low | Miscellaneous/Diagnostic Events | Unhandled PDU type received in idle state | - |
| `InvalidDestinationEid` | warning low | Miscellaneous/Diagnostic Events | Dropping packet for invalid destination entity ID | - |
| `MaxTxTransactionsReached` | warning low | Miscellaneous/Diagnostic Events | Maximum number of commanded TX files reached | - |
| `PlaybackDirOpenFailed` | warning low | Miscellaneous/Diagnostic Events | Failed to open playback directory | - |
| `PlaybackDirSlotUnavailable` | warning low | Miscellaneous/Diagnostic Events | No playback directory slot available | - |
| `DanglingFileHandleClosed` | warning low | Miscellaneous/Diagnostic Events | Closed dangling file handle for channel and transaction | - |
| `PlaybackDirReadFailed` | warning low | Miscellaneous/Diagnostic Events | Failed to read from playback directory | - |
| `PlaybackSourcePathTooLong` | warning low | Miscellaneous/Diagnostic Events | Playback or poll entry skipped: combined source directory/entry path length exceeds `MaxFilePathSize` (length, maximum, directory, entry; the entry is read into a `MaxFilePathSize` buffer, so the reported length is a lower bound for longer names) | CFDP-014 |
| `PlaybackDestinationPathTooLong` | warning low | Miscellaneous/Diagnostic Events | Playback or poll entry skipped: combined destination directory/entry path length exceeds `MaxFilePathSize` (length, maximum, directory, entry; the entry is read into a `MaxFilePathSize` buffer, so the reported length is a lower bound for longer names) | CFDP-014 |
| `ResetFreedTransaction` | diagnostic | Miscellaneous/Diagnostic Events | Attempt to reset a transaction that has already been freed | - |
| `FileRemoveFailed` | warning low | Miscellaneous/Diagnostic Events | Failed to remove file | - |

A Class 2 TX transaction whose inactivity timer expires while it is still waiting on the peer (for the EOF acknowledgement or the FIN) is finished as a failed transfer before its transaction object is recycled, the same as one that reaches its ACK limit. In addition to `TxInactivityTimeout` it emits `TxFileTransferFailed` with status `INACTIVITY_DETECTED`, releases its commanded-transfer slot, is removed from its playback's or poll's outstanding count, reports `STATUS_ERROR` on `fileDoneOut` if it was port-initiated, and gets the retention handling of a failed transfer (a polled file is moved to `fail_dir` or deleted; any other source is left in place). With the default parameters this is the case where the peer acknowledges EOF and then never sends its FIN; a peer that never acknowledges EOF reaches the ACK limit first.

## 5. Example Uses

### Usage Examples

The following diagram shows typical CfdpManager port connections with other F' components:

![CfdpManager Usage Example](img/CfdpManager_usage.png)

This example demonstrates:
- **Uplink data flow**: FprimeRouter deframes incoming CFDP PDUs and sends them to CfdpManager via `dataIn`
- **Downlink data flow**: CfdpManager sends outgoing CFDP PDUs to ComQueue via `dataOut` for transmission
- **Port-based file transfers**: a `SendFile` client initiates file transfers via CfdpManager's `fileIn` port and receives completion notifications via `fileDoneOut`. Note that `fileIn` returns the port number as `context` and `fileDoneOut` echoes a constant, so a client that relies on a per-send unique context to discriminate late completions (`Svc/DpCatalog`, see its SDD §3.6.6) is not supported behind CfdpManager; `Svc/FileDownlink` assigns a distinct context per send.

### Sequence Diagrams

The following sequence diagrams illustrate the external protocol exchanges between spacecraft and ground systems during CFDP transactions. These diagrams focus on the PDU-level interactions and do not depict the internal state machine transitions or detailed transaction processing logic within the CfdpManager component.

#### Class 1 TX Transaction (Unacknowledged)

This diagram shows a Class 1 file transmission from spacecraft to ground. Class 1 is unacknowledged and provides no retransmission or delivery guarantees.

```mermaid
sequenceDiagram
    participant Ground
    participant Spacecraft

    Ground->>Spacecraft: SendFile command<br/>(source file, destination file)

    Note over Spacecraft: Initialize transaction

    Spacecraft->>Ground: Metadata PDU<br/>(filename, size)

    loop File Data Transfer
        Spacecraft->>Ground: File Data PDU<br/>(offset, data segment)
    end

    Spacecraft->>Ground: EOF PDU<br/>(checksum, file size)

    Note over Spacecraft: Transaction complete<br/>(no acknowledgment)
    Note over Ground: Verify checksum<br/>Keep or discard file
```

**Key characteristics:**
- No acknowledgments (ACK, NAK, or FIN PDUs)
- No retransmissions or gap detection
- Sender completes immediately after sending EOF
- Receiver validates checksum and keeps/discards file independently

#### Class 2 TX Transaction (Acknowledged)

This diagram shows a Class 2 file transmission from spacecraft to ground with gap detection and retransmission. The scenario includes a missing File Data PDU that is detected and retransmitted via NAK.

```mermaid
sequenceDiagram
    participant G_ACK as Ground<br/>ACK Timer
    participant G_NACK as Ground<br/>NACK Timer
    participant Ground
    participant Spacecraft
    participant S_ACK as Spacecraft<br/>ACK Timer

    Ground->>Spacecraft: SendFile command<br/>(source file, destination file)

    Note over Spacecraft: Initialize transaction

    Spacecraft->>Ground: Metadata PDU<br/>(filename, size)

    Spacecraft->>Ground: File Data PDU (1)
    Spacecraft--xGround: File Data PDU (2) [LOST]
    Spacecraft->>Ground: File Data PDU (3)

    Spacecraft->>Ground: EOF PDU<br/>(checksum, file size)

    activate S_ACK
    Note over S_ACK: Armed on<br/>EOF send

    Ground->>Spacecraft: ACK(EOF)

    deactivate S_ACK
    Note over S_ACK: Cancelled on<br/>ACK(EOF) received

    Note over Ground: Gap detected<br/>(missing PDU (2))

    Ground->>Spacecraft: NAK<br/>(request PDU (2))

    activate G_NACK
    Note over G_NACK: Armed on<br/>NAK send

    Spacecraft->>Ground: File Data PDU (2) [RETRANSMIT]

    deactivate G_NACK
    Note over G_NACK: Cancelled on<br/>gap fill

    Note over Ground: All data received<br/>Verify checksum

    Ground->>Spacecraft: FIN PDU<br/>(delivery complete, file retained)
    Note over Ground: File saved and<br>ready for use

    activate G_ACK
    Note over G_ACK: Armed on<br/>FIN send

    Spacecraft->>Ground: ACK(FIN)
    Note over Spacecraft: Transaction complete

    deactivate G_ACK
    Note over G_ACK: Cancelled on<br/>ACK(FIN) received

    Note over Ground: Transaction complete
```

**Key characteristics:**
- Full acknowledgment and retransmission support
- EOF is acknowledged to confirm reception
- Ground detects missing data and sends NAK with gap information
- Spacecraft retransmits requested segments
- NAK processing during file data transmission:
  - NAKs received during file data transmission (before EOF is sent) are processed immediately
  - Requested gap segments are queued and retransmitted with priority over new file data
  - This allows gaps to be filled immediately upon detection, rather than waiting for EOF acknowledgment
- FIN PDU from receiver confirms final delivery status
- Timers ensure protocol progress and detect failures
  - Spacecraft ACK timer: Armed when EOF is sent with duration `ChannelConfig.ack_timer`, cancelled when ACK(EOF) or FIN is received. If the timer expires before receiving acknowledgment, the spacecraft retransmits EOF and rearms the timer. After `ChannelConfig.ack_limit` retries without acknowledgment, the transaction is abandoned with status `ACK_LIMIT_NO_EOF`
- Transaction completes only after FIN/ACK exchange

#### Class 2 RX Transaction (Acknowledged)

This diagram shows a Class 2 file reception at the spacecraft from ground with gap detection and retransmission. The scenario includes a missing File Data PDU that is detected and retransmitted via NAK.

```mermaid
sequenceDiagram
    participant G_ACK as Ground<br/>ACK Timer
    participant Ground
    participant Spacecraft
    participant S_NAK as Spacecraft<br/>NAK Timer
    participant S_ACK as Spacecraft<br/>ACK Timer

    Note over Ground: Initialize transaction

    Ground->>Spacecraft: Metadata PDU<br/>(filename, size)

    Ground--xSpacecraft: File Data PDU (1) [LOST]
    Ground->>Spacecraft: File Data PDU (2)
    Ground--xSpacecraft: File Data PDU (3) [LOST]
    Ground->>Spacecraft: File Data PDU (4)

    Ground->>Spacecraft: EOF PDU<br/>(checksum, file size)

    activate G_ACK
    Note over G_ACK: Armed on<br/>EOF send

    Spacecraft->>Ground: ACK(EOF)

    deactivate G_ACK
    Note over G_ACK: Cancelled on<br/>ACK(EOF) received

    Note over Spacecraft: Gaps detected<br/>(missing PDUs (1) and (3))

    Spacecraft->>Ground: NAK<br/>(request PDUs (1) and (3))

    activate S_NAK
    Note over S_NAK: Armed on<br/>NAK send

    Ground->>Spacecraft: File Data PDU (1) [RETRANSMIT]
    Ground->>Spacecraft: File Data PDU (3) [RETRANSMIT]

    deactivate S_NAK
    Note over S_NAK: Cancelled on<br/>gaps filled

    Note over Spacecraft: All data received<br/>Verify checksum

    Spacecraft->>Ground: FIN PDU<br/>(delivery complete, file retained)
    Note over Spacecraft: File saved and<br>ready for use

    activate S_ACK
    Note over S_ACK: Armed on<br/>FIN send

    Ground->>Spacecraft: ACK(FIN)
    Note over Ground: Transaction complete

    deactivate S_ACK
    Note over S_ACK: Cancelled on<br/>ACK(FIN) received

    Note over Spacecraft: Transaction complete
```

**Key characteristics:**
- Full acknowledgment and retransmission support
- EOF is acknowledged to confirm reception
- Spacecraft detects missing data and sends NAK with gap information
- Ground retransmits requested segments
- FIN PDU from receiver confirms final delivery status
- An EOF with a non-zero condition code (for example, the ground cancels the upload) is still acknowledged, and the spacecraft then sends a FIN (delivery code incomplete, file status discarded) and waits for ACK(FIN) like any other FIN. The FIN carries the transaction's condition code: the EOF's, unless an earlier error was already recorded for the transaction. "File status discarded" is only the value reported in the FIN: whether the partially received file is retained or removed is set by `ChannelConfig.rx_keep_incomplete` (see Received File Disposal). With `KEEP` (the default) it stays where it was being written, at `<tmp_dir>/<src_eid>:<seq_num>.tmp`: the destination is written only by a verified reception. With `DELETE` it is removed. If the sender never answers this FIN with ACK(FIN), it is handled like any other unacknowledged FIN: the FIN is retransmitted until the ACK limit, which emits `RxAckLimitReached` and counts an ACK-limit fault, unless the inactivity timer ends the transaction first
- Timers ensure protocol progress and detect failures
  - Spacecraft NAK timer: Armed when NAK is sent with duration `ChannelConfig.ack_timer`, cancelled when **all** requested data is received. If the timer expires before receiving retransmitted data, the spacecraft sends another NAK and rearms the timer. After `ChannelConfig.nack_limit` retries without data, the transaction is abandoned with status `NAK_LIMIT_REACHED`
  - Spacecraft ACK timer: Armed when FIN is sent with duration `ChannelConfig.ack_timer`, cancelled when ACK(FIN) is received. If the timer expires, the spacecraft retransmits FIN and rearms the timer. After `ChannelConfig.ack_limit` retries without ACK(FIN), the transaction is abandoned
- Transaction completes only after FIN/ACK exchange

## 6. Idiosyncrasies

Known violations, simplifications and assumptions relative to CCSDS 727.0-B-5. Code locations are relative to `Svc/Ccsds/CfdpManager/`.

| Kind | CCSDS 727.0-B-5 clause | Behavior | Code |
|---|---|---|---|
| Simplification | 4.1, 5.1 table 5-1 (CRC Flag) | The optional PDU CRC is not supported: PDUs are sent with the CRC flag clear, and a received PDU with the CRC flag set is rejected rather than CRC-checked. | `Types/PduHeader.cpp:27`, `Types/PduHeader.cpp:197` |
| Simplification | 5.1 table 5-1 (Large File flag) | Large (64-bit) file sizes are not supported in the default configuration (`FileSize` = `U32`): PDUs are sent with the Large File flag clear, and a received PDU with it set is rejected. | `Types/PduHeader.cpp:28`, `Types/PduHeader.cpp:198`, `default/config/CfdpCfg.fpp:47-56` |
| Violation | 4.2.2.4, 4.2.2.8, 4.2.3.2, 4.2.4.2 | The checksum type is not negotiated: the sender always declares the modular checksum (type 0), the receiver never reads the checksum type of the Metadata PDU and always verifies the modular checksum, the mandatory null checksum (type 15) is not implemented, and no Unsupported Checksum Type fault is raised. | `Engine.cpp:212`, `Types/MetadataPdu.hpp:82` (no caller) |
| Violation | 4.6.3.2.2, 4.6.3.3 | Transaction closure is not supported in unacknowledged mode: Class 1 Metadata PDUs are sent with Closure Requested clear, and the receiver never reads the flag, so a Class 1 receive never issues a Finished PDU. | `Engine.cpp:199`, `Types/MetadataPdu.hpp:85` (no caller), `TransactionRx.cpp:1045` (only `sendFin` call, Class 2) |
| Violation | 4.6.4.4.3, 4.6.5.2.2 | Prompt and Keep Alive PDUs are not supported: no Prompt or Keep Alive PDU type exists, and a received Prompt or Keep Alive directive has no handler and is dropped, so no NAK or Keep Alive PDU is issued in response to a Prompt. | `TransactionRx.cpp:143-146`, `TransactionRx.cpp:169-172`, `TransactionRx.cpp:1244-1248` |
| Simplification | 4.6.1.1.5, 4.6.1.1.6 | Record boundaries and segment metadata are not supported: PDUs are sent with Segmentation Control and the Segment Metadata flag clear, and a received File Data PDU with the Segment Metadata flag set is treated as a protocol error. | `Types/PduHeader.cpp:29-30`, `Engine.cpp:490-496` |
| Simplification | 4.6.1.1.3 c) | Metadata PDU options (Messages to User, fault handler overrides, flow label) are neither generated nor parsed. | `Types/MetadataPdu.cpp:94-167`, `Types/MetadataPdu.cpp:169-248` |
| Violation | 4.9.3 | Filestore requests are neither generated nor parsed; filestore requests in a received Metadata PDU are not executed, although their execution is mandatory. | `Types/MetadataPdu.cpp:94-167`, `Types/MetadataPdu.cpp:169-248` |

#### Assumptions

The design of `CfdpManager` assumes the following:

1. File transfers occur by exchanging CFDP Protocol Data Units (PDUs) as defined in CCSDS 727.0-B-5.

2. PDUs are transported in buffers provided by downstream components via the `bufferAllocate` port for transmission and received via the `dataIn` port from upstream components.

3. Multiple file transfers can occur simultaneously, managed across configurable channels with independent transaction pools.

4. Files are stored on non-volatile storage accessible via standard file I/O operations.

5. The `run1Hz` port is invoked periodically at 1 Hz to drive protocol timers and state machine execution.

6. For Class 2 transfers, the remote entity implements the CFDP protocol correctly and responds to PDUs according to the specification.

7. Every reception is staged in a temporary file under `ChannelConfig.tmp_dir` and moved to the destination named by the Metadata PDU only after its checksum is verified. Staging protects an existing destination file from a reception that fails; it is **not** a general mitigation for untrusted destination paths (see Security Considerations).

8. Port-initiated file transfers (via `fileIn`) use default configuration parameters (`FileInDefaultChannel`, `FileInDefaultDestEntityId`, `FileInDefaultClass`, `FileInDefaultKeep`, and `FileInDefaultPriority`).

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/CfdpManager/checks/index.html)
