# Svc::FileManager Component

## 1. Introduction

`Svc::FileManager` is an active component.
`Svc::FileManager` provides a set of ground commands for common file and filesystem operations.
It is a wrapper around the OSAL file, filesystem and directory APIs. The component accepts
commands, calls the corresponding OSAL operation, and reports the result through events,
telemetry, and command responses.

## 2. Requirements

Requirement | Description | Rationale | Verification Method
----------- | ----------- | --------- | -------------------
SVC-FILEMANAGER-001 | `Svc::FileManager` shall provide the `CreateDirectory` and `RemoveDirectory` commands to create and remove a directory. | Operators manage directories from the ground. | Unit Test
SVC-FILEMANAGER-002 | `Svc::FileManager` shall provide the `MoveFile`, `RemoveFile` and `AppendFile` commands to move a file, remove a file and append one file to another. | Operators manage files from the ground. | Unit Test
SVC-FILEMANAGER-003 | `Svc::FileManager` shall provide the `FileSize` command and report the size of the file in the `FileSizeSucceeded` event. | Operators need file sizes to plan downlink. | Unit Test
SVC-FILEMANAGER-004 | `Svc::FileManager` shall provide the `CalculateCrc` command and report the CRC of the file in the `CalculateCrcSucceeded` event. | Operators verify file contents from the ground. | Unit Test
SVC-FILEMANAGER-005 | `Svc::FileManager` shall provide the `ListDirectory` command and emit one `DirectoryListing` or `DirectoryListingSubdir` event per directory entry, or one `FileNameFormatError` event in place of the listing event for an entry whose full path (the canonical directory path joined with the entry name) does not fit in `FileNameStringSize` characters, processing at most `FileManagerConfig::FILES_PER_RATE_TICK` entries per `schedIn` call and sending the command response when the listing ends. | Pacing the listing prevents event flooding. | Unit Test
SVC-FILEMANAGER-006 | `Svc::FileManager` shall provide the `GenerateDp` command and write the requested byte range of the file to `FileDpContainer` data products, one `FileChunkHeaderRecord` and one `FileChunkDataRecord` per chunk. | Files are downlinked as data products and reassembled on the ground from the chunk offsets. | Unit Test
SVC-FILEMANAGER-007 | In `PACED` mode `Svc::FileManager` shall write at most `FileManagerConfig::CHUNKS_PER_RATE_TICK` chunks per `schedIn` call and send the command response after the last chunk; in `IMMEDIATE` mode it shall write the whole range in the command handler. | Projects choose between spreading the work over time and finishing quickly. | Unit Test
SVC-FILEMANAGER-008 | `Svc::FileManager` shall use `FileManagerConfig::GENERATE_DP_MAX_CHUNK_SIZE` as the chunk size when the commanded chunk size is zero or larger than that value. | The read buffer held by the component is bounded. | Unit Test
SVC-FILEMANAGER-009 | `Svc::FileManager` shall report a `GenerateDp` failure with a warning event (`GenerateDpFailed`, `GenerateDpBufferFailed` or `GenerateDpInvalidRange`) and an `OK` command response. | A failed data product request does not stop a command sequence. | Unit Test
SVC-FILEMANAGER-010 | `Svc::FileManager` shall reject a command whose path argument does not resolve inside the directory set by `configure`, and every path argument before `configure` is called, with the `PathOutsideSandbox` event, an increment of the `Errors` channel and a `VALIDATION_ERROR` command response, performing no file system operation. `ListDirectory` checks that no listing is in progress, and `GenerateDp` that no generation is in progress and that the data product ports are connected, before the path. | Ground-supplied paths are confined to a sandbox directory. | Unit Test
SVC-FILEMANAGER-011 | For the `CreateDirectory`, `RemoveDirectory`, `MoveFile`, `RemoveFile`, `AppendFile`, `FileSize` and `ListDirectory` commands, `Svc::FileManager` shall increment the `CommandsExecuted` channel and respond `OK` on success, and increment the `Errors` channel and respond `EXECUTION_ERROR` on failure, except that a failed `RemoveFile` with `ignoreErrors` set increments `Errors` and responds `OK`. | Operators see the outcome of each operation in telemetry; `ignoreErrors` lets a sequence continue past a missing file. | Unit Test, Inspection (`ignoreErrors`)
SVC-FILEMANAGER-012 | `Svc::FileManager` shall send the key received on `pingIn` out on `pingOut`. | `Svc::Health` monitors the component thread. | Inspection
SVC-FILEMANAGER-013 | `Svc::FileManager` shall reject a `ListDirectory` command received while a listing is in progress with the `ListDirectoryError` event, an increment of the `Errors` channel and an `EXECUTION_ERROR` command response. | The component holds one open directory. | Inspection
SVC-FILEMANAGER-014 | `Svc::FileManager` shall treat a `GenerateDp` end offset of zero, or one beyond the file size, as the end of the file, and shall report a begin offset beyond the file size, or not below the end offset of a non-empty file, with the `GenerateDpInvalidRange` event. | An end offset of zero packages the file to its end. | Unit Test
SVC-FILEMANAGER-015 | `Svc::FileManager` shall set the priority of each `FileDpContainer` to the commanded `GenerateDp` priority, or to `FileManagerCfg.DEFAULT_DP_PRIORITY` when the commanded priority is zero. | Projects set a default and operators override it per request. | Unit Test
SVC-FILEMANAGER-016 | `Svc::FileManager` shall respond `EXECUTION_ERROR` with the `CalculateCrcFailed` event when the file cannot be opened or read, and shall update neither `CommandsExecuted` nor `Errors` for the `CalculateCrc` and `GenerateDp` commands, except for the `Errors` increment of a sandbox rejection. | States the telemetry behavior of the two commands as implemented. | Inspection

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

![Component Svc.FileManager](img/FileManager.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `schedIn` | `sync input` | `Sched` | Rate group input used to pace long-running operations | SVC-FILEMANAGER-005, SVC-FILEMANAGER-007 |
| `pingIn` | `async input` | `Svc.Ping` | Ping input from health checker | SVC-FILEMANAGER-012 |
| `pingOut` | `output` | `Svc.Ping` | Ping response to health checker | SVC-FILEMANAGER-012 |
| `schedInInternal` | `internal` | - | Internal port for delegating `schedIn` calls in a controlled fashion (hook) | SVC-FILEMANAGER-005, SVC-FILEMANAGER-007 |
| `cmdIn` | `command recv` | `Fw.Cmd` | Receives commands | SVC-FILEMANAGER-001, SVC-FILEMANAGER-002, SVC-FILEMANAGER-003, SVC-FILEMANAGER-004, SVC-FILEMANAGER-005, SVC-FILEMANAGER-006, SVC-FILEMANAGER-007, SVC-FILEMANAGER-008, SVC-FILEMANAGER-009, SVC-FILEMANAGER-010, SVC-FILEMANAGER-011, SVC-FILEMANAGER-013, SVC-FILEMANAGER-014, SVC-FILEMANAGER-015, SVC-FILEMANAGER-016 |
| `cmdRegOut` | `command reg` | `Fw.CmdReg` | Registers commands | - |
| `cmdResponseOut` | `command resp` | `Fw.CmdResponse` | Sends command responses | SVC-FILEMANAGER-001, SVC-FILEMANAGER-002, SVC-FILEMANAGER-003, SVC-FILEMANAGER-004, SVC-FILEMANAGER-005, SVC-FILEMANAGER-006, SVC-FILEMANAGER-007, SVC-FILEMANAGER-008, SVC-FILEMANAGER-009, SVC-FILEMANAGER-010, SVC-FILEMANAGER-011, SVC-FILEMANAGER-013, SVC-FILEMANAGER-014, SVC-FILEMANAGER-015, SVC-FILEMANAGER-016 |
| `eventOut` | `event` | `Fw.Log` | Emits events | SVC-FILEMANAGER-003, SVC-FILEMANAGER-004, SVC-FILEMANAGER-005, SVC-FILEMANAGER-009, SVC-FILEMANAGER-010, SVC-FILEMANAGER-013, SVC-FILEMANAGER-014, SVC-FILEMANAGER-016 |
| `LogText` | `text event` | `Fw.LogText` | Emits text events | - |
| `timeCaller` | `time get` | `Fw.Time` | Gets time for time tags | - |
| `tlmOut` | `telemetry` | `Fw.Tlm` | Writes telemetry channels | SVC-FILEMANAGER-010, SVC-FILEMANAGER-011, SVC-FILEMANAGER-013, SVC-FILEMANAGER-016 |
| `productGetOut` | `product get` | `Fw.DpGet` | Gets a `FileDpContainer` buffer | SVC-FILEMANAGER-006, SVC-FILEMANAGER-015 |
| `productSendOut` | `product send` | `Fw.DpSend` | Sends the filled `FileDpContainer` | SVC-FILEMANAGER-006, SVC-FILEMANAGER-015 |

The component also has the standard command, event, telemetry, time, and data
product ports.

### 3.3. State

State is held in the member variables declared in [`FileManager.hpp`](../FileManager.hpp).

### 3.4. Configuration and Setup

`configure(sandboxDir)` **must be called once during topology setup, before commanding.**
It sets the directory that confines every command path argument; the component is
fail-closed and rejects all commands until it is called. `sandboxDir` may be absolute or
relative to the process working directory, and `"/"` permits any path.

Deployments using the `FileHandling` or `FileHandlingCfdp` subtopology get this call in
the autocoded `configComponents` phase (open, `"/"`, for backwards compatibility —
re-configure from topology setup code to restrict). Deployments instantiating
`Svc.FileManager` directly must add the call themselves:

```cpp
// e.g. in topology setup code
fileManager.configure("/data/");   // restrict to /data
```

Compile-time configuration lives in `config/FileManagerConfig.hpp`
(`FILES_PER_RATE_TICK`, `CHUNKS_PER_RATE_TICK`, `GENERATE_DP_MAX_CHUNK_SIZE`,
`DEFAULT_DP_PRIORITY`).

### 3.5. Port Handlers

#### Functionality

`Svc::FileManager` supports common filesystem operations. They are currently:

- CreateDirectory
- RemoveDirectory
- ListDirectory
- MoveFile
- RemoveFile
- AppendFile
- FileSize
- CalculateCrc
- GenerateDp

For each command, the component returns success or failure and emits status
information for operators. Every path argument is validated against the configured
sandbox directory before the operation runs (see Security Considerations and
Configuration); events echo the path as commanded, while the filesystem operation
acts on the canonical resolved path.

#### ListDirectory and Pacing

`ListDirectory` runs asynchronously: the command handler opens the directory
and defers the command response. The `schedIn` handler enqueues at most one
internal `schedInInternal` call at a time (guarded by an atomic flag); the internal handler
then processes up to `FileManagerConfig::FILES_PER_RATE_TICK` directory entries
per rate tick to prevent event flooding, sending the command response when the
listing completes. The type and size of each entry are read through the
canonical directory path joined with the entry name, so they describe the
entries of the directory that was opened even when the commanded path crosses
a symlink followed by `..`. An entry whose joined path is longer than
`FileNameStringSize` is reported with `FileNameFormatError` and the listing
continues. Paced (`PACED` mode) data product generation is metered the
same way, processing `FileManagerConfig::CHUNKS_PER_RATE_TICK` chunks per tick.

#### GenerateDp

`GenerateDp` packages a file into data products. The command takes the file
name, a chunk size, a begin and end offset, a container priority and an
emission mode, and the requested range of the file is emitted one chunk at a
time. An end offset of zero means the end of the
file, so a begin and end offset of zero packages the whole file. Ranges let an
operator retransmit part of a file, or spread a downlink over several commands
when a project cannot fit the whole file into data products at once. Each chunk
is written as a pair of records: a `FileChunkHeaderRecord` carrying the source
file name, the offset of the chunk within the file and the number of data
bytes, followed by a `FileChunkDataRecord` holding the chunk bytes. Ground
tools reassemble the original file from these records, so the command works
regardless of the size of the buffers allocated to data products.

The emission mode selects how the chunks are written. In `PACED` mode they are
metered out by the rate group in the same way as directory listing, one chunk
per tick by default, and the command response is deferred until the last chunk
has been sent. In `IMMEDIATE` mode the whole range is written in the command
handler, which suits projects that would rather finish quickly than spread the
work over time.

A priority of zero uses `Svc::FileManagerCfg::DEFAULT_DP_PRIORITY`, which
projects can adjust, while a non-zero priority applies to the containers of
that request only. The requested chunk size is clamped to
`FileManagerConfig::GENERATE_DP_MAX_CHUNK_SIZE`, which bounds the read buffer
held by the component.

Failures during data product generation emit a warning event but still return a
successful command response. A bad file name or a transient resource problem
therefore does not stop a command sequence that happens to contain the command,
while operators still see exactly what went wrong in the event log.

Because each chunk header carries the absolute offset
within the source file, chunks produced by separate commands reassemble
correctly on the ground with no extra bookkeeping. The data product ports are
left for the deployment to
connect; if they are not connected the command fails with an event rather than
attempting to allocate a container.

### 3.6. Security Considerations

Every FileManager command takes filesystem paths from ground commands and operates on them
with the process's full privileges. The component confines those paths with a sandbox
directory set by `configure(sandboxDir)`:

* The sandbox is **fail-closed**: until `configure` is called, every command is rejected
  with a `PathOutsideSandbox` warning event and a `VALIDATION_ERROR` command response.
* Each path argument is canonicalized (`Os::FilePathUtils::resolveFromCwd`: relative paths
  resolve against the current working directory; `.` and `..` segments are collapsed
  textually, without following symlinks) and must resolve inside the configured directory
  (`Os::FilePathUtils::checkContainment`). The canonical path is what reaches the OS call;
  rejected commands perform no filesystem operation. On rejection the component emits the
  `PathOutsideSandbox` warning event (carrying the rejected path and the configured
  directory), increments the `Errors` telemetry channel, and returns `VALIDATION_ERROR`.
  For two-path commands (`MoveFile`, `AppendFile`) each argument is checked independently.
* Configuring `"/"` permits any path, matching the component's historical behavior. The
  `FileHandling` and `FileHandlingCfdp` subtopologies configure `"/"` by default for
  backwards compatibility; deployments wishing restricted file management must call
  `configure` again from topology setup code with a restricted directory.

## 4. Data Product Format

| Record | Type | Description | Requirements |
|---|---|---|---|
| `FileChunkHeaderRecord` | `FileChunkHeader` | Chunk metadata record; each instance is followed by a FileChunkDataRecord | SVC-FILEMANAGER-006 |
| `FileChunkDataRecord` | `U8` array | Chunk data record; carries the actual file bytes for the preceding header | SVC-FILEMANAGER-006 |

| Container | Description | Requirements |
|---|---|---|
| `FileDpContainer` | Container for file data products | SVC-FILEMANAGER-006, SVC-FILEMANAGER-015 |

## 5. Ground Interface

### 5.1. Commands

| Command | Kind | Description | Requirements |
|---|---|---|---|
| `CreateDirectory` | async | Create a directory | SVC-FILEMANAGER-001, SVC-FILEMANAGER-010, SVC-FILEMANAGER-011 |
| `MoveFile` | async | Move a file | SVC-FILEMANAGER-002, SVC-FILEMANAGER-010, SVC-FILEMANAGER-011 |
| `RemoveDirectory` | async | Remove a directory, which must be empty | SVC-FILEMANAGER-001, SVC-FILEMANAGER-010, SVC-FILEMANAGER-011 |
| `RemoveFile` | async | Remove a file | SVC-FILEMANAGER-002, SVC-FILEMANAGER-010, SVC-FILEMANAGER-011 |
| `AppendFile` | async | Append 1 file's contents to the end of another. | SVC-FILEMANAGER-002, SVC-FILEMANAGER-010, SVC-FILEMANAGER-011 |
| `FileSize` | async | Get the size of a file | SVC-FILEMANAGER-003, SVC-FILEMANAGER-010, SVC-FILEMANAGER-011 |
| `ListDirectory` | async | List the contents of a directory | SVC-FILEMANAGER-005, SVC-FILEMANAGER-010, SVC-FILEMANAGER-011, SVC-FILEMANAGER-013 |
| `CalculateCrc` | async | Calculate the CRC of a file | SVC-FILEMANAGER-004, SVC-FILEMANAGER-010, SVC-FILEMANAGER-016 |
| `GenerateDp` | async | Generate a data product from a file, split into chunks. Each chunk is emitted as a FileChunkHeaderRecord (file name, offset, data size) followed by a FileChunkDataRecord containing the chunk bytes, so ground tools can reassemble the original file regardless of DP buffer sizing. | SVC-FILEMANAGER-006, SVC-FILEMANAGER-007, SVC-FILEMANAGER-008, SVC-FILEMANAGER-009, SVC-FILEMANAGER-010, SVC-FILEMANAGER-014, SVC-FILEMANAGER-015, SVC-FILEMANAGER-016 |

### 5.2. Parameters

This component has no parameters.

### 5.3. Telemetry

| Channel | Type | Description | Requirements |
|---|---|---|---|
| `CommandsExecuted` | `U32` | The total number of commands successfully executed | SVC-FILEMANAGER-011, SVC-FILEMANAGER-016 |
| `Errors` | `U32` | The total number of errors | SVC-FILEMANAGER-010, SVC-FILEMANAGER-011, SVC-FILEMANAGER-013, SVC-FILEMANAGER-016 |

### 5.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `DirectoryCreateError` | warning high | An error occurred while attempting to create a directory | - |
| `DirectoryRemoveError` | warning high | An error occurred while attempting to remove a directory | - |
| `FileMoveError` | warning high | An error occurred while attempting to move a file | - |
| `FileRemoveError` | warning high | An error occurred while attempting to remove a file | - |
| `AppendFileFailed` | warning high | The File System component returned status non-zero when trying to append 2 files together | - |
| `AppendFileSucceeded` | activity high | The File System component appended 2 files without error | - |
| `CreateDirectorySucceeded` | activity high | The File System component created a new directory without error | - |
| `RemoveDirectorySucceeded` | activity high | The File System component deleted and existing directory without error | - |
| `MoveFileSucceeded` | activity high | The File System component moved a file to a new location without error | - |
| `RemoveFileSucceeded` | activity high | The File System component deleted an existing file without error | - |
| `AppendFileStarted` | activity high | The File System component appended 2 files without error | - |
| `CreateDirectoryStarted` | activity high | The File System component began creating a new directory | - |
| `RemoveDirectoryStarted` | activity high | The File System component began deleting a directory | - |
| `MoveFileStarted` | activity high | The File System component began moving a file to a new location | - |
| `RemoveFileStarted` | activity high | The File System component began deleting an existing file | - |
| `FileSizeSucceeded` | activity high | File size response | SVC-FILEMANAGER-003 |
| `FileSizeError` | warning high | Failed to get file size | - |
| `FileSizeStarted` | activity high | Checking file size | - |
| `ListDirectoryStarted` | activity high | Starting directory listing | - |
| `ListDirectorySucceeded` | activity high | Directory listing completed successfully | - |
| `ListDirectoryError` | warning high | Failed to list directory | SVC-FILEMANAGER-013 |
| `DirectoryListing` | activity high | Directory listing file entry | SVC-FILEMANAGER-005 |
| `DirectoryListingSubdir` | activity high | Directory listing subdirectory entry | SVC-FILEMANAGER-005 |
| `CalculateCrcStarted` | activity high | CRC started | - |
| `CalculateCrcFailed` | warning high | CRC failed | SVC-FILEMANAGER-016 |
| `CalculateCrcSucceeded` | activity high | CRC succeeded | SVC-FILEMANAGER-004 |
| `FileNameFormatError` | warning high | Full path of a directory entry failed to format during `ListDirectory`; the entry is not listed but is counted in `ListDirectorySucceeded` | SVC-FILEMANAGER-005 |
| `GenerateDpStarted` | activity high | File data product generation started | - |
| `GenerateDpComplete` | activity high | File data product generation completed | - |
| `GenerateDpFailed` | warning high | File data product generation failed | SVC-FILEMANAGER-009 |
| `GenerateDpBufferFailed` | warning high | Data product container allocation failed | SVC-FILEMANAGER-009 |
| `GenerateDpInvalidRange` | warning high | Invalid offset range requested for data product generation | SVC-FILEMANAGER-009, SVC-FILEMANAGER-014 |
| `PathOutsideSandbox` | warning high | A command path argument was rejected by the configured sandbox directory | SVC-FILEMANAGER-010 |

## 6. Example Uses

The following sequence diagram shows a `GenerateDp` command in `PACED` mode, where the rate group is typically a `Svc.ActiveRateGroup` and the data product ports are connected to a `Svc.DpManager` and a `Svc.DpWriter`:

```mermaid
sequenceDiagram
    participant C as Svc.CmdDispatcher
    participant M as Svc.FileManager
    participant R as Svc.ActiveRateGroup
    participant P as Svc.DpManager
    participant W as Svc.DpWriter
    participant E as Svc.EventManager
    C->>M: cmdIn (GenerateDp)
    Note over M: Check sandbox, open file, check byte range
    M->>E: eventOut (GenerateDpStarted)
    loop each rate group tick until the range is written
        R->>M: schedIn
        M->>M: schedInInternal (internal port, queued)
        Note over M: Read a chunk, at most CHUNKS_PER_RATE_TICK per tick
        M->>P: productGetOut
        P-->>M: FileDpContainer buffer
        Note over M: Serialize FileChunkHeaderRecord and FileChunkDataRecord
        M->>W: productSendOut
    end
    M->>E: eventOut (GenerateDpComplete)
    M->>C: cmdResponseOut (OK)
```

## 7. Idiosyncrasies

| Documented | Observed |
|---|---|
| None | None |

## 8. Tests

Unit tests are in [`test/ut`](../test/ut).

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/FileManager/checks/index.html)
