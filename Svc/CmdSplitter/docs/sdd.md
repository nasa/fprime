# Svc::CmdSplitter Component

## 1. Introduction

`Svc::CmdSplitter` is a passive component.
The `Svc::CmdSplitter` splits an uplinked command execution to two separate `Svc::CmdDispatcher` components: one "local" and the other "remote". This splitting is done by opcode where local commands are commands whose opcode is less than a configured base and remote commands are those opcodes equal to or larger than that configured base setting. `Svc::CmdSplitter` is intended to be used as part of the hub pattern to route command to a command dispatcher in the remote deployment.

All input and output are done through port arrays that mirror the port array of input commands to the command dispatcher. In this way `Svc::CmdSplitter` may support multiple command sources in the same manner that `Svc::CmdDispatcher` does.

## 2. Requirements

The requirements for `Svc::CmdSplitter` are as follows:

| Requirement          | Description                                                                                          | Verification Method |
|----------------------|------------------------------------------------------------------------------------------------------|---------------------|
| SVC-CMD-SPLITTER-000 | The `Svc::CmdSplitter` component shall support multiple command sources.                             | Unit Test           |
| SVC-CMD-SPLITTER-001 | The `Svc::CmdSplitter` component shall accept incoming command buffers.                              | Unit Test           |
| SVC-CMD-SPLITTER-002 | The `Svc::CmdSplitter` component shall route commands under a configured value to the "local" port.  | Unit Test           |
| SVC-CMD-SPLITTER-003 | The `Svc::CmdSplitter` component shall route commands at or above a configured value to the "remote" port. | Unit Test           |
| SVC-CMD-SPLITTER-004 | The `Svc::CmdSplitter` component shall route commands to the "local" port when an error occurs.      | Unit Test           |
| SVC-CMD-SPLITTER-005 | The `Svc::CmdSplitter` component shall forward command status responses.                             | Unit Test           |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

![Component Svc.CmdSplitter](img/CmdSplitter.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `CmdBuff` | `sync input [CmdSplitterPorts]` | `Fw.Com` | Array of incoming command buffer. | SVC-CMD-SPLITTER-000, SVC-CMD-SPLITTER-001 |
| `seqCmdStatus` | `sync input [CmdSplitterPorts]` | `Fw.CmdResponse` | Array of incoming command status from both local and remote dispatchers. | SVC-CMD-SPLITTER-005 |
| `LocalCmd` | `output [CmdSplitterPorts]` | `Fw.Com` | Array of outgoing command buffer for local command dispatcher. | SVC-CMD-SPLITTER-002, SVC-CMD-SPLITTER-004 |
| `RemoteCmd` | `output [CmdSplitterPorts]` | `Fw.Com` | Array of outgoing command buffer for remote command dispatcher. | SVC-CMD-SPLITTER-003 |
| `forwardSeqCmdStatus` | `output [CmdSplitterPorts]` | `Fw.CmdResponse` | Array of outgoing forwarded command status. | SVC-CMD-SPLITTER-000, SVC-CMD-SPLITTER-005 |

> Port arrays mirror those of the command dispatcher in order to support multiple sources in the same fashion that command dispatcher does.

### 3.3. State

`Svc::CmdSplitter` has only one internal state variable: `m_remoteBase` the configured base opcode for remote opcodes. This is set by a call to the `configure()` method at system start-up.

### 3.4. Configuration and Setup

The base opcode for remote commands is set with `configure`, and the size of the port arrays with the `CmdSplitterPorts` constant in `AcConstants.fpp`:

```c++
void configure(const FwOpcodeType remoteBaseOpcode /*!< Base remote opcode*/);
```

```
constant CmdSplitterPorts = CmdDispatcherSequencePorts
```

### 3.5. Port Handlers

The `Svc::CmdSplitter` routes an incoming command buffer of type `Fw::ComBuffer` to a local or remote command dispatcher.  This is done by comparing the command's opcode to the configured base opcode value. All command responses are forwarded through.

### 3.6. Algorithms

`Svc::CmdSplitter` has no significant algorithms.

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

### Functional Description

```mermaid
sequenceDiagram
    participant Src as Command source
    participant Split as CmdSplitter
    participant Local as Local CmdDispatcher
    participant Remote as Remote CmdDispatcher
    Src->>Split: CmdBuff[N]
    alt deserialization fails or opcode below remote base
        Split->>Local: LocalCmd[N]
        Local->>Split: seqCmdStatus[N]
    else opcode at or above remote base
        Split->>Remote: RemoteCmd[N]
        Remote->>Split: seqCmdStatus[N]
    end
    Split->>Src: forwardSeqCmdStatus[N]
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| None | None |

## 7. Tests

To see unit test coverage run `fprime-util check --coverage` in the `Svc::CmdSplitter` directory

## Change Log

| Date       | Description                     |
|------------|---------------------------------|
| 2023-06-12 | Initial                         |
| 2023-09-27 | Support multiple command inputs |

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/CmdSplitter/checks/index.html)
