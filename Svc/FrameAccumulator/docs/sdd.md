# Svc::FrameAccumulator

## 1. Introduction

`Svc::FrameAccumulator` is a passive component.
The `Svc::FrameAccumulator` component accumulates a stream of data (sequence of [Fw::Buffer](../../../Fw/Buffer/docs/sdd.md) objects) to extract full frames from.

The `Svc::FrameAccumulator` accepts as input a sequence of byte buffers, which typically come from a ground data system via a [ByteStreamDriver](../../../Drv/ByteStreamDriverModel/docs/sdd.md). It extracts the frames from the sequence of buffers and emits them on the `dataOut` output port.

## 2. Requirements

Requirement | Description | Rationale | Verification Method
----------- | ----------- | ----------| -------------------
SVC-FRAME-ACCUMULATOR-001 | `Svc::FrameAccumulator` shall accumulate a sequence of byte buffers until a full frame is received | FrameAccumulator is designed to re-assemble frames from sequence of bytes | Unit test |
SVC-FRAME-ACCUMULATOR-002 | `Svc::FrameAccumulator` shall detect once the accumulated buffers form a full frame and emit said frame | Pass frames to other parts of the system | Unit test |
SVC-FRAME-ACCUMULATOR-003 | `Svc::FrameAccumulator` shall accept byte buffers containing frames that are not aligned on a buffer boundary. | For flexibility, we do not require that the frames be aligned on a buffer boundary. | Unit test |
SVC-FRAME-ACCUMULATOR-004 | `Svc::FrameAccumulator` shall accept byte buffers containing frames that span one or more buffers. | For flexibility, we do not require each frame to fit in a single buffer. | Unit test |
SVC-FRAME-ACCUMULATOR-005 | `Svc::FrameAccumulator` shall count the frames its frame detector reports as failing their checksum and report the count in a throttled warning event. | Checksum failures on uplink indicate a degraded link and must be visible to operators without flooding the event log. | Unit test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

![Component Svc.FrameAccumulator](img/FrameAccumulator.svg)

```mermaid
classDiagram
    class FrameAccumulator~PassiveComponent~ {
        + void configure(const FrameDetector& detector, FwEnumStoreType allocationId, Fw::MemAllocator& allocator, FwSizeType store_size)
        + void dataIn_handler(FwIndexType portNum, Fw::Buffer& recvBuffer, const ComCfg::FrameContext& context)
        + void processBuffer(Fw::Buffer& buffer, const ComCfg::FrameContext& context)
        + void processRing(const ComCfg::FrameContext& context)
    }
```

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `dataIn` | `guarded input` | `Svc.ComDataWithContext` | Receives a stream of byte buffers from a [Communication Adapter](../../Interfaces/docs/sdd.md) | SVC-FRAME-ACCUMULATOR-001, SVC-FRAME-ACCUMULATOR-003, SVC-FRAME-ACCUMULATOR-004 |
| `dataOut` | `output` | `Svc.ComDataWithContext` | Port for sending an extracted frame out | SVC-FRAME-ACCUMULATOR-002 |
| `bufferAllocate` | `output` | `Fw.BufferGet` | Port for allocating buffer to hold extracted frame | SVC-FRAME-ACCUMULATOR-002 |
| `bufferDeallocate` | `output` | `Fw.BufferSend` | Port for deallocating frame buffers returned on dataReturnIn. | - |
| `dataReturnOut` | `output` | `Svc.ComDataWithContext` | Port for returning ownership of buffers received on dataIn | - |
| `dataReturnIn` | `sync input` | `Svc.ComDataWithContext` | Receiving back ownership of buffers sent on dataOut | - |
| `timeCaller` | `time get` | `Fw.Time` | Time-tag events | - |
| `logOut` | `event` | `Fw.Log` | Send events | - |
| `logTextOut` | `text event` | `Fw.LogText` | Send events as text | - |

### 3.3. State

State is held in the member variables declared in [`FrameAccumulator.hpp`](../FrameAccumulator.hpp).

### 3.4. Configuration and Setup

#### Overview and configuration

The `Svc::FrameAccumulator` accumulates the [Fw::Buffer](../../../Fw/Buffer/docs/sdd.md) objects into a circular buffer ([Utils::CircularBuffer](../../../Utils/Types/CircularBuffer.hpp)). 

The component must be configured with a [`Svc::FrameDetector`](../FrameDetector.hpp) which is responsible for detecting frames in the circular buffer. An implementation of this for the F´ communications protocol is provided by `Svc::FrameDetectors::FprimeFrameDetector`.

The uplink frames need not be aligned on the buffer boundaries, and each frame may span one or more buffers.

#### Cleanup

The `cleanup()` method must be called to deallocate the memory used by the `Svc::FrameAccumulator` component safely before shutdown. This method deallocates the circular buffer that was set up during the `configure()` method.

### 3.5. Port Handlers

#### Frame detection

The `Svc::FrameAccumulator` receives `Fw::Buffer` objects on its `dataIn` input port. These buffers are accumulated in a `Utils::CircularBuffer`. Every time a new buffer is accumulated into the circular buffer, the `Svc::FrameAccumulator` enters a loop to `detect()` a frame within the circular buffer, starting at the current head of the circular buffer. The `Svc::FrameDetector` returns one of four results:

- `NO_FRAME_DETECTED`: indicates no valid frame is present at the head of the circular buffer (for example, start word does not match the current head of the circular buffer). The `Svc::FrameAccumulator` rotates the circular buffer one byte and loops over to `detect()` again, or break the loop if the circular buffer is exhausted.
- `CHECKSUM_FAILED`: indicates a complete frame is present at the current head of the circular buffer but its checksum does not match. The `Svc::FrameAccumulator` counts the failure, emits the throttled `FrameChecksumError` event, and then proceeds as for `NO_FRAME_DETECTED`: it rotates the circular buffer one byte and loops over to `detect()` again. Of the detectors provided, only `Svc::FrameDetectors::FprimeFrameDetector` reports this status. The count includes any byte sequence the detector takes for a frame, so noise that happens to contain a start word and a plausible length is counted as well. The throttle interval is measured with the time from `timeCaller`: if that time does not advance, no further `FrameChecksumError` events are emitted once the throttle limit is reached, although failures are still counted.
- `FRAME_DETECTED`: indicates there is a frame at the current head of the circular buffer. The `Svc::FrameAccumulator` allocates a new `Fw::Buffer` object to hold the frame, copies the detected frame from the circular buffer into the new `Fw::Buffer` object, and emits the new `Fw::Buffer` object (containing the frame) on its `dataOut` output port along with the `ComCfg::FrameContext` from the most recent `dataIn` call. The `Svc::FrameAccumulator` then rotates the circular buffer to remove the data that was just extracted, and continues the loop.
- `MORE_DATA_NEEDED`: indicates that more data is needed to determine whether there is a valid frame. The `Svc::FrameAccumulator` leaves the loop, effectively waiting for the next `Fw::Buffer` to be received on the `dataIn` input port.

When the loop ends, the `Svc::FrameAccumulator` returns ownership of the original `Fw::Buffer` that was received on the `dataIn` input port through its `dataReturnOut` output port. Frame buffers sent on `dataOut` come back on `dataReturnIn` and are deallocated through `bufferDeallocate`.

> [!NOTE]
> If the `Svc::FrameDetector` reports a `size_out` that is larger than the capacity of the internal accumulation buffer, the frame cannot be processed. The `Svc::FrameAccumulator` logs a warning event, and continues searching for a new frame.


```mermaid
sequenceDiagram
    participant I as Input
    box Grey FrameAccumulator
    participant A as Accumulator
    participant D as Detector
    end

    I-->>A: Fw::Buffer
    activate A
    A-->A: Serialize into RingBuffer
    loop 
        A-->>D: detect()
        alt MORE_DATA_NEEDED
            A-->A: break
        else NO_FRAME_DETECTED
            A-->>A: ring.rotate(1)
        else CHECKSUM_FAILED
            A-->>A: FrameChecksumError, ring.rotate(1)
        else FRAME_DETECTED
            create participant Z as Output
            A-->>Z: Frame
        end
    end
    deactivate A
    destroy Z
```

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
| `NoBufferAvailable` | warning high | No valid buffer could be allocated to hold a detected frame | - |
| `FrameDetectionSizeError` | warning high | A frame was detected whose size exceeds the internal accumulation buffer capacity. No choice but to drop the frame. | - |
| `FrameDetectionValidFrameDropped` | warning high | A frame was detected but dropped because there was no buffer to hold it | - |
| `FrameChecksumError` | warning high | The detector reported `CHECKSUM_FAILED`: a frame was found but its checksum failed, and it is discarded. Reports the number of frames discarded for checksum failure since startup and the size of the frame that failed. Throttled to `FrameAccumulatorCfg.ChecksumErrorThrottle` events every `FrameAccumulatorCfg.ChecksumErrorThrottleSeconds` seconds (`config/FrameAccumulatorCfg.fpp`); throttled failures are still counted. | SVC-FRAME-ACCUMULATOR-005 |

## 5. Example Uses

The `Svc::FrameAccumulator` component is used in the uplink stack of many reference F´ application such as [the tutorials source code](https://github.com/fprime-community#tutorials). The below diagram shows the canonical configuration in which it is used.

![./img/deframer_uplink_stack.png](../../FprimeDeframer/docs/img/deframer_uplink_stack.png)

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| `FRAME_DETECTED`: a buffer is allocated, the frame copied out and emitted | When the allocation fails, `NoBufferAvailable` is emitted and the frame stays in the circular buffer; it is dropped (`FrameDetectionValidFrameDropped`) only when the circular buffer is full |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/FrameAccumulator/checks/index.html)
