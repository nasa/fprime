# FileHandlingCfdp Subtopology — Software Design Document (SDD)

The **FileHandlingCfdp subtopology** packages CFDP-based file-transfer services and on-board file management commonly needed in F´ CCSDS deployments: CFDP file transfer (bidirectional reliable file delivery), on-board file management, and parameter management via filesystem. By providing these as a pre-wired subgraph, integration engineers avoid repetitive wiring and get a consistent, reusable baseline for CFDP operations.

## 1. Requirements

| ID                       | Description                                                                                                     | Validation |
| ------------------------ | --------------------------------------------------------------------------------------------------------------- | ---------- |
| SVC-FILEHANDLINGCFDP-001 | The subtopology shall provide **CFDP file transfer functionality** for reliable bidirectional file delivery.    | Inspection |
| SVC-FILEHANDLINGCFDP-002 | The subtopology shall provide **on-board file management functionality** (e.g., list, remove, hash, mkdir).     | Inspection |
| SVC-FILEHANDLINGCFDP-003 | The subtopology shall provide **parameter management** via the filesystem.                                      | Inspection |
| SVC-FILEHANDLINGCFDP-004 | The subtopology shall support **configurable instance properties** (IDs, queue sizes, stack sizes, priorities, CPU affinities). | Inspection |
| SVC-FILEHANDLINGCFDP-005 | The subtopology shall expose **rate-group connection points** for the CFDP manager component.                   | Inspection |


## 2. Design & Core Functions

### 2.1 Instance Summary

| Instance name  | Type (Svc)                 | Kind   | Purpose (core function)                                              |
| -------------- | -------------------------- | ------ | -------------------------------------------------------------------- |
| `cfdpManager`  | `Ccsds.Cfdp.CfdpManager`   | Active | CFDP protocol engine; handles reliable file transfer (TX/RX).        |
| `fileManager`  | `FileManager`              | Active | Local file operations (list, remove, hash, mkdir).                   |
| `prmDb`        | `PrmDb`                    | Active | Filesystem based parameter management.                               |

### 2.2 Configuration Hooks inside the Subtopology

* Uses **instance properties** (IDs, queue sizes, stack sizes, priorities, CPU affinities) defined in `FileHandlingCfdpConfig` for these static instances (see §4).
* **CfdpManager configuration**: The `cfdpManager` instance is configured with a memory allocator in the `configComponents` phase to allocate the internal CFDP engine. The `tearDownComponents` phase calls `cfdpManager.cleanup()` and `cfdpManager.deinit()`, which release the engine and the `fileIn` request queue before static destruction.
* **PrmDb configuration**: The `prmDb` instance is configured with a parameter file name (`PrmDb.dat`) and reads parameters during the `readParameters` phase.

### 2.3 Required Inputs for Operation

* **Rate Groups**: Connect a 1 Hz scheduler output to the `cfdpManagerRun1Hz` topology port to drive CFDP protocol timers and transaction processing.
* **Communication/Framing Stack**: Wire CFDP PDU ports between FileHandlingCfdp and your COM/framing subtopology (e.g., `ComCcsds`, `FprimeRouter`) to complete uplink/downlink paths for CFDP PDUs.
* **Buffer Management**: Connect buffer allocation/deallocation ports to downstream buffer managers (typically part of your COM subtopology).

> [!WARNING]
> **This subtopology is not configured to be secure by default.** For backwards compatibility, its
> `configComponents` phase configures the `prmDb` file-access sandbox to `"/"`, so `PRM_LOAD_FILE`
> may load from **any absolute path accessible to the process** via ground command. Deployments
> wishing restricted file security **must call `configureSandbox` again** from topology setup
> code (after the autocoded `configComponents` phase runs):
> `FileHandlingCfdp::prmDb.configureSandbox(<directory>)`, where the directory contains the store
> file set by `prmDb.configure(<file name>)` (which is **not** itself a sandbox). The
> `fileManager` command-path sandbox is likewise configured to `"/"`; restrict it with
> `FileHandlingCfdp::fileManager.configure(<directory>)`.
>
> CFDP file transfers via `cfdpManager` are not sandboxed
> by default: ground-commanded transactions may read any path accessible to the process, and
> received files are written wherever the incoming Metadata PDU says. Set the per-channel
> `cfdpManager.ChannelConfig[n].rx_dir` parameter to confine received files to a directory
> (see the CfdpManager SDD, *Security Considerations*).


### 2.4 Interface Ports

The subtopology exposes the following topology ports. An importing topology connects to them as `FileHandlingCfdp.Subtopology.<port>`. Framework connections (commands, events, telemetry, parameters, time, health) are still made by pattern or by naming the member instance, e.g. `param connections instance FileHandlingCfdp.prmDb`.

| Topology port                 | Instance port                  | Direction | Purpose                                                            |
| ----------------------------- | ------------------------------ | --------- | ------------------------------------------------------------------ |
| `cfdpManagerDataOut`          | `cfdpManager.dataOut`          | Output    | CFDP PDUs to the downlink path (one per CFDP channel).             |
| `cfdpManagerDataReturnIn`     | `cfdpManager.dataReturnIn`     | Input     | Return of buffers sent on `cfdpManagerDataOut`.                    |
| `cfdpManagerDataIn`           | `cfdpManager.dataIn`           | Input     | Uplinked CFDP PDUs (one per CFDP channel).                         |
| `cfdpManagerDataInReturn`     | `cfdpManager.dataInReturn`     | Output    | Return of buffers received on `cfdpManagerDataIn`.                 |
| `cfdpManagerBufferAllocate`   | `cfdpManager.bufferAllocate`   | Output    | Buffer allocation for outgoing PDUs.                               |
| `cfdpManagerBufferDeallocate` | `cfdpManager.bufferDeallocate` | Output    | Return of buffers obtained on `cfdpManagerBufferAllocate`.         |
| `cfdpManagerRun1Hz`           | `cfdpManager.run1Hz`           | Input     | 1 Hz schedule tick for CFDP timers and transaction processing.     |
| `cfdpManagerFileIn`           | `cfdpManager.fileIn`           | Input     | File send request from another component (e.g., `Svc.DpCatalog`).  |
| `cfdpManagerFileDoneOut`      | `cfdpManager.fileDoneOut`      | Output    | Completion notification for a `cfdpManagerFileIn` request.         |
| `fileManagerSchedIn`          | `fileManager.schedIn`          | Input     | Schedule tick for `fileManager`.                                   |

### 2.5 Differences from FileHandling Subtopology

The **FileHandlingCfdp** subtopology replaces the traditional `FileUplink` and `FileDownlink` components with the CFDP-based `CfdpManager` component:

* **CFDP Protocol**: Uses the CCSDS File Delivery Protocol (CFDP) for reliable, autonomous file transfer with automatic retry, gap detection, and acknowledgments.
* **Bidirectional Transfer**: Single component handles both uplink (ground → flight) and downlink (flight → ground) file transfers.
* **Class 1 & Class 2**: Supports both unacknowledged (Class 1) and acknowledged (Class 2) transfer modes.

### 2.6 Limitations

Focused on CFDP-based file transfer and on-board file ops only. It does **not** provide:
* General uplink/downlink routing for non-CFDP traffic
* Framing/deframing services (must be provided by separate framing subtopology)
* Generic command and data handling services (Commands, events, telemetry, etc.)

## 3. Usage

### 3.1 Example Usage

```fpp
topology Flight {
  instance FileHandlingCfdp.Subtopology

  param connections instance FileHandlingCfdp.prmDb

  # Schedule the CFDP manager at 1 Hz (required for protocol timers)
  connections RateGroups {
    rg.RateGroupMemberOut[0] -> FileHandlingCfdp.Subtopology.cfdpManagerRun1Hz
  }

  # Wire CFDP PDU data flow to/from communication stack
  connections ComCcsds_FileHandlingCfdp {
    # CFDP Downlink -> ComQueue (PDU egress, uses the FILE queue slot)
    FileHandlingCfdp.Subtopology.cfdpManagerDataOut[0] -> ComCcsds.Subtopology.bufferQueueIn[ComCcsds.Ports_ComBufferQueue.FILE]
    ComCcsds.Subtopology.bufferReturnOut[ComCcsds.Ports_ComBufferQueue.FILE] -> FileHandlingCfdp.Subtopology.cfdpManagerDataReturnIn[0]

    # FprimeRouter -> CFDP Uplink (PDU ingress)
    ComCcsds.Subtopology.fileUplinkOut -> FileHandlingCfdp.Subtopology.cfdpManagerDataIn[0]
    FileHandlingCfdp.Subtopology.cfdpManagerDataInReturn[0] -> ComCcsds.Subtopology.fileUplinkReturnIn

    # Buffer allocation for CFDP PDU construction (ComCcsds comms buffer pool)
    FileHandlingCfdp.Subtopology.cfdpManagerBufferAllocate[0] -> ComCcsds.Subtopology.commsBufferGetCallee
    FileHandlingCfdp.Subtopology.cfdpManagerBufferDeallocate[0] -> ComCcsds.Subtopology.commsBufferSendIn
  }
}
```

The connections above use the only buffer queue slot the stock `ComCcsds` subtopology provides (`Ports_ComBufferQueue.FILE`) plus the router file uplink ports and the comms buffer pool boundary. These are the same ports the non-CFDP `FileHandling` subtopology wires to (see the `ComCcsds_FileHandling` connections in `TestDeploymentsProject/Ref/Top/topology.fpp`). A deployment that imports both `FileHandling` and `FileHandlingCfdp` therefore needs more than a second buffer queue entry, which covers downlink only: the stock `ComCcsds` hands the `fileUplinkOut` stream to a single consumer, so uplink needs a distinct routing path. Both `FileUplink` and `cfdpManager.dataIn` expect the same `FW_PACKET_FILE` descriptor, so the packet type cannot separate them; a custom router must discriminate on something else, for example the Space Packet APID carried in the deframer's `ComCfg::FrameContext`, before fanning out to the standard file uplink and to `cfdpManager.dataIn`. Otherwise the deployment runs only one of the two subtopologies on the stock wiring.

The example wires `cfdpManager.bufferAllocate` into the shared `commsBufferManager`, which also serves `spacePacketFramer` and `frameAccumulator`. That is acceptable for a light CFDP workload, but note the budget: the stock pool holds 50 buffers (20 x 2048 plus 30 x 3000, see `ComCcsdsConfig.fpp`), while one channel can request up to `max_outgoing_pdus_per_cycle` buffers (default 64) per 1 Hz tick. Under a full-rate file downlink the CFDP channel can exhaust the pool and starve the framer and accumulator of buffers, and because the `Ports_ComBufferQueue.FILE` queue depth (100) exceeds the pool, ComQueue will not back-pressure first. For production use, either give CFDP its own `Svc.BufferManager` instance or size `max_outgoing_pdus_per_cycle` and the shared pool so the CFDP burst plus the framer and accumulator working set fits comfortably.

### 3.2 CFDP Configuration

The CFDP manager is configured at runtime via **parameters** defined in `CfdpCfg.fpp` (compile-time configuration) and component parameters (runtime configuration):

#### Compile-time Configuration (`CfdpCfg.fpp`)
* **Number of channels**: `Cfdp::NumChannels` - Number of independent CFDP communication channels (default: 2)
* **Number of transactions**: `Cfdp::NumTransactions` - Maximum concurrent CFDP transactions per channel
* **Maximum PDU size**: `Cfdp::MaxPduSize` - Maximum size of a single CFDP PDU in bytes
* **File path size**: `Cfdp::MaxFilePathSize` - Maximum length of file paths

#### Runtime Parameters (per channel)
* **Local Entity ID**: Unique identifier for this CFDP entity
* **ACK/NAK limits**: Maximum retry attempts for acknowledged transfers
* **Timers**: ACK timeout and inactivity timeout durations
* **Directories**: Temporary, failure, move, and receive (`rx_dir`) directories for file operations
* **Throttling**: Maximum outgoing PDUs per cycle for bandwidth control

See the [CfdpManager SDD](../../../Ccsds/CfdpManager/docs/sdd.md) for detailed configuration options.

## 4. Configuration

> Configure **only the instance properties** for the static instances owned by the subtopology. All knobs live under:
> `Svc/Subtopologies/FileHandlingCfdp/FileHandlingCfdpConfig/FileHandlingCfdpConfig.fpp`. The generated constants header for this module (e.g., `FppConstantsAc.hpp`) reflects these settings.
> The module is registered with `register_fprime_config`, so a project replaces `FileHandlingCfdpConfig.fpp` by listing its own copy under `CONFIGURATION_OVERRIDES` in a project configuration module.

### 4.1 Component properties (`FileHandlingCfdpConfig.fpp`)

* **Base ID** — Base identifier for the subtopology; component IDs are offset from this base.
* **Queue sizes** — Queue depths for `cfdpManager`, `fileManager`, `prmDb`.
* **Stack sizes** — Task stacks for active components.
* **Priorities** — RTOS priorities for the active/queued components.
* **CPU affinities** — Core pinning for active component tasks; defaults to `TASK_DEFAULT` (no pinning).
* **CFDP configuration** — `CfdpConfig.fileQueueDepth`, the depth of the `cfdpManager` `fileIn` request queue passed to `cfdpManager.configure()`.

> These knobs tailor runtime footprint and scheduling without modifying the subtopology wiring.

### 4.2 Memory Allocation

The `cfdpManager` component requires a memory allocator to be provided during configuration. The subtopology includes a `MallocAllocator` instance (`Allocation::memAllocator`) that is passed to `cfdpManager.configure()`, together with `CfdpConfig.fileQueueDepth`, in the `configComponents` phase. The allocator is used to dynamically allocate the CFDP engine structure.

---

## 5. Traceability Matrix

| Requirement ID           | Satisfied by                                   |
| ------------------------ | ---------------------------------------------- |
| SVC-FILEHANDLINGCFDP-001 | `cfdpManager` — `Svc.Ccsds.Cfdp.CfdpManager`   |
| SVC-FILEHANDLINGCFDP-002 | `fileManager` — `Svc.FileManager`              |
| SVC-FILEHANDLINGCFDP-003 | `prmDb` — `Svc.PrmDb`                          |
| SVC-FILEHANDLINGCFDP-004 | `FileHandlingCfdpConfig` (instance properties) |
| SVC-FILEHANDLINGCFDP-005 | `cfdpManagerRun1Hz` topology port              |
