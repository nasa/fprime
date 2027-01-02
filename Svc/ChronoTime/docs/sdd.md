# Svc::ChronoTime

## 1. Introduction

`Svc::ChronoTime` is a passive component.

As an F Prime project matures, a custom time component will likely be developed soliciting time in the project directed
way. For reference projects and projects in an early phase of development, this custom time component does not exist.
This miss-match was historically filled by Svc::PosixTime (formerly Svc::LinuxTime), however; this requires a project to
support posix.

The std::chrono library provided by C++11 is a language feature and as such can implement time without the need for
posix.

This is a C++11 implementation (SVC_CHRONO_TIME_001) of the TimeInterface used to supply time to the various parts of the system.

## 2. Requirements

The following requirements describe the behavior of Svc::ChronoTime.

| Name                | Description                                                              | Validation |
|---------------------|--------------------------------------------------------------------------|------------|
| SVC_CHRONO_TIME_001 | Svc::ChronoTime shall be implemented using only C++11 language features. | Inspection |
| SVC_CHRONO_TIME_002 | Svc::ChronoTime shall implement the Svc.TimeInterface.                   | Unit-Test  |
| SVC_CHRONO_TIME_003 | Svc::ChronoTime shall provide time with resolution to microseconds.      | Unit-Test  |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

![Component Svc.ChronoTime](img/ChronoTime.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `timeGetPort` | `sync input` | `Fw.Time` | Return the current system time | SVC_CHRONO_TIME_002, SVC_CHRONO_TIME_003 |

### 3.3. State

This component holds no state.

### 3.4. Configuration and Setup

This component has no configuration constants and no setup function.

### 3.5. Port Handlers

The Ports table states what each handler does.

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

### Usage Examples

In order to use this component, projects must supply `TimeBase::TB_WORKSTATION_TIME` in their `TimeBase` enumeration.

To use Svc::ChronoTime in your project, make sure to set the time service with the following lines in your topology:

**Add the instance to the instance list:**
```
    instance chronoTime: Svc.ChronoTime base id 0x4500
```

**Use the instance to supply time:**
```
    time connections instance chronoTime
```

> Since an implementation of the time interface comes with he standard topology template, projects should replace it.

The sequence below shows a time request.

```mermaid
sequenceDiagram
    participant Caller as Time client
    participant ChronoTime
    participant Clock as std chrono system_clock
    Caller->>ChronoTime: timeGetPort (time)
    ChronoTime->>Clock: now()
    Clock-->>ChronoTime: time since epoch
    Note over ChronoTime: time.set(TB_WORKSTATION_TIME, seconds, microseconds)
    ChronoTime-->>Caller: Fw::Time
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| None | None |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

## Change Log
| Date       | Description   |
|------------|---------------|
| 2024-11-25 | Initial Draft |

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/ChronoTime/checks/index.html)
