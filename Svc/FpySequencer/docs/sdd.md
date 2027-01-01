# Svc::FpySequencer

## 1. Introduction

`Svc::FpySequencer` is an active component.
**The FpySequencer is currently in development. Use at own risk**

The FpySequencer loads, validates and runs up to one Fpy sequence at a time.

The FpySequencer is primarily composed of a state machine and a runtime environment. The state machine controls the loading, validation, starting and stopping of the sequence, and the actual execution takes place in a sectioned-off runtime.

The FpySequencer runs files compiled by `fprime-fpyc` (in the `fprime-gds` package). See the compiler documentation for the details of the Fpy language.

> [!CAUTION]
> The FpySequencer depends on `float` and `double` conforming to IEEE-754 standard on the target system. Users should ensure `SKIP_FLOAT_IEEE_754_COMPLIANCE` is defined as `0` to guarantee compliance.

> [!CAUTION]
> The FpySequencer depends on a 2's complement representation of integers.

## 2. Requirements

| **ID**      | **Requirement**                                                                                                                                   | **Verification**                |
| ----------- | ------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------- |
| FPY-SEQ-001 | The sequencer shall support branching on conditionals.                                                                                            | Unit Test                       |
| FPY-SEQ-002 | The sequencer shall support arithmetic and logical operations on 64bit signed, unsigned, and floating point numbers.                              | Unit Test                       |
| FPY-SEQ-003 | The sequencer shall support accessing telemetry.                                                                                                  | Unit Test                       |
| FPY-SEQ-004 | The sequencer shall support accessing the parameter database.                                                                                     | Unit Test                       |
| FPY-SEQ-005 | The sequencer shall support calling subroutines with arguments and a single return value.                                                         | Unit Test                       |
| FPY-SEQ-006 | The sequencer shall support scoped variables.                                                                                                     | Unit Test                       |
| FPY-SEQ-007 | The sequencer shall support executing directives at relative times.                                                                               | Unit Test                       | 
| FPY-SEQ-008 | The sequencer shall support executing directives at absolute times.                                                                               | Unit Test                       | 
| FPY-SEQ-009 | The sequencer shall support sequence-local variables.                                                                                             | Unit Test                       |
| FPY-SEQ-010 | The sequencer shall support dispatching commands with dynamic and constant arguments.                                                             | Unit Test                       |
| FPY-SEQ-011 | The sequencer shall support running sequences with arguments.                                                                                     | Unit Test                       |
| FPY-SEQ-012 | The sequencer shall read a binary-encoded sequence file of the format produced by the `fprime-fpyc` compiler (in the `fprime-gds` package)                                                        | Unit Test                       |
| FPY-SEQ-013 | The sequencer shall support sending commands for dispatch.                                                                                        | Unit Test                       |
| FPY-SEQ-014 | The sequencer shall support parameterized sequences.                                                                                              | Unit Test                       |
| FPY-SEQ-015 | The sequencer shall support conversions between F Prime signed, unsigned, and floating-point primitive types and their equivalent 64-bit types.   | Unit Test                       |
| FPY-SEQ-016 | The sequencer shall support exiting the sequence execution with a specified exit code.                                                            | Unit Test                       |
| FPY-SEQ-017 | The sequencer shall support looping constructs.                                                                                                   | Unit Test                       |
| FPY-SEQ-018 | The sequencer shall support NO OP functionality.                                                                                                  | Unit Test                       |
| FPY-SEQ-019 | The sequencer shall support working with complex modeled data structures (Arrays, Serializables).                                                 | Unit Test                       |
| FPY-SEQ-021 | The sequencer shall support the directives described in the [Directives](#directives) section.                                                    | Unit Test                       |
| FPY-SEQ-022 | The sequencer shall send the sequence file path and arguments on `seqStartOut` when it begins validating a sequence. | Unit Test |
| FPY-SEQ-023 | The sequencer shall emit `SequenceDone` with the file path and send `OK` on `seqDoneOut` when a sequence completes. | Unit Test |
| FPY-SEQ-024 | The sequencer shall send `EXECUTION_ERROR` on `seqDoneOut` when a sequence fails validation or execution. | Unit Test |
| FPY-SEQ-025 | The sequencer shall emit `SequenceCancelled` and send `EXECUTION_ERROR` on `seqDoneOut` when a sequence is cancelled. | Unit Test |
| FPY-SEQ-026 | The sequencer shall count completed, failed and cancelled sequences in `SequencesSucceeded`, `SequencesFailed` and `SequencesCancelled`. | Unit Test (succeeded and failed counts), Inspection (cancelled count, channel write) |
| FPY-SEQ-027 | The sequencer shall write `State`, `SeqPath`, `StatementsDispatched` and `StatementsFailed` each time it processes a `tlmWrite` call. | Inspection |
| FPY-SEQ-028 | The sequencer shall report the last directive error in `LastDirectiveError`, `DirectiveErrorIndex` and `DirectiveErrorId`. | Inspection |
| FPY-SEQ-029 | The sequencer shall emit `InvalidSeqRunCall` and send `EXECUTION_ERROR` on `seqDoneOut`, without disturbing the sequence in progress, when a `seqRunIn` request arrives while it is not idle. | Unit Test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

![Component Svc.FpySequencer](img/FpySequencer.svg)

Special ports: `timeCaller` (time get), `cmdRegOut` (command registration), `cmdIn` (command receive), `cmdResponseOut` (command response), `logTextOut` (text event), `logOut` (event), `tlmOut` (telemetry), `prmGet` (parameter get), `prmSet` (parameter set).

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `cmdOut` | `output` | `Fw.Com` | Send sequence commands for dispatch | FPY-SEQ-010, FPY-SEQ-013 |
| `cmdResponseIn` | `async input` | `Fw.CmdResponse` | Receive responses to sequence commands (priority 5, assert) | - |
| `pingIn` | `async input` | `Svc.Ping` | Receive health ping (priority 10, drop) | - |
| `pingOut` | `output` | `Svc.Ping` | Answer health ping | - |
| `checkTimers` | `sync input` | `Svc.Sched` | Trigger wake-up and timeout checks | FPY-SEQ-007, FPY-SEQ-008 |
| `checkTimersInternal` | `internal` | - | Run the timer check on the component thread (priority 4, assert) | FPY-SEQ-007, FPY-SEQ-008 |
| `tlmWrite` | `sync input` | `Svc.Sched` | Trigger a write of all telemetry | FPY-SEQ-027 |
| `tlmWriteInternal` | `internal` | - | Write telemetry on the component thread (priority 1, hook) | - |
| `seqRunIn` | `async input` | `Svc.CmdSeqIn` | Request a sequence run from a component (priority 7, assert) | FPY-SEQ-011, FPY-SEQ-012, FPY-SEQ-014, FPY-SEQ-029 |
| `seqCancelIn` | `async input` | `Svc.CmdSeqCancel` | Request cancel of the current sequence (priority 8, assert) | - |
| `seqStartOut` | `output` | `Svc.CmdSeqIn` | Notify that a sequence started | FPY-SEQ-022 |
| `seqDoneOut` | `output` | `Fw.CmdResponse` | Notify that a sequence finished or that a `seqRunIn` request was rejected | FPY-SEQ-023, FPY-SEQ-024, FPY-SEQ-025, FPY-SEQ-029 |
| `getTlmChan` | `output` | `Fw.TlmGet` | Read a telemetry channel for a directive | FPY-SEQ-003 |
| `getParam` | `output` | `Fw.PrmGet` | Read a parameter value for a directive | FPY-SEQ-004 |
| `serialOut` | `output [Svc.Fpy.SerialPortIndex.MAX_SERIAL_PORTS]` | `serial` | Send serializable data popped from the stack | FPY-SEQ-019 |
| `timeCaller` | `time get` | `Fw.Time` | Get time for events, telemetry and directives | - |
| `cmdRegOut` | `command reg` | `Fw.CmdReg` | Register the sequencer commands | - |
| `cmdIn` | `command recv` | `Fw.Cmd` | Receive the sequencer commands | FPY-SEQ-011, FPY-SEQ-012, FPY-SEQ-014 |
| `cmdResponseOut` | `command resp` | `Fw.CmdResponse` | Respond to the sequencer commands | FPY-SEQ-011, FPY-SEQ-012, FPY-SEQ-014 |
| `logTextOut` | `text event` | `Fw.LogText` | Send events as text | - |
| `logOut` | `event` | `Fw.Log` | Send the sequencer events | - |
| `tlmOut` | `telemetry` | `Fw.Tlm` | Write the sequencer telemetry channels | - |
| `prmGet` | `param get` | `Fw.PrmGet` | Load the sequencer parameters | - |
| `prmSet` | `param set` | `Fw.PrmSet` | Save the sequencer parameters | - |
| `directive_waitRel` | `internal` | - | Run the `waitRel` directive on the component thread (priority 6, assert) | FPY-SEQ-007, FPY-SEQ-021 |
| `directive_waitAbs` | `internal` | - | Run the `waitAbs` directive on the component thread (priority 6, assert) | FPY-SEQ-008, FPY-SEQ-021 |
| `directive_goto` | `internal` | - | Run the `goto` directive on the component thread (priority 6, assert) | FPY-SEQ-017, FPY-SEQ-021 |
| `directive_if` | `internal` | - | Run the `if` directive on the component thread (priority 6, assert) | FPY-SEQ-001, FPY-SEQ-017, FPY-SEQ-021 |
| `directive_noOp` | `internal` | - | Run the `noOp` directive on the component thread (priority 6, assert) | FPY-SEQ-018, FPY-SEQ-021 |
| `directive_pushTlmVal` | `internal` | - | Run the `pushTlmVal` directive on the component thread (priority 6, assert) | FPY-SEQ-003, FPY-SEQ-021 |
| `directive_pushTlmValAndTime` | `internal` | - | Run the `pushTlmValAndTime` directive on the component thread (priority 6, assert) | FPY-SEQ-003, FPY-SEQ-021 |
| `directive_pushPrm` | `internal` | - | Run the `pushPrm` directive on the component thread (priority 6, assert) | FPY-SEQ-004, FPY-SEQ-021 |
| `directive_constCmd` | `internal` | - | Run the `constCmd` directive on the component thread (priority 6, assert) | FPY-SEQ-010, FPY-SEQ-021 |
| `directive_stackOp` | `internal` | - | Run the `stackOp` directive on the component thread (priority 6, assert) | FPY-SEQ-002, FPY-SEQ-015, FPY-SEQ-021 |
| `directive_exit` | `internal` | - | Run the `exit` directive on the component thread (priority 6, assert) | FPY-SEQ-016, FPY-SEQ-021 |
| `directive_allocate` | `internal` | - | Run the `allocate` directive on the component thread (priority 6, assert) | FPY-SEQ-021 |
| `directive_storeRelConstOffset` | `internal` | - | Run the `storeRelConstOffset` directive on the component thread (priority 6, assert) | FPY-SEQ-006, FPY-SEQ-021 |
| `directive_loadRel` | `internal` | - | Run the `loadRel` directive on the component thread (priority 6, assert) | FPY-SEQ-006, FPY-SEQ-021 |
| `directive_pushVal` | `internal` | - | Run the `pushVal` directive on the component thread (priority 6, assert) | FPY-SEQ-021 |
| `directive_discard` | `internal` | - | Run the `discard` directive on the component thread (priority 6, assert) | FPY-SEQ-021 |
| `directive_memCmp` | `internal` | - | Run the `memCmp` directive on the component thread (priority 6, assert) | FPY-SEQ-021 |
| `directive_stackCmd` | `internal` | - | Run the `stackCmd` directive on the component thread (priority 6, assert) | FPY-SEQ-010, FPY-SEQ-021 |
| `directive_pushTime` | `internal` | - | Run the `pushTime` directive on the component thread (priority 6, assert) | FPY-SEQ-021 |
| `directive_setSeed` | `internal` | - | Run the `setSeed` directive on the component thread (priority 6, assert) | FPY-SEQ-021 |
| `directive_pushRand` | `internal` | - | Run the `pushRand` directive on the component thread (priority 6, assert) | FPY-SEQ-021 |
| `directive_getField` | `internal` | - | Run the `getField` directive on the component thread (priority 6, assert) | FPY-SEQ-019, FPY-SEQ-021 |
| `directive_peek` | `internal` | - | Run the `peek` directive on the component thread (priority 6, assert) | FPY-SEQ-021 |
| `directive_storeRel` | `internal` | - | Run the `storeRel` directive on the component thread (priority 6, assert) | FPY-SEQ-006, FPY-SEQ-021 |
| `directive_call` | `internal` | - | Run the `call` directive on the component thread (priority 6, assert) | FPY-SEQ-005, FPY-SEQ-021 |
| `directive_return` | `internal` | - | Run the `return` directive on the component thread (priority 6, assert) | FPY-SEQ-005, FPY-SEQ-021 |
| `directive_loadAbs` | `internal` | - | Run the `loadAbs` directive on the component thread (priority 6, assert) | FPY-SEQ-009, FPY-SEQ-021 |
| `directive_storeAbs` | `internal` | - | Run the `storeAbs` directive on the component thread (priority 6, assert) | FPY-SEQ-009, FPY-SEQ-021 |
| `directive_storeAbsConstOffset` | `internal` | - | Run the `storeAbsConstOffset` directive on the component thread (priority 6, assert) | FPY-SEQ-009, FPY-SEQ-021 |
| `directive_popEvent` | `internal` | - | Run the `popEvent` directive on the component thread (priority 6, assert) | FPY-SEQ-021 |
| `directive_popSerializable` | `internal` | - | Run the `popSerializable` directive on the component thread (priority 6, assert) | FPY-SEQ-019, FPY-SEQ-021 |

### 3.3. State

#### States

The following diagram represents the states of the `FpySequencer`, modeled as the state machine `SequencerStateMachine` in [`FpySequencerStateMachine.fppi`](../FpySequencerStateMachine.fppi).


```mermaid
stateDiagram-v2
  direction LR
  state "IDLE
entry / clearBreakpoint, clearSequenceFile
    ------------------------------------------------------
    cmd_SET_BREAKPOINT / setBreakpoint
    cmd_CLEAR_BREAKPOINT / clearBreakpoint 
  " as IDLE

  state "VALIDATING
    enter / report_seqStarted, validate
    ------------------------------------------------------
    cmd_SET_BREAKPOINT / setBreakpoint
    cmd_CLEAR_BREAKPOINT / clearBreakpoint
  " as VALIDATING

  state VALID <<choice>>

  state "AWAITING_CMD_RUN_VALIDATED
    enter / resp_OK
    ------------------------------------------------------
    cmd_SET_BREAKPOINT / setBreakpoint
    cmd_CLEAR_BREAKPOINT / clearBreakpoint
  " as AWAITING_CMD_RUN_VALIDATED

  state "RUNNING entry / resetRuntime
  " as RUNNING {
    state BREAK_CHECK <<choice>>

    state "DISPATCH_STATEMENT
      enter / dispatch 
    " as DISPATCH_STATEMENT

    state "PAUSED
      entry / clearBreakBeforeNextLine, if breakOnce: clearBreakpoint
      -------------------------------------------------------------
    " as PAUSED

    [*] --> BREAK_CHECK
    BREAK_CHECK --> PAUSED: if break
    BREAK_CHECK --> DISPATCH_STATEMENT: if not break

    PAUSED --> DISPATCH_STATEMENT: cmd_CONTINUE
    PAUSED --> DISPATCH_STATEMENT: cmdSTEP/setBreakBeforeNextLine

    DISPATCH_STATEMENT --> [*]: noMoreStatements/resp_OK
    DISPATCH_STATEMENT --> [*]: failure/resp_EXECUTION_ERROR 
    DISPATCH_STATEMENT --> AWAITING_STATEMENT_RESPONSE: success


    AWAITING_STATEMENT_RESPONSE --> [*]: failure/resp_EXECUTION_ERROR 
    AWAITING_STATEMENT_RESPONSE --> [*]: timeout
    AWAITING_STATEMENT_RESPONSE --> SLEEPING: beginSleep
    AWAITING_STATEMENT_RESPONSE --> BREAK_CHECK: success

    SLEEPING --> [*]: timeout/resp_EXECUTION_ERROR
    SLEEPING --> [*]: error/resp_EXECUTION_ERROR

    SLEEPING --> BREAK_CHECK: shouldWake

  }

  IDLE --> VALIDATING: cmd_VALIDATE/setSequenceFilePath
  IDLE --> VALIDATING: cmd_RUN/setSequenceFilePath

  VALID --> RUNNING: if cmd_RUN
  VALID --> AWAITING_CMD_RUN_VALIDATED: if cmd_VALIDATE

  VALIDATING --> IDLE:  failure/seqFailed,resp_EXECUTION_ERROR
  VALIDATING --> VALID: success
  VALIDATING --> IDLE: cmd_CANCEL/seqCancelled,resp_EXECUTION_ERROR

  AWAITING_CMD_RUN_VALIDATED --> IDLE: cmd_CANCEL/seqCancelled
  AWAITING_CMD_RUN_VALIDATED --> RUNNING: cmd_RUN_VALIDATED

  RUNNING --> IDLE: failure
  RUNNING --> IDLE: noMoreStatements

```

### 3.4. Configuration and Setup

#### File Sandbox

`configureSandbox(directory)` optionally restricts the files the sequencer opens to a directory, in the same way as the `Os::SandboxedFile` sandboxes of the file-handling components. The directory may be absolute or relative to the current working directory. Once configured, a sequence file (`RUN`, `RUN_ARGS`, `VALIDATE`, `VALIDATE_ARGS` and the `seqRunIn` port) or a `DUMP_STACK_TO_FILE` output file whose name resolves outside the directory is rejected with the `FileOutsideSandbox` event before the file is opened. Until `configureSandbox()` is called, any path is allowed, which keeps existing deployments unchanged. Call it from topology setup code. Path checking is textual and does not follow symbolic links.

### 3.5. Port Handlers

#### Directives

See `directives.md` for documentation on all directives.

## 4. Ground Interface

### 4.1. Commands

| Command | Kind | Description | Requirements |
|---|---|---|---|
| `RUN` | async | Loads, validates and runs a sequence | FPY-SEQ-012 |
| `RUN_ARGS` | async | Loads, validates and runs a sequence, passing arguments to it | FPY-SEQ-011, FPY-SEQ-012, FPY-SEQ-014 |
| `VALIDATE` | async | Loads and validates a sequence. Mutually exclusive with RUN | FPY-SEQ-012 |
| `VALIDATE_ARGS` | async | Loads and validates a sequence with arguments. Mutually exclusive with RUN | FPY-SEQ-011, FPY-SEQ-012, FPY-SEQ-014 |
| `RUN_VALIDATED` | async | Must be called after VALIDATE. Runs the sequence that was validated. | - |
| `CANCEL` | async | Cancels a running or validated sequence. After running CANCEL, the sequencer should return to IDLE | - |
| `SET_BREAKPOINT` | async | Sets a breakpoint at the specified statement index. When reached, execution will pause before dispatching that statement. | - |
| `BREAK` | async | Immediately pauses execution before dispatching the next statement. Will break once, then continue normal execution. | - |
| `CONTINUE` | async | Continues automatic execution of the sequence after it has been paused. If a breakpoint is still set, execution may pause again. | - |
| `CLEAR_BREAKPOINT` | async | Clears any set breakpoint, but does not continue executing the sequence. | - |
| `STEP` | async | When paused, executes the next statement then returns to paused state. Not valid during automatic execution. | - |
| `DUMP_STACK_TO_FILE` | async | Writes the contents of the stack to a file. Not valid during automatic execution. | - |

#### Debugging Commands

The FpySequencer has a set of debugging commands which can be used to pause and step through sequences. They should not be necessary for nominal use cases.

### 4.2. Parameters

| Parameter | Type | Description | Requirements |
|---|---|---|---|
| `STATEMENT_TIMEOUT_SECS` | `F32` | the number of seconds to wait before giving up on a directive or command. if <= 0 or greater than U32 max, never time out. accuracy of this timeout is determined by the rate group driving this component. it will be rounded up | - |
| `SEQ_BASE_DIR` | `string size FileNameStringSize` | the base directory relative to which sequence file paths are resolved. a '/' separator is inserted between this base dir and the input sequence file path (no separator when the base dir is empty) before resolution occurs following the rules of Os::File::open. | - |

### 4.3. Telemetry

| Channel | Type | Description | Requirements |
|---|---|---|---|
| `State` | `FwEnumStoreType` | the current state of the sequencer | FPY-SEQ-027 |
| `SequencesSucceeded` | `U64` | the number of sequences successfully completed | FPY-SEQ-026 |
| `SequencesFailed` | `U64` | the number of sequences that failed to validate or execute | FPY-SEQ-026 |
| `SequencesCancelled` | `U64` | the number of sequences that were cancelled | FPY-SEQ-026 |
| `StatementsDispatched` | `U64` | the number of statements dispatched (successfully or otherwise) total. Note this is distinct from the number of statements executed. This number just tracks how many we've sent out | FPY-SEQ-027 |
| `StatementsFailed` | `U64` | the number of statements that failed to execute | FPY-SEQ-027 |
| `LastDirectiveError` | `Fpy.DirectiveErrorCode` | the error code of the last directive that ran | FPY-SEQ-028 |
| `DirectiveErrorIndex` | `U64` | the index of the last directive to error | FPY-SEQ-028 |
| `DirectiveErrorId` | `Fpy.DirectiveId` | the id of the last directive to error | FPY-SEQ-028 |
| `SeqPath` | `string size FileNameStringSize` | the currently running sequence | FPY-SEQ-027 |
| `Debug_ReachedEndOfFile` | `bool` | true if there are no statements remaining in the sequence file | - |
| `Debug_NextStatementReadSuccess` | `bool` | true if we were able to deserialize the next statement successfully | - |
| `Debug_NextStatementOpcode` | `U8` | the opcode of the next statement to dispatch. | - |
| `Debug_NextStatementIndex` | `U32` | the index of the next statement to be executed | - |
| `Debug_NextCmdOpcode` | `FwOpcodeType` | if the next statement is a cmd directive, the opcode of that cmd | - |
| `Debug_StackSize` | `Fpy.StackSizeType` | the size of the stack in bytes | - |
| `BreakpointInUse` | `bool` | whether or not to break at the breakpoint index | - |
| `BreakpointIndex` | `U32` | the current breakpoint index. The sequence will break at this point just before dispatching the directive at this index | - |
| `BreakOnlyOnceOnBreakpoint` | `bool` | whether or not to remove the breakpoint after breaking on it | - |
| `BreakBeforeNextLine` | `bool` | whether or not to break before dispatching the next line, independent of what line it is. can be used in combination with breakpointIndex | - |
| `PRM_STATEMENT_TIMEOUT_SECS` | `F32` | value of prm STATEMENT_TIMEOUT_SECS | - |
| `PRM_SEQ_BASE_DIR` | `string size FileNameStringSize` | value of prm SEQ_BASE_DIR | - |

### 4.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `InvalidCommand` | warning high | "Cannot execute command in state {}" | - |
| `InvalidSeqRunCall` | warning high | "Cannot run sequence from a port in state {}" | FPY-SEQ-029 |
| `InvalidSeqCancelCall` | warning high | "Cannot cancel sequence from a port in state {}" | - |
| `FileOpenError` | warning high | "File open error encountered while opening {}: {}" | - |
| `FileWriteError` | warning high | "File write error encountered while writing {} bytes to {}: {}" | - |
| `FileReadError` | warning high | "File read error encountered while reading {} of file {}: {}" | - |
| `EndOfFileError` | warning high | "End of file encountered unexpectedly while reading {} of file {}" | - |
| `FileReadDeserializeError` | warning high | "Deserialize error encountered while reading {} of file {}: {} ({} bytes left out of {})" | - |
| `WrongSchemaVersion` | warning high | "Expected schema version {}, found {}" | - |
| `WrongCRC` | warning high | "Expected CRC {}, actual was {}" | - |
| `ExtraBytesInSequence` | warning high | "File had {} extra bytes at the end" | - |
| `InsufficientBufferSpace` | warning high | "Buffer capacity of {} was not big enough for sequence {}" | - |
| `FileApiError` | warning high | "File system API error encountered while operating on file {}: {}" | - |
| `SequenceFilePathTooLong` | warning high | "Sequence file path was truncated: base directory {} and file name {} together exceed the maximum path length" | - |
| `CommandFailed` | warning high | "Failed to execute command opcode {} index {} in sequence file {}: response was {}" | - |
| `SequenceDone` | activity high | "Completed sequence file {}" | FPY-SEQ-023 |
| `SequenceCancelled` | activity high | "Cancelled sequence file {}" | FPY-SEQ-025 |
| `SequenceExitedWithError` | warning high | "Sequence {} exited with error code {}" | - |
| `UnknownSequencerDirective` | warning high | "Unknown sequencer directive id {} at index {} in file {}" | - |
| `CmdResponseWhileNotRunningSequence` | warning low | "Received a command response while not running a sequence (was in state {} opcode was {} response code {})" | - |
| `CmdResponseFromOldSequence` | warning low | "Received a response from cmd opcode {} (response {}), but it was from a previous sequence, not the current one (old idx: {}, current idx: {})" | - |
| `CmdResponseWhileNotAwaiting` | warning high | "Received a response from cmd opcode {} (response {}) from this sequence, but was not awaiting a response" | - |
| `CmdResponseWhileAwaitingDirective` | warning high | "Received a response from cmd opcode {} (response {}) from this sequence, but was awaiting directive opcode {}" | - |
| `WrongCmdResponseOpcode` | warning high | "Received a response from cmd opcode {} (response {}) from this sequence, but was expecting a response from command opcode {}" | - |
| `WrongCmdResponseIndex` | warning high | "Received a response from the correct cmd (opcode {} response {}), but it was for a different instance of that opcode in the same sequence (actual idx {} expected {})" | - |
| `DirectiveDeserializeError` | warning high | "Deserialize error encountered while reading directive opcode {} at index {}: {} ({} bytes left out of {})" | - |
| `MismatchedTimeBase` | warning high | "getTime() time base was {}, but tried to operate on it with time base {}" | - |
| `MismatchedTimeContext` | warning high | "getTime() time context was {}, but tried to operate on it with time context {}" | - |
| `CommandTimedOut` | warning high | "A command opcode {} at index {} timed out in sequence {}, causing the sequence to fail" | - |
| `DirectiveTimedOut` | warning high | "A directive opcode {} at index {} timed out in sequence {}, causing the sequence to fail" | - |
| `TooManySequenceArgs` | warning high | "A sequence specified it had {} args but the max was {}" | - |
| `TooManySequenceDirectives` | warning high | "A sequence specified it had {} directives but the max was {}" | - |
| `ArgSizeMismatch` | warning high | "Expected {} bytes of arguments, but received {} in sequence file {}" | - |
| `ArgSizeExceedsCapacity` | warning high | "Argument size {} exceeds the {} byte argument buffer" | - |
| `ArgTotalSizeExceedsStackLimit` | warning high | "Arguments of size {} would exceed max stack size." | - |
| `SequencePaused` | activity high | "Sequence paused before dispatching directive index {}" | - |
| `BreakpointSet` | activity high | "Breakpoint set before directive index {}. Will break once: {}" | - |
| `BreakpointCleared` | activity high | "Breakpoint cleared" | - |
| `LogFatal` | fatal | "Sequence {}: {}" | - |
| `LogWarningHi` | warning high | "Sequence {}: {}" | - |
| `LogWarningLo` | warning low | "Sequence {}: {}" | - |
| `LogCommand` | command | "Sequence {}: {}" | - |
| `LogActivityHi` | activity high | "Sequence {}: {}" | - |
| `LogActivityLo` | activity low | "Sequence {}: {}" | - |
| `LogDiagnostic` | diagnostic | "Sequence {}: {}" | - |
| `DirectiveWhileNotAwaiting` | warning low | "Ignored directive {} because the sequencer was not awaiting a statement response (was in state {})" | - |
| `DirectiveFromOldSequence` | warning low | "Ignored directive {} because it was from a previous sequence, not the current one (old idx: {}, current idx: {})" | - |
| `FileOutsideSandbox` | warning high | "File {} is outside the configured sandbox directory {}" | - |

## 5. Example Uses

A blocking `RUN` of a sequence whose statement is a command directive:

```mermaid
sequenceDiagram
    participant Ground as Command source
    participant FpySequencer
    participant Dispatcher as Command dispatcher
    participant Client as Sequence client
    Ground->>FpySequencer: RUN(fileName, BLOCK)
    Note over FpySequencer: IDLE to VALIDATING
    FpySequencer->>Client: seqStartOut(filePath, args)
    Note over FpySequencer: validate the sequence file, enter RUNNING
    loop each command statement
        FpySequencer->>FpySequencer: directive_constCmd(directive, sequenceIndex)
        FpySequencer->>Dispatcher: cmdOut(cmdBuf, cmdUid)
        Dispatcher->>FpySequencer: cmdResponseIn(opCode, cmdUid, response)
    end
    Note over FpySequencer: no more statements, event SequenceDone
    FpySequencer->>Client: seqDoneOut(OK)
    FpySequencer->>Ground: command response OK
    Note over FpySequencer: RUNNING to IDLE
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| None | None |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/FpySequencer/checks/index.html)
