# F´ (F Prime) Component Development Checklist

**Component Name:** Utils  
**Component Owner:** _[Owner Name]_  
**Component Contributors:** _[Contributor Names]_  
**Review Date:** 2026-12-26  
**Checklist Version:** 1.2.0

_Pre-filled by fprime-auto-checklist 0.5.0 for `Svc/Ccsds/Utils` at `ea3fc9362f00`. 🟢 YES 35, 🟠 NO 13, ⚪ N/A 8, 🔵 REVIEW 11, ⚫ UNCHECKED 6._
_Section fingerprints (inputs each section judges): 1=e7085961c546 2=e7085961c546 3=499c26e341dc 4=e7085961c546 5=499c26e341dc_

## Status Legend

| Status | Meaning |
|--------|---------|
| 🟢 YES | Item satisfied -- verified by a tool (or attested by the checked record). |
| 🟠 NO | Not satisfied -- a tool found a violation; see Notes. |
| ⚪ N/A | Not applicable -- the model declares nothing this item concerns. |
| 🔵 REVIEW | Needs a human or LLM judgement; the rule to apply is in Notes. |
| ⚫ UNCHECKED | The deciding tool did not run (missing input, tool or license ack); see Notes. |

**Note:** Any status other than **🟢 YES** requires an explanation in the **Notes** column. A Status cell reads `<status> @<commit>`: decided by the tool at that commit; `by review` when a reviewer decided a row the tool left open; `overridden by reviewer` when a reviewer replaced the tool's verdict (reason in Notes).

## Definitions

| Term | Definition |
|------|------------|
| SDD | Software Description Document — the design documentation for the component. |
| Block diagram | A diagram illustrating the component's ports (and their directions/types), used to visualize the component's interfaces. |

_clang-tidy: 46 rules run; 0 finding(s) in autocoded files were set aside (autocoder, not component)._

## 1. Requirements

| # | Item | Status | Notes |
|---|------|--------|-------|
| 1.1 | Do requirements exist in the component SDD that define the component's expected operational behaviors? | 🔵 REVIEW @ea3fc9362f00 | CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. For 1.6, the handler of an asynchronous rate group input port (async input port of type Svc.Sched) needs no runtime performance requirement: it runs on the component's own thread, so its duration does not delay the rate group. Decide 1.6 from the remaining inputs, and N/A when none of them is performance-relevant. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked. |
| 1.2 | Do requirements exist in the component SDD that define input data expected to be received and handled by the component? | 🔵 REVIEW @ea3fc9362f00 | CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. For 1.6, the handler of an asynchronous rate group input port (async input port of type Svc.Sched) needs no runtime performance requirement: it runs on the component's own thread, so its duration does not delay the rate group. Decide 1.6 from the remaining inputs, and N/A when none of them is performance-relevant. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked. |
| 1.3 | Do requirements exist in the component SDD that define output data expected to be produced by the component? | 🔵 REVIEW @ea3fc9362f00 | CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. For 1.6, the handler of an asynchronous rate group input port (async input port of type Svc.Sched) needs no runtime performance requirement: it runs on the component's own thread, so its duration does not delay the rate group. Decide 1.6 from the remaining inputs, and N/A when none of them is performance-relevant. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked. |
| 1.4 | Do requirements exist in the component SDD for all relevant memory usage constraints for the component? | 🔵 REVIEW @ea3fc9362f00 | CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. For 1.6, the handler of an asynchronous rate group input port (async input port of type Svc.Sched) needs no runtime performance requirement: it runs on the component's own thread, so its duration does not delay the rate group. Decide 1.6 from the remaining inputs, and N/A when none of them is performance-relevant. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked. |
| 1.5 | Do requirements exist in the component SDD for all relevant hardware I/O usage constraints for the component? | 🔵 REVIEW @ea3fc9362f00 | CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. For 1.6, the handler of an asynchronous rate group input port (async input port of type Svc.Sched) needs no runtime performance requirement: it runs on the component's own thread, so its duration does not delay the rate group. Decide 1.6 from the remaining inputs, and N/A when none of them is performance-relevant. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked. |
| 1.6 | Do requirements exist in the component SDD for all relevant runtime performance constraints for the component? | 🔵 REVIEW @ea3fc9362f00 | CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. For 1.6, the handler of an asynchronous rate group input port (async input port of type Svc.Sched) needs no runtime performance requirement: it runs on the component's own thread, so its duration does not delay the rate group. Decide 1.6 from the remaining inputs, and N/A when none of them is performance-relevant. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked. |
| 1.7 | Does every requirement specify a verification method? | 🟠 NO @ea3fc9362f00 | R8: no requirements found |
| 1.8 | Are there any relevant external interface or functional requirements documented elsewhere such as ICDs/FDDs? If so, please specify in notes. | 🟢 YES @ea3fc9362f00 | D9 pass (no failures concern this item) |

## 2. Design

| # | Item | Status | Notes |
|---|------|--------|-------|
| 2.1 | Is the high level component functionality documented/described in the SDD? | 🟠 NO @ea3fc9362f00 | SDD: docs/sdd.md graded bronze; silver or better required (filled intro + sections) |
| 2.2 | Is the component block diagram documented in the SDD and consistent with the FPP model? | 🟠 NO @ea3fc9362f00 | D9: no docs/sdd.md found |
| 2.3 | Is the component port table documented in the SDD and consistent with the FPP model? | ⚪ N/A @ea3fc9362f00 | D7: no typed ports in FPP model |
| 2.4 | Are the component input port behaviors described in the SDD? | ⚪ N/A @ea3fc9362f00 | D10: no typed input ports in FPP model |
| 2.5 | Are the component input port handlers defined? | ⚫ UNCHECKED @ea3fc9362f00 | D1 not run: no FPP files found |
| 2.6 | Are the component command handlers defined? | ⚫ UNCHECKED @ea3fc9362f00 | D2 not run: no FPP files found |
| 2.7 | Are the component sequence diagrams documented? | 🟠 NO @ea3fc9362f00 | D9: no docs/sdd.md found |
| 2.8 | Are component state machines and use-cases described in the SDD? | 🟠 NO @ea3fc9362f00 | D9: no docs/sdd.md found |
| 2.9 | Are the state machine actions defined? | ⚫ UNCHECKED @ea3fc9362f00 | D3 not run: no FPP files found |
| 2.10 | Are component commands, telemetry, events and parameters documented in the SDD (and consistent with the FPP model)? | ⚪ N/A @ea3fc9362f00 | D8: FPP model declares no dictionary items |
| 2.11 | Are component data products documented and consistent with the FPP model? | ⚪ N/A @ea3fc9362f00 | D8: FPP model declares no dictionary items |
| 2.12 | Are all data product containers assigned a default priority? | ⚫ UNCHECKED @ea3fc9362f00 | D4 not run: no FPP files found |
| 2.13 | Does each component port in the FPP model have a known/planned use-case? | ⚫ UNCHECKED @ea3fc9362f00 | R6 not run: no FPP files found<br>D10: no typed input ports in FPP model |
| 2.14 | Are port directions and types as expected? | ⚪ N/A @ea3fc9362f00 | D7: no typed ports in FPP model |
| 2.15 | Is the component type as expected (passive, queued or active)? | 🟠 NO @ea3fc9362f00 | D9: no docs/sdd.md found |
| 2.16 | Are all the component requirements mapped to design description and/or artifacts? | 🟠 NO @ea3fc9362f00 | D5: no requirements found |
| 2.17 | Does the component FPP compile and generate auto-code? | ⚪ N/A @ea3fc9362f00 | D6: declares no FPP model |

## 3. Implementation

| # | Item | Status | Notes |
|---|------|--------|-------|
| 3.1 | Are all component source dependencies listed in the CMakeLists.txt file for the component? | 🟢 YES @ea3fc9362f00 | I1 pass (CI: 1 dependency module(s) checked; 1 provided by FPP/implicit framework dependencies, with the build cache build-fprime-automatic-native [Framework / build (https://github.com/nasa/fprime/actions/runs/51294743231)]; 1 dependency module(s) checked; 1 provided by FPP/implicit framework dependencies, with the build cache build-fprime-automatic-native [Framework / build (https://github.com/nasa/fprime/actions/runs/51552733915)]; 1 dependency module(s) checked; 1 provided by FPP/implicit framework dependencies, with the build cache build-fprime-automatic-native [Framework / build (https://github.com/nasa/fprime/actions/runs/51760778969)]) |
| 3.2 | Does the component compile without warnings for all required targets? | 🟢 YES @ea3fc9362f00 | I2 pass (CI: built with -Werror in build-fprime-automatic-native [Framework / build (https://github.com/nasa/fprime/actions/runs/51294743231)]; built with -Werror in build-fprime-automatic-native [Framework / build (https://github.com/nasa/fprime/actions/runs/51552733915)]; built with -Werror in build-fprime-automatic-native [Framework / build (https://github.com/nasa/fprime/actions/runs/51760778969)] (+1 more)) |
| 3.3 | Are all loops properly terminated/bounded? | 🟢 YES @ea3fc9362f00 | `cpp/fprime/jpl-c/loop-bounds` 0 findings |
| 3.4 | Has gating been provided for any potential cyclic error/status messages (e.g. log messages, events)? | 🟢 YES @ea3fc9362f00 | `cpp/fprime/unthrottled-cyclic-event` 0 findings |
| 3.5 | Do all switch statements have a break after each case and terminate with a default case? | 🟢 YES @ea3fc9362f00 | `cpp/fprime/switch-default` 0 findings<br>`cpp/fprime/switch-case-fallthrough` 0 findings |
| 3.6 | Verify all non-empty case statements that fall through to the following case statement are explicitly commented as such | 🟢 YES @ea3fc9362f00 | `cpp/fprime/switch-case-fallthrough` 0 findings |
| 3.7 | Are all variables locally defined unless global or specific visibility is required? | 🟢 YES @ea3fc9362f00 | `cpp/fprime/global-mutable-variable` 0 findings |
| 3.8 | Are all class members defined appropriately using private, public and protected keywords? | 🟠 NO @ea3fc9362f00 | `cpp/fprime/public-data-member` Svc/Ccsds/Utils/CRC16.hpp:47 Data member m_crc of class CRC16 is public; consider making it private or protected. |
| 3.9 | Verify that no floating point expressions are tested for equality/inequality | 🟢 YES @ea3fc9362f00 | `cpp/fprime/float-equality` 0 findings |
| 3.10 | Is the precision of floating point numbers sufficient to ensure accuracy and floating-point equivalence is evaluated with margin (i.e. safe floating-point usage), and is not used in a loop control? | 🟢 YES @ea3fc9362f00 | `cpp/fprime/float-narrowing` 0 findings<br>`cpp/fprime/float-loop-control` 0 findings<br>`cpp/fprime/float-equality` 0 findings |
| 3.11 | Are all variables initialized before use? | 🟢 YES @ea3fc9362f00 | `cpp/fprime/uninitialized-member` 0 findings<br>`cpp/uninitialized-local` 0 findings |
| 3.12 | Are the priorities of all data products produced by the component configurable via command(s) or parameter(s)? | ⚫ UNCHECKED @ea3fc9362f00 | I3 not run: no FPP files found |
| 3.13 | Are all commands acknowledged with success/failure? | 🟢 YES @ea3fc9362f00 | `cpp/fprime/command-response` 0 findings<br>`cpp/fprime/duplicate-command-response` 0 findings |
| 3.14 | Do all validation failure cases for port and command handlers include a return statement to avoid unintended code execution beyond validation failures? | 🟢 YES @ea3fc9362f00 | `cpp/fprime/validation-failure-return` 0 findings |
| 3.15 | Are all internal port interfaces invoked via the auto-coded internal port invoke() function? | 🟢 YES @ea3fc9362f00 | `cpp/fprime/internal-port-invoke` 0 findings |
| 3.16 | All pointer arguments to functions are checked to be not nullptr using FW_ASSERT | 🟢 YES @ea3fc9362f00 | `cpp/fprime/checking-parameter-values` 0 findings |
| 3.17 | Assumptions on software state are validated using FW_ASSERT. | 🟢 YES @ea3fc9362f00 | `cpp/fprime/jpl-c/use-of-assertions-density` 0 findings |
| 3.18 | Assertions shall not be used to validate state that could be dependent on hardware or user input. | 🟢 YES @ea3fc9362f00 | `cpp/fprime/assert-on-untrusted-input` 0 findings |
| 3.19 | Verify all ISR code is free of floating point operations | 🟢 YES @ea3fc9362f00 | `cpp/fprime/no-float-in-isr` 0 findings |
| 3.20 | Has the ISR code been optimized to minimize length/execution time? | 🟢 YES @ea3fc9362f00 | `cpp/fprime/isr-complexity` 0 findings |
| 3.21 | Verify any software state that's expected upon receive of an interrupt is configured prior to enabling/setting conditions that would allow the interrupt to trigger. | 🔵 REVIEW @ea3fc9362f00 | CL-1: ISR state before enable (3.21): for every ISR-named function (*_isr, *interrupt_handler*, *_irq*) find the code that enables its interrupt; every variable the ISR reads or writes must be assigned on a path that completes before that enable call. |
| 3.22 | Verify there are no blocking operations in ISRs | 🟢 YES @ea3fc9362f00 | `cpp/fprime/no-blocking-in-isr` 0 findings |
| 3.23 | Verify any relevant interrupt enables and interrupts are cleared during initialization and re-enabled selectively as needed. | 🔵 REVIEW @ea3fc9362f00 | CL-2: Interrupt enables cleared at init (3.23): in the constructor/init/configure/preamble, interrupt-enable bits must be explicitly cleared or masked before peripheral configuration, not assumed clear from reset. |
| 3.24 | Are RateGroup schedule calls non-blocking? | 🟢 YES @ea3fc9362f00 | `cpp/fprime/no-blocking-in-sched-handler` 0 findings |
| 3.25 | Verify no synchronous file access is done within a critical region (e.g. SchedIn) | 🟢 YES @ea3fc9362f00 | `cpp/fprime/no-file-access-in-critical` 0 findings |
| 3.26 | Verify that all loops and if/else statements are compound statements (i.e. always use brackets {}) | 🟢 YES @ea3fc9362f00 | `cpp/fprime/compound-statements` 0 findings |
| 3.27 | Verify that all divisions first check for small numbers (including zero) | 🟢 YES @ea3fc9362f00 | `cpp/fprime/division-guard` 0 findings<br>`cpp/fprime/float-division-guard` 0 findings |
| 3.28 | Verify all array accesses are checked to be within array index bounds | 🟢 YES @ea3fc9362f00 | `cpp/fprime/unchecked-array-index` 0 findings<br>`cpp/fprime/checking-parameter-values` 0 findings |
| 3.29 | Verify there are no function declarations within a function. | 🟢 YES @ea3fc9362f00 | `cpp/fprime/no-function-decl-in-function` 0 findings |
| 3.30 | Verify that the three expressions in all for statements only concern flow control | 🟢 YES @ea3fc9362f00 | `cpp/fprime/for-header-flow-control` 0 findings |
| 3.31 | Verify that there are no dependencies on signed integer overflow behavior | 🟢 YES @ea3fc9362f00 | `cpp/fprime/signed-overflow` 0 findings |
| 3.32 | Verify return values are used or voided otherwise. | 🟢 YES @ea3fc9362f00 | `cpp/fprime/jpl-c/checking-return-values` 0 findings |
| 3.33 | Verify units are incorporated into variable name, where applicable | 🔵 REVIEW @ea3fc9362f00 | CL-3: Units in names (3.33): every variable, member, parameter, telemetry channel and command argument carrying a physical quantity (time, distance, angle, rate, temperature, voltage, current) must encode its unit in the name (timeoutMs, angleRad) or state it in an FPP annotation. 'ticks' is a unit (timeoutTicks, or an annotation saying the value is in ticks). Sizes, lengths and offsets are assumed to be in bytes and need no unit; only one that is not in bytes (words, bits, records) must say so. |
| 3.34 | Verify that all invariant numbers are in enums, static constexpr or #defines. Enums or static constexpr must be used unless #define is only way to specify constant. | 🟢 YES @ea3fc9362f00 | `cpp/fprime/magic-numbers` 0 findings<br>`cpp/fprime/define-constant` 0 findings |
| 3.35 | Verify no use of printf | 🟢 YES @ea3fc9362f00 | `cpp/fprime/no-printf` 0 findings |
| 3.36 | Does the component use platform independent standard data types (e.g. I32, F32 etc.) rather than primitive data types (e.g. int, float etc.)? | 🟢 YES @ea3fc9362f00 | `cpp/fprime/jpl-c/basic-int-types` 0 findings |
| 3.37 | Does the component pass static analysis? | 🟢 YES @ea3fc9362f00 | I4 pass (1 finding(s) in module; threshold medium) |
| 3.38 | Does the implementation address all component requirements and remains consistent with the documented design? | 🔵 REVIEW @ea3fc9362f00 | CL-4: Implementation matches requirements and design (3.38): for each requirement row locate the handler(s) that satisfy it and confirm the behaviour including each error path the SDD describes; report requirements with no implementing code and handler behaviour the SDD does not describe. |

## 4. Unit Testing

| # | Item | Status | Notes |
|---|------|--------|-------|
| 4.1 | Have all test output/results been published? | 🟠 NO @ea3fc9362f00 | U1: no CI job reported unit-test results of this module (it has C++ sources and no unit tests) |
| 4.2 | Are all component unit test source dependencies listed in the CMakeLists.txt file for the component? | ⚪ N/A @ea3fc9362f00 | U3: no unit-test sources found |
| 4.3 | Have input data ranges been tested for boundary conditions? | 🔵 REVIEW @ea3fc9362f00 | CL-5: Boundary tests (4.3): for each bounded quantity (array sizes, FW_ASSERT limits, configuration constants, command-argument ranges, queue depths) a unit test must exercise the limit value and one past it. |
| 4.4 | Do the unit tests pass a memory leak check? | 🟠 NO @ea3fc9362f00 | U4: no CI job reported a leak check of this module's unit tests (it has C++ sources and no unit tests) |
| 4.5 | Is there sufficient code coverage? | 🟠 NO @ea3fc9362f00 | U5: no CI job reported unit-test coverage of this module (it has C++ sources and no unit tests) |

## 5. Close-Out

| # | Item | Status | Notes |
|---|------|--------|-------|
| 5.1 | Verify no TBDs, TODOs or printfs in the code (no incomplete code). | 🟢 YES @ea3fc9362f00 | `cpp/fprime/incomplete-code` 0 findings<br>`cpp/fprime/no-printf` 0 findings |
| 5.2 | Verify that component can be instantiated, connected, and compiled along with the Topology for all applicable targets. | ⚪ N/A @ea3fc9362f00 | C1: declares no component: nothing to instantiate in a deployment |
| 5.3 | Verify that the flight deployment with component instantiation/connections runs successfully on a hardware platform. Indicate hardware platform used for checkout in Notes. | 🟠 NO @ea3fc9362f00 | Human: Run the flight deployment that instantiates this component on the target hardware and record platform, deployment, commit, date, result and tester in docs/hardware-run.md (check C2 validates the record).<br>C2: no docs/hardware-run.md: record the hardware run (Platform, Deployment, Commit, Date, Result, Tester) |
| 5.4 | Update the SDD to accurately reflect the final state of the component. Add any additional design detail, including any known idiosyncrasies. | 🟠 NO @ea3fc9362f00 | D7: no typed ports in FPP model<br>D8: FPP model declares no dictionary items<br>D9: no docs/sdd.md found<br>SDD: docs/sdd.md graded bronze; silver or better required (filled intro + sections) |
| 5.5 | Validate that CI passes. | 🟢 YES @ea3fc9362f00 | C3 pass (615 check run(s)) |

## Hand-off

Items left for a human or LLM reviewer:

- **1.1** — CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. For 1.6, the handler of an asynchronous rate group input port (async input port of type Svc.Sched) needs no runtime performance requirement: it runs on the component's own thread, so its duration does not delay the rate group. Decide 1.6 from the remaining inputs, and N/A when none of them is performance-relevant. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked.
- **1.2** — CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. For 1.6, the handler of an asynchronous rate group input port (async input port of type Svc.Sched) needs no runtime performance requirement: it runs on the component's own thread, so its duration does not delay the rate group. Decide 1.6 from the remaining inputs, and N/A when none of them is performance-relevant. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked.
- **1.3** — CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. For 1.6, the handler of an asynchronous rate group input port (async input port of type Svc.Sched) needs no runtime performance requirement: it runs on the component's own thread, so its duration does not delay the rate group. Decide 1.6 from the remaining inputs, and N/A when none of them is performance-relevant. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked.
- **1.4** — CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. For 1.6, the handler of an asynchronous rate group input port (async input port of type Svc.Sched) needs no runtime performance requirement: it runs on the component's own thread, so its duration does not delay the rate group. Decide 1.6 from the remaining inputs, and N/A when none of them is performance-relevant. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked.
- **1.5** — CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. For 1.6, the handler of an asynchronous rate group input port (async input port of type Svc.Sched) needs no runtime performance requirement: it runs on the component's own thread, so its duration does not delay the rate group. Decide 1.6 from the remaining inputs, and N/A when none of them is performance-relevant. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked.
- **1.6** — CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. For 1.6, the handler of an asynchronous rate group input port (async input port of type Svc.Sched) needs no runtime performance requirement: it runs on the component's own thread, so its duration does not delay the rate group. Decide 1.6 from the remaining inputs, and N/A when none of them is performance-relevant. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked.
- **3.21** — CL-1: ISR state before enable (3.21): for every ISR-named function (*_isr, *interrupt_handler*, *_irq*) find the code that enables its interrupt; every variable the ISR reads or writes must be assigned on a path that completes before that enable call.
- **3.23** — CL-2: Interrupt enables cleared at init (3.23): in the constructor/init/configure/preamble, interrupt-enable bits must be explicitly cleared or masked before peripheral configuration, not assumed clear from reset.
- **3.33** — CL-3: Units in names (3.33): every variable, member, parameter, telemetry channel and command argument carrying a physical quantity (time, distance, angle, rate, temperature, voltage, current) must encode its unit in the name (timeoutMs, angleRad) or state it in an FPP annotation. 'ticks' is a unit (timeoutTicks, or an annotation saying the value is in ticks). Sizes, lengths and offsets are assumed to be in bytes and need no unit; only one that is not in bytes (words, bits, records) must say so.
- **3.38** — CL-4: Implementation matches requirements and design (3.38): for each requirement row locate the handler(s) that satisfy it and confirm the behaviour including each error path the SDD describes; report requirements with no implementing code and handler behaviour the SDD does not describe.
- **4.3** — CL-5: Boundary tests (4.3): for each bounded quantity (array sizes, FW_ASSERT limits, configuration constants, command-argument ranges, queue depths) a unit test must exercise the limit value and one past it.
