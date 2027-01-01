# Svc::CmdDispatcher Component

## 1. Introduction

`Svc::CommandDispatcher` is an active component.

The `Svc::CmdDispatcher` is responsible for dispatching incoming commands to the components that implement those commands. The commands are sent in encoded `Fw::Com` form from an external sender like a ground system or a sequencer. The dispatcher decodes the packet and extracts the opcode. This opcode is looked up in a table and dispatched to the component via a port indicated in the table. The output port for each opcode is set by a call to a registration port.

## 2. Requirements

The requirements for `Svc::CmdDispatcher` are as follows:

Requirement | Description | Verification Method
----------- | ----------- | -------------------
CD-001 | The `Svc::CmdDispatcher` component shall accept command buffers and decode them into commands | Inspection, Unit Test
CD-002 | The `Svc::CmdDispatcher` component shall dispatch commands to components | Unit Test
CD-003 | The `Svc::CmdDispatcher` component shall provide an interface to register commands | Inspection
CD-004 | The `Svc::CmdDispatcher` component shall process command status from components and report the results to the command buffer sender. | Unit Test
CD-005 | The `Svc::CmdDispatcher` component shall drop incoming commands to avert a queue overflow (DOS attack). | Unit Test
CD-006 | The `Svc::CmdDispatcher` component shall count every dropped command, including drops occurring concurrently on multiple caller threads, and report the count in the `CommandsDropped` telemetry channel. | Unit Test
CD-007 | The `Svc::CmdDispatcher` component shall not dispatch a command that it cannot track in the pending command table, unless configured to do so, in which case it shall dispatch the command and report that the command is untracked. | Unit Test
CD-008 | The `Svc::CmdDispatcher` component shall store registered commands and pending commands in tables of fixed size, set by `CMD_DISPATCHER_DISPATCH_TABLE_SIZE` and `CMD_DISPATCHER_SEQUENCER_TABLE_SIZE`, and shall not allocate memory after initialization. | Inspection, Unit Test
CD-009 | The `Svc::CmdDispatcher` component shall bound opcode lookup by O(log N) in the dispatch table size and pending command lookup by O(N) in the pending command table size. | Inspection
CD-010 | The `Svc::CmdDispatcher` component shall reject, with a warning event and without changing the dispatch table, a registration of an opcode already registered to a different port and a registration arriving when the dispatch table is full. | Unit Test
CD-011 | The `Svc::CmdDispatcher` component shall drop a command status that arrives when its message queue is full and report the drop with a warning event. | Unit Test

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |


## 3. Design

### 3.1. Component Diagram

The `Svc::CmdDispatcher` component has the following component diagram:

![`Svc::CmdDispatcher` Diagram](img/CommandDispatcherBDD.jpg "Svc::CmdDispatcher")

![Component Svc.CommandDispatcher](img/CommandDispatcher.svg)

### 3.2. Ports

The `Svc::CmdDispatcher` component uses the following port types:

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `compCmdSend` | `output [CmdDispatcherComponentCommandPorts]` | [`Fw.Cmd`](../../../Fw/Cmd/docs/sdd.md) | Send commands to components | CD-002, CD-007 |
| `compCmdStat` | `async input` | [`Fw.CmdResponse`](../../../Fw/Cmd/docs/sdd.md) | Port for components to report command status (`hook` overflow behavior) | CD-004, CD-011 |
| `seqCmdStatus` | `output [CmdDispatcherSequencePorts]` | [`Fw.CmdResponse`](../../../Fw/Cmd/docs/sdd.md) | Send command status to command buffer source | CD-004, CD-007 |
| `seqCmdBuff` | `async input [CmdDispatcherSequencePorts]` | [`Fw.Com`](../../../Fw/Com/docs/sdd.md) | Receive command buffer (`hook` overflow behavior) | CD-001, CD-005, CD-006, CD-007 |
| `compCmdReg` | `guarded input [CmdDispatcherComponentCommandPorts]` | [`Fw.CmdReg`](../../../Fw/Cmd/docs/sdd.md) | Command Registration | CD-003, CD-010 |
| `pingIn` | `async input` | [`Svc.Ping`](../../Ping/docs/sdd.md) | Ping input from health checker | - |
| `pingOut` | `output` | [`Svc.Ping`](../../Ping/docs/sdd.md) | Ping response to health checker | - |
| `run` | `sync input` | [`Svc.Sched`](../../Sched/docs/sdd.md) | Report telemetry | CD-006 |
| `runInternal` | `internal` | - | Performs the `run` work on the component thread; at most one message queued (`hook` overflow behavior) | CD-006 |
| `CmdDisp` | `command recv` | [`Fw.Cmd`](../../../Fw/Cmd/docs/sdd.md) | Receive the dispatcher's own commands | - |
| `CmdReg` | `command reg` | [`Fw.CmdReg`](../../../Fw/Cmd/docs/sdd.md) | Register the dispatcher's own commands | - |
| `CmdStatus` | `command resp` | [`Fw.CmdResponse`](../../../Fw/Cmd/docs/sdd.md) | Report status of the dispatcher's own commands | - |
| `Log` | `event` | [`Fw.Log`](../../../Fw/Log/docs/sdd.md) | Emit events | CD-005, CD-007, CD-010, CD-011 |
| `LogText` | `text event` | [`Fw.LogText`](../../../Fw/Log/docs/sdd.md) | Emit text events | - |
| `Time` | `time get` | [`Fw.Time`](../../../Fw/Time/docs/sdd.md) | Get time tags for events and telemetry | - |
| `Tlm` | `telemetry` | [`Fw.Tlm`](../../../Fw/Tlm/docs/sdd.md) | Emit telemetry channels | CD-006 |

Array sizes: `compCmdSend` and `compCmdReg` are arrays of `CmdDispatcherComponentCommandPorts` ports; `seqCmdStatus` and `seqCmdBuff` are arrays of `CmdDispatcherSequencePorts` ports.

### 3.3. State

`Svc::CmdDispatcher` has no state machines.

The dropped-command counter backing the `CommandsDropped` channel is incremented by the `seqCmdBuff` overflow hook, which runs on the thread of each caller when the queue is full. The counter is therefore an atomic (`std::atomic<U32>`) so concurrent drops are never lost and the value read by `run` is never torn.

### 3.4. Configuration and Setup

`CommandDispatcherImplCfg.hpp` provides the following compile-time settings:

Constant | Description
-------- | -----------
`CMD_DISPATCHER_DISPATCH_TABLE_SIZE` | The size of the table holding opcodes to dispatch.
`CMD_DISPATCHER_SEQUENCER_TABLE_SIZE` | The size of the pending command table holding commands in progress.
`Svc::CmdDispatcherCfg::IncludeCommandOpcodesInEvents` | When `false`, events containing command opcodes remain enabled, but their opcode fields are set to the maximum `FwOpcodeType` value. Default: `true`.
`Svc::CmdDispatcherCfg::getEventOpcode(FwOpcodeType)` | Maps a command opcode to the value reported in events. Every command opcode emitted in an event by `Svc::CmdDispatcher`, `Svc::CmdSequencer`, `Svc::FpySequencer`, and `Svc::WasmSequencer` passes through it. The default honors `IncludeCommandOpcodesInEvents`; projects may supply a more elaborate mapping (e.g. a lookup table) in their copy of the header.
`Svc::CmdDispatcherCfg::EXECUTE_WHEN_SEQUENCE_TABLE_FULL_DEFAULT` | Default behavior when a command cannot be tracked because the pending sequence command table is full; overridden per instance by `CommandDispatcherImpl::configure(bool)`. See Note #5 in section 3.2.2. Default: `false`.

### 3.5. Port Handlers

#### Functional Description

The `Svc::CmdDispatcher` component provides command dispatching. The architecture autocoder generates port instances for components that specify commands that implement the commanding pattern. `Svc::CommandDispatcher` implements the command decoding and dispatching to supply the components with commands.

##### Command Registration

An autogenerated function on components create a public function `regCommands` that tells components to register the set of op codes that are implemented by the component. The autogenerated port is connected to the `compCmdReg` input port on `Svc::CmdDispatcher` that corresponds to the number of the `compCmdSend` port used to dispatch commands. The port handler inserts the opcode into a dispatch table (a red-black tree map keyed by opcode), mapping the opcode to the dispatch port number corresponding to the registration port number. Re-registering an already-registered opcode on the same port is accepted and emits an `OpCodeReregistered` diagnostic event. Two registrations are rejected, leaving the dispatch table unchanged: an opcode already registered to a different port emits the `OpCodeRegistrationConflict` warning event and keeps its first registration, and an opcode arriving when the dispatch table holds `CMD_DISPATCHER_DISPATCH_TABLE_SIZE` entries emits the `DispatchTableFull` warning event. A command whose registration was rejected is not dispatched; it is reported as `InvalidCommand` when sent. These warnings are the only indication that a command is not available, since `compCmdReg` may be called at any time, not only during initialization.

##### Command Dispatch

When the command dispatcher receives a command buffer, it decodes the opcode. It searches the dispatch table for the opcode, then assigns a sequence number to the command and stores the opcode, sequence number, context value and source port in a pending command table. The command is then dispatched to the component that implements the command. When the component completes execution of the command, it reports the status back via the `compCmdStat` port. The sequence number is matched to the entry in the pending command table, and the `seqCmdStatus` output port corresponding to the source port is called (if it is connected) with the status and the context value.
Note #1: this requires that the component sending the command buffer have connections to the same `seqCmdBuff` and `seqCmdStatus` port numbers.
Note #2: the `seqCmdStatus` port utilize the same type as the `compCmdStat`, the `Fw::CmdResponse`. This has been done to avoid creation of similar types for status ports. However, the `Fw::CmdResponse::cmdSeq` argument of the `seqCmdStatus` doesn't have any meaning for the calling sequencer. Therefore, as it has been mentioned before, instead of forwarding a command sequence number, the context value is transferred.
Note #3: the `CMD_CLEAR_TRACKING` command empties the pending command table. Before doing so, every pending command (other than `CMD_CLEAR_TRACKING` itself) is reported to its source via `seqCmdStatus` with the `Fw::CmdResponse::CLEARED` status, so callers do not wait indefinitely for a completion that will never be delivered. `CMD_CLEAR_TRACKING` then completes with `Fw::CmdResponse::OK`.
Note #4: sequence numbers are assigned from a monotonically increasing `U32` counter. Once the counter has wrapped around, the dispatcher checks the pending command table before assigning a sequence number and skips any value still associated with an outstanding command, so a wrapped counter cannot overwrite a pending entry. No such check is performed before the first wraparound, since a monotonic counter cannot collide with a pending entry.
Note #5: the pending sequence command table is a fixed-size table (`CMD_DISPATCHER_SEQUENCER_TABLE_SIZE`), and it is only consulted when the `seqCmdStatus` output port for the calling port is connected. When a command arrives, that port is connected, and the table is full, the dispatcher's behavior is selected by `CommandDispatcherImpl::configure(bool)`, which defaults to `Svc::CmdDispatcherCfg::EXECUTE_WHEN_SEQUENCE_TABLE_FULL_DEFAULT`. When `false` (the default), the command is not dispatched: a `TooManyCommands` warning is emitted and the caller receives `Fw::CmdResponse::EXECUTION_ERROR`. When `true`, the command is dispatched, a `TooManyCommands` warning is emitted, and the caller receives `Fw::CmdResponse::DISPATCHED_UNTRACKED`, indicating that the command is executing but that its completion status cannot be matched back to the caller and will never be reported. Note that the stock sequencers do not treat `DISPATCHED_UNTRACKED` as success: `Svc::CmdSequencer` fails and cancels the sequence on any non-`OK` response, `Svc::WasmSequencer` counts it as a failed command, and `Svc::FpySequencer` pushes the raw response value for the sequence to branch on.
Note #6: a command status arriving on `compCmdStat` when the message queue is full is dropped, and the `CommandStatusDroppedQueueOverflow` warning event reports its opcode and sequence number. The event is throttled to 5 per 60 seconds, so drops beyond that within an interval are not reported individually. The dropped status is not processed: no `OpCodeCompleted` or `OpCodeError` event is emitted, `CommandErrors` is not incremented, the status is not forwarded on `seqCmdStatus`, and the command stays in the pending command table, where it counts against `CMD_DISPATCHER_SEQUENCER_TABLE_SIZE`; `CMD_CLEAR_TRACKING` removes such entries.

### 3.6. Algorithms

`Svc::CmdDispatcher` has no significant algorithms.

## 4. Ground Interface

### 4.1. Commands

| Command | Kind | Description | Requirements |
|---|---|---|---|
| `CMD_NO_OP` | async | No-op command | - |
| `CMD_NO_OP_STRING` | async | No-op string command | - |
| `CMD_TEST_CMD_1` | async | No-op command | - |
| `CMD_CLEAR_TRACKING` | async | Clear command tracking info to recover from components not returning status | - |

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

| Channel | Type | Description | Requirements |
|---|---|---|---|
| `CommandsDispatched` | U32 | Number of commands dispatched | - |
| `CommandErrors` | U32 | Number of command errors | - |
| `CommandsDropped` | U32 | Number of commands drooped due to buffer overflow | CD-006 |

### 4.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `OpCodeRegistered` | diagnostic | Opcode registered to a port and dispatch slot | - |
| `OpCodeDispatched` | command | Op code dispatched event | - |
| `OpCodeCompleted` | command | Op code completed event | - |
| `OpCodeError` | command | Op code completed with error event | - |
| `MalformedCommand` | warning high | Received a malformed command packet | - |
| `InvalidCommand` | warning high | Received an invalid opcode | - |
| `TooManyCommands` | warning high | Exceeded the number of commands that can be simultaneously executed | CD-007 |
| `NoOpReceived` | activity high | The command dispatcher has successfully received a NO-OP command | - |
| `NoOpStringReceived` | activity high | The command dispatcher has successfully received a NO-OP command from GUI with a string | - |
| `TestCmd1Args` | activity high | This log event message returns the TEST_CMD_1 arguments. | - |
| `OpCodeReregistered` | diagnostic | Op code reregistered event | - |
| `CommandDroppedQueueOverflow` | warning high | This log event reports the Command Sequence Buffer port queue has overflowed. | CD-005 |
| `OpCodeRegistrationConflict` | warning high | A registration was rejected because the opcode is already registered to a different port | CD-010 |
| `DispatchTableFull` | warning high | A registration was rejected because the dispatch table is full | CD-010 |
| `CommandStatusDroppedQueueOverflow` | warning high | This log event reports the command status port queue has overflowed. | CD-011 |

## 5. Example Uses

### Scenarios

#### Command Registration

The `Svc::CmdDispatcher` component accepts command registration from other components:

```mermaid
sequenceDiagram
    Initialization->>Component: get_ComdReg_InputPort()
    activate Initialization
    deactivate Initialization
    activate Component
    deactivate Component
    Initialization->>Component: regCommands()
    activate Initialization
    activate Component
    loop for each opcode
        Component->>CommandDispatcher: cmdReg()
    end
    deactivate Initialization
    deactivate Component
```

#### Dispatch Commands

The `Svc::CmdDispatcher` component dispatches commands to other components:

```mermaid
sequenceDiagram
    Command Buffer Source->>CommandDispatcher: seqCmdBuff()
    activate Command Buffer Source
    activate CommandDispatcher
    CommandDispatcher->>Component: seqCmdBuff()
    activate Component
    Component->>CommandDispatcher: compCmdStat()
    deactivate Component
    CommandDispatcher->>Command Buffer Source: seqCmdStatus()
    deactivate CommandDispatcher
    deactivate Command Buffer Source
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| None | None |

## 7. Tests

### Unit Testing

To see unit test coverage run `fprime-util check --coverage`

## Change Log

Date | Description
---- | -----------
6/25/2015 | Design review edits
7/22/2015 | Design review actions
9/16/2015 | Unit Test additions
1/28/2016 | Added context value discussion
5/17/2021 | Added CMD Reregistration option
5/05/2025 | Added a note about Fw::CmdResponse::cmdSeq usage in seqCmdStatus
9/03/2026 | CMD_CLEAR_TRACKING reports Fw::CmdResponse::CLEARED to callers of pending commands
9/03/2026 | Added a note about sequence number allocation after wraparound
9/14/2026 | Dropped-command counter made atomic; added CD-006
9/20/2026 | Added `EXECUTE_WHEN_SEQUENCE_TABLE_FULL_DEFAULT`, `configure()`, and `Fw::CmdResponse::DISPATCHED_UNTRACKED`; added CD-007 and section 3.6
12/17/2026 | Added CD-008 (fixed-size tables) and CD-009 (lookup bounds)
12/31/2026 | Rejected registrations and dropped command statuses report warning events instead of asserting; added CD-010 and CD-011

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/CmdDispatcher/checks/index.html)
