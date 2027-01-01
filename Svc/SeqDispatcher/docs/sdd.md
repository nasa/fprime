# components::SeqDispatcher

## 1. Introduction

`Svc::SeqDispatcher` is an active component. Dispatches command sequences to available command sequencers, allowing the spacecraft controllers to run multiple sequences at once without having to manually manage which `CmdSequencer`s those sequences run on.

## 2. Requirements

| Name | Description | Validation |
|---|---|---|
| SVC-SEQ-DISPATCHER-001 | On a `RUN` or `RUN_ARGS` command, `Svc::SeqDispatcher` shall send the sequence file name and arguments on `seqRunOut` to the lowest-indexed connected sequencer that is available. | Unit Test |
| SVC-SEQ-DISPATCHER-002 | On a `seqRunIn` call, `Svc::SeqDispatcher` shall dispatch the sequence in the same way, without blocking and without a command response. | Unit Test |
| SVC-SEQ-DISPATCHER-003 | When no connected sequencer is available, `Svc::SeqDispatcher` shall emit `NoAvailableSequencers`, dispatch nothing, and respond `EXECUTION_ERROR` to a `RUN` or `RUN_ARGS` command. | Unit Test |
| SVC-SEQ-DISPATCHER-004 | For a `NO_BLOCK` dispatch, `Svc::SeqDispatcher` shall respond `OK` to the command as soon as the sequence is dispatched. | Unit Test |
| SVC-SEQ-DISPATCHER-005 | For a `BLOCK` dispatch, `Svc::SeqDispatcher` shall withhold the command response until `seqDoneIn` is called for that sequencer, then respond with the response received on `seqDoneIn`. | Unit Test |
| SVC-SEQ-DISPATCHER-006 | `Svc::SeqDispatcher` shall increment `errorCount` when a `BLOCK` dispatch completes with `EXECUTION_ERROR`. | Unit Test |
| SVC-SEQ-DISPATCHER-007 | On `seqDoneIn`, `Svc::SeqDispatcher` shall mark that sequencer available. | Unit Test |
| SVC-SEQ-DISPATCHER-008 | On `seqStartIn` from a sequencer it holds as available, `Svc::SeqDispatcher` shall mark that sequencer running and emit `UnexpectedSequenceStarted`. | Unit Test |
| SVC-SEQ-DISPATCHER-009 | On `seqStartIn` from a running sequencer with a different file name, `Svc::SeqDispatcher` shall emit `ConflictingSequenceStarted` and record the new file name. | Unit Test |
| SVC-SEQ-DISPATCHER-010 | On `seqDoneIn` from a sequencer it holds as available, `Svc::SeqDispatcher` shall emit `UnknownSequenceFinished`. | Unit Test |
| SVC-SEQ-DISPATCHER-011 | On a `LOG_STATUS` command, `Svc::SeqDispatcher` shall emit one `LogSequencerStatus` event per sequencer port with its state and file name. | Unit Test |
| SVC-SEQ-DISPATCHER-012 | On a `CANCEL_NAME` command, for every running sequencer whose file name matches and whose `seqCancelOut` port is connected, `Svc::SeqDispatcher` shall call `seqCancelOut`, emit `SequenceCanceled` and increment `canceledCount`. It shall respond `OK` if at least one sequencer was canceled, and otherwise emit `CancelSequenceNotFound` and respond `EXECUTION_ERROR`. | Unit Test |
| SVC-SEQ-DISPATCHER-013 | On a `CANCEL_ALL` command, for every running sequencer whose `seqCancelOut` port is connected, `Svc::SeqDispatcher` shall call `seqCancelOut`, emit `SequenceCanceled` and increment `canceledCount`, and shall respond `OK` whether or not any sequencer was canceled. | Unit Test |
| SVC-SEQ-DISPATCHER-014 | `Svc::SeqDispatcher` shall report the `dispatchedCount`, `sequencersAvailable` and `canceledCount` channels. | Unit Test |
| SVC-SEQ-DISPATCHER-015 | On a `pingIn` call, `Svc::SeqDispatcher` shall return the received key on `pingOut` from its own thread. | Unit Test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

![Component Svc.SeqDispatcher](img/SeqDispatcher.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `seqRunIn` | `async input` | `Svc.CmdSeqIn` | Equivalent to the RUN cmd, dispatches a sequence to the first available sequencer. Receives a request to dispatch a sequence | SVC-SEQ-DISPATCHER-002, SVC-SEQ-DISPATCHER-003 |
| `seqRunOut` | `output [SeqDispatcherSequencerPorts]` | `Svc.CmdSeqIn` | This is used by the SeqDispatcher to send sequence run calls to sequencers. Runs a sequence on sequencer i | SVC-SEQ-DISPATCHER-001, SVC-SEQ-DISPATCHER-002 |
| `seqCancelOut` | `output [SeqDispatcherSequencerPorts]` | `Svc.CmdSeqCancel` | This is used by the SeqDispatcher to cancel a running sequence on a specific sequencer. Cancels the sequence on sequencer i | SVC-SEQ-DISPATCHER-012, SVC-SEQ-DISPATCHER-013 |
| `seqDoneIn` | `async input [SeqDispatcherSequencerPorts]` | `Fw.CmdResponse` | Called by a command sequencer whenever it has finished any sequence. Receives sequence completion from sequencer i | SVC-SEQ-DISPATCHER-005, SVC-SEQ-DISPATCHER-006, SVC-SEQ-DISPATCHER-007, SVC-SEQ-DISPATCHER-010 |
| `seqStartIn` | `async input [SeqDispatcherSequencerPorts]` | `Svc.CmdSeqIn` | Called by a command sequencer whenever it starts any sequence. Receives sequence start from sequencer i | SVC-SEQ-DISPATCHER-008, SVC-SEQ-DISPATCHER-009 |
| `pingIn` | `async input` | `Svc.Ping` | Health ping request. Dropped when the queue is full | SVC-SEQ-DISPATCHER-015 |
| `pingOut` | `output` | `Svc.Ping` | Returns the ping key to `Svc::Health` | SVC-SEQ-DISPATCHER-015 |
| `timeCaller` | `time get` | `Fw.Time` | Gets time for event and telemetry timestamps | - |
| `cmdRegOut` | `command reg` | `Fw.CmdReg` | Registers commands | - |
| `cmdIn` | `command recv` | `Fw.Cmd` | Receives commands | SVC-SEQ-DISPATCHER-001, SVC-SEQ-DISPATCHER-003, SVC-SEQ-DISPATCHER-004, SVC-SEQ-DISPATCHER-005, SVC-SEQ-DISPATCHER-011, SVC-SEQ-DISPATCHER-012, SVC-SEQ-DISPATCHER-013 |
| `cmdResponseOut` | `command resp` | `Fw.CmdResponse` | Sends command responses | SVC-SEQ-DISPATCHER-001, SVC-SEQ-DISPATCHER-003, SVC-SEQ-DISPATCHER-004, SVC-SEQ-DISPATCHER-005, SVC-SEQ-DISPATCHER-011, SVC-SEQ-DISPATCHER-012, SVC-SEQ-DISPATCHER-013 |
| `logTextOut` | `text event` | `Fw.LogText` | Emits text events | - |
| `logOut` | `event` | `Fw.Log` | Emits events | SVC-SEQ-DISPATCHER-003, SVC-SEQ-DISPATCHER-008, SVC-SEQ-DISPATCHER-009, SVC-SEQ-DISPATCHER-010, SVC-SEQ-DISPATCHER-011, SVC-SEQ-DISPATCHER-012, SVC-SEQ-DISPATCHER-013 |
| `tlmOut` | `telemetry` | `Fw.Tlm` | Emits telemetry channels | SVC-SEQ-DISPATCHER-006, SVC-SEQ-DISPATCHER-012, SVC-SEQ-DISPATCHER-013, SVC-SEQ-DISPATCHER-014 |

### 3.3. State

![State diagram of the SeqDispatcher](seq_dispatcher_model.png "SeqDispatcher model")

### 3.4. Configuration and Setup

The configuration constant is `SeqDispatcherSequencerPorts`, in `config/AcConstants.fpp`:

```
constant SeqDispatcherSequencerPorts = 2
```

### 3.5. Port Handlers

The Ports table states what each handler does.

## 4. Ground Interface

### 4.1. Commands

| Command | Description | Requirements |
|---|---|---|
| `RUN` | Dispatches a sequence to the first available sequencer | SVC-SEQ-DISPATCHER-001, SVC-SEQ-DISPATCHER-003, SVC-SEQ-DISPATCHER-004, SVC-SEQ-DISPATCHER-005 |
| `RUN_ARGS` | Dispatches a sequence with arguments to the first available sequencer | SVC-SEQ-DISPATCHER-001, SVC-SEQ-DISPATCHER-003, SVC-SEQ-DISPATCHER-004, SVC-SEQ-DISPATCHER-005 |
| `LOG_STATUS` | Logs via Events the state of each sequencer port, connected or not | SVC-SEQ-DISPATCHER-011 |
| `CANCEL_NAME` | Cancels any running sequence matching the given file name. | SVC-SEQ-DISPATCHER-012 |
| `CANCEL_ALL` | Cancels every currently running sequence on all connected sequencers. This is a broadcast and does not exclude the caller: a sequence that issues CANCEL_ALL is itself canceled. | SVC-SEQ-DISPATCHER-013 |

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

| Channel | Description | Requirements |
|---|---|---|
| `dispatchedCount` | Number of sequences dispatched | SVC-SEQ-DISPATCHER-014 |
| `errorCount` | Number of sequences dispatched that returned an error. Note: if a sequence was run in non-blocking mode, even if the sequence errors out, this error count will never increase | SVC-SEQ-DISPATCHER-006 |
| `sequencersAvailable` | Number of sequencers ready to run a sequence | SVC-SEQ-DISPATCHER-014 |
| `canceledCount` | Number of sequences canceled by the CANCEL_NAME and CANCEL_ALL commands | SVC-SEQ-DISPATCHER-012, SVC-SEQ-DISPATCHER-013, SVC-SEQ-DISPATCHER-014 |

### 4.4. Events

| Event | Description | Requirements |
|---|---|---|
| `InvalidSequencer` | The given sequencer index is invalid for an unspecified reason | - |
| `NoAvailableSequencers` | There are no available sequencers to dispatch a sequence to | SVC-SEQ-DISPATCHER-003 |
| `UnknownSequenceFinished` | We received a call to seqDoneIn that didn't have a corresponding seqStartIn call. The dispatcher recovers by marking the sequencer available and clearing its tracked sequence | SVC-SEQ-DISPATCHER-010 |
| `UnexpectedSequenceStarted` | We received a call to seqStartIn but we didn't receive a call to seqDoneIn before that | SVC-SEQ-DISPATCHER-008 |
| `ConflictingSequenceStarted` | A sequencer started a new sequence while still marked as running another | SVC-SEQ-DISPATCHER-009 |
| `LogSequencerStatus` | Shows the current state and sequence filename for a particular sequencer. Produced by the LOG_STATUS command | SVC-SEQ-DISPATCHER-011 |
| `SequenceCanceled` | A running sequence was canceled on the given sequencer (by CANCEL_NAME or CANCEL_ALL) | SVC-SEQ-DISPATCHER-012, SVC-SEQ-DISPATCHER-013 |
| `CancelSequenceNotFound` | No running sequence matched the CANCEL_NAME file name | SVC-SEQ-DISPATCHER-012 |

## 5. Example Uses

```mermaid
sequenceDiagram
    participant Disp as Command dispatcher
    participant SD as SeqDispatcher
    participant Seq as CmdSequencer i
    Disp->>SD: RUN or RUN_ARGS
    Note over SD: telemetry sequencersAvailable
    Note over SD: telemetry dispatchedCount
    SD->>Seq: seqRunOut[i]
    opt block is NO_BLOCK
        SD-->>Disp: command response OK
    end
    Seq->>SD: seqStartIn[i]
    Seq->>SD: seqDoneIn[i]
    opt block is BLOCK
        SD-->>Disp: command response received on seqDoneIn
    end
    Note over SD: telemetry sequencersAvailable
```

### Usage
* Call the `RUN` command just like you would call it on a `CmdSequencer`
* If any connected `CmdSequencer` is available, it will route the sequence to the first one it finds
* `RUN` can be made blocking or non-blocking, just like `CmdSequencer`'s `RUN`

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| `sequencersAvailable`: number of sequencers ready to run a sequence | The count starts at the number of sequencer ports and includes unconnected ports, which dispatch skips |
| Event `InvalidSequencer` reports an invalid sequencer index | The event is declared but never emitted |

## 7. Tests
Add unit test descriptions in the chart below
| Name | Description |
|testDispatch|Tests the basic dispatch functionality of the `SeqDispatcher`|
|testLogStatus|Tests the LOG_STATUS command|
|testCancelName|Tests that CANCEL_NAME cancels the matching sequencer and clears state on seqDoneIn|
|testCancelNameNotFound|Tests that CANCEL_NAME with an unmatched file name errors and cancels nothing|
|testCancelAll|Tests that CANCEL_ALL cancels every running sequencer and clears state on seqDoneIn|
|testCancelAllNoneRunning|Tests that CANCEL_ALL with no running sequences succeeds and cancels nothing|
|testPing|Tests that a `pingIn` key is returned on `pingOut` once the component dispatches it|
|testPingQueueFull|Tests that a `pingIn` call on a full queue is dropped without an assert|
|testRunArgsOnePastMaxSize|Tests that RUN_ARGS with an argument size one past `SequenceArgumentsMaxSize` is forwarded to the sequencer unchanged|

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/SeqDispatcher/checks/index.html)
