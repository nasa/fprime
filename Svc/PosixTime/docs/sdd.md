# Svc::PosixTime Component

## 1. Introduction

`Svc::PosixTime` is a passive component. The `Svc::PosixTime` is a component that provides system time on Posix systems. It implements the Time interface.

## 2. Requirements

| Requirement        | Description                                                                                                           | Verification |
|--------------------|-----------------------------------------------------------------------------------------------------------------------|--------------|
| SVC-POSIX-TIME-001 | `Svc::PosixTime` shall return current system time as an `Fw::Time` objects in response to the `timeGetPort` port call | Unit Test    |
| SVC-POSIX-TIME-002 | `Svc::PosixTime` shall set the time context of returned `Fw::Time` objects to the value supplied by `setTimeContext`  | Unit Test    |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

`Svc::PosixTime` has a single port. It has no data types, commands, events, telemetry channels, nor substantial algorithms.

![Component Svc.PosixTime](img/PosixTime.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `timeGetPort` | `sync input` | `Fw.Time` | Port returning current system design | SVC-POSIX-TIME-001, SVC-POSIX-TIME-002 |

### 3.3. State

State is held in the member variables declared in [`PosixTime.hpp`](../PosixTime.hpp).

### 3.4. Configuration and Setup

The setup function is `setTimeContext`:

```
void setTimeContext(FwTimeContextStoreType timeContext);
```

### 3.5. Port Handlers

The Ports table states what each handler does.

### 3.6. Time Context

Returned `Fw::Time` objects carry a project-specific time context, which is `0` unless changed by a call to `setTimeContext()`. `setTimeContext()` is not synchronized and is intended to be called at startup, before the component is serving `timeGetPort` calls.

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

The sequence below shows a time request.

```mermaid
sequenceDiagram
    participant Caller as Time client
    participant PosixTime
    participant Clock as POSIX clock
    Caller->>PosixTime: timeGetPort (time)
    PosixTime->>Clock: clock_gettime(CLOCK_REALTIME)
    Clock-->>PosixTime: seconds, nanoseconds
    opt clock_gettime fails
        Note over PosixTime: seconds and nanoseconds set to 0
    end
    Note over PosixTime: time.set(TB_WORKSTATION_TIME, time context, seconds, microseconds)
    PosixTime-->>Caller: Fw::Time
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| None | None |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

## Change Log

Date | Description
---- | -----------
4/20/2017  | Initial Version
10/12/2023 | Reworked into `Svc::PosixTime` 
8/14/2026  | Added settable time context

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/PosixTime/checks/index.html)
