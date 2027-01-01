# Svc::Ccsds::AosDeframer

## 1. Introduction

`Svc::Ccsds::AosDeframer` is a passive component. The `Svc::Ccsds::AosDeframer` is an implementation of the [DeframerInterface](../../../Interfaces/docs/sdd.md) for the CCSDS [AOS Space Data Link Protocol](https://ccsds.org/wp-content/uploads/gravity_forms/5-448e85c647331d9cbaf66c096458bdd5/2026/07/732x0b5ec1.pdf).

It receives fixed-size AOS transfer frames on its input and extracts the packets contained in the frame data zone (M_PDU), emitting each complete packet on its output port. Please refer to the CCSDS [AOS specification (CCSDS 732.0-B-5)](https://ccsds.org/wp-content/uploads/gravity_forms/5-448e85c647331d9cbaf66c096458bdd5/2026/07/732x0b5ec1.pdf) for details on the frame format and protocol.

The `Svc::Ccsds::AosDeframer` is designed to work in the common F Prime uplink stack, receiving frame data from an upstream [`Svc::FrameAccumulator`](../../../FrameAccumulator/docs/sdd.md) or communications adapter and passing extracted packets downstream, commonly to a [`Svc::Ccsds::SpacePacketDeframer`](../../SpacePacketDeframer/docs/sdd.md) or a router. It is the receive-side counterpart of the [`Svc::Ccsds::AosFramer`](../../AosFramer/docs/sdd.md).

## 2. Requirements

| Name | Description | Validation |
|---|---|---|
| SVC-CCSDS-AOS-DEFRAMER-001 | The AosDeframer shall accept AOS transfer frames with frame context via the `Svc.Deframer` interface (guarded `dataIn`). | Unit Test |
| SVC-CCSDS-AOS-DEFRAMER-002 | The AosDeframer shall return ownership of every buffer received on `dataIn` via `dataReturnOut`, whether or not the frame was accepted. | Unit Test |
| SVC-CCSDS-AOS-DEFRAMER-003 | The AosDeframer shall drop a frame shorter than the configured fixed frame size, emit `InvalidFrameLength` and notify `AOS_INVALID_LENGTH` on `errorNotify`. | Unit Test |
| SVC-CCSDS-AOS-DEFRAMER-004 | When the FECF is enabled, the AosDeframer shall drop a frame whose CRC does not match, emit `InvalidFecf`, notify `AOS_INVALID_CRC` and increment the `CrcErrorCount` channel. | Unit Test |
| SVC-CCSDS-AOS-DEFRAMER-005 | The AosDeframer shall drop a frame whose Transfer Frame Version Number is not AOS, emit `InvalidTfvn` and notify `AOS_INVALID_VERSION`. | Unit Test |
| SVC-CCSDS-AOS-DEFRAMER-006 | The AosDeframer shall drop a frame whose spacecraft ID differs from the configured one, emit `InvalidSpacecraftId` and notify `AOS_INVALID_SCID`. | Unit Test |
| SVC-CCSDS-AOS-DEFRAMER-007 | The AosDeframer shall drop a frame whose virtual channel ID differs from the configured one, emit `InvalidVcId` and notify `AOS_INVALID_VCID`. | Unit Test |
| SVC-CCSDS-AOS-DEFRAMER-008 | On a discontinuity in the virtual channel frame count, the AosDeframer shall emit `VcFrameCountGap`, notify `AOS_VC_FRAME_COUNT_GAP` and abandon any partially received packet. | Unit Test |
| SVC-CCSDS-AOS-DEFRAMER-009 | The AosDeframer shall extract each Space Packet and Encapsulation Packet in the M_PDU data zone whose packet version number is enabled, copy it into a buffer obtained on `allocate` and emit it on `dataOut`. | Unit Test |
| SVC-CCSDS-AOS-DEFRAMER-010 | The AosDeframer shall reassemble a packet that spans several frames and emit it on `dataOut` once complete. | Unit Test |
| SVC-CCSDS-AOS-DEFRAMER-011 | The AosDeframer shall emit `IdleFrame` and extract no packet from a frame whose First Header Pointer marks idle data only. | Unit Test |
| SVC-CCSDS-AOS-DEFRAMER-012 | The AosDeframer shall emit `DisabledPvn` and stop extracting from the frame on a packet whose version number is not enabled. | Unit Test |
| SVC-CCSDS-AOS-DEFRAMER-013 | The AosDeframer shall emit `SpanningPacketAllocFailed` and drop the packet when `allocate` returns no buffer or a buffer smaller than the packet. | Unit Test |
| SVC-CCSDS-AOS-DEFRAMER-014 | The AosDeframer shall emit `InvalidFhp`, notify `AOS_INVALID_LENGTH` on `errorNotify`, abandon any partially received packet and extract no packet from a frame whose First Header Pointer is not inside the data zone. | Unit Test (event), Inspection (notification) |
| SVC-CCSDS-AOS-DEFRAMER-015 | The AosDeframer shall pass every buffer received on `dataReturnIn` to `deallocate`. | Unit Test |
| SVC-CCSDS-AOS-DEFRAMER-016 | The AosDeframer shall report the `LatestVcFrameCount`, `FramesProcessed` and `PacketsExtracted` channels. | Unit Test |
| SVC-CCSDS-AOS-DEFRAMER-017 | The AosDeframer shall not emit an idle packet (Space Packet with the idle APID, or Encapsulation Packet with the idle protocol ID) and shall stop extracting from the frame when it meets one. | Unit Test |
| SVC-CCSDS-AOS-DEFRAMER-018 | When a packet whose buffer is already allocated is abandoned before completion (frame count gap, a First Header Pointer that starts a new packet first, or an invalid First Header Pointer), the AosDeframer shall emit `SpanningPacketAbandoned` and pass the buffer to `deallocate`. | Unit Test |
| SVC-CCSDS-AOS-DEFRAMER-019 | When the FECF is disabled by `configure()`, the AosDeframer shall not check a CRC and shall treat the data zone as extending to the end of the frame. | Unit Test |
| SVC-CCSDS-AOS-DEFRAMER-020 | The AosDeframer shall deframe AOS Transfer Frames per CCSDS 732.0-B-5 (AOS Space Data Link Protocol) and delimit the packets they carry per CCSDS 133.0-B-2 (Space Packet Protocol) and CCSDS 133.1-B-3 (Encapsulation Packet Protocol), subject to the deviations listed under Idiosyncrasies. | Inspection |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| [AOS Space Data Link Protocol](https://ccsds.org/wp-content/uploads/gravity_forms/5-448e85c647331d9cbaf66c096458bdd5/2026/07/732x0b5ec1.pdf) | CCSDS 732.0-B-5 (October 2025) | Standard | AOS Transfer Frame and M_PDU format, receiving-end procedures (Section 4) |
| [Space Packet Protocol](https://ccsds.org/Pubs/133x0b2e2.pdf) | CCSDS 133.0-B-2 (June 2020) | Standard | Space Packet Primary Header used to delimit packets (Section 4.1.3) |
| [Encapsulation Packet Protocol](https://ccsds.org/Pubs/133x1b3e1.pdf) | CCSDS 133.1-B-3 (May 2020) | Standard | Encapsulation Packet Header used to delimit packets (Section 4.1.2) |

## 3. Design

### 3.1. Component Diagram

![Component Svc.Ccsds.AosDeframer](img/AosDeframer.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `dataIn` | `guarded input` | `Svc.ComDataWithContext` | Receives framed AOS data (VC_RECEIVE.indication, Section 3.4.3.2) | SVC-CCSDS-AOS-DEFRAMER-001, SVC-CCSDS-AOS-DEFRAMER-002, SVC-CCSDS-AOS-DEFRAMER-020 |
| `dataOut` | `output` | `Svc.ComDataWithContext` | Outputs extracted packets with context | SVC-CCSDS-AOS-DEFRAMER-009, SVC-CCSDS-AOS-DEFRAMER-010, SVC-CCSDS-AOS-DEFRAMER-017, SVC-CCSDS-AOS-DEFRAMER-019, SVC-CCSDS-AOS-DEFRAMER-020 |
| `dataReturnOut` | `output` | `Svc.ComDataWithContext` | Returns ownership of received frame buffers to the sender | SVC-CCSDS-AOS-DEFRAMER-002 |
| `dataReturnIn` | `sync input` | `Svc.ComDataWithContext` | Receives back ownership of emitted packet buffers | SVC-CCSDS-AOS-DEFRAMER-015 |
| `errorNotify` | `output` | `Ccsds.ErrorNotify` | Notifies a connected component of deframing errors | SVC-CCSDS-AOS-DEFRAMER-003, SVC-CCSDS-AOS-DEFRAMER-004, SVC-CCSDS-AOS-DEFRAMER-005, SVC-CCSDS-AOS-DEFRAMER-006, SVC-CCSDS-AOS-DEFRAMER-007, SVC-CCSDS-AOS-DEFRAMER-008, SVC-CCSDS-AOS-DEFRAMER-014 |
| `allocate` | `output` | `Fw.BufferGet` | Allocates the buffer each extracted packet is copied into | SVC-CCSDS-AOS-DEFRAMER-009, SVC-CCSDS-AOS-DEFRAMER-010, SVC-CCSDS-AOS-DEFRAMER-013 |
| `deallocate` | `output` | `Fw.BufferSend` | Deallocates returned and abandoned packet buffers | SVC-CCSDS-AOS-DEFRAMER-015, SVC-CCSDS-AOS-DEFRAMER-018 |
| `timeCaller` | `time get` | `Fw.Time` | Gets time for event and telemetry timestamps | - |
| `logTextOut` | `text event` | `Fw.LogText` | Emits text events | - |
| `logOut` | `event` | `Fw.Log` | Emits events | SVC-CCSDS-AOS-DEFRAMER-003, SVC-CCSDS-AOS-DEFRAMER-004, SVC-CCSDS-AOS-DEFRAMER-005, SVC-CCSDS-AOS-DEFRAMER-006, SVC-CCSDS-AOS-DEFRAMER-007, SVC-CCSDS-AOS-DEFRAMER-008, SVC-CCSDS-AOS-DEFRAMER-011, SVC-CCSDS-AOS-DEFRAMER-012, SVC-CCSDS-AOS-DEFRAMER-013, SVC-CCSDS-AOS-DEFRAMER-014, SVC-CCSDS-AOS-DEFRAMER-018 |
| `tlmOut` | `telemetry` | `Fw.Tlm` | Emits telemetry channels | SVC-CCSDS-AOS-DEFRAMER-004, SVC-CCSDS-AOS-DEFRAMER-016 |
| `prmGetOut` | `param get` | `Fw.PrmGet` | Unused: no parameters are defined | - |
| `prmSetOut` | `param set` | `Fw.PrmSet` | Unused: no parameters are defined | - |

### 3.3. State

State is held in the member variables declared in [`AosDeframer.hpp`](../AosDeframer.hpp).

### 3.4. Configuration and Setup

The `configure()` function must be called before any frames are processed:

```cpp
deframer.configure(
    fixedFrameSize,          // Fixed size of AOS frames in bytes (Section 4.1.1)
    frameErrorControlField,  // Whether the FECF is present (Section 4.1.6)
    spacecraftId,            // Accepted 10-bit spacecraft ID (default: ComCfg::SpacecraftId)
    vcId,                    // Accepted 6-bit virtual channel ID (default: 0)
    pvnMask                  // Bitmask of PVNs to extract (SPP and EPP enabled by default)
);
```

### 3.5. Port Handlers

The deframer validates each incoming frame header: Transfer Frame Version Number, Spacecraft ID, Virtual Channel ID, frame length, and (when enabled) the FECF CRC. Invalid frames are dropped with a corresponding event and, when connected, a notification on the `errorNotify` port.

For each valid frame, the M_PDU First Header Pointer (FHP) is used to locate packet boundaries within the data zone. Every packet, whether it lies within one frame or spans several, is copied into a buffer requested at the packet's size through the `BufferAllocation` interface (`allocate`/`deallocate` ports) and emitted on `dataOut` once all of its bytes have been copied; no packet is emitted as a view into the frame buffer. A packet that spans multiple frames is accumulated in its buffer across successive frames. A frame count gap, an invalid FHP, or an allocation failure causes any in-progress spanning packet to be abandoned and reported via events.

Ownership of incoming frame buffers is returned to the sender via the `dataReturnOut` port; downstream consumers return emitted packet buffers via the `dataReturnIn` port, and the deframer passes every buffer received there to `deallocate`.

The EPP Packet Length field is the total packet length including the header (CCSDS 133.1-B-3 Section 4.1.2.8.2); a declared length shorter than the header is rejected.

### 3.6. AOS Deframing Support

The AOS Deframer supports the following subset of CCSDS AOS SDL:

* A single accepted virtual channel (`NumVcs = 1`), configured via the `configure()` function
* M_PDU (Multiplexing PDU) data field service, including packets spanning multiple frames
* Optional Frame Error Control Field (FECF) verification per Section 4.1.6
* Space Packet Protocol (SPP) extraction per CCSDS 133.0-B-2 and Encapsulation Packet Protocol (EPP) extraction per CCSDS 133.1-B-3, individually enabled via a packet-version-number (PVN) mask
* Idle frame and idle packet discard
* VC frame count continuity checking with gap detection

Space Data Link Security (SDLS), the Transfer Frame Insert Zone, and the Frame Header Error Control Field are not supported.

## 4. Ground Interface

### 4.1. Commands

This component has no commands.

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

| Channel | Type | Description | Requirements |
|---|---|---|---|
| `LatestVcFrameCount` | U32 | Latest VC frame count received from the frame header | SVC-CCSDS-AOS-DEFRAMER-016 |
| `FramesProcessed` | U32 | Frames processed per virtual channel | SVC-CCSDS-AOS-DEFRAMER-016 |
| `PacketsExtracted` | U32 | Packets extracted per virtual channel | SVC-CCSDS-AOS-DEFRAMER-016 |
| `CrcErrorCount` | U32 | FECF (CRC) errors per physical channel | SVC-CCSDS-AOS-DEFRAMER-004 |

### 4.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `InvalidSpacecraftId` | warning low | Frame SCID does not match the configured SCID | SVC-CCSDS-AOS-DEFRAMER-006 |
| `InvalidFrameLength` | warning high | Frame length does not match the configured fixed frame size | SVC-CCSDS-AOS-DEFRAMER-003 |
| `InvalidVcId` | activity low | Frame VCID is not in the accepted set | SVC-CCSDS-AOS-DEFRAMER-007 |
| `InvalidFecf` | warning high | FECF (CRC) check failed | SVC-CCSDS-AOS-DEFRAMER-004 |
| `InvalidTfvn` | warning high | Invalid Transfer Frame Version Number | SVC-CCSDS-AOS-DEFRAMER-005 |
| `DisabledPvn` | warning high | Packet version number invalid or disabled by configuration | SVC-CCSDS-AOS-DEFRAMER-012 |
| `IdleFrame` | activity low | Frame contained only idle data | SVC-CCSDS-AOS-DEFRAMER-011 |
| `SpanningPacketAllocFailed` | warning high | Buffer allocation for a packet failed (the buffer is invalid or smaller than the packet), whether or not the packet spans frames; packet dropped | SVC-CCSDS-AOS-DEFRAMER-013 |
| `VcFrameCountGap` | warning high | Discontinuity detected in the VC frame count sequence | SVC-CCSDS-AOS-DEFRAMER-008 |
| `SpanningPacketAbandoned` | warning high | A spanning packet was abandoned before completion | SVC-CCSDS-AOS-DEFRAMER-018 |
| `InvalidFhp` | warning high | First Header Pointer exceeds the data zone size | SVC-CCSDS-AOS-DEFRAMER-014 |

## 5. Example Uses

A frame holding complete packets is deframed, then the consumer returns a packet buffer:

```mermaid
sequenceDiagram
    participant Up as Frame source
    participant Aos as AosDeframer
    participant Mgr as Buffer manager
    participant Down as Packet consumer
    Up->>Aos: dataIn (AOS frame)
    Note over Aos: telemetry LatestVcFrameCount
    loop each complete packet in the frame
        Aos->>Mgr: allocate
        Mgr-->>Aos: Fw.Buffer
        Aos->>Down: dataOut (packet)
        Note over Aos: telemetry PacketsExtracted
    end
    Aos->>Up: dataReturnOut (frame)
    Note over Aos: telemetry FramesProcessed
    Down->>Aos: dataReturnIn (packet)
    Aos->>Mgr: deallocate
```

## 6. Idiosyncrasies

The table lists the violations, simplifications and assumptions of this component that may not be fully compliant with CCSDS 732.0-B-5, CCSDS 133.0-B-2 and CCSDS 133.1-B-3.

| Standard clause | Kind | Description | Code |
|---|---|---|---|
| 732.0-B-5 4.3.5 | Simplification | One Virtual Channel is accepted; frames of any other VCID, including OID Transfer Frames (4.1.4.1.5.1), are dropped with `InvalidVcId`. | `AosDeframer.fpp:11`, `AosDeframer.cpp:211-219` |
| 732.0-B-5 4.1.4.1.3 | Simplification | Only M_PDUs are processed; B_PDUs and VCA_SDUs are not supported. | `AosDeframer.cpp:398-406` |
| 732.0-B-5 4.1.2.6, 4.1.3, 4.1.5, Section 6 | Simplification | The Frame Header Error Control field, Transfer Frame Insert Zone, Operational Control Field and SDLS are not supported; the data zone is taken as the frame less the Primary Header, M_PDU header and optional FECF. | `AosDeframer.cpp:409-411` |
| 732.0-B-5 4.1.2.5.2 | Simplification | The Replay Flag is ignored. | `AosDeframer.cpp:221-236` |
| 732.0-B-5 4.1.1.2 | Assumption | A buffer longer than the configured frame size is accepted; the bytes after the frame size are ignored. | `AosDeframer.cpp:98` |
| 732.0-B-5 4.1.4.2.3.3 | Assumption | An idle packet is taken to be the last packet of the frame: extraction stops there and any packet after it in the frame is not extracted. | `AosDeframer.cpp:532-535`, `AosDeframer.cpp:552-555`, `AosDeframer.cpp:463-466` |
| 133.1-B-3 4.1.2.4.4 | Violation | An Encapsulation Packet with Length of Length `00` and a Protocol ID other than idle is emitted as a one-octet packet instead of being rejected. | `AosDeframer.cpp:553-563` |
| 133.0-B-2 4.1.3, 133.1-B-3 4.1.2 | Simplification | Packet headers are read only to delimit packets (version, length, idle marker); other fields are not validated and packets are emitted with their headers. | `AosDeframer.cpp:505-538`, `AosDeframer.cpp:540-600` |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html)
