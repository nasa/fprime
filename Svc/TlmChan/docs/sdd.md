# Svc::TlmChan Component

## 1. Introduction

`Svc::TlmChan` is an active component. The `Svc::TlmChan` Component is used to store telemetry values written by other components. The values are stored in serialized form. 
The data is stored as a set of telemetry channels in a table. 
The data can be individually read back or periodically pushed to another component for transporting out of the system. 

## 2. Requirements

The requirements for `Svc::TlmChan` are as follows:

Requirement | Description | Verification Method
----------- | ----------- | -------------------
TLC-001 | The `Svc::TlmChan` component shall provide an interface to submit telemetry | Unit Test
TLC-002 | The `Svc::TlmChan` component shall provide an interface to read telemetry | Unit Test
TLC-003 | The `Svc::TlmChan` component shall provide an interface to run periodically to write telemetry | Unit Test
TLC-004 | The `Svc::TlmChan` component shall write changed telemetry channels when invoked by the run port | Unit Test
TLC-005 | The `Svc::TlmChan` component shall limit the number of telemetry entries processed per `Run` invocation to `TLMCHAN_MAX_ENTRIES_PER_RUN` | Unit Test
TLC-006 | The `Svc::TlmChan` component shall emit a `WARNING_HI` event when the per-run processing cap is reached, throttled after 5 events until cleared by the `CLEAR_EVENT_THROTTLE` command | Unit Test
TLC-007 | The `Svc::TlmChan` component shall drop a telemetry value that does not fit in an empty telemetry packet and emit a `WARNING_HI` event, throttled after 10 events until cleared by the `CLEAR_EVENT_THROTTLE` command | Unit Test

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

The `Svc::TlmChan` component has the following component diagram:

![Svc::TlmChan Diagram](img/TlmChanBDD.jpg "Svc::TlmChan")

![Component Svc.TlmChan](img/TlmChan.svg)

### 3.2. Ports

The `Svc::TlmChan` component uses the following port types:

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `Run` | `async input` | [`Svc.Sched`](../../Sched/docs/sdd.md) | Execute a cycle to write changed telemetry channels | TLC-003, TLC-004, TLC-005, TLC-007 |
| `TlmRecv` | `guarded input` | [`Fw.Tlm`](../../../Fw/Tlm/docs/sdd.md) | Update a telemetry channel | TLC-001 |
| `TlmGet` | `guarded input` | [`Fw.TlmGet`](../../../Fw/Tlm/docs/sdd.md) | Read a telemetry channel | TLC-002 |
| `PktSend` | `output` | [`Fw.Com`](../../../Fw/Com/docs/sdd.md) | Write a set of packets with updated telemetry | TLC-004 |
| `pingIn` | `async input` | [`Svc.Ping`](../../Ping/docs/sdd.md) | Receive a ping to verify liveness | - |
| `pingOut` | `output` | [`Svc.Ping`](../../Ping/docs/sdd.md) | Return ping response | - |
| `timeCaller` | `time get` | `Fw.Time` | Retrieve current time for event time stamps | - |
| `eventOut` | `event` | `Fw.Log` | Emit structured events (e.g. processing cap warning) | TLC-006, TLC-007 |
| `eventOutText` | `text event` | `Fw.LogText` | Emit text-form events for ground display | - |
| `cmdIn` | `command recv` | `Fw.Cmd` | Receive commands | - |
| `cmdRegOut` | `command reg` | `Fw.CmdReg` | Register commands | - |
| `cmdResponseOut` | `command resp` | `Fw.CmdResponse` | Report command status | - |

### 3.3. State

`Svc::TlmChan` has no state machines.

### 3.4. Configuration and Setup

The configuration constants are in `config/TlmChanImplCfg.hpp`:

```
TLMCHAN_NUM_TLM_HASH_SLOTS = 15,  // !< Number of slots in the hash table.
TLMCHAN_HASH_MOD_VALUE = 99,      // !< The modulo value of the hashing function.
TLMCHAN_HASH_BUCKETS = 500,  // !< Buckets assignable to a hash slot.
TLMCHAN_MAX_ENTRIES_PER_RUN = TLMCHAN_HASH_BUCKETS,
```

### 3.5. Port Handlers

The `Svc::TlmChan` component has an input port `TlmRecv` that receives channel updates from other components in the system. These calls from the other components are made by the component implementation classes, but the generated code in the base classes takes the type specific channel value and serializes it, then makes the call to the output port. The `Svc::TlmChan` component can then store the channel value as generic data. The channel values are stored in an internal double-buffered table, and a flag is set when a new value is written to the channel entry.

When a request is made for a nonexistent channel, the call will return with an empty buffer in the Fw::TlmBuffer value argument. This is to cover the case where a channel is defined in the system, but has not been written yet. If the channel has not ever been defined, there is no way to programmatically determine that from the TlmGet port call.

The implementation uses a hashing function that is tuned in the configuration file `TlmChanImplCfg.hpp`. See section 3.6 for description.

#### Run Handler Processing Cap

To bound the worst-case execution time of the `Run` handler and protect the rate group from telemetry bursts (caused by hardware anomalies, runaway components, software faults, or cyber-attacks), a per-invocation processing cap is enforced. The cap is configured via `TLMCHAN_MAX_ENTRIES_PER_RUN` in `TlmChanImplCfg.hpp`.

During each `Run` invocation:

- Up to `TLMCHAN_MAX_ENTRIES_PER_RUN` updated entries are serialized into downlink packets and sent via `PktSend`.
- Any updated entries beyond this limit are **deferred** (skipped) for the current cycle. Deferred entries are not re-queued; they are dropped when the active buffer is swapped at the start of the next `Run` invocation.
- If any entries are deferred, a `WARNING_HI` event `TlmChanEpochProcessingCapReached` is emitted via `eventOut` reporting the number of dropped entries and the cumulative count of invocations where the cap was reached. The event is throttled after 5 events until the throttle is cleared by the `CLEAR_EVENT_THROTTLE` command; the cumulative count keeps incrementing while throttled.

The default value of `TLMCHAN_MAX_ENTRIES_PER_RUN` is `TLMCHAN_HASH_BUCKETS`, which makes the cap a no-op and preserves identical behavior to prior versions. Deployments that need to bound `Run` handler execution time can lower this value.

#### Values Too Large for a Packet

Each value is written to a telemetry packet with its channel ID and time tag. A packet is one `Fw::ComBuffer`, so the largest value that fits is `FW_COM_BUFFER_MAX_SIZE - sizeof(FwPacketDescriptorType) - sizeof(FwChanIdType) - Fw::Time::SERIALIZED_SIZE` bytes. This is smaller than the capacity of `Fw::TlmBuffer` (`FW_TLM_BUFFER_MAX_SIZE`), which does not reserve room for the time tag.

When the `Run` handler finds an updated value that does not fit in an empty packet, it drops that sample, emits the `WARNING_HI` event `TlmChanValueTooLarge` with the channel ID and the value size, and continues with the remaining channels. The packet being filled is not sent early because of the drop. The value stays readable through `TlmGet`, and the dropped sample counts toward `TLMCHAN_MAX_ENTRIES_PER_RUN`.

The event is throttled after 10 events until the throttle is cleared by the `CLEAR_EVENT_THROTTLE` command. The throttle is shared by all channels: once it is reached, further drops are not reported for any channel, including a channel that had not been dropped before, and the only indication on the ground is a channel that stops updating. Send `CLEAR_EVENT_THROTTLE` after the reported channel has been noted or corrected so that later drops are reported.

### 3.6. Algorithms

#### 3.6.1 Hash Function

In order to speed up lookups for storing and reading telemetry channels, a seeded hash function is used to select a location in an array of hash table slots. Configuration values in `TlmChanImplCfg.hpp` define the number of hash buckets and slots. The number of buckets must be at least as large as the number of telemetry channels defined in the system. The number of channels in the system can be determined by invoking `make comp_report_gen` from the deployment directory. `TLMCHAN_NUM_TLM_HASH_SLOTS` and `TLMCHAN_HASH_MOD_VALUE` can be varied to balance the amount of memory for slots versus the distribution of buckets to slots. See `TlmChanImplCfg.hpp` for tuning guidance.

The hash algorithm is selected based on the deployed size of `FwChanIdType`:

`FwChanIdType` size | Algorithm | Constants
------------------- | --------- | ---------
≥ 4 bytes (32-bit) | Murmur3 32-bit finalizer | `MURMUR3_C1 = 0x85EBCA6B`, `MURMUR3_C2 = 0xC2B2AE35`
2 bytes (16-bit) | Wang 16-bit hash | `WANG16_C1 = 0x2993`, `WANG16_C2 = 0xE877`
1 byte (8-bit) | XOR + modulo reduction | n/a

All three paths XOR the channel ID with a per-boot seed before hashing, then reduce the result modulo `TLMCHAN_NUM_TLM_HASH_SLOTS`.

#### 3.6.2 Hash Seed

The hash seed is computed once at construction time using `Os::RawTime` (OSAL-backed, no STL dependency) combined with stack-address entropy. The seed is stored in `m_hashSeed` and remains constant for the lifetime of the component. A non-zero seed is guaranteed; if the combined value is zero a known non-zero fallback constant is substituted.

Where the platform provides genuine boot-time entropy (a high-resolution clock that advances between boots and/or address-space randomization), the seed varies per boot, which raises the cost for an adversary attempting to craft channel IDs that collide to the same hash slot. On bare-metal targets without these properties (fixed boot-time clock value, deterministic memory layout) the seed may be effectively constant across boots; such deployments should supply a platform entropy source through the OSAL before relying on per-boot seed diversity as a security property.

## 4. Ground Interface

### 4.1. Commands

Command | Kind | Arguments | Description | Requirements
------- | ---- | --------- | ----------- | ------------
`CLEAR_EVENT_THROTTLE` | Asynchronous | none | Clears the throttles of the `TlmChanBucketPoolExhausted`, `TlmChanEpochProcessingCapReached` and `TlmChanValueTooLarge` events and emits `TlmChanEventThrottleCleared`. | -

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

This component defines no telemetry channels of its own.

### 4.4. Events

Event | Severity | Arguments | Description | Requirements
----- | -------- | --------- | ----------- | ------------
`TlmChanEpochProcessingCapReached` | WARNING_HI | `numDeferred: U32`, `numTimesDeferredCountReached: U32` | Emitted when `Run_handler` reaches `TLMCHAN_MAX_ENTRIES_PER_RUN` before processing all updated entries. `numDeferred` is the count of entries dropped this cycle; `numTimesDeferredCountReached` is the cumulative count of invocations where the cap was reached. Throttled after 5 events until the throttle is cleared by the `CLEAR_EVENT_THROTTLE` command. | TLC-006
`TlmChanBucketPoolExhausted` | WARNING_HI | `Id: FwChanIdType` | Emitted when the hash bucket pool is exhausted and a new telemetry channel is dropped. Throttled after 10 events until the throttle is cleared by the `CLEAR_EVENT_THROTTLE` command. | -
`TlmChanEventThrottleCleared` | ACTIVITY_HI | none | Emitted when the `CLEAR_EVENT_THROTTLE` command clears event throttling. | -
`TlmChanValueTooLarge` | WARNING_HI | `Id: FwChanIdType`, `valueSize: FwSizeType` | Emitted when `Run_handler` drops a value that does not fit in an empty telemetry packet. Throttled after 10 events until the throttle is cleared by the `CLEAR_EVENT_THROTTLE` command. | TLC-007

## 5. Example Uses

### External User Option

This diagram shows the scenario where telemetry packets are generated for an external user:

![External User Scenario](img/ExternalUserScenario.jpg) 

### Telemetry Database Option

This diagram shows the scenario where telemetry packets are stored and retrieved as a database:

![External User Scenario](img/DatabaseScenario.jpg) 

### Telemetry Update and Packet Send

This diagram shows a channel update being stored and then sent in a packet on the next `Run` cycle:

```mermaid
sequenceDiagram
    participant Comp as Component
    participant TC as TlmChan
    participant RG as Rate group
    participant Out as Packet receiver
    Comp ->> TC: TlmRecv (id, timeTag, val)
    Note over TC: store value in the active buffer, mark updated
    TC -->> Comp: 
    RG ->> TC: Run
    Note over TC: swap active buffer
    loop each full packet, then the remainder
        TC ->> Out: PktSend (telemetry packet)
    end
    opt more than TLMCHAN_MAX_ENTRIES_PER_RUN updated entries
        Note over TC: event TlmChanEpochProcessingCapReached
    end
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
6/23/2015 | Design review edits
7/22/2015 | Design review actions
9/28/2015 | Unit Test Review additions
2026 | Added seeded Murmur3/Wang hash algorithm (replaces linear modulo); added `TLMCHAN_MAX_ENTRIES_PER_RUN` processing cap; added `TlmChanEpochProcessingCapReached` WARNING_HI event; added `timeCaller`, `eventOut`, `eventOutText`, `pingIn`, `pingOut` ports

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/TlmChan/checks/index.html)
