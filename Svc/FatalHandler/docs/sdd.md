# Svc::FatalHandler Component

## 1. Introduction

`Svc::FatalHandler` is a passive component.

The `Svc::FatalHandler` is responsible for handling FATAL event notifications from the system. 

## 2. Requirements

The requirements for `Svc::FatalHandler` are as follows:

Requirement | Description | Verification Method
----------- | ----------- | -------------------
FH-001 | The `Svc::FatalHandler` component shall handle FATAL notifications | Unit Test
FH-002 | The `Svc::FatalHandler` component shall shut down the Unix process | Unit Test
FH-003 | The `Svc::FatalHandler` component shall suspend the thread calling FATAL | Unit Test
FH-004 | The component shall write the `FatalReceive` event ID `Id` to `Fw::Logger` before acting. | Inspection
FH-005 | The component shall take the same action for every value of `Id`. | Inspection

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

The `Svc::FatalHandler` component has the following component diagram:

![Component Svc.FatalHandler](img/FatalHandler.svg)

### 3.2. Ports

The `Svc::FatalHandler` component uses the following port types:

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `FatalReceive` | `sync input` | [`Svc.FatalEvent`](../../Fatal/docs/sdd.md) | Receive the FATAL event ID | FH-001, FH-002, FH-003, FH-004, FH-005 |

Special ports: none.

### 3.3. State

`Svc::FatalHandler` has no state machines.

### 3.4. Configuration and Setup

This component has no configuration constants and no setup function.

### 3.5. Port Handlers

#### Functional Description

For Unix variants, it delays for one second, raises `SIGABRT` and, should that return, exits with status 1. This allows time for the FATAL to propagate to the ground system so the user can see what event occurred and also generates a core for debugging (assuming ulimit is set correctly). For VxWorks, it suspends the calling thread. The baremetal variant logs the FATAL and loops forever without returning. Projects can replace this component with another that does project-specific behavior like resets.

### 3.6. Algorithms

`Svc::FatalHandler` has no significant algorithms.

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

#### FATAL Notification

`FatalReceive` accepts the event ID defined by the [`Svc::FatalEvent` port](../../Fatal/docs/sdd.md). The stock handler does not use the event arguments; a project handler that needs them provides a [`Svc::FatalEventWithArgs`](../../Fatal/docs/sdd.md) input port and connects it to `FatalAnnounceWithArgs` of `Svc::EventManager`.

```mermaid
sequenceDiagram
    participant Source as FATAL announcer
    participant FatalHandler
    participant Platform as Platform (OS)
    Source->>FatalHandler: FatalReceive(Id)
    Note over FatalHandler: log the FATAL event ID with Fw::Logger
    alt Unix variants (default build)
        FatalHandler->>Platform: Os::Task::delay(1 second)
        FatalHandler->>Platform: raise(SIGABRT)
        FatalHandler->>Platform: exit(1)
    else VxWorks
        FatalHandler->>Platform: taskSuspend(0)
    else Baremetal scheduler
        Note over FatalHandler: loop forever
    end
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| None | None |

## 7. Tests

To see unit test coverage run fprime-util check --coverage

## Change Log

Date | Description
---- | -----------
9/26/2016 | Design review edits

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/FatalHandler/checks/index.html)
