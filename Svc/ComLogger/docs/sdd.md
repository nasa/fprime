# Svc::ComLogger

## 1. Introduction

`Svc::ComLogger` is an active component.

The ComLogger component logs `Fw::Com` buffers (e.g., framed telemetry, events, or command packets) to files on the on-board filesystem. Each received Com buffer is written to the currently open log file, optionally prefixed with a 2-byte length field. Log files are timestamped and automatically rotated when they reach a configured maximum size, and a companion hash file is written on close for ground-side validation.

## 2. Requirements

| Name | Description | Validation |
|---|---|---|
| SVC-COMLOGGER-001 | The ComLogger component shall log the contents of Com buffers received on its `comIn` port | unit test |
| SVC-COMLOGGER-002 | The ComLogger component shall optionally prefix each logged buffer with a 2-byte (U16) length field | unit test |
| SVC-COMLOGGER-003 | The ComLogger component shall close the current file and open a new one when the configured maximum file size would be exceeded | unit test |
| SVC-COMLOGGER-004 | The ComLogger component shall name log files using the configured prefix and the time of file opening | inspection |
| SVC-COMLOGGER-005 | The ComLogger component shall write a hash (validation) file when closing each log file | unit test |
| SVC-COMLOGGER-006 | The ComLogger component shall provide a command to close the currently open file | unit test |
| SVC-COMLOGGER-007 | The ComLogger component shall report file errors via events | unit test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

![Component Svc.ComLogger](img/ComLogger.svg)

Special ports: `cmdRegOut` (command reg), `cmdIn` (command recv), `cmdResponseOut` (command resp), `logOut` (event), `LogText` (text event), `timeCaller` (time get).

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `comIn` | `async input` | `Fw.Com` | Com buffers to log | SVC-COMLOGGER-001, SVC-COMLOGGER-002, SVC-COMLOGGER-003, SVC-COMLOGGER-004, SVC-COMLOGGER-005 |
| `pingIn` | `async input` | `Svc.Ping` | Health ping | - |
| `pingOut` | `output` | `Svc.Ping` | Health ping | - |
| `cmdRegOut` | `command reg` | `Fw.CmdReg` | Registers the `CloseFile` command | - |
| `cmdIn` | `command recv` | `Fw.Cmd` | Receives the `CloseFile` command | SVC-COMLOGGER-006 |
| `cmdResponseOut` | `command resp` | `Fw.CmdResponse` | Reports command completion status | SVC-COMLOGGER-006 |
| `logOut` | `event` | `Fw.Log` | Emits events | SVC-COMLOGGER-007 |
| `LogText` | `text event` | `Fw.LogText` | Emits events as text | - |
| `timeCaller` | `time get` | `Fw.Time` | Gets time for file names and events | - |

### 3.3. State

State is held in the member variables declared in [`ComLogger.hpp`](../ComLogger.hpp).

### 3.4. Configuration and Setup

#### Initialization

The component may be constructed either fully initialized — `ComLogger(compName, filePrefix, maxFileSize, storeBufferLength)` — or with the name-only constructor followed by a call to `init_log_file(filePrefix, maxFileSize, storeBufferLength)` before logging begins. Receiving data while uninitialized produces the throttled `FileNotInitialized` warning.

### 3.5. Port Handlers

The ComLogger is an active component. Com buffers arriving on the async `comIn` port are dispatched on the component's thread and written synchronously to the log file.

### 3.6. File Management

* Log files are named `<prefix>_<timeBase>_<seconds>_<microseconds>.com`, using the component's time at file-open.
* Files are opened lazily on the first received buffer and re-opened after rotation or a commanded close.
* When `storeBufferLength` is enabled (the default), each buffer is preceded by its size as a U16; this permits ground tools to re-segment the log into individual packets.
* When a write would exceed `maxFileSize`, the current file is closed and a new one opened.
* On close, a companion hash file (`<fileName><hash extension>`) is written via `Utils::Hash`; failures produce `FileValidationError`.
* Open and write errors are reported via `FileOpenError` and `FileWriteError` once per run of failures to avoid event flooding: after a failure the event is not repeated, also across files, until the next successful open or write respectively.

## 4. Ground Interface

### 4.1. Commands

| Command | Description | Requirements |
|---|---|---|
| `CloseFile` | Force a close of the currently opened file, if any | SVC-COMLOGGER-006 |

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

This component has no telemetry.

### 4.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `FileOpenError` | warning high | Error opening a log file | SVC-COMLOGGER-007 |
| `FileWriteError` | warning high | Error writing to a log file | SVC-COMLOGGER-007 |
| `FileValidationError` | warning low | Error creating a validation (hash) file | SVC-COMLOGGER-007 |
| `FileClosed` | diagnostic | A file was closed successfully on command | - |
| `FileNotInitialized` | warning low | Data received before initialization (throttled after 5 occurrences) | - |

## 5. Example Uses

### Usage

1. **Instantiate** the component in the topology and start its thread.
2. **Initialize** with a file prefix (which may include a directory path), maximum file size, and buffer-length storage option — either via the initializing constructor or `init_log_file`.
3. **Connect** the com stream to be logged (e.g., the downlink stream out of a framer or `Svc::ComQueue`) to `comIn`.
4. **Close files** on demand with the `CloseFile` command; files also close automatically on rotation and component destruction.

The following diagram shows a Com buffer being logged and the file being closed on command.

```mermaid
sequenceDiagram
    participant Source as Com stream source
    participant Ground as Command dispatcher
    participant Logger as ComLogger
    participant File as File system
    participant Events as Event log (logOut)
    Source-)Logger: comIn(data, context)
    opt file open and write would exceed maxFileSize
        Logger->>File: close file and write hash file
        Logger->>Events: FileClosed
    end
    opt no file open
        alt initialized
            Logger->>File: open file named from prefix and time
            opt open failed
                Logger->>Events: FileOpenError
            end
        else not initialized
            Logger->>Events: FileNotInitialized
        end
    end
    opt file open
        opt storeBufferLength enabled
            Logger->>File: write U16 buffer length
        end
        Logger->>File: write buffer
        opt a write failed
            Logger->>Events: FileWriteError
        end
    end
    Ground-)Logger: CloseFile
    opt file open
        Logger->>File: close file and write hash file
        Logger->>Events: FileClosed
    end
    Logger->>Ground: cmdResponseOut(OK)
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| None | None |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

## Change Log

| Date | Description |
|---|---|
| 2026-08-10 | Initial SDD |

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/ComLogger/checks/index.html)
