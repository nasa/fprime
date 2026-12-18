# Svc::FprimeFramer

## 1. Introduction

`Svc::FprimeFramer` is a passive component.
The `Svc::FprimeFramer` is an implementation of the [FramerInterface](../../Interfaces/docs/sdd.md) for the F Prime protocol. 

It receives data (an F´ packet) on input and produces an [F´ frame](../../FprimeProtocol/docs/sdd.md) on its output port as a result. Please refer to the [F Prime frame specification](../../FprimeProtocol/docs/sdd.md) for details on the frame format.

It is designed to receive packets from a [`Svc::ComQueue`](../../ComQueue/docs/sdd.md) and passes frames to a [Communications Adapter](../../Interfaces/docs/sdd.md), such as a Radio manager component or [`Svc::ComStub`](../../ComStub/docs/sdd.md), for transmission on the wire.

## 2. Requirements

| Name | Description | Validation |
|---|---|---|
| SVC-FPRIME_FRAMER-001 | `Svc::FprimeFramer` shall accept data buffers (packets) stored in `Fw::Buffer` through its `dataIn` input port | Unit Test |
| SVC-FPRIME_FRAMER-002 | `Svc::FprimeFramer` shall emit one F Prime frame on its `dataOut` output port for each packet received on `dataIn` input port | Unit Test |
| SVC-FPRIME_FRAMER-003 | `Svc::FprimeFramer` shall emit F Prime frames that conforms to the [F´ frame specification](../../FprimeProtocol/docs/sdd.md) | Unit Test |
| SVC-FPRIME_FRAMER-004 | `Svc::FprimeFramer` shall pass through all `Fw.SuccessCondition` received on `comStatusIn` to `comStatusOut`, including the initial start-up `Fw::Success::SUCCESS`, per-message statuses, and any recovery `Fw::Success::SUCCESS` after a `Fw::Success::FAILURE`, per the [Framer Status Protocol](../../../docs/reference/communication-adapter-interface.md#framer-status-protocol) | Unit Test |
| SVC-FPRIME_FRAMER-005 | `Svc::FprimeFramer` shall emit exactly one `Fw::Success::SUCCESS` on `comStatusOut` when a packet received on `dataIn` produces no frame because a frame buffer could not be allocated, per the [Framer Status Protocol](../../../docs/reference/communication-adapter-interface.md#framer-status-protocol) | Unit Test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| [F´ frame specification](../../FprimeProtocol/docs/sdd.md) | - | Protocol specification | Frame format (SVC-FPRIME_FRAMER-003) |
| [Framer Status Protocol](../../../docs/reference/communication-adapter-interface.md#framer-status-protocol) | - | Protocol specification | Status pass-through and acknowledgement (SVC-FPRIME_FRAMER-004, SVC-FPRIME_FRAMER-005) |

## 3. Design

### 3.1. Component Diagram

![Component Svc.FprimeFramer](img/FprimeFramer.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `dataIn` | `sync input` | `Svc.ComDataWithContext` | Port to receive data to frame, in a Fw::Buffer with optional context | SVC-FPRIME_FRAMER-001, SVC-FPRIME_FRAMER-002, SVC-FPRIME_FRAMER-005 |
| `dataOut` | `output` | `Svc.ComDataWithContext` | Port to output framed data, with optional context, for follow-up framing | SVC-FPRIME_FRAMER-002, SVC-FPRIME_FRAMER-003 |
| `dataReturnIn` | `sync input` | `Svc.ComDataWithContext` | Port to receive back ownership of buffer sent out of `dataOut` | - |
| `dataReturnOut` | `output` | `Svc.ComDataWithContext` | Port to return ownership of buffer received on `dataIn` | - |
| `comStatusIn` | `sync input` | `Fw.SuccessCondition` | Port receiving the status from the downstream communication adapter | SVC-FPRIME_FRAMER-004 |
| `comStatusOut` | `output` | `Fw.SuccessCondition` | Port indicating the status of framer to the upstream `Svc::ComQueue` | SVC-FPRIME_FRAMER-004, SVC-FPRIME_FRAMER-005 |
| `bufferAllocate` | `output` | `Fw.BufferGet` | Allocate the buffer for the frame | SVC-FPRIME_FRAMER-002, SVC-FPRIME_FRAMER-005 |
| `bufferDeallocate` | `output` | `Fw.BufferSend` | Deallocate the frame buffer | - |
| `timeCaller` | `time get` | `Fw.Time` | Get time for events | - |
| `logTextOut` | `text event` | `Fw.LogText` | Send text events | - |
| `logOut` | `event` | `Fw.Log` | Send events | - |

### 3.3. State

This component holds no state.

### 3.4. Configuration and Setup

This component has no configuration constants and no setup function.

### 3.5. Port Handlers

The `Svc::FprimeFramer` receives data packets of type `Svc.ComDataWithContext`. This type contains both a `Fw::Buffer` containing the packet data, and a `context: FrameContext` that contains contextual information about the data packet (such as an APID). The framer passes the `context` through unchanged and always returns the original data packet `Fw::Buffer` to its sender on `dataReturnOut`; in the default configuration `Svc::ComQueue` uses the returned `context` to decide whether the buffer came from its Fw::Buffer queue (as opposed to its ComPacket queue).

On receiving a data packet, the `Svc::FprimeFramer` performs the following actions:

1. Allocates a new _`outBuffer`_ (of type `Fw::Buffer`) to hold the F´ frame, of size _`size(dataPacket) + size(FprimeHeader) + size(FprimeTrailer)`_
2. Serializes the F´ start word (`0xDEADBEEF`) and length token (`size(dataPacket)`) into _`outBuffer`_
3. Serializes the F´ packet data into _`outBuffer`_
4. Computes and serializes a CRC32 checksum into _`outBuffer`_
5. Emits the _`outBuffer`_ on the `dataOut` output port. Ownership of _`outBuffer`_ is handed to the receiver
6. Transfer ownership of input _`dataPacket`_ to the `dataReturnOut` port. This usually should be connected to the same component that sent the original packet to `dataIn`.

If the allocation in step 1 fails (the allocator returns an invalid buffer or one smaller than requested), the frame is dropped: the `NoBufferAvailable` event is emitted, any valid-but-undersized buffer is deallocated, the input _`dataPacket`_ is returned on `dataReturnOut`, and a single `Fw::Success::SUCCESS` is emitted on `comStatusOut`. Per the [Framer Status Protocol](../../../docs/reference/communication-adapter-interface.md#framer-status-protocol), a message that produces zero frames must still be acknowledged with `SUCCESS`, otherwise the upstream `Svc::ComQueue` would wait forever for a status that the communication adapter never produces.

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
| `NoBufferAvailable` | warning high | No buffer was available to hold the frame, which was dropped | - |

## 5. Example Uses

The `Svc::FprimeFramer` component is used in the downlink stack of many reference F´ applications such as [the tutorials source code](https://github.com/fprime-community#tutorials).

The following diagram shows one packet framed into an F´ frame. The participants other than `fprimeFramer` stand for whatever a deployment connects to the named ports.

```mermaid
sequenceDiagram
    participant up as Packet source
    participant fr as fprimeFramer
    participant bm as Buffer manager
    participant com as Communications adapter
    up->>fr: Packet P with context [dataIn]
    fr->>bm: Allocate header + size of P + trailer [bufferAllocate]
    bm-->>fr: Buffer F
    alt F invalid or too small
        fr->>fr: event NoBufferAvailable [logOut]
        opt F valid
            fr->>bm: Deallocate F [bufferDeallocate]
        end
        fr->>up: Return P [dataReturnOut]
        fr->>up: SUCCESS [comStatusOut]
    else F large enough
        fr->>fr: Serialize header, P and CRC into F
        fr->>com: Frame F [dataOut]
        fr->>up: Return P [dataReturnOut]
        com->>fr: Return F [dataReturnIn]
        fr->>bm: Deallocate F [bufferDeallocate]
        com->>fr: Status [comStatusIn]
        fr->>up: Status [comStatusOut]
    end
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| None | None |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/FprimeFramer/checks/index.html)
