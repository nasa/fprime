# Svc::RateGroupDriver Component

## 1. Introduction

`Svc::RateGroupDriver` is a passive component. The RateGroupDriver Component is used to take a single system tick and distribute it to multiple rate groups in a system. 
It takes the input `Svc::Cycle` port, then divides down the tick rate based on dividers configured via `configure()`. 
Typically, the output ports would be connected to the asynchronous inputs of an `ActiveRateGroup`.

## 2. Requirements

The requirements for RateGroupDriver are as follows:

Requirement | Description | Verification Method
----------- | ----------- | -------------------
RGD-001 | The 'Svc::RateGroupDriver' component shall divide a primary system tick into the needed rate groups | Unit Test
RGD-002 | The 'Svc::RateGroupDriver' component shall be able to run in ISR context | Inspection
RGD-003 | The component shall count one tick per `CycleIn` call, from 0 at construction, wrapping at the least common multiple of the non-zero divisors. | Unit Test
RGD-004 | The component shall call each connected `CycleOut` port on ticks where the tick modulo its `divisor` equals its `offsetTicks`. | Unit Test
RGD-005 | The component shall never call a `CycleOut` port whose `divisor` is 0. | Inspection
RGD-006 | `configure` shall assert on a non-zero `offsetTicks` that is not less than its `divisor`. | Inspection
RGD-007 | The component shall assert on a `CycleIn` call made before `configure`. | Inspection
RGD-008 | The component shall pass the `CycleIn` `cycleStart` value unchanged on each `CycleOut` call. | Inspection

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

The Svc::RateGroupDriver component has the following component diagram:

![RateGroupDriver Diagram](img/RateGroupDriverBDD.jpg "RateGroupDriver")

![Component Svc.RateGroupDriver](img/RateGroupDriver.svg)

### 3.2. Ports

The Svc::RateGroupDriver component uses the following port types:

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `CycleIn` | `sync input` | [`Cycle`](../../Sched/docs/sdd.md) | Receive the system tick | RGD-001, RGD-003, RGD-007 |
| `CycleOut` | `output [RateGroupDriverRateGroupPorts]` | [`Cycle`](../../Sched/docs/sdd.md) | Used to drive rate groups | RGD-001, RGD-004, RGD-005, RGD-008 |

`CycleOut` is an array of `RateGroupDriverRateGroupPorts` ports.

### 3.3. State

RateGroupDriver has no state machines.

### 3.4. Configuration and Setup

The `configure()` function is passed a divider set that specifies the divisors and offsets for each output port. This should be called after the constructor but before any port calls are made. The contents of the structure are copied during the call, so the array can be a temporary variable.

```
    RateGroupDriver::configure(const DividerSet& dividerSet);
```    

The setup behavior traces to the requirements as follows:

| Setup item | Behavior | Requirements |
|---|---|---|
| `configure()` `dividersSet` | Asserts on a divider whose non-zero `offsetTicks` is not less than its `divisor` | RGD-006 |

### 3.5. Port Handlers

The Svc::RateGroupDriver component has one input port that receives a system tick. 

`DividerSet` holds one `Divider{divisor, offsetTicks}` entry per `CycleOut` port, indexed by output port number. The divider contract is:

* The component keeps a tick counter that starts at zero and increments on every `CycleIn` call.
* Output port `n` is called on a tick when `ticks % dividers[n].divisor == dividers[n].offsetTicks`, so the input rate is divided down by `divisor` and the output is shifted by `offsetTicks` ticks. Different offsets let rate groups with the same divisor run on different ticks.
* A `divisor` of `0` disables the output port; it is never called. This is the default for an entry that is not set.
* The `offsetTicks` must be `0` or less than the `divisor`; `configure()` asserts otherwise because such a port would never be called.
* The tick counter rolls over at the least common multiple (LCM) of all non-zero divisors, so every port keeps its cadence across the rollover. `configure()` asserts if this value would overflow.

The implementation will be ISR compliant (RGD-002) by avoiding the following:

* Floating point calculations
* Taking mutexes
* Calling libraries with unknown side effects
* Long implementation

For instance,

`CycleIn` Rate | `dividers[0]` | `CycleOut[0]` | `dividers[1]` | `CycleOut[1]` | `dividers[2]` | `CycleOut[2]`
-------------- | ------------- | ------------- | ------------- | ------------- | ------------- | -------------
1Hz | {1, 0} | 1Hz (every tick) | {2, 0} | 0.5Hz (ticks 0, 2, 4, ...) | {2, 1} | 0.5Hz (ticks 1, 3, 5, ...)

### 3.6. Algorithms

RateGroupDriver uses the least common multiple algorithm (from `Utils::Algorithms`) to compute the rollover of non-zero dividers during `configure()`.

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

### System Tick Port Call

As described in the Functional Description section, the RateGroupDriver component accepts calls to `CycleIn` and divides them down to the `CycleOut` ports:

![System Tick Port Call](img/RateGroupDriverPortCallSequence.jpg) 

The following sequence diagram shows the same scenario with the port names of the model, where the tick source is any component with a `Svc.Cycle` output port and the rate groups are typically `Svc.ActiveRateGroup` instances:

```mermaid
sequenceDiagram
    participant T as Tick source
    participant D as Svc.RateGroupDriver
    participant R as Svc.ActiveRateGroup
    T->>D: CycleIn
    loop each connected CycleOut port n with a non-zero divisor
        opt ticks % divisor of n equals offset of n
            D->>R: CycleOut[n]
        end
    end
    Note over D: ticks = (ticks + 1) % rollover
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
6/19/2015 | Design review edits
7/22/2015 | Design review actions
9/2/2015| Unit test updates
2026-09-24 | Updated rollover computation to use least common multiple (LCM) rather than product to prevent integer overflow (#5987)

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/RateGroupDriver/checks/index.html)
