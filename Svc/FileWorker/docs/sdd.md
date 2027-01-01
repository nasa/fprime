# Svc::FileWorker

## 1. Introduction

`Svc::FileWorker` is an active component.
Svc::FileWorker is an active F' component used for writing and reading files on the filesystem. Other components needing to read or write files may use this component to perform large/slow file operations without missing their deadlines.

## 2. Requirements

| Name | Description | Validation |
|---|---|---|
|FileWorker-001|FileWorker shall provide an async interface to read contents from a file and return the data in a client-provided buffer|Unit Test|
|FileWorker-002|FileWorker shall provide an interface to write contents to a file passed in from a client-provided buffer|Unit Test|
|FileWorker-003|FileWorker shall handle receiving read-done signals while in improper state|Unit Test|
|FileWorker-004|FileWorker shall handle cancel for reads|Unit Test|
|FileWorker-005|FileWorker shall validate the inputs to its read, write, and verify port handlers and report malformed inputs via an event and a failure status rather than asserting|Unit Test|

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

![FileWorker component diagram](./FileWorker.png)

![Component Svc.FileWorker](img/FileWorker.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `writeIn` | `async input` | `Svc.FileWrite` | Initiates a file write | FileWorker-002, FileWorker-005 |
| `writeDoneOut` | `output` | `Svc.SignalDone` | File write has completed | FileWorker-002, FileWorker-005 |
| `readIn` | `async input` | `Svc.FileRead` | Initiates a file read | FileWorker-001, FileWorker-003, FileWorker-005 |
| `readDoneOut` | `output` | `Svc.SignalDone` | File read has completed | FileWorker-001, FileWorker-003, FileWorker-004, FileWorker-005 |
| `cancelIn` | `guarded input` | `Svc.CancelStatus` | Cancels a current operation | FileWorker-004 |
| `verifyIn` | `async input` | `Svc.VerifyStatus` | Initiates a verification of a file against an expected CRC checksum | FileWorker-005 |
| `verifyDoneOut` | `output` | `Svc.SignalDone` | File verification results | FileWorker-005 |
| `timeCaller` | `time get` | `Fw.Time` | Gets the time tag for events and telemetry | - |
| `cmdRegOut` | `command reg` | `Fw.CmdReg` | Registers commands with the dispatcher | - |
| `cmdIn` | `command recv` | `Fw.Cmd` | Receives commands | - |
| `cmdResponseOut` | `command resp` | `Fw.CmdResponse` | Sends command responses | - |
| `logTextOut` | `text event` | `Fw.LogText` | Sends events as text | - |
| `logOut` | `event` | `Fw.Log` | Sends events | FileWorker-003, FileWorker-004, FileWorker-005 |
| `tlmOut` | `telemetry` | `Fw.Tlm` | Sends telemetry channels | - |
| `prmGetOut` | `param get` | `Fw.PrmGet` | Gets parameter values | - |
| `prmSetOut` | `param set` | `Fw.PrmSet` | Saves parameter values | - |

### 3.3. State

| State | Description |
|---|---|
| IDLE | FileWorker is ready to accept requests for transfer |
| READING | In the read process |
| WRITING | In the write process |

### 3.4. Configuration and Setup

The optional setup function `configure` sets the file I/O chunk size:

```
void configure(U64 chunkSize);
```

### 3.5. Port Handlers

Each `*In` port handler validates its arguments before performing any file operation. Malformed inputs — such as an empty path, an invalid (null or zero-length) buffer, a write offset past the end of the buffer, or a path that leaves no room for the `.CRC32` hash-file extension within `FileNameStringSize` — are reported by emitting an `InvalidInput` warning event and returning `INVALID_INPUT` to the client, rather than triggering an `FW_ASSERT`. This ensures that invalid, externally supplied (e.g. ground-commanded) inputs are surfaced to operators as telemetry instead of causing an assertion failure.

#### writeIn_handler

Calling component passes in a buffer for writing to file, the file location is *path*, and the offset to start writing at.

1. Validate inputs. If the path is empty, the buffer is invalid, the write offset is past the end of the buffer, or the path plus the hash-file extension exceeds `FileNameStringSize`, emit an `InvalidInput` event and return `INVALID_INPUT`
2. If not in IDLE state, return NOT_IDLE
3. Set state to WRITING
4. Open a file at the provided path and write contents of client-provided buffer to it. Non-append writes truncate any existing file at the path.
5. After file is finished being written to, also write a validation CRC file
6. Return to client with write size and set state to IDLE

#### readIn_handler

Calling component passes in a file path *path* to read and a buffer for client to read from

1. Validate inputs. If the path is empty, the buffer is invalid, or the path plus the hash-file extension exceeds `FileNameStringSize`, emit an `InvalidInput` event and return `INVALID_INPUT`
2. If not in IDLE state, return NOT_IDLE
3. Set state to READING
4. Verify checksum. If checksum fails, return FAILED_CRC and set state to IDLE
5. Otherwise, get file size. If getting the file size fails, emit `ReadFailedFileSize` and return `FAILED_FILE_SIZE`, setting state to IDLE
6. Read from file into buffer provided by the client
7. Send back the buffer and set state to IDLE

#### verifyIn_handler

1. Validate the input path. If the path is empty or the path plus the hash-file extension exceeds `FileNameStringSize`, emit an `InvalidInput` event and return `INVALID_INPUT`
2. Verify checksum. If checksum fails, return FAILED_CRC
3. Get file size. If file size fails, return FAILED_FILE_SIZE
4. Return file size to client

#### cancelIn_handler

1. Set abort flag to true

### 3.6. Checksum (`.CRC32`) file format

`writeIn_handler` writes a `.CRC32` sidecar alongside each file, and `readIn_handler` / `verifyIn_handler` validate the file against it. The sidecar stores the file's CRC-32 (a `U32`) in F Prime's serialized, big-endian representation — the same layout produced and consumed by `Utils::Hash` and `Os::ValidateFile` — so its contents do not depend on the endianness of the target that wrote it. `Svc::FileWorker` writes the sidecar through `Utils::Hash` (`writeBufferHashToFile`) and validates it through `Utils::verify_checksum`, which reads the value back with `Utils::CRCChecker::read_crc32_from_file`; both sides serialize and deserialize the `U32` through `Fw::SerialBuffer`.

**Compatibility note:** `.CRC32` sidecars written by builds that predate this serialized format on a little-endian target stored the raw host-order bytes and will not validate against the current code. Such sidecars must be regenerated before the current build reads or verifies their data files — ground-side, or on board via `Os::ValidateFile::createValidation`. Sidecars written by `Svc::FileWorker` itself (via `Utils::Hash`) are unaffected, as that path already used this layout.

## 4. Ground Interface

### 4.1. Commands

This component has no commands.

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

This component has no telemetry.

### 4.4. Events

| Event | Severity | Description | Throttle | Arguments | Requirements |
|---|---|---|---|---|---|
| `NotInIdle` | warning high | "Not in IDLE state, currently in state: {}" | 2 | `currState: U32` | FileWorker-003 |
| `CrcFailed` | warning high | "Failed CRC check with {} status" | 2 | `crcStat: U32` | - |
| `CrcVerificationError` | warning low | "Failed to verify file. Expected CRC {}. Actual CRC {}" | - | `crcExp: U32`, `crcCalculated: U32` | - |
| `ReadFailedFileSize` | warning high | "Failed to get filesize with stat {} in read handler" | 2 | `fsStat: U32` | - |
| `OpenFileError` | warning high | "Failed to open file {} with stat {}" | 2 | `fileName: string`, `fsStat: U32` | - |
| `ReadBegin` | activity low | "Reading {} bytes from {}" | - | `fileSize: FwSizeType`, `fileName: string` | - |
| `ReadCompleted` | activity low | "Finished reading {} bytes from {}" | - | `fileSize: FwSizeType`, `fileName: string` | - |
| `ReadError` | warning high | "Failed after {} of {} bytes read to {}" | - | `bytesRead: FwSizeType`, `readSize: FwSizeType`, `fileName: string` | - |
| `ReadAborted` | warning low | "Aborted after {} of {} bytes read to {}" | - | `bytesRead: FwSizeType`, `readSize: FwSizeType`, `fileName: string` | FileWorker-004 |
| `ReadTimeout` | warning high | "Failed after {} of {} bytes read to {} after exceeding timeout of {} microseconds" | - | `bytesRead: FwSizeType`, `readSize: FwSizeType`, `fileName: string`, `timeout: U64` | - |
| `WriteBegin` | activity low | "Beginning write of size {} to {}" | - | `writeSize: FwSizeType`, `fileName: string` | - |
| `WriteCompleted` | activity low | "Completed write of size {} to {}" | - | `writeSize: FwSizeType`, `fileName: string` | - |
| `WriteFileError` | warning high | "Failed after {} of {} bytes written to {} with write status {}" | 2 | `bytesWritten: FwSizeType`, `writeSize: FwSizeType`, `fileName: string`, `status: I32` | - |
| `WriteValidationOpenError` | warning high | "Failed to open validation file {} with status {}" | 2 | `hashFileName: string`, `status: I32` | - |
| `WriteValidationReadError` | warning high | "Failed to read validation file {} with status {}" | 2 | `hashFileName: string`, `status: I32` | - |
| `WriteValidationError` | warning low | "Failed to create hash file {}. Wrote {} bytes when expected to write {} bytes to hash file" | - | `hashFileName: string`, `bytesWritten: FwSizeType`, `hashSize: FwSizeType` | - |
| `WriteTimeout` | warning high | "Failed after {} of {} bytes written to {} after exceeding timeout of {} microseconds" | - | `bytesWritten: FwSizeType`, `writeSize: FwSizeType`, `fileName: string`, `timeout: U64` | - |
| `WriteAborted` | warning low | "Aborted after {} of {} bytes written to {}" | - | `bytesWritten: FwSizeType`, `writeSize: FwSizeType`, `fileName: string` | - |
| `InvalidInput` | warning high | "Invalid input in {} handler: {}" | - | `handler: string`, `issue: string` | FileWorker-005 |

## 5. Example Uses

The diagram below shows the main operation: a client writes a buffer to a file and is told the result.

```mermaid
sequenceDiagram
    participant client as Client component
    participant fw as FileWorker
    client-)fw: writeIn(path, buffer, offsetBytes, append)
    fw->>fw: validate inputs and check state is IDLE
    fw->>fw: set state to WRITING
    fw->>fw: open file at path
    fw->>fw: event WriteBegin
    fw->>fw: write buffer contents from offsetBytes
    fw->>fw: event WriteCompleted
    fw->>fw: write .CRC32 hash file
    fw->>client: writeDoneOut(DONE_WRITE, bytes written), or writeDoneOut(FAILED_TO_WRITE_CHECKSUM, 0) when the .CRC32 file could not be written
    fw->>fw: set state to IDLE
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| `readIn` reads the file into the client-provided buffer | Exactly the buffer size is read; a file shorter than the buffer ends in `ReadError` |
| `writeIn` opens the file (truncating it unless appending) and writes a `.CRC32` file | A write of zero bytes (offset equal to the buffer size) opens no file, writes no `.CRC32` file, and still reports `WriteCompleted` |
| A `.CRC32` sidecar is written alongside each file | A failure to write the sidecar is reported by event and by a `FAILED_TO_WRITE_CHECKSUM` status with zero bytes written; the data already written stays in the file |
| A read or write is allowed one second per chunk | The time allowed is measured again from the current time when the time steps back or changes time base during the operation |
| FileWorker-005: malformed inputs are reported, not asserted | An append to a file whose `.CRC32` file is shorter than 4 bytes can assert in `Utils::Hash::setHashValue` |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/FileWorker/checks/index.html)
