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

## 3. Design

### 3.1 Context

#### 3.1.1 Ports

The `Svc::PrmDpWriter` component uses the following port types:

Port | Name | Direction | Type | Usage
---- | ---- | --------- | ---- | -----
[`Fw::PrmGet`](../../../Fw/Prm/docs/sdd.md) | getPrm | Output | Synchronous | Get one parameter value from a parameter database
`Fw::DpGet` | productGetOut | Output | Synchronous | Allocate a data product container
`Fw::DpSend` | productSendOut | Output | Synchronous | Send a filled data product container
[`Svc::Ping`](../../Ping/docs/sdd.md) | pingIn / pingOut | Input / Output | Asynchronous | Health ping

#### 3.1.2 Data Products

The `Svc::PrmDpWriter` component produces one container type, `EntryContainer`, holding zero or more
`EntryRecord` instances. Each record holds one parameter entry: the serialized parameter ID
followed by the raw serialized parameter value bytes.

`EntryContainer`'s default priority is `Svc::PrmDpWriterCfg::DEFAULT_DP_PRIORITY`, a compile-time
constant in `config/PrmDpWriterCfg.fpp` that projects can adjust.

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
  many unused IDs will exhaust that throttle.

To bound the first of these, a range spanning more than `PrmDpWriterCfg::MAX_IDS_PER_REQUEST` IDs is
rejected with `VALIDATION_ERROR` and a `RangeTooWide` event, before any parameter is
queried. Keep requested ranges tight around the IDs actually in use.

An inverted range (`startId > endId`) is likewise rejected with `VALIDATION_ERROR` before any
parameter is queried, reported with an `InvalidRange` event carrying the requested `startId` and
`endId`.

> [!WARNING]
> `REQUEST_DP` requires `configureDp(bufferSize)` to have been called during topology setup,
> with `bufferSize` matching the size of the buffer pool (e.g. the `Svc::BufferManager` bin) backing
> `productGetOut`, and requires `getPrm`, `productGetOut` and `productSendOut` to all be connected.
> Until every one of those is true, each `REQUEST_DP` command with an acceptable
> `[startId, endId]` range fails with `EXECUTION_ERROR` and a `NotConfigured` event, distinct
> from `BufferFailed`, which reports a runtime container-allocation failure. An inverted range
> (`startId > endId`, reported as `InvalidRange`) or one wider than
> `PrmDpWriterCfg::MAX_IDS_PER_REQUEST` (reported as `RangeTooWide`) is still rejected with
> `VALIDATION_ERROR` first, regardless of DP configuration.

### 3.3 Scenarios

#### 3.3.1 Parameter Data Product Snapshot Scenario

Containers are always requested at the fixed size configured via `configureDp(bufferSize)`; the
snapshot is chunked across as many containers as needed to hold every value found, sending a
container and allocating a fresh one whenever the current one runs out of room.

An entry whose record cannot fit in any container at the configured size is dropped from the
snapshot with a throttled `RecordTooLarge` warning; the rest of the snapshot proceeds
normally. The total number of entries dropped this way is always reported in `DpComplete`'s
`numDropped` argument, even once the `RecordTooLarge` warning has been throttled.

> [!WARNING]
> The `RecordTooLarge` throttle counts over the component's **whole lifetime**, not per command.
> Once its limit is reached the warning goes silent for every later `REQUEST_DP` as well, leaving
> `DpComplete`'s `numDropped` as the only signal that entries were dropped. Send
> `CLEAR_EVENT_THROTTLE` to make the warning report again.

If a container allocation fails, the snapshot is truncated at that point — any
already-sent containers remain valid — a `BufferFailed` warning is emitted, and the command
responds `EXECUTION_ERROR`, since the requested range was not fully captured. `BufferFailed`
carries a `BufferFailStage` argument (`FIRST_CONTAINER` or `NEXT_CONTAINER`) so the two
`dpGet()` call sites remain distinguishable from the downlinked event alone.

A range in which the database reports no valid value completes with a `NoEntriesInRange`
event and no container is allocated or sent.

A snapshot with at least one valid value that completes without a container allocation failure
ends with a `DpComplete` event reporting the requested `[startId, endId]` range, the number of
records sent (`numRecords`), the number of DP containers sent (`numContainers`), and the number of
entries dropped for being too large for any container (`numDropped`). It is emitted when every
value found was dropped, so `numContainers` can be `0`, but it is not emitted when the snapshot
was truncated by a failed container allocation — in that case `BufferFailed` alone reports
the failure, alongside `EXECUTION_ERROR`.

### 3.4 State

`Svc::PrmDpWriter` keeps no state across commands beyond the buffer size set by `configureDp`
and the throttle counts of its throttled events. Those counts accumulate over the component's
lifetime and are reset only by `CLEAR_EVENT_THROTTLE`.

### 3.5 Algorithms

`Svc::PrmDpWriter` has no significant algorithms.

## 4. Configuration

`config/PrmDpWriterCfg.fpp` holds the compile-time configuration:

Constant | Description
-------- | -----------
`DEFAULT_DP_PRIORITY` | The default priority of `EntryContainer` data products
`MAX_IDS_PER_REQUEST` | The largest number of IDs a single `REQUEST_DP` command may probe

A deployment must also call `configureDp(bufferSize)` during topology setup, with `bufferSize`
matching the buffer pool backing `productGetOut`.

## 5. Dictionary

TBD

## 6. Unit Testing

To see unit test coverage run `fprime-util check --coverage`
