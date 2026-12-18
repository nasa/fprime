# Svc::Ccsds::ClearTextEncryptor

## 1. Introduction

`Svc::Ccsds::ClearTextEncryptor` is a passive component.

> [!WARNING]
> **This component provides NO security.** It performs no authentication, no integrity
> protection, and no encryption. All data passes through unmodified. It is intended only
> for clear-mode operation (e.g. as the default encryptor in a standard subtopology) and
> for testing. Do not use it where confidentiality, integrity, or authenticity of the
> data link is required.

The `Svc::Ccsds::ClearTextEncryptor` component is a pass-through implementation of the `Svc.Ccsds.CcsdsSdlsEncrypt` interface. It is a pure pass-through in both dimensions: requests received on `encryptIn` are forwarded out `encryptOut` with the buffer and context unmodified (alongside an `SdlsStatus.SUCCESS` status), and buffer ownership returned on `encryptReturnIn` is passed upstream via `bufferReturnOut` for deallocation. No memory is allocated.

## 2. Requirements

| Name | Description | Validation |
|------|-------------|------------|
| SVC-CCSDS-CLEARTEXT-ENCRYPTOR-001 | The ClearTextEncryptor shall accept an SA index, iv/data buffer, and frame context via the `Svc.Ccsds.CcsdsSdlsEncrypt` interface (guarded `encryptIn`). | Unit Test |
| SVC-CCSDS-CLEARTEXT-ENCRYPTOR-002 | The ClearTextEncryptor shall perform no authentication and no encryption, passing the received buffer and context unmodified out `encryptOut`. | Unit Test |
| SVC-CCSDS-CLEARTEXT-ENCRYPTOR-003 | The ClearTextEncryptor shall pass an `SdlsStatus.SUCCESS` status forward for every request. | Unit Test |
| SVC-CCSDS-CLEARTEXT-ENCRYPTOR-004 | Upon receiving ownership of a buffer back on `encryptReturnIn`, the ClearTextEncryptor shall pass it upstream via `bufferReturnOut` for deallocation. | Unit Test |
| SVC-CCSDS-CLEARTEXT-ENCRYPTOR-005 | The ClearTextEncryptor shall raise a throttled `NullCipherInUse` WARNING_HI event, carrying the SA index, for every frame it handles, so that the absence of security is visible in telemetry. | Unit Test |
| SVC-CCSDS-CLEARTEXT-ENCRYPTOR-006 | The ClearTextEncryptor shall stand in for the sending security function of the Space Data Link Security Protocol, CCSDS 355.0-B-2, as a clear mode (no cryptographic operation), subject to the deviations listed under Idiosyncrasies. | Inspection |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| [Space Data Link Security Protocol](https://ccsds.org/Pubs/355x0b2.pdf) | CCSDS 355.0-B-2 (Issue 2, July 2022) | Standard | Clear mode security association (§4.2.2.4 note) and the sending interface it stands in for |

## 3. Design

### 3.1. Component Diagram

![Component Svc.Ccsds.ClearTextEncryptor](img/ClearTextEncryptor.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `encryptIn` | `guarded input` | `Svc.Ccsds.CcsdsSdlsEncryption` | Receives the SA index and iv/data buffer (from `CcsdsSdlsEncrypt` interface). | SVC-CCSDS-CLEARTEXT-ENCRYPTOR-001, SVC-CCSDS-CLEARTEXT-ENCRYPTOR-002, SVC-CCSDS-CLEARTEXT-ENCRYPTOR-006 |
| `encryptOut` | `output` | `Svc.Ccsds.CcsdsSdlsData` | Sends the operation status and (unmodified) data downstream. | SVC-CCSDS-CLEARTEXT-ENCRYPTOR-002, SVC-CCSDS-CLEARTEXT-ENCRYPTOR-003, SVC-CCSDS-CLEARTEXT-ENCRYPTOR-006 |
| `encryptReturnIn` | `sync input` | `Svc.ComDataWithContext` | Receives back ownership of buffers sent on `encryptOut`. | SVC-CCSDS-CLEARTEXT-ENCRYPTOR-004 |
| `bufferReturnOut` | `output` | `Svc.ComDataWithContext` | Returns the incoming iv/data buffer for deallocation. | SVC-CCSDS-CLEARTEXT-ENCRYPTOR-004 |
| `logOut` | `event` | `Fw.Log` | Emits events. | SVC-CCSDS-CLEARTEXT-ENCRYPTOR-005 |
| `logTextOut` | `text event` | `Fw.LogText` | Emits text events. | - |
| `timeCaller` | `time get` | `Fw.Time` | Gets time for event time tags. | - |

### 3.3. State

This component holds no state.

### 3.4. Configuration and Setup

This component has no configuration constants and no setup function.

### 3.5. Port Handlers

- Receives an SA index, iv/data buffer, and frame context on the guarded `encryptIn` port; the SA index is ignored.
- Forwards the buffer and context unmodified out `encryptOut` alongside an `SdlsStatus.SUCCESS` status.
- Passes ownership returns received on `encryptReturnIn` upstream via `bufferReturnOut` (the forwarded buffer is the incoming buffer, as no allocation occurs).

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
| `NullCipherInUse` | WARNING_HI (throttle 5) | Raised for every frame handled, carrying the SA index. Its presence in telemetry means a frame was accepted or emitted with no authentication and no encryption; a deployment requiring security must replace this component and must not leave any SA mapped to it. | SVC-CCSDS-CLEARTEXT-ENCRYPTOR-005 |

## 5. Example Uses

The following sequence diagram shows one frame passing through the component, where the client is typically `Svc.Ccsds.CcsdsSdlsFramer`:

```mermaid
sequenceDiagram
    participant F as Svc.Ccsds.CcsdsSdlsFramer
    participant E as Svc.Ccsds.ClearTextEncryptor
    participant L as Svc.EventManager
    F->>E: encryptIn (securityAssociationIndex, data, context)
    E->>L: logOut (NullCipherInUse)
    E->>F: encryptOut (SUCCESS, data, context)
    F->>E: encryptReturnIn (data, context)
    E->>F: bufferReturnOut (data, context)
```

## 6. Idiosyncrasies

Violations, simplifications and assumptions relative to CCSDS 355.0-B-2:

| Kind | CCSDS 355.0-B-2 | Observed | Code |
|---|---|---|---|
| Simplification | §4.2.2.4: every SA shall specify one of authentication, encryption or authenticated encryption. | No cryptographic function is performed and `SUCCESS` is always reported. | `Svc/Ccsds/ClearTextEncryptor/ClearTextEncryptor.cpp:25-32` |
| Assumption | §4.2.2.4 note: a clear mode SA keeps the Security Header and Trailer field lengths constant across configurations, and is not recommended in normal operation. | No Initialization Vector or MAC field is added or removed, so the frame layout differs from an AES-GCM SA; the component is the default in `ComCcsdsSdls`. | `Svc/Ccsds/ClearTextEncryptor/ClearTextEncryptor.cpp:31`, `Svc/Subtopologies/ComCcsdsSdls/ComCcsdsSdlsConfig/ComCcsdsSdlsConfig.fpp:25` |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

## See Also

- [`Svc/Ccsds/Interfaces/CcsdsSdlsEncrypt.fpp`](../../Interfaces/CcsdsSdlsEncrypt.fpp)
- [`Svc/Ccsds/ClearTextDecryptor`](../../ClearTextDecryptor/docs/sdd.md)

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/ClearTextEncryptor/checks/index.html)
