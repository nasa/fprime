# Ref::DpDemo

## 1. Introduction

`Ref::DpDemo` is an active component. It demonstrates data products: on command it acquires a data product container, fills it with its demonstration records, and sends it.

## 2. Requirements

| ID | Requirement | Verification |
|---|---|---|
| REF-DPDEMO-001 | `Ref::DpDemo` shall provide a command to select a color and shall report the selected color in an event. | Inspection |
| REF-DPDEMO-002 | `Ref::DpDemo` shall provide a command that, for an immediate request, gets a data product container and applies to it the commanded processing type and, when non-zero, the commanded priority. | Integration Test |
| REF-DPDEMO-003 | `Ref::DpDemo` shall, on the first `run` call after a container is acquired, write its demonstration records to the container and send the container. | Integration Test |
| REF-DPDEMO-004 | `Ref::DpDemo` shall fail the `Dp` command and emit an event when `productGetOut` or `productRequestOut` is not connected or a container buffer cannot be acquired. | Inspection |
| REF-DPDEMO-005 | `Ref::DpDemo` shall provide a command that, for an asynchronous request, requests a data product container and, when it is received, applies to it the commanded processing type and, when non-zero, the commanded priority. | Inspection |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

![Component Ref.DpDemo](img/DpDemo.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `run` | `sync input` | `Svc.Sched` | Example port: receiving calls from the rate group. Writes the records and sends the container when a data product is in progress | REF-DPDEMO-003 |
| `productGetOut` | `product get` | `Fw.DpGet` | Data product get port | REF-DPDEMO-002, REF-DPDEMO-004 |
| `productRequestOut` | `product request` | `Fw.DpRequest` | Data product request port | REF-DPDEMO-004, REF-DPDEMO-005 |
| `productRecvIn` | `async product recv` | `Fw.DpResponse` | Data product receive port | REF-DPDEMO-004, REF-DPDEMO-005 |
| `productSendOut` | `product send` | `Fw.DpSend` | Data product send port | REF-DPDEMO-003 |
| `cmdIn` | `command recv` | `Fw.Cmd` | Port for receiving commands | REF-DPDEMO-001, REF-DPDEMO-002, REF-DPDEMO-004, REF-DPDEMO-005 |
| `cmdRegOut` | `command reg` | `Fw.CmdReg` | Port for sending command registrations | - |
| `cmdResponseOut` | `command resp` | `Fw.CmdResponse` | Port for sending command responses | REF-DPDEMO-001, REF-DPDEMO-002, REF-DPDEMO-004, REF-DPDEMO-005 |
| `logOut` | `event` | `Fw.Log` | Port for sending events to downlink | REF-DPDEMO-001, REF-DPDEMO-002, REF-DPDEMO-003, REF-DPDEMO-004, REF-DPDEMO-005 |
| `logTextOut` | `text event` | `Fw.LogText` | Port for sending textual representation of events | - |
| `tlmOut` | `telemetry` | `Fw.Tlm` | Port for sending telemetry channels to downlink | - |
| `timeCaller` | `time get` | `Fw.Time` | Port for requesting the current time | - |
| `prmGetOut` | `param get` | `Fw.PrmGet` | Port to return the value of a parameter | - |
| `prmSetOut` | `param set` | `Fw.PrmSet` | Port to set the value of a parameter | - |

### 3.3. State

State is held in the member variables declared in [`DpDemo.hpp`](../DpDemo.hpp).

### 3.4. Configuration and Setup

This component has no configuration constants and no setup function.

### 3.5. Port Handlers

The Ports table states what each handler does.

## 4. Data Product Format

| Record | Type | Description | Requirements |
|---|---|---|---|
| `ColorInfoStructRecord` | `ColorInfoStruct` | Data product record - struct record | - |
| `ColorEnumRecord` | `ColorEnum` | Data product record - enum | - |
| `StringRecord` | `StringAlias` | Data product record - string | REF-DPDEMO-003 |
| `BooleanRecord` | `BoolAlias` | Data product record - boolean | REF-DPDEMO-003 |
| `I32Record` | `I32Alias` | Data product record - I32 | REF-DPDEMO-003 |
| `F64Record` | `F64Alias` | Data product record - F64 | REF-DPDEMO-003 |
| `U32ArrayRecord` | `U32Array` | Data product record - U32 array record | REF-DPDEMO-003 |
| `F32ArrayRecord` | `F32Array` | Data product record - F32 array record | REF-DPDEMO-003 |
| `BooleanArrayRecord` | `BooleanArray` | Data product record - boolean array record | REF-DPDEMO-003 |
| `EnumArrayRecord` | `EnumArray` | Data product record - enum array record | REF-DPDEMO-003 |
| `StringArrayRecord` | `string size stringSize array` | Data product record - string array record | REF-DPDEMO-003 |
| `StructArrayRecord` | `StructWithStringMembers array` | Data product record - array record (structs) | REF-DPDEMO-003 |
| `ArrayArrayRecord` | `StringArray array` | Data product record - array record (arrays) | REF-DPDEMO-003 |
| `ArrayOfStringArrayRecord` | `ArrayOfStringArray` | Data product record - array record (string arrays) | REF-DPDEMO-003 |
| `StructWithEverythingRecord` | `StructWithEverything` | Data product record - struct record | REF-DPDEMO-003 |
| `ArrayOfStructsRecord` | `ArrayOfStructs` | Data product record - array of structs | REF-DPDEMO-003 |

| Container | Description | Requirements |
|---|---|---|
| `DpDemoContainer` | Data product container | REF-DPDEMO-002, REF-DPDEMO-003, REF-DPDEMO-005 |

## 5. Ground Interface

### 5.1. Commands

| Command | Kind | Description | Requirements |
|---|---|---|---|
| `SelectColor` | async | Select color | REF-DPDEMO-001 |
| `Dp` | sync | Command for generating a DP | REF-DPDEMO-002, REF-DPDEMO-004, REF-DPDEMO-005 |

### 5.2. Parameters

This component has no parameters.

### 5.3. Telemetry

This component has no telemetry.

### 5.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `ColorSelected` | activity high | Color selected event | REF-DPDEMO-001 |
| `DpStarted` | activity low | DP started event | REF-DPDEMO-002, REF-DPDEMO-005 |
| `DpComplete` | activity low | DP complete event | REF-DPDEMO-003 |
| `DpRecordFull` | warning low | DP container full with the given records and bytes, closing DP | - |
| `DpMemRequested` | activity low | Requesting the given number of bytes for the DP | REF-DPDEMO-002, REF-DPDEMO-005 |
| `DpMemReceived` | activity low | Received the given number of bytes for the DP | REF-DPDEMO-002 |
| `DpMemoryFail` | warning high | Failed to acquire a DP buffer | REF-DPDEMO-004 |
| `DpsNotConnected` | warning high | DP ports not connected | REF-DPDEMO-004 |

## 6. Example Uses

### Generate a Data Product

```mermaid
sequenceDiagram
    participant Ground
    participant RateGroup as Rate group
    participant DpDemo
    participant DpManager as Data product manager
    Ground->>DpDemo: Dp(reqType, priority, proc)
    Note over DpDemo: emit DpMemRequested
    alt reqType is IMMEDIATE
        DpDemo->>DpManager: productGetOut
        Note over DpDemo: emit DpStarted and DpMemReceived, respond OK
    else reqType is ASYNC
        DpDemo->>DpManager: productRequestOut
        DpManager->>DpDemo: productRecvIn
        Note over DpDemo: emit DpStarted, respond OK
    end
    RateGroup->>DpDemo: run
    Note over DpDemo: serialize the records, emit DpComplete
    DpDemo->>DpManager: productSendOut
```

## 7. Idiosyncrasies

| Documented | Observed |
|---|---|
| Event `DpRecordFull` reports a full container | The event is declared but never emitted |
| `Dp` starts a data product | A `Dp` command while a product is in progress replaces the held container without sending it once the new container is obtained (at the command for `IMMEDIATE`, on arrival for `ASYNC`); a failed `IMMEDIATE` request leaves the product in progress unchanged, and a failed `ASYNC` request abandons it without sending; a second `ASYNC` `Dp` before the container arrives overwrites the stored opcode and sequence number, so the first command gets no response and the second gets one for each request answered: `OK` when the container is received, `EXECUTION_ERROR` when the request fails |

## 8. Tests

This component has no unit tests. Integration tests are in [`test/int`](../test/int).

Component Development Checklist: [checklist.md](checklist.md)
