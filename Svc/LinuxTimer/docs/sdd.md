# Svc::LinuxTimer

## 1. Introduction

`Svc::LinuxTimer` is a passive component.
The LinuxTimer component provides a periodic tick source for Linux and Darwin systems. It implements the [`Drv.Tick`](../../../Drv/Interfaces/Tick.fpp) interface, invoking its `CycleOut` output port at a fixed interval. It is typically connected to a [`Svc::RateGroupDriver`](../../RateGroupDriver/docs/sdd.md) to drive the rate groups of a deployment, serving the same role as a hardware timer interrupt does on embedded platforms.

## 2. Requirements

| Name | Description | Validation |
|---|---|---|
| SVC-LINUXTIMER-001 | The LinuxTimer component shall implement the Drv.Tick interface | inspection |
| SVC-LINUXTIMER-002 | The LinuxTimer component shall invoke its `CycleOut` port at a caller-specified fixed interval | unit test |
| SVC-LINUXTIMER-003 | The LinuxTimer component shall provide a timestamp of the tick with each `CycleOut` invocation | inspection |
| SVC-LINUXTIMER-004 | The LinuxTimer component shall stop ticking when `quit()` is called | unit test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

![Component Svc.LinuxTimer](img/LinuxTimer.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `CycleOut` | `output` | `Svc.Cycle` | Periodic tick output; meant to be connected to a rate group driver | SVC-LINUXTIMER-001, SVC-LINUXTIMER-002, SVC-LINUXTIMER-003 |

The component has no commands, events, telemetry, or parameters.

### 3.3. State

State is held in the member variables declared in [`LinuxTimer.hpp`](../LinuxTimer.hpp).

### 3.4. Configuration and Setup

The LinuxTimer is a passive component with no thread of its own. The caller's thread — typically the deployment's main thread after topology startup — is donated to the timer by calling `startTimer()`, which blocks in the timer loop until `quit()` is called from another thread.

The setup behavior traces to the requirements as follows:

| Setup item | Behavior | Requirements |
|---|---|---|
| `quit()` | Ends the timer loop; no further ticks | SVC-LINUXTIMER-004 |

### 3.5. Port Handlers

The Ports table states what each handler does.

### 3.6. Implementations

Two implementations are provided; the build selects one based on the target platform (see `CMakeLists.txt`):

* **timerfd (Linux)** — `LinuxTimerFd.cpp` creates a `timerfd` on `CLOCK_MONOTONIC` set to the requested interval and blocks on `read()` for each expiration. This provides drift-free periodic ticks, since the kernel maintains the expiration schedule.
* **Task delay (Darwin)** — `LinuxTimerTaskDelay.cpp` sleeps for the interval between ticks using a task delay. This is subject to accumulated drift and is intended for development hosts without `timerfd` support.

On each tick, the implementation captures a raw timestamp (`Os::RawTime`) and invokes `CycleOut`. The loop checks the mutex-protected quit flag each iteration and returns when it is set.

In the timerfd implementation, a `read()` interrupted by a signal (`EINTR`) consumes no expiration and does not invoke `CycleOut`; the quit flag is still checked, so a signal delivered to the timer thread after `quit()` ends the loop without waiting for the next expiration.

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

### Usage

1. **Instantiate** the component in the topology and connect `CycleOut` to the rate group driver's cycle input.
2. **Start the timer** from deployment startup code, donating the calling thread: `linuxTimer.startTimer(Fw::TimeInterval(0, 100000))` for a 100 ms (10 Hz) tick. This call blocks.
3. **Shut down** by calling `linuxTimer.quit()` from an exit handler; `startTimer` then returns and the deployment can tear down.

```mermaid
sequenceDiagram
    participant Main as Deployment thread
    participant Timer as LinuxTimer
    participant Rg as Rate group driver
    participant Exit as Exit handler
    Main->>Timer: startTimer(interval)
    loop each interval until quit
        Timer->>Rg: CycleOut
    end
    Exit->>Timer: quit()
    Timer-->>Main: startTimer returns
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| None | None |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

## Change Log

| Date | Description |
|---|---|
| 2026-08-10 | Initial SDD |
| 2026-12-04 | Interrupted timerfd read no longer emits a tick |

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/LinuxTimer/checks/index.html)
