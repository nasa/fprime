# Ref::SignalGen Component

## 1. Introduction

`Ref::SignalGen` is a queued component. The `Ref::SignalGen` is a demonstration component that generates different waveforms. It is a source for testing plots in the ground software. It also provides a demonstration of data products.

## 2. Requirements

The requirements for `Ref::SignalGen` are as follows:

Requirement | Description | Verification Method
----------- | ----------- | -------------------
REF-SGN-001 | The `Ref::SignalGen` component shall generate telemetry with tunable waveforms | Unit Test, System test
REF-SGN-002 | The `Ref::SignalGen` component shall store waveform data using data products | Unit Test, System test
REF-SGN-003 | The component shall respond `VALIDATION_ERROR` to `Settings` when `Frequency` is 0 or above 12. | Inspection
REF-SGN-004 | The component shall generate the waveform from the `Frequency`, `Amplitude`, `Phase` and `SigType` of each accepted `Settings` command and report them in `SettingsChanged`. | Inspection
REF-SGN-005 | The component shall emit `InSufficientDpRecords` and respond `VALIDATION_ERROR` to `Dp` when `records` is 0. | Inspection
REF-SGN-006 | The component shall request `records` times the `DataRecord` size in bytes for each accepted `Dp`. | Inspection
REF-SGN-007 | The component shall set the container priority to the `Dp` `priority` argument. | Inspection
REF-SGN-008 | The component shall use `productGetOut` for `IMMEDIATE` and `productRequestOut` for `ASYNC` `Dp` requests. | Unit Test (`IMMEDIATE`), Inspection (`ASYNC`)

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

The `Ref::SignalGen` component has the following component diagram:

![`Ref::SignalGen` Diagram](img/SignalGenBDD.jpg "Ref::SignalGen")

![Component Ref.SignalGen](img/SignalGen.svg)

### 3.2. Ports

The `Ref::SignalGen` component has the following ports:

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `schedIn` | `sync input` | `Svc.Sched` | Generates one sample per call | REF-SGN-001, REF-SGN-002 |
| `cmdIn` | `command recv` | `Fw.Cmd` | Receives commands | REF-SGN-001, REF-SGN-002 |
| `cmdRegOut` | `command reg` | `Fw.CmdReg` | Registers commands | - |
| `cmdResponseOut` | `command resp` | `Fw.CmdResponse` | Sends command responses | REF-SGN-001, REF-SGN-002 |
| `logOut` | `event` | `Fw.Log` | Emits events | - |
| `logTextOut` | `text event` | `Fw.LogText` | Emits text events | - |
| `tlmOut` | `telemetry` | `Fw.Tlm` | Writes telemetry channels | REF-SGN-001 |
| `timeCaller` | `time get` | `Fw.Time` | Gets time for time tags | - |
| `productGetOut` | `product get` | `Fw.DpGet` | Gets a container buffer synchronously | REF-SGN-002, REF-SGN-008 |
| `productRequestOut` | `product request` | `Fw.DpRequest` | Requests a container buffer asynchronously | REF-SGN-002, REF-SGN-008 |
| `productRecvIn` | `async product recv` | `Fw.DpResponse` | Receives the requested container buffer | REF-SGN-002 |
| `productSendOut` | `product send` | `Fw.DpSend` | Sends the filled container | REF-SGN-002 |

### 3.3. State

State is held in the member variables declared in [`SignalGen.hpp`](../SignalGen.hpp).

### 3.4. Configuration and Setup

This component has no configuration constants and no setup function.

### 3.5. Port Handlers

The Ports table states what each handler does.

### 3.6. Signal Frequency

The component produces one sample per `schedIn` call and computes the waveform for a fixed sample
frequency of 25 Hz. The `Frequency` argument of the `Settings` command, also reported by the
`SettingsChanged` event, is therefore the frequency in Hz of the `SINE` waveform only when `schedIn`
is scheduled at 25 Hz. At any other schedule rate the produced frequency is `Frequency` x schedule
rate / 25; for example, an instance scheduled at 1 Hz with `Frequency` set to 5 produces a 0.2 Hz
sine. The `Ref` topology schedules its `SignalGen` instances at 1 Hz, 1/2 Hz and 1/4 Hz, so no
instance there produces `Frequency` in Hz.

`Frequency` is valid from 1 to 12: the `Settings` command is rejected with a validation error for 0
and for any value that leaves fewer than two samples per period (13 and above).

The other waveforms do not follow the formula exactly:

| Waveform | Use of `Frequency` | Use of `Phase` |
|---|---|---|
| `SINE` | Exact: 25 / `Frequency` samples per period | Offset as a fraction of a cycle (1.0 is one full period) |
| `TRIANGLE` | A ramp that repeats every half period, rounded down to whole samples, so it repeats at about twice `Frequency` | Not used |
| `SQUARE` | Period rounded down to whole samples (`Frequency` 2 gives 12 samples, 2.08 Hz) | Not used |
| `NOISE` | Not used | Not used |

## 4. Data Product Format

The `Ref::SignalGen` component will generate data products using the `Dp` command.
It will demonstrate the two different ways to request data product buffers and will generate
a data product based on storing a commanded number of records.

| Record | Type | Description | Requirements |
|---|---|---|---|
| `DataRecord` | `SignalInfo` | Signal generation data product record | REF-SGN-002 |

| Container | Description | Requirements |
|---|---|---|
| `DataContainer` | Data product container | REF-SGN-002 |

## 5. Ground Interface

### 5.1. Commands

| Command | Kind | Description | Requirements |
|---|---|---|---|
| `Settings` | async | Signal Generator Settings | REF-SGN-001, REF-SGN-003, REF-SGN-004 |
| `Toggle` | async | Toggle Signal Generator On/Off. | REF-SGN-001 |
| `Skip` | async | Skip next sample | - |
| `Dp` | async | Signal Generator Settings | REF-SGN-002, REF-SGN-005, REF-SGN-006, REF-SGN-007, REF-SGN-008 |

### 5.2. Parameters

This component has no parameters.

### 5.3. Telemetry

| Channel | Type | Description | Requirements |
|---|---|---|---|
| `Type` | `Ref.SignalType` | Type of the output signal: SINE, TRIANGLE, etc. | REF-SGN-001 |
| `Output` | `F32` | Single Y value of the output | REF-SGN-001 |
| `PairOutput` | `Ref.SignalPair` | Single (time, value) pair of the signal | REF-SGN-001 |
| `History` | `Ref.SignalSet` | Last 4 Y values of the signal | REF-SGN-001 |
| `PairHistory` | `Ref.SignalPairSet` | Last 4 (time, value) pairs of the signal | REF-SGN-001 |
| `Info` | `Ref.SignalInfo` | Composite field of signal information, containing histories, pairs etc | REF-SGN-001 |
| `DpBytes` | `U32` | DP bytes written | - |
| `DpRecords` | `U32` | DP records written | - |

### 5.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `SettingsChanged` | activity low | Signal Generator Settings Changed | REF-SGN-004 |
| `DpStarted` | activity low | Data product started with the reported number of records to write | - |
| `DpComplete` | activity low | Commanded number of records written, with the total bytes | - |
| `DpRecordFull` | warning low | Container full before the commanded number of records, data product closed | - |
| `DpsNotConnected` | warning high | `Dp` command received while `productGetOut` is not connected | - |
| `DpMemoryFail` | warning high | Failed to acquire a data product buffer | - |
| `InSufficientDpRecords` | warning high | `Dp` command requested zero records | REF-SGN-005 |
| `DpMemRequested` | activity low | Requesting the reported number of bytes for the data product | REF-SGN-006 |
| `DpMemReceived` | activity low | Received a data product buffer of the reported size | - |

## 6. Example Uses

### Generate Waveform and Data Product

The following sequence diagram shows the component, after the `Toggle` command has started it, generating telemetry and storing samples in a data product requested with the `Dp` command and `reqType` `IMMEDIATE`, where the rate group is typically a `Svc.ActiveRateGroup`:

```mermaid
sequenceDiagram
    participant C as Svc.CmdDispatcher
    participant R as Svc.ActiveRateGroup
    participant S as Ref.SignalGen
    participant P as Svc.DpManager
    participant W as Svc.DpWriter
    participant T as Svc.TlmChan
    participant E as Svc.EventManager
    C->>S: cmdIn (Dp)
    loop each schedIn call
        R->>S: schedIn
        opt Dp command is on the queue
            S->>E: logOut (DpMemRequested)
            S->>P: productGetOut
            P-->>S: DataContainer buffer
            S->>E: logOut (DpStarted)
            S->>E: logOut (DpMemReceived)
            S->>C: cmdResponseOut (OK)
        end
        S->>T: tlmOut (Type, Output, PairOutput, History, PairHistory, Info)
        opt data product in progress
            Note over S: Serialize one DataRecord into the container
            opt commanded number of records stored
                S->>E: logOut (DpComplete)
                S->>W: productSendOut
            end
            S->>T: tlmOut (DpBytes, DpRecords)
        end
    end
```

## 7. Idiosyncrasies

| Documented | Observed |
|---|---|
| `DpBytes` and `DpRecords`: bytes and records written | The byte count adds the serialized `SignalInfo` size per record (record ID not included) and both counters advance even when the record did not fit; the counters are reset before the telemetry is written, so both channels read 0 when a product completes |
| `Dp` starts a data product | An accepted `Dp` command while a product is in progress resets the record count and target; the current container is replaced without being sent once the new one is obtained (at the command for `IMMEDIATE`, on arrival for `ASYNC`). A failed `IMMEDIATE` request leaves the current container in use, and a failed `ASYNC` request abandons it without sending |

## 8. Tests

Unit tests are in [`test/ut`](../test/ut).

## Change Log

Date | Description
---- | -----------
4/20/2017 | Initial Version
4/26/2024 | Added data product demonstration
12/11/2026 | Documented the 25 Hz sample frequency assumption behind the `Frequency` argument

Component Development Checklist: [checklist.md](checklist.md)
