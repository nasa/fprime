# Svc::Ccsds::SpacePacketFramer

## 1. Introduction

`Svc::Ccsds::SpacePacketFramer` is a passive component.

The `Svc::Ccsds::SpacePacketFramer` is an implementation of the [FramerInterface](../../../Interfaces/docs/sdd.md) for the CCSDS [Space Packet Protocol](https://ccsds.org/Pubs/133x0b2e2.pdf).

It receives user data on its input port and constructs a CCSDS Space Packet. Please refer to the CCSDS [Space Packet Protocol specification (CCSDS 133.0-B-2)](https://ccsds.org/Pubs/133x0b2e2.pdf) for details on the packet format.

The `Svc::Ccsds::SpacePacketFramer` is typically used upstream of `Svc::ComAggregator`, which packs Space Packets into fixed-size, idle-filled aggregates for a component that adds transfer frame headers, such as the `Svc::Ccsds::TmFramer`. It encapsulates user data into a Space Packet, adding the necessary header fields.

## 2. Requirements

| Name | Description | Validation |
|---|---|---|
| SPF-001 | The SpacePacketFramer shall implement the `Svc.FramerInterface`. | Inspection, Unit Test |
| SPF-002 | The SpacePacketFramer shall construct CCSDS Space Packets compliant with the CCSDS 133.0-B-2 standard. | Unit Test, Inspection |
| SPF-003 | The SpacePacketFramer shall accept user data to be framed via its `dataIn` port. | Unit Test |
| SPF-004 | The SpacePacketFramer shall output the constructed Space Packet via its `dataOut` port. | Unit Test |
| SPF-005 | The SpacePacketFramer shall use the `bufferAllocate` port to request memory buffers for outgoing Space Packets. | Unit Test |
| SPF-006 | The SpacePacketFramer shall use the `bufferDeallocate` port to return ownership of buffers after transmission. | Unit Test |
| SPF-007 | The SpacePacketFramer shall utilize the `getApidSeqCount` port to obtain the correct sequence count for the configured APID before framing a packet. | Unit Test |
| SPF-008 | The SpacePacketFramer shall correctly populate all mandatory fields of the Space Packet Primary Header, including Version Number, Packet Type, Secondary Header Flag, APID, Sequence Flags, Packet Sequence Count, and Packet Data Length. | Unit Test |
| SPF-009 | The SpacePacketFramer shall be configurable with an Application Process Identifier (APID) to be used in the Space Packet Header. | Inspection, Unit Test |
| SPF-010 | The SpacePacketFramer shall accurately calculate and set the Packet Data Length field in the Space Packet header based on the length of the user data. | Unit Test |
| SPF-011 | The SpacePacketFramer shall emit exactly one `Fw::Success::SUCCESS` on `comStatusOut` when a packet received on `dataIn` produces no Space Packet because a buffer could not be allocated, per the [Framer Status Protocol](../../../../docs/reference/communication-adapter-interface.md#framer-status-protocol). | Unit Test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| [Space Packet Protocol](https://ccsds.org/Pubs/133x0b2e2.pdf) | CCSDS 133.0-B-2 (June 2020) | Standard | Space Packet format and Packet Assembly Function (Section 4) |

## 3. Design

### 3.1. Component Diagram

![Component Svc.Ccsds.SpacePacketFramer](img/SpacePacketFramer.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `dataIn` | `sync input` | `Svc.ComDataWithContext` | Port to receive user data to be framed into a Space Packet | SPF-001, SPF-003, SPF-009, SPF-010 |
| `dataOut` | `output` | `Svc.ComDataWithContext` | Port to output the constructed Space Packet | SPF-001, SPF-002, SPF-004, SPF-008, SPF-010 |
| `bufferAllocate` | `output` | `Fw.BufferGet` | Port to allocate buffers for the outgoing Space Packet | SPF-005 |
| `bufferDeallocate` | `output` | `Fw.BufferSend` | Port to deallocate buffers after the Space Packet is sent | SPF-006 |
| `getApidSeqCount` | `output` | `Ccsds.ApidSequenceCount` | Port to retrieve the current sequence count for a given APID | SPF-007 |
| `dataReturnOut` | `output` | `Svc.ComDataWithContext` | Return ownership of the `dataIn` buffer | SPF-001 |
| `dataReturnIn` | `sync input` | `Svc.ComDataWithContext` | Receive back the `dataOut` buffer | SPF-001, SPF-006 |
| `comStatusIn` | `sync input` | `Fw.SuccessCondition` | Receive status from downstream | SPF-001 |
| `comStatusOut` | `output` | `Fw.SuccessCondition` | Pass status upstream | SPF-001, SPF-011 |
| `timeCaller` | `time get` | `Fw.Time` | Get time for events | - |
| `logTextOut` | `text event` | `Fw.LogText` | Send text events | - |
| `logOut` | `event` | `Fw.Log` | Send events | - |
| `tlmOut` | `telemetry` | `Fw.Tlm` | Send telemetry (no channel is defined) | - |
| `prmGetOut` | `param get` | `Fw.PrmGet` | Get parameters (no parameter is defined) | - |
| `prmSetOut` | `param set` | `Fw.PrmSet` | Set parameters (no parameter is defined) | - |

### 3.3. State

This component holds no state.

### 3.4. Configuration and Setup

The `Svc::Ccsds::SpacePacketFramer` requires an Application Process Identifier (APID) for the Space Packets it generates. This APID is typically provided during instantiation or configuration. It also uses a sequence count, which is managed per APID via the `getApidSeqCount` port.

The component uses packet type ('pktType') passed in the `FrameContext` (0 = Telemetry (reporting), 1 = Command).

The component supports an optional Secondary Header Flag (`hasSecHdr`) that can be set via the `FrameContext` passed to the `dataIn` port. This flag defaults to `false` (no secondary header) but can be configured per packet to indicate the presence of a secondary header.

The component also supports configurable Sequence Flags (`sequenceFlags`) via the `FrameContext`. These 2-bit flags indicate the segmentation state of the user data and default to `0x3` (unsegmented). The flags can be set to:
- `0x0` (0b00) - Continuation segment of a segmented packet
- `0x1` (0b01) - First segment of a segmented packet
- `0x2` (0b10) - Last segment of a segmented packet
- `0x3` (0b11) - Unsegmented (complete user data in single packet)

### 3.5. Port Handlers

#### Buffer Allocation Failure

If the frame buffer cannot be allocated (the allocator returns an invalid buffer or one smaller than requested), the packet is dropped: the `NoBufferAvailable` event is emitted, any valid-but-undersized buffer is deallocated, the input data is returned on `dataReturnOut`, and a single `Fw::Success::SUCCESS` is emitted on `comStatusOut`. Per the [Framer Status Protocol](../../../../docs/reference/communication-adapter-interface.md#framer-status-protocol), a message that produces zero frames must still be acknowledged with `SUCCESS`, otherwise the upstream `Svc::ComQueue` would wait forever for a status that the downstream components never produce. Because each `SUCCESS` immediately re-arms `Svc::ComQueue`, a sustained allocation failure drains and drops the whole ComQueue backlog at the ComQueue thread's rate instead of stalling it. `NoBufferAvailable` is throttled after 5 emissions and is never cleared by this component, so the allocator's own counters (e.g. `Svc::BufferManager` `NoBuffs`) are the durable indicator of how many packets were dropped.

### 3.6. CCSDS Header Fields

For each Space Packet generated, the `Svc::Ccsds::SpacePacketFramer` will populate the CCSDS Space Packet Primary Header fields as follows:

| Field | Value | Notes |
|---|---|---|
| Version Number | 000 | As per protocol 4.1.3.2 |
| Packet Type | Uses `pktType` passed in the `context` argument (defaults to `0`, Telemetry) | `SppPacketType.SPP_TELEMETRY` (0) or `SPP_COMMAND` (1), as per 4.1.3.3.2; `Svc::ComQueue` leaves the default |
| Secondary Header Flag | Uses value passed in the `context` argument | Presence of secondary header are defined in `config/ComCfg.fpp` |
| Application Process Identifier (APID) | Uses value passed in the `context` argument | Project APIDs are defined in `config/ComCfg.fpp` |
| Sequence Flags | Uses value passed in the `context` argument (defaults to `0b11` Unsegmented) | Indicates segmentation state: 0b00=Continuation, 0b01=First, 0b10=Last, 0b11=Unsegmented |
| Packet Sequence Count | Incremented for each packet, unique count per APID | Managed externally by a [`Svc::Ccsds::ApidManager`](../../ApidManager/docs/sdd.md) |
| Packet Data Length | Set to the length of the passed in data | Calculated based on the length of the data received on `dataIn` |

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
| `NoBufferAvailable` | `warning high` | Failed to allocate a packet buffer: packet dropped | - |

## 5. Example Uses

The following diagram shows one packet framed into a Space Packet. The participants other than `spacePacketFramer` stand for whatever a deployment connects to the named ports.

```mermaid
sequenceDiagram
    participant up as Packet source
    participant spf as spacePacketFramer
    participant bm as Buffer manager
    participant apid as APID manager
    participant down as Downstream framer
    up->>spf: Packet P with context [dataIn]
    spf->>bm: Allocate header size + size of P [bufferAllocate]
    bm-->>spf: Buffer S
    alt S invalid or too small
        spf->>spf: event NoBufferAvailable [logOut]
        opt S valid
            spf->>bm: Deallocate S [bufferDeallocate]
        end
        spf->>up: Return P [dataReturnOut]
        spf->>up: SUCCESS [comStatusOut]
    else S large enough
        spf->>apid: APID from context [getApidSeqCount]
        apid-->>spf: Sequence count
        spf->>spf: Serialize header and P into S
        spf->>down: Space Packet S [dataOut]
        spf->>up: Return P [dataReturnOut]
        down->>spf: Return S [dataReturnIn]
        spf->>bm: Deallocate S [bufferDeallocate]
        down->>spf: Status [comStatusIn]
        spf->>up: Status [comStatusOut]
    end
```

## 6. Idiosyncrasies

The table lists the violations, simplifications and assumptions of this component that may not be fully compliant with CCSDS 133.0-B-2.

| Standard clause | Kind | Description | Code |
|---|---|---|---|
| 4.1.2.1 | Simplification | A Packet Data Field of 65536 octets is not supported; the component asserts above 65535 octets. | `SpacePacketFramer.cpp:77` |
| 4.1.3.3.3.2, 4.2.2.3 | Assumption | The Secondary Header Flag is copied from the context; no Packet Secondary Header is added, so the caller must place it at the start of the data. | `SpacePacketFramer.cpp:63`, `SpacePacketFramer.cpp:90` |
| 4.1.3.4.2.3 | Assumption | The Sequence Flags are copied from the context and are not forced to `11`. | `SpacePacketFramer.cpp:71-75` |
| 4.1.3.4.3.2 | Simplification | The Packet Name option is not supported; the field always holds the count returned on `getApidSeqCount`. | `SpacePacketFramer.cpp:70-75` |
| 4.1.3.3.3.4, 4.1.3.3.4.4 | Assumption | The idle APID is not treated specially: the context can request a packet with the idle APID and any Secondary Header Flag. | `SpacePacketFramer.cpp:58-68` |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/SpacePacketFramer/checks/index.html)
