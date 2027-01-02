# PassiveRateGroup Component

## 1. Introduction

`Svc::PassiveRateGroup` is an passive component that drives a set of components connected to `Svc::Sched` output ports. It contains an synchronous input `Svc::Cycle` port that drives all the operations.  The component invokes each output port in order, passing an argument specified in the supplied context list. It tracks execution time of the cycle.

## 2. Requirements

The requirements for `Svc::PassiveRateGroup` are as follows:

Requirement | Description | Verification Method
----------- | ----------- | -------------------
FPRIME-PRG-001 | The `Svc::PassiveRateGroup` component shall be passive and will be driven by an input synchronous port call | Inspection, Unit test
FPRIME-PRG-002 | The `Svc::PassiveRateGroup` component shall invoke its output ports in order, passing the value contained in a table based on port number | Unit Test
FPRIME-PRG-003 | The `Svc::PassiveRateGroup` component shall track the time required to execute the rate group and report it as telemetry | Unit Test
FPRIME-PRG-004 | The `Svc::PassiveRateGroup` component shall track per-port execution times and high water marks when configured | Unit Test
FPRIME-PRG-005 | The `Svc::PassiveRateGroup` component shall provide a command to clear statistics and high water marks | Unit Test
FPRIME-PRG-006 | The `Svc::PassiveRateGroup` component shall count cycle slips, where a slip is a `CycleIn` invocation that arrives while the previous cycle is still executing, and report the count as telemetry | Unit Test

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

The `Svc::PassiveRateGroup` component has the following component diagram:

![PassiveRateGroup Diagram](img/PassiveRateGroupBDD.png "PassiveRateGroup")

![Component Svc.PassiveRateGroup](img/PassiveRateGroup.svg)

### 3.2. Ports

The `Svc::PassiveRateGroup` component uses the following port types:

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `CycleIn` | `sync input` | `Cycle` | Receive a call to run one cycle of the rate group | FPRIME-PRG-001, FPRIME-PRG-006 |
| `RateGroupMemberOut` | `output [PassiveRateGroupOutputPorts]` | [`Sched`](../../Sched/docs/sdd.md) | Rate group ports | FPRIME-PRG-002 |
| `CmdDisp` | `command recv` | `Fw.Cmd` | Command receive port | FPRIME-PRG-005 |
| `CmdStatus` | `command resp` | `Fw.CmdResponse` | Command response port | FPRIME-PRG-005 |
| `CmdReg` | `command reg` | `Fw.CmdReg` | Command registration port | - |
| `Tlm` | `telemetry` | `Fw.Tlm` | Telemetry port | FPRIME-PRG-003, FPRIME-PRG-004, FPRIME-PRG-006 |
| `Time` | `time get` | `Fw.Time` | Time get port | - |

### 3.3. State

`Svc::PassiveRateGroup` has no state machines.

### 3.4. Configuration and Setup

The component must be configured via `configure()` with:
- A context array of U32 values (one per output port) passed to each rate group member
- An optional `Os::RawTimeSource` specifying which hardware timer to use for execution time measurements (defaults to `Os::RAWTIME_DEFAULT`)

`configure()` also writes the initial values of the `MaxCycleTime`, `CycleTime`, `CycleCount`, `CycleSlips` and (when enabled) `PortCycleTimeHWM` channels so that they are available before the first cycle runs. The telemetry and time ports must be connected before calling `configure()` for these writes to be delivered.

### 3.5. Port Handlers

The `Svc::PassiveRateGroup` component has one input port that is used to drive all of the processing.  The component calls the output ports in order, passing the context from the context list as the port argument.

The component tracks execution time statistics:
- Overall rate group cycle time (current and maximum)
- Per-port execution times and high water marks (when PassiveRateGroupCfg::PortCycleTime is enabled)
- Total cycle count
- Total cycle slips: a `CycleIn` invocation that arrives while the previous cycle is still executing (for example from an ISR or a second thread). The slipped cycle still runs; it is only counted.

These statistics can be cleared via the `CLEAR_STATISTICS` sync command, which resets the maximum cycle time and per-port high water marks to zero (the running cycle count is not cleared). All statistics are protected by lock-free atomic operations, making them ISR-safe and eliminating mutex overhead. The maximum cycle time and each per-port high water mark are raised with a compare-exchange that is retried at most 8 times (`MAX_UPDATE_ATTEMPTS`); an attempt fails only when another context changed the stored value in between. If all 8 attempts fail, the stored maximum or high water mark is not updated in that cycle, so it can read lower than the longest observed time until a later cycle exceeds it.

**IMPORTANT - RawTimeSource Limitation**: The `RawTimeSource` parameter in `configure()` only affects the *end* timestamp of each cycle. The *start* timestamp (`cycleStart`) comes from the cycle driver (e.g., `RateGroupDriver`, `LinuxTimer`), which constructs its `Os::RawTime` with `RAWTIME_DEFAULT`. If you configure a source different from the cycle driver's, `Os::RawTime` rejects the interval (the POSIX implementation returns `INVALID_PARAMS`) and the cycle time is reported as zero. **This feature is only correct when using `RAWTIME_DEFAULT` (the default), or when the cycle driver uses the same non-default source.** To change the clock used deployment-wide, override `config/Os/RawTimeSource.hpp` and set `RAWTIME_DEFAULT` (e.g. to `CLOCK_MONOTONIC`) rather than passing a non-default source here.

### 3.6. Algorithms

`Svc::PassiveRateGroup` has no significant algorithms.

## 4. Ground Interface

### 4.1. Commands

The `Svc::PassiveRateGroup` component supports the following commands:

| Command | Description | Requirements |
|---|---|---|
| `CLEAR_STATISTICS` | Clears port cycle time high water marks and maximum cycle time. Does NOT reset cycle count, which is a running total. Uses lock-free atomic operations for ISR-safe execution. | FPRIME-PRG-005 |

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

The `Svc::PassiveRateGroup` component provides the following telemetry channels:

| Channel | Type | Description | Requirements |
|---|---|---|---|
| `MaxCycleTime` | U32 | Maximum execution time of rate group cycle (microseconds). Cleared by CLEAR_STATISTICS command. Updated only when maximum increases (update on change). | FPRIME-PRG-003 |
| `CycleTime` | U32 | Execution time of current cycle (microseconds). Sent every cycle. | FPRIME-PRG-003 |
| `CycleCount` | U32 | Running total count of cycles executed. NOT cleared by CLEAR_STATISTICS command. Sent every cycle. | - |
| `CycleSlips` | U32 | Running total count of cycle slips. NOT cleared by CLEAR_STATISTICS command. Updated only when the count changes (update on change). | FPRIME-PRG-006 |
| `PortCycleTime` | U32[PassiveRateGroupOutputPorts] | Execution time for each port in the most recent cycle (microseconds). Sent every cycle (only when PassiveRateGroupCfg::PortCycleTime is enabled). | FPRIME-PRG-004 |
| `PortCycleTimeHWM` | U32[PassiveRateGroupOutputPorts] | High water mark for each port execution time (microseconds). Cleared by CLEAR_STATISTICS command. Updated only when any high water mark increases (update on change). Only available when PassiveRateGroupCfg::PortCycleTime is enabled. | FPRIME-PRG-004 |

### 4.4. Events

This component has no events.

## 5. Example Uses

### Rate Group Port Call

As described in the Functional Description section, the `Svc::PassiveRateGroup` component accepts calls to the CycleIn and invokes the RateGroupMemberOut ports:

**Sequence Diagram**
```mermaid
sequenceDiagram
    participant RateGroupDriver
    participant PassiveRateGroup
    participant Callee
    RateGroupDriver ->> PassiveRateGroup: CycleIn
    loop for each callee
        PassiveRateGroup ->> Callee: RateGroupMemberOut[N]
        Callee -->> PassiveRateGroup: 
    end
    PassiveRateGroup -->> RateGroupDriver: 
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
2/9/2017 | First Draft
8/8/2026 | Updated to document CLEAR_STATISTICS command, telemetry channels, and standard ports. Added lock-free atomic operations for all statistics (m_maxTime and per-port HWMs) to provide ISR-safe, race-free concurrent access without mutex overhead.
11/23/2026 | Added the `CycleSlips` telemetry channel counting cycles started while the previous cycle was still executing.
12/11/2026 | Bounded the maximum-time and high-water-mark compare-exchange retries at 8 attempts; under sustained contention an update can be skipped for that cycle.

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/PassiveRateGroup/checks/index.html)
