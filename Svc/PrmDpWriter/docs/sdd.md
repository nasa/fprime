# Svc::PrmDpWriter Component

## 1. Introduction

The `Svc::PrmDpWriter` component produces data products holding current parameter values. On command,
it reads values out of a parameter database — `Svc::PrmDb` or any substitute that implements
`Fw::PrmGet` — and packs them into data product containers for downlink.

`Svc::PrmDpWriter` holds no parameter storage of its own. It is deliberately separate from
`Svc::PrmDb` so that a deployment that does not need parameter data products pays nothing for
them: leave the instance out of the topology and neither the command, the events, nor the
container definitions appear in the dictionary.

## 2. Requirements

The requirements for `Svc::PrmDpWriter` are as follows:

Requirement | Description | Verification Method
----------- | ----------- | -------------------
PRMDPWRITER-001 | The `Svc::PrmDpWriter` component shall provide a command to request a data product snapshot of parameter values in an ID range | Unit Test
PRMDPWRITER-002 | The `Svc::PrmDpWriter` component shall obtain parameter values through the `getPrm` port and include only the values the parameter database reports as valid | Unit Test
PRMDPWRITER-003 | The `Svc::PrmDpWriter` component shall chunk a snapshot across as many data product containers as are needed to hold every value in the requested range | Unit Test
PRMDPWRITER-004 | The `Svc::PrmDpWriter` component shall reject a requested ID range spanning more than `PrmDpWriterCfg::MAX_IDS_PER_REQUEST` IDs with a `VALIDATION_ERROR` response | Unit Test
PRMDPWRITER-005 | The `Svc::PrmDpWriter` component shall reject an inverted ID range (`startId > endId`) with a `VALIDATION_ERROR` response | Unit Test
PRMDPWRITER-006 | The `Svc::PrmDpWriter` component shall report a data product container allocation failure with an `EXECUTION_ERROR` response, leaving any already-sent containers valid | Unit Test
PRMDPWRITER-007 | The `Svc::PrmDpWriter` component shall drop a parameter value too large for a container at the configured size, report the drop, and continue the snapshot | Unit Test
PRMDPWRITER-008 | The `Svc::PrmDpWriter` component shall reject a snapshot request with an `EXECUTION_ERROR` response when its ports are unconnected or `configureDp` has not been called | Unit Test
PRMDPWRITER-009 | The `Svc::PrmDpWriter` component shall provide a command to clear the throttling of its throttled events | Unit Test
PRMDPWRITER-010 | The `Svc::PrmDpWriter` component shall apply the commanded data product priority to every container a request generates, using the container's default priority when the commanded value is zero | Unit Test
PRMDPWRITER-011 | The `Svc::PrmDpWriter` component shall report, for a snapshot truncated by a container allocation failure, how many records and containers were sent on `productSendOut` and the first ID of the range it did not capture | Unit Test
PRMDPWRITER-012 | The `Svc::PrmDpWriter` component shall respond to a health ping by returning the received key on its `pingOut` port | Unit Test
PRMDPWRITER-013 | The `Svc::PrmDpWriter` component shall process a snapshot request in slices of at most `PrmDpWriterCfg::IDS_PER_SLICE` IDs, returning to its message queue between slices, so that a health ping is answered before a wide request finishes | Unit Test
PRMDPWRITER-014 | The `Svc::PrmDpWriter` component shall refuse a snapshot request received while another is in progress with a `BUSY` response, without disturbing the snapshot in progress | Unit Test
PRMDPWRITER-015 | The `Svc::PrmDpWriter` component shall finish a snapshot as truncated, with an `EXECUTION_ERROR` response, when the queue cannot accept the continuation of the next slice | Unit Test

## 3. Design

### 3.1 Context

#### 3.1.1 Ports

The `Svc::PrmDpWriter` component uses the following port types:

Port | Name | Direction | Type | Usage
---- | ---- | --------- | ---- | -----
[`Fw::PrmGet`](../../../Fw/Prm/docs/sdd.md) | getPrm | Output | Synchronous | Get one parameter value from a parameter database
`Fw::DpGet` | productGetOut | Output | Synchronous | Allocate a data product container
`Fw::DpSend` | productSendOut | Output | Synchronous | Send a filled data product container
Internal | continueDp | Internal | Asynchronous | Posted by `REQUEST_DP` to its own queue to continue a snapshot in the next slice. `hook` on queue full: the snapshot finishes as truncated
`Fw::Time` | timeCaller | Output | Synchronous | Get the current time, used to timestamp events and data products
`Fw::Cmd` | cmdIn | Input | Asynchronous | Receive commands
`Fw::CmdReg` | cmdRegOut | Output | Synchronous | Register commands
`Fw::CmdResponse` | cmdResponseOut | Output | Synchronous | Respond to commands
`Fw::Log` | logOut | Output | Synchronous | Emit events
`Fw::LogText` | logTextOut | Output | Synchronous | Emit text events
[`Svc::Ping`](../../Ping/docs/sdd.md) | pingIn / pingOut | Input / Output | Asynchronous | Health ping. `pingIn` is `drop` on queue full. Serviced between the slices of a `REQUEST_DP` command, so the delay is at most one slice — see §3.2

#### 3.1.2 Data Products

The `Svc::PrmDpWriter` component produces one container type, `EntryContainer`, holding zero or more
`EntryRecord` instances. Each record holds one parameter entry: the serialized parameter ID
followed by the raw serialized parameter value bytes.

`EntryContainer`'s default priority is `Svc::PrmDpWriterCfg::DEFAULT_DP_PRIORITY`, a compile-time
constant in `config/PrmDpWriterCfg.fpp` that projects can adjust.

`REQUEST_DP`'s `dpPriority` argument overrides that default per request: a nonzero value is
applied to **every** container the request generates, so a chunked snapshot stays at one
priority rather than mixing. A value of `0` selects the compile-time default, which lets the
ground issue a request without having to know what that default is. Priority `0` therefore
cannot be commanded explicitly; a deployment that needs containers at priority `0` should set
`DEFAULT_DP_PRIORITY` to `0` and command `0`.

### 3.2 Functional Description

The `REQUEST_DP` command requests a snapshot of the parameter values whose IDs fall within
`[startId, endId]`.

`Fw::PrmGet` looks up a single ID; it offers no way to enumerate the parameter database. So
`Svc::PrmDpWriter` cannot ask which IDs exist: it queries `getPrm` once for **every** ID in the
requested range and keeps the values the database reports as `VALID`, skipping the rest. The
cost of a request is therefore set by the **width of the range**, not by the number of
parameters that exist in it. Two consequences a deployment must plan for:

* A request occupies this component's thread for one `getPrm` call per ID in the range. Because
  `PrmDb::getPrm` is a guarded port, each call briefly takes that component's mutex.
* Every ID in the range that the database does not hold is a lookup miss. `Svc::PrmDb` answers a
  miss with a `PrmIdNotFound` warning event (throttled at 5 occurrences), so a range covering
  5 or more unused IDs exhausts that throttle in one command. The throttle counts over
  `Svc::PrmDb`'s lifetime: from then on a genuine lookup miss by any other component is not
  reported until `Svc::PrmDb`'s `CLEAR_EVENT_THROTTLE` command is sent. Each such request also
  adds up to 5 `WARNING_LO` events to the downlink.
* The snapshot is not taken at one instant. Values are read one ID at a time, and
  `Svc::PrmDb`'s mutex is taken and released on each call. A parameter update can run on
  `Svc::PrmDb`'s thread between any two lookups, so the downlinked containers can hold a mix of
  values from before and after an update, and nothing in the product marks it. Do not update
  parameters while a request is in progress if cross-parameter consistency matters.

To bound the first of these, a range spanning more than `PrmDpWriterCfg::MAX_IDS_PER_REQUEST` IDs is
rejected with `VALIDATION_ERROR` and a `RangeTooWide` event, before any parameter is
queried. Keep requested ranges tight around the IDs actually in use.

A request is processed in **slices**. `REQUEST_DP` probes at most `PrmDpWriterCfg::IDS_PER_SLICE`
IDs, and if IDs remain it posts a `continueDp` message to the component's own queue and returns to
its message loop. The next slice runs when that message is dequeued, so anything queued in the
meantime, such as a `pingIn` health ping, is serviced between slices. The `REQUEST_DP` command is
answered when the last slice finishes, not when it starts.

> [!NOTE]
> **The health-ping delay is bounded by one slice, not by the whole request.** The component's
> thread is away from its queue for at most `IDS_PER_SLICE` `getPrm` port calls at a time, each
> briefly taking `Svc::PrmDb`'s mutex. At the default `IDS_PER_SLICE` of 64 that is a sixteenth of
> the 1024 calls a maximum-width request makes.
>
> The ping still has to clear the other messages ahead of it. `pingIn` is declared `drop`, so a
> full queue discards the ping, and `Svc::Health` waits for a *response*: a dropped ping is never
> answered and eventually raises `HLTH_PING_WARN` and then `HLTH_PING_LATE`, which is **`severity
> fatal`**. A request holds at most one continuation in the queue, so it does not by itself fill
> it, but size the queue for the other traffic the instance receives.
>
> Set `IDS_PER_SLICE` against this instance's `Svc::Health` ping budget: the worst-case time to
> probe one slice must fit comfortably inside it. A smaller slice bounds the delay more tightly at
> the cost of more queue round trips per request. Measure the per-`getPrm` cost on the target
> platform rather than assuming it; the time is dominated by port-call and mutex overhead in the
> parameter database, not by work in this component.

Only one snapshot is in progress at a time. A `REQUEST_DP` that arrives while another is between
slices is refused with `BUSY` and does not disturb the one in progress; send it again once the
first has answered. `CLEAR_EVENT_THROTTLE` is not affected.

If the component's queue has no room for a continuation, the snapshot cannot proceed. It is then
finished as truncated: a `ContinuationFailed` warning gives the first ID not captured, `DpTruncated`
reports what was sent on `productSendOut`, and the command responds `EXECUTION_ERROR`. Re-requesting
`[stoppedId, endId]` recovers the remainder.

An inverted range (`startId > endId`) is likewise rejected with `VALIDATION_ERROR` before any
parameter is queried, reported with an `InvalidRange` event carrying the requested `startId` and
`endId`.

> [!WARNING]
> `REQUEST_DP` requires `configureDp(bufferSize)` to have been called during topology setup,
> with `bufferSize` matching the size of the buffer pool (e.g. the `Svc::BufferManager` bin) backing
> `productGetOut`, and requires `getPrm`, `productGetOut` and `productSendOut` to all be connected.
> Until every one of those is true, each `REQUEST_DP` command with an acceptable
> `[startId, endId]` range fails with `EXECUTION_ERROR` and a `NotConfigured` event, distinct
> from `BufferFailed`, which reports a runtime container-allocation failure. `NotConfigured`
> carries a `NotConfiguredReason` naming which precondition failed, so an integrator can tell
> the four cases apart from downlink alone. When more than one precondition is unmet — common
> in a partly-wired topology — exactly one event is emitted, reporting the first failure in
> this order: `GET_PRM_UNCONNECTED`, `PRODUCT_GET_UNCONNECTED`, `PRODUCT_SEND_UNCONNECTED`,
> `DP_NOT_CONFIGURED`. Fixing that fault and re-issuing the command surfaces the next.
> An inverted range
> (`startId > endId`, reported as `InvalidRange`) or one wider than
> `PrmDpWriterCfg::MAX_IDS_PER_REQUEST` (reported as `RangeTooWide`) is still rejected with
> `VALIDATION_ERROR` first, regardless of DP configuration.

### 3.3 Scenarios

#### 3.3.1 Parameter Data Product Snapshot Scenario

Containers are always requested at the fixed size configured via `configureDp(bufferSize)`; the
snapshot is chunked across as many containers as needed to hold every value found, sending a
container and allocating a fresh one whenever the current one runs out of room. Each container
is tagged with the request's `dpPriority`, or with `EntryContainer`'s default priority when
`dpPriority` is `0`.

An entry whose record cannot fit in any container at the configured size is dropped from the
snapshot with a throttled `RecordTooLarge` warning; the rest of the snapshot proceeds
normally. The total number of entries dropped this way is reported in the `numDropped` argument of
`DpComplete` (or of `DpTruncated`, if the snapshot is truncated), even once the
`RecordTooLarge` warning has been throttled.

> [!WARNING]
> The `RecordTooLarge` throttle counts over the component's **whole lifetime**, not per command.
> Once its limit is reached the warning goes silent for every later `REQUEST_DP` as well, leaving
> the `numDropped` argument of `DpComplete` (or `DpTruncated`) as the only signal that entries
> were dropped. Send `CLEAR_EVENT_THROTTLE` to make the warning report again; it emits
> `EventThrottleCleared`.

If a container allocation fails, the snapshot is truncated at that point — any
already-sent containers remain valid — a `BufferFailed` warning is emitted, and the command
responds `EXECUTION_ERROR`, since the requested range was not fully captured. `BufferFailed`
carries a `BufferFailStage` argument (`FIRST_CONTAINER` or `NEXT_CONTAINER`) so the two
`dpGet()` call sites remain distinguishable from the downlinked event alone.

A truncated snapshot also emits `DpTruncated`, which accounts for what was sent on `productSendOut`:
the records and containers sent before the failure, the entries dropped for being too large,
and `stoppedId`. A separate warning reports *why* the snapshot stopped: `BufferFailed` for a failed
container allocation, or `ContinuationFailed` for a full component queue (§3.2). `DpTruncated`
always follows exactly one of the two, which is why it is an activity event rather than a second
warning on one condition.

`stoppedId` is the **first ID of the range that was not captured**, not the last one that was.
Re-requesting `[stoppedId, endId]` recovers the remainder of the range. Note that when the
failure occurs at the `NEXT_CONTAINER` stage, the entry at `stoppedId` had already been read
from the database successfully — it simply never made it into a container — so it is counted
in neither `numRecords` nor `numDropped`.

A range in which the database reports no valid value, and that is probed to its end, completes
with a `NoEntriesInRange` event and no container is allocated or sent.

A snapshot with at least one valid value that is not truncated — neither by a container
allocation failure nor by a failed continuation (§3.2) —
ends with a `DpComplete` event reporting the requested `[startId, endId]` range, the number of
records sent (`numRecords`), the number of DP containers sent (`numContainers`), the number of
entries dropped for being too large for any container (`numDropped`), and the priority applied
to every container of the snapshot (`dpPriority`). `DpTruncated` reports the same priority, so
the priority a request actually used is visible from downlink even when the command asked for
the default with `0`. `DpComplete` is emitted when every
value found was dropped, so `numContainers` can be `0`, but it is not emitted when the snapshot
was truncated — in that case `BufferFailed` or `ContinuationFailed`, together with `DpTruncated`,
report the failure and the partial result, alongside `EXECUTION_ERROR`.

Exactly one of `DpComplete`, `DpTruncated` or `NoEntriesInRange` is emitted per accepted
request. Truncation takes precedence: a snapshot cut short by a failed continuation before any
valid value was found emits `DpTruncated`, not `NoEntriesInRange`.

### 3.4 State

`Svc::PrmDpWriter` keeps no state across commands beyond the buffer size set by `configureDp`
and the throttle counts of its throttled events. Those counts accumulate over the component's
lifetime and are reset only by `CLEAR_EVENT_THROTTLE`.

While a snapshot is in progress the component also holds that snapshot's state between slices: the
requested range, the next ID to probe, the open data product container, the counts reported at the
end, and the opcode and sequence number of the command awaiting its response. The state is cleared
when the snapshot finishes. One data product buffer therefore stays allocated from the first
record until the snapshot ends, and is sent, never leaked, on every path out, including a failed
continuation.

### 3.5 Algorithms

`Svc::PrmDpWriter` has no significant algorithms.

## 4. Configuration

`config/PrmDpWriterCfg.fpp` holds the compile-time configuration:

Constant | Description
-------- | -----------
`DEFAULT_DP_PRIORITY` | The default priority of `EntryContainer` data products
`MAX_IDS_PER_REQUEST` | The largest number of IDs a single `REQUEST_DP` command may probe. This bounds the total work of a request and how long it takes, but not how long the thread is away from its queue: that is `IDS_PER_SLICE`
`IDS_PER_SLICE` | The most IDs probed before the component returns to its message queue. This bounds the health-ping delay described in §3.2 — set it against this instance's ping budget, not against the ID range of interest

A deployment must also call `configureDp(bufferSize)` during topology setup, with `bufferSize`
matching the buffer pool backing `productGetOut`.

> [!WARNING]
> `configureDp` **asserts** that `bufferSize > Fw::DpContainer::MIN_PACKET_SIZE`. A buffer at or
> below that size could not hold a packet header, let alone a record, so this is a topology
> error rather than a runtime condition and it halts the deployment rather than being reported.
> Note the bound is strict: a `bufferSize` exactly equal to `MIN_PACKET_SIZE` also asserts.
>
> The usable payload per container is `bufferSize - Fw::DpContainer::MIN_PACKET_SIZE`. A
> `bufferSize` only slightly above the minimum is accepted but leaves too little room for most
> parameter records, so entries will be dropped at runtime with `RecordTooLarge` rather than at
> configuration time. Size the pool for the largest parameter value the deployment expects —
> at least `Fw::DpContainer::MIN_PACKET_SIZE` plus the record overhead plus
> `FW_PARAM_BUFFER_MAX_SIZE` to guarantee any single value fits.

Integrating this component additionally requires checking that the time to probe one slice of
`IDS_PER_SLICE` IDs fits inside this instance's `Svc::Health` ping budget. See the note in §3.2.

## 5. Dictionary

### 5.1 Commands

Command | Kind | Description | Requirements
------- | ---- | ----------- | ------------
`REQUEST_DP` | async, `hook` on queue full (responds `BUSY`) | Request a data product snapshot of the parameter values whose IDs fall within `[startId, endId]`, with an optional container priority. Answered when the last slice finishes | PRMDPWRITER-001 to 008, 010, 011, 013 to 015
`CLEAR_EVENT_THROTTLE` | async, `hook` on queue full (responds `BUSY`) | Clear the throttling of every throttled event, and emit `EventThrottleCleared` | PRMDPWRITER-009

### 5.2 Events

Event | Severity | Description
----- | -------- | -----------
`InvalidRange` | warning low | The requested range is inverted (`startId > endId`)
`RangeTooWide` | warning low | The requested range spans more than `PrmDpWriterCfg::MAX_IDS_PER_REQUEST` IDs
`NoEntriesInRange` | activity low | The database held no valid value in the requested range
`BufferFailed` | warning high | A data product container could not be allocated; carries the requested size and the `BufferFailStage`
`NotConfigured` | warning high | A port is unconnected or `configureDp()` was never called; carries the `NotConfiguredReason`
`RecordTooLarge` | warning low, throttled at 5 | A parameter entry was too large for any container and was dropped
`DpComplete` | activity high | The snapshot finished: range, records, containers, dropped entries and container priority
`DpTruncated` | activity high | The snapshot was cut short by an allocation failure or a failed continuation: range, first ID not captured, records, containers, dropped entries and container priority
`ContinuationFailed` | warning high | A snapshot was abandoned between slices because the queue had no room for its continuation; carries the first ID not captured
`EventThrottleCleared` | activity high | Event throttling was cleared by command

### 5.3 Telemetry and Parameters

This component has no telemetry channels and no parameters.

### 5.4 Data Products

See §3.1.2.

## 6. Unit Testing

To see unit test coverage run `fprime-util check --coverage`
