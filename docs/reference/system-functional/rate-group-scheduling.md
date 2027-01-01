
# Rate Group Scheduling Functionality

## References

- [F Prime RateGroupDriver SDD](https://github.com/nasa/fprime/blob/devel/Svc/RateGroupDriver/docs/sdd.md)
- [F Prime ActiveRateGroup SDD](https://github.com/nasa/fprime/blob/devel/Svc/ActiveRateGroup/docs/sdd.md)
- [F Prime PassiveRateGroup SDD](https://github.com/nasa/fprime/blob/devel/Svc/PassiveRateGroup/docs/sdd.md)
- [F Prime ActivePhaser SDD](https://github.com/nasa/fprime/blob/devel/Svc/ActivePhaser/docs/sdd.md)
- [F Prime Rate Group Design Pattern](https://github.com/nasa/fprime/blob/devel/docs/user-manual/design-patterns/rate-group.md)

## Overview

Rate group scheduling provides periodic execution of components at defined rates. A system clock source generates a primary tick, which is divided down to drive multiple rate groups at different frequencies. Each rate group invokes a set of components in a defined order. This is the fundamental execution pattern for cyclic processing in F Prime — telemetry collection, sensor reading, control loops, and other periodic tasks are all driven through rate groups.

The capability is provided by a chain of collaborating components: a cycle source generates the primary tick, a rate group driver divides it into sub-rates, and rate group components dispatch calls to their member components.

### Clock Division

The Rate Group Driver receives a primary system tick and divides it to produce outputs at different rates. For example, a 1 Hz tick can be divided to produce 1 Hz, 0.5 Hz, and 0.25 Hz outputs. The division ratios are specified at construction time. The Rate Group Driver is a passive component that runs in the caller's thread context.

Each output of the Rate Group Driver is typically connected to the input of a rate group component.

### Rate Group Execution

Rate groups invoke their member components in sequence, passing a context value that indicates the call order. Three variants are available:

- **Active Rate Group** — Has its own thread. The input cycle port is asynchronous, placing a message on the queue that wakes the component's thread. The thread then invokes all member output ports in order. This decouples the rate group execution from the clock source.
- **Passive Rate Group** — Executes in the caller's thread. The input cycle port is synchronous, so member components are invoked directly in the context of whoever called the rate group. This is suitable for lightweight processing where the overhead of a separate thread is unnecessary.
- **Active Phaser** — Provides phased scheduling where each cycle is divided into time windows, and individual port calls are assigned to specific windows. See the Phased Scheduling section below.

Both the Active and Passive Rate Groups track the time required to complete each cycle and report it as telemetry.

### Phased Scheduling

The Active Phaser provides a more sophisticated scheduling model where each cycle is divided into a configurable number of ticks, and individual port calls are mapped to specific windows of ticks within the cycle. This allows for precise control over when within a cycle each component is invoked, enabling phased scheduling where different components run at different points in time to spread processing load. The phaser checks for overruns if a port call exceeds its specified time window.

### Overrun Detection

The Active Rate Group detects overruns (also called slips) — when a new cycle begins before the previous cycle has completed. When an overrun is detected, a warning event is issued. This indicates that the system is not meeting its timing requirements and may need attention (either the rate is too fast or the member components are taking too long).

### Configuration

- The number of rate group member output ports is configurable at compile time.
- The division ratios for the Rate Group Driver are specified at construction.
- Context values passed to member components are specified via a configuration table.
- The Active Phaser's tick count and per-port timing windows are configured at setup time.
- **PassiveRateGroup**: The `configure()` method accepts an optional `Os::RawTimeSource` parameter to select the timer source for cycle time measurements. This allows choosing between different platform clocks (e.g., `RAWTIME_MONOTONIC`, `RAWTIME_BOOTTIME` on POSIX). If not specified, defaults to `Os::RAWTIME_DEFAULT`.
  - **Limitation**: Only the cycle *end* timestamp uses the configured source. The cycle *start* timestamp comes from the cycle driver (typically `RAWTIME_DEFAULT`). When the sources differ, `Os::RawTime` rejects the interval and the cycle time is reported as zero. To change the clock for all rate groups and cycle drivers at once, override `config/Os/RawTimeSource.hpp` and set `RAWTIME_DEFAULT` (see [Configuring F´](../../user-manual/framework/configuring-fprime.md#osal-configuration)).

### Telemetry

Rate groups report the maximum execution time observed for their cycle, allowing operators to monitor timing margins.

**ActiveRateGroup** also reports channels that help diagnose slips:
- `RgCycleSlips` — Number of cycle slips (update on change)
- `RgMaxCycleInterval` — Maximum time between the starts of consecutive cycles; a value near a multiple of the period means a cycle was lost before it reached the rate group (update on change)
- `RgQueuedMessages` — Messages (cycles and health pings) left in the queue at the end of a cycle (sent when nonzero, and once as zero when the backlog clears)
- `RgDroppedMessages` — Messages (cycles and health pings) dropped because the queue was full (sent only when nonzero, update on change)

**PassiveRateGroup** provides detailed per-port telemetry:
- `MaxCycleTime` — Overall maximum execution time for a complete rate group cycle (update on change)
- `CycleTime` — Execution time of the most recent cycle (sent every cycle)
- `CycleCount` — Total number of cycles executed (sent every cycle)
- `PortCycleTime` — Array of execution times for each member port in the most recent cycle (sent every cycle)
- `PortCycleTimeHWM` — Array of high water marks (maximum observed execution times) for each member port (update on change)

The `PortCycleTime` telemetry is sent every cycle to provide a complete timing snapshot of each cycle's execution. The `PortCycleTimeHWM` telemetry uses "update on change" semantics, sending only when at least one port's high water mark increases, which reduces telemetry bandwidth while still capturing timing anomalies.

The per-port high water marks can be cleared using the `CLEAR_STATISTICS` command, which resets all port duration high water marks and the maximum cycle time to zero. This is useful for re-baselining timing measurements after system changes or to isolate timing behavior during specific operational phases. The cycle count is not cleared, as it represents a running total.

The cycle source that drives rate group scheduling is described in the [Time Services](time-services.md) document.
