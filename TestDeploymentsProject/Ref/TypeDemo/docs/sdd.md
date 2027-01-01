# Ref::TypeDemo

## 1. Introduction

`Ref::TypeDemo` is a passive component. It demonstrates multiple type configurations: its commands take enumeration, array, structure, and scalar arguments and echo them in telemetry channels and events, and its parameters use the same types.

## 2. Requirements

| ID | Requirement | Verification |
|---|---|---|
| REF-TYPEDEMO-001 | `Ref::TypeDemo` shall report the argument of each of the commands `CHOICE`, `CHOICES`, `EXTRA_CHOICES`, `CHOICE_PAIR` and `GLUTTON_OF_CHOICE` in the telemetry channel and the event of the same type. | Inspection |
| REF-TYPEDEMO-002 | `Ref::TypeDemo` shall, for each `_WITH_FRIENDS` command, write the `choices` argument to the telemetry channel of the same type `repeat` times, limited to `repeat_max` times, and report it in the event of the same type once. | Inspection |
| REF-TYPEDEMO-003 | `Ref::TypeDemo` shall, on the `DUMP_TYPED_PARAMETERS` command, report the value and validity of each of its parameters in an event. | Inspection |
| REF-TYPEDEMO-004 | `Ref::TypeDemo` shall, on the `DUMP_FLOATS` command, report positive infinity, negative infinity and a quiet NaN (0.0 when the platform has no quiet NaN) in an event and in the float telemetry channels. | Inspection |
| REF-TYPEDEMO-005 | `Ref::TypeDemo` shall, on the `SEND_SCALARS` command, report the scalar structure argument in an event, in the structure telemetry channel, and each member in the scalar telemetry channel of its type. | Inspection |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| None | - | - | - |

## 3. Design

### 3.1. Component Diagram

![Component Ref.TypeDemo](img/TypeDemo.svg)

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `cmdIn` | `command recv` | `Fw.Cmd` | Command received port | REF-TYPEDEMO-001, REF-TYPEDEMO-002, REF-TYPEDEMO-003, REF-TYPEDEMO-004, REF-TYPEDEMO-005 |
| `cmdRegOut` | `command reg` | `Fw.CmdReg` | Command registration port | - |
| `cmdResponseOut` | `command resp` | `Fw.CmdResponse` | Command response port | REF-TYPEDEMO-001, REF-TYPEDEMO-002, REF-TYPEDEMO-003, REF-TYPEDEMO-004, REF-TYPEDEMO-005 |
| `logOut` | `event` | `Fw.Log` | Event port | REF-TYPEDEMO-001, REF-TYPEDEMO-002, REF-TYPEDEMO-003, REF-TYPEDEMO-004, REF-TYPEDEMO-005 |
| `logTextOut` | `text event` | `Fw.LogText` | Text event port | - |
| `tlmOut` | `telemetry` | `Fw.Tlm` | Telemetry port | REF-TYPEDEMO-001, REF-TYPEDEMO-002, REF-TYPEDEMO-004, REF-TYPEDEMO-005 |
| `timeCaller` | `time get` | `Fw.Time` | Time get port | - |
| `prmGetOut` | `param get` | `Fw.PrmGet` | Parameter get | REF-TYPEDEMO-003 |
| `prmSetOut` | `param set` | `Fw.PrmSet` | Parameter set | REF-TYPEDEMO-003 |

### 3.3. State

This component holds no state.

### 3.4. Configuration and Setup

This component has no configuration constants and no setup function.

### 3.5. Port Handlers

#### Commands

Every command is admitted. The type commands write their argument to the telemetry channel and the event of the same type; the `_WITH_FRIENDS` forms write the channel `repeat` times, limited to `repeat_max`. `DUMP_TYPED_PARAMETERS` and `DUMP_FLOATS` report the parameter values and the special floating-point values, `SEND_SCALARS` reports its structure argument, and each handler responds `OK`.

## 4. Ground Interface

### 4.1. Commands

| Command | Kind | Description | Requirements |
|---|---|---|---|
| `CHOICE` | sync | Single choice command | REF-TYPEDEMO-001 |
| `CHOICES` | sync | Multiple choice command via Array | REF-TYPEDEMO-001 |
| `CHOICES_WITH_FRIENDS` | sync | Multiple choice command via Array with a preceding and following argument | REF-TYPEDEMO-002 |
| `EXTRA_CHOICES` | sync | Too many choice command via Array | REF-TYPEDEMO-001 |
| `EXTRA_CHOICES_WITH_FRIENDS` | sync | Too many choices command via Array with a preceding and following argument | REF-TYPEDEMO-002 |
| `CHOICE_PAIR` | sync | Multiple choice command via Structure | REF-TYPEDEMO-001 |
| `CHOICE_PAIR_WITH_FRIENDS` | sync | Multiple choices command via Structure with a preceding and following argument | REF-TYPEDEMO-002 |
| `GLUTTON_OF_CHOICE` | sync | Multiple choice command via Complex Structure | REF-TYPEDEMO-001 |
| `GLUTTON_OF_CHOICE_WITH_FRIENDS` | sync | Multiple choices command via Complex Structure with a preceding and following argument | REF-TYPEDEMO-002 |
| `DUMP_TYPED_PARAMETERS` | sync | Dump the typed parameters | REF-TYPEDEMO-003 |
| `DUMP_FLOATS` | sync | Dump the float values | REF-TYPEDEMO-004 |
| `SEND_SCALARS` | sync | Send scalars | REF-TYPEDEMO-005 |

### 4.2. Parameters

| Parameter | Type | Description | Requirements |
|---|---|---|---|
| `CHOICE_PRM` | `Choice` | Single enumeration parameter | REF-TYPEDEMO-003 |
| `CHOICES_PRM` | `ManyChoices` | Multiple enumeration parameter via Array | REF-TYPEDEMO-003 |
| `EXTRA_CHOICES_PRM` | `TooManyChoices` | Too many enumeration parameter via Array | REF-TYPEDEMO-003 |
| `CHOICE_PAIR_PRM` | `ChoicePair` | Multiple enumeration parameter via Structure | REF-TYPEDEMO-003 |
| `GLUTTON_OF_CHOICE_PRM` | `ChoiceSlurry` | Multiple enumeration parameter via Complex Structure | REF-TYPEDEMO-003 |

### 4.3. Telemetry

| Channel | Type | Description | Requirements |
|---|---|---|---|
| `ChoiceCh` | `Choice` | Single choice channel | REF-TYPEDEMO-001 |
| `ChoicesCh` | `ManyChoices` | Multiple choice channel via Array | REF-TYPEDEMO-001, REF-TYPEDEMO-002 |
| `ExtraChoicesCh` | `TooManyChoices` | Too many choice channel via Array | REF-TYPEDEMO-001, REF-TYPEDEMO-002 |
| `ChoicePairCh` | `ChoicePair` | Multiple choice channel via Structure | REF-TYPEDEMO-001, REF-TYPEDEMO-002 |
| `ChoiceSlurryCh` | `ChoiceSlurry` | Multiple choice channel via Complex Structure | REF-TYPEDEMO-001, REF-TYPEDEMO-002 |
| `Float1Ch` | `F32` | Float output channel 1 | REF-TYPEDEMO-004 |
| `Float2Ch` | `F32` | Float output channel 2 | REF-TYPEDEMO-004 |
| `Float3Ch` | `F32` | Float output channel 3 | REF-TYPEDEMO-004 |
| `FloatSet` | `FloatSet` | Float set output channel | REF-TYPEDEMO-004 |
| `ScalarStructCh` | `ScalarStruct` | Scalar struct channel | REF-TYPEDEMO-005 |
| `ScalarU8Ch` | `U8` | Scalar U8 channel | REF-TYPEDEMO-005 |
| `ScalarU16Ch` | `U16` | Scalar U16 channel | REF-TYPEDEMO-005 |
| `ScalarU32Ch` | `U32` | Scalar U32 channel | REF-TYPEDEMO-005 |
| `ScalarU64Ch` | `U64` | Scalar U64 channel | REF-TYPEDEMO-005 |
| `ScalarI8Ch` | `I8` | Scalar I8 channel | REF-TYPEDEMO-005 |
| `ScalarI16Ch` | `I16` | Scalar I16 channel | REF-TYPEDEMO-005 |
| `ScalarI32Ch` | `I32` | Scalar I32 channel | REF-TYPEDEMO-005 |
| `ScalarI64Ch` | `I64` | Scalar I64 channel | REF-TYPEDEMO-005 |
| `ScalarF32Ch` | `F32` | Scalar F32 channel | REF-TYPEDEMO-005 |
| `ScalarF64Ch` | `F64` | Scalar F64 channel | REF-TYPEDEMO-005 |

### 4.4. Events

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `ChoiceEv` | activity high | Single choice event | REF-TYPEDEMO-001 |
| `ChoicesEv` | activity high | Multiple choice event via Array | REF-TYPEDEMO-001, REF-TYPEDEMO-002 |
| `ExtraChoicesEv` | activity high | Too many choice event via Array | REF-TYPEDEMO-001, REF-TYPEDEMO-002 |
| `ChoicePairEv` | activity high | Multiple choice event via Structure | REF-TYPEDEMO-001, REF-TYPEDEMO-002 |
| `ChoiceSlurryEv` | activity high | Multiple choice event via Complex Structure | REF-TYPEDEMO-001, REF-TYPEDEMO-002 |
| `ChoicePrmEv` | activity high | Single choice parameter event | REF-TYPEDEMO-003 |
| `ChoicesPrmEv` | activity high | Multiple choice parameter event via Array | REF-TYPEDEMO-003 |
| `ExtraChoicesPrmEv` | activity high | Too many choice parameter event via Array | REF-TYPEDEMO-003 |
| `ChoicePairPrmEv` | activity high | Multiple choice parameter event via Structure | REF-TYPEDEMO-003 |
| `ChoiceSlurryPrmEv` | activity high | Multiple choice parameter event via Complex Structure | REF-TYPEDEMO-003 |
| `FloatEv` | activity high | A set of floats in an event | REF-TYPEDEMO-004 |
| `ScalarStructEv` | activity high | Event for scalar struct | REF-TYPEDEMO-005 |

## 5. Example Uses

### Echo a Choice

```mermaid
sequenceDiagram
    participant Ground
    participant TypeDemo
    Ground->>TypeDemo: CHOICE(choice)
    TypeDemo->>Ground: ChoiceCh telemetry
    TypeDemo->>Ground: ChoiceEv event
    TypeDemo->>Ground: command response OK
```

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| None | None |

## 7. Tests

This component has no unit tests.

Component Development Checklist: [checklist.md](checklist.md)
