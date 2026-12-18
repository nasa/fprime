# Svc::FileDispatcher

## 1. Introduction

`Svc::FileDispatcher` is an active component.

Component to dispatch delivered files to various services. The user passes in a table that maps file extensions to numbered output ports represented by a user's own version of the enumeration in the configuration [FileDispatcherCfg.fpp file](../../../default/config/FileDispatcherCfg.fpp). The user then connects the components that process the files to the output ports.

## 2. Requirements

| Name | Description | Rationale | Validation |
|---|---|---|---|
|FPRIME-FDISP-001|File dispatcher will provide a way to dispatch files to other components|Need to have a way to supply a file name for a newly transferred file|Unit Test/System Test|
|FPRIME-FDISP-002|File dispatcher will provide user configuration to map file types to output ports|Projects will want to customize the dispatching types|Unit Test/System Test|
|FPRIME-FDISP-003|File dispatcher will dispatch to specified output ports based on the supplied table|Projects will want to connect the dispatch types to components for processing new files|Unit Test/System Test|
|FPRIME-FDISP-004|File dispatcher shall compare the end of each `fileAnnounceRecv` file name with the `fileExt` of each enabled table entry|Defines the file-announce input and how it is matched|Unit Test|
|FPRIME-FDISP-005|File dispatcher shall send the file name on the `fileDispatch` port of each matching entry|Defines the dispatch port data|Unit Test|
|FPRIME-FDISP-006|File dispatcher shall emit `FileDispatched` with the file name and port for each file name sent|Operators need a record of each dispatch|Unit Test|
|FPRIME-FDISP-007|File dispatcher shall emit `FileDispatchPortNotConnected`, throttled to 5 events, and send nothing when a matching entry's port is not connected|A match that cannot be delivered must be reported|Inspection|
|FPRIME-FDISP-008|`ENABLE_DISPATCH` shall set the enabled state of every table entry whose port is `file_type` to `enable`|Defines the command arguments and their effect|Unit Test|
|FPRIME-FDISP-009|File dispatcher shall emit `FileDispatchState` with `file_type` and `enable` and respond `OK` to every `ENABLE_DISPATCH` command|Defines the command response and event produced|Unit Test|

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

#### Class Diagram

![`FileDispatcher` Diagram](img/FileDispatcher.drawio.png "FileDispatcher")

![Component Svc.FileDispatcher](img/FileDispatcher.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `fileAnnounceRecv` | `async input` | `Svc.FileAnnounce` | Input port that receives file name of new file. Receive the name of a new file | FPRIME-FDISP-001, FPRIME-FDISP-004 |
| `fileDispatch` | `output [Svc.FileDispatcherCfg.FileDispatchPort.MAX_FILE_DISPATCH_PORTS]` | `Svc.FileDispatch` | Array of output ports that dispatch a new files based on a user supplied table. Send the file name to its handler (array of `MAX_FILE_DISPATCH_PORTS` (3)) | FPRIME-FDISP-001, FPRIME-FDISP-003, FPRIME-FDISP-005 |
| `pingIn` | `async input` | `Svc.Ping` | Input port for Health pinging. Receive health pings | - |
| `pingOut` | `output` | `Svc.Ping` | Output port for returning Health pings. Return health pings | - |
| `cmdIn` | `command recv` | `Fw.Cmd` | Receive the `ENABLE_DISPATCH` command | FPRIME-FDISP-008 |
| `cmdRegOut` | `command reg` | `Fw.CmdReg` | Register commands | - |
| `cmdResponseOut` | `command resp` | `Fw.CmdResponse` | Report command completion status | FPRIME-FDISP-009 |
| `logOut` | `event` | `Fw.Log` | Send dispatch events | FPRIME-FDISP-006, FPRIME-FDISP-007, FPRIME-FDISP-009 |
| `logTextOut` | `text event` | `Fw.LogText` | Send dispatch events as text | - |
| `timeCaller` | `time get` | `Fw.Time` | Time-tag events | - |

### 3.3. State

No state machines

### 3.4. Configuration and Setup

#### Configuration Table Structure

The user should instantiate an instance of `FileDispatcherTable` and supply it to the `configure()` function during initialization. The fields should be filled in as follows:

|Field|Value|Notes|
|---|---|---|
|`numEntries`|Should be <= `Svc::FileDispatcherCfg::FILE_DISPATCHER_MAX_TABLE_SIZE`|A larger value will cause an assert. With 0 entries no file is dispatched|
|`entries`|An array of file extension to port mappings|Number populated should match `numEntries`|

The user should configure each entry in the `entries` array in the range covered by `numEntries`.

The fields should be filled as follows:

|Field|Value|Notes|
|---|---|---|
|`fileExt`|The file extension or suffix to detect in the file name and route. The same extension/suffix can be used multiple times and be routed to different ports|Must be non-zero in length, or it will cause an assert|
|`port`|The outgoing port number must be a member of the `FileDispatchPort` or it will cause an assert|-|
|`enabled`|A boolean that indicates if the routing is initially enabled or not|Can be changed by `ENABLE_DISPATCH` command|

The setup behavior traces to the requirements as follows:

| Setup item | Behavior | Requirements |
|---|---|---|
| `configure()` `table` | Maps file types to output ports | FPRIME-FDISP-002 |

### 3.5. Port Handlers

The Ports table states what each handler does.

## 4. Ground Interface

### 4.1. Commands

| Command | Kind | Description | Requirements |
|---|---|---|---|
| `ENABLE_DISPATCH` | async | Enables or disables a particular dispatch type | FPRIME-FDISP-008, FPRIME-FDISP-009 |

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

This component has no telemetry.

### 4.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `FileDispatchState` | activity high | Sent when a dispatch type is enabled or disabled | FPRIME-FDISP-009 |
| `FileDispatched` | activity high | Sent when a dispatch type is matched and dispatched | FPRIME-FDISP-006 |
| `FileDispatchPortNotConnected` | warning low | Sent (throttled) when a file matches a dispatch entry whose output port is not connected | FPRIME-FDISP-007 |

## 5. Example Uses

### Typical Usage

`Svc::FileUplink` is typically connected to `FileDispatcher` to process files that have been uplinked to the system. The user should create a configuration table that maps file extensions to output ports and supply it to the `FileDispatcher` component during initialization.

### Dispatch Sequence

The sequence below shows one announced file dispatched through the configured table.

```mermaid
sequenceDiagram
    participant Source as File announcer
    participant FileDispatcher
    participant Handler as fileDispatch consumer
    participant Log as Event log
    Source->>FileDispatcher: fileAnnounceRecv (file_name)
    Note over FileDispatcher: queued, handled on the component thread
    loop each enabled table entry whose fileExt ends file_name
        alt fileDispatch[port] connected
            FileDispatcher->>Handler: fileDispatch[port] (file_name)
            FileDispatcher->>Log: FileDispatched
        else fileDispatch[port] not connected
            FileDispatcher->>Log: FileDispatchPortNotConnected
        end
    end
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| None | None |

## 7. Tests

| Name | Description | Output | Coverage |
|---|---|---|---|
|`dispatchTest`|Tests dispatches of files|---|---|
|`dispatchAllDisabledTest`|Tests dispatches of files with all file types initially disabled|---|---|
|`dispatchAllCmdDisabledTest`|Tests dispatches of files with all file types initially enabled, but then disabled by command|---|---|
|`dispatchAllCmdEnabledTest`|Tests dispatches of files with all file types initially disabled, but then enabled by command|---|---|
|`dispatchPingTest`|Tests ping returns|---|---|

## Change Log
| Date | Description |
|---|---|
|12/10/2025| Initial Draft |

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/FileDispatcher/checks/index.html)
