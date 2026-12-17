# Svc::Version

## 1. Introduction

`Svc::Version` is a passive component. Tracks versions for framework,project, libraries and user defined project specific versions.

## 2. Requirements

| Name | Description | Rationale | Validation |
|---|---|---|---|
|SVC-VERSION-001|`Svc::Version` upon startup shall generate an event and a telemetry channel with version for framework.| This is to provide transparency on framework version being used|Unit Test|
|SVC-VERSION-002|`Svc::Version` upon startup shall generate an event and a telemetry channel with version for project | This is to provide transparency on project version being used|Unit Test|
|SVC-VERSION-003|`Svc::Version` upon startup shall generate events and telemetry channels (upto 10) with versions for library.| Transparency on different library versions|Unit Test|
|SVC-VERSION-004|`Svc::Version` upon startup shall make verbosity on custom versions configurable.| Verbosity will enable/disable the channel generation but will not effect the event generation|Unit Test|
|SVC-VERSION-005|`Svc::Version` shall provide a ground command to request events and telemetry on framework version| Accessibility on demand|Unit Test|
|SVC-VERSION-006|`Svc::Version` shall provide a ground command to request events and telemetry on project version| Accessibility on demand|Unit Test|
|SVC-VERSION-007|`Svc::Version` shall provide a ground command to request events and telemetry channels (upto 10) on library versions| Accessibility on demand|Unit Test|
|SVC-VERSION-008|`Svc::Version` shall provide a ground command to request events and telemetry channels (upto 32) on custom versions| Accessibility on demand. Verbosity configuration will determine the channel generation|Unit Test|
|SVC-VERSION-009|`Svc::Version` shall provide a ground command to enable/disable verbosity on custom versions| Accessibility on demand|Unit Test|
|SVC-VERSION-010|`Svc::Version` shall provide a telemetry channel on framework version| Accessibility to versions being used|Unit Test|
|SVC-VERSION-011|`Svc::Version` shall provide a telemetry channel on project version| Accessibility to versions being used|Unit Test|
|SVC-VERSION-012|`Svc::Version` shall provide upto 10 telemetry channels on library versions| Accessibility to versions being used|Unit Test|
|SVC-VERSION-013|`Svc::Version` shall provide upto 32 telemetry channels on custom versions| Accessibility to versions being used. Only accessible if verbosity is enabled|Unit Test|
|SVC-VERSION-014|`Svc::Version` shall provide an interface for other components to set custom versions.| Enables projects to set hardware and FPGA versions, say, as needed. Also generates Events, and TLM based on verbosity configuration|Unit Test|
|SVC-VERSION-015|`Svc::Version` shall provide an interface for other components to get custom versions.| Returns the stored version string and status; generates no event or telemetry|Unit Test|
|SVC-VERSION-016|`Svc::Version` shall provide a scheduled input port that periodically re-emits the framework, project and library version telemetry channels, and the populated custom version telemetry channels when verbosity is enabled, without generating events.| Allows ground systems that connect after startup, or that miss the one-shot telemetry write, to receive version telemetry periodically without flooding the event log|Unit Test|

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

![Component Svc.Version](img/Version.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `getVersion` | `guarded input` | `Svc.Version` | Return a stored custom version | SVC-VERSION-015 |
| `setVersion` | `guarded input` | `Svc.Version` | Store and report a custom version | SVC-VERSION-014 |
| `schedIn` | `guarded input` | `Svc.Sched` | Re-emit version telemetry without events | SVC-VERSION-016 |
| `cmdIn` | `command recv` | `Fw.Cmd` | Receive the `ENABLE` and `VERSION` commands | SVC-VERSION-005, SVC-VERSION-006, SVC-VERSION-007, SVC-VERSION-008, SVC-VERSION-009 |
| `cmdRegOut` | `command reg` | `Fw.CmdReg` | Register commands | - |
| `cmdResponseOut` | `command resp` | `Fw.CmdResponse` | Report command completion status | SVC-VERSION-005, SVC-VERSION-006, SVC-VERSION-007, SVC-VERSION-008, SVC-VERSION-009 |
| `logOut` | `event` | `Fw.Log` | Send version events | SVC-VERSION-001, SVC-VERSION-002, SVC-VERSION-003, SVC-VERSION-005, SVC-VERSION-006, SVC-VERSION-007, SVC-VERSION-008 |
| `logTextOut` | `text event` | `Fw.LogText` | Send version events as text | - |
| `tlmOut` | `telemetry` | `Fw.Tlm` | Send version telemetry channels | SVC-VERSION-001, SVC-VERSION-002, SVC-VERSION-003, SVC-VERSION-005, SVC-VERSION-006, SVC-VERSION-007, SVC-VERSION-008, SVC-VERSION-010, SVC-VERSION-011, SVC-VERSION-012, SVC-VERSION-013, SVC-VERSION-016 |
| `timeCaller` | `time get` | `Fw.Time` | Time-tag events and telemetry | - |

### 3.3. State

State is held in the member variables declared in [`Version.hpp`](../Version.hpp).

### 3.4. Configuration and Setup

#### Emitting Versions on Start-Up

The version component can emit versions on startup by calling `version.start();` during start tasks.

The setup behavior traces to the requirements as follows:

| Setup item | Behavior | Requirements |
|---|---|---|
| `config()` `enable` | Verbosity of custom versions at startup | SVC-VERSION-004 |

### 3.5. Port Handlers

#### Periodically Re-Emitting Versions

The version component exposes an optional scheduled input port, `schedIn` (`Svc.Sched`), that can be connected to a rate group or other scheduler. On each invocation, `schedIn_handler` re-emits all version telemetry channels (framework, project, library and custom) **without** generating events, so operators can confirm version telemetry on a periodic basis without flooding the event log. Each invocation re-writes up to 44 channels (2 + 10 library + 32 custom) even though their values rarely change, which adds to downlink bandwidth and to `TlmChan`'s `TLMCHAN_MAX_ENTRIES_PER_RUN` budget; connect `schedIn` to a slow rate group (e.g. 1 Hz or slower) sized for the link.

This is achieved via a `sendEvent` function argument (default `true`) on the internal version-emit helpers, which decouples telemetry writes from event emission. The scheduled handler calls each helper with `sendEvent = false`:

- Framework, project and library telemetry are always re-emitted.
- Custom-version telemetry remains gated by the existing `ENABLE` verbosity configuration (see SVC-VERSION-013).

The port is optional and additive: deployments that do not connect `schedIn` are unaffected, and the startup (`start()`) and `VERSION` command paths continue to emit events as before (`sendEvent = true`). The `CdhCore` subtopology does not connect `version.schedIn`; deployments using `CdhCore` that want periodic re-emission connect `CdhCore.version.schedIn` to a rate group in their own topology.

### 3.6. Custom Version Slots


Custom versions are keyed by the project-defined `Svc.VersionCfg.VersionEnum` (see `config/VersionCfg.fpp`). Each enumerator occupies one telemetry channel: enumerator 0 is reported on `CustomVersion01`, enumerator 1 on `CustomVersion02`, and so on up to `CustomVersion32`. A project may therefore define at most 32 enumerators; a `static_assert` in `Svc::Version` rejects larger enumerations at compile time. Deployments that use `Svc::TlmPacketizer` must place every `CustomVersionNN` channel in a packet or in the `omit` list, including slots the project does not use.

## 4. Ground Interface

### 4.1. Commands

| Command | Kind | Description | Requirements |
|---|---|---|---|
| `ENABLE` | guarded | Enable or disable custom version verbosity: when disabled, the `CustomVersionNN` telemetry channels are not written; `CustomVersions` events are emitted regardless | SVC-VERSION-009 |
| `VERSION` | guarded | Report version as Event and write the version telemetry | SVC-VERSION-005, SVC-VERSION-006, SVC-VERSION-007, SVC-VERSION-008 |

### 4.2. Parameters

This component has no parameters.

### 4.3. Telemetry

| Channel | Type | Description | Requirements |
|---|---|---|---|
| `FrameworkVersion` | `string size 40` | Software framework version | SVC-VERSION-001, SVC-VERSION-005, SVC-VERSION-010, SVC-VERSION-016 |
| `ProjectVersion` | `string size 40` | Software project version | SVC-VERSION-002, SVC-VERSION-006, SVC-VERSION-011, SVC-VERSION-016 |
| `CustomVersion01` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 0 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion02` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 1 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion03` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 2 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion04` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 3 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion05` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 4 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion06` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 5 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion07` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 6 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion08` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 7 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion09` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 8 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion10` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 9 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `LibraryVersion01` | `string size 40` | Library version, entry 0 of `Project::Version::LIBRARY_VERSIONS` | SVC-VERSION-003, SVC-VERSION-007, SVC-VERSION-012, SVC-VERSION-016 |
| `LibraryVersion02` | `string size 40` | Library version, entry 1 of `Project::Version::LIBRARY_VERSIONS` | SVC-VERSION-003, SVC-VERSION-007, SVC-VERSION-012, SVC-VERSION-016 |
| `LibraryVersion03` | `string size 40` | Library version, entry 2 of `Project::Version::LIBRARY_VERSIONS` | SVC-VERSION-003, SVC-VERSION-007, SVC-VERSION-012, SVC-VERSION-016 |
| `LibraryVersion04` | `string size 40` | Library version, entry 3 of `Project::Version::LIBRARY_VERSIONS` | SVC-VERSION-003, SVC-VERSION-007, SVC-VERSION-012, SVC-VERSION-016 |
| `LibraryVersion05` | `string size 40` | Library version, entry 4 of `Project::Version::LIBRARY_VERSIONS` | SVC-VERSION-003, SVC-VERSION-007, SVC-VERSION-012, SVC-VERSION-016 |
| `LibraryVersion06` | `string size 40` | Library version, entry 5 of `Project::Version::LIBRARY_VERSIONS` | SVC-VERSION-003, SVC-VERSION-007, SVC-VERSION-012, SVC-VERSION-016 |
| `LibraryVersion07` | `string size 40` | Library version, entry 6 of `Project::Version::LIBRARY_VERSIONS` | SVC-VERSION-003, SVC-VERSION-007, SVC-VERSION-012, SVC-VERSION-016 |
| `LibraryVersion08` | `string size 40` | Library version, entry 7 of `Project::Version::LIBRARY_VERSIONS` | SVC-VERSION-003, SVC-VERSION-007, SVC-VERSION-012, SVC-VERSION-016 |
| `LibraryVersion09` | `string size 40` | Library version, entry 8 of `Project::Version::LIBRARY_VERSIONS` | SVC-VERSION-003, SVC-VERSION-007, SVC-VERSION-012, SVC-VERSION-016 |
| `LibraryVersion10` | `string size 40` | Library version, entry 9 of `Project::Version::LIBRARY_VERSIONS` | SVC-VERSION-003, SVC-VERSION-007, SVC-VERSION-012, SVC-VERSION-016 |
| `CustomVersion11` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 10 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion12` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 11 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion13` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 12 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion14` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 13 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion15` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 14 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion16` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 15 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion17` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 16 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion18` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 17 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion19` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 18 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion20` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 19 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion21` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 20 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion22` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 21 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion23` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 22 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion24` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 23 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion25` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 24 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion26` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 25 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion27` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 26 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion28` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 27 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion29` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 28 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion30` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 29 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion31` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 30 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |
| `CustomVersion32` | `CustomVersionDb` | Custom version of `Svc.VersionCfg.VersionEnum` enumerator 31 | SVC-VERSION-008, SVC-VERSION-013, SVC-VERSION-016 |

### 4.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `FrameworkVersion` | activity low | Version of the git repository. | SVC-VERSION-001, SVC-VERSION-005 |
| `ProjectVersion` | activity low | Version of the git repository. | SVC-VERSION-002, SVC-VERSION-006 |
| `LibraryVersions` | activity low | Version of the git repository. | SVC-VERSION-003, SVC-VERSION-007 |
| `CustomVersions` | activity low | Version of the git repository. | SVC-VERSION-008 |

## 5. Example Uses

The sequence below shows start-up emission, a custom version set by another component, and a `VERSION` command.

```mermaid
sequenceDiagram
    participant Client as Version client
    participant Version
    participant Ground as Ground system
    Note over Version: start() called during start tasks
    Version->>Ground: event FrameworkVersion, telemetry FrameworkVersion
    Version->>Ground: event ProjectVersion, telemetry ProjectVersion
    loop each library version
        Version->>Ground: event LibraryVersions, telemetry LibraryVersion01 to LibraryVersion10
    end
    Client->>Version: setVersion (version_id, version_string, status)
    Version->>Ground: event CustomVersions
    opt verbosity enabled
        Version->>Ground: telemetry CustomVersion01 to CustomVersion32, by slot
    end
    Ground->>Version: VERSION (ALL) command
    Version->>Ground: project, framework, library, then set custom version events and telemetry
    Version->>Ground: cmdResponseOut (OK)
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
|---| Initial Draft |
| 07/30/26 | Added `start()` information |
| 10/14/26 | Added `schedIn` scheduled port for periodic version re-emission without events |
| 11/09/26 | Raised the custom version slot maximum from 10 to 32 (`CustomVersion11`-`CustomVersion32`) |

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/Version/checks/index.html)
