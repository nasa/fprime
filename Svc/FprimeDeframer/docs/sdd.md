# Svc::FprimeDeframer

## 1. Introduction

`Svc::FprimeDeframer` is a passive component.
The `Svc::FprimeDeframer` component receives F´ frames on its input port, takes off the header and trailer (sometimes referred to as "footer"), and passes the encapsulated payload to a downstream component (usually the [`Svc.FprimeRouter`](../../FprimeRouter/docs/sdd.md)).

Following the [F Prime Protocol frame specification](../../FprimeProtocol/docs/sdd.md), the `Svc::FprimeDeframer` validates the passed in `Fw.Buffer` to ensure it represents a valid frame (see [Frame validation](#frame-validation)), extract the payload from the frame, and outputs the payload on the `dataOut` output port.

## 2. Requirements

Requirement | Description | Rationale | Verification Method
----------- | ----------- | ----------| -------------------
SVC-DEFRAMER-001 | `Svc::FprimeDeframer` shall extract the payload field from input buffers that represent a valid F Prime frame as specified by the [F Prime Protocol](../../FprimeProtocol/docs/sdd.md) | Deframe valid frames and extract payload | Unit test |
SVC-DEFRAMER-002 | `Svc::FprimeDeframer` shall return ownership of input buffers that are not a valid F Prime frame as specified by the [F Prime Protocol](../../FprimeProtocol/docs/sdd.md) | Drop invalid frames | Unit test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| [F Prime Protocol](../../FprimeProtocol/docs/sdd.md) | - | Protocol specification | Frame format (SVC-DEFRAMER-001, SVC-DEFRAMER-002) |

## 3. Design

### 3.1. Component Diagram

The below diagram shows a typical configuration in which the `Svc::FprimeDeframer` can be used. This is the configuration used in the [the tutorials source code](https://github.com/fprime-community#tutorials). It is receiving accumulated frames from a [Svc::FrameAccumulator](../../FrameAccumulator/docs/sdd.md) and passes packets to a [Svc::FprimeRouter](../../FprimeRouter/docs/sdd.md) for routing to other components.

![./img/deframer_uplink_stack.png](./img/deframer_uplink_stack.png)

![Component Svc.FprimeDeframer](img/FprimeDeframer.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `dataIn` | `guarded input` | `Svc.ComDataWithContext` | Receives a frame for deframing | SVC-DEFRAMER-001, SVC-DEFRAMER-002 |
| `dataOut` | `output` | `Svc.ComDataWithContext` | Emits deframed data (F´ packets) | SVC-DEFRAMER-001 |
| `dataReturnIn` | `sync input` | `Svc.ComDataWithContext` | Receives ownership of the emitted data back | - |
| `dataReturnOut` | `output` | `Svc.ComDataWithContext` | Returns ownership of the input buffer back to the sender | SVC-DEFRAMER-002 |
| `timeCaller` | `time get` | `Fw.Time` | Gets the time for event time stamps | - |
| `logTextOut` | `text event` | `Fw.LogText` | Emits events as text | - |
| `logOut` | `event` | `Fw.Log` | Emits events | - |

### 3.3. State

This component holds no state.

### 3.4. Configuration and Setup

This component has no configuration constants and no setup function.

### 3.5. Port Handlers

The `Svc::FprimeDeframer` component is an implementation of the [DeframerInterface](../../Interfaces/docs/sdd.md) for the F´ communications protocol. It receives an F´ frame (in a [Fw::Buffer](../../../Fw/Buffer/docs/sdd.md) object) on its `dataIn` input port, modifies the input buffer to remove the header and trailer, and sends it out through its `dataOut` output port. 

Ownership of the buffer is transferred to the component connected to the `dataOut` output port. The input buffer is modified by subtracting the header and trailer size from the buffer's length, and offsetting the buffer's data pointer to point to the start of the packet data.

The `Svc::FprimeDeframer` does not support deframing multiple packets in a single frame (i.e. concatenated packets) as this is not supported by the F´ communications protocol.

#### Frame validation

The passed-in `data` field (of type `Fw::Buffer`) of the `Svc.ComDataWithContext` input port is validated for the following conditions:

- The buffer is large enough to contain the header and trailer
- The buffer starts with the F´ start word
- The buffer length is exactly equal to the frame size implied by the packet length field in the frame header
- The CRC field of the frame is equal to the CRC calculated over the frame header and payload

If any of these conditions are not met, the frame is dropped meaning no payload is passed to the output port and ownership of the input `Fw::Buffer` is returned via `dataReturnOut`.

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
| `InvalidBufferReceived` | warning high | An invalid frame was received (too short to be a frame) | - |
| `InvalidStartWord` | warning high | An invalid frame was received (start word is wrong) | - |
| `InvalidLengthReceived` | warning high | An invalid frame was received (length is wrong) | - |
| `InvalidChecksum` | warning high | An invalid frame was received (checksum mismatch) | - |
| `PayloadTooShort` | warning low | An invalid frame was received (not enough data to contain a valid FwPacketDescriptor type) | - |

## 5. Example Uses

The `Svc::FprimeDeframer` component is used in the uplink stack of many reference F´ application such as [the tutorials source code](https://github.com/fprime-community#tutorials).

```mermaid
sequenceDiagram
    participant Acc as Upstream component (e.g. FrameAccumulator)
    participant Def as FprimeDeframer
    participant Router as Downstream component (e.g. FprimeRouter)
    participant Events as Event log (logOut)
    Acc->>Def: dataIn(data, context)
    alt valid F Prime frame
        opt payload too short to hold a packet descriptor
            Def->>Events: PayloadTooShort
        end
        Def->>Router: dataOut(payload, context with APID when extracted)
        Router->>Def: dataReturnIn(data, context)
        Def->>Acc: dataReturnOut(data, context)
    else invalid frame
        Def->>Events: InvalidBufferReceived, InvalidStartWord, InvalidLengthReceived or InvalidChecksum
        Def->>Acc: dataReturnOut(data, context)
    end
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| `dataReturnOut` returns ownership of the input buffer | For a deframed packet the returned buffer is the one sent on `dataOut`: its data pointer is advanced past the frame header and its size is the payload size, not the buffer received on `dataIn` |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/FprimeDeframer/checks/index.html)
