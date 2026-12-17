# Svc::Ccsds::AesGcmDecryptor

## 1. Introduction

`Svc::Ccsds::AesGcmDecryptor` is a passive component. The `Svc::Ccsds::AesGcmDecryptor` component decrypts and authenticates uplink data under AES-256-GCM, per CCSDS. It implements `Svc.Ccsds.CcsdsSdlsDecrypt` toward a decryption client (typically [`Svc::Ccsds::CcsdsSdlsDeframer`](../../CcsdsSdlsDeframer/docs/sdd.md) via [`Svc::Ccsds::SdlsSaRouter`](../../SdlsSaRouter/docs/sdd.md)) and `Svc.Ccsds.SdlsKeyInterfaceClient` toward a key supplier such as [`Svc::Ccsds::SdlsFileKeyManager`](../../SdlsFileKeyManager/docs/sdd.md). It is the security-providing alternative to [`Svc::Ccsds::ClearTextDecryptor`](../../ClearTextDecryptor/docs/sdd.md), and the uplink mirror of [`Svc::Ccsds::AesGcmEncryptor`](../../AesGcmEncryptor/docs/sdd.md).

## 2. Requirements

| Name | Description | Rationale | Validation |
|---|---|---|---|
| SVC-CCSDS-AES-DECRYPTOR-001 | On a successful request, the AesGcmDecryptor shall decrypt the buffer in place and emit the plaintext on `decryptOut` with status `SUCCESS`. | Plaintext is never longer than ciphertext, so no second buffer is needed. | Unit Test |
| SVC-CCSDS-AES-DECRYPTOR-002 | The AesGcmDecryptor shall authenticate, as AES-GCM AAD, the masked TC primary header carrying the virtual channel ID together with the SA index, and reject a frame authenticated for any other VC or SA. | CCSDS 355.0-B-2 binds a frame to its VC and SA. | Unit Test |
| SVC-CCSDS-AES-DECRYPTOR-003 | The AesGcmDecryptor shall return `MAC_VERIFICATION_FAILURE`, distinct from `DECRYPTION_FAILURE`, when the IV, ciphertext, or MAC has been modified or the frame was not built for this SA and VC, and shall remain able to decrypt subsequent frames. | CCSDS 355.0-B-2 sect. 3.3.3.2 requires an authentication verdict distinguishable from a processing error; the two call for different ground responses. | Unit Test |
| SVC-CCSDS-AES-DECRYPTOR-004 | The AesGcmDecryptor shall return `DECRYPTION_FAILURE`, without requesting a key, for a buffer too short to hold an IV and a MAC. | An uplink buffer is attacker-influenced and must be bounded before use; the ciphertext length is handed to OpenSSL as an `int`. | Unit Test |
| SVC-CCSDS-AES-DECRYPTOR-005 | The AesGcmDecryptor shall return `KEY_ERROR` when the key manager reports failure or supplies a key that is not AES-256 sized. | A wrong-sized key would otherwise decrypt under unintended material. | Unit Test |
| SVC-CCSDS-AES-DECRYPTOR-006 | The buffer emitted on `decryptOut` shall retain the allocation context and original allocation pointer of the buffer received on `decryptIn`. | `Svc.BufferManager` deallocates by context and asserts the data pointer lies within the slot it issued. | Unit Test |
| SVC-CCSDS-AES-DECRYPTOR-007 | A buffer received on `decryptReturnIn` shall be returned on `bufferReturnOut`. | Every buffer emitted is the one that arrived. | Unit Test |
| SVC-CCSDS-AES-DECRYPTOR-008 | The AesGcmDecryptor shall perform the authenticated-encryption receiving procedure of the Space Data Link Security Protocol, CCSDS 355.0-B-2, on TC frame data, subject to the deviations listed under Idiosyncrasies. | States the standard and issue the component is written against. | Inspection |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| [Space Data Link Security Protocol](https://ccsds.org/Pubs/355x0b2.pdf) | CCSDS 355.0-B-2 (Issue 2, July 2022) | Standard | Security Header and Trailer layout, authentication mask, receiving procedure and verification status codes |

## 3. Design

### 3.1. Component Diagram

![Component Svc.Ccsds.AesGcmDecryptor](img/AesGcmDecryptor.svg)

### 3.2. Ports

The component is passive with no commands, telemetry, or parameters, and allocates no memory after construction. It composes two interfaces:

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `decryptIn` | `guarded input` | `Svc.Ccsds.CcsdsSdlsEncryption` | Receives the SA index and ciphertext buffer to decrypt. | SVC-CCSDS-AES-DECRYPTOR-001, SVC-CCSDS-AES-DECRYPTOR-002, SVC-CCSDS-AES-DECRYPTOR-003, SVC-CCSDS-AES-DECRYPTOR-004, SVC-CCSDS-AES-DECRYPTOR-005, SVC-CCSDS-AES-DECRYPTOR-006, SVC-CCSDS-AES-DECRYPTOR-008 |
| `decryptOut` | `output` | `Svc.Ccsds.CcsdsSdlsData` | Sends the operation status and decrypted data upstream. | SVC-CCSDS-AES-DECRYPTOR-001, SVC-CCSDS-AES-DECRYPTOR-002, SVC-CCSDS-AES-DECRYPTOR-003, SVC-CCSDS-AES-DECRYPTOR-004, SVC-CCSDS-AES-DECRYPTOR-005, SVC-CCSDS-AES-DECRYPTOR-006, SVC-CCSDS-AES-DECRYPTOR-008 |
| `decryptReturnIn` | `sync input` | `Svc.ComDataWithContext` | Receives back ownership of buffers sent on `decryptOut`. | SVC-CCSDS-AES-DECRYPTOR-007 |
| `bufferReturnOut` | `output` | `Svc.ComDataWithContext` | Returns the incoming buffer for deallocation. | SVC-CCSDS-AES-DECRYPTOR-007 |
| `keyGet` | `output` | `Svc.Ccsds.SdlsKey` | Requests the AES-256 key bound to the frame's security association. | SVC-CCSDS-AES-DECRYPTOR-005 |
| `timeCaller` | `time get` | `Fw.Time` | Time get port; the implementation never calls it. | - |

The component emits no events: every outcome, including a failed authentication, is reported as an `SdlsStatus` on `decryptOut`.

### 3.3. State

State is held in the member variables declared in [`AesGcmDecryptor.hpp`](../AesGcmDecryptor.hpp).

### 3.4. Configuration and Setup

Compile time: none.

Runtime: none. The constructor builds the `EVP_CIPHER_CTX` every frame reuses, which is what keeps `decryptIn` free of dynamic allocation, and the authenticated virtual channel arrives per frame on the frame context. The [`Svc/Ccsds/AesGcmEncryptor`](../../AesGcmEncryptor/docs/sdd.md) downlink path is built the same way.

A key source must be connected to `keyGet` and made ready before the first frame arrives; the component requests a key per frame and reports `KEY_ERROR` if none is available. The in-tree `Svc.Ccsds.SdlsFileKeyManager` needs `configure(path, keySize)` during topology setup.

### 3.5. Port Handlers

Decrypting a frame proceeds as follows:

1. Receive an SA index, ciphertext buffer (`IV (12) | ciphertext | MAC (16)`), and frame context on `decryptIn`.
2. Reject a buffer too short to hold an IV and a MAC with `DECRYPTION_FAILURE` — before requesting a key, since the uplink is attacker-influenced.
3. Request the AES-256 key for the frame's security association via `keyGet`; on failure or a wrong-sized key, report `KEY_ERROR`.
4. Decrypt in place, authenticating the SA index and virtual channel as AES-GCM additional authenticated data (AAD).
5. On a failed MAC check, report `MAC_VERIFICATION_FAILURE`, distinct from `DECRYPTION_FAILURE`; the component remains able to decrypt subsequent frames.
6. On success, narrow the buffer to the plaintext and emit it on `decryptOut` with status `SUCCESS`.

Decryption is in place, so the emitted buffer is the one received, advanced past the IV and narrowed to the plaintext length; `Fw::Buffer` keeps its allocation context independently of the data pointer, so it remains deallocatable by the issuing `Svc.BufferManager`. Buffers returned on `decryptReturnIn` are passed upstream via `bufferReturnOut` unconditionally, since every buffer emitted is the one that arrived.

The AAD is built by `Svc::Ccsds::Utils::SdlsTcAuthMask`, whose layout matches the ground segment's independent implementation of the same contract. The virtual channel comes from the frame context: `Svc::Ccsds::TcDeframer` reads it from the TC primary header and sets it on the context before stripping that header, so it is still available by decryption time.

### 3.6. Security Considerations

What this component provides: confidentiality, integrity, and authentication of the frame body, bound to the SA index and the virtual channel. A frame modified in flight, built under a different key, or presented on a different virtual channel or SA fails the MAC check.

What it does not provide, and which an operator must plan for:

- **No anti-replay.** The IV is chosen by the sender and is not checked against anything, and no sequence number is tracked per SA. A previously valid TC frame captured off the link and re-injected later passes the MAC check and reaches the command path unchanged. SDLS anti-replay (CCSDS 355.0-B-2 §4.1.3) relies on an Anti-Replay Sequence Number in the security header, which this implementation does not carry. Missions exposed to a recording adversary need replay protection above this layer — a command counter, a time-bounded authorization window, or an idempotent command set.
- **No key rotation.** The key is fetched per frame from the connected key source, so rotation is that component's responsibility. The in-tree `Svc.Ccsds.SdlsFileKeyManager` serves one static key for the life of the process.

## 4. Ground Interface

### 4.1. Commands

This component has no commands.

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

This component has no telemetry.

### 4.4. Events

This component has no events.

## 5. Example Uses

The diagram below shows one frame decrypted successfully, followed by the buffer return.

```mermaid
sequenceDiagram
    participant Client as Decryption client
    participant Dec as Svc.Ccsds.AesGcmDecryptor
    participant Key as Key source
    Client->>Dec: decryptIn (SA index, IV + ciphertext + MAC, context)
    Note over Dec: Check size holds an IV and a MAC
    Dec->>Key: keyGet (SA index, key buffer)
    Key-->>Dec: SdlsStatus and key
    Note over Dec: Decrypt in place and verify the MAC
    Dec->>Client: decryptOut (SUCCESS, plaintext, context)
    Client->>Dec: decryptReturnIn (buffer, context)
    Dec->>Client: bufferReturnOut (buffer, context)
```

## 6. Idiosyncrasies

Violations, simplifications and assumptions relative to CCSDS 355.0-B-2:

| Kind | CCSDS 355.0-B-2 | Observed | Code |
|---|---|---|---|
| Violation | §4.2.4.4 f)–j): the receiver shall compare a received anti-replay sequence number against a managed value and window, and discard replayed frames. | No sequence number is extracted or stored; a replayed frame passes. | `Svc/Ccsds/AesGcmDecryptor/AesGcmDecryptor.cpp:79-120` |
| Violation | §3.3.3.2: the status codes shall at a minimum include anti-replay sequence number failure and padding error. | `SdlsStatus` has neither code. | `Svc/Ccsds/Types/Types.fpp:24-32` |
| Violation | §4.2.4.3 a): the receiver shall verify that the SA referenced by the SPI is associated with the frame's Global Virtual Channel. | The VCID authenticated is the one carried by the received frame; no SA-to-VC association is held or checked. | `Svc/Ccsds/AesGcmDecryptor/AesGcmDecryptor.cpp:86-88` |
| Simplification | §4.2.2.5, §4.2.2.8, Table 6-1: algorithm, IV length, MAC length and authentication mask are managed parameters of each SA. | AES-256-GCM, a 12-octet IV, a 16-octet MAC and one mask are compile-time constants for every SA. | `Svc/Ccsds/AesGcmDecryptor/AesGcmDecryptor.cpp:21-25`, `Svc/Ccsds/Utils/SdlsAuthMask.hpp:24-43` |
| Assumption | §4.2.2.6.2 f): the mask bits of the TC Segment Header shall be all ones. | The AAD assumes no Segment Header; a link using one fails authentication. | `Svc/Ccsds/Utils/SdlsAuthMask.hpp:23-28` |
| Simplification | §5.1–§5.4: the protocol applies to TM, TC, AOS and USLP frames. | Only the TC primary header layout is authenticated. | `Svc/Ccsds/AesGcmDecryptor/AesGcmDecryptor.cpp:88` |

## 7. Tests

Direct tests covering in-place decryption and its allocation context, the short-buffer shape-check rejection, both key-error paths, and the buffer return path. Authentication is exercised by tampering with the IV, ciphertext, and MAC in turn, and by presenting frames built for another VC and another SA, with a following good frame confirming the shared cipher context survives a rejection. The AAD and a known-answer frame are checked against an independently built reference rather than assumed self-consistent. Requirements are traced with `REQUIREMENT()` macros in the test main.

## See Also

- [`Svc/Ccsds/Interfaces/CcsdsSdlsDecrypt.fpp`](../../Interfaces/CcsdsSdlsDecrypt.fpp)
- [`Svc/Ccsds/Interfaces/SdlsKey.fpp`](../../Interfaces/SdlsKey.fpp)
- [`Svc/Ccsds/AesGcmEncryptor`](../../AesGcmEncryptor/docs/sdd.md)
- [`Svc/Ccsds/CcsdsSdlsDeframer`](../../CcsdsSdlsDeframer/docs/sdd.md)
- [`Svc/Ccsds/SdlsSaRouter`](../../SdlsSaRouter/docs/sdd.md)

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AesGcmDecryptor/checks/index.html)
