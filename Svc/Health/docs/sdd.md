# Svc::Health Component

## 1. Introduction

`Svc::Health` is a queued component.
The `Svc::Health` component monitors the execution health of the software. It does so by pinging active components and checking for a response. It strokes a watchdog port while no monitored ping is past its FATAL limit.

## 2. Requirements

The requirements for `Svc::Health` are as follows:

Requirement | Description | Verification Method
----------- | ----------- | -------------------
HTH-001 | The `Svc::Health` component shall ping each output port specified in the provided table. | Unit Test
HTH-002 | The `Svc::Health` component shall track the timeout cycles for each component. | Unit Test
HTH-003 | The `Svc::Health` component shall issue a FATAL event if a component fails to return a ping by the specified timeout | Unit Test
HTH-004 | The `Svc::Health` component shall have a command to enable or disable all monitoring | Unit Test
HTH-005 | The `Svc::Health` component shall have a command to enable or disable monitoring for a particular port. | Unit Test
HTH-006 | The `Svc::Health` component shall have a command to update ping timeout values for a port | Unit Test
HTH-007 | The `Svc::Health` component shall stroke a watchdog port while all monitored ping replies are within their FATAL limit | Unit Test

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

The `Svc::Health` component has the following component diagram:

![`Svc::Health` Diagram](img/HealthBDD.jpg "Svc::Health")

![Component Svc.Health](img/Health.svg)

### 3.2. Ports

The Svc::Health component uses the following port types:

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `PingSend` | `output [HealthPingPorts]` | [`Svc.Ping`](../../../Svc/Ping/docs/sdd.md) | Send ping requests from components | HTH-001 |
| `PingReturn` | `async input [HealthPingPorts]` | [`Svc.Ping`](../../../Svc/Ping/docs/sdd.md) | Receive ping responses from components | HTH-002, HTH-003, HTH-007 |
| `Run` | `sync input` | [`Svc.Sched`](../../../Svc/Sched/docs/sdd.md) | Execute periodic behavior | HTH-001, HTH-002, HTH-003, HTH-007 |
| `WdogStroke` | `output` | [`Svc.WatchDog`](../../../Svc/WatchDog/docs/sdd.md) | Stroke the watchdog | HTH-007 |
| `CmdDisp` | `command recv` | `Fw.Cmd` | Receive commands | HTH-004, HTH-005, HTH-006 |
| `CmdReg` | `command reg` | `Fw.CmdReg` | Register commands | - |
| `CmdStatus` | `command resp` | `Fw.CmdResponse` | Send command responses | HTH-004, HTH-005, HTH-006 |
| `Log` | `event` | `Fw.Log` | Emit events | HTH-003 |
| `LogText` | `text event` | `Fw.LogText` | Emit text events | - |
| `Time` | `time get` | `Fw.Time` | Get time for time tags | - |
| `Tlm` | `telemetry` | `Fw.Tlm` | Write telemetry channels | - |

`PingSend` and `PingReturn` are arrays of `HealthPingPorts` ports.

### 3.3. State

`Svc::Health` has no state machines.

### 3.4. Configuration and Setup

The setup function `setPingEntries` provides the table of ping entries:

```
void setPingEntries(PingEntry* pingEntries, FwIndexType numPingEntries, U32 watchDogCode);
```

### 3.5. Port Handlers

#### Functional Description

##### Pings

The `Svc::Health` component monitors health by iterating through a table of port numbers and their maximum allowed timeout. The timeout is specified as the number of calls to the `SchedIn` port. The actual timeout value in wall time will be dependent on the rate at which the port is called. During each `SchedIn` port call, the enabled ping entries are checked. A `PingSend` port is called with a key only when its entry has no outstanding ping. The key is simply a counter value maintained as a private data member. A pinged component with a `Svc::Ping` port is required to execute the port handler on its own thread. When the handler is invoked, it returns the value of the `Svc::Ping` port key argument as the argument to the output `Svc::Ping` port. When the health component receives the return port invocation on the `PingReturn` port, it sets a status in the tracking table indicating the response was received. In addition to dispatching pings to components, the `SchedIn` port call checks the status of all the dispatched pings to verify that they have not exceeded the specified timeout. If there is an outstanding ping, its cycle counter is incremented until it saturates at the maximum `U32` value. The port is not pinged again until a valid response resets the entry. A WARNING is emitted when the counter equals the warning threshold and no FATAL has been reported for that ping, provided the FATAL threshold has not been reached. When the warning and FATAL thresholds are equal, only the FATAL event is emitted. For a nonzero FATAL threshold, a `HLTH_PING_LATE` event is emitted when the counter reaches or exceeds that threshold. This FATAL event is emitted only once per outstanding ping, and no subsequent WARNING is emitted after that FATAL. A valid ping response resets the reporting state. Changes made through `HLTH_CHNG_PING` take effect on the next health check for an outstanding ping: a lowered nonzero FATAL threshold can immediately trigger a FATAL event, while WARNING remains based on exact equality. A zero FATAL threshold requires a zero WARNING threshold and disables timeout detection for that entry, preserving the previous behavior. The entry remains enabled: an initial ping is sent, but no additional ping is sent while its response is outstanding. Use `HLTH_PING_ENABLE` to explicitly disable monitoring for an entry. Operators should exercise caution when lowering FATAL thresholds because a FATAL event can trigger software termination through the configured fatal handler and withholds the watchdog stroke (see Watchdog below). The component has commands to completely turn off monitoring, turn off monitoring for a specific port, or update the timeout values. The updated timeout values or monitoring updates are not stored through a software reset.

##### Watchdog

At the end of each `SchedIn` port call, the component calls the `WdogStroke` port with the watchdog code given to `setPingEntries`, if the port is connected. The stroke is withheld while any monitored ping is past its FATAL limit, that is, from the call that emits `HLTH_PING_LATE` for an entry until a valid ping response for that entry is received. Changing the thresholds of the late ping through `HLTH_CHNG_PING`, including setting its FATAL threshold to zero, does not resume the stroke, and neither does a reply with a wrong key. The watchdog receiver is thereby a backstop when the FATAL event does not lead to a reset.

An entry is not monitored, and does not withhold the stroke, while all monitoring is disabled (`HLTH_ENABLE`), while the entry is disabled (`HLTH_PING_ENABLE`), or when its FATAL threshold is zero before its ping is late. Re-enabling monitoring of an entry whose ping is still late withholds the stroke again. A `HLTH_PING_WRONG_KEY` event does not by itself withhold the stroke.

### 3.6. Algorithms

`Svc::Health` has no significant algorithms.

## 4. Ground Interface

### 4.1. Commands

| Command | Kind | Description | Requirements |
|---|---|---|---|
| `HLTH_ENABLE` | async | A command to enable or disable health checks | HTH-004 |
| `HLTH_PING_ENABLE` | async | Ignore a particular ping entry | HTH-005 |
| `HLTH_CHNG_PING` | async | Change ping value | HTH-006 |

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

| Channel | Type | Description | Requirements |
|---|---|---|---|
| `PingLateWarnings` | `U32` | Number of overrun warnings | - |

### 4.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `HLTH_PING_WARN` | warning high | Warn that a ping target is longer than the warning value | - |
| `HLTH_PING_LATE` | fatal | Declare FATAL since task is no longer responding | HTH-003 |
| `HLTH_PING_WRONG_KEY` | fatal | Declare FATAL since task is no longer responding | - |
| `HLTH_CHECK_ENABLE` | activity high | Report checking turned on or off | - |
| `HLTH_CHECK_PING` | activity high | Report a particular entry on or off | - |
| `HLTH_CHECK_LOOKUP_ERROR` | warning low | Entry was not found | - |
| `HLTH_PING_UPDATED` | activity high | Report changed ping | - |
| `HLTH_PING_INVALID_VALUES` | warning high | Report changed ping | - |

## 5. Example Uses

### Scenarios

#### Ping Components

The `Svc::Health` component pings other components and checks for their response:

![Ping Components](img/PingSequence.jpg) 

The following sequence diagram shows the same scenario with the port names of the model, where the pinged component is any component with `Svc.Ping` input and output ports:

```mermaid
sequenceDiagram
    participant R as Svc.ActiveRateGroup
    participant H as Svc.Health
    participant C as Pinged component
    participant W as Svc.WatchDog port receiver
    participant E as Svc.EventManager
    participant T as Svc.TlmChan
    R->>H: Run
    Note over H: Dispatch queued PingReturn calls and commands
    H->>C: PingSend[entry] (key)
    H->>W: WdogStroke
    C->>H: PingReturn[entry] (key)
    R->>H: Run
    alt PingReturn dispatched with the matching key
        Note over H: Clear cycle count of the entry
        H->>C: PingSend[entry] (next key)
    else no reply and cycle count equals warning threshold below FATAL threshold
        H->>E: Log (HLTH_PING_WARN)
        H->>T: Tlm (PingLateWarnings)
    else no reply and cycle count reached nonzero FATAL threshold, first time
        H->>E: Log (HLTH_PING_LATE)
    end
    opt no monitored ping is past its FATAL threshold
        H->>W: WdogStroke
    end
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| None | None |

## 7. Tests

### Module Checklists

Checklist |
-------- |
[Design](Checklist_Design.xlsx) |
[Code](Checklist_Code.xlsx) |
[Unit Test](Checklist_Unit_Test.xls) |

### Unit Testing
The Health unit tests are designed to test interfaces and functionality with the available ports, command processing, telemetry output, EVR and data product generation.

<ol>
  <li> Nominal scenarios for a given requirement</li>
  <li> Off-nominal testing </li>
  <li> Miscellaneous remaining testing </li>
</ol>

Off-nominal testing contains cases which deal with ping-related issues such as late responses and invalid entries. Every command is also tested with various inputs for thorough validation and code coverage.


#### 7.1 Unit Test Descriptions
##### 7.1.1 Nominal Telemetry Test
When the Health component's schedIn handler is called, each ping entry in the user provided table is checked if it's enabled. If the entry is enabled and empty, a ping is sent out through its corresponding port. If the entry is awaiting a ping response, its counter is checked against a warning threshold and the counter is incremented. If the warning threshold is reached, an EVR and telemetry write are generated. If the fault threshold is reached, a fatal EVR is generated.

This test invokes the schedIn handler for multiple iterations with a provided table of three ping entries. To test nominal conditions, when a ping is received through the test port, a valid ping return is sent back to the component.  

For this nominal condition, no EVRs or telemetry are expected.

Requirement verified: `HTH-001`
##### 7.1.2 Warning Telemetry Test

This test verifies the requirement that component shall track the timeout cycles for each ping entry. This is validated by having the component ping each entry in the table without responding. The counter for entry is checked after every iteration to see if its value is incremented accordingly. This test will also cause each entry to reach its warning threshold, so the corresponding EVRs and telemetry will be verified.

Requirement verified: `HTH-002`
##### 7.1.3 Fault Telemetry Test

This test is similar to 6.1.2, with the difference being that the schedIn handler is ran until the fault threshold for each ping entry is reached. The counters for each entry and expected fault EVRs are both verified. 

Requirement verified: `HTH-003`
##### 7.1.4 Enable/Disable All Monitoring Test

In this test, we verify the requirement to enable/disable all monitoring of the ping entries. This is done by running the schedIn handler with monitoring enabled initially with pings sent to each entry with no response from the test. After several iterations and certifying that each entry is being checked, we disable monitoring and invoke the schedIn handler again. During multiple runs of the handler, it is verified that timeouts are not modified and no EVRs are received. Monitoring is then re-enabled and checked if it's working as expected.

Requirement verified: `HTH-004`
##### 7.1.5 Enable/Disable Single Monitor Test

This test is similar to 6.1.4, but instead of enabling/disabling all monitors, each ping entry is enabled then disabled. These actions are verified through the previous methodology of 6.1.4. 

Requirement verified: `HTH-005`
##### 7.1.6 Updating Ping Timeout Test

This test verifies the requirement that the component shall have a command to update timeout values for a port entry. This is done by modifying the initial timeout values for each ping entry in the table. These changes are validated by running the schedIn handler and checking for EVRs and telemetry at the updated timeout values.

Requirement verified: `HTH-006`
##### 7.1.7 Watchdog Test

This test verifies the requirement that the component shall stroke a watchdog port while all monitored ping replies are within their FATAL limit. This is done by checking the output of the watchdog port and verifying its content.

Requirement verified: `HTH-007`

##### 7.1.8 Nominal Command Test
This test verifies the functionally of all the provided health commands including the enable/disable monitoring of the ping entries as well as updating timeouts. All commands are validated and verified with nominal inputs. 

##### 7.1.9 Nominal Command and Telemetry Test
This test is similar to `6.1.8`, but it includes a nominal running of the SchedIn handler while handling incoming commands. 

##### 7.1.10 Miscellaneous

This set of test cases verifies the remaining off-nominal error cases. Each test case is simulated and validated individually.

##### 7.1.11 Update Timeout During Pending Ping Test

This test verifies timeout handling when `HLTH_CHNG_PING` changes
the thresholds of an outstanding ping. Lowering the nonzero FATAL
threshold below the elapsed cycle count generates exactly one
`HLTH_PING_LATE` event. Subsequent cycles do not repeat that FATAL,
and raising the thresholds does not downgrade it to a WARNING.

A valid ping response resets the reporting state, allowing a new
ping to generate WARNING and FATAL events normally. The test also
verifies that a zero FATAL threshold does not generate a timeout
FATAL, preserving the previous behavior.

Requirement verified: `HTH-003`, `HTH-006`

##### 7.1.12 Watchdog Stops On Late Ping Test

This test verifies that the watchdog stroke is withheld while a monitored
ping is past its FATAL limit. One entry is left unanswered: the watchdog
is stroked on each cycle before `HLTH_PING_LATE` and on no cycle from
then on, including after its thresholds are raised or set to zero with
`HLTH_CHNG_PING` and after a reply with a wrong key.
The stroke is sent while that entry or all monitoring is disabled and is
withheld again when monitoring is re-enabled. It resumes once the late
ping returns. Entries with a zero FATAL threshold and an outstanding
ping do not withhold the stroke, and neither does a reply with a wrong
key before the FATAL limit. The test runs for the first and the last
entry of the table, and checks that a saturated cycle counter neither
wraps nor resumes the stroke.

Requirement verified: `HTH-007`

#### 7.2 Unit Test Coverage

To see unit test coverage run fprime-util check --coverage

## Change Log

Date | Description
---- | -----------
1/11/2016 | Edits for design review

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/Health/checks/index.html)
