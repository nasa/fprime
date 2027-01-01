# Svc::CmdSequencer Component

## 1. Introduction

`Svc::CmdSequencer` is an active component.

The command sequencer is a component that iterates through a set of commands contained in binary form in a file located in a file system available to the sequencer. A command to the sequencer specifies the file to execute. The file can contain commands that execute immediately, after a delay, or at an absolute time. The sequence will abort if any given command in the sequence returns a failed status.

## 2. Requirements

The requirements for `Svc::CmdSequencer` are as follows:

Requirement | Description | Verification Method | Rationale
----------- | ----------- | ------------------- | --------
ISF-CMDS-001 | The `Svc::CmdSequencer` component shall read sequence files. | Unit Test | CmdSequencer gets commands from the sequence file.
ISF-CMDS-002 | The `Svc::CmdSequencer` component shall validate the sequence files with a CRC. | Unit Test | CmdSequencer need to know it has a valid file.
ISF-CMDS-003 | The `Svc::CmdSequencer` component shall provide a command to validate the sequence file. | Unit Test | Waiting to validate the file only when running it can cause operational issues
ISF-CMDS-004 | The `Svc::CmdSequencer` component shall cancel the sequence upon receiving a failed command status. | Unit Test | A sequence should not continue if a command fails since subsequent commands may depend on the outcome
ISF-CMDS-005 | The `Svc::CmdSequencer` component shall provide a command to cancel the existing sequence | Unit Test | Operator should be able to cancel the sequence if it is hung or needs to be stopped.
ISF-CMDS-006 | The `Svc::CmdSequencer` component shall provide a per-command timeout that restarts for each dispatched command. | Unit Test | Sequencer should quit if a component fails to send a command response
ISF-CMDS-007 | The component shall send each record's command buffer on `comCmdOut` with context 0 once its time tag is reached. | Unit Test | Defines the command data sent for dispatch.
ISF-CMDS-008 | The component shall emit `CS_CommandComplete` and increment `CS_CommandsExecuted` for each `OK` command response received while a sequence runs. | Unit Test | Operators track sequence progress.
ISF-CMDS-009 | The component shall emit `CS_SequenceComplete`, increment `CS_SequencesCompleted` and send `OK` on `seqDone` when the last command completes. | Unit Test | Callers and operators learn that the sequence succeeded.
ISF-CMDS-010 | The component shall send `EXECUTION_ERROR` on `seqDone` when a sequence is cancelled, times out or has a failed command. | Unit Test | Callers learn that the sequence did not complete.
ISF-CMDS-011 | The component shall emit `CS_SequenceLoaded` and increment `CS_LoadCommands` for each sequence file loaded. | Unit Test (event), Inspection (channel) | Operators confirm which file was loaded.
ISF-CMDS-012 | The component shall increment `CS_CancelCommands` for each cancel request received while a sequence runs. | Inspection | Operators count cancellations.
ISF-CMDS-013 | The component shall increment `CS_Errors` with each `CS_CommandError` and each sequence file event mapped to this requirement in the Events table. | Unit Test (`CS_CommandError`), Inspection (file events) | Operators see a single error count.
ISF-CMDS-014 | The component shall report the running file in `CS_CurrentSequence` and `<no seq>` when the sequence completes. | Unit Test | Operators see which sequence is running.

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

#### Component Context

![Component IBD](img/CmdSequencerIBD.jpg)

#### Component Interface

![Component BDD](img/CmdSequencerBDD.jpg)

![Component Svc.CmdSequencer](img/CmdSequencer.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `cmdRegOut` | `command reg` | `Fw.CmdReg` | Framework command registration | - |
| `cmdIn` | `command recv` | `Fw.Cmd` | Framework command input port | ISF-CMDS-001, ISF-CMDS-002, ISF-CMDS-003, ISF-CMDS-005 |
| `cmdResponseOut` | `command resp` | `Fw.CmdResponse` | Framework command status port | ISF-CMDS-001, ISF-CMDS-002, ISF-CMDS-003, ISF-CMDS-005 |
| `logOut` | `event` | `Fw.Log` | Framework binary log output port | ISF-CMDS-002, ISF-CMDS-003, ISF-CMDS-004, ISF-CMDS-005, ISF-CMDS-006, ISF-CMDS-008, ISF-CMDS-009, ISF-CMDS-011 |
| `LogText` | `text event` | `Fw.LogText` | Framework text log output port | - |
| `tlmOut` | `telemetry` | `Fw.Tlm` | Framework telemetry port | ISF-CMDS-008, ISF-CMDS-009, ISF-CMDS-011, ISF-CMDS-012, ISF-CMDS-013, ISF-CMDS-014 |
| `timeCaller` | `time get` | `Fw.Time` | Framework time port | - |
| `pingIn` | `async input` | `Svc.Ping` | Input ping call | - |
| `pingOut` | `output` | `Svc.Ping` | Reply for ping | - |
| `schedIn` | `async input` | `Svc.Sched` | Scheduler input - timed commands will be checked | ISF-CMDS-006 |
| `comCmdOut` | `output` | `Fw.Com` | Sends command buffers for each command in sequence | ISF-CMDS-007 |
| `cmdResponseIn` | `async input` | `Fw.CmdResponse` | Received status of last dispatched command | ISF-CMDS-004 |
| `seqRunIn` | `async input` | `Svc.CmdSeqIn` | Receives requests for running sequences from other components | ISF-CMDS-001, ISF-CMDS-002 |
| `seqDispatchIn` | `async input` | `Svc.FileDispatch` | Receives file dispatches to run sequences | ISF-CMDS-001, ISF-CMDS-002 |
| `seqCancelIn` | `async input` | `Svc.CmdSeqCancel` | Receives requests to cancel the running sequence | - |
| `seqStartOut` | `output` | `Svc.CmdSeqIn` | Notifies that a sequence has started running | - |
| `seqDone` | `output` | `Fw.CmdResponse` | outputs status of sequence run; meant to be used with `seqRunIn` | ISF-CMDS-009, ISF-CMDS-010 |

### 3.3. State

#### Component State

The `CmdSequencer` does not have any significant state machines.

### 3.4. Configuration and Setup

#### Configuration

##### setTimeout (Optional)

The `setTimeout()` public method sets the command timeout value. When a command is being executed by a component, this value specifies a timeout in seconds that will abort the sequence if exceeded. The default value of zero means that there will be no timeout.

##### setSequenceFormat (Optional)

This function has a single argument of type [`CmdSequencer::Sequence&`](#Sequence).
By default, `CmdSequencer` uses an instance of
[`FPrimeSequence`](#F_Prime_Sequence) to load and run binary sequences
conforming to the specification given in
[**F Prime Sequence Format**](#F_Prime_Sequence_Format).
After you call `setSequenceFormat`, `CmdSequencer` uses the object
passed in as its argument to load and run sequences.
By defining a suitable subclass of [`CmdSequencer::Sequence&`](#Sequence)
and passing in an instance of this subclass,
you can use a project-specific sequence format. You can also change
the internal representation for the sequence: for example, you can have
the `Sequence` subclass read the next record from the disk instead of loading
the entire sequence into memory (in this case, the `loadFile` operation would load
just the fixed-length header).

##### allocateBuffer

The `allocateBuffer()` public method passes a memory allocator to provide memory for the sequence buffer needed by `cmdSequencer`. The user will provide an instance of a sub-class of `Fw::MemAllocator` that implements memory allocation. An example of this using the heap can be found in `Fw/Types/MallocAllocator.hpp`. The buffer capacity is the size actually granted by the allocator, which may be smaller than the request. Allocation must return a non-null buffer large enough for a sequence header; otherwise initialization asserts. Files larger than the granted capacity are rejected by the existing file-size checks.

<a name="loadSequence"></a>
##### loadSequence (Optional)

This function takes a single argument `fileName` of type `Fw::String`.
When you call this function, `CmdSequencer` loads the sequence file `fileName`
into its buffer so that you can execute it later by calling
[`seqRunIn`](#seqRunIn). `fileName` can be at most `FileNameStringSize`
characters long.

This function issues events, so you must connect the event topology before
calling this function.

##### deallocateBuffer

The `deallocateBuffer()` method is used to deallocate the buffer supplied in `allocateBuffer()` method. It should be called before the destructor.

##### configureSandbox (Optional)

The `configureSandbox()` public method restricts sequence file loads to a directory, in the same way as the
`Os::SandboxedFile` sandboxes of the file-handling components. The directory may be absolute or relative to the
current working directory. Once configured, every load (`CS_VALIDATE`, `CS_RUN`, `seqRunIn`, `seqDispatchIn` and
[`loadSequence`](#loadSequence)) whose file name resolves outside the directory, for example through `..` segments
or an absolute path elsewhere, is rejected with the `CS_FileOutsideSandbox` event before the file is opened. The
check runs before the sequence format opens the file, so it applies to every format, including one set with
`setSequenceFormat`.

Until `configureSandbox()` is called, any path is allowed, which keeps existing deployments unchanged. Call it from
topology setup code. Path checking is textual and does not follow symbolic links (see `Os::SandboxedFile`).

### 3.5. Port Handlers

#### schedIn

The `schedIn` port checks to see if there is a timed command pending. If the timer for a pending command has expired, the command is dispatched. If there is a command being executed, the command timeout timer is also checked. If it has expired, a warning event is emitted and the sequence is aborted. A time in a different time base never counts as an expiration.

If the time base reported by the time source differs from the time base of a pending command timer or of the command timeout timer, the timer can no longer be evaluated. `schedIn` then emits the `CS_TimeBaseMismatch` event, increments the error count, and cancels the sequence as `CS_Cancel` does (including the `seqDone` error status). No command is dispatched and no timeout is declared on that call. A time base change between commands is detected the same way on the next `schedIn` call, because the timer for the next command is set in the time base the sequence was loaded with.

#### cmdResponseIn

The `cmdResponseIn` port is called when a command in a sequence is completed. If the command status is successful, the next command in the sequence is executed. If the command status is not successful, the sequence is aborted.

A response is accepted only when it answers the command the sequencer dispatched from the current record: a sequence must be running, a dispatched command must be waiting for its response, and the opcode reported with the response must equal the opcode of the dispatched command. Any other response, such as a late response to a command of a sequence that already timed out or was canceled, is reported with the `CS_UnexpectedCompletion` event and otherwise ignored: the sequence keeps running and the command timeout keeps counting. A response that arrives while the current record still waits for its time tag, a second response to a command already answered, and a response in manual step mode before the next step therefore all count as unexpected. In manual step mode, stepping to the next record before the previous command is answered abandons that command: its late response is unexpected as well. Only the opcode is compared, so a late response that carries the same opcode as the command now awaited is not distinguished from the awaited response. If the record does not hold a command packet with a readable opcode, the opcode check is skipped, so that the command dispatcher's rejection of the malformed command still fails the sequence.

<a name="seqRunIn"></a>
#### seqRunIn

This port takes two arguments: `filename`, the sequence file name, and
`args` of type `Svc.SeqArgs` (currently unused by this component). In
general, sending `filename` on this port has the same  effect as issuing
a `CS_Run` command with `filename` as the file name argument. The port
accepts file names up to `FileNameStringSize` characters, as does
`seqDispatchIn`, while the `CS_Run` file name argument is limited to
`FW_CMD_STRING_MAX_SIZE` characters. Events carry at most the first 60
characters of the file name, and the `CS_CurrentSequence` channel at most the
first `FW_TLM_STRING_MAX_SIZE` characters. If the
sequencer is in manual stepping mode (see `CS_Manual`), the request is
rejected: the `CS_InvalidMode` event is emitted and `EXECUTION_ERROR` is
returned on the `seqDone` port.

Whenever a request on this port (or on `seqDispatchIn`, which runs sequences the
same way) is rejected, `EXECUTION_ERROR` is returned on `seqDone` only if that
port is connected, so a topology may drive `seqRunIn` or `seqDispatchIn` without
wiring `seqDone`.

If `filename` is empty, then `CmdSequencer` runs the sequence stored in the
sequence buffer, without loading a sequence first. In order for this to work:

* You must already have called [`loadSequence`](#loadSequence).

* There must be a valid sequence in the buffer, i.e., `loadSequence` must have succeeded.

* You must not have validated or run any sequences since calling `loadSequence`, since
these operations clear the buffer.

#### pingIn

The `pingIn` port is called by the `Svc::Health` component to verify that the `CmdSequencer` thread is still functional. The handler simply takes the provided code and calls the `pingOut` port.

#### Command Handlers

##### CS_Validate
The `CS_Validate` command will validate that the format and checksum of a sequence file are correct without executing any commands in the file. This allows operators to validate a file prior to executing it.
##### CS_Run
The `CS_Run` command will execute a sequence. If a prior sequence is still running, the command is rejected with an execution error; the running sequence must complete or be canceled first. If a command returns a failed status, the sequence will be aborted.
##### CS_Cancel
The `CS_Cancel` command will cancel an existing sequence. If there is no sequence currently executing, the command will emit a warning event but not fail.
##### CS_Manual
The `CS_Manual` command will put the sequencer in a manual stepping mode, where the commands will be advanced by the `CS_Step` command. After entering this mode, the operator should issue a `CS_Run` command with `NO_BLOCK` to load the sequence (`CS_Run` with `BLOCK` is rejected with `CS_InvalidMode` in manual mode). In this mode, the sequence will be validated and loaded, but will not execute any commands until receiving the `CS_Start` command
##### CS_Start
The `CS_Start` command will execute the first command in the sequence in manual mode.
##### CS_Step
The `CS_Step` command will execute subsequent commands after receiving the `CS_Start` command. If the previously stepped command is a timed command still waiting for its time tag, the command is rejected with an execution error and the `CS_StepRecordPending` event, which reports the pending time tag; the pending command is kept and dispatched by `schedIn` when its time is reached, after which `CS_Step` is accepted again. Until then the sequence cannot be stepped past the pending record; the only way to abandon the wait is `CS_Cancel` (or `seqCancelIn`), which resets the sequence to its first record, so a subsequent `CS_Start` re-issues the commands already stepped.
##### CS_Auto
The `CS_Auto` command will change the sequencing mode from manual to automatic, which means that the sequencer will automatically execute commands upon loading. This command can only be run when there are no currently executing sequences. If a sequence is executing, a `CS_Cancel` followed by a `CS_Auto` will get the sequencer back to executing sequences automatically.
##### CS_JOIN_WAIT
The `CS_JOIN_WAIT` command waits for the running sequence to finish before returning its command response. It is intended for use after a `CS_RUN` issued in `NO_BLOCK` mode. If no sequence is running, it emits a warning event and returns OK immediately. If a completion response is already owed to a BLOCK-mode `CS_RUN` caller or a previous `CS_JOIN_WAIT` caller, the command is rejected with an execution error.

### 3.6. Component Structure

#### Types

The `CmdSequencer` class defines the following types:

* <a name="Sequence">`Sequence`</a>:
An abstract class representing a command sequence.
It provides the following pure virtual functions, which
its concrete subclasses must implement:

    * `loadFile`: Open a named sequence file from the disk and
validate the file. Fill in the member variable
`m_header` of type [`Sequence::Header`](#Sequence_Header)
with the header information for the current sequence.

    * `hasMoreRecords:` Return true if and only if there are more records
available in the current sequence.

    * `nextRecord`: Return a [`Sequence::Record`](#Sequence_Record)
object corresponding to the next record of the current sequence.
This function should succeed if `hasMoreRecords` returns `true`;
otherwise it should assert.

    * `reset`: Reset the current sequence to the beginning.
After calling this function, `hasMoreRecords` should return `true`,
unless the sequence has zero records.

    * `clear`: Clear the current sequence.
After calling this function, `hasMoreRecords` should return `false`.

* <a name="Sequence_Header">`Sequence::Header`</a>:
A class representing a sequence header.
It contains member variables corresponding to the header fields
of the [F Prime sequence format](#F_Prime_Sequence_Format).

* <a name="Sequence_Record">`Sequence::Record`</a>:
A class representing a sequence record.
It contains member variables corresponding to the record fields
of the [F Prime sequence format](#F_Prime_Sequence_Format).

* <a name="F_Prime_Sequence">`FPrimeSequence`</a>:
A concrete subclass of [`Sequence`](#Sequence)
that implements the virtual functions as follows:

    * `loadFile`: Open a named sequence file from the disk.
Read, deserialize, and store the header.
Read the binary records into a serial buffer *B*.
Extract the stored CRC from the file.
Check that the file format is valid according to the binary format
specified in [**F Prime Sequence Format**](#F_Prime_Sequence_Format).
Compute the CRC value of the binary header and records
and check it against the stored CRC value.

    * `hasMoreRecords`: Return `true` if and only if *B* has more data.

    * `nextRecord`: Deserialize and return the next record stored
in the serial buffer.

    * `reset`: Reset *B* for deserialization.

    * `clear`: Reset *B* for serialization.

#### Data formats

<a name="F_Prime_Sequence_Format"></a>
##### F Prime Sequence Format

An F Prime sequence file consists of a header followed by a list of records and a CRC value.

**Header:**
The format for the header is as follows. All numbers must be stored in big-endian format.

Header Field | Size (bytes) | Description
------------ | ------------ | -----------
File Size | 4 | Size of command record buffer following header, including the 4-byte CRC
Number of records | 4 | Number of records in the file
Time Base | 2 | Time Base for sequence (0xFFFF = don't care)
Context | 1 | Context for sequence (project specific) 0xFF = don't care

**Records:**
The format for each record is as follows:

Record Field | Size (bytes) | Description
------------ | ------------ | -----------
Descriptor | 1 | What kind of record it is. 0 = absolute time command, 1 = relative time command, 2 = end of sequence
Command Time | 8 | Start time of command. Depending on descriptor, will be relative or absolute. First four bytes are seconds of command, second four bytes are microseconds of command (must be less than 1,000,000; otherwise the record is rejected as `FW_DESERIALIZE_FORMAT_ERROR`).
Record Size | 4 | Size of command buffer
Command Buffer | >= 4 | Buffer containing command packet descriptor, command opcode, and zero or more serialized arguments.

**CRC value:**
The last 4 bytes of the file is a CRC of the entire file as computed by Utils/Hash.hpp

##### Sequence File Generator

A utility is provided that will convert a text file listing of commands and their argument to a binary sequence file.

It can be run by invoking:

`fprime-seqgen --help`

The syntax of the file is as follows:

`;` - Comment Character. Any text after this will be ignored. Can be anywhere on a line.

__Relative Time Command:__


`RHH:MM::SS.FFFF MNEMONIC A1,A2...AN`

where:

`R` - Relative time descriptor

`HH` - delay in hours

`MM` - delay in minutes

`SS` - delay in seconds

`.FFFF` - delay in fractions of a second (optional)

`MNEMONIC` - Command mnemonic in dictionary

`A1,A2...AN` - any arguments for the command. Arguments can be:
  - Simple types: strings (`"text"`), numbers (`42`), booleans (`true`, `false`)
  - Arrays: `[value1, value2, ...]`
  - Structs: `{key1: value1, key2: value2}` (note: keys are unquoted)

Examples:
```
R00:00:00 CMD_SIMPLE "string arg", 42, true
R00:00:00 CMD_ARRAY [1, 2, 3]
R00:00:00 CMD_STRUCT {field: "value", count: 10}
R00:00:00 CMD_MIXED "text", [1, 2], {key: "val"}
```

__Immediate Command:__


A no delay command is a special case of a relative delay with zero delay specified:

`R00:00:00 MNEMONIC A1,A2...AN`

__Absolute Command:__

`AYYYY-DOYTHH:MM:SS.FFFF MNEMONIC A1,A2...AN`

where:

`A` - Absolute time descriptor

`YYYY` - Year

`DOY` - Day of Year

`HH` - delay in hours

`MM` - delay in minutes

`SS` - delay in seconds

`.FFFF` - delay in fractions of a second (optional)

`MNEMONIC` - Command mnemonic in dictionary

`A1,A2...AN` - any arguments for the command (see argument syntax in Relative Time Command section above)

Note that the time is encoded in UTC with an epoch of 1/1/1970.

An example can be seen in the F´ GDS repository under `examples/`: https://github.com/fprime-community/fprime-gds/tree/devel/examples

## 4. Ground Interface

### 4.1. Commands

| Command | Kind | Description | Requirements |
|---|---|---|---|
| `CS_RUN` | async | Run a command sequence file | ISF-CMDS-001, ISF-CMDS-002 |
| `CS_VALIDATE` | async | Validate a command sequence file | ISF-CMDS-001, ISF-CMDS-002, ISF-CMDS-003 |
| `CS_CANCEL` | async | Cancel a command sequence | ISF-CMDS-005 |
| `CS_START` | async | Start running a command sequence | - |
| `CS_STEP` | async | Perform one step in a command sequence. Valid only if CmdSequencer is in MANUAL run mode. | - |
| `CS_AUTO` | async | Set the run mode to AUTO. | - |
| `CS_MANUAL` | async | Set the run mode to MANUAL. | - |
| `CS_JOIN_WAIT` | async | Wait for sequences that are running to finish. Allow user to run multiple seq files in SEQ_NO_BLOCK mode then wait for them to finish before allowing more seq run request. | - |

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

| Channel | Type | Description | Requirements |
|---|---|---|---|
| `CS_LoadCommands` | U32 | The number of Load commands executed | ISF-CMDS-011 |
| `CS_CancelCommands` | U32 | The number of Cancel commands executed | ISF-CMDS-012 |
| `CS_Errors` | U32 | The number of errors that have occurred | ISF-CMDS-013 |
| `CS_CommandsExecuted` | U32 | The number of commands executed across all sequences. | ISF-CMDS-008 |
| `CS_SequencesCompleted` | U32 | The number of sequences completed. | ISF-CMDS-009 |
| `CS_CurrentSequence` | string size FileNameStringSize | The sequence file currently executing | ISF-CMDS-014 |

### 4.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `CS_SequenceLoaded` | activity low | Sequence file was successfully loaded. | ISF-CMDS-011 |
| `CS_SequenceCanceled` | activity high | A command sequence was successfully canceled. | ISF-CMDS-005 |
| `CS_FileReadError` | warning high | The Sequence File Loader could not read the sequence file. | ISF-CMDS-013 |
| `CS_FileInvalid` | warning high | The sequence file format was invalid. | ISF-CMDS-013 |
| `CS_RecordInvalid` | warning high | The format of a command record was invalid. | ISF-CMDS-013 |
| `CS_FileSizeError` | warning high | The sequence file was too large. | ISF-CMDS-013 |
| `CS_FileNotFound` | warning high | The sequence file was not found | ISF-CMDS-013 |
| `CS_FileCrcFailure` | warning high | The sequence file validation failed | ISF-CMDS-002, ISF-CMDS-013 |
| `CS_CommandComplete` | activity low | The Command Sequencer issued a command and received a success status in return. | ISF-CMDS-008 |
| `CS_SequenceComplete` | activity high | A command sequence successfully completed. | ISF-CMDS-009 |
| `CS_CommandError` | warning high | The Command Sequencer issued a command and received an error status in return. | ISF-CMDS-004, ISF-CMDS-013 |
| `CS_InvalidMode` | warning high | The Command Sequencer received a command that was invalid for its current mode. | - |
| `CS_RecordMismatch` | warning high | Number of records in header doesn't match number in file | - |
| `CS_TimeBaseMismatch` | warning high | The running time base doesn't match the time base in the sequence files, or changed while a sequence command was waiting for its time tag or its completion | ISF-CMDS-013 |
| `CS_TimeContextMismatch` | warning high | The running time base doesn't match the time base in the sequence files | ISF-CMDS-013 |
| `CS_PortSequenceStarted` | activity high | A local port request to run a sequence was started | - |
| `CS_UnexpectedCompletion` | warning high | A command status came back when no sequence was running, or did not answer the command the running sequence dispatched | - |
| `CS_ModeSwitched` | activity high | Switched step mode | - |
| `CS_NoSequenceActive` | warning low | A sequence related command came with no active sequence | - |
| `CS_SequenceValid` | activity high | A sequence passed validation | ISF-CMDS-003 |
| `CS_SequenceTimeout` | warning high | A sequence passed validation | ISF-CMDS-006 |
| `CS_CmdStepped` | activity high | A command in a sequence was stepped through | - |
| `CS_CmdStarted` | activity high | A manual sequence was started | - |
| `CS_JoinWaiting` | activity high | Wait for the current running sequence file complete | - |
| `CS_JoinWaitingNotComplete` | warning high | Cannot run new sequence when current sequence file is still running. | - |
| `CS_NoRecords` | warning low | The sequence file contains no command records. | ISF-CMDS-013 |
| `CS_StepRecordPending` | warning low | CS_STEP was rejected because the previously stepped command is still waiting for its time tag; the step can be retried once schedIn has dispatched that command | - |
| `CS_FileOutsideSandbox` | warning high | A sequence file name resolved outside the directory set with configureSandbox | ISF-CMDS-013 |

## 5. Example Uses

### Component Sequences

![Execute Sequence](img/SequenceExecution.jpg)

The following sequence diagram shows a sequence run by the `CS_RUN` command with `block` set to `BLOCK` while the sequencer is in `AUTO` mode:

```mermaid
sequenceDiagram
    participant D as Svc.CmdDispatcher
    participant R as Svc.ActiveRateGroup
    participant S as Svc.CmdSequencer
    participant X as seqStartOut and seqDone receiver
    participant T as Svc.TlmChan
    participant E as Svc.EventManager
    D->>S: cmdIn (CS_RUN)
    Note over S: Check sandbox, load and validate the sequence file
    S->>E: logOut (CS_SequenceLoaded)
    S->>T: tlmOut (CS_LoadCommands)
    S->>T: tlmOut (CS_CurrentSequence)
    opt seqStartOut connected
        S->>X: seqStartOut
    end
    loop each command record of the sequence
        alt time tag of the record reached
            S->>D: comCmdOut
        else time tag in the future
            Note over S: Set the command timer
            R->>S: schedIn (command timer expired)
            S->>D: comCmdOut
        end
        D->>S: cmdResponseIn (OK)
        S->>E: logOut (CS_CommandComplete)
        S->>T: tlmOut (CS_CommandsExecuted)
    end
    S->>E: logOut (CS_SequenceComplete)
    S->>T: tlmOut (CS_SequencesCompleted)
    opt seqDone connected
        S->>X: seqDone (OK)
    end
    S->>D: cmdResponseOut (OK)
    S->>T: tlmOut (CS_CurrentSequence)
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| ISF-CMDS-006: a per-command timeout restarts for each dispatched command | The timeout is armed only in AUTO step mode; a command dispatched by `CS_Start` or `CS_Step` in MANUAL mode never times out |
| ISF-CMDS-013: `CS_Errors` counts `CS_CommandError` and the mapped sequence file events | `CS_NoSequenceActive` raised by a port-invoked run with no sequence loaded also increments `CS_Errors` |

## 7. Tests

### Module Checklists

Checklist |
-------- |
[Design](Checklist_Design.xlsx) |
[Code](Checklist_Code.xlsx) |
[Unit Test](Checklist_Unit_Test.xls) |

### Unit Testing

To see unit test coverage run fprime-util check --coverage

## Change Log

Date | Change Description
---- | ------------------
2/26/2017|Version for Design/Code Review
4/6/2017|Version for Unit test
10/30/2017|Revise design to make sequence format configurable
09/24/2026|Reject invalid time-tag microseconds and zero-record AMPCS files during validation (#5891)
09/30/2026|Keep sequence file names up to `FileNameStringSize` characters; reject AMPCS file names that leave no room for `.CRC32` (#5892)
10/12/2026|Guard `seqDone` on rejected port runs; reject `CS_Step` with `CS_StepRecordPending` while a timed record is pending (#5899)

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/CmdSequencer/checks/index.html)
