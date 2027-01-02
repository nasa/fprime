# Svc::ActiveTextLogger Component

## 1. Introduction

`Svc::ActiveTextLogger` is an active component.

The `Svc::ActiveTextLogger` component processes log texts from other components. The logs are written to standard output and optionally to a file.

## 2. Requirements

The requirements for `Svc::ActiveTextLogger` are as follows:

Requirement | Description | Verification Method
----------- | ----------- | -------------------
ISF-ATL-001 | The `Svc::ActiveTextLogger` component shall print received log texts to standard output. | Unit Test; Inspection
ISF-ATL-002 | The `Svc::ActiveTextLogger` component shall write received log texts to an optionally supplied file. | Unit Test
ISF-ATL-003 | The `Svc::ActiveTextLogger` component shall format the passed log text on the calling thread context, and perform all other processing on the component's thread. | Inspection
ISF-ATL-004 | The `Svc::ActiveTextLogger` component shall stop writing to the optional file if it would exceed its max size. | Unit Test
ISF-ATL-005 | The `Svc::ActiveTextLogger` component shall provide a public method to supply the filename to write to and max size. | Unit Test
ISF-ATL-006 | The `Svc::ActiveTextLogger` component shall attempt to create a new file to write to if the supplied one already exists.  It will try up to ten times, by adding an integer suffix to the filename, ie "file","file0","file1"..."file9". After the last possible attempt is failed, the initial file shall be overwritten; ie if "file9" already exists, the "file" shall be truncated and used as a log file. | Unit Test
ISF-ATL-007 | The `Svc::ActiveTextLogger` component shall support per-severity event filtering via a public `setSeverityFilter()` method. | Unit Test
ISF-ATL-008 | The `Svc::ActiveTextLogger` component shall never filter FATAL events regardless of filter configuration. | Unit Test

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

The `Svc::ActiveTextLogger` component has the following component diagram:

> TODO

![Component Svc.ActiveTextLogger](img/ActiveTextLogger.svg)

### 3.2. Ports

The `Svc::ActiveTextLogger` component uses the following port types:

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `TextLogger` | `sync input` | [`Fw.LogText`](../../../Fw/Log/docs/sdd.md) | Logging port | ISF-ATL-001, ISF-ATL-002, ISF-ATL-003, ISF-ATL-007, ISF-ATL-008 |
| `TextQueue` | `internal` | - | Queues formatted text for the component thread (Internal, drop on overflow) | ISF-ATL-001, ISF-ATL-002, ISF-ATL-003 |

### 3.3. State

`Svc::ActiveTextLogger` has no state machines.

### 3.4. Configuration and Setup

The log file, the event ID filter and the severity filter are set with the setup functions `set_log_file`, `configure` and `setSeverityFilter`:

```c++
bool set_log_file(const char* fileName, const U32 maxSize, const U32 maxBackups = 10);
void configure(const FwEventIdType* filteredIds, FwSizeType count);
void setSeverityFilter(Fw::LogSeverity severity, bool enabled);
```

The setup behavior traces to the requirements as follows:

| Setup item | Behavior | Requirements |
|---|---|---|
| `set_log_file()` `fileName`, `maxSize` | Supplies the optional log file and its maximum size | ISF-ATL-005 |
| `maxSize` | File writing stops when a write would exceed it | ISF-ATL-004 |
| `maxBackups` | An existing file is not overwritten until the integer suffixes are used up | ISF-ATL-006 |

### 3.5. Port Handlers

The `Svc::ActiveTextLogger` component provides a text logging function for the software that maintains consistent ordering by writing the logs from a thread.

#### Severity Filtering

The `Svc::ActiveTextLogger` supports per-severity event filtering via the `setSeverityFilter(Fw::LogSeverity, bool)` method. Each of the six filterable severity levels (WARNING_HI, WARNING_LO, COMMAND, ACTIVITY_HI, ACTIVITY_LO, DIAGNOSTIC) can be independently enabled or disabled. When a severity is disabled, events at that severity level are silently dropped before processing. FATAL events are never filtered regardless of configuration.

Default filter states are configured via constants in `ActiveTextLoggerCfg.hpp`. By default, all severities pass through except DIAGNOSTIC, which is filtered out (`ACTIVE_TEXT_LOGGER_FILTER_DIAGNOSTIC_DEFAULT = false`). This preserves backward compatibility with the prior hardcoded DIAGNOSTIC suppression behavior.

The filtering logic is provided by the shared `Svc::EventSeverityFilter` utility class.

#### File Writing

Once a valid file and max size is supplied via a public function call, the `Svc::ActiveTextLogger` component writes to that file as well as standard output.  The `Svc::ActiveTextLogger` component will stop writing to the file if it would exceed the maximum size.

If the file supplied already exists, the `Svc::ActiveTextLogger` component will attempt to create a new file up to ten times by appending an integer suffix to end of the file name. After the last possible attempt is failed, the initial file is overwritten.

### 3.6. Algorithms

`Svc::ActiveTextLogger` has no significant algorithms.

## 4. Ground Interface

### 4.1. Commands

This component has no commands.

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

This component has no telemetry.

### 4.4. Events

This component has no events.

## 5. Example Uses

### Scenarios

TODO
The diagram below shows the main operation: a text event received on `TextLogger` is filtered and formatted on the caller's thread, queued on the internal `TextQueue` port, and written on the component's thread.

```mermaid
sequenceDiagram
    participant source as Text event source
    participant atl as ActiveTextLogger
    source->>atl: TextLogger(id, timeTag, severity, text)
    atl->>atl: check severity filter
    atl->>atl: check filtered event IDs
    alt filtered
        atl-->>source: return without logging
    else not filtered
        atl->>atl: format text with id, time and severity
        atl-)atl: TextQueue(text)
        atl-->>source: return
        Note over atl: component thread dispatches TextQueue
        atl->>atl: Fw::Logger::log(text)
        atl->>atl: write text to log file when one is set
    end
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| ISF-ATL-001/002: received log texts are printed and written to the file | The formatted line (event ID, time, severity and text) is truncated to the 256-character `TextQueue` argument, so a long event text loses its tail and its newline |

## 7. Tests

To see unit test coverage run fprime-util check --coverage

## Change Log

Date | Description
---- | -----------
5/11/2017 | Initial SDD

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/ActiveTextLogger/checks/index.html)
