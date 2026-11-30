# Svc::TlmChan Component

## 1. Introduction

The `Svc::TlmChan` Component is used to store telemetry values written by other components. The values are stored in serialized form. 
The data is stored as a set of telemetry channels in a table. 
The data can be individually read back or periodically pushed to another component for transporting out of the system. 
`Svc::TlmChan` is an implementation of the `Svc::TlmStore` component in the `Svc/Tlm` directory.

## 2. Requirements

The requirements for `Svc::TlmChan` are as follows:

Requirement | Description | Verification Method
----------- | ----------- | -------------------
TLC-001 | The `Svc::TlmChan` component shall provide an interface to submit telemetry | Unit Test
TLC-002 | The `Svc::TlmChan` component shall provide an interface to read telemetry | Unit Test
TLC-003 | The `Svc::TlmChan` component shall provide an interface to run periodically to write telemetry | Unit Test
TLC-004 | The `Svc::TlmChan` component shall write changed telemetry channels when invoked by the run port | Unit Test
TLC-005 | The `Svc::TlmChan` component shall limit the number of telemetry entries processed per `Run` invocation to `TLMCHAN_MAX_ENTRIES_PER_RUN` | Unit Test
TLC-006 | The `Svc::TlmChan` component shall emit a `WARNING_HI` event when the per-run processing cap is reached | Unit Test

## 3. Design

### 3.1 Context

#### 3.1.1 Component Diagram

The `Svc::TlmChan` component has the following component diagram:

![Svc::TlmChan Diagram](img/TlmChanBDD.jpg "Svc::TlmChan")

#### 3.1.2 Ports

The `Svc::TlmChan` component uses the following port types:

Port Data Type | Name | Direction | Kind | Usage
-------------- | ---- | --------- | ---- | -----
[`Svc::Sched`](../../Sched/docs/sdd.md) | Run | Input | Asynchronous | Execute a cycle to write changed telemetry channels
[`Fw::Tlm`](../../../Fw/Tlm/docs/sdd.md) | TlmRecv | Input | Guarded Input | Update a telemetry channel
[`Fw::TlmGet`](../../../Fw/Tlm/docs/sdd.md) | TlmGet | Input | Guarded Input | Read a telemetry channel
[`Fw::Com`](../../../Fw/Com/docs/sdd.md) | PktSend | Output | n/a | Write a set of packets with updated telemetry
[`Svc::Ping`](../../Ping/docs/sdd.md) | pingIn | Input | Asynchronous | Receive a ping to verify liveness
[`Svc::Ping`](../../Ping/docs/sdd.md) | pingOut | Output | n/a | Return ping response
`Fw::Time` | timeCaller | Output | n/a | Retrieve current time for time-tagging emitted events
`Fw::Log` | eventOut | Output | n/a | Emit structured events (e.g. processing cap warning)
`Fw::LogText` | eventOutText | Output | n/a | Emit text-form events for ground display

#### 3.2 Functional Description

The `Svc::TlmChan` component has an input port `TlmRecv` that receives channel updates from other components in the system. These calls from the other components are made by the component implementation classes, but the generated code in the base classes takes the type specific channel value and serializes it, then makes the call to the output port. The `Svc::TlmChan` component can then store the channel value as generic data. The channel values are stored in an internal double-buffered table, and a flag is set when a new value is written to the channel entry.

When a request is made for a nonexistent channel, the call will return with an empty buffer in the Fw::TlmBuffer value argument. This is to cover the case where a channel is defined in the system, but has not been written yet. If the channel has not ever been defined, there is no way to programmatically determine that from the TlmGet port call.

Channel storage is implemented as a `Fw::RedBlackTreeMap<FwChanIdType, TlmValue, TLMCHAN_MAX_ENTRIES>` per buffer. See section 3.5 for description.

#### 3.2.1 Run Handler Processing Cap

To bound the worst-case execution time of the `Run` handler and protect the rate group from telemetry bursts (caused by hardware anomalies, runaway components, software faults, or cyber-attacks), a per-invocation processing cap is enforced. The cap is configured via `TLMCHAN_MAX_ENTRIES_PER_RUN` in `TlmChanImplCfg.hpp`.

During each `Run` invocation:

- Up to `TLMCHAN_MAX_ENTRIES_PER_RUN` updated entries are serialized into downlink packets and sent via `PktSend`.
- Any updated entries beyond this limit are **deferred** (skipped) for the current cycle. Deferred entries are not re-queued; they are dropped when the active buffer is swapped at the start of the next `Run` invocation.
- If any entries are deferred, a `WARNING_HI` event `TlmChanEpochProcessingCapReached` is emitted via `eventOut` reporting the number of dropped entries and the cumulative count of invocations where the cap was reached.

The default value of `TLMCHAN_MAX_ENTRIES_PER_RUN` is `TLMCHAN_MAX_ENTRIES`, which makes the cap a no-op and preserves identical behavior to prior versions. Deployments that need to bound `Run` handler execution time can lower this value.

### 3.3 Scenarios

#### 3.3.1 External User Option

This diagram shows the scenario where telemetry packets are generated for an external user:

![External User Scenario](img/ExternalUserScenario.jpg) 

#### 3.3.2 Telemetry Database Option

This diagram shows the scenario where telemetry packets are stored and retrieved as a database:

![External User Scenario](img/DatabaseScenario.jpg) 

### 3.4 State

`Svc::TlmChan` has no state machines.

### 3.5 Algorithms

#### 3.5.1 Data Structure

Each of the two telemetry buffers consists of `Fw::RedBlackTreeMap<FwChanIdType, TlmValue, TLMCHAN_MAX_ENTRIES>` — maps channel id to TlmValue { Fw::Time lastUpdate; Fw::TlmBuffer buffer; bool updated; }.

`TlmRecv_handler` inserts into the map (insert_or_assign semantics: an existing key updates the value in place) and sets the entry's `updated` flag. `TlmGet_handler` performs `find(id, value)` on both buffers. `Run_handler` iterates the inactive map in ascending id order, serializes each entry whose `updated` flag is set, and clears that flag; entries stay in the map after downlink so `TlmGet` can still read them.

#### 3.5.2 Emission Order

Because `RedBlackTreeMap::begin()/end()` traverse nodes in ascending key order, `Run_handler` serializes updated telemetry in ascending channel-id order, not in the order values were written. This is a behavioral change relative to the prior hash-table implementation, which emitted in insertion (bucket-allocation) order.

#### 3.5.3 Capacity and Update Tracking

The map has hard capacity `TLMCHAN_MAX_ENTRIES`. When `insert` fails because the map is full, `TlmRecv_handler` drops the channel and emits `TlmChanBucketPoolExhausted` (event name retained for backwards compatibility).

`TlmGet_handler` compares `lastUpdate` timestamps between the two buffers. When timestamps are incomparable (different time bases or contexts), it returns the inactive-buffer value if that entry's `updated` flag is still set (written but not yet downlinked), and the active-buffer value otherwise.

### 3.6 Events

Event | Severity | Arguments | Description
----- | -------- | --------- | -----------
`TlmChanEpochProcessingCapReached` | WARNING_HI | `numDeferred: U32`, `numTimesDeferredCountReached: U32` | Emitted when `Run_handler` reaches `TLMCHAN_MAX_ENTRIES_PER_RUN` before processing all updated entries. `numDeferred` is the count of entries dropped this cycle; `numTimesDeferredCountReached` is the cumulative count of invocations where the cap was reached.
`TlmChanBucketPoolExhausted` | WARNING_HI | `Id: FwChanIdType` | Emitted when `TlmRecv_handler` receives a new channel id after `TLMCHAN_MAX_ENTRIES` has been reached in the active buffer. The channel is dropped. (The event name is retained for backwards compatibility; internally the limit is the RB-tree capacity, not a hash-bucket pool.)

## 4. Dictionaries

TBD

## 5. Module Checklists

Checklist |
-------- |
[Design](Checklist_Design.xlsx) |
[Code](Checklist_Code.xlsx) |
[Unit Test](Checklist_Unit_Test.xls) |

## 6. Unit Testing

To see unit test coverage run fprime-util check --coverage

## 7. Change Log

Date | Description
---- | -----------
6/23/2015 | Design review edits
7/22/2015 | Design review actions
9/28/2015 | Unit Test Review additions
2026 | Added seeded Murmur3/Wang hash algorithm (replaces linear modulo); added `TLMCHAN_MAX_ENTRIES_PER_RUN` processing cap; added `TlmChanEpochProcessingCapReached` WARNING_HI event; added `timeCaller`, `eventOut`, `eventOutText`, `pingIn`, `pingOut` ports
11/30/2026 | Replaced the seeded Murmur3/Wang/XOR hash table with Fw::RedBlackTreeMap. Removed doHash(), m_hashSeed, per-boot entropy, and the 107.4.x hash security tests. Emission order is now ascending channel-id. TLMCHAN_HASH_BUCKETS renamed to TLMCHAN_MAX_ENTRIES.


