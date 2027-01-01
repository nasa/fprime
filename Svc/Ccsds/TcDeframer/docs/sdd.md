# Svc::Ccsds::TcDeframer

## 1. Introduction

`Svc::Ccsds::TcDeframer` is a passive component.

The `Svc::Ccsds::TcDeframer` is an implementation of the [DeframerInterface](../../../Interfaces/docs/sdd.md) for the CCSDS [TC Space Data Link Protocol](https://ccsds.org/Pubs/232x0b4e1c1.pdf). 

It receives payload data (such as a Space Packet or a VCA_SDU) on input and produces a TC frame on its output port as a result. Please refer to the CCSDS [TC specification (CCSDS 232.0-B-4)](https://ccsds.org/Pubs/232x0b4e1c1.pdf) for details on the frame format and protocol.

The `Svc::Ccsds::TcDeframer` is designed to work in the common F Prime telemetry stack, receiving data from a [Communications Adapter](../../../Interfaces/docs/sdd.md) or the `Svc::FrameAccumulator`, for deframing and transmission to the rest of the system. It is commonly coupled with the [`Svc::Ccsds::SpacePacketDeframer`](../../SpacePacketFramer/docs/sdd.md) to unwrap CCSDS Space Packets from TC frames.

The TcDeframer currently functions only in the "Expedited Service" mode, for Type-B Frames. This means that should Type-A frames be received, no FARM checks would be performed on board. Frames carrying a control command (Type-C) are dropped.

## 2. Requirements

| Name | Description | Validation |
|---|---|---|
| SVC-CCSDS-TC-DEFRAMER-001 | The TcDeframer shall deframe Telecommand (TC) Transfer Frames according to the CCSDS Space Data Link Protocol standard for Type-BD frames. | Unit Test, Inspection |
| SVC-CCSDS-TC-DEFRAMER-002 | The TcDeframer shall perform Frame Validation Check Procedures, including Transfer Frame Version Number, Spacecraft ID, Virtual Channel ID, Frame Length, and CRC. | Unit Test |
| SVC-CCSDS-TC-DEFRAMER-003 | The TcDeframer shall be configurable for a specific Spacecraft ID. | Unit Test, Inspection |
| SVC-CCSDS-TC-DEFRAMER-004 | The TcDeframer shall be configurable with a specific Virtual Channel ID (VCID) OR to accept all VCIDs. | Unit Test, Inspection |
| SVC-CCSDS-TC-DEFRAMER-005 | The TcDeframer shall log an `InvalidSpacecraftId` event if a frame with an unexpected Spacecraft ID is received. | Unit Test |
| SVC-CCSDS-TC-DEFRAMER-006 | The TcDeframer shall log an `InvalidFrameLength` event if a frame with an invalid length is received, including a Frame Length that leaves no Transfer Frame Data Field. | Unit Test |
| SVC-CCSDS-TC-DEFRAMER-007 | The TcDeframer shall log an `InvalidVcId` event if a frame with an unexpected VCID is received (when not configured to accept all VCIDs). | Unit Test |
| SVC-CCSDS-TC-DEFRAMER-008 | The TcDeframer shall log an `InvalidCrc` event if a frame fails the CRC check. | Unit Test |
| SVC-CCSDS-TC-DEFRAMER-009 | The TcDeframer shall provide an input port (`dataIn`) to receive framed data, and emit deframed data packets on its `dataOut` output port. | Unit Test |
| SVC-CCSDS-TC-DEFRAMER-010 | The TcDeframer shall emit notifications on its `errorNotify` port when deframing errors occur. | Unit Test |
| SVC-CCSDS-TC-DEFRAMER-011 | The TcDeframer shall record the received frame's Virtual Channel ID in the `vcId` field of the `ComCfg.FrameContext` emitted on `dataOut`. | Unit Test |
| SVC-CCSDS-TC-DEFRAMER-012 | The TcDeframer shall deframe TC Transfer Frames per CCSDS 232.0-B-4 (TC Space Data Link Protocol), subject to the deviations listed under Idiosyncrasies. | Inspection |
| SVC-CCSDS-TC-DEFRAMER-013 | The TcDeframer shall log an `InvalidTfvn` event and drop the frame if its Transfer Frame Version Number is not `00`. | Unit Test |
| SVC-CCSDS-TC-DEFRAMER-014 | The TcDeframer shall log an `UnsupportedControlCommand` event and drop the frame if its Control Command Flag is set (Type-C frame). | Unit Test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| [TC Space Data Link Protocol](https://ccsds.org/Pubs/232x0b4e1c1.pdf) | CCSDS 232.0-B-4 (October 2021, with Technical Corrigendum 1) | Standard | TC Transfer Frame format and receiving-end procedures (Section 4) |

## 3. Design

### 3.1. Component Diagram

![Component Svc.Ccsds.TcDeframer](img/TcDeframer.svg)

Special ports: `timeCaller` (time get), `logTextOut` (text event), `logOut` (event), `tlmOut` (telemetry), `prmGetOut` (param get), `prmSetOut` (param set).

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `dataIn` | `guarded input` | `Svc.ComDataWithContext` | Port to receive framed data | SVC-CCSDS-TC-DEFRAMER-001, SVC-CCSDS-TC-DEFRAMER-002, SVC-CCSDS-TC-DEFRAMER-009, SVC-CCSDS-TC-DEFRAMER-012, SVC-CCSDS-TC-DEFRAMER-013, SVC-CCSDS-TC-DEFRAMER-014 |
| `dataOut` | `output` | `Svc.ComDataWithContext` | Port to output deframed data. The emitted `ComCfg.FrameContext` carries the frame's Virtual Channel ID in its `vcId` field. | SVC-CCSDS-TC-DEFRAMER-001, SVC-CCSDS-TC-DEFRAMER-009, SVC-CCSDS-TC-DEFRAMER-011, SVC-CCSDS-TC-DEFRAMER-012 |
| `dataReturnOut` | `output` | `Svc.ComDataWithContext` | Port for returning ownership of received buffers to deframe | - |
| `dataReturnIn` | `sync input` | `Svc.ComDataWithContext` | Port receiving back ownership of sent buffers | - |
| `errorNotify` | `output` | `Ccsds.ErrorNotify` | Port to send notification of deframing errors | SVC-CCSDS-TC-DEFRAMER-010 |
| `timeCaller` | `time get` | `Fw.Time` | Port to get time for events | - |
| `logTextOut` | `text event` | `Fw.LogText` | Port to emit text events | - |
| `logOut` | `event` | `Fw.Log` | Port to emit events | SVC-CCSDS-TC-DEFRAMER-005, SVC-CCSDS-TC-DEFRAMER-006, SVC-CCSDS-TC-DEFRAMER-007, SVC-CCSDS-TC-DEFRAMER-008, SVC-CCSDS-TC-DEFRAMER-013, SVC-CCSDS-TC-DEFRAMER-014 |
| `tlmOut` | `telemetry` | `Fw.Tlm` | Port to emit telemetry | - |
| `prmGetOut` | `param get` | `Fw.PrmGet` | Port to get parameter values | - |
| `prmSetOut` | `param set` | `Fw.PrmSet` | Port to set parameter values | - |

### 3.3. State

State is held in the member variables declared in [`TcDeframer.hpp`](../TcDeframer.hpp).

### 3.4. Configuration and Setup

The `TcDeframer` component can be configured with a specific Virtual Channel ID (VCID) and Spacecraft ID. By default, it uses the spacecraft ID from `config/ComCfg.fpp` and accepts all VCIDs.

```cpp
void configure(U16 vcId, U16 spacecraftId, bool acceptAllVcid);
```

- `vcId`: The virtual channel ID to accept. This is only used if `acceptAllVcid` is `false`.
- `spacecraftId`: The spacecraft ID to accept.
- `acceptAllVcid`: If `true`, the deframer accepts all VCIDs. If `false`, it only accepts the `vcId` specified.

When the spacecraft ID is set at runtime, the `Svc::FrameDetectors::CcsdsTcFrameDetector` used by the upstream `Svc::FrameAccumulator` must be given the same value with its `configure(U16 spacecraftId)` method. Otherwise, the frame accumulator drops frames that do not carry the `config/ComCfg.fpp` spacecraft ID before they reach the deframer.

The setup behavior traces to the requirements as follows:

| Setup item | Behavior | Requirements |
|---|---|---|
| `configure()` `spacecraftId` | Spacecraft ID accepted | SVC-CCSDS-TC-DEFRAMER-003 |
| `configure()` `vcId`, `acceptAllVcid` | One accepted VCID, or all | SVC-CCSDS-TC-DEFRAMER-004 |

### 3.5. Port Handlers

The Ports table states what each handler does.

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
| `InvalidPacket` | `warning low` | Received buffer is no larger than a TC header plus trailer, so it cannot hold a frame; the buffer is returned and `TC_INVALID_LENGTH` is sent on `errorNotify` | - |
| `InvalidTfvn` | `warning high` | Deframing received a Transfer Frame Version Number other than `00`; the frame is dropped and `TC_INVALID_VERSION` is sent on `errorNotify` | SVC-CCSDS-TC-DEFRAMER-013 |
| `InvalidSpacecraftId` | `warning low` | Deframing received an invalid SCID | SVC-CCSDS-TC-DEFRAMER-005 |
| `InvalidFrameLength` | `warning high` | Deframing received a frame length larger than the buffer or leaving no data field | SVC-CCSDS-TC-DEFRAMER-006 |
| `InvalidVcId` | `activity low` | Deframing received an invalid VCID | SVC-CCSDS-TC-DEFRAMER-007 |
| `InvalidCrc` | `warning high` | Deframing received an invalid checksum | SVC-CCSDS-TC-DEFRAMER-008 |
| `UnsupportedControlCommand` | `warning low` | Deframing received a Type-C (control command) frame; the frame is dropped and `TC_UNSUPPORTED_CONTROL_COMMAND` is sent on `errorNotify` | SVC-CCSDS-TC-DEFRAMER-014 |

## 5. Example Uses

The diagram shows a valid frame being deframed and its buffer returned, then a frame that fails the CRC check:

```mermaid
sequenceDiagram
    participant Up as Upstream
    participant Tc as TcDeframer
    participant Down as Downstream
    participant Err as Error listener
    Up ->> Tc: dataIn (frame, context)
    Note over Tc: check version number, spacecraft ID, frame length, VCID, CRC, control command flag
    Tc ->> Down: dataOut (data field, context with vcId)
    Down ->> Tc: dataReturnIn (buffer, context)
    Tc ->> Up: dataReturnOut (buffer, context)
    Up ->> Tc: dataIn (frame with bad CRC, context)
    Note over Tc: event InvalidCrc
    Tc ->> Err: errorNotify (TC_INVALID_CRC)
    Tc ->> Up: dataReturnOut (frame, context)
```

## 6. Idiosyncrasies

The table lists the violations, simplifications and assumptions of this component that may not be fully compliant with CCSDS 232.0-B-4.

| Standard clause | Kind | Description | Code |
|---|---|---|---|
| 4.4.5, 4.4.6.1 | Violation | The FARM is not performed: Type-AD frames are delivered without Frame Acceptance Checks and no CLCW parameters are generated. | `TcDeframer.cpp:100-101`, `TcDeframer.cpp:131-140` |
| 4.1.2.3, 4.4.5.3 | Violation | The Bypass Flag is not read, and a Type-C frame is dropped with `UnsupportedControlCommand` instead of being executed as a Control Command. | `TcDeframer.cpp:123-129` |
| 4.4.9.3.3 c), 4.1.2.4.2 | Violation | The Reserved Spare bits are not checked. | `TcDeframer.cpp:66-83` |
| 4.1.4.1.1 | Assumption | The optional Frame Error Control Field is always expected; frames without it fail the CRC check. | `TcDeframer.cpp:54`, `TcDeframer.cpp:103-121` |
| 4.1.3.2.2, 4.4.1–4.4.3 | Simplification | The Segment Header and MAP functions are not supported; a Segment Header, when present, is emitted as part of the data field. | `TcDeframer.cpp:131-134` |
| 4.4.9.2.4 | Assumption | Each buffer on `dataIn` holds one frame starting at its first byte; bytes after the Frame Length are dropped. | `TcDeframer.cpp:62-66`, `TcDeframer.cpp:131-134` |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/TcDeframer/checks/index.html)
