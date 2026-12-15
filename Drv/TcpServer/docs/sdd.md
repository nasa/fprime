# Drv::TcpServer Tcp Server Component

## 1. Introduction

`Drv::TcpServer` is a passive component.

The TCP server component bridges the byte stream driver model interface to a remote TCP client to which this tcp server
connects and sends/receives bytes. It implements the callback formation (shown below) using a thread to receive data
and producing the callback port call. Since it is a server, it must startup and listen for client connections. Designed
for single client communication, it does not permit a queue of connecting clients.

For more information on the supporting TCP implementation see: [Drv::TcpServerSocket](../../Ip/docs/sdd.md#drvtcpserversocket-class).
For more information on the ByteStreamModelDriver see: [Drv::ByteStreamDriverModel](../../ByteStreamDriverModel/docs/sdd.md).

## 2. Requirements

| Name | Description | Validation |
|---|---|---|
| TCP-SERVER-COMP-001 | The tcp server component shall implement the ByteStreamDriverModel  | inspection |
| TCP-SERVER-COMP-002 | The tcp server component shall provide a read thread | unit test |
| TCP-SERVER-COMP-003 | The tcp server component shall provide bidirectional communication with a tcp client | unit test |
| TCP-SERVER-COMP-004 | The component shall write the bytes of each `send` buffer to the client socket in order until all are written or `send` returns a Table 1 status other than `OP_OK`. | Unit Test |
| TCP-SERVER-COMP-005 | The component shall return the Table 1 status from each `send` call. | Unit Test (`OP_OK`), Inspection (other statuses) |
| TCP-SERVER-COMP-006 | The component shall output the bytes of each client socket read on `recv`. | Unit Test |
| TCP-SERVER-COMP-007 | The component shall output the Table 2 status and buffer size on each `recv` call. | Unit Test (`OP_OK`), Inspection (other statuses) |
| TCP-SERVER-COMP-008 | The component shall call `ready` each time it accepts a client connection. | Unit Test |
| TCP-SERVER-COMP-009 | The component shall pass each `recvReturnIn` buffer to `deallocate`. | Unit Test |
| TCP-SERVER-COMP-010 | The component shall request each receive buffer on `allocate` with the `configure` `buffer_size`. | Inspection |
| TCP-SERVER-COMP-011 | The component shall listen on the IPv4 address and port passed to `configure`. | Unit Test |
| TCP-SERVER-COMP-012 | The component shall report the operating-system-assigned port from `getListenPort` when configured with port 0. | Unit Test |
| TCP-SERVER-COMP-013 | The component shall return `SOCK_INVALID_IP_ADDRESS` from `configure` for an unparsable IPv4 address. | Inspection |
| TCP-SERVER-COMP-014 | The component shall hold at most one accepted client connection at a time. | Inspection |
| TCP-SERVER-COMP-015 | The component shall set the `configure` send timeout on each client socket, except on VxWorks. | Integration Test |
| TCP-SERVER-COMP-016 | The component shall retry a failed listen or accept after `SOCKET_RETRY_INTERVAL` while automatic open is enabled. | Inspection |
| TCP-SERVER-COMP-017 | The component shall accept a client only through `open` while automatic open is disabled. | Unit Test |

Table 1: `send` return status

| Status | Returned when |
|---|---|
| `OP_OK` | Every byte of the buffer was written to the socket, or the buffer size was 0 |
| `SEND_RETRY` | The socket send reported `EAGAIN` or `EWOULDBLOCK`, or bytes remained unwritten after `SOCKET_MAX_ITERATIONS` attempts |
| `OTHER_ERROR` | Every other outcome, including no connected client and, with automatic open enabled, none accepted within the 1 s reconnect wait |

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

The TcpServer component implements the design specified by the [`Drv::ByteStreamDriverModel`](../../ByteStreamDriverModel/docs/sdd.md).

### 3.1. Component Diagram

![Component Drv.TcpServer](img/TcpServer.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `ready` | `output` | `Drv.ByteStreamReady` | Signal that the client connection is open | TCP-SERVER-COMP-001, TCP-SERVER-COMP-008 |
| `recv` | `output` | `Drv.ByteStreamData` | Deliver received bytes and receive status | TCP-SERVER-COMP-001, TCP-SERVER-COMP-003, TCP-SERVER-COMP-006, TCP-SERVER-COMP-007 |
| `send` | `guarded input` | `Drv.ByteStreamSend` | Send bytes to the connected TCP client | TCP-SERVER-COMP-001, TCP-SERVER-COMP-003, TCP-SERVER-COMP-004, TCP-SERVER-COMP-005 |
| `recvReturnIn` | `guarded input` | `Fw.BufferSend` | Take back buffers sent on `recv` | TCP-SERVER-COMP-001, TCP-SERVER-COMP-009 |
| `allocate` | `output` | `Fw.BufferGet` | Allocate the buffer for received data | TCP-SERVER-COMP-010 |
| `deallocate` | `output` | `Fw.BufferSend` | Deallocate buffers returned on `recvReturnIn` | TCP-SERVER-COMP-009 |

### 3.3. State

State is held in the member variables declared in [`TcpServerComponentImpl.hpp`](../TcpServerComponentImpl.hpp).

### 3.4. Configuration and Setup

The listening address is set with the setup function `configure`:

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
| `start()` | Starts the receive thread | TCP-SERVER-COMP-002 |
| `configure()` `ipv4_address`, `port` | Address the server listens on | TCP-SERVER-COMP-011 |
| `getListenPort()` | Reports the port assigned by the operating system when `port` is 0 | TCP-SERVER-COMP-012 |
| `configure()` | Returns `SOCK_INVALID_IP_ADDRESS` for an unparsable address | TCP-SERVER-COMP-013 |
| Client connection | At most one accepted client at a time | TCP-SERVER-COMP-014 |
| `configure()` send timeout | Applied to each client socket, except on VxWorks | TCP-SERVER-COMP-015 |
| `setAutomaticOpen(true)` (default) | A failed listen or accept is retried after `SOCKET_RETRY_INTERVAL` | TCP-SERVER-COMP-016 |
| `setAutomaticOpen(false)` | A client is accepted only through `open()` | TCP-SERVER-COMP-017 |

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

### Usage

The Drv::TcpServer must be configured with the address of the remote connection using the `configure` method.
The `configure` method will also start the TCP server listening for remote connections. However, clients will not be accepted
until the connection is opened. Sockets are opened using `open`. When the component is set to automatically open,
`open` is called done via the first send or receive. Users declining to use automatic opening or who wish to control when
open initially happens should call `open` before any send or receive.  

Automatic opening is the default.  Call `setAutomaticOpen(false);` to disable this behavior.

Users desiring to receive via TCP should start the receive thread using `start`, may stop the thread using `stop` and may
wait for the thread to exit using `join`.

The Drv::TcpServerComponentImpl must be configured with the address of the remote connection, and the socket must be
open to begin. When the user calls `configure` the listening port of the TCP server is automatically connected and begins
listening for incoming connections.

When configured to automatically connect as is the default, the single queued client will be accepted on the first send
data call, or when the receive thread is started. Usually, the user runs the Drv::TcpServerComponentImpl's read thread
with automatic connection enabled, which will automatically accept the client connection.

`configure` must be called before any data is sent or received. `start` must be called for the component to receive data.


Users should call `stop` to stop the receive task and `join` to wait for it to exit.

Users turning off automatic connection must call `open` to open the connection.

```c++
Drv::TcpServerComponentImpl comm = Drv::TcpServerComponentImpl("TCP Server");

bool constructApp(bool dump, U32 port_number, char* ipv4_address) {
    ... configure 
    comm.configure(ipv4_address, port_number);
    ...
    Os::TaskString name("ReceiveTask");
    comm.start(name);
}

void exitTasks() {
    ...
    comm.stop();
    (void) comm.join();
}
```

The sequence below shows the read task receiving data and a client sending data.

```mermaid
sequenceDiagram
    participant Client as Byte stream client
    participant TcpServer
    participant Mgr as Buffer manager
    participant Remote as TCP client
    Note over TcpServer: configure() listens, start() starts the read task
    Remote->>TcpServer: connect
    opt ready port connected
        TcpServer->>Client: ready
    end
    loop read task, while running
        TcpServer->>Mgr: allocate (size)
        Mgr-->>TcpServer: Fw::Buffer
        Remote->>TcpServer: bytes
        Note over TcpServer: status is OP_OK, RECV_NO_DATA or OTHER_ERROR
        TcpServer->>Client: recv (buffer, status)
        Client->>TcpServer: recvReturnIn (buffer)
        TcpServer->>Mgr: deallocate (buffer)
    end
    Client->>TcpServer: send (buffer)
    TcpServer->>Remote: bytes
    TcpServer-->>Client: OP_OK, SEND_RETRY or OTHER_ERROR
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| The driver invokes `ready` whenever sending becomes possible again after `OTHER_ERROR` or a run of `SEND_RETRY` (the [byte stream driver model](../../ByteStreamDriverModel/docs/sdd.md), Ready) | `ready` is invoked only when a client connection is accepted; a send error that keeps the connection is not followed by `ready` |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

Component Development Checklist: [checklist.md](checklist.md)
