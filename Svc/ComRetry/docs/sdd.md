# Svc::ComRetry

## 1. Introduction

`Svc::ComRetry` is a passive component. The `Svc::ComRetry` component forwards messages from upstream to downstream components, resending messages on failure. Any topology requiring retry capabilities must place this component in the pipeline before a `ComStub` or `Radio` component. This component expects a `ComStatus` response per the [Communication Adapter Protocol](../../../docs/reference/communication-adapter-interface.md#communication-adapter-protocol). It acts as a pass-through component in case of a successful delivery, i.e. when it receives `Fw::Success::SUCCESS`. On receiving `Fw::Success::FAILURE`, it resends the message until it exceeds the maximum number of retries. After all retries are exhausted, it emits `Fw::Success::FAILURE` upstream, and the downstream communication adapter is responsible for eventually emitting a recovery `Fw::Success::SUCCESS` to resume data flow.

`Svc::ComRetry` can be used alongside the other F´ communication components (`Svc::Framer`, `Svc::Deframer`, `Svc::ComQueue`).

## 2. Requirements

| Requirement     | Description                                                                                                                 | Rationale                                                   | Verification Method |
|-----------------|-----------------------------------------------------------------------------------------------------------------------------|-------------------------------------------------------------|---------------------|
| SVC-COMRETRY-001 | `Svc::ComRetry` shall accept incoming downlink data as `Fw::Buffer` and pass them to an `Svc.ComDataWithContext` port                    | The component must forward messages without modifying them | Unit Test           |
| SVC-COMRETRY-002 | `Svc::ComRetry` shall store `Fw::Buffer` and its context on receiving buffer ownership through `dataReturnIn` | Store the buffer in case a retry is required  | Unit test           |
| SVC-COMRETRY-003 | `Svc::ComRetry` shall pause delivery on receiving `Fw::Success::FAILURE` | `Svc::ComRetry` should not send to a failing communication adapter.  | Unit test           |
| SVC-COMRETRY-004 | `Svc::ComRetry` shall resend `Fw::Buffer` on receiving `Fw::Success::SUCCESS` after prior failure if retries are available | Retry delivery of buffer  | Unit test           |
| SVC-COMRETRY-005 | `Svc::ComRetry` shall pass through the initial start-up `Fw::Success::SUCCESS` and any non-data statuses upstream when no buffer is pending  | The initial SUCCESS must reach `Svc::ComQueue` to initiate data flow per the [Communication Queue Protocol](../../../docs/reference/communication-adapter-interface.md#communication-queue-protocol)  | Unit test           |
| SVC-COMRETRY-006 | The maximum number of retries shall be configurable | The number of retries should be adaptable for projects  | Inspection           |
| SVC-COMRETRY-007 | `Svc::ComRetry` shall return buffer ownership to the upstream component on receiving `Fw::Success::SUCCESS` or after all retry attempts fail | Memory management       | Unit Test           |
| SVC-COMRETRY-008 | `Svc::ComRetry` shall send `ComStatus` upstream on successful delivery or after all retry attempts fail                             | Status of message delivery must be passed up the stack      | Unit Test           |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

`Svc::ComRetry` implements `Svc.Framer`.

### 3.1. Component Diagram

![Component Svc.ComRetry](img/ComRetry.svg)

Special ports: none.

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `dataIn` | `sync input` | `Svc.ComDataWithContext` | Receive a buffer to deliver downstream | SVC-COMRETRY-001 |
| `dataOut` | `output` | `Svc.ComDataWithContext` | Send or resend the buffer downstream | SVC-COMRETRY-001, SVC-COMRETRY-004 |
| `dataReturnOut` | `output` | `Svc.ComDataWithContext` | Return buffer ownership upstream when delivery ends | SVC-COMRETRY-007 |
| `dataReturnIn` | `sync input` | `Svc.ComDataWithContext` | Take back and store the sent buffer | SVC-COMRETRY-002 |
| `comStatusIn` | `sync input` | `Fw.SuccessCondition` | Receive delivery status from downstream | SVC-COMRETRY-003, SVC-COMRETRY-004, SVC-COMRETRY-005, SVC-COMRETRY-007, SVC-COMRETRY-008 |
| `comStatusOut` | `output` | `Fw.SuccessCondition` | Report final delivery status upstream | SVC-COMRETRY-005, SVC-COMRETRY-008 |

### 3.3. State

State is held in the member variables declared in [`ComRetry.hpp`](../ComRetry.hpp).

### 3.4. Configuration and Setup

The maximum number of retries is set with the `configure` function:

```c++
void configure(U32 num_retries  //!< Number of retries allowed
);
```

The setup behavior traces to the requirements as follows:

| Setup item | Behavior | Requirements |
|---|---|---|
| `configure()` `num_retries` | Maximum number of retries | SVC-COMRETRY-006 |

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

Delivery of one buffer that fails once and succeeds on the first retry:

```mermaid
sequenceDiagram
    participant Up as Upstream
    participant ComRetry
    participant Down as Communications adapter
    Up->>ComRetry: dataIn(buffer, context)
    ComRetry->>Down: dataOut(buffer, context)
    Down->>ComRetry: dataReturnIn(buffer, context)
    Down->>ComRetry: comStatusIn(FAILURE)
    Note over ComRetry: retries remain, wait for the adapter to recover
    Down->>ComRetry: comStatusIn(SUCCESS)
    ComRetry->>Down: dataOut(buffer, context)
    Down->>ComRetry: dataReturnIn(buffer, context)
    Down->>ComRetry: comStatusIn(SUCCESS)
    ComRetry->>Up: dataReturnOut(buffer, context)
    ComRetry->>Up: comStatusOut(SUCCESS)
```
## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| None | None |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/ComRetry/checks/index.html)
