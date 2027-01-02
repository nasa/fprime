# Svc::DpZLibCompressor

## 1. Introduction

`Svc::DpZLibCompressor` is a passive component.

`Svc::DpZLibCompressor` is a Data Product Compressor using ZLib and the DEFLATE algorithm to compress data product chunks. `Svc::DpZLibCompressor` is responsible for receiving chunks of data to compress from DpCompressProc and attempting to compress them.

## 2. Requirements

Add requirements in the chart below
| Name | Description | Validation |
|---|---|---|
| SVC-DPZLIBCOMPRESSOR-001 | `Svc::DpZLibCompressor` shall attempt to compress incoming data chunks per the protocol defined by DpCompressProc | Unit Test
| SVC-DPZLIBCOMPRESSOR-002 | `Svc::DpZLibCompressor` shall either return `Svc::CompressionAlgorithm::UNCOMPRESSED` or `Svc::CompressionAlgorithm::ZLIB_DEFLATE` from the compressChunk input port | Unit Test

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

![Component Svc.DpZLibCompressor](img/DpZLibCompressor.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `compressChunk` | `sync input` | `CompressChunk` | Receive chunks of data to compress. See DpCompressProc for more information. Receive a chunk to compress | SVC-DPZLIBCOMPRESSOR-001, SVC-DPZLIBCOMPRESSOR-002 |
| `bufferCompressionGet` | `output` | `Fw.BufferGet` | Get an `Fw::Buffer`. This compression buffer is used as a temporary buffer to store the results of the compression. Get the compression output buffer | SVC-DPZLIBCOMPRESSOR-001 |
| `bufferCompressionReturn` | `output` | `Fw.BufferSend` | Return the compression buffer. Return the compression output buffer | SVC-DPZLIBCOMPRESSOR-001 |
| `bufferZLibGet` | `output` | `Fw.BufferGet` | Get an `Fw::Buffer`. This zlib buffer is used as a memory pool to implement malloc/free for zlib through an internal bump allocator. Get the zlib memory pool buffer | SVC-DPZLIBCOMPRESSOR-001 |
| `bufferZLibReturn` | `output` | `Fw.BufferSend` | Return the zlib buffer. Return the zlib memory pool buffer | SVC-DPZLIBCOMPRESSOR-001 |
| `timeCaller` | `time get` | `Fw.Time` | Get time for events | - |
| `cmdRegOut` | `command reg` | `Fw.CmdReg` | Register parameter commands | - |
| `cmdIn` | `command recv` | `Fw.Cmd` | Receive parameter commands | - |
| `cmdResponseOut` | `command resp` | `Fw.CmdResponse` | Send command responses | - |
| `logTextOut` | `text event` | `Fw.LogText` | Send text events | - |
| `logOut` | `event` | `Fw.Log` | Send events | - |
| `prmGetOut` | `param get` | `Fw.PrmGet` | Get parameter values | - |
| `prmSetOut` | `param set` | `Fw.PrmSet` | Save parameter values | - |

### 3.3. State

None. DpZLibCompressor is stateless between invocations

### 3.4. Configuration and Setup

This component has no configuration constants and no setup function.

### 3.5. Port Handlers

The Ports table states what each handler does.

## 4. Ground Interface

### 4.1. Commands

This component has no commands.

### 4.2. Parameters

| Parameter | Description | Requirements |
|---|---|---|
| `CompressionLevel` | Compression level to pass to zlib in the range [0, 9] inclusive. 0 indicates no compression and 9 indicates maximum compression at the cost of runtime | - |
| `ZLibBufferSize` | Size of the ZLib allocator buffer to request through the bufferZLibGet port. Must be greater than 0; a value of 0 is rejected without requesting a buffer, `ZLibAllocBadBuffer` is emitted, and the chunk is left uncompressed | - |

### 4.3. Telemetry

This component has no telemetry.

### 4.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `ZLibCompressionBadBuffer` | warning low | WARNING\_LO Unable to allocate a compression buffer through BufferManager | - |
| `ZLibAllocBadBuffer` | warning low | WARNING\_LO `ZLibBufferSize` is 0, or unable to allocate an alloc buffer through BufferManager (throttled to 5; stops emitting after 5 chunks if `ZLibBufferSize` remains 0) | - |
| `ZLibInitError` | warning low | WARNING\_LO ZLib error during deflateInit call | - |
| `ZLibDeflateError` | warning low | WARNING\_LO ZLib error during deflate call | - |
| `BufferTooBigForZLib` | warning low | WARNING\_LO Buffer size exceeds zlib integer size limits | - |
| `ZLibNoCompression` | diagnostic | DIAGNOSTIC  ZLib unable to compress buffer | - |
| `ZLibCompression` | diagnostic | DIAGNOSTIC  ZLib compressed buffer | - |
| `ZLibMemoryUsage` | diagnostic | DIAGNOSTIC  ZLib maximum memory usage during compression | - |

## 5. Example Uses

See DpCompressProc

### Sequence Diagrams

See DpCompressProc

The following diagram shows one chunk compressed by `DpZLibCompressor`. The participants other than `dpZLibCompressor` stand for whatever a deployment connects to the named ports.

```mermaid
sequenceDiagram
    participant proc as DpCompressProc
    participant z as dpZLibCompressor
    participant cbm as Compression buffer manager
    participant zbm as ZLib buffer manager
    proc->>z: Chunk C, min_compression, write_offset [compressChunk]
    z->>cbm: Get min_compression bytes [bufferCompressionGet]
    cbm-->>z: Compression buffer
    Note over z,cbm: Size 0 ends with event ZLibCompressionBadBuffer and UNCOMPRESSED
    z->>zbm: Get ZLibBufferSize bytes [bufferZLibGet]
    zbm-->>z: ZLib buffer
    Note over z,zbm: ZLibBufferSize 0 skips bufferZLibGet; size 0 ends with ZLibAllocBadBuffer, return of any allocated buffers, and UNCOMPRESSED
    z->>z: deflate C into compression buffer
    alt deflate output fits the compression buffer
        z->>z: event ZLibCompression [logOut]
        z->>z: event ZLibMemoryUsage [logOut]
        z->>z: Copy compression buffer into C at write_offset
    else not compressed
        opt deflate returned an error
            z->>z: event ZLibDeflateError [logOut]
        end
        z->>z: event ZLibNoCompression [logOut]
    end
    z->>cbm: Return compression buffer [bufferCompressionReturn]
    z->>zbm: Return ZLib buffer [bufferZLibReturn]
    z-->>proc: ZLIB_DEFLATE or UNCOMPRESSED
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| None | None |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

## Change Log
| Date | Description |
|---|---|
|04/14/2026| Initial Draft |
|01/02/2027| Reject `ZLibBufferSize` of 0 without requesting a buffer and return zero-sized non-null allocations on cleanup |

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/DpZLibCompressor/checks/index.html)
