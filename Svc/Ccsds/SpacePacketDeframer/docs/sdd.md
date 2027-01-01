# Svc::Ccsds::SpacePacketDeframer

## 1. Introduction

`Svc::Ccsds::SpacePacketDeframer` is a passive component.

The `Svc::Ccsds::SpacePacketDeframer` is an implementation of the [DeframerInterface](../../../Interfaces/docs/sdd.md) for the CCSDS [Space Packet Protocol](https://ccsds.org/Pubs/133x0b2e2.pdf).

It receives data containing a Space Packet on its input port and extracts the Space Packet. Please refer to the CCSDS [Space Packet Protocol specification (CCSDS 133.0-B-2)](https://ccsds.org/Pubs/133x0b2e2.pdf) for details on the packet format.

The `Svc::Ccsds::SpacePacketDeframer` is typically used downstream of a component that removes transfer frame headers, such as the `Svc::Ccsds::TcDeframer`. It validates the Space Packet header and extracts the payload.

## 2. Requirements

| Name | Description | Validation |
|---|---|---|
| SVC-CCSDS-SPD-001 | The SpacePacketDeframer shall deframe CCSDS Space Packets according to the CCSDS 133.0-B-2 standard. | Unit Test, Inspection |
| SVC-CCSDS-SPD-002 | The SpacePacketDeframer shall extract the user data field from valid Space Packets. | Unit Test |
| SVC-CCSDS-SPD-003 | The SpacePacketDeframer shall validate the packet length of a Space Packet Primary Header. | Unit Test |
| SVC-CCSDS-SPD-010 | The SpacePacketDeframer shall validate the Packet Version Number field and reject packets whose Packet Version Number does not match the CCSDS Space Packet Protocol, emitting `InvalidPacket` and returning the buffer. | Unit Test |
| SVC-CCSDS-SPD-009 | The SpacePacketDeframer shall emit an `InvalidLength` event if the packet length token in the header is cannot fit in the received data, and drop the received packet. | Unit Test |
| SVC-CCSDS-SPD-004 | The SpacePacketDeframer shall receive incoming data containing Space Packets via the `dataIn` port. | Unit Test |
| SVC-CCSDS-SPD-005 | The SpacePacketDeframer shall output the extracted Space Packet user data via the `dataOut` port. | Unit Test |
| SVC-CCSDS-SPD-006 | The SpacePacketDeframer shall manage buffer ownership using the `dataReturnIn` and `dataReturnOut` ports. | Unit Test, Inspection |
| SVC-CCSDS-SPD-007 | The SpacePacketDeframer shall delegate sequence count validation to another component through the `validateApidSeqCount` port, when that port is connected. | Unit Test |
| SVC-CCSDS-SPD-008 | The SpacePacketDeframer shall request sequence count validation via `validateApidSeqCount` for each valid packet when that port is connected. | Unit Test |
| SVC-CCSDS-SPD-011 | The SpacePacketDeframer shall emit notifications on its `errorNotify` port when deframing errors occur. | Unit Test |
| SVC-CCSDS-SPD-012 | The SpacePacketDeframer shall discard Idle Packets (APID `0x7FF`) that pass the header checks by returning the buffer, without output on `dataOut`, sequence count validation, event or error notification. | Unit Test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| [Space Packet Protocol](https://ccsds.org/Pubs/133x0b2e2.pdf) | CCSDS 133.0-B-2 (June 2020) | Standard | Space Packet format and Packet Extraction Function (Section 4) |

## 3. Design

### 3.1. Component Diagram

![Component Svc.Ccsds.SpacePacketDeframer](img/SpacePacketDeframer.svg)

Special ports: `timeCaller` (time get), `logTextOut` (text event), `logOut` (event), `tlmOut` (telemetry), `prmGetOut` (param get), `prmSetOut` (param set).

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `dataIn` | `guarded input` | `Svc.ComDataWithContext` | Port to receive data containing a Space Packet | SVC-CCSDS-SPD-001, SVC-CCSDS-SPD-003, SVC-CCSDS-SPD-004, SVC-CCSDS-SPD-010, SVC-CCSDS-SPD-012 |
| `dataOut` | `output` | `Svc.ComDataWithContext` | Port to output the extracted Space Packet payload | SVC-CCSDS-SPD-001, SVC-CCSDS-SPD-002, SVC-CCSDS-SPD-005 |
| `dataReturnOut` | `output` | `Svc.ComDataWithContext` | Port for returning ownership of received buffers | SVC-CCSDS-SPD-006, SVC-CCSDS-SPD-010, SVC-CCSDS-SPD-012 |
| `dataReturnIn` | `sync input` | `Svc.ComDataWithContext` | Port receiving back ownership of sent buffers | SVC-CCSDS-SPD-006 |
| `validateApidSeqCount` | `output` | `Ccsds.ApidSequenceCount` | Port to request validation of a sequence count for a given APID. Optional: if left unconnected, sequence counts are not validated | SVC-CCSDS-SPD-007, SVC-CCSDS-SPD-008 |
| `errorNotify` | `output` | `Ccsds.ErrorNotify` | Port to send notification of deframing errors | SVC-CCSDS-SPD-011 |
| `timeCaller` | `time get` | `Fw.Time` | Port to get the time for event time stamps | - |
| `logTextOut` | `text event` | `Fw.LogText` | Port to emit events as text | - |
| `logOut` | `event` | `Fw.Log` | Port to emit events | SVC-CCSDS-SPD-009, SVC-CCSDS-SPD-010 |
| `tlmOut` | `telemetry` | `Fw.Tlm` | Port to emit telemetry (no channels defined) | - |
| `prmGetOut` | `param get` | `Fw.PrmGet` | Port to get parameters (no parameters defined) | - |
| `prmSetOut` | `param set` | `Fw.PrmSet` | Port to set parameters (no parameters defined) | - |

### 3.3. State

This component holds no state.

### 3.4. Configuration and Setup

This component has no configuration constants and no setup function.

### 3.5. Port Handlers

The Ports table states what each handler does.

### 3.6. CCSDS Header Field Extraction

The `Svc::Ccsds::SpacePacketDeframer` extracts the following fields from the CCSDS Space Packet Primary Header and populates them in the output `FrameContext`:

| Field | Context Field | Description |
|---|---|---|
| Application Process Identifier (APID) | `apid` | Extracted from bits [10:0] of the Packet Identification field. Invalid APID values (per `ComCfg::Apid::isValid()`) are mapped to `INVALID_UNINITIALIZED`. |
| Secondary Header Flag | `hasSecHdr` | Extracted from bit [11] of the Packet Identification field |
| Packet Type | `pktType` | Extracted from bit [12] of the Packet Identification field (0=Telemetry, 1=Command). Propagated only; routing is by APID and the type bit is not validated against it. |
| Sequence Flags | `sequenceFlags` | Extracted from bits [15:14] of the Packet Sequence Control field (0b00=Continuation, 0b01=First, 0b10=Last, 0b11=Unsegmented) |
| Packet Sequence Count | `sequenceCount` | Extracted from bits [13:0] of the Packet Sequence Control field |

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
| `InvalidLength` | `warning high` | Deframing received an invalid packet length | SVC-CCSDS-SPD-009 |
| `InvalidPacket` | `warning high` | Deframing received a malformed packet | SVC-CCSDS-SPD-010 |

## 5. Example Uses

```mermaid
sequenceDiagram
    participant Up as Upstream component (e.g. TcDeframer)
    participant SPD as SpacePacketDeframer
    participant Apid as Sequence count validator (e.g. ApidManager)
    participant Down as Downstream component
    participant Err as Error handler
    participant Events as Event log (logOut)
    Up->>SPD: dataIn(data, context)
    alt header valid, packet length fits in data and APID is not 0x7FF
        opt validateApidSeqCount connected
            SPD->>Apid: validateApidSeqCount(apid, sequence count)
        end
        SPD->>Down: dataOut(packet data field, context with header fields)
        Down->>SPD: dataReturnIn(data, context)
        SPD->>Up: dataReturnOut(data, context)
    else header valid, packet length fits in data and APID is 0x7FF (Idle Packet)
        SPD->>Up: dataReturnOut(data, context)
    else too short, wrong version number or length does not fit
        SPD->>Events: InvalidPacket or InvalidLength
        opt errorNotify connected
            SPD->>Err: errorNotify(SP_INVALID_PACKET or SP_INVALID_LENGTH)
        end
        SPD->>Up: dataReturnOut(data, context)
    end
```

## 6. Idiosyncrasies

The table lists the violations, simplifications and assumptions of this component that may not be fully compliant with CCSDS 133.0-B-2.

| Standard clause | Kind | Description | Code |
|---|---|---|---|
| 4.3.3.2 | Simplification | Packets are not demultiplexed by APID; every valid packet other than an Idle Packet is emitted on `dataOut`, an APID outside `ComCfg.Apid` being reported as `INVALID_UNINITIALIZED`. | `SpacePacketDeframer.cpp:98-107`, `SpacePacketDeframer.cpp:134` |
| 4.1.3.4.3.2 | Assumption | Bits 18–31 are always treated as a Packet Sequence Count, also for telecommand packets that may carry a Packet Name. | `SpacePacketDeframer.cpp:124-127` |
| 4.1.2.1 | Assumption | Each buffer on `dataIn` holds one Space Packet starting at its first byte; bytes after the Packet Data Field are dropped. | `SpacePacketDeframer.cpp:64`, `SpacePacketDeframer.cpp:131-132` |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/SpacePacketDeframer/checks/index.html)
