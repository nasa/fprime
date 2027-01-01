# Svc::PrmDb Component

## 1. Introduction

`Svc::PrmDb` is an active component. The `Svc::PrmDb` Component is used to store parameter values used by other components. The values are stored in serialized form. During initialization, `Svc::PrmDb` loads a set of parameters from a file, and stores the values in a table based on the parameter ID. Components that need parameters request their values during initialization after they have been loaded. Components occasionally receive updates to parameter values via a command, and the new values will be sent to `Svc::PrmDb`. A command will save the copy in memory back to the file.

## 2. Requirements

The requirements for `Svc::TlmChan` are as follows:

Requirement | Description | Verification Method
----------- | ----------- | -------------------
PRMDB-001 | The `Svc::PrmDb` component shall load parameter values from a file | Unit Test
PRMDB-002 | The `Svc::PrmDb` component shall provide an interface to read parameter values | Inspection, Unit Test
PRMDB-003 | The `Svc::PrmDb` component shall provide an interface to update parameter values | Inspection, Unit Test
PRMDB-004 | The `Svc::PrmDb` component shall provide a command to save the current parameter values | Inspection, Unit Test
PRMDB-005 | The `Svc::PrmDb` component shall reject a `PRM_LOAD_FILE` command with an empty file name with a `VALIDATION_ERROR` response and a `PrmDbFileLoadFailed` event, without asserting or altering the staging database | Unit Test, Integration Test
PRMDB-006 | The `Svc::PrmDb` component shall report the outcome of the most recent parameter file load, and the number of records it read, as telemetry | Unit Test

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

The `Svc::PrmDb` component has the following component diagram:

![Svc::PrmDb Diagram](img/PrmDbBDD.jpg "Svc::TlmChan")

![Component Svc.PrmDb](img/PrmDb.svg)

### 3.2. Ports

The `Svc::PrmDb` component uses the following port types:

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `getPrm` | `guarded input` | [`Fw.PrmGet`](../../../Fw/Prm/docs/sdd.md) | Get a parameter | PRMDB-002 |
| `setPrm` | `async input` | [`Fw.PrmSet`](../../../Fw/Prm/docs/sdd.md) | Update a parameter | PRMDB-003 |
| `pingIn` | `async input` | [`Svc.Ping`](../../Ping/docs/sdd.md) | Ping input from health checker (`drop` overflow behavior) | - |
| `pingOut` | `output` | [`Svc.Ping`](../../Ping/docs/sdd.md) | Ping response to health checker | - |
| `CmdDisp` | `command recv` | [`Fw.Cmd`](../../../Fw/Cmd/docs/sdd.md) | Receive the parameter database commands | PRMDB-001, PRMDB-004, PRMDB-005 |
| `CmdReg` | `command reg` | [`Fw.CmdReg`](../../../Fw/Cmd/docs/sdd.md) | Register the parameter database commands | - |
| `CmdStatus` | `command resp` | [`Fw.CmdResponse`](../../../Fw/Cmd/docs/sdd.md) | Report command status | PRMDB-001, PRMDB-004, PRMDB-005 |
| `Log` | `event` | [`Fw.Log`](../../../Fw/Log/docs/sdd.md) | Emit events | PRMDB-005 |
| `LogText` | `text event` | [`Fw.LogText`](../../../Fw/Log/docs/sdd.md) | Emit text events | - |
| `Time` | `time get` | [`Fw.Time`](../../../Fw/Time/docs/sdd.md) | Get time tags for events | - |
| `Tlm` | `telemetry` | [`Fw.Tlm`](../../../Fw/Tlm/docs/sdd.md) | Telemetry port | PRMDB-006 |

### 3.3. State

`Svc::PrmDb` uses the `PrmDbFileLoadState` state machine:

- `IDLE` transitions to `LOADING_FILE_UPDATES` when `PRM_LOAD_FILE` is accepted.
- A successful load transitions to `FILE_UPDATES_STAGED`.
- A failed load clears the staging database, emits `PrmDbFileLoadFailed`, returns `EXECUTION_ERROR`, and transitions to `IDLE`.
- `FILE_UPDATES_STAGED` transitions to `IDLE` on `PRM_COMMIT_STAGED`, which swaps the active and staging databases and emits `PrmDbCommitComplete`.
- In any non-`IDLE` state, `setPrm` is rejected with `PrmDbFileLoadInvalidAction`; `PRM_SAVE_FILE` and `PRM_LOAD_FILE` are rejected with that event and `BUSY`. `PRM_COMMIT_STAGED` outside `FILE_UPDATES_STAGED` emits `PrmDbFileLoadInvalidAction` and returns `VALIDATION_ERROR`.

### 3.4. Configuration and Setup

> [!WARNING]
> All `PrmDb` file access — the startup `readParamFile` read, `PRM_SAVE_FILE` writes, and
> `PRM_LOAD_FILE` reads — goes through an `Os::SandboxedFile` restricted to the directory set by
> `configureSandbox(directory)`. The sandbox is **fail-closed**: until `configureSandbox(directory)`
> is called every file open is rejected with `OUTSIDE_SANDBOX`. A deployment **must** call
> `configureSandbox(directory)` during topology setup (before `readParamFile`) with a directory
> that contains the store file set by `configure(file)`. Note that the stock `FileHandling` and
> `FileHandlingCfdp` subtopologies configure the sandbox to `"/"` for backwards compatibility,
> which permits reading or writing **any absolute path accessible to the process**.
> Security-conscious deployments using them **must** call `configureSandbox(directory)` again from
> topology setup code with a restricted directory, after which `../` traversal and absolute paths
> outside it are rejected. `configure(file)` sets the store-file name only and is **not** a sandbox.

### 3.5. Port Handlers

The `Svc::PrmDb` component stores parameter values in a table by parameter ID. The table is mutex protected to prevent reading and writing from occurring at the same time. When the parameter file is read, the ID and serialized value are extracted and placed in the table. If an error occurs during the file load, any entries not successfully loaded will return a status to the `getPrm` port of `PARAM_INVALID` will be returned, otherwise `PARAM_OK`. 

The `setPrm` port queues a request. A successful update changes the active database when the component dispatches the request, not when the caller invokes the port. The guarded `getPrm` port reads the active database immediately. A read before the update is dispatched can return the previous value or `Fw::ParamValid::INVALID` if the ID has not yet been stored.

When the component receives the `PRM_SAVE_FILE` command, it saves the entire table to a temporary file, named as the parameter file with the suffix `.tmp`, and renames that file over the parameter file once it is complete. The parameter file therefore holds either the previous save or the new one: a save that fails or is interrupted leaves the previous file in place (and may leave the temporary file behind, which the next save overwrites), and a save with fewer or smaller parameters leaves no bytes of the previous file. The temporary file must be on the same file system as the parameter file, and its name must fit in the file name string. If the rename fails, the component emits `PrmFileWriteError` with stage `RENAME` and the file system status. The rename is made with `Os::FileSystem::rename`, not through the `Os::SandboxedFile`: the sandbox checks the temporary path when the file is opened, and the destination is the configured parameter file next to it. The save flushes the temporary file to storage before the rename; a flush that fails emits `PrmFileWriteError` with stage `FLUSH` and fails the save, except on a platform whose file does not support flush (`NOT_SUPPORTED`), where the save continues and what survives a loss of power depends on the file system. The `error` argument of `PrmFileWriteError` is an `Os::File::Status` for every stage but `RENAME`, for which it is an `Os::FileSystem::Status`. Unless the file is written, any parameter updates will be lost when the software is restarted.

The `PRM_LOAD_FILE` command loads a parameter file from an operator-supplied path into the staging database. Paths rejected by the sandbox emit a `PrmFileReadError` event with an `OPEN` stage. An empty file name is rejected before the load begins: the command emits `PrmDbFileLoadFailed`, returns `VALIDATION_ERROR`, and leaves the staging database and load state unchanged.

A parameter file holds at most `PRMDB_NUM_DB_ENTRIES` records. A file with data after that many records emits a `PrmFileReadError` event with a `RECORD_COUNT` stage: a `PRM_LOAD_FILE` command fails and clears the staging database, while the startup read keeps the records already read.

The `PrmIdNotFound` event is throttled. The `CLEAR_EVENT_THROTTLE` command clears the throttle, so that the event is reported again, and emits `PrmDbEventThrottleCleared`.

The parameter file begins with a CRC32 followed by the serialized parameter records. The CRC is written as a placeholder, then overwritten after all records are written, and is computed over all record bytes.

Description | Size (in bytes) | Value
----------- | ---- | -----
CRC32 | 4 | Offset 0; placeholder initially, then the CRC over all record bytes; verified on load, with a mismatch emitting `PrmFileBadCrc`
Entry Delimiter | 1 | 0xA5
Record Size | 4 | Id type size + number of bytes in parameter value
Parameter ID | Size of FwPrmIdType | Value of parameter ID
Parameter value | number of bytes in parameter | serialized bytes of value

### 3.6. Algorithms

`Svc::PrmDb` has no significant algorithms.

## 4. Ground Interface

### 4.1. Commands

| Command | Kind | Description | Requirements |
|---|---|---|---|
| `PRM_SAVE_FILE` | async | Command to save parameter image to file. Uses file name passed to `configure` | PRMDB-004 |
| `PRM_LOAD_FILE` | async | Loads a file from storage into the staging database. The file could have selective IDs and not the whole set. | PRMDB-001, PRMDB-005 |
| `PRM_COMMIT_STAGED` | async | Commits the backup database to become the prime (active) database | - |
| `CLEAR_EVENT_THROTTLE` | async | Clear event throttling | - |

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

Each parameter file load, at startup (`readParamFile()`) or by the `PRM_LOAD_FILE` command, writes two telemetry channels:

| Channel | Type | Description | Requirements |
|---|---|---|---|
| `PrmFileLoadStatus` | `PrmFileLoadStatus` | Outcome of the most recent load: `LOADED` (every record loaded), `FAILED` (no record from the file kept), or `PARTIAL` (the startup load failed after records were loaded into the active database; those records stay in use). | PRMDB-006 |
| `PrmFileLoadRecords` | U32 | Number of records read from the file by the most recent load, including records read before a failure. | PRMDB-006 |

A failed `PRM_LOAD_FILE` clears the staging database, so it reports `FAILED`, never `PARTIAL`.

### 4.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `PrmIdNotFound` | warning low | Parameter ID not found in database. | - |
| `PrmIdUpdated` | activity high | Parameter ID updated in database | - |
| `PrmDbFull` | warning high | Parameter database is full | - |
| `PrmIdAdded` | activity high | Parameter ID added to database | - |
| `PrmFileWriteError` | warning high | Failed to write parameter file | - |
| `PrmFileSaveComplete` | activity high | Save of parameter file completed | - |
| `PrmFileReadError` | warning high | Failed to read parameter file | - |
| `PrmFileLoadComplete` | activity high | Load of parameter file completed | - |
| `PrmDbCommitComplete` | activity high | Committed staged parameter updates | - |
| `PrmDbCopyAllComplete` | activity high | All parameters Copied from one DB to another | - |
| `PrmDbFileLoadFailed` | warning high | Parameter file load failed, not staging any update | PRMDB-005 |
| `PrmDbFileLoadInvalidAction` | warning low | Invalid Action during parameter file load | - |
| `PrmFileBadCrc` | warning high | parameter file failed CRC | - |
| `PrmDbEventThrottleCleared` | activity high | Event throttling was cleared by command | - |

## 5. Example Uses

### Parameter Load Scenario

This diagram shows the scenario where parameters are loaded from a file.

![External User Scenario](img/ParameterLoadScenario.jpg) 

### Parameter Get/Set Scenario

This diagram shows the scenario where parameters are retrieved and updated by components.

![External User Scenario](img/ParameterGetSetScenario.jpg) 

### Parameter Save Scenario

This diagram shows the scenario where parameters are saved to a file.

![External User Scenario](img/ParameterSaveScenario.jpg) 

### Parameter Get, Set and Save Sequence

This diagram shows a component reading and updating a parameter, followed by a save to file.

```mermaid
sequenceDiagram
    participant Comp as Component
    participant Prm as Svc.PrmDb
    participant Gnd as Ground
    participant File as Parameter file
    Comp->>Prm: getPrm (id)
    Prm-->>Comp: Fw::ParamValid and value
    Comp-)Prm: setPrm (id, value)
    Note over Prm: State IDLE, update active database
    Prm->>Gnd: event PrmIdUpdated (PrmIdAdded when the id is new)
    Gnd-)Prm: command PRM_SAVE_FILE
    Prm->>File: create temporary file, write CRC placeholder
    loop for each entry in the active database
        Prm->>File: write delimiter, record size, id, value
    end
    Prm->>File: seek to start, write CRC, seek back
    Prm->>File: flush, close, rename temporary file over the parameter file
    Prm->>Gnd: event PrmFileSaveComplete
    Prm->>Gnd: CmdStatus (OK)
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| `PRM_SAVE_FILE` saves the table to the file | In the `IDLE` state the command asserts when no file name was set with `configure(file)`; in any other state it is rejected with `BUSY` first |

## 7. Tests

To see unit test coverage run fprime-util check --coverage

### Module Checklists

Checklist |
-------- |
[Design](Checklist_Design.xlsx) |
[Code](Checklist_Code.xlsx) |
[Unit Test](Checklist_Unit_Test.xls) |

## Change Log

Date | Description
---- | -----------
7/15/2015 | Design review edits
10/6/2015 | Unit test review edits 
11/23/2026 | Added the `PrmFileLoadStatus` and `PrmFileLoadRecords` telemetry channels

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/PrmDb/checks/index.html)
