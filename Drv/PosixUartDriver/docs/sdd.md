# Drv::PosixUartDriver

## 1. Introduction

`Drv::PosixUartDriver` is a passive component.

The PosixUartDriver component provides a POSIX implementation of a UART (Universal Asynchronous Receiver-Transmitter) serial communication driver. It implements the byte stream driver model interface (see [`Drv.ByteStreamDriver`](../../Interfaces/ByteStreamDriver.fpp)) to enable serial communication with external devices through UART ports on POSIX systems.

The component wraps POSIX termios API functionality to provide configurable serial communication with support for various baud rates, flow control options, and parity settings. It implements bidirectional communication using a dedicated receive thread and synchronous send operations.

For more information on the ByteStreamDriverModel see: [`Drv::ByteStreamDriverModel`](../../ByteStreamDriverModel/docs/sdd.md).

## 2. Requirements

| Name | Description | Validation |
|---|---|---|
| POSIX-UART-COMP-001 | The PosixUartDriver component shall implement the Drv.ByteStreamDriver interface | inspection |
| POSIX-UART-COMP-002 | The PosixUartDriver component shall provide configurable baud rates from 9600 to 4MHz | inspection |
| POSIX-UART-COMP-003 | The PosixUartDriver component shall provide configurable flow control (none/hardware) | inspection |
| POSIX-UART-COMP-004 | The PosixUartDriver component shall provide configurable parity (none/odd/even) | inspection |
| POSIX-UART-COMP-005 | The PosixUartDriver component shall provide a dedicated read thread for receiving data | inspection |
| POSIX-UART-COMP-006 | The PosixUartDriver component shall report telemetry for bytes sent and received | inspection |
| POSIX-UART-COMP-007 | The PosixUartDriver component shall handle UART errors and report them via events | inspection |
| POSIX-UART-COMP-008 | The PosixUartDriver component shall support buffer allocation for receive operations | inspection |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

The PosixUartDriver component implements the design specified by the [`Drv.ByteStreamDriver`](../../Interfaces/ByteStreamDriver.fpp) interface.

### 3.1. Component Diagram

![Component Drv.PosixUartDriver](img/PosixUartDriver.svg)

Special ports: `Log` (event), `LogText` (text event), `Tlm` (telemetry), `Time` (time get).

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `ready` | `output` | `Drv.ByteStreamReady` | Signal that the device opened successfully | POSIX-UART-COMP-001 |
| `recv` | `output` | `Drv.ByteStreamData` | Deliver received bytes with read status | POSIX-UART-COMP-001 |
| `send` | `guarded input` | `Drv.ByteStreamSend` | Write the caller's buffer to the device | POSIX-UART-COMP-001 |
| `recvReturnIn` | `guarded input` | `Fw.BufferSend` | Take back buffers sent on `recv` | POSIX-UART-COMP-001 |
| `allocate` | `output` | `Fw.BufferGet` | Get a receive buffer in the read thread | POSIX-UART-COMP-008 |
| `deallocate` | `output` | `Fw.BufferSend` | Free buffers returned on `recvReturnIn` | POSIX-UART-COMP-008 |
| `run` | `sync input` | `Svc.Sched` | Write the byte-count telemetry channels | POSIX-UART-COMP-006 |
| `Log` | `event` | `Fw.Log` | Emit events | POSIX-UART-COMP-007 |
| `LogText` | `text event` | `Fw.LogText` | Emit text events | - |
| `Tlm` | `telemetry` | `Fw.Tlm` | Emit telemetry channels | POSIX-UART-COMP-006 |
| `Time` | `time get` | `Fw.Time` | Get time for events and telemetry | - |

### 3.3. State

State is held in the member variables declared in [`PosixUartDriver.hpp`](../PosixUartDriver.hpp).

### 3.4. Configuration and Setup

#### Device Parameters

| Parameter | Type | Description | Valid Values |
|-----------|------|-------------|--------------|
| device | const char* | Path to UART device | POSIX device path (e.g., "/dev/ttyUSB0") |
| baud | Drv::PosixUartDriver::UartBaudRate | Communication baud rate | See baud rate enumeration |
| fc | Drv::PosixUartDriver::UartFlowControl | Flow control setting | NO_FLOW, HW_FLOW |
| parity | Drv::PosixUartDriver::UartParity | Parity setting | PARITY_NONE, PARITY_ODD, PARITY_EVEN |
| allocationSize | FwSizeType | Receive buffer size | Positive integer (bytes) |

#### Baud Rate Options

The component supports the following baud rates:

| Enumeration | Numeric Value | Availability |
|-------------|---------------|--------------|
| BAUD_9600 | 9600 | All platforms |
| BAUD_19200 | 19200 | All platforms |
| BAUD_38400 | 38400 | All platforms |
| BAUD_57600 | 57600 | All platforms |
| BAUD_115K | 115200 | All platforms |
| BAUD_230K | 230400 | Platform-dependent |
| BAUD_460K | 460800 | Platform-dependent |
| BAUD_921K | 921600 | Platform-dependent |
| BAUD_1000K | 1000000 | Platform-dependent |
| BAUD_1152K | 1152000 | Platform-dependent |
| BAUD_1500K | 1500000 | Platform-dependent |
| BAUD_2000K | 2000000 | Platform-dependent |
| BAUD_2500K | 2500000 | Platform-dependent |
| BAUD_3000K | 3000000 | Platform-dependent |
| BAUD_3500K | 3500000 | Platform-dependent |
| BAUD_4000K | 4000000 | Platform-dependent |

A platform-dependent baud rate is in the `UartBaudRate` enumeration only when the platform `<termios.h>` defines its `B<rate>` constant, so code that names an unavailable rate does not compile. `open` asserts on a value outside the enumeration.

#### Flow Control Options

`HW_FLOW` sets `CRTSCTS` where the platform `<termios.h>` defines it, otherwise `IHFLOW | OHFLOW` (QNX). On a platform that defines neither, `open` with `HW_FLOW` emits `ConfigError` with step `SET_FLOW_CONTROL` and error `ENOTSUP` and returns `false`.

#### Thread Configuration

The receive thread can be configured with:

| Parameter | Type | Default | Description |
|-----------|------|---------|-------------|
| priority | FwTaskPriorityType | TASK_PRIORITY_DEFAULT | Thread priority |
| stackSize | Os::Task::ParamType | TASK_DEFAULT | Thread stack size |
| cpuAffinity | Os::Task::ParamType | TASK_DEFAULT | CPU affinity mask |

The setup behavior traces to the requirements as follows:

| Setup item | Behavior | Requirements |
|---|---|---|
| `open()` `baud` | Sets the baud rate from `UartBaudRate` | POSIX-UART-COMP-002 |
| `open()` `fc` | Sets flow control from `UartFlowControl` | POSIX-UART-COMP-003 |
| `open()` `parity` | Sets parity from `UartParity` | POSIX-UART-COMP-004 |
| `start()` | Starts the receive thread | POSIX-UART-COMP-005 |

### 3.5. Port Handlers

#### Send Operation

When data is sent via the `send` input port:

1. The component validates the file descriptor and buffer
2. Data is written to the UART device using the POSIX `write()` system call
3. Bytes sent counter is updated for telemetry
4. Status is returned indicating success or failure

#### Receive Operation

The receive operation runs in a separate thread:

1. A buffer is allocated from the buffer manager
2. The thread blocks on `read()` waiting for incoming data
3. Received data is packaged in the buffer and sent via `recv` output port
4. Bytes received counter is updated for telemetry
5. Errors are logged and reported via events

### 3.6. Architecture

The component consists of the following key elements:

- **UART Configuration**: Handles device opening, baud rate, flow control, and parity settings using POSIX termios API
- **Send Handler**: Synchronous transmission of data via the `send` port (guarded input port)
- **Receive Thread**: Asynchronous reception of data via a dedicated thread that calls the `recv` output port
- **Buffer Management**: Integration with F´ buffer allocation system for memory management
- **Telemetry Reporting**: Tracks and reports bytes sent and received statistics
- **Error Handling**: Comprehensive error detection and event reporting

### 3.7. Threading Model

The component uses a single dedicated thread for receive operations (`serialReadTaskEntry`). This thread:

- Runs continuously until `quitReadThread()` is called
- Allocates buffers for each receive operation
- Handles timeouts and errors gracefully
- Can be started with configurable priority and stack size

## 4. Ground Interface

### 4.1. Commands

This component has no commands.

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

The component reports the following telemetry:

| Channel | Type | Description | Requirements |
|---|---|---|---|
| `BytesSent` | FwSizeType | Total bytes transmitted | POSIX-UART-COMP-006 |
| `BytesRecv` | FwSizeType | Total bytes received | POSIX-UART-COMP-006 |

### 4.4. Events

The component generates the following events:

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `OpenError` | warning high | The device could not be opened | POSIX-UART-COMP-007 |
| `ConfigError` | warning high | The device was opened but a step of its configuration failed (reading or writing the terminal attributes, setting flow control, or setting the baud rate). The event carries the device, the step that failed (`ConfigStep`, below) and the `errno` of the failed call (`ENOTSUP` when the platform has no hardware flow control flags); the device is closed again and `open` returns `false`. | - |
| `WriteError` | warning high | Data transmission errors | POSIX-UART-COMP-007 |
| `ReadError` | warning high | Data reception errors | POSIX-UART-COMP-007 |
| `PortOpened` | activity high | Successful device configuration | - |
| `NoBuffers` | warning high | Buffer allocation failures | POSIX-UART-COMP-007 |
| `BufferTooSmall` | warning high | Declared in the model but never emitted. The driver reads at most the size of the buffer it allocated, so no buffer can be too small. The event is kept so that the dictionary does not change. | - |

| `ConfigStep` | Failed call |
|---|---|
| `GET_ATTRIBUTES` | `tcgetattr` on the opened device |
| `SET_READ_TIMEOUT` | `tcsetattr` writing the read timeout |
| `GET_FLOW_CONTROL` | `tcgetattr` before enabling hardware flow control |
| `SET_FLOW_CONTROL` | `tcsetattr` writing hardware flow control, or the platform has no hardware flow control flags (`ENOTSUP`) |
| `GET_LINE_SETTINGS` | `tcgetattr` before setting data bits, parity and baud rate |
| `SET_INPUT_BAUD` | `cfsetispeed` |
| `SET_OUTPUT_BAUD` | `cfsetospeed` |
| `SET_LINE_SETTINGS` | `tcsetattr` writing data bits, parity and baud rate |

## 5. Example Uses

The PosixUartDriver must be configured with device parameters before use. The typical usage pattern is:

1. **Open Device**: Configure the UART device with desired parameters
2. **Start Receive Thread**: Begin the receive thread for incoming data
3. **Send/Receive Data**: Use the ByteStreamDriverModel ports for communication
4. **Shutdown**: Stop the receive thread and close the device

### Configuration Example

The PosixUartDriver should be instantiated in the FPP topology and configured using separate functions following F´ patterns:

```cpp
// Configuration function - called during topology setup
void configureTopology() {
    // Open UART device with configuration
    bool success = uart.open("/dev/ttyUSB0",                    // Device path
                             Drv::PosixUartDriver::BAUD_115K,   // 115200 baud rate
                             Drv::PosixUartDriver::NO_FLOW,     // No flow control
                             Drv::PosixUartDriver::PARITY_NONE, // No parity
                             1024);                             // Buffer size
    if (!success) {
        // Handle configuration error
    }
    ...
}

// Startup function - called when starting tasks
void setupTopology() {
    // Start receive thread
    uart.start(UART_PRIORITY,           // Thread priority
               32 * 1024,               // Thread stack size
               Os::Task::TASK_DEFAULT); // Thread CPU affinity mask
}

// Shutdown function - called during teardown
void teardownTopology() {
    uart.quitReadThread();
    uart.join();
}
```

### Integration with Rate Groups

The component includes a `run` input port for telemetry reporting that should be connected to a rate group in the FPP topology:

```fpp
# In topology.fpp connections section
connections RateGroups {
  # Connect UART driver to rate group for telemetry
  rateGroup1Comp.RateGroupMemberOut[N] -> uart.run
}
```

### Sequence Diagram

The diagram shows one pass of the receive thread, a send, and a rate group cycle after `open()` has succeeded:

```mermaid
sequenceDiagram
    participant Client as Byte stream client
    participant Uart as PosixUartDriver
    participant Alloc as Buffer allocator
    participant Dev as UART device
    participant RG as Rate group
    Note over Uart: open() emits PortOpened
    Uart ->> Client: ready
    loop read thread until quitReadThread()
        Uart ->> Alloc: allocate
        Alloc -->> Uart: Fw.Buffer
        Uart ->> Dev: read()
        Dev -->> Uart: bytes received
        Uart ->> Client: recv (buffer, OP_OK)
        Client ->> Uart: recvReturnIn (buffer)
        Uart ->> Alloc: deallocate (buffer)
    end
    Client ->> Uart: send (buffer)
    Uart ->> Dev: write()
    Uart -->> Client: Drv.ByteStreamStatus OP_OK
    RG ->> Uart: run
    Note over Uart: telemetry BytesSent, BytesRecv
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| `ready` is invoked whenever sending becomes possible again ([byte stream driver model](../../ByteStreamDriverModel/docs/sdd.md)) | `ready` is invoked only when `open()` succeeds; a send error is not followed by `ready` |

## 7. Tests

This component has no unit tests.

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Drv/PosixUartDriver/checks/index.html)
