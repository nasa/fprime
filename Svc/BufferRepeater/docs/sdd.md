# Svc::BufferRepeater: Buffer Repeater (Passive Component)

## 1. Introduction

`Svc::BufferRepeater` is a passive component.
The BufferRepeater component is designed to take in an `Fw::buffer` port call and repeat it to multiple output ports.
New memory is allocated from a `Svc::BufferManager` and the data is copied to ensure that each downstream component has
full ownership of its data. The original buffer is deallocated.  Users call `configure` to set the response of the
component when allocation requests fail.

## 2. Requirements

| Name               | Description                                                                   | Validation |
|--------------------|-------------------------------------------------------------------------------|------------|
| BUFFER_REPEATER_01 | The buffer repeater shall accept incoming `Fw::Buffer` port calls             | Unit Test  |
| BUFFER_REPEATER_02 | The buffer repeater shall copy the incoming data before each repeated send    | Unit Test  |
| BUFFER_REPEATER_03 | The buffer repeater shall only send a copy to connected components            | Unit Test  |
| BUFFER_REPEATER_04 | The buffer repeater shall have a configurable response to allocation failures | Unit Test  |
| BUFFER_REPEATER_05 | The buffer repeater shall drop zero-size buffers without an allocation request  | Unit Test  |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

The buffer repeater has a single `portIn` port of type `Fw.BufferSend` and an array of `portOut` ports of the same type.
Each port call received on `portIn` is repeated to each connected `portOut` port. These repetitions emit a copy of the
`Fw::Buffer` data. A zero-size `Fw::Buffer` is not repeated (see the `portIn` handler below).

### 3.1. Component Diagram

![Component Svc.BufferRepeater](img/BufferRepeater.svg)

### 3.2. Ports

`Svc::BufferRepeater` has the following ports:

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `portIn` | `sync input` | `Fw.BufferSend` | Port for receiving initial Fw::Buffer | BUFFER_REPEATER_01 |
| `portOut` | `output [BufferRepeaterOutputPorts]` | `Fw.BufferSend` | Port array for repeating Fw::Buffers | BUFFER_REPEATER_02, BUFFER_REPEATER_03 |
| `deallocate` | `output` | `Fw.BufferSend` | Deallocate the original buffer | - |
| `allocate` | `output` | `Fw.BufferGet` | Port for allocating new memory | BUFFER_REPEATER_02 |
| `Log` | `event` | `Fw.Log` | Port for emitting events | BUFFER_REPEATER_04, BUFFER_REPEATER_05 |
| `LogText` | `text event` | `Fw.LogText` | Port for emitting text events | - |
| `Time` | `time get` | `Fw.Time` | Port for getting the time | - |

### 3.3. State

State is held in the member variables declared in [`BufferRepeater.hpp`](../BufferRepeater.hpp).

### 3.4. Configuration and Setup

Buffer repeater maximum output ports are configured using `AcConstants.fpp` as shown below:

```ini
constant BufferRepeaterOutputPorts = 10
```

The component's response to allocation failures is configured with a call to the configure method during system
initialization. Possible values include:

| Setting                      | Description                                                                   |
|------------------------------|-------------------------------------------------------------------------------|
| NO_RESPONSE_ON_OUT_OF_MEMORY | The component drops the `portOut` call and otherwise takes no response action |
| WARNING_ON_OUT_OF_MEMORY     | The component drops the `portOut` call and emits a WARNING_HI event           |
| FATAL_ON_OUT_OF_MEMORY       | The component drops the `portOut` call and emits a FATAL event                |

```c++
bufferRepeater.configure(Svc::BufferRepeater::FATAL_ON_OUT_OF_MEMORY);
```

### 3.5. Port Handlers

#### portIn handler

The `portIn` port handler receives an `Fw::Buffer` data type and a port number. For each connected `portOut` port it
allocates new memory large enough to hold a copy of the `Fw::Buffer` data via the `allocate` port, copies the data to
the new invocation, and sends it to the active `portOut` port. This continues until each `portOut` port has been tried
and at the end it returns the original buffer via `deallocate`.

Should an allocation fail, `portOut` is not called and an event may be emitted (see below).

A zero-size `Fw::Buffer` has no data to copy. The handler does not call `allocate` or `portOut` for it: it emits
`ZeroSizeBufferDropped` and returns the original buffer via `deallocate`. This happens regardless of the response set
with `configure`. The event is throttled to 5 emissions every 60 seconds.

## 4. Ground Interface

### 4.1. Commands

This component has no commands.

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

This component has no telemetry.

### 4.4. Events

| Event | Description | Requirements |
|---|---|---|
| `AllocationSoftFailure` | WARNING_HI indicating allocation failure when configured to WARNING_ON_OUT_OF_MEMORY | BUFFER_REPEATER_04 |
| `AllocationHardFailure` | FATAL indicating allocation failure when configured to FATAL_ON_OUT_OF_MEMORY | BUFFER_REPEATER_04 |
| `ZeroSizeBufferDropped` | WARNING_LO indicating a zero-size buffer was returned without being repeated; throttled to 5 every 60 seconds | BUFFER_REPEATER_05 |

## 5. Example Uses

The sequence below shows one `portIn` call repeated to the connected `portOut` ports.

```mermaid
sequenceDiagram
    participant Source as Buffer source
    participant BufferRepeater
    participant Mgr as Buffer manager
    participant Consumer as portOut consumers
    Source->>BufferRepeater: portIn (buffer)
    alt buffer size is zero
        Note over BufferRepeater: ZeroSizeBufferDropped
    else buffer size is non-zero
        loop each connected portOut index
            BufferRepeater->>Mgr: allocate (buffer size)
            Mgr-->>BufferRepeater: new Fw::Buffer
            alt allocation valid
                BufferRepeater->>Consumer: portOut[i] (copy of buffer)
            else allocation failed
                Note over BufferRepeater: no event, AllocationSoftFailure or AllocationHardFailure, as set by configure()
                opt allocation non-null but too small
                    BufferRepeater->>Mgr: deallocate (new buffer)
                end
            end
        end
    end
    BufferRepeater->>Mgr: deallocate (original buffer)
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| None | None |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/BufferRepeater/checks/index.html)
