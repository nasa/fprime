# Svc::ActiveRateGroup Component

## 1. Introduction

`Svc::ActiveRateGroup` is an active component that drives a set of components connected to `Svc::Sched` output ports. 
It contains an asynchronous input `Svc::Cycle` port. This port sends a message which wakes the component task. 
The task invokes each output port in order, passing an argument indicating the order. It tracks execution time and detects overruns.

## 2. Requirements

The requirements for `Svc::ActiveRateGroup` are as follows:

Requirement | Description | Verification Method
----------- | ----------- | -------------------
ARG-001 | The `Svc::ActiveRateGroup` component shall be active and will be woken up by an input asynchronous port call | Inspection, Unit test
ARG-002 | The `Svc::ActiveRateGroup` component shall invoke its output ports in order, passing the value contained in a table based on port number | Unit Test
ARG-003 | The `Svc::ActiveRateGroup` component shall track the time required to execute the rate group and report it as telemetry | Unit Test
ARG-004 | The `Svc::ActiveRateGroup` component shall report a warning event when a rate group cycle is started before previous is completed, throttled by an overrun counter: a cycle slip reports the event and increments the counter only while the counter is below `ACTIVE_RATE_GROUP_OVERRUN_THROTTLE` (default 5), and a cycle without a slip decrements the counter by one down to zero | Unit Test
ARG-005 | The `Svc::ActiveRateGroup` component shall report as telemetry the maximum time between the starts of consecutive rate group cycles | Unit Test
ARG-006 | The `Svc::ActiveRateGroup` component shall report as telemetry the number of messages waiting in its queue at the end of a rate group cycle when that number is greater than zero, and once as zero when it returns to zero | Unit Test
ARG-007 | The `Svc::ActiveRateGroup` component shall report as telemetry the number of messages dropped from its full queue when that number is greater than zero | Unit Test

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

The `Svc::ActiveRateGroup` component has the following component diagram:

![ActiveRateGroup Diagram](img/ActiveRateGroupBDD.jpg "ActiveRateGroup")

![Component Svc.ActiveRateGroup](img/ActiveRateGroup.svg)

### 3.2. Ports

The `Svc::ActiveRateGroup` component uses the following port types:

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `CycleIn` | `async input` | [`Svc.Cycle`](../../Sched/docs/sdd.md) | Receive a call to run one cycle of the rate group | ARG-001 |
| `RateGroupMemberOut` | `output [ActiveRateGroupOutputPorts]` | [`Sched`](../../Sched/docs/sdd.md) | Rate group ports | ARG-002 |
| `PingIn` | `async input` | [`Ping`](../../Ping/docs/sdd.md) | Receive health ping | - |
| `PingOut` | `output` | [`Ping`](../../Ping/docs/sdd.md) | Return health ping | - |
| `Log` | `event` | [`Fw.Log`](../../../Fw/Log/docs/sdd.md) | Emit events | ARG-004 |
| `LogText` | `text event` | [`Fw.LogText`](../../../Fw/Log/docs/sdd.md) | Emit text events | - |
| `Time` | `time get` | [`Fw.Time`](../../../Fw/Time/docs/sdd.md) | Get time for event and telemetry timestamps | - |
| `Tlm` | `telemetry` | [`Fw.Tlm`](../../../Fw/Tlm/docs/sdd.md) | Emit telemetry channels | ARG-003, ARG-005, ARG-006, ARG-007 |

### 3.3. State

`Svc::ActiveRateGroup` has no state machines.

### 3.4. Configuration and Setup

The context values are passed to the `configure` function, which must be called before the first `CycleIn` call (the handler asserts otherwise):

```cpp
using ContextArray = Fw::Array<U32, CONNECTION_COUNT_MAX>;
void configure(const ContextArray& contexts);
```

`ContextArray` holds one context value per `RateGroupMemberOut` port, indexed by port number; `configure` copies all of them. A context value can be used by a component to discriminate between more than one call in the rate group.

The overload `configure(const U32 contexts[], FwIndexType numContexts)` is deprecated; it asserts that `numContexts` equals the number of `RateGroupMemberOut` ports and forwards to the function above.

The compile-time configuration constant in `ActiveRateGroupCfg.hpp` sets the overrun throttle:

```cpp
ACTIVE_RATE_GROUP_OVERRUN_THROTTLE = 5,  // Number of overruns allowed before the overrun event is throttled
```

### 3.5. Port Handlers

The `Svc::ActiveRateGroup` component has one input port that is called to wake up the task to execute one cycle.  

The task of the component calls the output ports in order, passing the context from the context list as the port argument. 

The component sets a flag when the cycle port is invoked. The flag is atomic because it is set on the thread of the cycle 
port caller and cleared and checked on the component thread. At the beginning of the rate group execution, the component clears 
the flag. 
If it detects that it has been set again at the end of the rate group cycle, it will declare a cycle slip, increase
the cycle slip count and report it on `RgCycleSlips`.

The `RateGroupCycleSlip` event is throttled by an overrun counter. A cycle slip emits the event and increments the counter
only while the counter is below `ACTIVE_RATE_GROUP_OVERRUN_THROTTLE`; a cycle without a slip decrements the counter by one
down to zero. Once the counter reaches the limit, further slips are counted in `RgCycleSlips` but emit no event until
cycles without a slip have lowered the counter.

Three more channels help diagnose slips. All are written by the cycle handler on the component thread:

- `RgMaxCycleInterval` is the largest time between the start times (the `Os::RawTime` the cycle driver passes to `CycleIn`)
  of two consecutively executed cycles. It is written when a new maximum is seen, from the second cycle on. A value near
  a multiple of the rate group period means a cycle was lost before it reached the handler.
- `RgQueuedMessages` is the number of messages left in the component queue at the end of a cycle. It is written on every
  cycle that ends with a nonzero count, and once as zero on the first cycle that ends with an empty queue after that, so
  the channel does not keep showing a backlog that has cleared.
- `RgDroppedMessages` is the number of messages discarded because the queue was full. It is written only when nonzero and
  only when it changes.

`CycleIn` and `PingIn` share the component queue, so `RgQueuedMessages` and `RgDroppedMessages` count cycles and pings
together: a ping that arrives while a cycle is running is reported as one queued message without a cycle slip, and a
dropped message may be a ping. Both counts and the cycle interval saturate at the maximum value of `U32`; for
`RgMaxCycleInterval` that is about 71.6 minutes, after which the channel stays at that value.

### 3.6. Algorithms

`Svc::ActiveRateGroup` has no significant algorithms.

## 4. Ground Interface

### 4.1. Commands

This component has no commands.

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

| Channel | Description | Requirements |
|---|---|---|
| `RgMaxTime` | Max execution time rate group | ARG-003 |
| `RgCycleSlips` | Cycle slips for rate group | - |
| `RgMaxCycleInterval` | Max time between the starts of consecutive cycles in microseconds | ARG-005 |
| `RgQueuedMessages` | Messages (cycles and pings) waiting in the queue at the end of a cycle, reported when nonzero and once as zero when the backlog clears | ARG-006 |
| `RgDroppedMessages` | Messages (cycles and pings) dropped because the queue was full, reported when nonzero | ARG-007 |

### 4.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `RateGroupStarted` | diagnostic | Informational event that rate group has started | - |
| `RateGroupCycleSlip` | warning high | Warning event that rate group has had a cycle slip | ARG-004 |
| `RateGroupTimeGetError` | warning high | Warning event that reading the cycle end time failed | - |

## 5. Example Uses

### Rate Group Port Call

As described in the Functional Description section, the `Svc::ActiveRateGroup` component accepts calls to the CycleIn and invokes the RateGroupMemberOut ports:

```mermaid
sequenceDiagram
    Caller->>ActiveRateGroup: 1. CycleIn
    activate Caller
    activate ActiveRateGroup
    deactivate  ActiveRateGroup 
    loop for each output port
        ActiveRateGroup->>Callee: 2. RateGroupMemberOut[N]
        activate Callee
        activate  ActiveRateGroup
        deactivate  Callee 
        deactivate  ActiveRateGroup 
    end
    deactivate  Caller 
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| None | None |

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
6/22/2015 | Design review edits
7/22/2015 | Design review actions
8/10/2015 | Updated to cycle input port 
8/31/2015 | Unit test review updates
10/29/2026 | Cycle-started flag made atomic (nasa/fprime#6040 items 1 and 3)
12/31/2026 | Added cycle interval, queued message and dropped message channels (nasa/fprime#6031)

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/ActiveRateGroup/checks/index.html)
