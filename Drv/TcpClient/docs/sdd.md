# Drv::TcpClient TCP Client Component

## 1. Introduction

`Drv::TcpClient` is a passive component.

The TCP client component bridges the byte stream driver model interface to a remote TCP server to which this tcp client
connects and sends/receives bytes. It implements the callback formation (shown below) using a thread to receive data
and producing the callback port call.

For more information on the supporting TCP implementation see: Drv::TcpClientSocket.
For more information on the ByteStreamModelDriver see: [`Drv::ByteStreamDriverModel`](../../ByteStreamDriverModel/docs/sdd.md).

## 2. Requirements

| Name | Description | Validation |
|---|---|---|
| TCP-CLIENT-COMP-001 | The tcp client component shall implement the ByteStreamDriverModel  | inspection |
| TCP-CLIENT-COMP-002 | The tcp client component shall provide a read thread | unit test |
| TCP-CLIENT-COMP-003 | The tcp client component shall provide bidirectional communication with a tcp server | unit test |
| TCP-CLIENT-COMP-004 | The component shall write the bytes of each `send` buffer to the socket in order until all are written or `send` returns a Table 1 status other than `OP_OK`. | Unit Test |
| TCP-CLIENT-COMP-005 | The component shall return the Table 1 status from each `send` call. | Unit Test (`OP_OK`), Inspection (other statuses) |
| TCP-CLIENT-COMP-006 | The component shall output the bytes of each socket read on `recv`. | Unit Test |
| TCP-CLIENT-COMP-007 | The component shall output the Table 2 status and buffer size on each `recv` call. | Unit Test (`OP_OK`), Inspection (other statuses) |
| TCP-CLIENT-COMP-008 | The component shall call `ready` each time the socket opens. | Unit Test |
| TCP-CLIENT-COMP-009 | The component shall pass each `recvReturnIn` buffer to `deallocate`. | Unit Test |
| TCP-CLIENT-COMP-010 | The component shall request each receive buffer on `allocate` with the `configure` `buffer_size`. | Inspection |
| TCP-CLIENT-COMP-011 | The component shall connect to the IPv4 address and port passed to `configure`. | Unit Test |
| TCP-CLIENT-COMP-012 | The component shall return `SOCK_INVALID_IP_ADDRESS` from `open` for an unparsable IPv4 address. | Inspection |
| TCP-CLIENT-COMP-013 | The component shall set the `configure` send timeout on the socket, except on VxWorks. | Integration Test |
| TCP-CLIENT-COMP-014 | The component shall retry a failed socket open after `SOCKET_RETRY_INTERVAL` while automatic open is enabled. | Inspection |
| TCP-CLIENT-COMP-015 | The component shall open the socket only through `open` while automatic open is disabled. | Unit Test |

Table 1: `send` return status

| Status | Returned when |
|---|---|
| `OP_OK` | Every byte of the buffer was written to the socket, or the buffer size was 0 |
| `SEND_RETRY` | The socket send reported `EAGAIN` or `EWOULDBLOCK`, or bytes remained unwritten after `SOCKET_MAX_ITERATIONS` attempts |
| `OTHER_ERROR` | Every other outcome, including a socket that is not open and, with automatic open enabled, did not reopen within the 1 s reconnect wait |

Table 2: `recv` status

| Status | Sent when | Buffer size |
|---|---|---|
| `OP_OK` | The socket read succeeded | Number of bytes read |
| `RECV_NO_DATA` | The socket read reported no data available (`EAGAIN` or `EWOULDBLOCK`) | 0 |
| `OTHER_ERROR` | Every other read outcome | 0 |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

The TcpClient component implements the design specified by the [`Drv::ByteStreamDriverModel`](../../ByteStreamDriverModel/docs/sdd.md).

### 3.1. Component Diagram

![Component Drv.TcpClient](img/TcpClient.svg)

Special ports: none.

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `ready` | `output` | `Drv.ByteStreamReady` | Signal that the socket has connected | TCP-CLIENT-COMP-001, TCP-CLIENT-COMP-008 |
| `recv` | `output` | `Drv.ByteStreamData` | Deliver received bytes with receive status | TCP-CLIENT-COMP-001, TCP-CLIENT-COMP-003, TCP-CLIENT-COMP-006, TCP-CLIENT-COMP-007 |
| `send` | `guarded input` | `Drv.ByteStreamSend` | Send bytes to the TCP server | TCP-CLIENT-COMP-001, TCP-CLIENT-COMP-003, TCP-CLIENT-COMP-004, TCP-CLIENT-COMP-005 |
| `recvReturnIn` | `guarded input` | `Fw.BufferSend` | Take back buffers sent on `recv` | TCP-CLIENT-COMP-001, TCP-CLIENT-COMP-009 |
| `allocate` | `output` | `Fw.BufferGet` | Allocate the buffer for received data | TCP-CLIENT-COMP-010 |
| `deallocate` | `output` | `Fw.BufferSend` | Free buffers returned on `recvReturnIn` | TCP-CLIENT-COMP-009 |

### 3.3. State

State is held in the member variables declared in [`TcpClientComponentImpl.hpp`](../TcpClientComponentImpl.hpp).

### 3.4. Configuration and Setup

The remote address is set with the setup function `configure`:

```c++
SocketIpStatus configure(const char* const ipv4_address,
                         const U16 port,
                         const U32 send_timeout_seconds = SOCKET_SEND_TIMEOUT_SECONDS,
                         const U32 send_timeout_microseconds = SOCKET_SEND_TIMEOUT_MICROSECONDS,
                         FwSizeType buffer_size = 1024);
```

The setup behavior traces to the requirements as follows:

| Setup item | Behavior | Requirements |
|---|---|---|
| `start()` | Starts the receive thread | TCP-CLIENT-COMP-002 |
| `configure()` `ipv4_address`, `port` | Remote address the socket connects to | TCP-CLIENT-COMP-011 |
| `open()` | Returns `SOCK_INVALID_IP_ADDRESS` for an unparsable address | TCP-CLIENT-COMP-012 |
| `configure()` send timeout | Applied to the socket, except on VxWorks | TCP-CLIENT-COMP-013 |
| `setAutomaticOpen(true)` (default) | A failed open is retried after `SOCKET_RETRY_INTERVAL` | TCP-CLIENT-COMP-014 |
| `setAutomaticOpen(false)` | The socket opens only through `open()` | TCP-CLIENT-COMP-015 |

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

This component has no events.

## 5. Example Uses

The receive thread opens the socket and delivers received data; the client sends data on its own thread.

```mermaid
sequenceDiagram
    participant Client as Client component
    participant TcpClient
    participant Alloc as Buffer allocator
    participant Server as TCP server
    Note over TcpClient: receive thread opens the socket
    opt ready port connected
        TcpClient->>Client: ready()
    end
    loop while the receive thread runs
        TcpClient->>Alloc: allocate(size)
        Alloc-->>TcpClient: buffer
        Server-->>TcpClient: bytes (socket recv)
        TcpClient->>Client: recv(buffer, status)
        Client->>TcpClient: recvReturnIn(buffer)
        TcpClient->>Alloc: deallocate(buffer)
    end
    Client->>TcpClient: send(buffer)
    TcpClient->>Server: bytes (socket send)
    TcpClient-->>Client: ByteStreamStatus
```

### Usage

The Drv::TcpClientComponentImpl must be configured with the address of the remote connection using the `configure` method.
The sockets must also be opened to send and receive data using `open`. When the component is set to automatically open,
`open` is called via the first send or receive. Users declining to use automatic opening or who wish to control when open
initially happens should call `open` before any send or receive. 

Automatic opening is the default.  Call `setAutomaticOpen(false);` to disable this behavior.

Users desiring to receive via TCP should start the receive thread using `start`, may stop the thread using `stop` and may
wait for the thread to exit using `join`.

```c++
Drv::TcpClientComponentImpl comm = Drv::TcpClientComponentImpl("TCP Client");

bool constructApp(bool dump, U32 port_number, char* ipv4_address) {
    ...
    comm.configure(ipv4_address, port_number);
    ...
    if (ipv4_address != nullptr && port_number != 0) {
        Os::TaskString name("ReceiveTask");
        comm.start(name);
    }
}

void exitTasks() {
    ...
    comm.stop();
    (void) comm.join();
}
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| The driver invokes `ready` whenever sending becomes possible again after `OTHER_ERROR` or a run of `SEND_RETRY` (the [byte stream driver model](../../ByteStreamDriverModel/docs/sdd.md), Ready) | `ready` is invoked only when the socket opens; a send error that keeps the connection is not followed by `ready` |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

Component Development Checklist: [checklist.md](checklist.md)
