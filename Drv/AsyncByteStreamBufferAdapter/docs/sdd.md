# Drv::AsyncByteStreamBufferAdapter

## 1. Introduction

`Drv::AsyncByteStreamBufferAdapter` is a passive component.

`AsyncByteStreamBufferAdapter` is a passive F´ component that mediates between the `AsyncByteStreamDriver` interface and the `PassiveBufferDriver` interface. It enables asynchronous byte stream drivers to be used as passive buffer drivers by adapting the interfaces and managing buffer ownership transitions.

The component allows an asynchronous byte stream driver implementation to be transparently used by components that expect a passive buffer driver interface, providing flexibility in topology design.

## 2. Requirements

| Name | Description | Validation |
|------|-------------|------------|
| DRV-ASYNC-BSB-ADAPTER-001 | The component shall adapt the AsyncByteStreamDriver interface to the PassiveBufferDriver interface | Unit Test |
| DRV-ASYNC-BSB-ADAPTER-002 | The component shall handle buffer ownership transfers between the two interfaces | Unit Test |
| DRV-ASYNC-BSB-ADAPTER-003 | The component shall monitor the AsyncByteStreamDriver readiness state | Unit Test |
| DRV-ASYNC-BSB-ADAPTER-004 | The component shall emit events on error conditions | Unit Test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

![Component Drv.AsyncByteStreamBufferAdapter](img/AsyncByteStreamBufferAdapter.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `bufferIn` | `sync input` | `Fw.BufferSend` | Receives buffer to send to driver | DRV-ASYNC-BSB-ADAPTER-001 |
| `bufferInReturn` | `output` | `Fw.BufferSend` | Returns ownership of `bufferIn` buffer | DRV-ASYNC-BSB-ADAPTER-001, DRV-ASYNC-BSB-ADAPTER-002 |
| `bufferOut` | `output` | `Fw.BufferSend` | Forwards buffer received from driver | DRV-ASYNC-BSB-ADAPTER-001 |
| `bufferOutReturn` | `sync input` | `Fw.BufferSend` | Receives back ownership of `bufferOut` buffer | DRV-ASYNC-BSB-ADAPTER-001, DRV-ASYNC-BSB-ADAPTER-002 |
| `toByteStreamDriver` | `output` | `Fw.BufferSend` | Sends buffer to byte stream driver | DRV-ASYNC-BSB-ADAPTER-001 |
| `toByteStreamDriverReturn` | `sync input` | `Drv.ByteStreamData` | Receives send status and buffer ownership | DRV-ASYNC-BSB-ADAPTER-001, DRV-ASYNC-BSB-ADAPTER-002 |
| `fromByteStreamDriver` | `sync input` | `Drv.ByteStreamData` | Receives data and status from driver | DRV-ASYNC-BSB-ADAPTER-001 |
| `fromByteStreamDriverReturn` | `output` | `Fw.BufferSend` | Returns received buffer to the driver | DRV-ASYNC-BSB-ADAPTER-001, DRV-ASYNC-BSB-ADAPTER-002 |
| `byteStreamDriverReady` | `sync input` | `Drv.ByteStreamReady` | Receives driver ready signal | DRV-ASYNC-BSB-ADAPTER-001, DRV-ASYNC-BSB-ADAPTER-003 |
| `Log` | `event` | `Fw.Log` | Emits events | DRV-ASYNC-BSB-ADAPTER-004 |
| `LogText` | `text event` | `Fw.LogText` | Emits text events | - |
| `Time` | `time get` | `Fw.Time` | Gets time for event time tags | - |

### 3.3. State

`AsyncByteStreamBufferAdapter` maintains a single state variable:

* **m_driverIsReady**: An atomic boolean flag indicating whether the async byte stream driver is ready to accept data. Initialized to `false` and set to `true` when a ready signal is received from the driver.

### 3.4. Configuration and Setup

This component has no configuration constants and no setup function.

### 3.5. Port Handlers

The Ports table states what each handler does.

## 4. Ground Interface

### 4.1. Commands

This component has no commands.

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

This component has no telemetry.

### 4.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `DriverNotReady` | warning low | Driver not ready | DRV-ASYNC-BSB-ADAPTER-004 |
| `DataSendError` | warning low | Data Send | DRV-ASYNC-BSB-ADAPTER-004 |
| `DataReceiveError` | warning low | Data Receive | DRV-ASYNC-BSB-ADAPTER-004 |

## 5. Example Uses

The following sequence diagram shows a buffer sent to the driver and a buffer received from the driver, where the client implements `Drv.PassiveBufferDriverClient` and the driver implements `Drv.AsyncByteStreamDriver`:

```mermaid
sequenceDiagram
    participant C as Drv.PassiveBufferDriverClient
    participant A as Drv.AsyncByteStreamBufferAdapter
    participant D as Drv.AsyncByteStreamDriver
    D->>A: byteStreamDriverReady
    Note over A: m_driverIsReady = true
    C->>A: bufferIn
    A->>D: toByteStreamDriver
    D->>A: toByteStreamDriverReturn (OP_OK)
    A->>C: bufferInReturn
    D->>A: fromByteStreamDriver (OP_OK)
    A->>C: bufferOut
    C->>A: bufferOutReturn
    A->>D: fromByteStreamDriverReturn
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| `SEND_RETRY` means the send should be retried (the [byte stream driver model](../../ByteStreamDriverModel/docs/sdd.md)) | The adapter does not retry: any status other than `OP_OK` emits `DataSendError`, the data is dropped and the buffer is returned on `bufferInReturn` |

### Assumptions

The design of `AsyncByteStreamBufferAdapter` assumes the following:

1. The async byte stream driver will properly signal ready status before accepting data.
2. Buffer ownership follows the standard Return-To-Sender pattern: buffers are owned by the receiver until returned.
3. The async byte stream driver operates correctly and returns buffers sent to it when it is done processing.

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Drv/AsyncByteStreamBufferAdapter/checks/index.html)
