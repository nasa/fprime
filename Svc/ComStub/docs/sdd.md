# Svc::ComStub (Passive Component)

## 1. Introduction

`Svc::ComStub` is a passive component.

`Svc::ComStub` is an example  F´ component implementing the
[communication adapter interface](../../../docs/reference/communication-adapter-interface.md) required
to work with F´ communication components. Projects would typically switch this component out for a
radio manager component. The purpose of ComStub is to implement the communication adapter interface by delegating
to a [`Drv.ByteStreamDriver`](../../../Drv/Interfaces/docs/sdd.md) (e.g. `Drv.TcpClient` or `Drv.PosixUartDriver`) to send and receive data.

The `Svc::ComStub` is written to work with both `Drv.ByteStreamDriver` and `Drv.AsyncByteStreamDriver`. It will behave accordingly based on the connected ports:

1. If `drvSendOut` is connected, it will attempt synchronous sends
2. Else-If `drvAsyncSendOut` is connected, it will attempt asynchronous sends
3. If neither is connected and a send operation is attempted, it will assert

Projects and users may choose to replace this with a complete communication
implementation (i.e. a component managing a specific radio) once ready. As long as any communication implementation
implements the communication adapter interface it can drop in and work with the standard F´ uplink and downlink setup.

`Svc::ComStub` delegates to a `Drv.ByteStreamDriver` in order to send and receive data through the driver interface.

## 2. Requirements

| Requirement     | Description                                                                                                                 | Rationale                                                   | Verification Method |
|-----------------|-----------------------------------------------------------------------------------------------------------------------------|-------------------------------------------------------------|---------------------|
| SVC-COMSTUB-001 | `Svc::ComStub` shall accept `Fw::Buffer` for transmission and  pass them to a `Drv::ByteStreamSend` port                    | The comm interface must send `Fw::Buffer`s through a driver | Unit Test           |
| SVC-COMSTUB-002 | `Svc::ComStub` shall send a `Fw::Success::SUCCESS` signal via `comStatusOut` on `Drv::ByteStreamSend` success (in response to data received on `dataIn`) | Successful sends must notify any attached `Svc::ComQueue` per the [Communication Adapter Protocol](../../../docs/reference/communication-adapter-interface.md#communication-adapter-protocol)   | Unit Test           |
| SVC-COMSTUB-003 | `Svc::ComStub` shall send a `Fw::Success::FAILURE` signal via `comStatusOut` on `Drv::ByteStreamSend` failure | Failed sends must notify any attached `Svc::ComQueue` per the [Communication Adapter Protocol](../../../docs/reference/communication-adapter-interface.md#communication-adapter-protocol)       | Unit Test           |
| SVC-COMSTUB-004 | `Svc::ComStub` shall retry sending to `Drv::ByteStreamSend` on `Drv::ByteStreamSend` retry                                  | Sends indicating `RETRY` should be retried.                 | Unit Test           |
| SVC-COMSTUB-005 | `Svc::ComStub` shall pass-through `Fw::Buffer` from a  `Drv::ByteStreamRead` on `Drv::ByteStreamSend` success               | A Comm interface must receive `Fw::Buffer`s from a driver   | Unit Test           |
| SVC-COMSTUB-006 | `Svc::ComStub` shall emit exactly one `Fw::Success::SUCCESS` via `comStatusOut` on start-up / driver connection to initiate data flow | Initial SUCCESS is required to start the [Communication Queue Protocol](../../../docs/reference/communication-adapter-interface.md#communication-queue-protocol)   | Unit Test           |
| SVC-COMSTUB-007 | `Svc::ComStub` shall emit exactly one `Fw::Success::SUCCESS` via `comStatusOut` after a driver reconnection following a previous failure to indicate recovery | Recovery SUCCESS resumes data flow per the [Communication Adapter Protocol](../../../docs/reference/communication-adapter-interface.md#communication-adapter-protocol)   | Unit Test           | 

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

![Component Svc.ComStub](img/ComStub.svg)

The diagram below shows the `Svc::ComStub` port interface. `Svc::ComStub` is a basic *Communication Adapter* and can be
used alongside the other F´ communication components (`Svc::Framer`, `Svc::Deframer`, `Svc::ComQueue`). 

**Svc::ComStub Uplink and Downlink Interface**

![`Svc::ComStub` as Communication Adapter](./img/com-adapter.png)

`Svc::ComStub` implements the
[communication adapter interface](../../../docs/reference/communication-adapter-interface.md) by
delegation to a `Drv::ByteStreamDriverModel` as a way to transmit data and receive data. Other communication
adapter implementations may follow-suite.

![`Svc::ComStub` to `Drv::ByteStreamDriverModel`](./img/byte-stream.png)

### 3.2. Ports

`ComStub` has the following ports.  The first three ports are required for the communication adapter interface, the
second three are because the implementation delegates to a `Drv.ByteStreamDriverModel`. Only the communication adapter
interfaces ports are required for replacements to `Svc::ComStub`, however; a `Drv.ByteStreamDriverModel` ports may still
be useful

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `dataIn` | `sync input` | `Svc.ComDataWithContext` | Port receiving `Fw::Buffer`s for transmission out `drvSendOut` | SVC-COMSTUB-001, SVC-COMSTUB-002, SVC-COMSTUB-003, SVC-COMSTUB-004 |
| `comStatusOut` | `output` | `Fw.SuccessCondition` | Port indicating success or failure to attached `Svc::ComQueue` | SVC-COMSTUB-002, SVC-COMSTUB-003, SVC-COMSTUB-006, SVC-COMSTUB-007 |
| `dataOut` | `output` | `Svc.ComDataWithContext` | Port providing received `Fw::Buffers` to the broader application (typically a Deframer) | SVC-COMSTUB-005 |
| `dataReturnOut` | `output` | `Svc.ComDataWithContext` | Port returning ownership of data that came in on `dataIn` | - |
| `dataReturnIn` | `sync input` | `Svc.ComDataWithContext` | Port receiving back ownership of buffer sent out on `dataOut` | - |
| `drvConnected` | `sync input` | `Drv.ByteStreamReady` | Port called when the underlying driver has connected | SVC-COMSTUB-006, SVC-COMSTUB-007 |
| `drvReceiveIn` | `sync input` | `Drv.ByteStreamData` | Port receiving `Fw::Buffers` from underlying communications bus driver | SVC-COMSTUB-005 |
| `drvSendOut` | `output` | `Drv.ByteStreamSend` | Port providing received `Fw::Buffers` to the underlying communications bus driver | SVC-COMSTUB-001, SVC-COMSTUB-002, SVC-COMSTUB-003, SVC-COMSTUB-004 |
| `drvReceiveReturnOut` | `output` | `Fw.BufferSend` | Port returning ownership of buffer that came in on `drvReceiveIn` | - |
| `drvAsyncSendOut` | `output` | `Fw.BufferSend` | Port sending `Fw::Buffers` to an asynchronous byte stream driver | - |
| `drvAsyncSendReturnIn` | `sync input` | `Drv.ByteStreamData` | Port receiving status and ownership of buffer sent out on `drvAsyncSendOut` | - |

**Communication Adapter Interface Ports** are `dataIn`, `comStatusOut`, `dataOut`, `dataReturnOut` and `dataReturnIn`; **Byte Stream Driver Model Ports** are `drvConnected`, `drvReceiveIn`, `drvSendOut`, `drvReceiveReturnOut`, `drvAsyncSendOut` and `drvAsyncSendReturnIn`.

### 3.3. State

`Svc::ComStub` stores a boolean `m_reinitialize` indicating when it should send `Fw::Success::SUCCESS` in
response to a driver reconnection event. This implements the [Communication Adapter Protocol](../../../docs/reference/communication-adapter-interface.md#communication-adapter-protocol): the initial/recovery `Fw::Success::SUCCESS` initiates or resumes data flow from `Svc::ComQueue`. It also keeps
track of a `m_retry_count` to limit the number of retries on an attempt to send data.

### 3.4. Configuration and Setup

The retry limit is the constant `RETRY_LIMIT` in [`ComStub.hpp`](../ComStub.hpp):

```c++
const FwIndexType RETRY_LIMIT = 10;
```

### 3.5. Port Handlers

#### dataIn

The `dataIn` port handler receives an `Fw::Buffer` from the F´ system for transmission to the ground. Typically, it
is connected to the output of the `Svc::Framer` component. In this `Svc::ComStub` implementation, it passes this
`Fw::Buffer` directly to the `drvSendOut` port. It will retry when that port responds with a `RETRY` request. Otherwise, 
 the `comStatusOut` port will be invoked to indicate success or failure. Retry attempts are limited; when the limit is
exceeded, a message is logged via `Fw::Logger` and `Fw::Success::FAILURE` is emitted on `comStatusOut`.
On `OTHER_ERROR` or retry exhaustion the buffer is returned on `dataReturnOut` without retransmission and no further
sends occur until `drvConnected` is invoked (see the [Ready](../../../Drv/ByteStreamDriverModel/docs/sdd.md#ready) section
of the byte stream driver model).

#### drvConnected

This port receives the connected signal from the driver and responds with exactly one `Fw::Success::SUCCESS` invocation to the
`comStatusOut` port. This initiates data flow from `Svc::ComQueue` at start-up, or resumes data flow after a previous failure when the driver reconnects. This is one of the three valid contexts for `Fw::Success::SUCCESS` as defined in the [Communication Adapter Protocol](../../../docs/reference/communication-adapter-interface.md#communication-adapter-protocol).

#### drvReceiveIn

The `drvReceiveIn` handler receives data read from the driver and supplies it out the `dataOut` port. It is usually
connected to the `Svc::Deframer` component

#### dataReturnIn

The `dataReturnIn` handler receives back ownership of buffers sent out on `dataOut` and returns them to the driver
via `drvReceiveReturnOut`.

#### drvAsyncSendReturnIn

The `drvAsyncSendReturnIn` handler receives the send status and buffer ownership from an asynchronous driver send.
On `RETRY` status it resends the buffer on `drvAsyncSendOut` up to the retry limit; otherwise it returns the buffer
via `dataReturnOut` and reports success or failure on `comStatusOut`.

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

The diagram below shows a driver connection, one downlink send through a synchronous driver, and one uplink receive.

```mermaid
sequenceDiagram
    participant Down as Downlink stack
    participant Stub as Svc.ComStub
    participant Drv as Byte stream driver
    participant Up as Uplink stack
    Note over Stub,Drv: Driver connects
    Drv->>Stub: drvConnected
    Stub->>Down: comStatusOut (SUCCESS)
    Note over Down,Drv: Downlink
    Down->>Stub: dataIn (buffer, context)
    loop while SEND_RETRY, up to RETRY_LIMIT
        Stub->>Drv: drvSendOut (buffer)
        Drv-->>Stub: ByteStreamStatus
    end
    Stub->>Down: dataReturnOut (buffer, context)
    Stub->>Down: comStatusOut (SUCCESS on OP_OK, else FAILURE)
    Note over Stub,Up: Uplink
    Drv->>Stub: drvReceiveIn (buffer, OP_OK)
    Stub->>Up: dataOut (buffer, empty context)
    Up->>Stub: dataReturnIn (buffer, context)
    Stub->>Drv: drvReceiveReturnOut (buffer)
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| After a failure no further sends occur until `drvConnected` is invoked | `ComStub` does not refuse the send itself: a `dataIn` call before `drvConnected` (at start-up or after a failure) asserts when `comStatusOut` is connected |
| One retry limit, `RETRY_LIMIT` = 10 | The synchronous path makes at most 10 sends in total; the asynchronous path makes the first send plus up to 10 retries |

### Assumptions

Using `Svc::ComStub` assumes that the driver layer (e.g. `Drv::TcpClient`) provides all capability needed to establish
communications. For example, a project can communicate over raw tcp rather than requiring additional protocol on top of
tcp.

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/ComStub/checks/index.html)
