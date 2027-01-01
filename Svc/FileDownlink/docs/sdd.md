# Svc::FileDownlink Component

## 1. Introduction

`Svc::FileDownlink` is an active component.

`FileDownlink` is an active F´ component that manages spacecraft file downlink. Both operators and
components on the spacecraft can add files to the file queue, which `FileDownlink` will downlink
from. Operators can enqueue files using the `SendFile` and `SendPartial` commands, and components
can enqueue files using the `SendFile` port. The `FileComplete` port broadcasts when a file downlink
initiated by a port completes, allowing components to detect when a previous enqueued file downlink
has completed. To prevent a continuous stream of file downlink traffic from saturating the
communication link, a cooldown can be configured to add a delay between the completion of a file
downlink and starting on the next file in the queue.

**Note:** file downlink is limited to processing files with a maximum file size of 4GiB. Larger files will result in a
bad size error.

## 2. Requirements

Requirement | Description | Rationale | Verification Method
---- | ---- | ---- | ----
FD-001 | `FileDownlink` shall queue up a list of files to downlink | The requirement provides the ability to simultaneously queue up multiple files for downlink from different sources | Test
FD-002 | `FileDownlink` shall read a file from non-volatile storage, partition the file into packets, and send out the packets. | This requirement provides the capability to downlink files from the spacecraft. | Test
FD-003 | `FileDownlink` shall wait for a cooldown after completing a file downlink before starting another file downlink | Allows a saturated link to process a backlog that may have built up during a file downlink | Test
FD-004 | `FileDownlink` shall issue a warning if a file with zero size is encountered | Ensures that operators are aware of invalid file sizes | Test

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

![Component Svc.FileDownlink](img/FileDownlink.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `SendFile` | `guarded input` | `Svc.SendFileRequest` | Enqueues file for downlink | FD-001 |
| `FileComplete` | `output [FileDownCompletePorts]` | `Svc.SendFileComplete` | Emits notifications when a file downlink initiated by a port completes | - |
| `Run` | `async input` | `Svc.Sched` | Periodic clock input used to trigger internal state machine | FD-002, FD-003 |
| `bufferSendOut` | `output` | [`Fw.BufferSend`](../../../Fw/Buffer/docs/sdd.md) | <a name="bufferSendOut"></a>Sends buffers containing file packets. | FD-002 |
| `bufferReturn` | `async input` | [`Fw.BufferSend`](../../../Fw/Buffer/docs/sdd.md) | <a name="bufferReturn"></a>Receives back ownership of buffers sent on `bufferSendOut`. A returned buffer that is not the most recently sent one, or that arrives in IDLE mode, is ignored; the most recently sent buffer returned in DOWNLINK or COOLDOWN mode asserts. | FD-002 |
| `pingIn` | `async input` | `Svc.Ping` | Ping input from health checker | - |
| `pingOut` | `output` | `Svc.Ping` | Ping response to health checker | - |
| `timeCaller` | `time get` | `Fw.Time` | Time get port (role: TimeGet) | - |
| `cmdIn` | `command recv` | [`Fw.Cmd`](../../../Fw/Cmd/docs/sdd.md) | Command receive port (role: Cmd) | FD-001 |
| `cmdRegOut` | `command reg` | [`Fw.CmdReg`](../../../Fw/Cmd/docs/sdd.md) | Command registration port (role: CmdReg) | - |
| `cmdResponseOut` | `command resp` | [`Fw.CmdResponse`](../../../Fw/Cmd/docs/sdd.md) | Command response port (role: CmdResponse) | FD-001 |
| `tlmOut` | `telemetry` | [`Fw.Tlm`](../../../Fw/Tlm/docs/sdd.md) | Telemetry port (role: Telemetry) | - |
| `eventOut` | `event` | [`Fw.Log`](../../../Fw/Log/docs/sdd.md) | Event port (role: LogEvent) | FD-004 |
| `textEventOut` | `text event` | [`Fw.LogText`](../../../Fw/Log/docs/sdd.md) | Text event port (role: LogTextEvent) | - |

Array sizes: `FileComplete` is an array of `FileDownCompletePorts` ports. `pingIn` has `drop` overflow behavior.

### 3.3. State

`FileDownlink` maintains a *mode* equal to
one of the following values:

* IDLE (0): `FileDownlink` is idle.

* DOWNLINK (1): `FileDownlink` is performing a file downlink.

* CANCEL (2): `FileDownlink` is canceling a file downlink.

* WAIT (3): `FileDownlink` is waiting for a buffer to be returned before sending another packet.

* COOLDOWN (4): `FileDownlink` is waiting in a cooldown period before downlinking the next file.

The initial value is IDLE.

### 3.4. Configuration and Setup

Packets are stored in an internal memory store. The compile-time configuration constant
`FILEDOWNLINK_INTERNAL_BUFFER_SIZE` sizes that store and is therefore the largest downlink packet
size any instance can be configured with.

The compile-time configuration constant `FILEDOWNLINK_COMMAND_FAILURES_DISABLED` (default `true`)
makes a failed downlink answer its command with `OK` so that it does not abort a sequence; see
[SendFile/SendPartial](#sendfilesendpartial).

`FileDownlink` has the following values, set via `configure()` at initialization time:

* *cooldownMs*: The amount of time in ms to wait in a cooldown state before starting next downlink.
* *cycleTimeMs*: Period in ms of clock pulses sent to `Run` port, used for cooldown.
* *file queue depth*: The maximum number of files that can be held in the internal file downlink
  queue. Attempting to dispatch a SendFile command or port call while the queue is full will result
  in an error response (`STATUS_ERROR` on the port, `EXECUTION_ERROR` for the command).
* *packetSize* (optional): The maximum size in bytes of a downlink packet sent on `bufferSendOut`,
  including the packet descriptor. It defaults to `FILEDOWNLINK_INTERNAL_BUFFER_SIZE`, must not
  exceed it, and must hold a data packet header and at least one byte of file data; `configure()`
  asserts otherwise. A file whose start packet (which carries both file names) does not fit in
  *packetSize* is refused with the `StartPacketTooLarge` event.

### 3.5. Port Handlers

The Ports table states what each handler does.

## 4. Ground Interface

### 4.1. Commands

| Command | Kind | Description | Requirements |
|---|---|---|---|
| `SendFile` | async | Read a named file off the disk. Divide it into packets and send the packets for transmission to the ground. | FD-001 |
| `Cancel` | async | Cancel the downlink in progress, if any | - |
| `SendPartial` | async | Read a named file off the disk from a starting position. Divide it into packets and send the packets for transmission to the ground. | FD-001 |

`FileDownlink` recognizes the commands described in the following sections.

#### SendFile/SendPartial

SendFile is an asynchronous command that adds a file to the file downlink queue.
It has two arguments:

1. *sourceFileName*: The name of the on-board file to send.
2. *destFileName*: The name of the destination file on the ground.

SendPartial also includes the following fields:

3. *offset*: Position in file to start reading from.
4. *length*: Amount of data to read. A length of 0 reads until the end of file.

The command response is sent when the downlink of the file ends, not when the file is enqueued.
The table gives the response for each outcome. Under the default configuration
(`FILEDOWNLINK_COMMAND_FAILURES_DISABLED = true` in `FileDownlinkCfg.hpp`) a failure met while
downlinking the file answers the command with `OK`; the failure is reported only by its event.

| Outcome | Reported by | Response, failures disabled (default) | Response, failures enabled |
|---|---|---|---|
| File sent | `FileSent` | `OK` | `OK` |
| Downlink canceled | `DownlinkCanceled` | `OK` | `OK` |
| Source file cannot be opened | `FileOpenError` or `SourceOutOfSandbox` | `OK` | `EXECUTION_ERROR` |
| Source file has zero size | `DownlinkZeroSizeFile` | `OK` | `VALIDATION_ERROR` |
| `SendPartial` offset at or beyond the file size | `DownlinkPartialFail` | `OK` | `VALIDATION_ERROR` |
| Data packet cannot be read from the file | `FileReadError` and `SendDataFail` | `OK` | `EXECUTION_ERROR` |
| Start packet (with both file names) larger than the configured packet size | `StartPacketTooLarge` | `OK` | `VALIDATION_ERROR` |
| File name too long for the queue entry | `FilenameSourceOverflow` or `FilenameDestinationOverflow` | `VALIDATION_ERROR` | `VALIDATION_ERROR` |
| File queue full | - | `EXECUTION_ERROR` | `EXECUTION_ERROR` |

The last two rows are answered by the command handler and do not depend on the configuration. For a
file enqueued on the `SendFile` port, the same setting makes `FileComplete` report `STATUS_OK` for
the failures it masks.

#### Cancel

Cancel is an asynchronous command.
If *mode* = DOWNLINK or *mode* = WAIT, it sets *mode* to CANCEL.
Otherwise it does nothing.

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

| Channel | Description | Requirements |
|---|---|---|
| `FilesSent` | The total number of files sent | - |
| `PacketsSent` | The total number of packets sent | - |
| `Warnings` | The total number of warnings | - |

### 4.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `FileOpenError` | warning high | An error occurred opening a file | - |
| `FileReadError` | warning high | An error occurred reading a file | - |
| `FileSent` | activity high | The File Downlink component successfully sent a file | - |
| `DownlinkCanceled` | activity high | The File Downlink component canceled downlink of a file | - |
| `DownlinkPartialWarning` | warning low | A partial downlink request exceeded the source file size; length was clamped | - |
| `DownlinkPartialFail` | warning high | A partial downlink request started beyond the source file size and failed | - |
| `SendDataFail` | warning high | The File Downlink component generated an error when trying to send a data packet. | - |
| `SendStarted` | activity high | The File Downlink component started a file download. | - |
| `DownlinkZeroSizeFile` | warning high | The File Downlink component stopped due to a zero-size file | FD-004 |
| `FilenameSourceOverflow` | warning high | Supplied filename has overflowed. This intentionally discards the filename to avoid cascading overflows. | - |
| `FilenameDestinationOverflow` | warning high | Supplied filename has overflowed | - |
| `SourceOutOfSandbox` | warning high | Source file path is outside the configured read sandbox | - |
| `StartPacketTooLarge` | warning high | The start packet of a file, which carries both file names, does not fit in the configured downlink packet size | - |

## 5. Example Uses

The diagram below shows one file downlinked in response to a `SendFile` command.

```mermaid
sequenceDiagram
    participant Gnd as Ground
    participant RG as Rate group
    participant FD as Svc.FileDownlink
    participant Out as Buffer receiver
    Gnd-)FD: command SendFile (sourceFileName, destFileName)
    Note over FD: Entry added to the file queue
    RG-)FD: Run
    Note over FD: Mode IDLE, take entry and open file
    FD->>Out: bufferSendOut (START packet)
    FD->>Gnd: telemetry PacketsSent
    FD->>Gnd: event SendStarted
    Note over FD: Mode WAIT
    loop until the last data packet is sent
        Out-)FD: bufferReturn
        FD->>Out: bufferSendOut (DATA packet)
        FD->>Gnd: telemetry PacketsSent
    end
    Out-)FD: bufferReturn
    FD->>Out: bufferSendOut (END packet)
    FD->>Gnd: telemetry PacketsSent
    Out-)FD: bufferReturn
    FD->>Gnd: telemetry FilesSent
    FD->>Gnd: event FileSent
    Note over FD: Mode COOLDOWN
    FD->>Gnd: cmdResponseOut (OK)
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| `Warnings`: the total number of warnings | Only `FileOpenError`, `FileReadError`, `DownlinkZeroSizeFile` and `SourceOutOfSandbox` increment the channel; `FilenameSourceOverflow`, `FilenameDestinationOverflow`, `StartPacketTooLarge`, `DownlinkPartialFail`, `DownlinkPartialWarning` and `SendDataFail` do not |

### Assumptions

The design of `FileDownlink` assumes the following:

1. File downlink occurs by dividing files into packets
of type [`Fw::FilePacket`](../../../Fw/FilePacket/docs/sdd.md).

2. One file downlink happens at a time.

3. Both components and operators must be able to enqueue files, necessitating both a `SendFile`
   command and port.

4. File access is sandboxed to a directory configured via `configure(directory)`.
   All source paths supplied through `SendFile`/`SendPartial` commands or the
   `SendFile` port are validated against the sandbox directory before reading; rejected paths emit
   `SourceOutOfSandbox`. This mirrors `Svc::FileUplink` write-side sandboxing.

   > [!WARNING]
   > The sandbox is **fail-closed**: until `configure(directory)` is called, every source open is
   > rejected with `OUTSIDE_SANDBOX` (emitting `SourceOutOfSandbox`) — an unconfigured
   > `FileDownlink` cannot read anything. A deployment **must** call the `configure(directory)`
   > overload during topology setup to enable downlink reads and select the allowed base
   > directory (the `configure(cooldownMs, cycleTimeMs, fileQueueDepth)` overload does **not** set a
   > sandbox). Note that the stock `FileHandling` subtopology configures the sandbox to `"/"` for
   > backwards compatibility, which permits reading **any absolute path accessible to the
   > process** via ground command. Security-conscious deployments using that subtopology **must**
   > call `configure(directory)` again from topology setup code with a restricted directory;
   > paths that resolve outside it — `../` traversal and absolute paths — are then rejected.

## 7. Tests

### Checklists

Checklist |
-------- |
[Design](Checklist/design.xlsx) |
[Code](Checklist/code.xlsx) |
[Unit Test](Checklist/unit_test.xls) |

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/FileDownlink/checks/index.html)
