# Svc::PolyDb Component

## 1. Introduction

`Svc::PolyDb` is a passive component. The `Svc::PolyDb` component is meant to act as a resident database of values that components can use for checking or for data in algorithms. 

## 2. Requirements

The requirements for `Svc::PolyDb` are as follows:

Requirement | Description | Verification Method
----------- | ----------- | -------------------
PDB-001 | The `Svc::PolyDb` component shall store `Fw::PolyType` values. | Inspection, Unit Test
PDB-002 | The `Svc::PolyDb` component shall allow the `Fw::PolyType` values to be read and written. | Unit Test 
PDB-003 | The `Svc::PolyDb` component shall time tag the data | Unit Test 
PDB-004 | The `Svc::PolyDb` component shall report the measurement state of the data (good, stale, failure) | Unit Test 

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

The `Svc::PolyDb` component has the following component diagram:

![`Svc::PolyDb` Diagram](img/PolyDbBDD.jpg "Svc::PolyDb")

![Component Svc.PolyDb](img/PolyDb.svg)

### 3.2. Ports

The Svc::PolyDb component uses the following port types:

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `getValue` | `guarded input` | [`Svc.Poly`](../../PolyIf/docs/sdd.md) | Write `Fw::PolyType` values | PDB-002, PDB-003, PDB-004 |
| `setValue` | `guarded input` | [`Svc.Poly`](../../PolyIf/docs/sdd.md) | Write `Fw::PolyType` values | PDB-001, PDB-002, PDB-003, PDB-004 |

### 3.3. State

`Svc::PolyDb` has no state machines.

### 3.4. Configuration and Setup

Users can customize the index name by modifying the `config/PolyDbCfg.fpp` file in their own configuration directory.

### 3.5. Port Handlers

`Fw::PolyType` is different from binary telemetry in that it is not in a serialized form, but is stored as the native type.
The component stores a table of `Fw::PolyType' objects which are read and written by a table index enumeration. 
The table is protected by a mutex to prevent simultaneous access.

Note that users should understand how the `Fw::PolyType` works to avoid asserts when reading a different type than was written. To avoid asserts, user code can verify the expected type matches by calling the correct `isXX()` function before trying to read the value out. The `PolyDb` will not assert on the read or write of a `Fw::PolyType` if there is a type mismatch. This only happens when trying to read out the value stored in the `Fw::PolyType`.

### 3.6. Algorithms

`Svc::PolyDb` has no significant algorithms.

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

### Read and Write Values

The following diagram shows how components can share a value by having one component write the value, and the other read it:

![Read and Write Values](img/PolyDbReadWriteScenario.jpg) 

```mermaid
sequenceDiagram
    participant Writer as Writing component
    participant PolyDb
    participant Reader as Reading component
    Writer->>PolyDb: setValue(entry, status, time, val)
    Note over PolyDb: store status, time and value at entry
    Reader->>PolyDb: getValue(entry, status, time, val)
    PolyDb-->>Reader: stored status, time and value
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| None | None |

## 7. Tests

To see unit test coverage run fprime-util check --coverage

### Module Checklists

Checklist |
-------- |
[Design](Checklist_Design.xlsx) |
[Code](Checklist_Code.xlsx) |
[Unit Test](Checklist_Unit_Test.xls) |

## Change Log

Date | Description
---- | -----------
6/19/2015 | Design review edits
7/22/2015 | Design review actions 
9/15.2015 | Unit Test actions

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/PolyDb/checks/index.html)
