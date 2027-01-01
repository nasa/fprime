# Svc::FprimeRouter

## 1. Introduction

`Svc::FprimeRouter` is a passive component.
The `Svc::FprimeRouter` component routes F´ packets (such as command or file packets) to other components.

The `Svc::FprimeRouter` component receives F´ packets (as [Fw::Buffer](../../../Fw/Buffer/docs/sdd.md) objects) and routes them to other components through synchronous port calls. The input port of type `Svc.ComDataWithContext` passes this Fw.Buffer object along with optional context data which can help for routing. Routing is driven by the APID carried in this context data (`context.get_apid()`), which the deframing stack sets from the packet type.

The `Svc::FprimeRouter` component supports `Fw::ComPacketType::FW_PACKET_COMMAND` and `Fw::ComPacketType::FW_PACKET_FILE` packet types. Unknown packet types are forwarded on the `unknownDataOut` port, which a project-specific component can connect to for custom routing.

About memory management, buffers sent by `Svc::FprimeRouter` on the `fileOut` and `unknownDataOut` ports are passed through directly without copying. Receivers of these buffers **must** return them to `Svc::FprimeRouter` through the `fileBufferReturnIn` port when finished processing. The original buffer is not returned to the deframer until this happens.

## 2. Requirements

| Name | Description | Rationale | Validation |
|---|---|---|---|
SVC-ROUTER-001 | `Svc::FprimeRouter` shall route packets based on their packet type as indicated by the APID of the `ComCfg::FrameContext` received with the packet | Routing mechanism of the F´ comms protocol | Unit test |
SVC-ROUTER-002 | `Svc::FprimeRouter` shall route packets of type `Fw::ComPacketType::FW_PACKET_COMMAND` to the `commandOut` output port. | Routing command packets | Unit test |
SVC-ROUTER-003 | `Svc::FprimeRouter` shall route packets of type `Fw::ComPacketType::FW_PACKET_FILE` to the `fileOut` output port. | Routing file packets | Unit test |
SVC-ROUTER-004 | `Svc::FprimeRouter` shall route data that is neither `Fw::ComPacketType::FW_PACKET_COMMAND` nor `Fw::ComPacketType::FW_PACKET_FILE` to the `unknownDataOut` output port. | Allows for projects to provide custom routing for additional (project-specific) uplink data types | Unit test |
SVC-ROUTER-005 | `Svc::FprimeRouter` shall emit warning events if serialization errors occur during processing of incoming packets | Aid in diagnosing uplink issues | Unit test |
SVC-ROUTER-006 | `Svc::FprimeRouter` shall pass through buffers for `FW_PACKET_FILE` and unknown packet types without copying, and defer returning them to the deframer until they are returned via `fileBufferReturnIn` | Efficient memory management | Unit test |
SVC-ROUTER-007 | `Svc::FprimeRouter` shall return ownership of all buffers received on `dataIn` through `dataReturnOut` | Memory management | Unit test |
SVC-ROUTER-008 | `Svc::FprimeRouter` shall preserve the `ComCfg::FrameContext` received on `dataIn` and restore it on the corresponding `dataReturnOut`, including across the `fileOut`/`unknownDataOut` → `fileBufferReturnIn` round-trip | Allows a shared router to return buffers to the correct originating uplink path (e.g. by `vcId`) | Unit test |
SVC-ROUTER-009 | `Svc::FprimeRouter` shall emit a warning event and return the buffer with an empty context when the buffer-to-context table is full on hand-off, or when a returned buffer is not found in the table | Graceful degradation without loss of buffer ownership | Unit test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

![Component Svc.FprimeRouter](img/FprimeRouter.svg)

Special ports: `timeCaller` (time get), `logTextOut` (text event), `logOut` (event).

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `dataIn` | `guarded input` | `Svc.ComDataWithContext` | Receiving Fw::Buffer with context buffer from Deframer | SVC-ROUTER-001, SVC-ROUTER-007, SVC-ROUTER-008 |
| `dataReturnOut` | `output` | `Svc.ComDataWithContext` | Returning ownership of buffer received on `dataIn` | SVC-ROUTER-006, SVC-ROUTER-007, SVC-ROUTER-008, SVC-ROUTER-009 |
| `commandOut` | `output` | `Fw.Com` | Port for sending command packets as Fw::ComBuffers | SVC-ROUTER-002 |
| `fileOut` | `output` | `Fw.BufferSend` | Port for sending file packets as Fw::Buffer (ownership passed to receiver) | SVC-ROUTER-003, SVC-ROUTER-006, SVC-ROUTER-008 |
| `fileBufferReturnIn` | `sync input` | `Fw.BufferSend` | Receiving back ownership of buffer sent on `fileOut` and `unknownDataOut` | SVC-ROUTER-006, SVC-ROUTER-007, SVC-ROUTER-008, SVC-ROUTER-009 |
| `unknownDataOut` | `output` | `Svc.ComDataWithContext` | Port forwarding unknown data (useful for adding custom routing rules with a  project-defined router) | SVC-ROUTER-004, SVC-ROUTER-006, SVC-ROUTER-008 |
| `cmdResponseIn` | `sync input` | `Fw.CmdResponse` | Port receiving command responses (the handler does nothing) | - |
| `timeCaller` | `time get` | `Fw.Time` | Port for getting the time for events | - |
| `logTextOut` | `text event` | `Fw.LogText` | Port for emitting text events | - |
| `logOut` | `event` | `Fw.Log` | Port for emitting events | SVC-ROUTER-005, SVC-ROUTER-009 |

### 3.3. State

State is held in the member variables declared in [`FprimeRouter.hpp`](../FprimeRouter.hpp).

### 3.4. Configuration and Setup

The capacity of the buffer-to-context table is the constant `BufferContextTableSize` in `config/FprimeRouterCfg.fpp`:

```
constant BufferContextTableSize = 50
```

### 3.5. Port Handlers

The Ports table states what each handler does.

### 3.6. Custom Routing

The `Svc::FprimeRouter` component is designed to be extensible through the use of a project-specific router. The `unknownDataOut` port can be connected to a project-specific component that can receive all unknown packet types. This component can then implement custom handling of these unknown packets. After processing, the project-specific component shall return the received buffer to the `Svc::FprimeRouter` component through the `fileBufferReturnIn` port (named this way as it only receives file packets in the common use-case), which will return the buffer to the deframer.

### 3.7. Context Preservation

The `FrameContext` received on `dataIn` is restored on the matching `dataReturnOut` when the buffer's ownership is returned, so context (e.g. `vcId`) that arrived with a buffer survives the round-trip. This lets a shared router return buffers to their originating uplink path.

Command packets are returned immediately with their received context. `fileOut` and `unknownDataOut` are handled identically: `fileOut` carries only the buffer, `unknownDataOut` carries the buffer and context, and the return port `fileBufferReturnIn` carries only the buffer for both, so before handing a buffer off the router records the buffer→context association in a fixed-size table keyed by the buffer's data pointer, then restores it when the buffer returns on `fileBufferReturnIn`. Keeping the association in the router avoids forcing downstream consumers to handle a context they do not use.

The table capacity is set by `FprimeRouterCfg.BufferContextTableSize`. It bounds how many buffers can be handed off on `fileOut` and `unknownDataOut` awaiting return at once; size it to the buffer pool that feeds `dataIn`, which is the hard upper bound on outstanding buffers. A receiver may return a buffer from within the `fileOut` or `unknownDataOut` call, or later from a different thread than `dataIn` arrivals. `fileBufferReturnIn` is therefore a `sync input` port, since the component guard is held during those calls, and table access is serialized by a dedicated mutex that is never held across a port call. `dataReturnOut` may consequently be called from the `dataIn` thread and a returning thread at the same time; the component connected to it must accept concurrent calls.

The lookup keys on the returned buffer's data pointer, which relies on the standard contract that a consumer returns the same `Fw::Buffer` it was given (the buffers are drawn from a single uplink pool, so at most one outstanding buffer holds a given data pointer at a time). If a consumer returned a different or offset buffer, the lookup would miss and degrade as below rather than restore a wrong context.

If the table is full on hand-off, or a returned buffer is not found, the router emits a warning event and returns the buffer with an empty context.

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
| `SerializationError` | warning high | An error occurred while serializing a com buffer | SVC-ROUTER-005 |
| `DeserializationError` | warning high | An error occurred while deserializing a packet | - |
| `FileOutContextTableFull` | warning high | The buffer-to-context table was full when a buffer was handed off on fileOut. The buffer is still forwarded, but its context cannot be restored on return and will be returned empty. | SVC-ROUTER-009 |
| `UnknownDataOutContextTableFull` | warning high | The buffer-to-context table was full when a buffer was handed off on unknownDataOut. The buffer is still forwarded, but its context cannot be restored on return and will be returned empty. | SVC-ROUTER-009 |
| `BufferContextNotFound` | warning high | A buffer returned on fileBufferReturnIn was not found in the buffer-to-context table. The buffer is still returned, but with an empty context. | SVC-ROUTER-009 |

## 5. Example Uses

The `Svc::FprimeRouter` component is used in the uplink stack of many reference F´ application such as [the tutorials source code](https://github.com/fprime-community#tutorials).

### Typical Usage

In the canonical uplink communications stack, `Svc::FprimeRouter` is connected to a [Svc::CmdDispatcher](../../CmdDispatcher/docs/sdd.md) and a [Svc::FileUplink](../../FileUplink/docs/sdd.md) component, to receive Command and File packets respectively.

![uplink_stack](../../FprimeDeframer/docs/img/deframer_uplink_stack.png)

### Sequence Diagram

```mermaid
sequenceDiagram
    participant Def as Deframer
    participant Rtr as FprimeRouter
    participant Cmd as CmdDispatcher
    participant File as FileUplink
    Def ->> Rtr: dataIn (command packet, context)
    Rtr ->> Cmd: commandOut (Fw.ComBuffer)
    Rtr ->> Def: dataReturnOut (buffer, context)
    Def ->> Rtr: dataIn (file packet, context)
    Note over Rtr: save context keyed by buffer data pointer
    Rtr ->> File: fileOut (buffer)
    File ->> Rtr: fileBufferReturnIn (buffer)
    Note over Rtr: restore saved context
    Rtr ->> Def: dataReturnOut (buffer, context)
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| Event `DeserializationError` reports an error deserializing a packet | The event is declared but never emitted |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/FprimeRouter/checks/index.html)
