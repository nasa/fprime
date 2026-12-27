# Svc::Ccsds::AsmFramer

## 1. Introduction

`Svc::Ccsds::AsmFramer` is a passive component. The `Svc::Ccsds::AsmFramer` is an implementation of the [FramerInterface](../../../Interfaces/docs/sdd.md) that prepends the CCSDS Attached Sync Marker (ASM) to transfer frames, producing Sync-Marked Transfer Frames (SMTFs) as specified by [CCSDS 131.0-B-5, TM Synchronization and Channel Coding](https://ccsds.org/Pubs/131x0b5.pdf), Section 9. CCSDS 131.0-B-6 supersedes that issue; this component follows 131.0-B-5.

It receives a transfer frame (e.g. a TM or AOS Transfer Frame) on its input port and produces the same frame preceded by the ASM on its output port. The frame content is not modified: per the standard, the ASM is not part of the transfer frame; it is a marker attached ahead of the data it delimits (Standard 9.4) so the receiving end can acquire frame synchronization (Standard 9.2).

The `Svc::Ccsds::AsmFramer` is designed to chain downstream of a transfer frame framer such as [`Svc::Ccsds::TmFramer`](../../TmFramer/docs/sdd.md) or [`Svc::Ccsds::AosFramer`](../../AosFramer/docs/sdd.md), and upstream of a Communications Adapter such as [`Svc::ComStub`](../../../ComStub/docs/sdd.md).

## 2. Requirements

| Name | Description | Validation |
|---|---|---|
| SVC-CCSDS-ASM-FRAMER-001 | The AsmFramer shall implement the `Svc.FramerInterface`. | Inspection, Unit Test |
| SVC-CCSDS-ASM-FRAMER-002 | The AsmFramer shall prepend an Attached Sync Marker to each frame received on `dataIn` and emit the resulting Sync-Marked Transfer Frame on `dataOut`, per CCSDS 131.0-B-5 Section 9.4. | Unit Test |
| SVC-CCSDS-ASM-FRAMER-003 | The AsmFramer shall default to the 32-bit ASM pattern `0x1ACFFC1D` (CCSDS 131.0-B-5 Section 9.3.1). | Unit Test, Inspection |
| SVC-CCSDS-ASM-FRAMER-004 | The AsmFramer shall allow projects to configure the ASM pattern and length (up to `Svc.AsmFramerCfg.AsmMaxSize` bytes, 128 bits by default) at initialization to support the coded-data ASMs of CCSDS 131.0-B-5 Sections 9.3.2–9.3.5. | Unit Test |
| SVC-CCSDS-ASM-FRAMER-010 | The AsmFramer shall accept a zero-length ASM configuration that disables the marker, forwarding frames unchanged. | Unit Test |
| SVC-CCSDS-ASM-FRAMER-011 | The AsmFramer shall reject, by assertion, a configuration whose length exceeds `Svc.AsmFramerCfg.AsmMaxSize`, whose non-zero length is shorter than 4 bytes (the shortest CCSDS 131.0-B-5 pattern; shorter markers false-sync on random data), or whose pattern is null with a non-zero length, and any reconfiguration while a frame is outstanding. | Unit Test |
| SVC-CCSDS-ASM-FRAMER-005 | The AsmFramer shall not alter, reorder, or drop payload frame data. | Unit Test |
| SVC-CCSDS-ASM-FRAMER-006 | The AsmFramer shall return ownership of the input buffer via `dataReturnOut` only once the emitted SMTF buffer has been returned on `dataReturnIn`, preserving the upstream framer's flow-control handshake with the com adapter. | Unit Test |
| SVC-CCSDS-ASM-FRAMER-007 | The AsmFramer shall use an internal frame buffer and shall only accept new data when it owns that buffer; the buffer is returned via `dataReturnIn`. | Unit Test |
| SVC-CCSDS-ASM-FRAMER-008 | The AsmFramer shall pass communication status from `comStatusIn` through to `comStatusOut` per the Framer Status Protocol. | Unit Test |
| SVC-CCSDS-ASM-FRAMER-009 | The AsmFramer shall accept frames up to `Svc.AsmFramerCfg.MaxFrameSize` bytes (default `ComCfg.AosMaxFrameFixedSize`, which also covers `ComCfg.TmFrameFixedSize`) and shall assert if input data exceeds that bound. | Unit Test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| [TM Synchronization and Channel Coding](https://ccsds.org/wp-content/uploads/gravity_forms/5-448e85c647331d9cbaf66c096458bdd5/2026/05/131x0b5s.pdf) | CCSDS 131.0-B-5 (September 2023; historical issue, superseded by CCSDS 131.0-B-6) | Standard | Attached Sync Marker patterns and location (Section 9) |

## 3. Design

### 3.1. Component Diagram

![Component Svc.Ccsds.AsmFramer](img/AsmFramer.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `dataIn` | `sync input` | `Svc.ComDataWithContext` | Receives a transfer frame to sync-mark, in a Fw::Buffer with optional context | SVC-CCSDS-ASM-FRAMER-001, SVC-CCSDS-ASM-FRAMER-002, SVC-CCSDS-ASM-FRAMER-005, SVC-CCSDS-ASM-FRAMER-007, SVC-CCSDS-ASM-FRAMER-009, SVC-CCSDS-ASM-FRAMER-010 |
| `dataOut` | `output` | `Svc.ComDataWithContext` | Outputs the Sync-Marked Transfer Frame (ASM + frame) | SVC-CCSDS-ASM-FRAMER-001, SVC-CCSDS-ASM-FRAMER-002, SVC-CCSDS-ASM-FRAMER-003, SVC-CCSDS-ASM-FRAMER-004, SVC-CCSDS-ASM-FRAMER-005, SVC-CCSDS-ASM-FRAMER-010 |
| `dataReturnOut` | `output` | `Svc.ComDataWithContext` | Returns ownership of the incoming Fw::Buffer to its sender, with the context received on `dataIn`, once the emitted SMTF buffer has come back on `dataReturnIn` | SVC-CCSDS-ASM-FRAMER-001, SVC-CCSDS-ASM-FRAMER-006 |
| `dataReturnIn` | `sync input` | `Svc.ComDataWithContext` | Receives back ownership of the emitted SMTF buffer | SVC-CCSDS-ASM-FRAMER-001, SVC-CCSDS-ASM-FRAMER-006, SVC-CCSDS-ASM-FRAMER-007 |
| `comStatusIn` | `sync input` | `Fw.SuccessCondition` | Receives status from the downstream communication adapter | SVC-CCSDS-ASM-FRAMER-001, SVC-CCSDS-ASM-FRAMER-008 |
| `comStatusOut` | `output` | `Fw.SuccessCondition` | Passes status through to the upstream framer per the [Framer Status Protocol](../../../../docs/reference/communication-adapter-interface.md#framer-status-protocol) | SVC-CCSDS-ASM-FRAMER-001, SVC-CCSDS-ASM-FRAMER-008 |

### 3.3. State

State is held in the member variables declared in [`AsmFramer.hpp`](../AsmFramer.hpp).

### 3.4. Configuration and Setup

#### ASM Patterns

By default the AsmFramer uses the 32-bit ASM pattern `0x1ACFFC1D`, which the standard specifies for uncoded, convolutionally coded, Reed-Solomon, concatenated, rate-7/8 Transfer-Frame LDPC, and SMTF-stream LDPC coded data (Standard 9.3.1, 9.3.3 and 9.3.5, figure 9-1).

Projects using other channel coding may configure the appropriate pattern at initialization via `configure()`. Note that CCSDS 131.0-B-5 Section 9.4.1 attaches the Turbo, Transfer-Frame-LDPC, and Reed-Solomon ASMs to the *encoded* codeword or codeblock, and Section 9.5 forbids feeding the ASM to those encoders: select a coded-data pattern only when the frames arriving on `dataIn` are already encoded, or when the downstream coder passes the marker uncoded. With a downstream encoder that encodes its whole input, keep the default pattern and let the coder attach its own ASM. For example:

```cpp
// Rate-1/2 Turbo and rates 1/2, 2/3, 4/5 Transfer-Frame LDPC (Standard figure 9-2)
static const U8 turboAsm[] = {0x03, 0x47, 0x76, 0xC7, 0x27, 0x28, 0x95, 0xB0};
asmFramer.configure(Fw::ConstByteArray(turboAsm, sizeof(turboAsm)));
```

The standard's patterns are 32, 64, 96, 128, and 192 bits long (Standard 9.3.1–9.3.5). The AsmFramer accepts patterns up to `Svc.AsmFramerCfg.AsmMaxSize` bytes (default 16, i.e. 128 bits, the rate-1/4 Turbo pattern); this is an implementation bound, chosen to keep the internal buffer small, and the 192-bit rate-1/6 Turbo pattern is not supported by default. Projects needing it raise `Svc.AsmFramerCfg.AsmMaxSize` in their configuration, which also grows the internal buffer; note that the `fprime-gds` ASM deframer accepts `--asm` patterns of at most 16 bytes, so a longer flight marker also requires a project-supplied ground deframer.

An enabled marker must be at least 4 bytes (the shortest standard pattern): a 1–3 byte marker would false-sync the ground deframer on random channel data at 2^-(8 × size) per byte position, so `configure()` rejects such lengths by assertion.

Configuring a zero-length pattern (`Fw::ConstByteArray(nullptr, 0)`) disables the marker: frames are forwarded unchanged. This lets a topology keep the AsmFramer in place and select at initialization whether the downlink is sync-marked.

The setup behavior traces to the requirements as follows:

| Setup item | Behavior | Requirements |
|---|---|---|
| `configure()` | Asserts on a pattern longer than `Svc.AsmFramerCfg.AsmMaxSize` or a non-zero length under 4 bytes | SVC-CCSDS-ASM-FRAMER-011 |

### 3.5. Port Handlers

The `Svc::Ccsds::AsmFramer` uses an internal (member) buffer sized to hold the largest supported ASM (`Svc.AsmFramerCfg.AsmMaxSize`) plus the largest accepted frame (`Svc.AsmFramerCfg.MaxFrameSize`, by default `ComCfg.AosMaxFrameFixedSize` so either upstream framer fits; TM-only projects may lower it to `ComCfg.TmFrameFixedSize`, which is also the compile-time minimum enforced by a `static_assert`). Input frames larger than that bound are rejected with an assertion. The buffer **must** be returned to the AsmFramer via the `dataReturnIn` port once it has been used or consumed. Should a component want to use the frame data past the time it is returned, the data should be copied before the buffer is returned via `dataReturnIn`.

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

### Usage Example

Projects insert an `AsmFramer` instance between the transfer-frame layer and the com interface on the downlink path only; the uplink connections (`comStub.dataOut -> ComCcsds.TmTcFraming.framedDataIn`, `ComCcsds.TmTcFraming.framedDataReturnOut -> comStub.dataReturnIn`) stay wired directly, since TC uplink carries no ASM. For example with the `ComCcsds` split subtopologies:

```fpp
ComCcsds.TmTcFraming.framedDataOut -> asmFramer.dataIn
asmFramer.dataReturnOut            -> ComCcsds.TmTcFraming.framedDataReturnIn
asmFramer.dataOut                  -> comStub.dataIn
comStub.dataReturnOut              -> asmFramer.dataReturnIn
comStub.comStatusOut               -> asmFramer.comStatusIn
asmFramer.comStatusOut             -> ComCcsds.TmTcFraming.framedComStatusIn
```

On the ground side, the matching `fprime-gds` deframing chain is selected with
`--framing-selection space-packet-space-data-link-asm`.
**Note:** this selection requires an `fprime-gds` release that includes the ASM deframer plugin
([nasa/fprime-gds#337](https://github.com/nasa/fprime-gds/pull/337)); releases up to 4.4.1 reject it
and cannot synchronize on an ASM-marked downlink. Until then the matching ground deframer must be
provided by the project.

> [!WARNING]
> The marker is fixed at initialization: `configure()` cannot be called once frames are flowing, and the component emits no event or telemetry channel. If the flight pattern or length (including the zero-length "disabled" setting) does not match the ground deframer's `--asm`, or an upstream `AosFramer` frame size does not match the ground's `--frame-size` (which defaults to `ComCfg.TmFrameFixedSize`), the ground never acquires frame synchronization and all downlink is lost with no flight-side indication. Treat the flight ASM configuration and the ground `--asm`/`--frame-size` settings as one configuration item and verify them together before flight.

The following diagram shows one transfer frame passing through an `asmFramer` instance connected as above.

```mermaid
sequenceDiagram
    participant up as ComCcsds.TmTcFraming
    participant asm as asmFramer
    participant com as comStub
    up->>asm: Transfer frame F [dataIn]
    asm->>asm: Copy ASM and F into member buffer S
    asm->>com: Sync-Marked Transfer Frame S [dataOut]
    com->>asm: Return S [dataReturnIn]
    asm->>up: Return F [dataReturnOut]
    com->>asm: Status [comStatusIn]
    asm->>up: Status [comStatusOut]
```

## 6. Idiosyncrasies

The table lists the violations, simplifications and assumptions of this component that may not be fully compliant with CCSDS 131.0-B-5.

| Standard clause | Kind | Description | Code |
|---|---|---|---|
| 9.3.2 | Simplification | The 192-bit ASM of rate-1/6 Turbo coded data is rejected unless the project raises `Svc.AsmFramerCfg.AsmMaxSize` above its default of 16 bytes. | `default/config/AsmFramerCfg.fpp:11`, `AsmFramer.cpp:42` |
| 9.3.1–9.3.5 | Assumption | The configured pattern is not checked against the standard's patterns: any pattern of 4 to `AsmMaxSize` bytes is accepted. | `AsmFramer.cpp:42-50` |
| 9.2.1 | Violation | A zero-length pattern disables the marker; the output is then not a Sync-Marked Transfer Frame. | `AsmFramer.cpp:43`, `AsmFramer.cpp:71-73` |
| 9.4.1, 9.5 | Assumption | The marker is prepended to the data received on `dataIn` as is; with Reed-Solomon, Turbo or Transfer-Frame LDPC coding that data must already be the codeblock or codeword. | `AsmFramer.cpp:71-76` |
| Sections 3–8, 10 | Simplification | Channel coding and pseudo-randomization are not performed; they are left to downstream components or hardware. | `AsmFramer.cpp:57-90` |

## 7. Tests

Unit tests are in [`test/ut`](../test/ut).

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AsmFramer/checks/index.html)
