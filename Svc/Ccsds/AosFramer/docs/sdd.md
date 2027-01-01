# Svc::Ccsds::AosFramer

## 1. Introduction

`Svc::Ccsds::AosFramer` is a passive component. The `Svc::Ccsds::AosFramer` is an implementation of the [FramerInterface](../../../Interfaces/docs/sdd.md) for the CCSDS [AOS Space Data Link Protocol](https://ccsds.org/wp-content/uploads/gravity_forms/5-448e85c647331d9cbaf66c096458bdd5/2026/07/732x0b5ec1.pdf).

It receives payload data (such as a Space Packet or Encapsulation Packet) on input and produces a AOS frame on its output port as a result. Please refer to the CCSDS [AOS specification (CCSDS 732.0-B-5)](https://ccsds.org/wp-content/uploads/gravity_forms/5-448e85c647331d9cbaf66c096458bdd5/2026/07/732x0b5ec1.pdf) for details on the frame format and protocol.

The `Svc::Ccsds::AosFramer` is designed to work in the common F Prime telemetry stack, receiving data from an upstream [`Svc::ComQueue`](../../../ComQueue/docs/sdd.md) and passing frames to a [Communications Adapter](../../../Interfaces/docs/sdd.md), such as a Radio manager component or [`Svc::ComStub`](../../../ComStub/docs/sdd.md), for transmission on the wire. It is commonly coupled with the [`Svc::Ccsds::SpacePacketFramer`](../../SpacePacketFramer/docs/sdd.md) to wrap CCSDS Space Packets into AOS frames.

## 2. Requirements

| Name | Description | Validation |
|---|---|---|
| SVC-CCSDS-AOS-FRAMER-001 | The AosFramer shall implement the `Svc.Framer` interface. | Inspection |
| SVC-CCSDS-AOS-FRAMER-002 | The AosFramer shall emit on `dataOut` AOS Transfer Frames of the fixed frame size set by `configure`, which defaults to `ComCfg::AosMaxFrameFixedSize`. | Unit Test |
| SVC-CCSDS-AOS-FRAMER-003 | The AosFramer shall populate the AOS Transfer Frame Primary Header with the AOS Transfer Frame Version Number, the configured Spacecraft Identifier, and the Virtual Channel Identifier passed in the `context` on `dataIn`. | Unit Test |
| SVC-CCSDS-AOS-FRAMER-004 | The AosFramer shall increment the Virtual Channel Frame Count by one for each frame and wrap the 24-bit count extended by the 4-bit Virtual Channel Frame Count Cycle to zero after 2^28 frames. | Unit Test |
| SVC-CCSDS-AOS-FRAMER-005 | The AosFramer shall set the M_PDU First Header Pointer to the offset of the first packet that starts in the frame, or to `0xFFFF` when no packet starts in the frame. | Unit Test |
| SVC-CCSDS-AOS-FRAMER-006 | The AosFramer shall pack successive packets received on `dataIn` into the same frame while space remains in the M_PDU Packet Zone. | Unit Test |
| SVC-CCSDS-AOS-FRAMER-007 | The AosFramer shall split a packet that does not fit in the remaining M_PDU Packet Zone and continue it in the following frames, packing the next part once the emitted frame has been returned on `dataReturnIn` and `Fw::Success::SUCCESS` has been received for it on `comStatusIn`. | Unit Test |
| SVC-CCSDS-AOS-FRAMER-008 | When the `sendNow` flag of the `dataIn` context is set, and at least 7 bytes of the M_PDU Packet Zone remain after packing, the AosFramer shall fill the remaining M_PDU Packet Zone with one Space Packet Protocol idle packet and emit the frame. | Unit Test |
| SVC-CCSDS-AOS-FRAMER-009 | When the Frame Error Control Field is enabled by `configure`, the AosFramer shall write a CRC-16 computed over the rest of the frame into the last two bytes of the frame. | Inspection |
| SVC-CCSDS-AOS-FRAMER-010 | The AosFramer shall return ownership of each buffer received on `dataIn` through `dataReturnOut` once all of its bytes have been packed into a frame. | Inspection |
| SVC-CCSDS-AOS-FRAMER-011 | The AosFramer shall assert when data arrives on `dataIn` while its frame buffer is outstanding or while bytes of a previous packet are still to be packed, when `Fw::Success::SUCCESS` arrives on `comStatusIn` for a frame that left packet bytes to be packed and has not been returned, and when a buffer returned on `dataReturnIn` is not its frame buffer. | Unit Test |
| SVC-CCSDS-AOS-FRAMER-012 | The AosFramer shall pass each status received on `comStatusIn` to `comStatusOut` unchanged when `comStatusOut` is connected, except an `Fw::Success::SUCCESS` received while bytes of a split packet are still to be packed, which it shall not forward. | Unit Test |
| SVC-CCSDS-AOS-FRAMER-013 | The AosFramer shall emit `Fw::Success::SUCCESS` on `comStatusOut`, when it is connected, after packing a packet, or the last bytes of a split packet, that leaves the frame not full, so that each `dataIn` yields exactly one `Fw::Success::SUCCESS` on `comStatusOut` whatever the number of frames emitted for it. | Unit Test |
| SVC-CCSDS-AOS-FRAMER-014 | The AosFramer shall assert in `configure` when the frame size exceeds `ComCfg::AosMaxFrameFixedSize` or cannot hold the headers and trailer, when the Spacecraft Identifier exceeds 10 bits, when the Virtual Channel Identifier exceeds 6 bits, or when the idle Packet Version Number bitfield is not exactly `PvnBitfield::SPP_MASK`. | Inspection |
| SVC-CCSDS-AOS-FRAMER-015 | When the `sendNow` flag of the `dataIn` context is set, and 1 to 6 bytes of the M_PDU Packet Zone remain after packing, the AosFramer shall fill the remaining M_PDU Packet Zone with the leading bytes of a 7-byte Space Packet Protocol idle packet and emit the frame. | Unit Test |
| SVC-CCSDS-AOS-FRAMER-016 | The AosFramer shall place the remaining bytes of the 7-byte idle packet of SVC-CCSDS-AOS-FRAMER-015 at the start of the M_PDU Packet Zone of the next frame once the emitted frame has been returned on `dataReturnIn` and `Fw::Success::SUCCESS` has been received for it on `comStatusIn`, and shall not emit that next frame for these bytes alone. | Unit Test |
| SVC-CCSDS-AOS-FRAMER-017 | The AosFramer shall assert in `configure` when the idle Packet Version Number bitfield selects the Encapsulation Packet Protocol, alone or together with the Space Packet Protocol. | Unit Test |
| SVC-CCSDS-AOS-FRAMER-018 | The AosFramer shall idle-fill, per SVC-CCSDS-AOS-FRAMER-008 and SVC-CCSDS-AOS-FRAMER-015, the frame that receives the last bytes of a split packet whose `dataIn` context had the `sendNow` flag set. | Unit Test |
| SVC-CCSDS-AOS-FRAMER-019 | The AosFramer shall assert when the Virtual Channel Identifier in the `context` of `dataIn` or `dataReturnIn` differs from the Virtual Channel Identifier passed to `configure`. | Inspection |
| SVC-CCSDS-AOS-FRAMER-020 | The AosFramer shall not return its internal idle packet buffer on `dataReturnOut`. | Inspection |
| SVC-CCSDS-AOS-FRAMER-021 | The AosFramer shall frame data as AOS Transfer Frames per CCSDS 732.0-B-5 (AOS Space Data Link Protocol), with Idle Packets per CCSDS 133.0-B-2 (Space Packet Protocol), subject to the deviations listed under Idiosyncrasies. | Inspection |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| [AOS Space Data Link Protocol](https://ccsds.org/wp-content/uploads/gravity_forms/5-448e85c647331d9cbaf66c096458bdd5/2026/07/732x0b5ec1.pdf) | CCSDS 732.0-B-5 (October 2025) | Standard | AOS Transfer Frame and M_PDU format, sending-end procedures (Section 4) |
| [Space Packet Protocol](https://ccsds.org/Pubs/133x0b2e2.pdf) | CCSDS 133.0-B-2 (June 2020) | Standard | Idle Packet format (Section 4.1) |

## 3. Design

### 3.1. Component Diagram

![Component Svc.Ccsds.AosFramer](img/AosFramer.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `dataIn` | `sync input` | `Svc.ComDataWithContext` | Receives data to frame, in a Fw::Buffer with optional context | SVC-CCSDS-AOS-FRAMER-001, SVC-CCSDS-AOS-FRAMER-003, SVC-CCSDS-AOS-FRAMER-006, SVC-CCSDS-AOS-FRAMER-008, SVC-CCSDS-AOS-FRAMER-010, SVC-CCSDS-AOS-FRAMER-011, SVC-CCSDS-AOS-FRAMER-015, SVC-CCSDS-AOS-FRAMER-018, SVC-CCSDS-AOS-FRAMER-019, SVC-CCSDS-AOS-FRAMER-021 |
| `dataOut` | `output` | `Svc.ComDataWithContext` | Outputs framed data with optional context | SVC-CCSDS-AOS-FRAMER-001, SVC-CCSDS-AOS-FRAMER-002, SVC-CCSDS-AOS-FRAMER-003, SVC-CCSDS-AOS-FRAMER-004, SVC-CCSDS-AOS-FRAMER-005, SVC-CCSDS-AOS-FRAMER-007, SVC-CCSDS-AOS-FRAMER-008, SVC-CCSDS-AOS-FRAMER-009, SVC-CCSDS-AOS-FRAMER-015, SVC-CCSDS-AOS-FRAMER-016, SVC-CCSDS-AOS-FRAMER-018, SVC-CCSDS-AOS-FRAMER-021 |
| `dataReturnOut` | `output` | `Svc.ComDataWithContext` | Returns ownership of the incoming Fw::Buffer to its sender once framing is handled | SVC-CCSDS-AOS-FRAMER-001, SVC-CCSDS-AOS-FRAMER-010, SVC-CCSDS-AOS-FRAMER-020 |
| `dataReturnIn` | `sync input` | `Svc.ComDataWithContext` | Receives buffer from a deallocate call in a ComDriver component | SVC-CCSDS-AOS-FRAMER-001, SVC-CCSDS-AOS-FRAMER-007, SVC-CCSDS-AOS-FRAMER-011, SVC-CCSDS-AOS-FRAMER-016, SVC-CCSDS-AOS-FRAMER-019 |
| `comStatusIn` | `sync input` | `Fw.SuccessCondition` | Receives status from downstream communication adapter per the [Communication Adapter Protocol](../../../../docs/reference/communication-adapter-interface.md#communication-adapter-protocol) | SVC-CCSDS-AOS-FRAMER-001, SVC-CCSDS-AOS-FRAMER-007, SVC-CCSDS-AOS-FRAMER-011, SVC-CCSDS-AOS-FRAMER-012, SVC-CCSDS-AOS-FRAMER-016, SVC-CCSDS-AOS-FRAMER-018 |
| `comStatusOut` | `output` | `Fw.SuccessCondition` | Sends status to upstream `Svc::ComQueue`, one `SUCCESS` per `dataIn`, per the [Framer Status Protocol](../../../../docs/reference/communication-adapter-interface.md#framer-status-protocol) | SVC-CCSDS-AOS-FRAMER-001, SVC-CCSDS-AOS-FRAMER-012, SVC-CCSDS-AOS-FRAMER-013 |
| `timeCaller` | `time get` | `Fw.Time` | Gets the time tag for events and telemetry | - |
| `logTextOut` | `text event` | `Fw.LogText` | Sends events as text | - |
| `logOut` | `event` | `Fw.Log` | Sends events | - |
| `tlmOut` | `telemetry` | `Fw.Tlm` | Sends telemetry channels | - |
| `prmGetOut` | `param get` | `Fw.PrmGet` | Gets parameter values | - |
| `prmSetOut` | `param set` | `Fw.PrmSet` | Saves parameter values | - |

### 3.3. State

State is held in the member variables declared in [`AosFramer.hpp`](../AosFramer.hpp).

### 3.4. Configuration and Setup

The AOS protocol specifies a fixed frame size. The maximum for all AOS framers can be configured in the `config/ComCfg.fpp` file. Individual AOS Framer instances can have their frame size overridden via the `configure` function.

The setup behavior traces to the requirements as follows:

| Setup item | Behavior | Requirements |
|---|---|---|
| `configure()` | Asserts on a frame size, Spacecraft Identifier or Virtual Channel Identifier outside its limits, or on an idle Packet Version Number bitfield other than `PvnBitfield::SPP_MASK` | SVC-CCSDS-AOS-FRAMER-014, SVC-CCSDS-AOS-FRAMER-017 |

### 3.5. Port Handlers

The `Svc::Ccsds::AosFramer` uses an internal (member) buffer to hold the fixed size frame. The buffer **must** be returned to the AosFramer via the `dataReturnIn` port once it has been used or consumed. When the buffer returns to the AosFramer it will reuse the buffer for the next frame. Should a component want to use the frame data past the time it is returned to the AosFramer, data should be copied before the original buffer is returned to the AosFramer via the `dataReturnIn` port.

A packet that does not fit in the current frame is continued from `comStatusIn`, not from `dataReturnIn`. The `Fw::Success::SUCCESS` for a frame that left packet bytes to be packed is consumed: the AosFramer packs the next part of the packet into the returned frame buffer and either emits the next frame, or, when the frame is not full, emits the single `Fw::Success::SUCCESS` for that `dataIn` on `comStatusOut`. The downstream component must therefore return the frame on `dataReturnIn` before reporting its status on `comStatusIn`, as the Communication Adapter Protocol requires. An `Fw::Success::FAILURE` is always passed through; the remaining bytes are packed when the next `Fw::Success::SUCCESS` arrives.

### 3.6. AOS Framing Support

The AOS Framer and Deframer support the following subset of CCSDS AOS SDL:

* Single, port context driven virtual channel
* Space Data Link Security (SDLS) disabled
* Frame Header Error Control Field is disabled
* Transfer Frame Insert Zone is disabled
* Transfer Frame Data Field is driven by the per-instance frame size passed to `configure` at runtime (bounded by the compile-time `ComCfg::AosMaxFrameFixedSize`)
* This component only supports the Virtual Channel Packet (VCP) service, using Multiplexing Protocol Data Units (M_PDU)
* Operational Control Field is disabled
* Frame Error Control Field is configurable per instance via `configure`
* This component supports packing multiple CCSDS Recognized packets (i.e. Space Packet Protocol or Encapsulation Packet Protocol) into one AOS SDL Frame. It also supports striping a single packet across multiple frames. Extra space is padded with idle packets.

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

The diagram below shows the main operation: a packet received on `dataIn` is packed into the current frame, and the frame is emitted once it is full.

```mermaid
sequenceDiagram
    participant up as Upstream component
    participant aos as AosFramer
    participant down as Downstream component
    up->>aos: dataIn(data, context)
    opt no packet has started in this frame yet
        aos->>aos: write AOS and M_PDU headers
    end
    aos->>aos: pack packet bytes into the frame
    opt all bytes of the packet packed
        aos->>up: dataReturnOut(data, context)
    end
    opt context sendNow set and frame not full
        aos->>aos: fill remaining space with an idle packet
    end
    alt frame full
        aos->>aos: compute Frame Error Control Field when enabled
        aos->>down: dataOut(frame, context)
        down->>aos: dataReturnIn(frame, context)
        aos->>aos: take frame ownership
        down->>aos: comStatusIn(condition)
        alt condition is SUCCESS and packet bytes are outstanding
            aos->>aos: pack outstanding bytes, then repeat from the sendNow check
        else
            aos->>up: comStatusOut(condition)
        end
    else frame not full
        aos->>up: comStatusOut(SUCCESS)
    end
```

## 6. Idiosyncrasies

The table lists the violations, simplifications and assumptions of this component that may not be fully compliant with CCSDS 732.0-B-5.

| Standard clause | Kind | Description | Code |
|---|---|---|---|
| 4.2.5 | Simplification | One Virtual Channel per instance; Virtual Channel multiplexing is not implemented. | `AosFramer.hpp:163`, `AosFramer.cpp:149-159` |
| 4.1.4.1.3 | Simplification | Only M_PDUs are produced; B_PDUs and VCA_SDUs are not supported. | `AosFramer.cpp:213-233` |
| 4.1.4.2.3.4, 4.1.4.1.5 | Violation | There is no release time: a partly filled frame is held until later data fills it, and neither an M_PDU with only Idle Data (First Header Pointer `0xFFFE`) nor an OID Transfer Frame is generated. | `AosFramer.cpp:243-280` |
| 4.1.4.2.3.4 | Simplification | Idle fill is written only when the context `sendNow` flag is set and always uses Space Packet Idle Packets; Encapsulation Idle Packets are not generated and `configure` rejects their selection. | `AosFramer.cpp:46-48`, `AosFramer.cpp:289-302`, `AosFramer.cpp:394-453` |
| 4.1.2.5.2 | Simplification | The Replay Flag is always 0. | `AosFramer.cpp:175-189` |
| 4.1.2.5.3 | Simplification | The Virtual Channel Frame Count Cycle is always used; its Use Flag is always 1. | `AosFramer.cpp:179-180`, `AosFramer.cpp:187-189` |
| 4.1.2.6 | Simplification | The Frame Header Error Control field is not generated. | `AosFramer.cpp:161-211` |
| 4.1.3 | Simplification | The Transfer Frame Insert Zone is not supported; the M_PDU header follows the Primary Header. | `AosFramer.cpp:228` |
| 4.1.5 | Simplification | The Operational Control Field is not supported. | `AosFramer.cpp:235-237` |
| Section 6 | Simplification | The Space Data Link Security (SDLS) option is not supported: no Security Header or Trailer is written. | `AosFramer.cpp:235-237` |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosFramer/checks/index.html)
