# Svc::Ccsds::ClearTextDecryptor

## 1. Introduction

`Svc::Ccsds::ClearTextDecryptor` is a passive component.

> [!WARNING]
> **This component provides NO security.** It performs no authentication, no integrity
> checking, and no decryption. All data passes through unmodified. It is intended only
> for clear-mode operation (e.g. as the default decryptor in a standard subtopology) and
> for testing. Do not use it where confidentiality, integrity, or authenticity of the
> data link is required.

The `Svc::Ccsds::ClearTextDecryptor` component is a pass-through implementation of the `Svc.Ccsds.CcsdsSdlsDecrypt` interface. It is a pure pass-through in both dimensions: requests received on `decryptIn` are forwarded out `decryptOut` with the buffer and context unmodified (alongside an `SdlsStatus.SUCCESS` status), and buffer ownership returned on `decryptReturnIn` is passed upstream via `bufferReturnOut` for deallocation. No memory is allocated.

## 2. Requirements

| Name | Description | Validation |
|------|-------------|------------|
| SVC-CCSDS-CLEARTEXT-DECRYPTOR-001 | The ClearTextDecryptor shall accept an SA index, iv/data buffer, and frame context via the `Svc.Ccsds.CcsdsSdlsDecrypt` interface (guarded `decryptIn`). | Unit Test |
| SVC-CCSDS-CLEARTEXT-DECRYPTOR-002 | The ClearTextDecryptor shall perform no authentication and no decryption, passing the received buffer and context unmodified out `decryptOut`. | Unit Test |
| SVC-CCSDS-CLEARTEXT-DECRYPTOR-003 | The ClearTextDecryptor shall pass an `SdlsStatus.SUCCESS` status forward for every request. | Unit Test |
| SVC-CCSDS-CLEARTEXT-DECRYPTOR-004 | Upon receiving ownership of a buffer back on `decryptReturnIn`, the ClearTextDecryptor shall pass it upstream via `bufferReturnOut` for deallocation. | Unit Test |
| SVC-CCSDS-CLEARTEXT-DECRYPTOR-005 | The ClearTextDecryptor shall raise a throttled `NullCipherInUse` WARNING_HI event, carrying the SA index, for every frame it handles, so that the absence of security is visible in telemetry. | Unit Test |
| SVC-CCSDS-CLEARTEXT-DECRYPTOR-006 | The ClearTextDecryptor shall stand in for the receiving security function of the Space Data Link Security Protocol, CCSDS 355.0-B-2, as a clear mode (no cryptographic operation), subject to the deviations listed under Idiosyncrasies. | Inspection |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| [Space Data Link Security Protocol](https://ccsds.org/Pubs/355x0b2.pdf) | CCSDS 355.0-B-2 (Issue 2, July 2022) | Standard | Clear mode security association (§4.2.2.4 note) and the receiving interface it stands in for |

## 3. Design

### 3.1. Component Diagram

![Component Svc.Ccsds.ClearTextDecryptor](img/ClearTextDecryptor.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `decryptIn` | `guarded input` | `Svc.Ccsds.CcsdsSdlsEncryption` | Receives the SA index and iv/data buffer (from `CcsdsSdlsDecrypt` interface). | SVC-CCSDS-CLEARTEXT-DECRYPTOR-001, SVC-CCSDS-CLEARTEXT-DECRYPTOR-002, SVC-CCSDS-CLEARTEXT-DECRYPTOR-006 |
| `decryptOut` | `output` | `Svc.Ccsds.CcsdsSdlsData` | Sends the operation status and (unmodified) data downstream. | SVC-CCSDS-CLEARTEXT-DECRYPTOR-002, SVC-CCSDS-CLEARTEXT-DECRYPTOR-003, SVC-CCSDS-CLEARTEXT-DECRYPTOR-006 |
| `decryptReturnIn` | `sync input` | `Svc.ComDataWithContext` | Receives back ownership of buffers sent on `decryptOut`. | SVC-CCSDS-CLEARTEXT-DECRYPTOR-004 |
| `bufferReturnOut` | `output` | `Svc.ComDataWithContext` | Returns the incoming iv/data buffer for deallocation. | SVC-CCSDS-CLEARTEXT-DECRYPTOR-004 |
| `logOut` | `event` | `Fw.Log` | Emits the `NullCipherInUse` event. | SVC-CCSDS-CLEARTEXT-DECRYPTOR-005 |
| `logTextOut` | `text event` | `Fw.LogText` | Emits the text form of the `NullCipherInUse` event. | - |
| `timeCaller` | `time get` | `Fw.Time` | Gets the time tag for the `NullCipherInUse` event. | - |

### 3.3. State

This component holds no state.

### 3.4. Configuration and Setup

This component has no configuration constants and no setup function.

### 3.5. Port Handlers

- Receives an SA index, iv/data buffer, and frame context on the guarded `decryptIn` port; the SA index is ignored.
- Forwards the buffer and context unmodified out `decryptOut` alongside an `SdlsStatus.SUCCESS` status.
- Passes ownership returns received on `decryptReturnIn` upstream via `bufferReturnOut` (the forwarded buffer is the incoming buffer, as no allocation occurs).

## 4. Ground Interface

### 4.1. Commands

This component has no commands.

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

This component has no telemetry.

### 4.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `NullCipherInUse` | WARNING_HI (throttle 5) | Raised for every frame handled, carrying the SA index. Its presence in telemetry means a frame was accepted or emitted with no authentication and no decryption; a deployment requiring security must replace this component and must not leave any SA mapped to it. | SVC-CCSDS-CLEARTEXT-DECRYPTOR-005 |

## 5. Example Uses

The diagram below shows one frame passed through, followed by the buffer return.

```mermaid
sequenceDiagram
    participant Client as Decryption client
    participant Dec as Svc.Ccsds.ClearTextDecryptor
    participant Log as Event log
    Client->>Dec: decryptIn (SA index, buffer, context)
    Dec->>Log: event NullCipherInUse (SA index)
    Dec->>Client: decryptOut (SUCCESS, same buffer, same context)
    Client->>Dec: decryptReturnIn (buffer, context)
    Dec->>Client: bufferReturnOut (buffer, context)
```

## 6. Idiosyncrasies

Violations, simplifications and assumptions relative to CCSDS 355.0-B-2:

| Kind | CCSDS 355.0-B-2 | Observed | Code |
|---|---|---|---|
| Simplification | §4.2.2.4: every SA shall specify one of authentication, encryption or authenticated encryption. | No cryptographic function is performed and `SUCCESS` is always reported. | `Svc/Ccsds/ClearTextDecryptor/ClearTextDecryptor.cpp:25-32` |
| Assumption | §4.2.2.4 note: a clear mode SA keeps the Security Header and Trailer field lengths constant across configurations, and is not recommended in normal operation. | No Initialization Vector or MAC field is added or removed, so the frame layout differs from an AES-GCM SA; the component is the default in `ComCcsdsSdls`. | `Svc/Ccsds/ClearTextDecryptor/ClearTextDecryptor.cpp:31`, `Svc/Subtopologies/ComCcsdsSdls/ComCcsdsSdlsConfig/ComCcsdsSdlsConfig.fpp:16` |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

## See Also

- [`Svc/Ccsds/Interfaces/CcsdsSdlsDecrypt.fpp`](../../Interfaces/CcsdsSdlsDecrypt.fpp)
- [`Svc/Ccsds/SdlsSaRouter`](../../SdlsSaRouter/docs/sdd.md)

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/ClearTextDecryptor/checks/index.html)
