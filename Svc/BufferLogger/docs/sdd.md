# Svc::BufferLogger

## 1. Introduction

`Svc::BufferLogger` is an active component.
The BufferLogger component logs binary data to files on the on-board filesystem. It accepts data either as `Fw::Buffer` objects (typically raw payloads such as sensor data) or as `Fw::Com` buffers (typically packetized telemetry or events), and writes each received item with a non-null data pointer to the currently open log file, prefixed with a length field. Buffers received on the `bufferSendIn` port are always forwarded downstream (null-data buffers are skipped with `BL_NullBufferReceived` rather than logged) so the component can be inserted transparently into a buffer pipeline.

## 2. Requirements

| Name | Description | Validation |
|---|---|---|
| SVC-BUFFERLOGGER-001 | The BufferLogger component shall log the contents of buffers with non-null data pointers received on its `bufferSendIn` port | unit test |
| SVC-BUFFERLOGGER-002 | The BufferLogger component shall log the contents of Com buffers received on its `comIn` port | unit test |
| SVC-BUFFERLOGGER-003 | The BufferLogger component shall forward buffers received on `bufferSendIn` to `bufferSendOut` regardless of logging state | unit test |
| SVC-BUFFERLOGGER-004 | The BufferLogger component shall prefix each logged buffer with a configurable-width size field | unit test |
| SVC-BUFFERLOGGER-005 | The BufferLogger component shall open a new log file when the configured maximum file size would be exceeded | unit test |
| SVC-BUFFERLOGGER-006 | The BufferLogger component shall provide commands to open a log file, close the log file, flush the log file, and enable or disable logging | unit test |
| SVC-BUFFERLOGGER-007 | The BufferLogger component shall write a hash (validation) file when closing each log file | unit test |
| SVC-BUFFERLOGGER-008 | The BufferLogger component shall report file errors via events | unit test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

The BufferLogger is an active component. Data arriving on the async `bufferSendIn` and `comIn` ports is dispatched on the component's thread and written synchronously to the log file.

### 3.1. Component Diagram

![Component Svc.BufferLogger](img/BufferLogger.svg)

Special ports: `cmdIn` (command recv), `cmdRegOut` (command reg), `cmdResponseOut` (command resp), `eventOut` (event), `eventOutText` (text event), `timeCaller` (time get), `tlmOut` (telemetry).

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `bufferSendIn` | `async input` | `Fw.BufferSend` | Buffers to log (null data pointers emit `BL_NullBufferReceived` and are not logged); forwarded to `bufferSendOut` | SVC-BUFFERLOGGER-001, SVC-BUFFERLOGGER-003, SVC-BUFFERLOGGER-004, SVC-BUFFERLOGGER-005, SVC-BUFFERLOGGER-007 |
| `bufferSendOut` | `output` | `Fw.BufferSend` | Forwarded buffers (e.g., for return to a buffer manager) | SVC-BUFFERLOGGER-003 |
| `comIn` | `async input` | `Fw.Com` | Com buffers to log (not forwarded) | SVC-BUFFERLOGGER-002, SVC-BUFFERLOGGER-004, SVC-BUFFERLOGGER-005, SVC-BUFFERLOGGER-007 |
| `pingIn` | `async input` | `Svc.Ping` | Health ping | - |
| `pingOut` | `output` | `Svc.Ping` | Health ping | - |
| `cmdIn` | `command recv` | `Fw.Cmd` | Receive commands | SVC-BUFFERLOGGER-006 |
| `cmdRegOut` | `command reg` | `Fw.CmdReg` | Register commands | - |
| `cmdResponseOut` | `command resp` | `Fw.CmdResponse` | Send command responses | SVC-BUFFERLOGGER-006 |
| `eventOut` | `event` | `Fw.Log` | Emit events | SVC-BUFFERLOGGER-008 |
| `eventOutText` | `text event` | `Fw.LogText` | Emit text events | - |
| `timeCaller` | `time get` | `Fw.Time` | Get time for events | - |
| `tlmOut` | `telemetry` | `Fw.Tlm` | Emit telemetry channels | - |

### 3.3. State

#### Logging State

Logging is controlled by a volatile state (`LogState`): `LOGGING_ON` (default at construction) or `LOGGING_OFF`, set by the `BL_SetLogging` command. When logging is off, incoming data is not written, but `bufferSendIn` data is still forwarded to `bufferSendOut`. Setting the state to `LOGGING_OFF` closes the current file.

### 3.4. Configuration and Setup

The log file name prefix and suffix, the maximum file size and the width of the size field are set with `initLog`:

```c++
void initLog(
    const char* const logFilePrefix,  //!< The log file name prefix
    const char* const logFileSuffix,  //!< The log file name suffix
    const FwSizeType maxFileSize,     //!< The maximum file size
    const U8 sizeOfSize  //!< The number of bytes to use when storing the size field at the start of each buffer
);
```

### 3.5. Port Handlers

The Ports table states what each handler does.

### 3.6. File Management

* File names have the form `<prefix><baseName><suffix>` for the first file after `BL_OpenFile`, and `<prefix><baseName><counter><suffix>` for subsequent files, where the counter increments on every successful file open (a file filling up, or data arriving after `BL_CloseFile` or after logging was switched off and on).
* Each logged buffer is written as a size field (of `sizeOfSize` bytes, configured via `initLog`) followed by the buffer data. Non-null zero-size buffers still write a zero size field; buffers with a null data pointer received on `bufferSendIn` while logging is enabled are not logged, emit the throttled `BL_NullBufferReceived` warning, and are still forwarded to `bufferSendOut`.
* When a write would exceed the configured maximum file size, the current file is closed and a new one is opened.
* `BL_OpenFile` accepts a nonempty base name that is not `.` or `..` and contains no `/` or `\` separator, and whose formatted path `<prefix><baseName><suffix>` plus the companion hash file extension fits within `FileNameStringSize` characters. Invalid names emit `BL_OpenFileInvalidName`, return `VALIDATION_ERROR`, and leave any currently open log unchanged.
* If a rotated file name `<prefix><baseName><counter><suffix>` plus the companion hash file extension exceeds `FileNameStringSize` characters, the file is not opened and `BL_LogFileNameTooLong` is emitted.
* New log files truncate any existing file at the same path.
* On close, a companion hash file is written for ground-side validation (see `Utils::Hash`); failures produce `BL_LogFileValidationError`.
* Logging before any `BL_OpenFile` command has set a base name produces `BL_NoLogFileOpenInitError`.

## 4. Ground Interface

### 4.1. Commands

| Command | Description | Requirements |
|---|---|---|
| `BL_OpenFile` | Validate and set the log file base name and reset the unique file counter to 0; rejects empty names, `.`, `..`, path separators, or overlong paths with `BL_OpenFileInvalidName` and `VALIDATION_ERROR` without closing the active log | SVC-BUFFERLOGGER-006 |
| `BL_CloseFile` | Close the currently open log file, if any | SVC-BUFFERLOGGER-006 |
| `BL_SetLogging` | Set the volatile logging state (`LOGGING_ON` / `LOGGING_OFF`) | SVC-BUFFERLOGGER-006 |
| `BL_FlushFile` | Flush the open log file to disk; a no-op with F Prime's unbuffered file I/O, so always returns success | SVC-BUFFERLOGGER-006 |

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

| Channel | Type | Description | Requirements |
|---|---|---|---|
| `BufferLogger_NumLoggedBuffers` | U32 | The number of buffers logged | - |

### 4.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `BL_LogFileClosed` | diagnostic | A log file was closed | - |
| `BL_LogFileOpenError` | warning high | Error opening a log file | SVC-BUFFERLOGGER-008 |
| `BL_LogFileValidationError` | warning high | Error writing a validation (hash) file | SVC-BUFFERLOGGER-008 |
| `BL_LogFileWriteError` | warning high | Error writing to a log file | SVC-BUFFERLOGGER-008 |
| `BL_Activated` | activity low | Logging was enabled | - |
| `BL_Deactivated` | activity low | Logging was disabled | - |
| `BL_NoLogFileOpenInitError` | warning high | Data received before a log file base name was set | - |
| `BL_LogFileNameError` | warning high | Error formatting a log file name | - |
| `BL_OpenFileInvalidName` | warning high | `BL_OpenFile` rejected an invalid or overlong base name without changing the active log | SVC-BUFFERLOGGER-006 |
| `BL_LogFileNameTooLong` | warning high | Formatted log file name plus hash extension exceeded `FileNameStringSize` | SVC-BUFFERLOGGER-008 |
| `BL_NullBufferReceived` | warning low | Null-data buffer received on `bufferSendIn` while logging is enabled (skipped, throttled to 5) | SVC-BUFFERLOGGER-008 |

## 5. Example Uses

### Usage

1. **Instantiate** the component in the topology and start its thread.
2. **Initialize the log parameters** by calling `initLog(prefix, suffix, maxFileSize, sizeOfSize)` from topology setup code.
3. **Open a log file** by sending the `BL_OpenFile` command with the desired base name.
4. **Stream data** into `bufferSendIn` and/or `comIn`.
5. **Close or rotate** files with `BL_CloseFile`/`BL_OpenFile` as needed.

Note that `bufferSendIn` forwards ownership of each buffer to `bufferSendOut`; the topology must route the forwarded buffers to their owner (e.g., a `Svc::BufferManager`).

### Sequence Diagram

The diagram shows a log file being opened, one buffer being logged and forwarded, and the file being closed:

```mermaid
sequenceDiagram
    participant Cmd as Command dispatcher
    participant Src as Buffer source
    participant BL as BufferLogger
    participant FS as File system
    participant Dst as Buffer receiver
    Cmd ->> BL: BL_OpenFile (file)
    BL ->> FS: open log file
    BL ->> Cmd: cmdResponseOut (OK)
    Src ->> BL: bufferSendIn (fwBuffer)
    Note over BL: logging state is LOGGING_ON
    BL ->> FS: write size field
    BL ->> FS: write buffer data
    BL ->> Dst: bufferSendOut (fwBuffer)
    Cmd ->> BL: BL_CloseFile
    BL ->> FS: close log file
    BL ->> FS: write hash file
    Note over BL: event BL_LogFileClosed
    BL ->> Cmd: cmdResponseOut (OK)
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| Events `BL_Activated` and `BL_Deactivated` report that logging was enabled or disabled | Neither event is ever emitted |
| SVC-BUFFERLOGGER-005: a new file is opened when the maximum file size would be exceeded | A single record larger than the maximum file size can still be written, alone in a new file that exceeds the maximum |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

## Change Log

| Date | Description |
|---|---|
| 2026-08-10 | Initial SDD |
| 2027-01-02 | Validate `BL_OpenFile` base names and path lengths including hash extension; skip null `bufferSendIn` buffers with `BL_NullBufferReceived` |

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/BufferLogger/checks/index.html)
