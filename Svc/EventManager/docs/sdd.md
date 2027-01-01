# Svc::EventManager Component

## 1. Introduction

`Svc::EventManager` is an active component.

The `Svc::EventManager` component processes events from other components. The events are put in packets and sent to an
external component like the ground interface. The component provides event filtering capability such that events may
be turned off via ID or severity.

## 2. Requirements

The requirements for `Svc::EventManager` are as follows:

Requirement | Description | Verification Method
----------- | ----------- | -------------------
AL-001 | The `Svc::EventManager` component shall receive events and compose them into downlink packets. | Inspection; Unit Test
AL-002 | The `Svc::EventManager` component shall have commands to filter events based on event severity. | Unit Test
AL-003 | The `Svc::EventManager` component shall have commands to filter events based on the event ID. | Unit Test 
AL-004 | The `Svc::EventManager` component shall call the `FatalAnnounce` port when a FATAL event is received | Inspection; Unit Test
AL-005 | The `Svc::EventManager` component shall store filtered event IDs in a table of fixed size, set by `TELEM_ID_FILTER_SIZE`, and shall not allocate memory after initialization. | Inspection; Unit Test
AL-006 | The `Svc::EventManager` component shall bound the severity filter lookup by O(1) and the event ID filter lookup by O(N) in the event ID filter table size. | Inspection

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

The `Svc::EventManager` component has the following component diagram:

![`Svc::EventManager` Diagram](img/EventManagerBDD.jpg "Svc::EventManager")

![Component Svc.EventManager](img/EventManager.svg)

### 3.2. Ports

The `Svc::EventManager` component uses the following port types:

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `LogRecv` | `sync input` | [`Fw.Log`](../../../Fw/Log/docs/sdd.md) | Receive events from components | AL-001, AL-004 |
| `PktSend` | `output` | [`Fw.Com`](../../../Fw/Com/docs/sdd.md) | Send event packets to external user | AL-001 |
| `FatalAnnounce` | `output` | [`Svc.FatalEvent`](../../../Svc/Fatal/docs/sdd.md) | Send the FATAL event ID; used when `FatalAnnounceWithArgs` is not connected | AL-004 |
| `FatalAnnounceWithArgs` | `output` | [`Svc.FatalEventWithArgs`](../../../Svc/Fatal/docs/sdd.md) | Send the FATAL event ID and serialized arguments | - |
| `run` | `sync input` | [`Svc.Sched`](../../../Svc/Sched/docs/sdd.md) | Rate group driven telemetry updates | - |
| `runInternal` | `internal` | - | Performs the `run` work on the component thread; at most one message queued (`hook` overflow behavior) | - |
| `pingIn` | `async input` | [`Svc.Ping`](../../../Svc/Ping/docs/sdd.md) | Ping input from health checker | - |
| `pingOut` | `output` | [`Svc.Ping`](../../../Svc/Ping/docs/sdd.md) | Ping response to health checker | - |
| `Tlm` | `telemetry` | [`Fw.Tlm`](../../../Fw/Tlm/docs/sdd.md) | Send telemetry channels | - |
| `loqQueue` | `internal` | - | Pass accepted events to the component thread (`drop` overflow behavior) | AL-001 |
| `CmdDisp` | `command recv` | `Fw.Cmd` | Receive commands | AL-002, AL-003 |
| `CmdReg` | `command reg` | `Fw.CmdReg` | Register commands | - |
| `CmdStatus` | `command resp` | `Fw.CmdResponse` | Send command responses | AL-002, AL-003 |
| `Log` | `event` | `Fw.Log` | Emit the component's own events | - |
| `LogText` | `text event` | `Fw.LogText` | Emit the component's own text events | - |
| `Time` | `time get` | `Fw.Time` | Get time for events and telemetry | - |

### 3.3. State

`Svc::EventManager` has no state machines, but stores the state of the event severity and event ID filters.

### 3.4. Configuration and Setup

The severity filter defaults and the size of the event ID filter are the constants in [`EventManagerCfg.hpp`](../../../default/config/EventManagerCfg.hpp):

```c++

enum {
    FILTER_WARNING_HI_DEFAULT = true,
    FILTER_WARNING_LO_DEFAULT = true,
    FILTER_COMMAND_DEFAULT = true,
    FILTER_ACTIVITY_HI_DEFAULT = true,
    FILTER_ACTIVITY_LO_DEFAULT = true,
    FILTER_DIAGNOSTIC_DEFAULT = false,
};

enum {
    //! Size of the event ID filter. Despite the name, this sizes
    //! Svc::EventManager's filtered *event* ID set (see m_filteredIDs); the
    //! name is kept for backwards compatibility with existing configurations.
    TELEM_ID_FILTER_SIZE = 25,
};

```

### 3.5. Port Handlers

#### Functional Description

The `Svc::EventManager` component provides an event logging function for the software. The framework autocoder allows
developers to specify a set of events in the component FPP.
(see [Events](../../../docs/user-manual/overview/04-cmd-evt-chn-prm.md). For these components, the
autocoder will add an `Fw::Log` output port to send events in serialized form. The EventManager receives these port
calls and provides commands to filter these events. The filtered events are sent to other components such as the ground
interface. 

Should a FATAL severity event arrive, it is announced using a FATAL out port allow the system to respond when a FATAL
event is seen.

##### Filtering

The `Svc::EventManager` `LogRecv` input port handler filters events to lessen the load on the downstream components. The
filters can be set by severity and ID. By default, the DIAGNOSTIC events are filtered out since the number of DIAGNOSTIC
events can be quite high.  All defaults can be globally configured in `config/EventManagerCfg.hpp`. Filters are
modified at runtime by the `SET_EVENT_FILTER` command.

The component also allows filtering events by event ID. There is a configuration parameter that sets the number of IDs
that can be filtered. This allows operators to mute a particular event that might be flooding the downstream components.
These filters are modified at runtime by the `SET_ID_FILTER` command.

FATAL events are never filtered, so they can be caught and broadcast to the system. Outgoing events are converted into
the F´ ground format and sent out using the `PktSend` port.

##### Fatal Announce

When `EventManager` receives a FATAL event, it announces it on exactly one port:

1. If `FatalAnnounceWithArgs` is connected, it calls that port with the event ID and its serialized arguments
   (`Fw::LogBuffer`), so the handler can record diagnostic details before taking action such as resetting the system.
2. Otherwise, if `FatalAnnounce` is connected, it calls that port with the event ID only.

`FatalAnnounce` is never called when `FatalAnnounceWithArgs` is connected.

##### Dropped Event Reporting

The `EventManager` component reports the number of events dropped due to internal queue overflow via the
`EventsDropped` telemetry channel. The channel is written by the `runInternal` internal port handler, which the `run` port
handler queues; `run` should be connected to a rate group for periodic updates. The channel uses update-on-change semantics.

Two other drops are not counted in `EventsDropped`: the `LogRecv` handler discards an event whose severity is not a
valid `Fw::LogSeverity` value, and the `loqQueue` internal port handler, which runs on the component thread after the
event was queued, discards an event whose arguments do not fit in the com buffer together with the packet header. Both
are discarded with a message on `Fw::Logger` only, since the severity and arguments may arrive from an external source
such as a hub.

### 3.6. Algorithms

`Svc::EventManager` has no significant algorithms.

## 4. Ground Interface

### 4.1. Commands

| Command | Kind | Description | Requirements |
|---|---|---|---|
| `SET_EVENT_FILTER` | sync | Set filter for reporting events. Events are not stored in component. | AL-002 |
| `SET_ID_FILTER` | async | Filter a particular ID | AL-003 |
| `DUMP_FILTER_STATE` | async | Dump the filter states via events | - |

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

| Channel | Description | Requirements |
|---|---|---|
| `EventsDropped` | Number of events dropped due to queue full | - |

### 4.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `SEVERITY_FILTER_STATE` | activity low | Dump severity filter state | - |
| `ID_FILTER_ENABLED` | activity high | Indicate ID is filtered | - |
| `ID_FILTER_LIST_FULL` | warning low | Attempted to add ID to full ID filter ID | - |
| `ID_FILTER_REMOVED` | activity high | Removed an ID from the filter | - |
| `ID_FILTER_NOT_FOUND` | warning low | ID not in filter | - |

## 5. Example Uses

### Scenarios

#### Receive Events

The `Svc::EventManager` component accepts events from other components.

**Sequence Diagram**
```mermaid
sequenceDiagram
    participant Comp as Component
    participant EM as EventManager
    participant Fatal as FATAL handler
    participant Gnd as Ground interface
    Comp ->> EM: LogRecv (id, timeTag, severity, args)
    Note over EM: apply severity filter, then ID filter
    EM ->> EM: loqQueue (id, timeTag, severity, args)
    opt severity is FATAL
        alt FatalAnnounceWithArgs is connected
            EM ->> Fatal: FatalAnnounceWithArgs (id, args)
        else FatalAnnounce is connected
            EM ->> Fatal: FatalAnnounce (id)
        end
    end
    EM -->> Comp: 
    Note over EM: component thread serializes the event packet
    EM ->> Gnd: PktSend (Fw.ComBuffer)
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
6/25/2015 | Design review edits
7/22/2015 | Design review actions
9/7/2015 | Unit Test updates 
10/28/2015 | Added FATAL announce port
12/1/2020 | Removed event buffers and post-filter
6/27/2026 | Added EventsDropped telemetry channel and rate group port
12/7/2026 | Added FatalAnnounceWithArgs port carrying the FATAL event arguments
12/17/2026 | Added AL-005 (fixed-size ID filter table) and AL-006 (lookup bounds)

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/EventManager/checks/index.html)
