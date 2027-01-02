# Svc::DpManager (Active Component)

## 1. Introduction

`Svc::DpManager` is an active component for managing data products.
It does the following:

1. Receive requests for buffers to hold data products.

   1.  When a client component synchronously requests a data product buffer,
       request an [`Fw::Buffer`](../../../Fw/Buffer/docs/sdd.md)
       from a buffer manager.
       Return the buffer to the client component so the component can fill it.

   1.  When a client component asynchronously requests a data product buffer,
       request an [`Fw::Buffer`](../../../Fw/Buffer/docs/sdd.md)
       from a buffer manager.
       Send the buffer to the client component so the component can fill it.

1. Receive buffers filled with data products by
client components.
Upon receiving a buffer, send the buffer out on a port.
Another component such as
[`Svc::BufferAccumulator`](../../BufferAccumulator/docs/sdd.md)
or [`Svc::DpWriter`](../../DpWriter/docs/sdd.md)
will process the buffer and then send it back to the buffer manager
for deallocation.

## 2. Requirements

Requirement | Description | Rationale | Verification Method
----------- | ----------- | ----------| -------------------
SVC-DPMANAGER-001 | `Svc::DpManager` shall provide an array of ports for synchronously requesting and receiving data product buffers. | This capability supports the `product` `get` port in the auto-generated code for components that define data products. | Unit test
SVC-DPMANAGER-002 | `Svc::DpManager` shall provide arrays of ports for receiving and asynchronously responding to requests for data product buffers. | This capability supports the `product` `request` and `product` `recv` ports in the auto-generated code for components that define data products. | Unit test
SVC-DPMANAGER-003 | `Svc::DpManager` shall receive data product buffers and forward them for further processing. | This requirement provides a pass-through capability for sending data product buffers to downstream components. `Svc::DpManager` receives data product input on a port of type  `Fw::DpSend`. This input consists of a container ID and an `Fw::Buffer` _B_. `Svc::DpManager` sends _B_ on a port of type `Fw::BufferSend`. This port type is used by the standard F Prime components for managing and logging data, e.g., `Svc::BufferAccumulator`, `Svc::DpWriter`. | Unit test
SVC-DPMANAGER-004 | `Svc::DpManager` shall provide telemetry that reports the number of successful allocations, the number of failed allocations, and the volume of data handled. | This requirement establishes the telemetry interface for the component. | Unit test

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

The diagram below shows the `DpManager` component.

![DpManager](img/DpManager.png)

![Component Svc.DpManager](img/DpManager.svg)

### 3.2. Ports

`DpManager` has the following ports:

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `schedIn` | `sync input` | `Svc.Sched` | Schedule in port | SVC-DPMANAGER-004 |
| `schedInInternal` | `internal` | - | Performs the `schedIn` work on the component thread; at most one message queued (`hook`) | SVC-DPMANAGER-004 |
| `productGetIn` | `sync input [DpManagerNumPorts]` | `Fw.DpGet` | Ports for responding to a data product get from a client component | SVC-DPMANAGER-001 |
| `productRequestIn` | `async input [DpManagerNumPorts]` | `Fw.DpRequest` | Ports for receiving data product buffer requests from a client component | SVC-DPMANAGER-002 |
| `productResponseOut` | `output [DpManagerNumPorts]` | `Fw.DpResponse` | Ports for sending requested data product buffers to a client component | SVC-DPMANAGER-002 |
| `bufferGetOut` | `output [DpManagerNumPorts]` | `Fw.BufferGet` | Ports for getting buffers from a Buffer Manager | SVC-DPMANAGER-001, SVC-DPMANAGER-002 |
| `productSendIn` | `async input [DpManagerNumPorts]` | `Fw.DpSend` | Ports for receiving filled data product buffers from a client component | SVC-DPMANAGER-003 |
| `productSendOut` | `output [DpManagerNumPorts]` | `Fw.BufferSend` | Ports for sending filled data product buffers to a downstream component | SVC-DPMANAGER-003 |
| `timeGetOut` | `time get` | `Fw.Time` | Time get port | - |
| `tlmOut` | `telemetry` | `Fw.Tlm` | Telemetry port | SVC-DPMANAGER-004 |
| `eventOut` | `event` | `Fw.Log` | Event port | - |
| `textEventOut` | `text event` | `Fw.LogText` | Text event port | - |
| `cmdIn` | `command recv` | `Fw.Cmd` | Receives commands | - |
| `cmdRegIn` | `command reg` | `Fw.CmdReg` | Registers commands with the dispatcher | - |
| `cmdResponseOut` | `command resp` | `Fw.CmdResponse` | Sends command responses | - |

### 3.3. State

`DpManager` maintains the following state:

1. `numSuccessfulAllocations (U32)`: The number of successful buffer
   allocations.

1. `numFailedAllocations (U32)`: The number of failed buffer allocations.

1. `numDataProducts (U32)`: The number of data products handled.

1. `numBytes (U64)`: The number of bytes handled.

### 3.4. Configuration and Setup

#### 3.4.1. Compile-Time Setup

The configuration constant [`DpManagerNumPorts`](../../../default/config/AcConstants.fpp)
specifies the number of ports for
requesting data product buffers and for sending filled data products.

#### 3.4.2. Runtime Setup

No special runtime setup is required.

### 3.5. Port Handlers

#### 3.5.1. schedIn

The handler for this port sends out the state variables as telemetry.

#### 3.5.2. productGetIn

This handler receives a port number `portNum`, a container ID `id`, a requested
buffer size `size`, and a mutable reference to a buffer `B`.
It does the following:

1. Set `status = getBuffer(portNum, id, size, B)`.

1. Return `status`.

#### 3.5.3. productRequestIn

This handler receives a port number `portNum`, a container ID `id` and a
requested buffer size `size`.
It does the following:

1. Initialize a local variable `B` with an invalid buffer.

1. Set `status = getBuffer(portNum, id, size, B)`.

1. Send `(id, B, status)` on port `portNum` of `productResponseOut`.

#### 3.5.4. productSendIn

This handler receives a port number `portNum`, a data product ID `I` and a
buffer `B`.
It does the following:

1. Update `numDataProducts` and `numBytes`.

1. Send `B` on port `portNum` of `productSendOut`.

### 3.6. Helper Methods

<a name="getBuffer"></a>
#### 3.6.1. getBuffer

This function receives a port number `portNum`, a container ID `id`, a
requested buffer size `size`, and a mutable reference to a buffer `B`.
It does the following:

1. Set `status = FAILURE`.

1. Set `B = bufferGetOut_out(portNum, size)`.

1. If `B` is valid, then atomically increment `numSuccessfulAllocations` and
   set `status = SUCCESS`.

1. Otherwise atomically increment `numFailedAllocations` and emit a warning event.

1. Return `status`.

<a name="ground_interface"></a>
## 4. Ground Interface

### 4.1. Commands

| Command | Kind | Description | Requirements |
|---|---|---|---|
| `CLEAR_EVENT_THROTTLE` | `async` | Clear event throttling | - |

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

| Channel | Type | Description | Requirements |
|---|---|---|---|
| `NumSuccessfulAllocations` | `U32` | The number of successful buffer allocations | SVC-DPMANAGER-004 |
| `NumFailedAllocations` | `U32` | The number of failed buffer allocations | SVC-DPMANAGER-004 |
| `NumDataProducts` | `U32` | Number of data products handled | SVC-DPMANAGER-004 |
| `NumBytes` | `U64` | Number of bytes handled | SVC-DPMANAGER-004 |

### 4.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `BufferAllocationFailed` | `warning high` | Buffer allocation failed | - |

## 5. Example Uses

<a name="top-diagrams"></a>
### 5.1. Topology Diagrams

The following topology diagrams show how to connect `Svc::DpManager`
to a client component, a buffer manager, and a data product writer.
The diagrams use the following instances:

* `bufferManager`: An instance of [`Svc::BufferManager`](../../BufferManager/docs/sdd.md).

* `dpManager`: An instance of `Svc::DpManager`.

* `dpWriter`: An instance of [`Svc::DpWriter`](../../DpWriter/docs/sdd.md).

* `producer`: A client component that produces data products.
`productRequestOut` is the special `product request` port.
`productRecvIn` is the special `product recv` port.

The connections shown use port zero for requesting, receiving,
and sending data product buffers.
If `DpManagerNumPorts` is greater than one, then you can also use other ports,
e.g., port one or port two.
That way you can use one `DpManager` instance to support multiple sets of
connections.

#### 5.1.1. Synchronously Getting Data Product Buffers

![Buffer Get](img/top/buffer-get.png)

#### 5.1.2. Asynchronously Requesting Data Product Buffers

![Buffer Request](img/top/buffer-request.png)

#### 5.1.3. Sending Data Products

![Product Send](img/top/product-send.png)

### 5.2. Sequence Diagrams

#### 5.2.1. Synchronously Getting a Data Product Buffer

```mermaid
sequenceDiagram
    activate producer
    producer->>dpManager: Request buffer [productGetIn]
    dpManager->>bufferManager: Request buffer B [bufferGetOut]
    bufferManager-->>dpManager: Return B
    dpManager->>dpManager: Store B into producer
    dpManager-->>producer: Return SUCCESS
    deactivate producer
```

#### 5.2.2. Asynchronously Requesting a Data Product Buffer

```mermaid
sequenceDiagram
    activate producer
    activate dpManager
    producer-)dpManager: Request buffer [productRequestIn]
    dpManager->>bufferManager: Request buffer B [bufferGetOut]
    bufferManager-->>dpManager: Return B
    dpManager-)producer: Send B [productResponseOut]
    deactivate dpManager
    deactivate producer
```

#### 5.2.3. Sending a Data Product

```mermaid
sequenceDiagram
    activate producer
    activate dpManager
    activate dpWriter
    producer-)dpManager: Send buffer B [productSendIn]
    dpManager-)dpWriter: Send B [productSendOut]
    dpWriter->>bufferManager: Deallocate B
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

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/DpManager/checks/index.html)
