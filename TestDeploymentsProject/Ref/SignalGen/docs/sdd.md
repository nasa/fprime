# Ref::SignalGen Component

## 1. Introduction

The `Ref::SignalGen` is a demonstration component that generates different waveforms. It is a source for testing plots in the ground software. It also provides a demonstration of data products.

## 2. Requirements

The requirements for `Ref::SignalGen` are as follows:

Requirement | Description | Verification Method
----------- | ----------- | -------------------
REF-SGN-001 | The `Ref::SignalGen` component shall generate telemetry with tunable waveforms | Unit Test, System test
REF-SGN-002 | The `Ref::SignalGen` component shall store waveform data using data products | Unit Test, System test

## 3. Design

### 3.1 Context

#### 3.1.1 Component Diagram

The `Ref::SignalGen` component has the following component diagram:

![`Ref::SignalGen` Diagram](img/SignalGenBDD.jpg "Ref::SignalGen")

#### 3.1.2 Signal Frequency

The component produces one sample per `schedIn` call and computes the waveform for a fixed sample
frequency of 25 Hz. The `Frequency` argument of the `Settings` command, also reported by the
`SettingsChanged` event, is therefore the frequency in Hz of the `SINE` waveform only when `schedIn`
is scheduled at 25 Hz. At any other schedule rate the produced frequency is `Frequency` x schedule
rate / 25; for example, an instance scheduled at 1 Hz with `Frequency` set to 5 produces a 0.2 Hz
sine. The `Ref` topology schedules its `SignalGen` instances at 1 Hz, 1/2 Hz and 1/4 Hz, so no
instance there produces `Frequency` in Hz.

`Frequency` is valid from 1 to 12: the `Settings` command is rejected with a validation error for 0
and for any value that leaves fewer than two samples per period (13 and above).

The other waveforms do not follow the formula exactly:

| Waveform | Use of `Frequency` | Use of `Phase` |
|---|---|---|
| `SINE` | Exact: 25 / `Frequency` samples per period | Offset as a fraction of a cycle (1.0 is one full period) |
| `TRIANGLE` | A ramp that repeats every half period, rounded down to whole samples, so it repeats at about twice `Frequency` | Not used |
| `SQUARE` | Period rounded down to whole samples (`Frequency` 2 gives 12 samples, 2.08 Hz) | Not used |
| `NOISE` | Not used | Not used |

#### 3.1.3 Data Products

The `Ref::SignalGen` component will generate data products using the `Dp` command.
It will demonstrate the two different ways to request data product buffers and will generate
a data product based on storing a commanded number of 

## 4. Dictionaries

## 5. Module Checklists

## 6. Unit Testing

## 7. Change Log

Date | Description
---- | -----------
4/20/2017 | Initial Version
4/26/2024 | Added data product demonstration
12/11/2026 | Documented the 25 Hz sample frequency assumption behind the `Frequency` argument



