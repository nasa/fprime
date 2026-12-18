# Svc::StaticMemory Component

## 1. Introduction

`Svc::StaticMemory` is a passive component. The StaticMemory component is a drop in replacement for Svc::BufferManager that allocates memory out of a static pool of
memory. This allows for allocations of known sizes and usage patterns to avoid extra dynamic memory complexity at the
expense of extra allocations.

**Note:** the static memory component operates under the following caveats.

1. Each port index has dedicate memory and should be assigned to one allocator
2. Memory sizes are fixed size
3. Memory must be deallocated before being allocated again.

**See:** Svc::BufferManager for usage examples.

## 2. Requirements

| Name | Description | Validation |
|---|---|---|
| STAMEM-001 | The static memory shall allocate a fixed block per port index | unit test |
| STAMEM-002 | The static memory shall define allocate and deallocate ports shadowing Svc::BufferManager | unit test |
| STAMEM-003 | The component shall assert when the `bufferAllocate` size exceeds `STATIC_MEMORY_ALLOCATION_SIZE`. | Inspection |
| STAMEM-004 | The component shall assert when `bufferAllocate` is called on an index whose block is allocated. | Inspection |
| STAMEM-005 | The component shall assert when `bufferDeallocate` is called on an index whose block is not allocated. | Inspection |
| STAMEM-006 | The component shall assert when the `bufferDeallocate` buffer lies outside the block of its index. | Inspection |
| STAMEM-007 | The component shall return a buffer of `STATIC_MEMORY_ALLOCATION_SIZE` bytes for every accepted `bufferAllocate` size. | Inspection |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

![Component Svc.StaticMemory](img/StaticMemory.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `bufferAllocate` | `guarded input [StaticMemoryAllocations]` | `Fw.BufferGet` | Allocates the fixed block of its index | STAMEM-001, STAMEM-002, STAMEM-003, STAMEM-004, STAMEM-007 |
| `bufferDeallocate` | `guarded input [StaticMemoryAllocations]` | `Fw.BufferSend` | Releases the fixed block of its index | STAMEM-001, STAMEM-002, STAMEM-005, STAMEM-006 |

### 3.3. State

State is held in the member variables declared in [`StaticMemoryComponentImpl.hpp`](../StaticMemoryComponentImpl.hpp).

### 3.4. Configuration and Setup

StaticMemory number of allocations and ports are configured using `AcConstants.fpp` as shown below. This sets the number
of allocate and deallocate port indices as well as the memory segments.

```
@ Number of static memory allocations
constant StaticMemoryAllocations = 4
```

The size of each memory segment is set in `StaticMemoryConfig.hpp` as shown below.

```c++
STATIC_MEMORY_ALLOCATION_SIZE = 2048
```

This means the total memory used is `StaticMemoryAllocations` * `STATIC_MEMORY_ALLOCATION_SIZE` bytes. 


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

The diagram below shows the main operation: a client allocates the block of its port index and later returns it.

```mermaid
sequenceDiagram
    participant client as Client component
    participant mem as StaticMemory
    client->>mem: bufferAllocate[i](size)
    mem->>mem: assert size fits and block i is free
    mem->>mem: mark block i allocated
    mem-->>client: Fw::Buffer over block i
    client->>mem: bufferDeallocate[i](fwBuffer)
    mem->>mem: assert block i is allocated and fwBuffer lies within it
    mem->>mem: mark block i free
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
| 2020-12-21 | Initial Draft |

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/StaticMemory/checks/index.html)
