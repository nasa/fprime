# Svc::GenericHub Generic Hub Component

## 1. Introduction

`Svc::GenericHub` is a passive component.
The [`Svc::GenericHub`](../GenericHub.fpp) component implements the F´ hub
pattern. A hub makes logical F´ port connections span two deployments, address
spaces, processors, or other transport boundaries. A pair of hubs (GENHUB-004) multiplexes
many logical connections through a buffer-based transport:

```text
    FSW --> GenericHub --> Driver ~~> Driver --> GenericHub --> FSW
```

The `~~>` represents the deployment-to-deployment transport. It may be shared
memory, an inter-process channel, a network connection, or another mechanism.
The GenericHub is transport-independent; its driver interface operates on
`Fw::Buffer` objects.

For example, logical connections between components in deployments A and B:

```text
    A1 -->--+       +-->-- B1
            |       |
            HA ~~> HB
            |       |
    A2 -->--+       +-->-- B2
```

The driver paired with each hub must be a **buffer driver**: a combination of
components that sends and receives `Fw::Buffer` objects across the transport.
The reference implementation uses a `Drv::ByteStreamDriver` together with a
`Drv::ByteStreamBufferAdapter`. Other transport-specific drivers may be used
provided that they implement the buffer-driver interfaces described below.

## 2. Requirements

| Name | Description | Validation |
|---|---|---|
| GENHUB-001 | The GenericHub shall receive incoming port and buffer calls. | Unit test |
| GENHUB-002 | The GenericHub shall serialize incoming port and buffer calls to an output buffer-driver port. | Unit test |
| GENHUB-003 | The GenericHub shall deserialize incoming transport buffers to output port and buffer calls. | Unit test |
| GENHUB-004 | The GenericHub shall work with another GenericHub to send port and buffer calls. | Unit test |
| GENHUB-005 | The GenericHub shall forward command dispatches and command responses between deployments. | Unit test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

![Component Svc.GenericHub](img/GenericHub.svg)

The GenericHub has four interfaces:

1. ports from FSW into the hub for data that the hub sends;
2. ports from the hub into the buffer driver;
3. ports from the buffer driver into the hub; and
4. ports from the hub into FSW for received data.

The hub is bidirectional. The input configuration on one hub must be parallel
with the output configuration on its peer, and vice versa. A serial port call
is serialized by value; an `Fw::Buffer` is copied or transferred according to
the buffer lifecycle described later. A pointer must never be passed through
the hub: a pointer is meaningful only in the address space that allocated the
pointed-to object.

### 3.2. Ports

The table below lists every port in the FPP model with its kind and array size. `allocate` and `deallocate` come from the imported `Svc.BufferAllocation` interface, `toBufferDriver` and `toBufferDriverReturn` from `Drv.PassiveBufferDriverClientSend`, and `fromBufferDriver` and `fromBufferDriverReturn` from `Drv.PassiveBufferDriverClientRecv`. The component has no special ports.

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `eventIn` | `sync input` | `Fw.Log` | Sends an event to the remote deployment. Use case: Send an event to the remote hub. | GENHUB-001, GENHUB-002 |
| `tlmIn` | `sync input` | `Fw.Tlm` | Sends a telemetry value to the remote deployment. Use case: Send a telemetry value to the remote hub. | GENHUB-001, GENHUB-002 |
| `serialIn` | `sync input [GenericHubCfg.NumSerialInputPorts]` | `serial` | Sends typed, by-value serialized port calls. Do not connect ports that emit `Fw.Buffer`; use `bufferIn` for those. Use case: Send a serialized port call to remote hub. | GENHUB-001, GENHUB-002 |
| `bufferIn` | `sync input [GenericHubCfg.NumBufferInputPorts]` | `Fw.BufferSend` | Sends buffer data to the remote deployment. The hub copies the data and returns the incoming buffer. Use case: Send buffer data to the remote hub. | GENHUB-001, GENHUB-002 |
| `bufferInReturn` | `output [GenericHubCfg.NumBufferInputPorts]` | `Fw.BufferSend` | Returns buffers received on `bufferIn` to their senders. It must match `bufferIn`. Use case: Return `bufferIn` buffers to their senders. | - |
| `cmdDispIn` | `sync input [CmdDispatcherSequencePorts]` | `Fw.Com` | Accepts a command forwarded by a command splitter. Use case: Send a command to the remote hub. | GENHUB-001, GENHUB-002, GENHUB-005 |
| `cmdRespOut` | `output [CmdDispatcherSequencePorts]` | `Fw.CmdResponse` | Emits a command response received from the remote hub. Use case: Emit a command response from remote hub. | GENHUB-005 |
| `allocate` | `output` | `Fw.BufferGet` | Requests an output buffer from the buffer manager. Use case: Allocate a transport buffer per outgoing message. | GENHUB-002 |
| `deallocate` | `output` | `Fw.BufferSend` | Returns an output buffer to the buffer manager. Use case: Deallocate transport buffers returned by the driver. | - |
| `toBufferDriver` | `output` | `Fw.BufferSend` | Sends a serialized message buffer to the driver. Use case: Send a serialized message to the driver. | GENHUB-002 |
| `toBufferDriverReturn` | `sync input` | `Fw.BufferSend` | Receives ownership back when the driver returns a sent buffer. Use case: Take back buffers sent on `toBufferDriver`. | - |
| `fromBufferDriver` | `sync input` | `Fw.BufferSend` | Receives a serialized message buffer from the driver. Use case: Receive a serialized message from the driver. | GENHUB-003 |
| `fromBufferDriverReturn` | `output` | `Fw.BufferSend` | Returns a received buffer to the driver after the hub and its receiver are done with it. Use case: Return received buffers to the driver. | - |
| `eventOut` | `output` | `Fw.Log` | Emits a received event. Use case: Emit an event received from remote hub. | GENHUB-003 |
| `tlmOut` | `output` | `Fw.Tlm` | Emits a received telemetry value. Use case: Emit telemetry received from the remote hub. | GENHUB-003 |
| `serialOut` | `output [GenericHubCfg.NumSerialOutputPorts]` | `serial` | Emits a received typed, by-value port call. Use case: Emit a port call received from remote hub. | GENHUB-003 |
| `bufferOut` | `output [GenericHubCfg.NumBufferOutputPorts]` | `Fw.BufferSend` | Emits a received buffer with metadata adjusted to the payload. Use case: Emit a buffer received from remote hub. | GENHUB-003 |
| `bufferOutReturn` | `sync input [GenericHubCfg.NumBufferOutputPorts]` | `Fw.BufferSend` | Returns a buffer emitted on `bufferOut`. It must match `bufferOut`. Use case: Take back buffers sent on `bufferOut`. | - |
| `cmdDispOut` | `output [CmdDispatcherSequencePorts]` | `Fw.Com` | Forwards a received command to the local command dispatcher. Use case: Forward a received command to local dispatcher. | GENHUB-005 |
| `cmdRespIn` | `sync input [CmdDispatcherSequencePorts]` | `Fw.CmdResponse` | Accepts a response from the local command dispatcher for transport back to the remote hub. Use case: Send a command response to remote hub. | GENHUB-001, GENHUB-002, GENHUB-005 |

#### Port catalog

#### FSW to hub: send interface

These ports accept data from the local deployment and serialize it for the
remote hub.

Typical connections include:

```text
eventProducer.eventOut       -> genericHub.eventIn
telemetryProducer.tlmOut     -> genericHub.tlmIn
valueProducer.valueOut[0]    -> genericHub.serialIn[0]
bufferProducer.bufferOut      -> genericHub.bufferIn[0]
genericHub.bufferInReturn[0]  -> bufferProducer.bufferIn
commandSplitter.RemoteCmd[0] -> genericHub.cmdDispIn[0]
genericHub.cmdRespOut[0]      -> commandSplitter.seqCmdStatus[0]
```

#### Hub to buffer driver: send interface

The hub sends serialized messages through the buffer driver using imported
interfaces:

The usual connections are:

```text
genericHub.allocate          -> bufferManager.bufferGetCallee
genericHub.toBufferDriver    -> bufferDriver.bufferIn
bufferDriver.bufferInReturn  -> genericHub.toBufferDriverReturn
genericHub.deallocate        -> bufferManager.bufferSendIn
```

`allocate` and `deallocate` come from `Svc.BufferAllocation`.
`toBufferDriver` and `toBufferDriverReturn` come from
`Drv.PassiveBufferDriverClientSend`.

#### Buffer driver to hub: receive interface

These ports come from `Drv.PassiveBufferDriverClientRecv`:

```text
bufferDriver.bufferOut             -> genericHub.fromBufferDriver
genericHub.fromBufferDriverReturn -> bufferDriver.bufferOutReturn
```

#### Hub to FSW: receive interface

These ports deserialize a message received from the remote hub and invoke the
corresponding local FSW port.

Typical connections include:

```text
genericHub.eventOut                -> eventManager.eventIn
genericHub.tlmOut                  -> tlmDb.tlmIn
genericHub.serialOut[0]            -> valueConsumer.valueIn[0]
genericHub.bufferOut[0]            -> bufferConsumer.bufferIn
bufferConsumer.bufferInReturn     -> genericHub.bufferOutReturn[0]
genericHub.cmdDispOut[0]           -> commandDispatcher.seqCmdBuff[0]
commandDispatcher.seqCmdStatus[0] -> genericHub.cmdRespIn[0]
```

### 3.3. State

GenericHub is passive and keeps no state between calls. Each handler runs on
its caller's thread, and several producers may be in the send path at once, so
the component connected to `toBufferDriver` must accept concurrent calls (for
example, the asynchronous inputs of `Svc::ComQueue`).

### 3.4. Configuration and Setup

The default GenericHub configuration is defined in
`default/config/GenericHubCfg.fpp`:

```text
Svc.GenericHubCfg.NumSerialInputPorts  = 10
Svc.GenericHubCfg.NumBufferInputPorts  = 10
Svc.GenericHubCfg.NumSerialOutputPorts = 10
Svc.GenericHubCfg.NumBufferOutputPorts = 10
```

The command ports use the framework constant
`CmdDispatcherSequencePorts`, defined in `default/config/AcConstants.fpp`
and set to `5` by default.

Both deployments must use matching settings. In particular, the inputs on hub
A must match the outputs on hub B, and the outputs on hub A must match the
inputs on hub B. The port index is part of the serialized message, so the
corresponding arrays must be wired in parallel.

The serialized message carries no version field. Both deployments must also use
the same serialized framework types and limits, including `FwBuffSizeType`,
`FwOpcodeType`, `FwEventIdType`, `FwChanIdType`, the `Fw::Time` fields, and
`FW_COM_BUFFER_MAX_SIZE`. GenericHub requires `FW_PORT_SERIALIZATION`.

To use the event and telemetry pattern connections, include the hub in the
corresponding topology specifiers:

```text
event connections instance hub
telemetry connections instance hub
```

### 3.5. Port Handlers

#### Message framing and behavior

Every message sent to the buffer driver has this outer framing:

1. a `U32` message-type discriminator;
2. a `U32` port index;
3. an `FwBuffSizeType` payload size; and
4. the payload bytes.

The hub allocates enough space for these fields and the payload, serializes the
fields in that order, sets the buffer size to the serialized size, and emits
the buffer on `toBufferDriver`. On receipt, the hub validates the type,
deserializes the port and payload size, checks that the payload size matches
the received buffer, and dispatches according to the message type.

| Message type | Payload and behavior |
|---|---|
| Serial (`HUB_TYPE_PORT`) | The payload is the serialized by-value argument list for `serialIn`. The receiver wraps the payload in an `Fw::ExternalSerializeBuffer` and invokes the matching `serialOut` port. |
| Buffer (`HUB_TYPE_BUFFER`) | The sender copies the incoming buffer data into a newly allocated transport buffer. The receiver adjusts the received buffer metadata to the payload and emits it on the matching `bufferOut` port. |
| Event (`HUB_TYPE_EVENT`) | The payload contains the event ID, time tag, severity, and `Fw::LogBuffer` arguments. The receiver deserializes these values and invokes `eventOut`. |
| Telemetry (`HUB_TYPE_CHANNEL`) | The payload contains the channel ID, time tag, and `Fw::TlmBuffer` value. The receiver deserializes these values and invokes `tlmOut`. |
| Command dispatch (`HUB_TYPE_CMD_DISP`) | The payload contains the serialized `Fw::ComBuffer` command data followed by its `U32` context. The receiver invokes the matching `cmdDispOut` port. |
| Command response (`HUB_TYPE_CMD_RESP`) | The payload contains the opcode, command sequence, and `Fw::CmdResponse`. The receiver invokes the matching `cmdRespOut` port. |

Malformed or invalid messages are not dispatched, and the received transport
buffer is returned to the driver. A message whose destination port is invalid
or disconnected is also not dispatched; buffer messages in that case are
returned to the driver to avoid a leak.

### 3.6. Command routing

The command ports allow a command splitter to forward a command from one
deployment to another:

```text
command splitter A
    -> hub A.cmdDispIn
    -> buffer driver / transport
    -> hub B.cmdDispOut
    -> command dispatcher B
    -> remote component B
```

The command dispatcher response follows the reverse path:

```text
command dispatcher B
    -> hub B.cmdRespIn
    -> buffer driver / transport
    -> hub A.cmdRespOut
    -> command splitter A
```

The command arrays are sized by the framework constant
`CmdDispatcherSequencePorts`, which is `5` in the default configuration.

The command port arrays are not declared as matched, and the hub carries only
the port index. A response reaches its originator only if the indices are wired
consistently: `cmdDispIn[k]` and `cmdRespOut[k]` on hub A must pair with
`cmdDispOut[k]` and `cmdRespIn[k]` on hub B. `Svc::CmdDispatcher` declares
`match seqCmdStatus with seqCmdBuff`, so connecting more than one of its slots
to the same hub requires `unmatched` connections:

```text
unmatched hub.cmdDispOut[0] -> cmdDisp.seqCmdBuff[2]
unmatched cmdDisp.seqCmdStatus[2] -> hub.cmdRespIn[0]
```

### 3.7. Buffer lifecycle

For a locally produced message, the hub:

1. requests a transport buffer through `allocate`;
2. serializes the message type, port index, payload size, and payload;
3. emits the buffer through `toBufferDriver`;
4. receives ownership back through `toBufferDriverReturn`; and
5. returns the buffer to the manager through `deallocate`.

If the allocation fails, the sequence ends at step 1; see
[Allocation failure](#allocation-failure).

For `bufferIn`, the hub copies the incoming data into the newly allocated
transport buffer and immediately returns the original buffer through the
matching `bufferInReturn` port. The hub never sends the original pointer
through the transport.

For `serialIn`, `eventIn`, and `tlmIn`, the remote hub deserializes the payload
by value, invokes the matching output port, and returns the received transport
buffer. For `bufferOut`, the remote hub reuses the received storage by
adjusting its metadata to the payload. Ownership remains with the receiving
consumer until it invokes the matching `bufferOutReturn` port; the hub then
returns the transport buffer through `fromBufferDriverReturn`.

Pointers must never be passed through a GenericHub. An address is valid only
in the address space that owns it, so a pointer transmitted across the hub
would refer to invalid or unrelated memory in the receiving deployment.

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

The diagram below shows one serial port call carried from deployment A to deployment B.

```mermaid
sequenceDiagram
    participant SA as Sender (A)
    participant HA as Svc.GenericHub (A)
    participant MA as Buffer manager (A)
    participant DA as Buffer driver (A)
    participant DB as Buffer driver (B)
    participant HB as Svc.GenericHub (B)
    participant RB as Receiver (B)
    SA->>HA: serialIn[n]
    HA->>MA: allocate
    MA-->>HA: Fw::Buffer
    Note over HA: Serialize type, port index, size, payload
    HA->>DA: toBufferDriver
    DA-)DB: transport
    DA->>HA: toBufferDriverReturn
    HA->>MA: deallocate
    DB->>HB: fromBufferDriver
    Note over HB: Validate type, port index and size
    HB->>RB: serialOut[n]
    HB->>DB: fromBufferDriverReturn
```

### Example formations

The following diagrams show progressively more detail:

![Top Level Generic Hub](./img/gh-top.png)

![Top Level Generic Hub with buffers](./img/gh-top-buff.png)

![Generic Hub input-side connections](./img/gh-left.png)

![Generic Hub output-side connections](./img/gh-right.png)

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| None | None |

The buffer driver can report send and receive errors, but GenericHub currently
drops those errors. Projects that need to monitor transport failures must add
that handling around or within the component. Received messages with an
invalid type, size, or port index, or for an unconnected output port, are
dropped without an event or telemetry.

### Allocation failure

If `allocate` returns an invalid buffer (for example, `Svc::BufferManager` with
no free buffer of sufficient size) or a buffer smaller than requested, the hub
drops the message. It emits no event or telemetry of its own; with
`Svc::BufferManager` the drop is visible through the `NoBuffsAvailable` event
and the `NoBuffs` channel. A buffer that is valid but too small is returned
through `deallocate`. A `bufferIn` buffer is still returned through
`bufferInReturn`. A dropped `cmdDispIn` command is answered on the matching
`cmdRespOut` port with `EXECUTION_ERROR`, the command's opcode, and the
dispatch context as the sequence number.

Size the pool for the worst case: the capacity of every queue downstream of
`toBufferDriver`, plus buffers held by the driver, plus one per thread that can
call the hub's input ports concurrently.

When the hub is the event or telemetry sink of the `Svc::BufferManager` on its
`allocate` port, the message is not dropped: the buffer manager reports through
the hub from its guarded ports, the hub calls back into `allocate` on the same
thread, and the buffer manager's mutex fails a `FW_ASSERT`. As telemetry sink
this happens on the buffer manager's first `schedIn` call, without any
allocation failure. Keep that buffer manager out of the hub's event and
telemetry pattern connections and wire its `eventOut` and `tlmOut` to a sink
that does not allocate from it.

The hub is not itself an event source or telemetry database. Its `eventOut`
and `tlmOut` ports still need to be wired to the deployment's event manager and
telemetry database, respectively.

## Requirements

| Name | Description | Validation |
|---|---|---|
| GENHUB-001 | The GenericHub shall receive incoming port and buffer calls. | Unit test |
| GENHUB-002 | The GenericHub shall serialize incoming port and buffer calls to an output buffer-driver port. | Unit test |
| GENHUB-003 | The GenericHub shall deserialize incoming transport buffers to output port and buffer calls. | Unit test |
| GENHUB-004 | The GenericHub shall work with another GenericHub to send port and buffer calls. | Unit test |
| GENHUB-005 | The GenericHub shall forward command dispatches and command responses between deployments. | Unit test |
| GENHUB-006 | The GenericHub shall drop a message, without asserting, when `allocate` returns a buffer that is invalid or too small for it. | Unit test |
| GENHUB-007 | The GenericHub shall return a valid but too-small buffer through `deallocate`, and shall return a `bufferIn` buffer through `bufferInReturn` when its message is dropped. | Unit test |
| GENHUB-008 | The GenericHub shall respond `EXECUTION_ERROR` on the matching `cmdRespOut` port when it drops a `cmdDispIn` command. | Unit test |

## Example formations

The following diagrams show progressively more detail:

![Top Level Generic Hub](./img/gh-top.png)

### Known limitation

Although GenericHub serializes and forwards command responses, the standard
CCSDS routing path currently drops the response at the origin deployment.
`Svc::FprimeRouter::cmdResponseIn_handler` is a no-op (`// Nothing to do`).
Consequently, command completion is not observable at the origin deployment's
GDS through that path today. DeploymentB can still dispatch and complete the
command locally.

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

## Change Log

| Date | Description |
|---|---|
| 2020-12-21 | Initial Draft |
| 2021-01-29 | Updated |
| 2023-06-09 | Added telemetry and event helpers |
| 2026-07-09 | Documented command routing, current configuration constants, buffer-driver interfaces, framing, and buffer lifecycle |
| 2026-09-29 | Documented threading, command index pairing, cross-deployment type agreement, silent receive drops, and allocation failure |
| 2026-12-07 | Allocation failure drops the message instead of asserting |


Component Development Checklist: [checklist.md](checklist.md)

