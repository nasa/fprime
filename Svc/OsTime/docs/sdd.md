# Svc::OsTime Component

## 1. Introduction

`Svc::OsTime` is a passive component.
The `Svc::OsTime` is a component that provides system time on any system that implements the RawTime OSAL class. The RawTime interface provides Fw::TimeInterval objects.

## 2. Requirements

| Requirement     | Description                                                                                                        | Verification |
|-----------------|--------------------------------------------------------------------------------------------------------------------|--------------|
| SVC-OS-TIME-001 | `Svc::OsTime` shall return current system time as an `Fw::Time` objects in response to the `timeGetPort` port call | Unit Test    |
| SVC-OS-TIME-002 | `Svc::OsTime` shall return ZERO_TIME as an `Fw::Time` object if the RawTime layer returns an error code            | Unit Test    |
| SVC-OS-TIME-003 | `Svc::OsTime` shall use the `fw_time` and `os_time` pair received on `setEpoch` as its epoch. | Unit Test |
| SVC-OS-TIME-004 | `Svc::OsTime` shall set its epoch to `seconds_now` seconds at the current raw time on `SetCurrentTime`. | Unit Test |
| SVC-OS-TIME-005 | `Svc::OsTime` shall emit `SetCurrentTimeError` and respond `EXECUTION_ERROR` when `SetCurrentTime` cannot read the raw time. | Unit Test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

![Component Svc.OsTime](img/OsTime.svg)

### 3.2. Ports

`Svc::OsTime` has two functional ports, one `timeGetPort` for the F Prime Time interface and a `setEpoch` port which is described later, plus the standard command, event and time ports. It has no data types or telemetry channels; its command and event are listed under Ground Interface.

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `timeGetPort` | `sync input` | `Fw.Time` | Port returning current system design | SVC-OS-TIME-001, SVC-OS-TIME-002 |
| `setEpoch` | `sync input` | `OsTimeEpoch` | Port to set an epoch timestamp pair | SVC-OS-TIME-003 |
| `CmdDisp` | `command recv` | `Fw.Cmd` | Receives the `SetCurrentTime` command | SVC-OS-TIME-004 |
| `CmdReg` | `command reg` | `Fw.CmdReg` | Registers commands with the dispatcher | - |
| `CmdStatus` | `command resp` | `Fw.CmdResponse` | Sends command responses | SVC-OS-TIME-005 |
| `EventOut` | `event` | `Fw.Log` | Sends the `SetCurrentTimeError` event | SVC-OS-TIME-005 |
| `LogText` | `text event` | `Fw.LogText` | Sends events as text | - |
| `timeCaller` | `time get` | `Fw.Time` | Gets the time tag for events | - |

### 3.3. State

State is held in the member variables declared in [`OsTime.hpp`](../OsTime.hpp).

### 3.4. Configuration and Setup

The epoch timestamp pair should be set prior to using the component. Prior to passing in the epoch timestamp, OsTime will return ZERO_TIME to all port requests.

The epoch timestamp pair can be set by either directly call the `set_epoch` method, or by calling the `setEpoch` port call on the component. It is expected that `set_epoch` will be called during topology setup and the `setEpoch` port will be used during runtime, but this is not required.

The epoch timestamp pair may be changed after initial operation to update the epoch time or the TimeBase/TimeContext for the returned `Fw::Time` object.

### 3.5. Port Handlers

`Svc::OsTime` uses an epoch time provided during initialization to calculate the absolute system time. An epoch consists of both an `Fw::Time` object and a `Os::RawTime` object that represent the same moment in time. `Svc::OsTime` calculates the time since the epoch using an `Os::RawTime` at the current time and the provided epoch time. The time since epoch is added to the `Fw::Time` timestamp to form a new `Fw::Time` object representing the current time. The TimeBase and TimeContext for the return `Fw::Time` object match the corresponding epoch `Fw::Time`.

If at any point an error status is returned from the RawTime implementation then a ZERO_TIME value is returned from the port call

## 4. Ground Interface

### 4.1. Commands

| Command | Kind | Description | Requirements |
|---|---|---|---|
| `SetCurrentTime` | sync | Set the epoch to `seconds_now` seconds paired with the current `Os::RawTime` | SVC-OS-TIME-004, SVC-OS-TIME-005 |

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

This component has no telemetry.

### 4.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `SetCurrentTimeError` | warning high | An error occurred while attempting to set the current time | SVC-OS-TIME-005 |

## 5. Example Uses

The diagram below shows the main operation: the epoch is set, then each `timeGetPort` call returns the epoch time plus the time elapsed since the epoch.

```mermaid
sequenceDiagram
    participant client as Client component
    participant ostime as OsTime
    client->>ostime: setEpoch(fw_time, os_time)
    ostime->>ostime: store epoch pair and mark epoch valid
    client->>ostime: timeGetPort(time)
    ostime->>ostime: copy epoch pair under lock
    ostime->>ostime: Os::RawTime now()
    ostime->>ostime: compute interval since epoch os_time
    ostime-->>client: time set to fw_time plus interval
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| `SetCurrentTime` sets the epoch to `seconds_now` seconds | The epoch is stored with time base `TB_NONE` and time context 0, replacing any time base given earlier on `setEpoch` |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

## Change Log

Date | Description
---- | -----------
3/10/2025  | Initial Version

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/OsTime/checks/index.html)
