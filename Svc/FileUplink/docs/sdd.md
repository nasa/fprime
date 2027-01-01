# Svc::FileUplink Component

## 1. Introduction

`Svc::FileUplink` is an active component.
`FileUplink` is an active F Prime component.
It manages uplink of files to the software deployment.

## 2. Requirements

Requirement | Description | Rationale | Verification Method
---- | ---- | ---- | ----
FPRIME-FU-001 | `FileUplink` shall receive file packets, assemble them into files, and store the files in the on-board non-volatile storage. | This requirement provides the capability to uplink files to the spacecraft. | Unit Test, System Test
FPRIME-FU-002 | `FileUplink` shall announce the completion of uplinked files.| This requirement provides the capability to inform other components of newly uplinked files | Unit Test, System Test
FPRIME-FU-003 | `FileUplink` shall report a file as failed, and shall not announce it, if any byte of its declared size was not received. | The checksum does not detect missing bytes whose value is zero. | Unit Test

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| [CCSDS File Delivery Protocol (CFDP) Recommended Standard](https://public.ccsds.org/Pubs/727x0b4s.pdf) | CCSDS 727.0-B-4 | Standard | Checksum computation (&sect; 4.1.2) |

## 3. Design

### 3.1. Component Diagram

![`FileUplink` BDD](img/FileUplink.drawio.png "FileUplink")

![Component Svc.FileUplink](img/FileUplink.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `timeCaller` | `time get` | `Fw.Time` | TimeGet | - |
| `tlmOut` | `telemetry` | [`Fw.Tlm`](../../../Fw/Tlm/docs/sdd.md) | Telemetry | - |
| `eventOut` | `event` | [`Fw.Log`](../../../Fw/Log/docs/sdd.md) | LogEvent | - |
| `LogText` | `text event` | [`Fw.LogText`](../../../Fw/Log/docs/sdd.md) | TextEvent | - |
| `bufferSendIn` | `async input` | [`Fw.BufferSend`](../../../Fw/Buffer/docs/sdd.md) | <a name="bufferSendIn"></a>Receives buffers containing file packets. | FPRIME-FU-001 |
| `bufferSendOut` | `output` | [`Fw.BufferSend`](../../../Fw/Buffer/docs/sdd.md) | <a name="bufferSendOut"></a>Returns buffers for deallocation. | - |
| `pingIn` | `async input` | [`Svc.Ping`](../../../Svc/Ping/docs/sdd.md) | <a name="pingIn"></a>Receives ping calls from [`Svc::Health`](../../../Svc/Health/docs/sdd.md) for aliveness check | - |
| `pingOut` | `output` | [`Svc.Ping`](../../../Svc/Ping/docs/sdd.md) | <a name="pingOut"></a>Returns ping request to [`Svc::Health`](../../../Svc/Health/docs/sdd.md) to respond to liveness check | - |
| `fileAnnounce` | `output` | [`Svc.FileAnnounce`](../../../Svc/Ports/FilePorts/FileAnnounce.fpp) | <a name="fileAnnounce"></a>Announces the receipt of an uplinked file | FPRIME-FU-002 |

### 3.3. State

`FileUplink` maintains the following state:

* <a name="receiveMode">*receiveMode*</a>:
One of START or DATA, recording the type of the next packet that
`FileUplink` expects to receive.
The initial value is START.

* <a name="lastSequenceIndex">*lastSequenceIndex*</a>:
An integer recording the sequence index of the last packet received.
The initial value is zero.

* <a name="writeFileDescriptor">*file*</a>:
An object representing the file, if any, that is currently open for
writing. The underlying OS file is an `Os::SandboxedFile`, which restricts
write locations to a configured sandbox directory.

* <a name="rangesReceived">*rangesReceived*</a>:
The byte ranges of the current file written so far. Overlapping and adjacent ranges are
merged, and up to 32 separate ranges are kept. A range that would need another entry is
written to the file but not counted, so the file is then reported as incomplete at END.
Recovery is a new transfer of the whole file: bytes sent again in the same transfer are added
to the checksum again, which gives a *BadChecksum* warning unless they are zero.

* <a name="lastPacketWriteStatus">*lastPacketWriteStatus*</a>:
The status of the last file write, used when deciding whether a
duplicate packet may be skipped.

### 3.4. Configuration and Setup

The setup function `configure` sets the sandbox directory (see [Idiosyncrasies](#6-idiosyncrasies)):

```
void configure(const char* directory);
```

### 3.5. Port Handlers

#### The bufferSendIn Port

`FileUplink` asynchronously receives buffers on
[`bufferSendIn`](#bufferSendIn).
Each buffer contains a file packet.
When `FileUplink` receives a buffer, it (a) determines the type
of the file packet in the buffer; (b) takes action as
specified in section below corresponding to the packet type; and (c) 
invokes [`bufferSendOut`](#bufferSendOut)
to return the buffer for deallocation.

A buffer is rejected before step (b), and still returned on `bufferSendOut`, in three cases:
a buffer no longer than the packet descriptor and a buffer whose descriptor is not the file
packet type each issue an *InvalidPacketReceived* warning; a file packet that fails to decode
issues a *DecodeError* warning.

#### START Packets

Upon receipt of a START packet, `FileUplink` first clears the throttles of its
*FileWriteError*, *InvalidReceiveMode*, *PacketOutOfBounds*, *PacketOutOfOrder* and
*PacketDuplicate* events, and then does the following:

1. If [*receiveMode*](#receiveMode) is not START,
then close
[*file*](#writeFileDescriptor)
and issue an *InvalidReceiveMode* warning.

2. Open [*file*](#writeFileDescriptor) for writing.

3. If step 2 succeeded, then set
[*lastSequenceIndex*](#lastSequenceIndex)
to zero, empty [*rangesReceived*](#rangesReceived), and go to DATA mode; otherwise issue a
*FileOpenError* warning and go to START mode.

#### DATA Packets

Upon receipt of a DATA packet *P*, `FileUplink` does the following,
where *I* is the 
[sequence index](../../../Fw/FilePacket/docs/sdd.md) 
of *P*:

1. If 
[*receiveMode*](#receiveMode)
is not DATA, then issue an *InvalidReceiveMode* warning
and discard the packet; *receiveMode*, *file* and *lastSequenceIndex* are unchanged.

2. Otherwise

    a. If [*lastPacketWriteStatus*](#lastPacketWriteStatus) is OK and
*I* is equal to *lastSequenceIndex*, then issue a *PacketDuplicate*
warning and skip the packet.

    b. If *I* is not equal to *lastSequenceIndex + 1*, then issue a 
*PacketOutOfOrder*
warning reporting *lastSequenceIndex* and *I*.

    c. If the packet offset and size are in bounds for the current file, then

    1. Using [*file*](#writeFileDescriptor), write the file data in the 
packet at offset specified in the packet.

    2. If there was an error writing the file, then issue a
*FileWriteError* warning; otherwise add the bytes written to
[*rangesReceived*](#rangesReceived). Record the write status in
[*lastPacketWriteStatus*](#lastPacketWriteStatus). An offset that the file system
cannot represent is a write error.

    d. Otherwise issue a *PacketOutOfBounds* warning.

#### END Packets

Upon receipt of an END packet *P*, `FileUplink` does the following:

1. If [*receiveMode*](#receiveMode) is *DATA*,
then do the following, where *I* is the sequence index of *P*:

    a. If *I* is not equal to *lastSequenceIndex + 1*, 
then issue a *PacketOutOfOrder* warning reporting 
*lastSequenceIndex* and *I*.

    b. Use [*file*](#writeFileDescriptor) to do the following:

    1. If [*rangesReceived*](#rangesReceived) does not cover the file size declared in the
START packet, then issue a *FileIncomplete* warning with the number of bytes received and
expected. The checksum alone cannot detect missing bytes whose value is zero.

    2. Use the method described in &sect; 4.1.2 of the
[CCSDS File Delivery Protocol (CFDP) Recommended Standard](https://public.ccsds.org/Pubs/727x0b4s.pdf)
to compute the checksum value for the file.

    3. Compare the value computed in the previous step against the
checksum value in the packet.
If the two values are different, then issue a *BadChecksum* warning.

    4. If step 1 or step 3 issued a warning, then
increment the *FilesReceivedFailed* telemetry channel, and do **not**
issue the *FileReceived* event or the `fileAnnounce` output.
Otherwise issue the *FileReceived* event and,
if connected, the `fileAnnounce` output, and increment the
*FilesReceived* telemetry channel.

    c. Close the file.

2. Otherwise issue an *InvalidReceiveMode* warning.

3. Set *lastSequenceIndex* to zero and go to START mode.

#### CANCEL Packets

Upon receipt of a cancel packet *P*, `FileUplink` does the following:

1. Set *lastSequenceIndex* to zero.

2. Close [*file*](#writeFileDescriptor).

3. Issue an *UplinkCanceled* event.

4. Go to START mode.

## 4. Ground Interface

See [FileUplink.fpp](../FileUplink.fpp) for a list of events and telemetry.

### 4.1. Commands

This component has no commands.

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

| Channel | Type | Description | Requirements |
|---|---|---|---|
| `FilesReceived` | `U32` | The total number of complete files received | - |
| `PacketsReceived` | `U32` | The total number of packets received | - |
| `Warnings` | `U32` | The total number of warnings issued | - |
| `FilesReceivedFailed` | `U32` | The total number of files rejected at the END packet because bytes were missing or the computed checksum did not match | FPRIME-FU-003 |

### 4.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `BadChecksum` | warning high | During receipt of a file, the computed checksum value did not match the stored value | - |
| `FileIncomplete` | warning high | At the end of a file, some bytes of the declared file size had not been received. The received count leaves out bytes that did not fit in [*rangesReceived*](#rangesReceived) | FPRIME-FU-003 |
| `FileOpenError` | warning high | An error occurred opening a file | - |
| `FileReceived` | activity high | The File Uplink component successfully received a file | - |
| `FileWriteError` | warning high | An error occurred writing to a file | - |
| `InvalidReceiveMode` | warning high | The File Uplink component received a packet with a type that was invalid for the current receive mode | - |
| `PacketOutOfBounds` | warning high | During receipt of a file, the File Uplink component encountered a packet with offset and size out of bounds for the current file | - |
| `PacketOutOfOrder` | warning high | The File Uplink component encountered an out-of-order packet during file receipt | - |
| `PacketDuplicate` | warning high | The File Uplink component encountered a duplicate packet during file receipt | - |
| `UplinkCanceled` | activity high | The File Uplink component received a CANCEL packet | - |
| `DecodeError` | warning high | Error decoding file packet | - |
| `InvalidPacketReceived` | warning high | Invalid packet received | - |

## 5. Example Uses

Nominal uplink of one file:

```mermaid
sequenceDiagram
    participant Src as Packet source
    participant FU as FileUplink
    participant FS as File system
    participant Dst as File consumer
    Src->>FU: bufferSendIn (START packet)
    Note over FU: telemetry PacketsReceived
    FU->>FS: open file
    FU->>Src: bufferSendOut
    loop each DATA packet
        Src->>FU: bufferSendIn (DATA packet)
        Note over FU: telemetry PacketsReceived
        FU->>FS: write data at byte offset
        FU->>Src: bufferSendOut
    end
    Src->>FU: bufferSendIn (END packet)
    Note over FU: telemetry PacketsReceived
    Note over FU: all bytes received and checksum matches
    Note over FU: telemetry FilesReceived
    Note over FU: event FileReceived
    opt fileAnnounce is connected
        FU->>Dst: fileAnnounce
    end
    FU->>FS: close file
    FU->>Src: bufferSendOut
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| `Warnings`: the total number of warnings issued | `InvalidPacketReceived` and `DecodeError` are warning events that do not increment the channel |

A partial transfer (the GDS uplink of selected packets, or `Svc::FileDownlink` `SendPartial`
connected to a `FileUplink`) declares the size of the whole file but sends only part of it. Its
data is written in place, but the transfer ends with *FileIncomplete*: it counts in
*FilesReceivedFailed* and the file is not announced. Coverage is not carried over from one
transfer to the next, so this is also the result when the partial transfer fills the last gap
in the file.

The destination is not truncated. If it was longer than the received file, its old trailing bytes
remain after a successful transfer.

### Assumptions

The design of `FileUplink` assumes the following:

1. File uplink occurs by dividing files into packets
of type [`Fw::FilePacket`](../../../Fw/FilePacket/docs/sdd.md).

2. File access is sandboxed to a directory configured via `configure(directory)`.
All uplinked file paths are validated against the sandbox directory before writing.

   > [!WARNING]
   > The sandbox is **fail-closed**: until `configure(directory)` is called, every open is
   > rejected with `OUTSIDE_SANDBOX` — an unconfigured `FileUplink` cannot write anywhere.
   > A deployment **must** call `configure(directory)` during topology setup to enable uplink
   > writes and to select the allowed base directory. Note that the stock `FileHandling`
   > subtopology configures the sandbox to `"/"` for backwards compatibility, which permits
   > writing to **any absolute path accessible to the process**. Security-conscious deployments
   > using that subtopology **must** call `configure(directory)` again from topology setup code
   > with a restricted directory; paths that resolve outside it — `../` traversal and absolute
   > paths — are then rejected.

3. In the nominal case of file uplink

    a. Files are received one at a time.
All packets of one file are received before receiving any
packets of the next file.

    b. Within a file, packets are received in order.

    c. When the file is successfully uplinked (including verification of a valid set of packets), the file name is announced via the `fileAnnounce` port.

## 7. Tests

### Checklists

Checklist |
-------- |
[Design](Checklist/design.xlsx) |
[Code](Checklist/code.xlsx) |
[Unit Test](Checklist/unit_test.xls) |

### Unit Testing

Unit tests are located in `Svc/FileUplink/test/ut`. To run them:

```bash
fprime-util check
```

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/FileUplink/checks/index.html)
