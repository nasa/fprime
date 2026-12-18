# Svc::Ccsds::ApidManager

## 1. Introduction

`Svc::Ccsds::ApidManager` is a passive component. The `Svc::Ccsds::ApidManager` component manages CCSDS Application Process Identifier (APID) sequence counts for the F Prime communications stack. It provides per-APID sequence count tracking and validation, supporting the construction and checking of CCSDS Space Packet headers by other components (such as `SpacePacketFramer` and `SpacePacketDeframer`).

The `ApidManager` is typically used in conjunction with the [`SpacePacketFramer`](../../SpacePacketFramer/docs/sdd.md) (to provide incrementing sequence counts for each APID) and the [`SpacePacketDeframer`](../../SpacePacketDeframer/docs/sdd.md) (to validate received sequence counts and detect dropped or out-of-order packets).

## 2. Requirements

| Name                              | Description                                                                 | Validation           |
|-----------------------------------|-----------------------------------------------------------------------------|----------------------|
| SVC-Ccsds-APID-MANAGER-001         | The ApidManager shall track a 14-bit sequence count for each APID.          | Unit Test            |
| SVC-Ccsds-APID-MANAGER-002         | The ApidManager shall provide the current sequence count for a given APID.  | Unit Test            |
| SVC-Ccsds-APID-MANAGER-003         | The ApidManager shall increment the sequence count for each APID on request.| Unit Test            |
| SVC-Ccsds-APID-MANAGER-004         | The ApidManager shall provide validation of a received sequence counts for each APID.  | Unit Test |
| SVC-Ccsds-APID-MANAGER-005         | The ApidManager shall emit an event if an unexpected sequence count is received.| Unit Test        |
| SVC-Ccsds-APID-MANAGER-007         | The ApidManager shall synchronize the onboard sequence count if a mismatch is detected.| Unit Test   |
| SVC-Ccsds-APID-MANAGER-008         | The ApidManager shall maintain Packet Sequence Counts per CCSDS 133.0-B-2 (Space Packet Protocol), subject to the deviations listed under Idiosyncrasies. | Inspection |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| [Space Packet Protocol](https://ccsds.org/Pubs/133x0b2e2.pdf) | CCSDS 133.0-B-2 (June 2020) | Standard | Packet Sequence Count (Section 4.1.3.4.3) |

## 3. Design

### 3.1. Component Diagram

![Component Svc.Ccsds.ApidManager](img/ApidManager.svg)

Special ports: `timeCaller` (time get), `logTextOut` (text event), `logOut` (event).

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `validateApidSeqCountIn` | `guarded input` | `Ccsds.ApidSequenceCount` | Validates a received sequence count for a given APID. | SVC-Ccsds-APID-MANAGER-001, SVC-Ccsds-APID-MANAGER-004, SVC-Ccsds-APID-MANAGER-005, SVC-Ccsds-APID-MANAGER-007, SVC-Ccsds-APID-MANAGER-008 |
| `getApidSeqCountIn` | `guarded input` | `Ccsds.ApidSequenceCount` | Returns and increments the sequence count for a given APID. | SVC-Ccsds-APID-MANAGER-001, SVC-Ccsds-APID-MANAGER-002, SVC-Ccsds-APID-MANAGER-003, SVC-Ccsds-APID-MANAGER-008 |
| `timeCaller` | `time get` | `Fw.Time` | Gets the time for event time stamps. | - |
| `logTextOut` | `text event` | `Fw.LogText` | Emits events as text. | - |
| `logOut` | `event` | `Fw.Log` | Emits events. | SVC-Ccsds-APID-MANAGER-005 |

### 3.3. State

- Maintains a `Fw::ArrayMap` of APIDs and their associated 14-bit sequence counts. The map is sized to the number of APIDs configured in the ComCfg.Apid enum.

### 3.4. Configuration and Setup

The map capacity is the constant `MAX_TRACKED_APIDS` in `ApidManager.hpp`; there is no setup function.

```cpp
static constexpr U16 MAX_TRACKED_APIDS = ComCfg::Apid::NUM_CONSTANTS;
```

### 3.5. Port Handlers

- Provides a way to retrieve the current sequence count for a given APID through a port call.
- Provides a way to validate a received sequence count for a given APID through a port call.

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
| `UnexpectedSequenceCount` | warning low | Received an unexpected sequence count for an APID. | SVC-Ccsds-APID-MANAGER-005 |

## 5. Example Uses

### Usage

- The `getApidSeqCountIn` port is called by a component (e.g., `SpacePacketFramer`) to obtain and increment the sequence count for a given APID when constructing a new Space Packet.
- The `validateApidSeqCountIn` port is called by a component (e.g., `SpacePacketDeframer`) to check the sequence count of a received Space Packet. If the count does not match the expected value, an event is logged and the onboard count is synchronized.

### Sequence Diagram

```mermaid
sequenceDiagram
    participant Framer as Framing component (e.g. SpacePacketFramer)
    participant Apid as ApidManager
    participant Deframer as Deframing component (e.g. SpacePacketDeframer)
    participant Events as Event log (logOut)
    Framer->>Apid: getApidSeqCountIn(apid)
    Apid->>Apid: store next count for apid (modulo 2^14)
    Apid-->>Framer: current sequence count
    Deframer->>Apid: validateApidSeqCountIn(apid, received count)
    Apid->>Apid: read expected count and store next count for apid
    opt received count differs from expected count
        Apid->>Events: UnexpectedSequenceCount(transmitted, expected)
        Apid->>Apid: store received count + 1 (modulo 2^14) for apid
    end
    Apid-->>Deframer: received count
```

## 6. Idiosyncrasies

The table lists the violations, simplifications and assumptions of this component that may not be fully compliant with CCSDS 133.0-B-2.

| Standard clause | Kind | Description | Code |
|---|---|---|---|
| 4.1.3.4.3.4 | Simplification | Sequence counts are not persisted: every APID restarts at 0 when the component is constructed. | `ApidManager.cpp:46-48` |
| 4.1.3.4.3.3 | Assumption | One count is kept per APID for both ports; an APID that is both generated (`getApidSeqCountIn`) and validated (`validateApidSeqCountIn`) through one instance shares its count. | `ApidManager.cpp:24-39`, `ApidManager.hpp:87` |
| 4.1.3.4.3.3 | Assumption | Counts are keyed by `ComCfg.Apid` values; APIDs that callers map to `INVALID_UNINITIALIZED` share one count. | `ApidManager.cpp:45-55` |
| 4.1.3.4.3.2 | Simplification | The Packet Name option is not supported; the 14-bit field is always a count. | `ApidManager.cpp:58-60` |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

## See Also

- [`Svc::Ccsds::SpacePacketFramer`](../../SpacePacketFramer/docs/sdd.md)
- [`Svc::Ccsds::SpacePacketDeframer`](../../SpacePacketDeframer/docs/sdd.md)
- [CCSDS Space Packet Protocol (CCSDS 133.0-B-2)](https://ccsds.org/Pubs/133x0b2e2.pdf)

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/ApidManager/checks/index.html)
