# F´ (F Prime) Component Development Checklist

**Component Name:** Types  
**Component Owner:** _[Owner Name]_  
**Component Contributors:** _[Contributor Names]_  
**Review Date:** 2026-12-16  
**Checklist Version:** 1.2.0

_Pre-filled by fprime-auto-checklist 0.4.1 for `Fw/Types` at `553c6596c0f3`. 🟢 YES 32, 🟠 NO 18, ⚪ N/A 11, 🔵 REVIEW 11, ⚫ UNCHECKED 1._
_Section fingerprints (inputs each section judges): 1=ed51968e1889 2=4720a0363f77 3=e0a815c8dc53 4=29fa166ea4a8 5=7d6e37378a3a_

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

_clang-tidy: 45 rules run; 55 finding(s) in autocoded files were set aside (autocoder, not component)._

## 1. Requirements

| # | Item | Status | Notes |
|---|------|--------|-------|
| 1.1 | Do requirements exist in the component SDD that define the component's expected operational behaviors? | 🔵 REVIEW @553c6596c0f3 | CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked. |
| 1.2 | Do requirements exist in the component SDD that define input data expected to be received and handled by the component? | 🔵 REVIEW @553c6596c0f3 | CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked. |
| 1.3 | Do requirements exist in the component SDD that define output data expected to be produced by the component? | 🔵 REVIEW @553c6596c0f3 | CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked. |
| 1.4 | Do requirements exist in the component SDD for all relevant memory usage constraints for the component? | 🔵 REVIEW @553c6596c0f3 | CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked. |
| 1.5 | Do requirements exist in the component SDD for all relevant hardware I/O usage constraints for the component? | 🔵 REVIEW @553c6596c0f3 | CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked. |
| 1.6 | Do requirements exist in the component SDD for all relevant runtime performance constraints for the component? | 🔵 REVIEW @553c6596c0f3 | CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked. |
| 1.7 | Does every requirement specify a verification method? | 🟠 NO @553c6596c0f3 | R8: no requirements found |
| 1.8 | Are there any relevant external interface or functional requirements documented elsewhere such as ICDs/FDDs? If so, please specify in notes. | 🟢 YES @553c6596c0f3 | D9 pass (no failures concern this item) |

## 2. Design

| # | Item | Status | Notes |
|---|------|--------|-------|
| 2.1 | Is the high level component functionality documented/described in the SDD? | 🟢 YES @553c6596c0f3 | SDD pass (tier silver) |
| 2.2 | Is the component block diagram documented in the SDD and consistent with the FPP model? | 🟠 NO @553c6596c0f3 | D9: no block diagram (add an image, a mermaid graph/flowchart, or an ASCII-art block under a design heading) |
| 2.3 | Is the component port table documented in the SDD and consistent with the FPP model? | ⚪ N/A @553c6596c0f3 | D7: no typed ports in FPP model |
| 2.4 | Are the component input port behaviors described in the SDD? | ⚪ N/A @553c6596c0f3 | D10: no typed input ports in FPP model |
| 2.5 | Are the component input port handlers defined? | ⚪ N/A @553c6596c0f3 | D1: no typed input ports declared |
| 2.6 | Are the component command handlers defined? | ⚪ N/A @553c6596c0f3 | D2: no commands declared |
| 2.7 | Are the component sequence diagrams documented? | 🟠 NO @553c6596c0f3 | D9: no sequence diagram (add a mermaid sequenceDiagram, or state 'Sequence diagrams: N/A' with rationale) |
| 2.8 | Are component state machines and use-cases described in the SDD? | 🟠 NO @553c6596c0f3 | D9: no use-case / behavior section heading in the SDD |
| 2.9 | Are the state machine actions defined? | ⚪ N/A @553c6596c0f3 | D3: no state machines declared |
| 2.10 | Are component commands, telemetry, events and parameters documented in the SDD (and consistent with the FPP model)? | ⚪ N/A @553c6596c0f3 | D8: FPP model declares no dictionary items |
| 2.11 | Are component data products documented and consistent with the FPP model? | ⚪ N/A @553c6596c0f3 | D8: FPP model declares no dictionary items |
| 2.12 | Are all data product containers assigned a default priority? | ⚪ N/A @553c6596c0f3 | D4: no data product containers declared |
| 2.13 | Does each component port in the FPP model have a known/planned use-case? | ⚫ UNCHECKED @553c6596c0f3 | R6 not run: no ports declared in the FPP model<br>D10: no typed input ports in FPP model |
| 2.14 | Are port directions and types as expected? | ⚪ N/A @553c6596c0f3 | D7: no typed ports in FPP model |
| 2.15 | Is the component type as expected (passive, queued or active)? | 🟢 YES @553c6596c0f3 | D9 pass (no failures concern this item) |
| 2.16 | Are all the component requirements mapped to design description and/or artifacts? | 🟠 NO @553c6596c0f3 | D5: no requirements found |
| 2.17 | Does the component FPP compile and generate auto-code? | 🟢 YES @553c6596c0f3 | D6 pass (CI: 13 auto-coded source file(s) generated and built in build-fprime-automatic-native [Ref / build (https://github.com/nasa/fprime/actions/runs/49911217162)]; 13 auto-coded source file(s) generated and built in build-fprime-automatic-native [Framework / build (https://github.com/nasa/fprime/actions/runs/49911217172)]) |

## 3. Implementation

| # | Item | Status | Notes |
|---|------|--------|-------|
| 3.1 | Are all component source dependencies listed in the CMakeLists.txt file for the component? | 🟠 NO @553c6596c0f3 | I1: dependency 'Fw/DataStructures' (from #include "Fw/DataStructures/RedBlackTreeMap.hpp") is not declared in CMakeLists.txt (add it to DEPENDS as Fw_DataStructures)<br>I1: dependency 'Fw/Logger' (from #include "Fw/Logger/Logger.hpp") is not declared in CMakeLists.txt (add it to DEPENDS as Fw_Logger) |
| 3.2 | Does the component compile without warnings for all required targets? | 🟢 YES @553c6596c0f3 | I2 pass (CI: built with -Werror in build-fprime-automatic-native [Framework / build (https://github.com/nasa/fprime/actions/runs/49911217172)]) |
| 3.3 | Are all loops properly terminated/bounded? | 🟢 YES @553c6596c0f3 | `cpp/fprime/jpl-c/loop-bounds` 0 findings |
| 3.4 | Has gating been provided for any potential cyclic error/status messages (e.g. log messages, events)? | 🟢 YES @553c6596c0f3 | `cpp/fprime/unthrottled-cyclic-event` 0 findings |
| 3.5 | Do all switch statements have a break after each case and terminate with a default case? | 🟢 YES @553c6596c0f3 | `cpp/fprime/switch-default` 0 findings<br>`cpp/fprime/switch-case-fallthrough` 0 findings |
| 3.6 | Verify all non-empty case statements that fall through to the following case statement are explicitly commented as such | 🟢 YES @553c6596c0f3 | `cpp/fprime/switch-case-fallthrough` 0 findings |
| 3.7 | Are all variables locally defined unless global or specific visibility is required? | 🟠 NO @553c6596c0f3 | `cpp/fprime/global-mutable-variable` Fw/Types/MemAllocator.cpp:48 Function-static variable registry is mutable; declare it local or as a member.<br>`cpp/fprime/global-mutable-variable` Fw/Types/MemAllocator.cpp:68 Function-static variable defaultAllocator is mutable; declare it local or as a member. |
| 3.8 | Are all class members defined appropriately using private, public and protected keywords? | 🟢 YES @553c6596c0f3 | `cpp/fprime/public-data-member` 0 findings |
| 3.9 | Verify that no floating point expressions are tested for equality/inequality | 🟢 YES @553c6596c0f3 | `cpp/fprime/float-equality` 0 findings |
| 3.10 | Is the precision of floating point numbers sufficient to ensure accuracy and floating-point equivalence is evaluated with margin (i.e. safe floating-point usage), and is not used in a loop control? | 🟢 YES @553c6596c0f3 | `cpp/fprime/float-narrowing` 0 findings<br>`cpp/fprime/float-loop-control` 0 findings<br>`cpp/fprime/float-equality` 0 findings |
| 3.11 | Are all variables initialized before use? | 🟠 NO @553c6596c0f3 | `cpp/fprime/uninitialized-member` Fw/Types/LinearBufferTemplate.hpp:30 Constructor of LinearBufferTemplate does not initialize member m_bufferData.<br>`cpp/fprime/uninitialized-member` Fw/Types/LinearBufferTemplate.hpp:32 Constructor of LinearBufferTemplate does not initialize member m_bufferData.<br>`cpp/fprime/uninitialized-member` Fw/Types/StringTemplate.hpp:24 Constructor of StringTemplate does not initialize member m_buf.<br>`cpp/fprime/uninitialized-member` Fw/Types/StringTemplate.hpp:28 Constructor of StringTemplate does not initialize member m_buf.<br>`cpp/fprime/uninitialized-member` Fw/Types/StringTemplate.hpp:30 Constructor of StringTemplate does not initialize member m_buf.<br>`cpp/uninitialized-local` 0 findings |
| 3.12 | Are the priorities of all data products produced by the component configurable via command(s) or parameter(s)? | ⚪ N/A @553c6596c0f3 | I3: no data product containers declared |
| 3.13 | Are all commands acknowledged with success/failure? | 🟢 YES @553c6596c0f3 | `cpp/fprime/command-response` 0 findings |
| 3.14 | Do all validation failure cases for port and command handlers include a return statement to avoid unintended code execution beyond validation failures? | 🟢 YES @553c6596c0f3 | `cpp/fprime/validation-failure-return` 0 findings |
| 3.15 | Are all internal port interfaces invoked via the auto-coded internal port invoke() function? | 🟢 YES @553c6596c0f3 | `cpp/fprime/internal-port-invoke` 0 findings |
| 3.16 | All pointer arguments to functions are checked to be not nullptr using FW_ASSERT | 🟠 NO @553c6596c0f3 | `cpp/fprime/checking-parameter-values` Fw/Types/fputs_assert_hook.cpp:75 Parameter destBuffer is dereferenced without first being checked (e.g. with FW_ASSERT or a condition). |
| 3.17 | Assumptions on software state are validated using FW_ASSERT. | 🟠 NO @553c6596c0f3 | `cpp/fprime/jpl-c/use-of-assertions-density` Fw/Types/Assert.cpp:50 All functions of more than 10 lines should have at least one assertion, unless they handle errors by returning a status enum or bool, or by emitting a WARNING/FATAL event.<br>`cpp/fprime/jpl-c/use-of-assertions-density` Fw/Types/Assert.cpp:192 All functions of more than 10 lines should have at least one assertion, unless they handle errors by returning a status enum or bool, or by emitting a WARNING/FATAL event. |
| 3.18 | Assertions shall not be used to validate state that could be dependent on hardware or user input. | 🟢 YES @553c6596c0f3 | `cpp/fprime/assert-on-untrusted-input` 0 findings |
| 3.19 | Verify all ISR code is free of floating point operations | 🟢 YES @553c6596c0f3 | `cpp/fprime/no-float-in-isr` 0 findings |
| 3.20 | Has the ISR code been optimized to minimize length/execution time? | 🟢 YES @553c6596c0f3 | `cpp/fprime/isr-complexity` 0 findings |
| 3.21 | Verify any software state that's expected upon receive of an interrupt is configured prior to enabling/setting conditions that would allow the interrupt to trigger. | 🔵 REVIEW @553c6596c0f3 | CL-1: ISR state before enable (3.21): for every ISR-named function (*_isr, *interrupt_handler*, *_irq*) find the code that enables its interrupt; every variable the ISR reads or writes must be assigned on a path that completes before that enable call. |
| 3.22 | Verify there are no blocking operations in ISRs | 🟢 YES @553c6596c0f3 | `cpp/fprime/no-blocking-in-isr` 0 findings |
| 3.23 | Verify any relevant interrupt enables and interrupts are cleared during initialization and re-enabled selectively as needed. | 🔵 REVIEW @553c6596c0f3 | CL-2: Interrupt enables cleared at init (3.23): in the constructor/init/configure/preamble, interrupt-enable bits must be explicitly cleared or masked before peripheral configuration, not assumed clear from reset. |
| 3.24 | Are RateGroup schedule calls non-blocking? | 🟢 YES @553c6596c0f3 | `cpp/fprime/no-blocking-in-sched-handler` 0 findings |
| 3.25 | Verify no synchronous file access is done within a critical region (e.g. SchedIn) | 🟢 YES @553c6596c0f3 | `cpp/fprime/no-file-access-in-critical` 0 findings |
| 3.26 | Verify that all loops and if/else statements are compound statements (i.e. always use brackets {}) | 🟢 YES @553c6596c0f3 | `cpp/fprime/compound-statements` 0 findings |
| 3.27 | Verify that all divisions first check for small numbers (including zero) | 🟢 YES @553c6596c0f3 | `cpp/fprime/division-guard` 0 findings<br>`cpp/fprime/float-division-guard` 0 findings |
| 3.28 | Verify all array accesses are checked to be within array index bounds | 🟠 NO @553c6596c0f3 | `cpp/fprime/unchecked-array-index` 0 findings<br>`cpp/fprime/checking-parameter-values` Fw/Types/fputs_assert_hook.cpp:75 Parameter destBuffer is dereferenced without first being checked (e.g. with FW_ASSERT or a condition). |
| 3.29 | Verify there are no function declarations within a function. | 🟢 YES @553c6596c0f3 | `cpp/fprime/no-function-decl-in-function` 0 findings |
| 3.30 | Verify that the three expressions in all for statements only concern flow control | 🟢 YES @553c6596c0f3 | `cpp/fprime/for-header-flow-control` 0 findings |
| 3.31 | Verify that there are no dependencies on signed integer overflow behavior | 🟢 YES @553c6596c0f3 | `cpp/fprime/signed-overflow` 0 findings |
| 3.32 | Verify return values are used or voided otherwise. | 🟢 YES @553c6596c0f3 | `cpp/fprime/jpl-c/checking-return-values` 0 findings |
| 3.33 | Verify units are incorporated into variable name, where applicable | 🔵 REVIEW @553c6596c0f3 | CL-3: Units in names (3.33): every variable, member, parameter, telemetry channel and command argument carrying a physical quantity (time, distance, angle, rate, temperature, voltage, current) must encode its unit in the name (timeoutMs, angleRad) or state it in an FPP annotation. 'ticks' is a unit (timeoutTicks, or an annotation saying the value is in ticks). Sizes, lengths and offsets are assumed to be in bytes and need no unit; only one that is not in bytes (words, bits, records) must say so. |
| 3.34 | Verify that all invariant numbers are in enums, static constexpr or #defines. Enums or static constexpr must be used unless #define is only way to specify constant. | 🟠 NO @553c6596c0f3 | `cpp/fprime/magic-numbers` Fw/Types/Assert.cpp:107 Magic number 5; consider a named constant (enum, static constexpr, or #define).<br>`cpp/fprime/magic-numbers` Fw/Types/Assert.cpp:118 Magic number 6; consider a named constant (enum, static constexpr, or #define).<br>`cpp/fprime/magic-numbers` Fw/Types/Assert.cpp:188 Magic number 5; consider a named constant (enum, static constexpr, or #define).<br>`cpp/fprime/magic-numbers` Fw/Types/Assert.cpp:200 Magic number 6; consider a named constant (enum, static constexpr, or #define).<br>`cpp/fprime/magic-numbers` Fw/Types/BasicTypes.hpp:49 Magic number 24; consider a named constant (enum, static constexpr, or #define).<br>`cpp/fprime/magic-numbers` Fw/Types/BasicTypes.hpp:52 Magic number 53; consider a named constant (enum, static constexpr, or #define).<br>... 17 more |
| 3.35 | Verify no use of printf | 🟠 NO @553c6596c0f3 | `cpp/fprime/no-printf` Fw/Types/snprintf_format.cpp:38 Call to vsnprintf; use F Prime events/logging instead. |
| 3.36 | Does the component use platform independent standard data types (e.g. I32, F32 etc.) rather than primitive data types (e.g. int, float etc.)? | 🟢 YES @553c6596c0f3 | `cpp/fprime/jpl-c/basic-int-types` 0 findings |
| 3.37 | Does the component pass static analysis? | 🟠 NO @553c6596c0f3 | I4: Fw/Types/fputs_assert_hook.cpp:75: [medium] cpp/fprime/checking-parameter-values: Parameter destBuffer is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>I4: Fw/Types/MemAllocator.cpp:48: [medium] cpp/fprime/global-mutable-variable: Function-static variable registry is mutable; declare it local or as a member.<br>I4: Fw/Types/MemAllocator.cpp:68: [medium] cpp/fprime/global-mutable-variable: Function-static variable defaultAllocator is mutable; declare it local or as a member.<br>I4: Fw/Types/Serializable.cpp:700: [medium] cpp/fprime/jpl-c/use-of-assertions-non-boolean: Assertions should be defined as Boolean tests.<br>I4: Fw/Types/Serializable.cpp:746: [medium] cpp/fprime/jpl-c/use-of-assertions-non-boolean: Assertions should be defined as Boolean tests.<br>I4: Fw/Types/snprintf_format.cpp:38: [medium] cpp/fprime/no-printf: Call to vsnprintf; use F Prime events/logging instead.<br>... 6 more |
| 3.38 | Does the implementation address all component requirements and remains consistent with the documented design? | 🔵 REVIEW @553c6596c0f3 | CL-4: Implementation matches requirements and design (3.38): for each requirement row locate the handler(s) that satisfy it and confirm the behaviour including each error path the SDD describes; report requirements with no implementing code and handler behaviour the SDD does not describe. |

## 4. Unit Testing

| # | Item | Status | Notes |
|---|------|--------|-------|
| 4.1 | Have all test output/results been published? | 🟢 YES @553c6596c0f3 | U1 pass (CI: 7 test(s) ran; results in the CTest report of the run [Framework / unit-tests (https://github.com/nasa/fprime/actions/runs/49911217172)]) |
| 4.2 | Are all component unit test source dependencies listed in the CMakeLists.txt file for the component? | 🟢 YES @553c6596c0f3 | U3 pass (4 dependency module(s) checked) |
| 4.3 | Have input data ranges been tested for boundary conditions? | 🔵 REVIEW @553c6596c0f3 | CL-5: Boundary tests (4.3): for each bounded quantity (array sizes, FW_ASSERT limits, configuration constants, command-argument ranges, queue depths) a unit test must exercise the limit value and one past it. |
| 4.4 | Do the unit tests pass a memory leak check? | 🟢 YES @553c6596c0f3 | U4 pass (CI: 7 test(s) passed under AddressSanitizer with leak detection [Framework / unit-tests (https://github.com/nasa/fprime/actions/runs/49911217172)]) |
| 4.5 | Is there sufficient code coverage? | 🟢 YES @553c6596c0f3 | U5 pass (CI: line coverage 93.12% (threshold 80.00%) [Coverage Update / coverage-update (https://github.com/nasa/fprime/actions/runs/49912297421)]) |

## 5. Close-Out

| # | Item | Status | Notes |
|---|------|--------|-------|
| 5.1 | Verify no TBDs, TODOs or printfs in the code (no incomplete code). | 🟠 NO @553c6596c0f3 | `cpp/fprime/incomplete-code` 0 findings<br>`cpp/fprime/no-printf` Fw/Types/snprintf_format.cpp:38 Call to vsnprintf; use F Prime events/logging instead. |
| 5.2 | Verify that component can be instantiated, connected, and compiled along with the Topology for all applicable targets. | ⚪ N/A @553c6596c0f3 | C1: declares no component: nothing to instantiate in a deployment |
| 5.3 | Verify that the flight deployment with component instantiation/connections runs successfully on a hardware platform. Indicate hardware platform used for checkout in Notes. | 🟠 NO @553c6596c0f3 | Human: Run the flight deployment that instantiates this component on the target hardware and record platform, deployment, commit, date, result and tester in docs/hardware-run.md (check C2 validates the record).<br>C2: no docs/hardware-run.md: record the hardware run (Platform, Deployment, Commit, Date, Result, Tester) |
| 5.4 | Update the SDD to accurately reflect the final state of the component. Add any additional design detail, including any known idiosyncrasies. | 🟠 NO @553c6596c0f3 | D7: no typed ports in FPP model<br>D8: FPP model declares no dictionary items<br>D9: no block diagram (add an image, a mermaid graph/flowchart, or an ASCII-art block under a design heading)<br>D9: no sequence diagram (add a mermaid sequenceDiagram, or state 'Sequence diagrams: N/A' with rationale)<br>D9: no use-case / behavior section heading in the SDD<br>D9: no External References table (Document \| Identifier \| Type \| Governs; a 'None' row waives), no cited datasheet/ICD/FDD, and no external-interfaces section<br>... 1 more |
| 5.5 | Validate that CI passes. | 🟠 NO @553c6596c0f3 | C3: check 'Post checklist summary' has not completed (queued)<br>C3: check 'Post checklist summary' has not completed (queued)<br>C3: check 'Post checklist summary' has not completed (queued) |

## Hand-off

Items left for a human or LLM reviewer:

- **1.1** — CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked.
- **1.2** — CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked.
- **1.3** — CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked.
- **1.4** — CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked.
- **1.5** — CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked.
- **1.6** — CL-6: Requirement coverage (1.1-1.6): read every requirement in the SDD and decide whether the aspect this item names (behavior, input data, output data, memory, hardware I/O, runtime performance) is constrained by at least one of them, or is explicitly declared not applicable with a rationale. Deciding which aspect a shall-statement constrains is a judgement; no column or keyword convention is imposed on the requirements table. R1-R6 (traceability of ports, commands, events, telemetry and parameters to requirements) and R8 (1.7) remain tool-checked.
- **3.21** — CL-1: ISR state before enable (3.21): for every ISR-named function (*_isr, *interrupt_handler*, *_irq*) find the code that enables its interrupt; every variable the ISR reads or writes must be assigned on a path that completes before that enable call.
- **3.23** — CL-2: Interrupt enables cleared at init (3.23): in the constructor/init/configure/preamble, interrupt-enable bits must be explicitly cleared or masked before peripheral configuration, not assumed clear from reset.
- **3.33** — CL-3: Units in names (3.33): every variable, member, parameter, telemetry channel and command argument carrying a physical quantity (time, distance, angle, rate, temperature, voltage, current) must encode its unit in the name (timeoutMs, angleRad) or state it in an FPP annotation. 'ticks' is a unit (timeoutTicks, or an annotation saying the value is in ticks). Sizes, lengths and offsets are assumed to be in bytes and need no unit; only one that is not in bytes (words, bits, records) must say so.
- **3.38** — CL-4: Implementation matches requirements and design (3.38): for each requirement row locate the handler(s) that satisfy it and confirm the behaviour including each error path the SDD describes; report requirements with no implementing code and handler behaviour the SDD does not describe.
- **4.3** — CL-5: Boundary tests (4.3): for each bounded quantity (array sizes, FW_ASSERT limits, configuration constants, command-argument ranges, queue depths) a unit test must exercise the limit value and one past it.
