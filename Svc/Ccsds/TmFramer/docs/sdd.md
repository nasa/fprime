# Svc::Ccsds::TmFramer

## 1. Introduction

`Svc::Ccsds::TmFramer` is a passive component.

The `Svc::Ccsds::TmFramer` is an implementation of the [FramerInterface](../../../Interfaces/docs/sdd.md) for the CCSDS [TM Space Data Link Protocol](https://ccsds.org/Pubs/132x0b3.pdf). 

It receives a complete TM Transfer Frame Data Field (`Svc.Ccsds.TmDataFieldSize` bytes, produced by an upstream [`Svc::ComAggregator`](../../../ComAggregator/docs/sdd.md)) on input and produces a TM frame on its output port as a result. Please refer to the CCSDS [TM specification (CCSDS 132.0-B-3)](https://ccsds.org/Pubs/132x0b3.pdf) for details on the frame format and protocol.

The `Svc::Ccsds::TmFramer` is designed to work in the common F Prime telemetry stack, receiving complete, idle-filled data fields from an upstream [`Svc::ComAggregator`](../../../ComAggregator/docs/sdd.md) and passing frames to a [Communications Adapter](../../../Interfaces/docs/sdd.md), such as a Radio manager component or [`Svc::ComStub`](../../../ComStub/docs/sdd.md), for transmission on the wire. It is commonly coupled with the [`Svc::Ccsds::SpacePacketFramer`](../../SpacePacketFramer/docs/sdd.md) to wrap CCSDS Space Packets into TM frames.

## 2. Requirements

| Name | Description | Validation |
|---|---|---|
| SVC-Ccsds-TM-FRAMER-001 | The TmFramer shall implement the `Svc.FramerInterface`. | Inspection, Unit Test |
| SVC-Ccsds-TM-FRAMER-002 | The TmFramer shall construct CCSDS Telemetry (TM) Transfer Frames compliant with the CCSDS 132.0-B-3 standard. | Unit Test, Inspection |
| SVC-Ccsds-TM-FRAMER-017 | The TmFramer shall use a fixed frame size that is configurable by the project. | Unit Test, Inspection |
| SVC-Ccsds-TM-FRAMER-003 | The TmFramer shall accept a complete frame data field of exactly `Svc.Ccsds.TmDataFieldSize` bytes to be framed via its `dataIn` port, and shall assert on any other size. | Unit Test |
| SVC-Ccsds-TM-FRAMER-004 | The TmFramer shall output the constructed TM Transfer Frame via its `dataOut` port. | Unit Test |
| SVC-Ccsds-TM-FRAMER-005 | The TmFramer shall return ownership of the input buffer via the `dataReturnOut` port after the framing process is complete. | Unit Test |
| SVC-Ccsds-TM-FRAMER-006 | The TmFramer shall accept returned buffers (previously sent via `dataOut`) through the `dataReturnIn` port for deallocation or reuse. | Unit Test |
| SVC-Ccsds-TM-FRAMER-007 | The TmFramer shall receive communication status from downstream components via the `comStatusIn` port and pass it through to `comStatusOut`, including the initial start-up `Fw::Success::SUCCESS`, per-message statuses, and any recovery `Fw::Success::SUCCESS` after a `Fw::Success::FAILURE`, per the [Framer Status Protocol](../../../../docs/reference/communication-adapter-interface.md#framer-status-protocol) | Unit Test, Integration Test |
| SVC-Ccsds-TM-FRAMER-008 | The TmFramer shall use exactly one Virtual Channel. | Unit Test, Integration Test |
| SVC-Ccsds-TM-FRAMER-009 | The TmFramer shall correctly populate all mandatory fields of the TM Transfer Frame Primary Header, including Transfer Frame Version Number, Spacecraft Identifier, Virtual Channel Identifier, Operational Control Field Flag, Master Channel Frame Count, Virtual Channel Frame Count, Transfer Frame Secondary Header Flag, Synchronization Flag, Packet Order Flag, Segment Length Identifier, and First Header Pointer. | Unit Test, Inspection |
| SVC-Ccsds-TM-FRAMER-010 | The TmFramer shall be configurable with a Spacecraft Identifier. | Inspection, Unit Test |
| SVC-Ccsds-TM-FRAMER-011 | The TmFramer shall use the Virtual Channel Identifier passed in the `context` object on `dataIn`. | Unit Test |
| SVC-Ccsds-TM-FRAMER-012 | The TmFramer shall manage Master Channel Frame Count and Virtual Channel Frame Count. | Unit Test |
| SVC-Ccsds-TM-FRAMER-013 | The TmFramer shall fill the data field of the TM Transfer Frame with the payload data received on `dataIn`, unchanged. | Unit Test |
| SVC-Ccsds-TM-FRAMER-014 | The TmFramer shall assert that payload data received on `dataIn` fills the data field exactly. | Unit Test |
| SVC-Ccsds-TM-FRAMER-015 | The TmFramer shall assert that the First Header Pointer received in the `dataIn` context fits within the 11-bit First Header Pointer field. | Unit Test |
| SVC-Ccsds-TM-FRAMER-016 | The TmFramer shall assert that the Virtual Channel Identifier received in the `dataIn` context fits within the 3-bit Virtual Channel Identifier field. | Unit Test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| [TM Space Data Link Protocol](https://ccsds.org/Pubs/132x0b3.pdf) | CCSDS 132.0-B-3 (October 2021) | Standard | TM Transfer Frame format and sending-end procedures (Section 4) |

## 3. Design

### 3.1. Component Diagram

![Component Svc.Ccsds.TmFramer](img/TmFramer.svg)

Special ports: `timeCaller` (time get), `logTextOut` (text event), `logOut` (event), `tlmOut` (telemetry), `prmGetOut` (parameter get), `prmSetOut` (parameter set).

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `dataIn` | `sync input` | `Svc.ComDataWithContext` | Receives data to frame, in a Fw::Buffer with optional context | SVC-Ccsds-TM-FRAMER-001, SVC-Ccsds-TM-FRAMER-003, SVC-Ccsds-TM-FRAMER-011, SVC-Ccsds-TM-FRAMER-013, SVC-Ccsds-TM-FRAMER-014, SVC-Ccsds-TM-FRAMER-015, SVC-Ccsds-TM-FRAMER-016 |
| `dataOut` | `output` | `Svc.ComDataWithContext` | Outputs framed data with optional context | SVC-Ccsds-TM-FRAMER-001, SVC-Ccsds-TM-FRAMER-002, SVC-Ccsds-TM-FRAMER-004, SVC-Ccsds-TM-FRAMER-009, SVC-Ccsds-TM-FRAMER-012, SVC-Ccsds-TM-FRAMER-013 |
| `dataReturnOut` | `output` | `Svc.ComDataWithContext` | Returns ownership of the incoming Fw::Buffer to its sender once framing is handled | SVC-Ccsds-TM-FRAMER-001, SVC-Ccsds-TM-FRAMER-005 |
| `dataReturnIn` | `sync input` | `Svc.ComDataWithContext` | Receives buffer from a deallocate call in a ComDriver component | SVC-Ccsds-TM-FRAMER-001, SVC-Ccsds-TM-FRAMER-006 |
| `comStatusIn` | `sync input` | `Fw.SuccessCondition` | Receives status from downstream communication adapter per the [Communication Adapter Protocol](../../../../docs/reference/communication-adapter-interface.md#communication-adapter-protocol) | SVC-Ccsds-TM-FRAMER-001, SVC-Ccsds-TM-FRAMER-007 |
| `comStatusOut` | `output` | `Fw.SuccessCondition` | Passes status through to upstream `Svc::ComQueue` per the [Framer Status Protocol](../../../../docs/reference/communication-adapter-interface.md#framer-status-protocol) | SVC-Ccsds-TM-FRAMER-001, SVC-Ccsds-TM-FRAMER-007 |
| `timeCaller` | `time get` | `Fw.Time` | Not used: the model defines no events or telemetry | - |
| `logTextOut` | `text event` | `Fw.LogText` | Not used: the model defines no events | - |
| `logOut` | `event` | `Fw.Log` | Not used: the model defines no events | - |
| `tlmOut` | `telemetry` | `Fw.Tlm` | Not used: the model defines no channels | - |
| `prmGetOut` | `param get` | `Fw.PrmGet` | Not used: the model defines no parameters | - |
| `prmSetOut` | `param set` | `Fw.PrmSet` | Not used: the model defines no parameters | - |

### 3.3. State

The `Svc::Ccsds::TmFramer` uses an internal (member) buffer to hold the fixed size frame. The buffer **must** be returned to the TmFramer via the `dataReturnIn` port once it has been used or consumed. When the buffer returns to the TmFramer it will reuse the buffer for the next frame. Should a component want to use the frame data past the time it is returned to the TmFramer, data should be copied before the original buffer is returned to the TmFramer via the `dataReturnIn` port. 

### 3.4. Configuration and Setup

The TM protocol specifies a fixed frame size. This can be configured in the `config/ComCfg.fpp` file.

```cpp
void configure(U16 spacecraftId);
```

By default, the `TmFramer` uses the spacecraft ID from `config/ComCfg.fpp`. Projects that set the spacecraft ID at runtime call `configure()` before the first frame is produced.

The setup behavior traces to the requirements as follows:

| Setup item | Behavior | Requirements |
|---|---|---|
| `ComCfg.TmFrameFixedSize` | Fixed frame size, set by the project | SVC-Ccsds-TM-FRAMER-017 |
| `ComCfg.SpacecraftId` | Default Spacecraft Identifier written to each frame | SVC-Ccsds-TM-FRAMER-010 |
| `configure()` `spacecraftId` | Replaces the default Spacecraft Identifier; asserts on a value that does not fit the 10-bit field | SVC-Ccsds-TM-FRAMER-010 |
| `m_virtualFrameCount` | One Virtual Channel Frame Count per instance; the Virtual Channel ID comes from the frame context and is not checked | SVC-Ccsds-TM-FRAMER-008 |

### 3.5. Port Handlers

The `Svc::Ccsds::TmFramer` is a pure frame layer: the data received on `dataIn` must fill the frame data field exactly (`Svc.Ccsds.TmDataFieldSize`, i.e. `ComCfg.TmFrameFixedSize` minus the 6-byte primary header and 2-byte trailer) and is copied into the frame unchanged. Any other size is rejected by assertion, deterministically on the first frame when the upstream stack is misconfigured. Idle filling of the data field (protocol 4.2.2.5) is the responsibility of the upstream [`Svc::ComAggregator`](../../../ComAggregator/docs/sdd.md), which emits aggregates of exactly its configured size; this keeps idle data upstream of any layer inserted between the aggregator and the framer, such as `Svc::Ccsds::CcsdsSdlsFramer`, whose added bytes (`Svc.Ccsds.SdlsSaIndexSize`) the project subtracts from the aggregation size.

### 3.6. CCSDS Header Fields

For each frame generated, the `Svc::Ccsds::TmFramer` will populate the CCSDS TM Primary Header fields as follows:

| Field | Value | Notes |
|---|---|---|
| Transfer Frame Version Number | 0 | As per protocol 4.1.2.2 |
| Spacecraft ID | Defaults to the value in `config/ComCfg.fpp` (checked at compile time); can be set at runtime with `configure()` (checked by assertion). Must fit the 10-bit field. | Set in the project configuration or at runtime |
| Virtual Channel ID | Uses value passed in the `context` argument (the `ComCfg.FrameContext` default is 1). Values outside the 3-bit field are rejected by assertion, and masked to the field width so that a non-halting assert frames them on VC `vcId & 0x7` rather than corrupting the Spacecraft ID. | Set by an upstream component |
| Operational Control Field Flag | 0 | Unsupported |
| Master Channel Frame Count | Incremented for each frame | Managed internally by TmFramer |
| Virtual Channel Frame Count | Incremented for each frame | Managed internally by TmFramer. One TmFramer instance can only keep count of a single VCID. |
| Transfer Frame Secondary Header Flag | 0 | F Prime does not formally use secondary headers |
| Synchronization Flag | 0 | 0 as Packets are inserted |
| Packet Order Flag | 0 | As per protocol 4.1.2.7.4 |
| Segment Length Identifier | 0b11 | As per protocol 4.1.2.7.5 |
| First Header Pointer | From context | Taken from `ComCfg::FrameContext.firstHeaderPointer` (default 0). An upstream spanning aggregator (e.g. `Svc::ComAggregator`) sets the offset of the first packet header in the data field, or `0x7FF` for continuation-only frames, per protocol 4.1.2.7.6. Values outside the 11-bit field are rejected by assertion. |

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

The `Svc::Ccsds::TmFramer` component, as well as the rest of the CCSDS communications stack, is used in the [`Ref/`](https://github.com/nasa/fprime/tree/devel/TestDeploymentsProject/Ref) example application. It is also generated by the `fprime-util new --deployment` command.

The following sequence shows the framing of one data field:

```mermaid
sequenceDiagram
    participant Up as Upstream
    participant TmFramer
    participant Down as Communications adapter
    Up->>TmFramer: dataIn(data, context)
    Note over TmFramer: build header, copy data, add CRC trailer
    TmFramer->>Down: dataOut(frame, context)
    TmFramer->>Up: dataReturnOut(data, context)
    Down->>TmFramer: dataReturnIn(frame, context)
    Down->>TmFramer: comStatusIn(condition)
    TmFramer->>Up: comStatusOut(condition)
```

## 6. Idiosyncrasies

The table lists the violations, simplifications and assumptions of this component that may not be fully compliant with CCSDS 132.0-B-3.

| Standard clause | Kind | Description | Code |
|---|---|---|---|
| 4.1.2.6.2 | Simplification | One Virtual Channel Frame Count is kept for all Virtual Channel IDs received in the context; it is per Virtual Channel only when a single VCID is used. | `TmFramer.hpp:102-104`, `TmFramer.cpp:64`, `TmFramer.cpp:69` |
| 4.1.2.5.2 | Assumption | The Master Channel Frame Count is kept per component instance; one instance must frame the whole Master Channel. | `TmFramer.cpp:63`, `TmFramer.cpp:68` |
| 4.1.2.4, 4.1.5 | Simplification | The Operational Control Field is not supported; its flag is always 0. | `TmFramer.cpp:53` |
| 4.1.2.7.2, 4.1.3 | Simplification | The Transfer Frame Secondary Header is not supported; its flag is always 0. | `TmFramer.cpp:59-60` |
| 4.1.2.7.3 | Simplification | The Synchronization Flag is always 0: VCA_SDU transfer is not supported. | `TmFramer.cpp:59-60` |
| 4.2.2 | Assumption | The Packet Processing Function (packing, splitting, idle fill, First Header Pointer) is done upstream; the data field and First Header Pointer are used as received. | `TmFramer.cpp:34-36`, `TmFramer.cpp:60`, `TmFramer.cpp:81` |
| 4.1.4.6, 4.2.4.4, 4.2.6.4 | Violation | Only Idle Data (OID) Transfer Frames are not generated; a frame is emitted only when data arrives on `dataIn`. | `TmFramer.cpp:33-101` |
| Section 6 | Simplification | The Space Data Link Security (SDLS) option is not supported: no Security Header or Trailer is written. | `TmFramer.cpp:77-97` |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/TmFramer/checks/index.html)
