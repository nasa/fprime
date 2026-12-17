# Svc::Ccsds::CcsdsSdlsFramer

## 1. Introduction

`Svc::Ccsds::CcsdsSdlsFramer` is a passive component. The `Svc::Ccsds::CcsdsSdlsFramer` component frames buffers into CCSDS SDLS (Space Data Link Security) frames. It is both a framer (implementing the `Svc.Framer` interface within a framing pipeline) and an encryption client (implementing `Svc.Ccsds.CcsdsSdlsEncryptClient` toward an encryption helper such as `Svc.Ccsds.SdlsSaRouter` or an encryptor component). It is the downlink mirror of [`Svc::Ccsds::CcsdsSdlsDeframer`](../../CcsdsSdlsDeframer/docs/sdd.md).

## 2. Requirements

| Name | Description | Rationale | Validation |
|---|---|---|---|
| SVC-CCSDS-SDLS-FRAMER-001 | The CcsdsSdlsFramer shall accept data with frame context via the `Svc.Framer` interface (`dataIn`). | Standard framing pipeline entry point. | Unit test |
| SVC-CCSDS-SDLS-FRAMER-002 | The CcsdsSdlsFramer shall determine the security association (SA) index from the frame context when set, otherwise from the `SA_INDEX` parameter, record it in the frame context, and pass the data, SA index, and context to the encryption helper via `encryptOut`. | The SA index selects the encryption path; upstream components may override the configured default. | Unit test |
| SVC-CCSDS-SDLS-FRAMER-003 | Upon receiving encrypted data on `encryptIn`, the CcsdsSdlsFramer shall allocate a frame buffer via `bufferAllocate`, prepend the 16-bit SA index to the encrypted data, return ownership of the encrypted buffer via `encryptReturnOut`, and pass the resulting SDLS frame downstream via `dataOut`. | The SA index must lead the frame so the receiving deframer can extract it; prepending requires a new allocation. | Unit test |
| SVC-CCSDS-SDLS-FRAMER-004 | Upon a non-SUCCESS status passed forward on `encryptIn`, the CcsdsSdlsFramer shall emit the `EncryptionFailed` WARNING_HI event subject to its throttle and return ownership of the accompanying buffer to the encryption subsystem via `encryptReturnOut`, and emit a ready-for-more com status on `comStatusOut`. | Encryption failures must be visible to the system, the buffer must not leak, and a ComQueue-driven downlink must not stall. | Unit test |
| SVC-CCSDS-SDLS-FRAMER-005 | The CcsdsSdlsFramer shall deallocate frame buffers received back on `dataReturnIn` via `bufferDeallocate`. | The framer allocated the frame buffer and must release it. | Unit test |
| SVC-CCSDS-SDLS-FRAMER-006 | The CcsdsSdlsFramer shall return original data buffers received back from the encryption helper (`bufferReturnIn`) upstream via `dataReturnOut`. | Original data buffers must return to their upstream allocator. | Unit test |
| SVC-CCSDS-SDLS-FRAMER-007 | The CcsdsSdlsFramer shall pass com status received on `comStatusIn` through to `comStatusOut` unmodified. | Ready signals must traverse the framing pipeline. | Unit test |
| SVC-CCSDS-SDLS-FRAMER-008 | Upon an invalid or undersized buffer allocation, the CcsdsSdlsFramer shall emit the `BufferAllocationFailed` WARNING_HI event subject to its throttle, deallocate the undersized buffer when valid, return the encrypted buffer via `encryptReturnOut`, and emit a ready-for-more com status on `comStatusOut`. | Allocation failures must be reported, no buffer may leak, and a ComQueue-driven downlink must not stall; invalid buffers need not be deallocated. | Unit test |
| SVC-CCSDS-SDLS-FRAMER-009 | Each failure event shall be limited to five emissions per 60-second throttle period per component instance; the period starts at the first emission and the quota is re-armed by the first emission request at or after the period elapses. Buffer returns and ready-for-more status shall continue while an event is suppressed. | Persistent failures must not flood the event stream or stall ownership returns, yet must remain observable while they persist. | Unit test |
| SVC-CCSDS-SDLS-FRAMER-010 | The CcsdsSdlsFramer shall place the Security Parameter Index at the start of the Security Header as specified by the Space Data Link Security Protocol, CCSDS 355.0-B-2, subject to the deviations listed under Idiosyncrasies. | States the standard and issue the component is written against. | Inspection |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| [Space Data Link Security Protocol](https://ccsds.org/Pubs/355x0b2.pdf) | CCSDS 355.0-B-2 (Issue 2, July 2022) | Standard | Position and width of the Security Parameter Index in the Security Header |

## 3. Design

### 3.1. Component Diagram

![Component Svc.Ccsds.CcsdsSdlsFramer](img/CcsdsSdlsFramer.svg)

Special ports: `timeCaller` (time get), `logTextOut` (text event), `logOut` (event), `cmdRegOut` (command registration), `cmdIn` (command receive), `cmdResponseOut` (command response), `prmGetOut` (parameter get), `prmSetOut` (parameter set).

### 3.2. Ports

The component is passive with no commands or telemetry. It composes two interfaces plus allocation ports:

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `dataIn` | `sync input` | `Svc.ComDataWithContext` | Receives data to frame (from `Svc.Framer`). | SVC-CCSDS-SDLS-FRAMER-001, SVC-CCSDS-SDLS-FRAMER-002 |
| `dataOut` | `output` | `Svc.ComDataWithContext` | Sends the SDLS frame downstream. | SVC-CCSDS-SDLS-FRAMER-003, SVC-CCSDS-SDLS-FRAMER-010 |
| `dataReturnOut` | `output` | `Svc.ComDataWithContext` | Returns data buffer ownership upstream. | SVC-CCSDS-SDLS-FRAMER-006 |
| `dataReturnIn` | `sync input` | `Svc.ComDataWithContext` | Receives back ownership of frames sent on `dataOut`. | SVC-CCSDS-SDLS-FRAMER-005 |
| `comStatusIn` | `sync input` | `Fw.SuccessCondition` | Receives downstream ready status. | SVC-CCSDS-SDLS-FRAMER-007 |
| `comStatusOut` | `output` | `Fw.SuccessCondition` | Passes ready status upstream. | SVC-CCSDS-SDLS-FRAMER-004, SVC-CCSDS-SDLS-FRAMER-007, SVC-CCSDS-SDLS-FRAMER-008, SVC-CCSDS-SDLS-FRAMER-009 |
| `encryptOut` | `output` | `Svc.Ccsds.CcsdsSdlsEncryption` | Sends the SA index and data to the encryption helper. | SVC-CCSDS-SDLS-FRAMER-002 |
| `encryptIn` | `sync input` | `Svc.Ccsds.CcsdsSdlsData` | Receives the operation status and encrypted data from the helper. | SVC-CCSDS-SDLS-FRAMER-003, SVC-CCSDS-SDLS-FRAMER-004, SVC-CCSDS-SDLS-FRAMER-008, SVC-CCSDS-SDLS-FRAMER-010 |
| `encryptReturnOut` | `output` | `Svc.ComDataWithContext` | Returns ownership of encrypted buffers to the helper. | SVC-CCSDS-SDLS-FRAMER-003, SVC-CCSDS-SDLS-FRAMER-004, SVC-CCSDS-SDLS-FRAMER-008, SVC-CCSDS-SDLS-FRAMER-009 |
| `bufferReturnIn` | `sync input` | `Svc.ComDataWithContext` | Receives back the data buffer sent on `encryptOut`. | SVC-CCSDS-SDLS-FRAMER-006 |
| `bufferAllocate` | `output` | `Fw.BufferGet` | Allocates the frame buffer for the SA prepend. | SVC-CCSDS-SDLS-FRAMER-003, SVC-CCSDS-SDLS-FRAMER-008 |
| `bufferDeallocate` | `output` | `Fw.BufferSend` | Deallocates frame buffers. | SVC-CCSDS-SDLS-FRAMER-005, SVC-CCSDS-SDLS-FRAMER-008 |
| `timeCaller` | `time get` | `Fw.Time` | Gets the time tag for events. | - |
| `logTextOut` | `text event` | `Fw.LogText` | Sends events as text. | - |
| `logOut` | `event` | `Fw.Log` | Sends the component events. | SVC-CCSDS-SDLS-FRAMER-004, SVC-CCSDS-SDLS-FRAMER-008, SVC-CCSDS-SDLS-FRAMER-009 |
| `cmdRegOut` | `command reg` | `Fw.CmdReg` | Registers the `SA_INDEX` parameter commands. | - |
| `cmdIn` | `command recv` | `Fw.Cmd` | Receives the `SA_INDEX` parameter commands. | - |
| `cmdResponseOut` | `command resp` | `Fw.CmdResponse` | Responds to the parameter commands. | - |
| `prmGetOut` | `param get` | `Fw.PrmGet` | Loads the `SA_INDEX` parameter. | SVC-CCSDS-SDLS-FRAMER-002 |
| `prmSetOut` | `param set` | `Fw.PrmSet` | Saves the `SA_INDEX` parameter. | SVC-CCSDS-SDLS-FRAMER-002 |

### 3.3. State

This component holds no state.

### 3.4. Configuration and Setup

The `SA_INDEX` parameter selects the default security association for downlink frames. Its default of 1 matches the `SdlsCfg.SaMap` default in `Svc.Ccsds.SdlsSaRouter`, which routes SA 1 to the `PLAINTEXT` port, so the shipped `ComCcsdsSdls` subtopology downlinks through the default encryptor with no deployment configuration. Changing this parameter without a matching router entry yields `UNKNOWN_SA` and a dropped frame.

Note that `Svc.Ccsds.SpacePacketFramer` does not set `saIndex` on the frame context, so on the standard downlink path this parameter supplies the SA index for every frame.

### 3.5. Port Handlers

Framing an SDLS frame proceeds as follows:

1. Determine the security association (SA) index: from the frame context when set, otherwise from the `SA_INDEX` parameter.
2. Record the SA index in the frame context and pass the data, SA index, and context to the encryption helper.
3. Check the status passed forward with the encrypted data; on failure raise an event and return the buffer.
4. Upon receiving successfully encrypted data back, allocate a frame buffer and prepend the 16-bit SA index.
5. Pass the SDLS frame downstream for further framing/transmission.

Buffer ownership follows the standard F Prime data-with-context return pattern: encrypted buffers are returned to the encryption helper via `encryptReturnOut` once copied into the frame, allocated frame buffers returned from downstream (`dataReturnIn`) are deallocated via `bufferDeallocate`, and original data buffers returned by the helper (`bufferReturnIn`) go back upstream via `dataReturnOut`. Com status (`comStatusIn`) passes through unmodified to `comStatusOut`; additionally, when a frame is dropped (encryption failure or buffer-allocation failure), the framer emits a ready-for-more com status on `comStatusOut` so a `ComQueue`-driven downlink does not stall.

## 4. Ground Interface

### 4.1. Commands

This component has no commands.

### 4.2. Parameters

| Parameter | Type | Default | Description | Requirements |
|---|---|---|---|---|
| `SA_INDEX` | `U16` | 1 | The SA index used when the incoming frame context does not specify one (context `saIndex` equal to its default value of 0xFFFF is treated as unset) | SVC-CCSDS-SDLS-FRAMER-002 |

### 4.3. Telemetry

This component has no telemetry.

### 4.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `EncryptionFailed` | WARNING_HI | Event raised when the encryption helper fails (carries the `SdlsStatus`) | SVC-CCSDS-SDLS-FRAMER-004, SVC-CCSDS-SDLS-FRAMER-009 |
| `BufferAllocationFailed` | WARNING_HI | Event raised when the allocated frame buffer is too small for the security association index and encrypted data (carries the requested size as `FwSizeType`) | SVC-CCSDS-SDLS-FRAMER-008, SVC-CCSDS-SDLS-FRAMER-009 |

Each event has an independent time-based throttle (`throttle 5 every { seconds = 60 }`): at most five emissions per 60-second period, measured with the component's time port from the first emission of the period. Once the quota is exhausted, further failures are suppressed until the period elapses; the next failure at or after that point is emitted and re-arms the quota, so a persistent failure keeps reporting at a bounded rate. Successful frames do not reset either quota. This component exposes no reset command.

## 5. Example Uses

Framing of one buffer, shown with an encryption helper that returns the data buffer when its encrypted buffer is returned (as `Svc.Ccsds.ClearTextEncryptor` does).

```mermaid
sequenceDiagram
    participant Up as Upstream
    participant Framer as CcsdsSdlsFramer
    participant Helper as Encryption helper
    participant Pool as Buffer allocator
    participant Down as Downstream
    Up->>Framer: dataIn(data, context)
    Framer->>Helper: encryptOut(saIndex, data, context)
    Helper->>Framer: encryptIn(status, encrypted, context)
    Framer->>Pool: bufferAllocate(size)
    Pool-->>Framer: frame buffer
    Framer->>Helper: encryptReturnOut(encrypted, context)
    Helper->>Framer: bufferReturnIn(data, context)
    Framer->>Up: dataReturnOut(data, context)
    Framer->>Down: dataOut(frame, context)
    Down->>Framer: dataReturnIn(frame, context)
    Framer->>Pool: bufferDeallocate(frame)
    Down->>Framer: comStatusIn(condition)
    Framer->>Up: comStatusOut(condition)
```

## 6. Idiosyncrasies

Violations, simplifications and assumptions relative to CCSDS 355.0-B-2:

| Kind | CCSDS 355.0-B-2 | Observed | Code |
|---|---|---|---|
| Violation | §4.2.3.2.1: the sender shall use the GVCID to determine the SA that applies to the frame. | The SA is taken from the frame context, else from the `SA_INDEX` parameter; the VCID is not consulted. | `Svc/Ccsds/CcsdsSdlsFramer/CcsdsSdlsFramer.cpp:46-52` |
| Assumption | §4.1.1.2.3, Table 6-1: SPI values 0 and 65535 are reserved; allowed values are 1-65534. | `SA_INDEX` and the context SA index are not range-checked, so 0 can be sent; 65535 in the context means "unset". | `Svc/Ccsds/CcsdsSdlsFramer/CcsdsSdlsFramer.cpp:46-58`, `Svc/Ccsds/CcsdsSdlsFramer/CcsdsSdlsFramer.fpp:13` |
| Simplification | §4.1.1.1.3: the Security Header is the SPI followed by optional Initialization Vector, Sequence Number and Pad Length fields. | Only the 16-bit SPI is written; the rest of the header and the trailer are whatever the encryption helper returned. | `Svc/Ccsds/CcsdsSdlsFramer/CcsdsSdlsFramer.cpp:98-100` |

## 7. Tests

Rule-based testing (STest) with rules covering both SA selection paths, both error paths, the encrypted-data framing path, the ownership return paths, and the comStatus pass-through; a 10000-step randomized scenario interleaves all rules. The error rules retain shadow counts across history clearing and verify buffer/status handling even when events are suppressed. Deterministic tests check independent quotas, interleaved successful frames, separate component instances, and re-arming of the quota once the throttle period has elapsed on the test time port. Requirements are traced with `REQUIREMENT()` macros in the test main.

## See Also

- [`Svc/Ccsds/Interfaces/CcsdsSdlsEncrypt.fpp`](../../Interfaces/CcsdsSdlsEncrypt.fpp)
- [`Svc/Ccsds/CcsdsSdlsDeframer`](../../CcsdsSdlsDeframer/docs/sdd.md)
- [`Svc/Ccsds/SdlsSaRouter`](../../SdlsSaRouter/docs/sdd.md)

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/CcsdsSdlsFramer/checks/index.html)
