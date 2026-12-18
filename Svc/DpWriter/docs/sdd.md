# Svc::DpWriter (Active Component)

## 1. Introduction

`Svc::DpWriter` is an active component for writing data products to disk.
It does the following:

1. Receive buffers containing filled data product containers.
The buffers typically come from one or more components that produce
data products.
They typically pass through an instance of
[`Svc::DpManager`](../../DpManager/docs/sdd.md), and possibly through
an instance of
[`Svc::BufferAccumulator`](../../BufferAccumulator/docs/sdd.md),
before reaching `DpWriter`.

1. For each buffer _B_ received in step 1:

   1. Perform any selected processing, such as data compression, on _B_.

   1. Write _B_ to disk.

   1. If a notification port is connected, then send out a notification
that the write occurred.
An instance of [`Svc::DpCatalog`](../../DpCatalog/docs/sdd.md) can
receive this notification and use it to update the data product catalog.

## 2. Requirements

Requirement | Description | Rationale | Verification Method
----------- | ----------- | ----------| -------------------
SVC-DPWRITER-001 | `Svc::DpWriter` shall provide an array of ports for receiving `Fw::Buffer` objects pointing to filled data product containers. | The purpose of `DpWriter` is to write the data products to disk. The array permits the fusion of multiple logical writer components with separate routing paths into a single component. This fusion increases resource efficiency (it requires fewer component instances and threads), but it restricts concurrency by forcing sequential execution of all routing paths on the same thread. The component allows developers to manage this tradeoff. | Unit Test
SVC-DPWRITER-002 | `Svc::DpWriter` shall provide an array of ports for sending `Fw::Buffer` objects for processing. | This requirement supports downstream processing of the data in the buffer. | Unit Test
SVC-DPWRITER-003 | On receiving a data product container _C_, `Svc::DpWriter` shall use the processing type field of the header of _C_, as modified by the processing override (SVC-DPWRITER-009), to select zero or more processing ports in port order, invoking each selected port that is connected and skipping each selected port that is not connected with a throttled warning event and an error-count increment. | The processing type field is a bit mask. A one in bit `2^n` in the bit mask selects port index `n`. Skipping an unconnected port rather than asserting prevents a producer-authored header from faulting `DpWriter` when a topology leaves a configured processing port unconnected. | Unit Test
SVC-DPWRITER-004 | On receiving an `Fw::Buffer` _B_, and after performing any selected processing on _B_, `Svc::DpWriter` shall write _B_ to disk. | The purpose of `DpWriter` is to write data products to the disk. | Unit Test
SVC-DPWRITER-005 | `Svc::DpWriter` shall provide an array of ports for notifying other components that data products have been written. A notification shall use the same routing port index as the corresponding input buffer. | The notification output allows `Svc::DpCatalog` or a similar component to update a data product catalog in real time. It is possible to notify a single instance of `Svc::DpCatalog` of all outputs, by connecting all the output ports of `Svc::DpWriter` to that component. It is also possible to notify different components via the different output ports. The array preserves symmetry across the port behaviors of this component (input, buffer return, and notification). | Unit Test
SVC-DPWRITER-006 | `Svc::DpWriter` shall provide telemetry that reports the number of buffers received, the number of data products written, the number of bytes written, the number of failed writes, and the number of errors. | This requirement establishes the telemetry interface for the component. | Unit test
SVC-DPWRITER-007 | On receiving an `Fw::Buffer` _B_, and after performing any selected processing on _B_, `Svc::DpWriter` shall re-parse the container header and shrink the size of the product. | Allows processing interfaces to compress data products and communicate that compressed state back to `Svc::DpWriter`. | Unit Test
SVC-DPWRITER-008 | `Svc::DpWriter` shall return each valid received buffer on the `deallocBufferSendOut` port whose index matches the `bufferSendIn` port that received it. | Matching send and return paths allows a `DpWriter` instance to route buffers back toward the correct allocator. | Unit Test
SVC-DPWRITER-009 | `Svc::DpWriter` shall provide commands that enable or disable a processing override and that set its bit mask of processing types, by adding one `Fw::DpCfg::ProcType` value, removing one, or setting the mask directly. While the override is `ENABLED`, the processing types in the mask, and only those, shall be selected for every received container in place of the types requested in its header. While it is `DISABLED`, the processing types requested in the header of each container shall be selected. | Processing such as compression is safe to apply to any data product, and operators need to turn it on or off for a whole deployment without every producing component supporting a per-container setting. The state says whether the override is in effect; the mask says which processing is selected while it is, so a set bit forces a type on and a clear bit forces it off. Add/remove commands edit one named type at a time for routine operations; the raw mask command sets the whole mask in one step. | Unit Test
SVC-DPWRITER-010 | `Svc::DpWriter` shall reject, with a validation error and a warning event, a processing override mask that selects a processing type with no connected processing port, leaving the mask unchanged. | A bit with no connected processing port can never select a processor, so the command is a ground error. | Unit Test
SVC-DPWRITER-011 | `Svc::DpWriter` shall record in the header of each written data product the effective processing types (the override mask while the override is `ENABLED`, otherwise the processing types requested in the header with any bit selecting an unconnected `procBufferSendOut` port cleared) and shall report the current processing override state and mask in telemetry. | The data product file records which configured processing ports the product was sent to, and operators can confirm the override in effect. While `ENABLED`, every bit in a valid override mask selects a connected port; while `DISABLED`, bits selecting unconnected `procBufferSendOut` ports are cleared when skipped, whereas bits at or above `DpWriterNumProcPorts` have no port and remain as requested. A processor that declines to process (for example `Svc::DpCompressProc` with `ENABLE = DISABLED`) leaves its bit set. | Unit Test

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

The diagram below shows the `DpWriter` component.

![DpWriter](img/DpWriter.png)

![Component Svc.DpWriter](img/DpWriter.svg)

### 3.2. Ports

`DpWriter` has the following ports:

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `schedIn` | `sync input` | `Svc.Sched` | Schedule in port | SVC-DPWRITER-006 |
| `schedInInternal` | `internal` | - | Performs the `schedIn` work on the component thread; at most one message queued (`hook`) | SVC-DPWRITER-006 |
| `bufferSendIn` | `async input [DpWriterNumPorts]` | `Fw.BufferSend` | Ports for receiving data products to write to disk | SVC-DPWRITER-001, SVC-DPWRITER-003, SVC-DPWRITER-004, SVC-DPWRITER-005, SVC-DPWRITER-007, SVC-DPWRITER-008 |
| `procBufferSendOut` | `output [DpWriterNumProcPorts]` | `Fw.BufferSend` | Port for processing data products | SVC-DPWRITER-002, SVC-DPWRITER-003 |
| `dpWrittenOut` | `output [DpWriterNumPorts]` | `DpWritten` | Ports for sending `DpWritten` notifications | SVC-DPWRITER-005 |
| `deallocBufferSendOut` | `output [DpWriterNumPorts]` | `Fw.BufferSend` | Ports for returning data product buffers | SVC-DPWRITER-008 |
| `timeGetOut` | `time get` | `Fw.Time` | Time get port | - |
| `tlmOut` | `telemetry` | `Fw.Tlm` | Telemetry port | SVC-DPWRITER-006 |
| `eventOut` | `event` | `Fw.Log` | Event port | - |
| `textEventOut` | `text event` | `Fw.LogText` | Text event port | - |
| `cmdIn` | `command recv` | `Fw.Cmd` | Command receive port | - |
| `cmdRegIn` | `command reg` | `Fw.CmdReg` | Command registration port | - |
| `cmdResponseOut` | `command resp` | `Fw.CmdResponse` | Command response port | - |

The `bufferSendIn`, `dpWrittenOut`, and `deallocBufferSendOut` arrays form matching routing paths. A buffer received at index _N_ is notified and returned through index _N_. Topologies must connect `deallocBufferSendOut[N]` for every connected `bufferSendIn[N]`; the buffer return is unconditional and invoking an unconnected return port asserts. `dpWrittenOut[N]` may be left unconnected.

### 3.3. State

`DpWriter` maintains the following state:

| Member | Type | Description |
| --- | --- | --- |
| `m_numBuffersReceived` | `U32` | The number of buffers received |
| `m_numBytesWritten` | `U64` | The number of bytes written |
| `m_numSuccessfulWrites` | `U32` | The number of successful writes |
| `m_numFailedWrites` | `U32` | The number of failed writes |
| `m_numErrors` | `U32` | The number of errors |
| `m_procOverrideState` | `Fw::Enabled` | `ENABLED` replaces the header processing types of every container with `m_procOverrideMask`; `DISABLED` selects the processing types requested in the header. Initially `DISABLED`. |
| `m_procOverrideMask` | `Fw::DpCfg::ProcType::SerialType` | The processing types selected while the override is `ENABLED`. Initially zero. |

The component also retains its configured file-name prefix in `m_dpFileNamePrefix`.

The override state is read and written only on the component thread (the
four override commands and `bufferSendIn` are all asynchronous), so no lock is
needed.

### 3.4. Configuration and Setup

#### 3.4.1. Compile-Time Setup

1. The configuration constant [`DpWriterNumPorts`](../../../default/config/AcConstants.fpp)
   specifies the number of matched input, notification, and buffer-return routing paths.
   Its default value is five, matching the default `DpManagerNumPorts` configuration.
   Projects can override this value to fit their topology. All routing paths share one
   message queue with `schedIn` and the asynchronous `CLEAR_EVENT_THROTTLE` and
   processing override commands.
   Size the queue for the sum of the maximum queued buffers across all connected paths,
   plus the maximum pending scheduler ticks and commands. Reserve one slot per command that
   may be queued back-to-back: configuring the override normally enqueues at least two
   (`SET_PROC_OVERRIDE_MASK` or `ADD_PROC_OVERRIDE`/`REMOVE_PROC_OVERRIDE`, then
   `SET_PROC_OVERRIDE_STATE`), so reserve at least one tick plus two command slots;
   deployments permitting larger bursts must reserve more. A full queue asserts.

1. The configuration constant [`DpWriterNumProcPorts`](../../../default/config/AcConstants.fpp)
   specifies the number of ports for connecting components that perform
   processing. It must not exceed the bit width of `Fw::DpCfg::ProcType`, nor 8
   (the `U8` mask carried by `SET_PROC_OVERRIDE_MASK`, the override events,
   and `ProcOverrideMask`); a static assertion fails the build otherwise.
   `ADD_PROC_OVERRIDE` and `REMOVE_PROC_OVERRIDE` can select only the bits that
   have a named value in [`Fw.DpCfg.ProcType`](../../../default/config/DpCfg.fpp)
   (three by default); a port whose bit has no enum value is reachable only
   through `SET_PROC_OVERRIDE_MASK` unless the project extends the enum.

1. The configuration [`DP_FILENAME_FORMAT`](../../../default/config/DpCfg.hpp)
   specifies the file name format.

#### 3.4.2. Runtime Setup

You can call the `configure` function to supply the DP file name
prefix. This is the prefix used when constructing names of files to write.
For more information about the file name format, see the [**File
Format**](#file_format) section.

If you do not call the `configure` function, then the default
DP file name prefix is the empty string.

### 3.5. Port Handlers

#### 3.5.1. schedIn

This handler sends out the state variables as telemetry.

#### 3.5.2. bufferSendIn

This handler receives a mutable reference to a buffer `B` on routing port _N_.
It does the following:

1. Check that `B` is valid. If not, emit a warning event.

1. If the previous step succeeded, then check that the size of `B` is large enough to
   hold a data product container packet. If not, emit a warning event.

1. If the previous steps succeeded, then check that the header
   hash of `B` is valid.
   If not, emit a warning event.

1. If the previous steps succeeded, then check that the packet
   header of `B` can be successfully deserialized.
   If not, emit a warning event.

1. If the previous steps succeeded, then check that the data
   size recorded in the packet header fits within the buffer.
   If not, emit a warning event.

1. If the previous steps succeeded, then

   1. Read the `ProcType` field out of the container header stored in the
      memory pointed to by `B`. Let the resulting bit mask be `R`.

   1. Apply the processing override to `R` to obtain the effective bit
      mask `M`: if `m_procOverrideState` is `ENABLED`, `M` is
      `m_procOverrideMask`; otherwise `M` is `R`.

   1. Visit the port numbers of `procBufferSendOut` in order.
      For each port number `P` that is set in `M`: if `procBufferSendOut[P]`
      is connected, invoke `procBufferSendOut` at port number `P`, passing in
      `B` (updating the memory pointed to by `B` in place); otherwise emit the
      `ProcPortNotConnected` warning event, increment `m_numErrors`, and clear
      bit `P` from `M`. Bits in `M` at or above `DpWriterNumProcPorts` have no
      processing port to visit and remain unchanged in `M` without emitting an
      event or incrementing `m_numErrors`. The container is still written, and
      counted as a successful write, without that processing, and the written
      header no longer shows that the producer requested any skipped port.
      `ProcPortNotConnected` is throttled at 10 events across all ports (so
      exhausting the throttle on one unconnected port suppresses the event for
      other unconnected ports as well); after that only `NumErrors` reports the
      condition until `CLEAR_EVENT_THROTTLE` is sent.

   1. If any port was invoked, re-parse the container header pointed to
      by `B`.

   1. If any port was invoked or `M` differs from `R`, then: if `M`
      differs from `R`, record `M` (the effective processing types) in the
      `ProcType` field of the container header;
      recompute the header hash; serialize the header into `B`; and if
      necessary shrink the size of the `B` buffer to be consistent with the
      data size in the updated container header.

   1. Write `B` to a file, using the format described in the [**File
      Format**](#file_format) section. For the time stamp, use the time
      tag recorded in the container header.

1. If the file write succeeded and `dpWrittenOut[N]` is connected, then send the
   file name, priority, and file size out on `dpWrittenOut[N]`.

1. If `B` is valid, then send `B` on `deallocBufferSendOut[N]`.

### 3.6. Command Handlers

#### 3.6.1. CLEAR_EVENT_THROTTLE

This handler clears the throttling of all throttled events and returns a
command response of `OK`.

#### 3.6.2. SET_PROC_OVERRIDE_STATE

This handler receives a state `S` (`ENABLED` or `DISABLED`). It stores `S` in
`m_procOverrideState`, emits the `ProcOverrideStateSet` event with the state and
the current mask, and returns a command response of `OK`. The new state
applies to every container received afterwards.

#### 3.6.3. ADD_PROC_OVERRIDE

This handler receives a processing type `T` (an `Fw.DpCfg.ProcType` value).
It computes `M` = `m_procOverrideMask` with the bits of `T` set and applies
the mask update described in [Section 3.6.6](#mask_update). `PROC_TYPE_NONE`
has no bits, so adding or removing it leaves the mask unchanged and is
reported as `OK`; use `SET_PROC_OVERRIDE_MASK` with `0x00` to clear the mask.

#### 3.6.4. REMOVE_PROC_OVERRIDE

This handler receives a processing type `T`. It computes `M` =
`m_procOverrideMask` with the bits of `T` cleared and applies the mask update
described in [Section 3.6.6](#mask_update).

#### 3.6.5. SET_PROC_OVERRIDE_MASK

This handler receives a processing type bit mask `M` and applies the mask
update described in [Section 3.6.6](#mask_update).

<a name="mask_update"></a>
#### 3.6.6. Mask Update

Given a requested mask `M`:

1. Compute the connected bit mask `A`: bit `P` is set in `A` for each port
   number `P` of `procBufferSendOut` that is connected in the topology. Bits
   for unconnected ports and bits at or above the number of processing ports
   are never set in `A`.

1. If `M` has any bit set that is not set in `A`, emit the
   `ProcOverrideInvalid` warning event and return a command response of
   `VALIDATION_ERROR`, leaving the mask unchanged.

1. Otherwise store `M` in `m_procOverrideMask`, emit the `ProcOverrideMaskSet`
   event with the current state and `M`, and return a command response of
   `OK`. The new mask applies to every container received afterwards.

While the state is `ENABLED`, the mask replaces the processing types requested
in the header of every container: a set bit forces that processing type on and
a clear bit forces it off, so `ENABLED` with a mask of `0x00` shuts all
processing off. `DISABLED` restores header-controlled processing; the mask is
retained and reported in telemetry but not applied, so it can be edited before
the override is enabled. The override is held in volatile component state: it
is `DISABLED`/`0x00` at startup and must be commanded again after a reset.
While `ENABLED`, every received container is routed through the selected
processing ports on the `DpWriter` thread before it is written, which lowers
the write throughput for all producers; a processor that declines to process
(for example `Svc::DpCompressProc` with `ENABLE = DISABLED`) leaves the
forced bit set in the header of an unprocessed product.

<a name="file_format"></a>
### 3.7. File Format

#### 3.7.1. Data Format

Each file stores a serialized data product record,
with the format described in the
[data products documentation](../../../Fw/Dp/docs/sdd.md#serial-format).

#### 3.7.2. File Name

The name of each file is formatted with the configurable format string
[`DP_FILENAME_FORMAT`](../../../default/config/DpCfg.hpp).
The format string must contain format specifications for the following arguments,
in order.

Format Specifier | Type |
---------------- | -----|
The DP file name prefix | `%s`
Container ID | `%PRI_FwDpIdType`
Time seconds | `%PRI_u32`
Time microseconds | `%PRI_u32`

The exact meaning of the DP file name prefix depends on the format string.
Typically it is a directory path prefix.

<a name="ground_interface"></a>
## 4. Ground Interface

### 4.1. Commands

| Command | Kind | Description | Requirements |
|---|---|---|---|
| `CLEAR_EVENT_THROTTLE` | `async` | Clear event throttling | - |
| `SET_PROC_OVERRIDE_STATE` | `async` | Enable or disable the processing override: while `ENABLED`, the override mask replaces the processing types requested in each container header; `DISABLED` restores header-controlled processing | SVC-DPWRITER-009 |
| `ADD_PROC_OVERRIDE` | `async` | Add an `Fw.DpCfg.ProcType` value to the processing override mask | SVC-DPWRITER-009, SVC-DPWRITER-010 |
| `REMOVE_PROC_OVERRIDE` | `async` | Remove an `Fw.DpCfg.ProcType` value from the processing override mask | SVC-DPWRITER-009, SVC-DPWRITER-010 |
| `SET_PROC_OVERRIDE_MASK` | `async` | Set the processing override mask (`U8`, bits of `Fw.DpCfg.ProcType`) directly | SVC-DPWRITER-009, SVC-DPWRITER-010 |

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

| Channel | Type | Description | Requirements |
|---|---|---|---|
| `NumBuffersReceived` | `U32` | The number of buffers received | SVC-DPWRITER-006 |
| `NumBytesWritten` | `U64` | The number of bytes written | SVC-DPWRITER-006 |
| `NumSuccessfulWrites` | `U32` | The number of successful writes | SVC-DPWRITER-006 |
| `NumFailedWrites` | `U32` | The number of failed writes | SVC-DPWRITER-006 |
| `NumErrors` | `U32` | The number of errors | SVC-DPWRITER-006 |
| `ProcOverrideState` | `Fw.Enabled` | The processing override state: `ENABLED` replaces the header processing types with `ProcOverrideMask` | SVC-DPWRITER-011 |
| `ProcOverrideMask` | `U8` | The bit mask of processing types selected for every container while the override is `ENABLED` | SVC-DPWRITER-011 |

### 4.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `InvalidBuffer` | `warning high` | Incoming buffer is invalid | - |
| `BufferTooSmallForPacket` | `warning high` | Incoming buffer is too small to hold a data product packet | - |
| `InvalidHeaderHash` | `warning high` | Incoming buffer has an invalid header hash | - |
| `InvalidHeader` | `warning high` | An error occurred while deserializing the packet header | - |
| `BufferTooSmallForData` | `warning high` | Buffer is too small for the data size specified in the header | - |
| `FileNameFormatError` | `warning high` | An error occurred when formatting a file name | - |
| `FileOpenError` | `warning high` | An error occurred when opening a file | - |
| `FileWriteError` | `warning high` | An error occurred when writing to a file | - |
| `FileWritten` | `activity low` | A data product file was written | - |
| `ProcOverrideStateSet` | `activity high` | The processing override state was set (reports the state and the current mask) | SVC-DPWRITER-009 |
| `ProcOverrideMaskSet` | `activity high` | The processing override mask was set (reports the current state and the new mask) | SVC-DPWRITER-009 |
| `ProcOverrideInvalid` | `warning low` | A processing override mask was rejected because it selected a processing type with no connected processing port | SVC-DPWRITER-010 |
| `ProcPortNotConnected` | `warning high` | A selected processing port is not connected; the port is skipped (throttled) | SVC-DPWRITER-003 |

## 5. Example Uses

<a name="top-diagrams"></a>
### 5.1. Topology Diagrams

The following topology diagram shows how to connect `Svc::DpWriter`
to a `DpManager` component and a processor component.
The diagrams use the following instances:

* `dpManager`: An instance of [`Svc::DpManager`](../../DpManager/docs/sdd.md).

* `dpProcessor`: A component that processes data product containers.

* `dpWriter`: An instance of `Svc::DpWriter`.

* `producer`: A component that produces data products.

![product-write](./img/top/product-write.png)

### 5.2. Sequence Diagrams

The following diagram shows what happens when a buffer is sent to `DpWriter`,
is processed, and is written to disk.

```mermaid
sequenceDiagram
    activate producer
    activate dpManager
    activate dpWriter
    producer-)dpManager: Send buffer
    dpManager-)dpWriter: Send buffer [bufferSendIn]
    dpWriter->>dpProcessor: Process buffer B [procBufferSendOut]
    dpProcessor-->>dpWriter: Return
    dpWriter->>dpWriter: Write B to disk
    dpWriter->>bufferManager: Deallocate B [deallocBufferSendOut]
    bufferManager-->>dpWriter: Return
    deactivate dpWriter
    deactivate dpManager
    deactivate producer
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| None | None |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/DpWriter/checks/index.html)
