# Drv::ByteStreamBufferAdapter

## 1. Introduction

The `Drv::ByteStreamBufferAdapter` is a passive component that serves as an adapter between two different driver interfaces in F´:

1. The `ByteStreamDriver` interface, which is used for sending and receiving streams of bytes
2. The `PassiveBufferDriver` interface, which is used for sending and receiving `Fw::Buffer` objects

This adapter component allows components that expect a `PassiveBufferDriver` interface to communicate with components that provide a `ByteStreamDriver` interface, bridging the gap between these two different models of data transfer.

## 2. Requirements

| Name | Description | Validation |
|------|-------------|------------|
| DRV-BSB-ADAPTER-001 | The component shall adapt the ByteStreamDriver interface to the PassiveBufferDriver interface | Unit Test |
| DRV-BSB-ADAPTER-002 | The component shall handle buffer ownership transfers between the two interfaces | Unit Test |
| DRV-BSB-ADAPTER-003 | The component shall monitor the ByteStreamDriver readiness state | Unit Test |
| DRV-BSB-ADAPTER-004 | The component shall emit events on error conditions | Unit Test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

![Component Drv.ByteStreamBufferAdapter](img/ByteStreamBufferAdapter.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `bufferIn` | `sync input` | `Fw.BufferSend` | Receives buffers from the client to send to the byte stream driver | DRV-BSB-ADAPTER-001 |
| `bufferInReturn` | `output` | `Fw.BufferSend` | Returns ownership of buffers received on `bufferIn` | DRV-BSB-ADAPTER-001, DRV-BSB-ADAPTER-002 |
| `bufferOut` | `output` | `Fw.BufferSend` | Sends buffers received from the byte stream driver to the client | DRV-BSB-ADAPTER-001 |
| `bufferOutReturn` | `sync input` | `Fw.BufferSend` | Receives back ownership of buffers sent on `bufferOut` | DRV-BSB-ADAPTER-001, DRV-BSB-ADAPTER-002 |
| `byteStreamDriverReady` | `sync input` | `Drv.ByteStreamReady` | Receives ready signals from the byte stream driver | DRV-BSB-ADAPTER-001, DRV-BSB-ADAPTER-003 |
| `fromByteStreamDriver` | `sync input` | `Drv.ByteStreamData` | Receives data from the byte stream driver | DRV-BSB-ADAPTER-001 |
| `fromByteStreamDriverReturn` | `output` | `Fw.BufferSend` | Returns ownership of buffers received on `fromByteStreamDriver` | DRV-BSB-ADAPTER-001, DRV-BSB-ADAPTER-002 |
| `toByteStreamDriver` | `output` | `Drv.ByteStreamSend` | Sends data to the byte stream driver | DRV-BSB-ADAPTER-001 |
| `Log` | `event` | `Fw.Log` | Emits events | DRV-BSB-ADAPTER-004 |
| `LogText` | `text event` | `Fw.LogText` | Emits text events | - |
| `Time` | `time get` | `Fw.Time` | Gets time for event timestamps | - |

### 3.3. State

The component maintains a single state variable:

- `m_driverIsReady`: An atomic boolean that tracks whether the `ByteStreamDriver` is ready to receive data. Initialized to `false` and set to `true` when a ready signal is received from the driver.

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
| `DriverNotReady` | warning low | A buffer arrived on `bufferIn` before the driver signaled ready | DRV-BSB-ADAPTER-004 |
| `DataSendError` | warning low | The driver reported an error sending data | DRV-BSB-ADAPTER-004 |
| `DataReceiveError` | warning low | The driver reported an error receiving data | DRV-BSB-ADAPTER-004 |

## 5. Example Uses

A client sends a buffer through the adapter to the byte stream driver, then receives a buffer from the driver:

```mermaid
sequenceDiagram
    participant Client as PassiveBufferDriver client
    participant Adapter as ByteStreamBufferAdapter
    participant Driver as Byte stream driver
    Driver->>Adapter: byteStreamDriverReady
    Client->>Adapter: bufferIn
    Adapter->>Driver: toByteStreamDriver
    Driver-->>Adapter: ByteStreamStatus
    opt status is not OP_OK
        Note over Adapter: event DataSendError
    end
    Adapter->>Client: bufferInReturn
    Driver->>Adapter: fromByteStreamDriver (status OP_OK)
    Adapter->>Client: bufferOut
    Client->>Adapter: bufferOutReturn
    Adapter->>Driver: fromByteStreamDriverReturn
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| `SEND_RETRY` means the send should be retried (the [byte stream driver model](../../ByteStreamDriverModel/docs/sdd.md)) | The adapter does not retry: any status other than `OP_OK` emits `DataSendError`, the data is dropped and the buffer is returned on `bufferInReturn` |

### Assumptions

The design of `ByteStreamBufferAdapter` assumes the following:

1. The byte stream driver will properly signal ready status before accepting data.
2. Buffer ownership follows the standard Return-To-Sender pattern: buffers are owned by the receiver until returned.
3. The byte stream driver operates correctly and returns buffers sent to it when it is done processing.

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Drv/ByteStreamBufferAdapter/checks/index.html)
