# BufferAccumulator Component Dictionary

## 1. Introduction

`Svc::BufferAccumulator` is an active component. It holds the buffers it receives in a first-in first-out queue and sends them downstream one at a time, waiting for each to be returned before it sends the next. Ground commands switch it between accumulating and draining, or drain a set number of buffers.

## 2. Requirements

| Name | Description | Validation |
|---|---|---|
| SVC-BUFFERACCUMULATOR-001 | The BufferAccumulator component shall enqueue each buffer received on `bufferSendInFill` in a first-in first-out queue whose capacity is set by `allocateQueue` | Unit Test |
| SVC-BUFFERACCUMULATOR-002 | The BufferAccumulator component shall return a buffer received on `bufferSendInFill` while the queue is full on `bufferSendOutReturn`, and shall emit `BA_QueueFull` only for the first of consecutive rejections | Unit Test |
| SVC-BUFFERACCUMULATOR-003 | The BufferAccumulator component shall emit `BA_BufferAccepted` when it enqueues a buffer after one or more rejections | Unit Test |
| SVC-BUFFERACCUMULATOR-004 | The BufferAccumulator component shall start in the mode passed to `allocateQueue` and shall set the mode to `ACCUMULATE` or `DRAIN` on the `BA_SetMode` command | Unit Test |
| SVC-BUFFERACCUMULATOR-005 | The BufferAccumulator component shall, in `DRAIN` mode, send queued buffers in order on `bufferSendOutDrain`, sending the next buffer only after the previous one is received on `bufferSendInReturn` | Unit Test |
| SVC-BUFFERACCUMULATOR-006 | The BufferAccumulator component shall forward each buffer received on `bufferSendInReturn` to `bufferSendOutReturn` | Unit Test |
| SVC-BUFFERACCUMULATOR-007 | The BufferAccumulator component shall, on the `BA_DrainBuffers` command in `ACCUMULATE` mode, send the commanded number of buffers on `bufferSendOutDrain`, then emit `BA_PartialDrainDone` and complete the command with `OK` once the last buffer is sent | Unit Test |
| SVC-BUFFERACCUMULATOR-008 | The BufferAccumulator component shall, on `BA_DrainBuffers` with `NOBLOCK` and fewer buffers queued than commanded, emit `BA_NonBlockDrain` and drain only the queued buffers | Unit Test |
| SVC-BUFFERACCUMULATOR-009 | The BufferAccumulator component shall, when the queue is empty before a `BA_DrainBuffers` count is reached, emit `BA_DrainStalled` and leave the command pending | Unit Test |
| SVC-BUFFERACCUMULATOR-010 | The BufferAccumulator component shall reject `BA_DrainBuffers` with `BA_StillDraining` and response `BUSY` while a commanded drain is pending, and with `BA_AlreadyDraining` and response `VALIDATION_ERROR` in `DRAIN` mode | Unit Test (events), Inspection (responses) |
| SVC-BUFFERACCUMULATOR-011 | The BufferAccumulator component shall, on `BA_SetMode` while a commanded drain is pending, cancel the drain and complete the pending `BA_DrainBuffers` command with `OK` | Inspection |
| SVC-BUFFERACCUMULATOR-012 | The BufferAccumulator component shall report the number of queued buffers in `BA_NumQueuedBuffers` after each buffer received on `bufferSendInFill` and after each drain attempt | Unit Test |
| SVC-BUFFERACCUMULATOR-013 | The BufferAccumulator component shall return the key received on `pingIn` on `pingOut` | Unit Test |
| SVC-BUFFERACCUMULATOR-014 | The BufferAccumulator component shall, on `BA_DrainBuffers` in `ACCUMULATE` mode with no commanded drain pending and either a count of 0 or `NOBLOCK` with an empty queue, send no buffer, emit `BA_PartialDrainDone` with a count of 0 and complete the command with `OK` | Inspection (count of 0), Unit Test (`NOBLOCK` with an empty queue) |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

![Component Svc.BufferAccumulator](img/BufferAccumulator.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `bufferSendInFill` | `async input [1]` | `Fw.BufferSend` | Receive a buffer to enqueue | SVC-BUFFERACCUMULATOR-001, SVC-BUFFERACCUMULATOR-002, SVC-BUFFERACCUMULATOR-012 |
| `bufferSendInReturn` | `async input [1]` | `Fw.BufferSend` | Receive back a drained buffer | SVC-BUFFERACCUMULATOR-005, SVC-BUFFERACCUMULATOR-006 |
| `bufferSendOutDrain` | `output [1]` | `Fw.BufferSend` | Send a queued buffer downstream | SVC-BUFFERACCUMULATOR-005, SVC-BUFFERACCUMULATOR-007 |
| `bufferSendOutReturn` | `output [1]` | `Fw.BufferSend` | Return a buffer to its sender | SVC-BUFFERACCUMULATOR-002, SVC-BUFFERACCUMULATOR-006 |
| `pingIn` | `async input [1]` | `Svc.Ping` | Receive a health ping | SVC-BUFFERACCUMULATOR-013 |
| `pingOut` | `output [1]` | `Svc.Ping` | Return the health ping key | SVC-BUFFERACCUMULATOR-013 |
| `cmdIn` | `command recv` | `Fw.Cmd` | Receive commands | SVC-BUFFERACCUMULATOR-004, SVC-BUFFERACCUMULATOR-007, SVC-BUFFERACCUMULATOR-008, SVC-BUFFERACCUMULATOR-009, SVC-BUFFERACCUMULATOR-010, SVC-BUFFERACCUMULATOR-011, SVC-BUFFERACCUMULATOR-014 |
| `cmdRegOut` | `command reg` | `Fw.CmdReg` | Register commands | - |
| `cmdResponseOut` | `command resp` | `Fw.CmdResponse` | Send command responses | SVC-BUFFERACCUMULATOR-004, SVC-BUFFERACCUMULATOR-007, SVC-BUFFERACCUMULATOR-008, SVC-BUFFERACCUMULATOR-009, SVC-BUFFERACCUMULATOR-010, SVC-BUFFERACCUMULATOR-011, SVC-BUFFERACCUMULATOR-014 |
| `eventOut` | `event` | `Fw.Log` | Send events | SVC-BUFFERACCUMULATOR-002, SVC-BUFFERACCUMULATOR-003, SVC-BUFFERACCUMULATOR-007, SVC-BUFFERACCUMULATOR-008, SVC-BUFFERACCUMULATOR-009, SVC-BUFFERACCUMULATOR-010, SVC-BUFFERACCUMULATOR-014 |
| `eventOutText` | `text event` | `Fw.LogText` | Send text events | - |
| `timeCaller` | `time get` | `Fw.Time` | Get time for events and telemetry | - |
| `tlmOut` | `telemetry` | `Fw.Tlm` | Send telemetry | SVC-BUFFERACCUMULATOR-012 |

A ping received while the component queue is full is dropped.

### 3.3. State

State is held in the member variables declared in [`BufferAccumulator.hpp`](../BufferAccumulator.hpp).

### 3.4. Configuration and Setup

The queue memory, its capacity and the initial mode are set with `allocateQueue`, and the memory is released with `deallocateQueue`:

```c++
void allocateQueue(
    FwEnumStoreType identifier,
    Fw::MemAllocator& allocator,
    FwSizeType maxNumBuffers,  //!< The maximum number of buffers
    BufferAccumulator_OpState initialMode = BufferAccumulator_OpState::ACCUMULATE  //!< The initial operating mode
);
void deallocateQueue(Fw::MemAllocator& allocator);
```

### 3.5. Port Handlers

#### bufferSendInFill

Admits every buffer. It enqueues the buffer, or returns it on `bufferSendOutReturn` when the queue is full, then sends the next queued buffer if draining and updates `BA_NumQueuedBuffers`.

#### bufferSendInReturn

Admits every buffer; the sender is expected to return the buffer last sent on `bufferSendOutDrain`. It passes the buffer on `bufferSendOutReturn` and sends the next queued buffer while a drain is in progress.

#### pingIn

Admits every ping. It returns the key on `pingOut`.

#### Commands

`BA_SetMode` ends any partial drain, sets the mode, and starts sending when the mode is `DRAIN`. `BA_DrainBuffers` is rejected during a drain; otherwise it sends the commanded number of buffers (with `NOBLOCK`, at most the number queued) and responds when the last one is sent, or at once when that number is 0.

## 4. Ground Interface

### 4.1. Commands

| Command | ID | Description | Arguments | Requirements |
|---|---|---|---|---|
| `BA_SetMode` | 0 (0x0) | Set the mode | mode: OpState | SVC-BUFFERACCUMULATOR-004, SVC-BUFFERACCUMULATOR-011 |
| `BA_DrainBuffers` | 1 (0x1) | Drain the commanded number of buffers | numToDrain: U32, blockMode: BlockMode | SVC-BUFFERACCUMULATOR-007, SVC-BUFFERACCUMULATOR-008, SVC-BUFFERACCUMULATOR-009, SVC-BUFFERACCUMULATOR-010, SVC-BUFFERACCUMULATOR-011, SVC-BUFFERACCUMULATOR-014 |

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

| Channel | ID | Type | Description | Requirements |
|---|---|---|---|---|
| `BA_NumQueuedBuffers` | 0 (0x0) | U32 | The number of buffers queued | SVC-BUFFERACCUMULATOR-012 |

### 4.4. Events

| Event | ID | Description | Arguments | Requirements |
|---|---|---|---|---|
| `BA_BufferAccepted` | 0 (0x0) | The Buffer Accumulator instance accepted and enqueued a buffer. To avoid uncontrolled sending of events, this event occurs only when the previous buffer received caused a QueueFull error. | - | SVC-BUFFERACCUMULATOR-003 |
| `BA_QueueFull` | 1 (0x1) | The Buffer Accumulator instance received a buffer when its queue was full. To avoid uncontrolled sending of events, this event occurs only when the previous buffer received did not cause a QueueFull error. | - | SVC-BUFFERACCUMULATOR-002 |
| `BA_StillDraining` | 2 (0x2) | Got DrainBuffers command while executing DrainBuffers command | numDrained: U32, numToDrain: U32 | SVC-BUFFERACCUMULATOR-010 |
| `BA_AlreadyDraining` | 3 (0x3) | Got DrainBuffers command while in DRAIN mode | - | SVC-BUFFERACCUMULATOR-010 |
| `BA_DrainStalled` | 4 (0x4) | Ran out of buffers while executing DrainBuffers command | numDrained: U32, numToDrain: U32 | SVC-BUFFERACCUMULATOR-009 |
| `BA_PartialDrainDone` | 5 (0x5) | Finished DrainBuffers command | numDrained: U32 | SVC-BUFFERACCUMULATOR-007, SVC-BUFFERACCUMULATOR-014 |
| `BA_NonBlockDrain` | 6 (0x6) | Not enough buffers to complete requested drain, and NOBLOCK was set; will only drain what we have | numWillDrain: U32, numReqDrain: U32 | SVC-BUFFERACCUMULATOR-008 |

## 5. Example Uses

The following diagram shows a buffer accumulated in `ACCUMULATE` mode and then drained after a `BA_SetMode` command to `DRAIN`. The participants other than `bufferAccumulator` stand for whatever a deployment connects to the named ports.

```mermaid
sequenceDiagram
    participant producer as Buffer producer
    participant ground as Command dispatcher
    participant ba as bufferAccumulator
    participant consumer as Buffer consumer
    producer-)ba: Send buffer B [bufferSendInFill]
    ba->>ba: Enqueue B
    ba->>ba: telemetry BA_NumQueuedBuffers [tlmOut]
    ground-)ba: BA_SetMode(DRAIN) [cmdIn]
    ba->>ba: Dequeue B
    ba->>consumer: Send B [bufferSendOutDrain]
    ba->>ba: telemetry BA_NumQueuedBuffers [tlmOut]
    ba->>ground: OK [cmdResponseOut]
    consumer-)ba: Return B [bufferSendInReturn]
    ba->>producer: Return B [bufferSendOutReturn]
    opt another buffer is queued
        ba->>consumer: Send next buffer [bufferSendOutDrain]
    end
    ba->>ba: telemetry BA_NumQueuedBuffers [tlmOut]
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| None | None |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/BufferAccumulator/checks/index.html)
