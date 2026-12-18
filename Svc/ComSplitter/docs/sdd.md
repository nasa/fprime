# Svc::ComSplitter

## 1. Introduction

`Svc::ComSplitter` is a passive component. The ComSplitter component duplicates a stream of `Fw::Com` buffers to multiple consumers. Each Com buffer received on its input port is copied and forwarded to every connected output port. A typical use is fanning a single downlink stream out to several sinks, for example a radio path and an on-board logger such as [`Svc::ComLogger`](../../ComLogger/docs/sdd.md).

## 2. Requirements

| Name | Description | Validation |
|---|---|---|
| SVC-COMSPLITTER-001 | The ComSplitter component shall forward each Com buffer received on `comIn` to every connected `comOut` port | unit test |
| SVC-COMSPLITTER-002 | The ComSplitter component shall pass a copy of the buffer to each output so that consumers cannot affect one another | unit test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

![Component Svc.ComSplitter](img/ComSplitter.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `comIn` | `sync input` | `Fw.Com` | Com buffer stream to split | SVC-COMSPLITTER-001, SVC-COMSPLITTER-002 |
| `comOut` | `output [5]` | `Fw.Com` | Duplicated Com buffer stream | SVC-COMSPLITTER-001, SVC-COMSPLITTER-002 |

### 3.3. State

This component holds no state.

### 3.4. Configuration and Setup

This component has no configuration constants and no setup function.

### 3.5. Port Handlers

The ComSplitter is a passive component. The `comIn` handler executes synchronously on the caller's thread: it iterates over the `comOut` output port array (5 ports) and, for each connected port, invokes it with a copy of the incoming `Fw::ComBuffer`. The context value forwarded to consumers is always 0. The handler asserts only that the `comOut` port array is not empty; an unconnected output port is skipped, so with no output port connected the buffer is dropped without any report.

## 4. Ground Interface

The component has no commands, events, telemetry, or parameters.

### 4.1. Commands

This component has no commands.

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

This component has no telemetry.

### 4.4. Events

This component has no events.

## 5. Example Uses

1. **Instantiate** the component in the topology.
2. **Connect** the source Com stream to `comIn`.
3. **Connect** up to 5 consumers to elements of `comOut`; unconnected elements are skipped.

The sequence below shows one Com buffer split to the connected consumers.

```mermaid
sequenceDiagram
    participant Source as Com source
    participant ComSplitter
    participant Consumer as comOut consumers
    Source->>ComSplitter: comIn (data, context)
    loop each connected comOut index
        ComSplitter->>Consumer: comOut[i] (copy of data, context 0)
    end
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| None | None |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

## Change Log

| Date | Description |
|---|---|
| 2026-08-10 | Initial SDD |

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/ComSplitter/checks/index.html)
