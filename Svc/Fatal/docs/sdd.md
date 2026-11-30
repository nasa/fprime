# Svc::FatalEvent Port

## 1. Introduction

The `Svc::FatalEvent` port announces a FATAL event with its ID and serialized arguments.

## 2. Design

### 2.1 Context

#### 2.1.1 Port Arguments

| Argument | Type | Description |
| --- | --- | --- |
| `Id` | `FwEventIdType` | ID of the FATAL event. |
| `args` | `Fw.LogBuffer` (`Fw::LogBuffer` in C++) | Serialized arguments of the FATAL event. The event definition determines which values are in the buffer. |

#### 2.1.2 Serializables

No serializables.

## 3. Change Log

Date | Description
---- | -----------
10/28/2015 |  Initial Version
11/30/2026 | Added serialized FATAL event arguments to the port.



