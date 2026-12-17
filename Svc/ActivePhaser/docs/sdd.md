# Svc::ActivePhaser

## 1. Introduction

`Svc::ActivePhaser` is an active component that drives a set of components connected to `Svc::Sched` output ports.
It periodically schedules port calls by dividing each periodic cycle into ticks and mapping each port call to a window of ticks.
Port calls are invoked in the order of their registrations during phaser configuration.

In the example below, a phaser cycle consists of 10 ticks.
Port call A (with a length of 2) is set to start at tick 0,
port call B (with a length of 3) to start at tick 2,
and port call C (with a length of 1) to start at tick 6 & 8.
The schedule repeats every 10 ticks.

![Phaser Cycle](./img/phaser_cycle.svg)

If a port call is specified a length, this component checks
if the call overruns its specified length at runtime.

## 2. Requirements

The requirements for `Svc::ActivePhaser` are as follows:

Requirement | Description | Verification Method
----------- | ----------- | -------------------
AP-001 | The `Svc::ActivePhaser` component shall be active and will be woken up by an input asynchronous port call | Inspection, Unit test
AP-002 | The `Svc::ActivePhaser` component shall invoke its output ports in the order of port call registrations | Unit Test
AP-003 | The `Svc::ActivePhaser` component shall report a `MissedDeadline` warning event when a port call overruns its specified length  | Unit Test
AP-004 | The component shall count one tick per `CycleIn` call, whatever the `cycleStart` value. | Unit Test
AP-005 | `register_phased` shall assert unless `length` and `start` plus `length` are within the cycle ticks. | Inspection
AP-006 | `register_phased` shall assert unless `start` is after the previous start and not before its end. | Inspection
AP-007 | `register_phased` shall replace a `DONT_CARE` `start` with the previous registration's end, or 0 if none. | Unit Test
AP-008 | The component shall call `PhaserMemberOut` no earlier than the registered `start` tick of each cycle. | Unit Test
AP-009 | The component shall pass the registration's index among its port's registrations as `context` when `userContext` is `DONT_CARE`. | Unit Test
AP-010 | The component shall otherwise pass as `context` the cycle count modulo the quotient of `userContext` by the cycle ticks. | Unit Test
AP-011 | `MissedDeadline` shall report the port, registered start, registered length and overrun in ticks. | Unit Test
AP-012 | `register_phased` shall assert unless `userContext` exceeds the cycle ticks. | Inspection

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

The `Svc::ActivePhaser` component has the following component diagram:

![ActivePhaser Diagram](img/phaser.svg "ActivePhaser")

![Component Svc.ActivePhaser](img/ActivePhaser.svg)

### 3.2. Ports

The `Svc::ActivePhaser` component uses the following port types:

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `CycleIn` | `async input` | [`Svc.Cycle`](../../Sched/docs/sdd.md) | Receive a call to run one cycle of the phaser. Scheduling input port for executing a phaser cycle | AP-001, AP-004 |
| `PhaserMemberOut` | `output [ActiveRateGroupOutputPorts]` | [`Sched`](../../Sched/docs/sdd.md) | Phaser ports. Output ports for invoking downstream components | AP-002, AP-008, AP-009, AP-010, AP-012 |
| `Tick` | `internal` | - | Run the phaser on the component thread; asynchronous (`drop` on overflow) | AP-001 |
| `timeCaller` | `time get` | `Fw.Time` | Get time for event time tags | - |
| `logTextOut` | `text event` | `Fw.LogText` | Emit text events. Text event port for logging messages | - |
| `logOut` | `event` | `Fw.Log` | Emit events. Event port for binary logs | AP-003, AP-011 |
| `tlmOut` | `telemetry` | `Fw.Tlm` | Write telemetry channels (none defined). Port for sending telemetry channels to downlink | - |

`PhaserMemberOut` is an array of `ActiveRateGroupOutputPorts` ports.

### 3.3. State

State is held in the member variables declared in [`ActivePhaser.hpp`](../ActivePhaser.hpp).

### 3.4. Configuration and Setup

The cycle length is set with the setup function `configure` and each port call is registered with `register_phased`:

```c++
void configure(U32 cycle_ticks);
void register_phased(FwIndexType port, U32 length, U32 start = DONT_CARE, U32 userContext = DONT_CARE);
```

The setup behavior traces to the requirements as follows:

| Setup item | Behavior | Requirements |
|---|---|---|
| `init()` `queueDepth` | Asserts unless it is 1, so late cycles are dropped and not queued | - |
| `configure()` `cycle_ticks` | Asserts if 0 | - |
| `register_phased()` `port` | Asserts unless it is a connected `PhaserMemberOut` port | - |
| `register_phased()` call count | Asserts on more than `MAX_CHILDREN` (100) registrations | - |
| `register_phased()` `userContext` | Asserts if the product of the registered context divisors would overflow `U32` | - |
| `register_phased()` `length`, `start` | Asserts unless both lie within the cycle | AP-005 |
| `register_phased()` `start` | Asserts unless it follows the previous registration | AP-006 |
| `register_phased()` `start = DONT_CARE` | Replaced by the previous registration's end, or 0 | AP-007 |

### 3.5. Port Handlers

The Ports table states what each handler does.

### 3.6. Dropped Cycles

`CycleIn` and the internal `Tick` port are declared `drop`, so a cycle arriving while the queue is
full is discarded. This is intended behavior and is reported by no event or telemetry channel:
unlike [`Svc::ActiveRateGroup`](../../ActiveRateGroup/docs/sdd.md), which emits
`RateGroupCycleSlip` and counts slips in `RgCycleSlips`, `ActivePhaser` is silent. A dropped cycle
leaves the phase base permanently lagged by that cycle, and `MissedDeadline` does not observe it,
since it measures overrun within a cycle that did execute. Operators should not read the absence of
events from this component as evidence that no cycle was dropped.

## 4. Ground Interface

### 4.1. Commands

This component has no commands.

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

This component has no telemetry.

### 4.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `MissedDeadline` | warning high | Emitted when a port call overruns its specified length | AP-003, AP-011 |

## 5. Example Uses

The following sequence diagram shows one tick of the phaser, where the tick source is any component with a `Svc.Cycle` output port and each member is a component with a `Svc.Sched` input port:

```mermaid
sequenceDiagram
    participant T as Tick source
    participant P as Svc.ActivePhaser
    participant M as PhaserMemberOut member
    participant E as Svc.EventManager
    T->>P: CycleIn
    Note over P: m_ticks += 1
    P->>P: Tick (internal port, queued)
    Note over P: Tick handler runs on the component thread
    Note over P: finishChild closes the started port call, if any
    opt port call overran its registered length
        P->>E: logOut (MissedDeadline)
    end
    opt no overrun and next port call start tick reached
        Note over P: startChild marks the port call started
        P->>M: PhaserMemberOut[port]
    end
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| None | None |

## 7. Tests

To see unit test coverage run fprime-util check --coverage

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/ActivePhaser/checks/index.html)
