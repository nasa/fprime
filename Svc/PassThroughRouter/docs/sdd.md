# Svc::PassThroughRouter

## 1. Introduction

`Svc::PassThroughRouter` is a passive component. The `Svc::PassThroughRouter` component is a direct pass through router for single custom route use cases.

The `Svc::PassThroughRouter` component receives F´ packets (as [Fw::Buffer](../../../Fw/Buffer/docs/sdd.md) objects) and passes them through to other components through synchronous port calls. The input port of type `Svc.ComDataWithContext` passes this Fw.Buffer object along with optional context data which is typically used for routing. The `Svc::PassThroughRouter` is intended to be used in cases where there is only a single route. The `Svc::PassThroughRouter` ignores the received context data and passes the Fw.Buffer through on the `allPacketsOut` port.

All buffers sent by `Svc::PassThroughRouter` on the `allPacketsOut` port are expected to be returned through the `allPacketsReturnIn` port. To satisfy the `dataReturnOut` port interface, the default context value is used when returning the buffer.

## 2. Requirements

| Name | Description | Validation |
|---|---|---|
| SVC-PASS_THROUGH_ROUTER-001 | `Svc::PassThroughRouter` shall route packets received on `dataIn` to the `allPacketsOut` output port. | Unit test |
| SVC-PASS_THROUGH_ROUTER-002 | `Svc::PassThroughRouter` shall return ownership of all buffers received on `dataIn` through `dataReturnOut` | Unit test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

![Component Svc.PassThroughRouter](img/PassThroughRouter.svg)

Special ports: `timeCaller` (time get), `logTextOut` (text event), `logOut` (event).

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `dataIn` | `sync input` | `Svc.ComDataWithContext` | Receiving Fw::Buffer with context buffer | SVC-PASS_THROUGH_ROUTER-001, SVC-PASS_THROUGH_ROUTER-002 |
| `dataReturnOut` | `output` | `Svc.ComDataWithContext` | Returning ownership of buffer received on `dataIn` | SVC-PASS_THROUGH_ROUTER-002 |
| `allPacketsOut` | `output` | `Fw.BufferSend` | Pass-through port for sending all packets received on `dataIn` | SVC-PASS_THROUGH_ROUTER-001 |
| `allPacketsReturnIn` | `sync input` | `Fw.BufferSend` | Receiving back ownership of buffer sent on `allPacketsOut` | SVC-PASS_THROUGH_ROUTER-002 |
| `timeCaller` | `time get` | `Fw.Time` | Gets the time for event time stamps | - |
| `logTextOut` | `text event` | `Fw.LogText` | Emits events as text (no events defined) | - |
| `logOut` | `event` | `Fw.Log` | Emits events (no events defined) | - |

### 3.3. State

This component holds no state.

### 3.4. Configuration and Setup

This component has no configuration constants and no setup function.

### 3.5. Port Handlers

#### dataIn

Admits every packet buffer. It sends the buffer on `allPacketsOut`; the context is not forwarded.

#### allPacketsReturnIn

Admits every buffer returned by the consumer of `allPacketsOut`. It returns the buffer on `dataReturnOut` with a default context.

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

```mermaid
sequenceDiagram
    participant Up as Upstream component (e.g. deframer)
    participant Router as PassThroughRouter
    participant Down as Packet consumer
    Up->>Router: dataIn(data, context)
    Router->>Down: allPacketsOut(buffer)
    Down->>Router: allPacketsReturnIn(buffer)
    Router->>Up: dataReturnOut(buffer, default context)
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| None | None |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/PassThroughRouter/checks/index.html)
