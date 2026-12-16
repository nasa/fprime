# F´ (F Prime) Component Development Checklist

**Component Name:** CfdpManager  
**Component Owner:** _[Owner Name]_  
**Component Contributors:** _[Contributor Names]_  
**Review Date:** 2026-12-16  
**Checklist Version:** 1.2.0

_Pre-filled by fprime-auto-checklist 0.4.1 for `Svc/Ccsds/CfdpManager` at `553c6596c0f3`. 🟢 YES 48, 🟠 NO 19, ⚪ N/A 6, 🔵 REVIEW 0, ⚫ UNCHECKED 0._
_Section fingerprints (inputs each section judges): 1=425682d094ec 2=f8713cbb49ed 3=4e1e5f4ae38c 4=19de7ff9bd69 5=050a700f68a2_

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

_clang-tidy: 45 rules run; 778 finding(s) in autocoded files were set aside (autocoder, not component)._

## 1. Requirements

| # | Item | Status | Notes |
|---|------|--------|-------|
| 1.1 | Do requirements exist in the component SDD that define the component's expected operational behaviors? | 🟢 YES @d9a99225831d by review |  |
| 1.2 | Do requirements exist in the component SDD that define input data expected to be received and handled by the component? | 🟢 YES @d9a99225831d by review |  |
| 1.3 | Do requirements exist in the component SDD that define output data expected to be produced by the component? | 🟢 YES @d9a99225831d by review |  |
| 1.4 | Do requirements exist in the component SDD for all relevant memory usage constraints for the component? | 🟠 NO @d9a99225831d by review | CFDP-001..017 (sdd.md:54-70) bound no transaction, chunk or PDU buffer memory; pool sizes are design text only (sdd.md:161, Resource Pool Configuration). Tracked in lestarch-autobot/fprime#511. |
| 1.5 | Do requirements exist in the component SDD for all relevant hardware I/O usage constraints for the component? | ⚪ N/A @d9a99225831d by review | No hardware port or driver in the FPP model (CfdpManager.fpp: Fw.BufferSend, Fw.BufferGet, Svc.Ping, Svc.SendFileRequest, Svc.SendFileComplete; files go through Os::File); no Drv port type is used. |
| 1.6 | Do requirements exist in the component SDD for all relevant runtime performance constraints for the component? | 🟠 NO @d9a99225831d by review | CFDP-015 (sdd.md:68) fixes the 1 Hz timer cycle but no requirement bounds work per cycle or PDU throughput; throttling is design text (sdd.md:276-296). Tracked in lestarch-autobot/fprime#511. |
| 1.7 | Does every requirement specify a verification method? | 🟢 YES @553c6596c0f3 | R8 pass (17 requirement(s) checked) |
| 1.8 | Are there any relevant external interface or functional requirements documented elsewhere such as ICDs/FDDs? If so, please specify in notes. | 🟢 YES @553c6596c0f3 | D9 pass (external references table: Standard CCSDS 727.0-B-5, Issue 5, July 2020 (with Editorial Change 1): [CCSDS File Delivery Protocol (CFDP)](https://ccsds.org/Pubs/727x0b5e1.pdf)) |

## 2. Design

| # | Item | Status | Notes |
|---|------|--------|-------|
| 2.1 | Is the high level component functionality documented/described in the SDD? | 🟢 YES @553c6596c0f3 | SDD pass (tier gold) |
| 2.2 | Is the component block diagram documented in the SDD and consistent with the FPP model? | 🟢 YES @553c6596c0f3 | D9 pass (external references table: Standard CCSDS 727.0-B-5, Issue 5, July 2020 (with Editorial Change 1): [CCSDS File Delivery Protocol (CFDP)](https://ccsds.org/Pubs/727x0b5e1.pdf)) |
| 2.3 | Is the component port table documented in the SDD and consistent with the FPP model? | 🟢 YES @553c6596c0f3 | D7 pass (11 port(s) checked) |
| 2.4 | Are the component input port behaviors described in the SDD? | 🟢 YES @553c6596c0f3 | D10 pass (5 input port(s) checked) |
| 2.5 | Are the component input port handlers defined? | 🟢 YES @553c6596c0f3 | D1 pass (5 input port(s) checked) |
| 2.6 | Are the component command handlers defined? | 🟢 YES @553c6596c0f3 | D2 pass (9 command(s) checked) |
| 2.7 | Are the component sequence diagrams documented? | 🟢 YES @553c6596c0f3 | D9 pass (external references table: Standard CCSDS 727.0-B-5, Issue 5, July 2020 (with Editorial Change 1): [CCSDS File Delivery Protocol (CFDP)](https://ccsds.org/Pubs/727x0b5e1.pdf)) |
| 2.8 | Are component state machines and use-cases described in the SDD? | 🟢 YES @553c6596c0f3 | D9 pass (external references table: Standard CCSDS 727.0-B-5, Issue 5, July 2020 (with Editorial Change 1): [CCSDS File Delivery Protocol (CFDP)](https://ccsds.org/Pubs/727x0b5e1.pdf)) |
| 2.9 | Are the state machine actions defined? | ⚪ N/A @553c6596c0f3 | D3: no state machines declared |
| 2.10 | Are component commands, telemetry, events and parameters documented in the SDD (and consistent with the FPP model)? | 🟢 YES @553c6596c0f3 | D8 pass (114 dictionary item(s) checked) |
| 2.11 | Are component data products documented and consistent with the FPP model? | 🟢 YES @553c6596c0f3 | D8 pass (114 dictionary item(s) checked) |
| 2.12 | Are all data product containers assigned a default priority? | ⚪ N/A @553c6596c0f3 | D4: no data product containers declared |
| 2.13 | Does each component port in the FPP model have a known/planned use-case? | 🟢 YES @553c6596c0f3 | R6 pass (11 port(s) traced against 17 requirement(s); 11 covered by companion/SDD evidence)<br>D10 pass (5 input port(s) checked) |
| 2.14 | Are port directions and types as expected? | 🟢 YES @553c6596c0f3 | D7 pass (11 port(s) checked) |
| 2.15 | Is the component type as expected (passive, queued or active)? | 🟢 YES @553c6596c0f3 | D9 pass (external references table: Standard CCSDS 727.0-B-5, Issue 5, July 2020 (with Editorial Change 1): [CCSDS File Delivery Protocol (CFDP)](https://ccsds.org/Pubs/727x0b5e1.pdf)) |
| 2.16 | Are all the component requirements mapped to design description and/or artifacts? | 🟢 YES @553c6596c0f3 | D5 pass (17 requirement(s) checked) |
| 2.17 | Does the component FPP compile and generate auto-code? | 🟢 YES @553c6596c0f3 | D6 pass (CI: 1 auto-coded source file(s) generated and built in build-fprime-automatic-native [Framework / build (https://github.com/nasa/fprime/actions/runs/49911217172)]) |

## 3. Implementation

| # | Item | Status | Notes |
|---|------|--------|-------|
| 3.1 | Are all component source dependencies listed in the CMakeLists.txt file for the component? | 🟠 NO @553c6596c0f3 | I1: dependency 'Fw/Buffer' (from #include "Fw/Buffer/Buffer.hpp") is not declared in CMakeLists.txt (add it to DEPENDS as Fw_Buffer)<br>I1: dependency 'Fw/Com' (from #include "Fw/Com/ComPacket.hpp") is not declared in CMakeLists.txt (add it to DEPENDS as Fw_Com)<br>I1: dependency 'Fw/Prm' (from #include "Fw/Prm/ParamValid.hpp") is not declared in CMakeLists.txt (add it to DEPENDS as Fw_Prm)<br>I1: dependency 'Os' (from #include "Os/QueueString.hpp") is not declared in CMakeLists.txt (add it to DEPENDS as Os) |
| 3.2 | Does the component compile without warnings for all required targets? | 🟢 YES @553c6596c0f3 | I2 pass (CI: built with -Werror in build-fprime-automatic-native [Framework / build (https://github.com/nasa/fprime/actions/runs/49911217172)]) |
| 3.3 | Are all loops properly terminated/bounded? | 🟠 NO @553c6596c0f3 | `cpp/fprime/jpl-c/loop-bounds` Svc/Ccsds/CfdpManager/Channel.cpp:799 The loop counter num_ts is not always incremented in the loop body.<br>`cpp/fprime/jpl-c/loop-bounds` Svc/Ccsds/CfdpManager/Channel.cpp:911 This loop does not have a fixed bound.<br>`cpp/fprime/jpl-c/loop-bounds` Svc/Ccsds/CfdpManager/Chunk.cpp:199 The loop counter count is not always decremented in the loop body.<br>`cpp/fprime/jpl-c/loop-bounds` Svc/Ccsds/CfdpManager/Engine.cpp:135 This loop does not have a fixed bound.<br>`cpp/fprime/jpl-c/loop-bounds` Svc/Ccsds/CfdpManager/Engine.cpp:510 This loop does not have a fixed bound.<br>`cpp/fprime/jpl-c/loop-bounds` Svc/Ccsds/CfdpManager/Engine.cpp:527 This loop does not have a fixed bound.<br>... 5 more |
| 3.4 | Has gating been provided for any potential cyclic error/status messages (e.g. log messages, events)? | 🟢 YES @553c6596c0f3 | `cpp/fprime/unthrottled-cyclic-event` 0 findings |
| 3.5 | Do all switch statements have a break after each case and terminate with a default case? | 🟢 YES @553c6596c0f3 | `cpp/fprime/switch-default` 0 findings<br>`cpp/fprime/switch-case-fallthrough` 0 findings |
| 3.6 | Verify all non-empty case statements that fall through to the following case statement are explicitly commented as such | 🟢 YES @553c6596c0f3 | `cpp/fprime/switch-case-fallthrough` 0 findings |
| 3.7 | Are all variables locally defined unless global or specific visibility is required? | 🟢 YES @553c6596c0f3 | `cpp/fprime/global-mutable-variable` 0 findings |
| 3.8 | Are all class members defined appropriately using private, public and protected keywords? | 🟢 YES @553c6596c0f3 | `cpp/fprime/public-data-member` 0 findings |
| 3.9 | Verify that no floating point expressions are tested for equality/inequality | 🟢 YES @553c6596c0f3 | `cpp/fprime/float-equality` 0 findings |
| 3.10 | Is the precision of floating point numbers sufficient to ensure accuracy and floating-point equivalence is evaluated with margin (i.e. safe floating-point usage), and is not used in a loop control? | 🟢 YES @553c6596c0f3 | `cpp/fprime/float-narrowing` 0 findings<br>`cpp/fprime/float-loop-control` 0 findings<br>`cpp/fprime/float-equality` 0 findings |
| 3.11 | Are all variables initialized before use? | 🟢 YES @553c6596c0f3 | `cpp/fprime/uninitialized-member` 0 findings<br>`cpp/uninitialized-local` 0 findings |
| 3.12 | Are the priorities of all data products produced by the component configurable via command(s) or parameter(s)? | ⚪ N/A @553c6596c0f3 | I3: no data product containers declared |
| 3.13 | Are all commands acknowledged with success/failure? | 🟢 YES @553c6596c0f3 | `cpp/fprime/command-response` 0 findings |
| 3.14 | Do all validation failure cases for port and command handlers include a return statement to avoid unintended code execution beyond validation failures? | 🟢 YES @553c6596c0f3 | `cpp/fprime/validation-failure-return` 0 findings |
| 3.15 | Are all internal port interfaces invoked via the auto-coded internal port invoke() function? | 🟢 YES @553c6596c0f3 | `cpp/fprime/internal-port-invoke` 0 findings |
| 3.16 | All pointer arguments to functions are checked to be not nullptr using FW_ASSERT | 🟠 NO @553c6596c0f3 | `cpp/fprime/checking-parameter-values` Svc/Ccsds/CfdpManager/Channel.cpp:527 Parameter history is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>`cpp/fprime/checking-parameter-values` Svc/Ccsds/CfdpManager/Channel.cpp:528 Parameter history is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>`cpp/fprime/checking-parameter-values` Svc/Ccsds/CfdpManager/Channel.cpp:636 Parameter txn is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>`cpp/fprime/checking-parameter-values` Svc/Ccsds/CfdpManager/Channel.cpp:639 Parameter txn is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>`cpp/fprime/checking-parameter-values` Svc/Ccsds/CfdpManager/Channel.cpp:640 Parameter txn is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>`cpp/fprime/checking-parameter-values` Svc/Ccsds/CfdpManager/Channel.cpp:649 Parameter txn is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>... 62 more |
| 3.17 | Assumptions on software state are validated using FW_ASSERT. | 🟠 NO @553c6596c0f3 | `cpp/fprime/jpl-c/use-of-assertions-density` Svc/Ccsds/CfdpManager/Channel.cpp:206 All functions of more than 10 lines should have at least one assertion, unless they handle errors by returning a status enum or bool, or by emitting a WARNING/FATAL event.<br>`cpp/fprime/jpl-c/use-of-assertions-density` Svc/Ccsds/CfdpManager/Channel.cpp:245 All functions of more than 10 lines should have at least one assertion, unless they handle errors by returning a status enum or bool, or by emitting a WARNING/FATAL event.<br>`cpp/fprime/jpl-c/use-of-assertions-density` Svc/Ccsds/CfdpManager/Channel.cpp:368 All functions of more than 10 lines should have at least one assertion, unless they handle errors by returning a status enum or bool, or by emitting a WARNING/FATAL event.<br>`cpp/fprime/jpl-c/use-of-assertions-density` Svc/Ccsds/CfdpManager/Channel.cpp:385 All functions of more than 10 lines should have at least one assertion, unless they handle errors by returning a status enum or bool, or by emitting a WARNING/FATAL event.<br>`cpp/fprime/jpl-c/use-of-assertions-density` Svc/Ccsds/CfdpManager/Channel.cpp:489 All functions of more than 10 lines should have at least one assertion, unless they handle errors by returning a status enum or bool, or by emitting a WARNING/FATAL event.<br>`cpp/fprime/jpl-c/use-of-assertions-density` Svc/Ccsds/CfdpManager/Channel.cpp:509 All functions of more than 10 lines should have at least one assertion, unless they handle errors by returning a status enum or bool, or by emitting a WARNING/FATAL event.<br>... 21 more |
| 3.18 | Assertions shall not be used to validate state that could be dependent on hardware or user input. | 🟢 YES @553c6596c0f3 | `cpp/fprime/assert-on-untrusted-input` 0 findings |
| 3.19 | Verify all ISR code is free of floating point operations | 🟢 YES @553c6596c0f3 | `cpp/fprime/no-float-in-isr` 0 findings |
| 3.20 | Has the ISR code been optimized to minimize length/execution time? | 🟢 YES @553c6596c0f3 | `cpp/fprime/isr-complexity` 0 findings |
| 3.21 | Verify any software state that's expected upon receive of an interrupt is configured prior to enabling/setting conditions that would allow the interrupt to trigger. | ⚪ N/A @d9a99225831d by review | No ISR-named function and no interrupt enable or mask operation in the component .cpp/.hpp/.fpp sources (case-insensitive grep for isr, interrupt, irq on this branch returned nothing). |
| 3.22 | Verify there are no blocking operations in ISRs | 🟢 YES @553c6596c0f3 | `cpp/fprime/no-blocking-in-isr` 0 findings |
| 3.23 | Verify any relevant interrupt enables and interrupts are cleared during initialization and re-enabled selectively as needed. | ⚪ N/A @d9a99225831d by review | No ISR-named function and no interrupt enable or mask operation in the component .cpp/.hpp/.fpp sources (case-insensitive grep for isr, interrupt, irq on this branch returned nothing). |
| 3.24 | Are RateGroup schedule calls non-blocking? | 🟢 YES @553c6596c0f3 | `cpp/fprime/no-blocking-in-sched-handler` 0 findings |
| 3.25 | Verify no synchronous file access is done within a critical region (e.g. SchedIn) | 🟢 YES @553c6596c0f3 | `cpp/fprime/no-file-access-in-critical` 0 findings |
| 3.26 | Verify that all loops and if/else statements are compound statements (i.e. always use brackets {}) | 🟠 NO @553c6596c0f3 | `cpp/fprime/compound-statements` Svc/Ccsds/CfdpManager/Utils.cpp:52 The body of this else clause is not a compound statement (missing braces). |
| 3.27 | Verify that all divisions first check for small numbers (including zero) | 🟢 YES @553c6596c0f3 | `cpp/fprime/division-guard` 0 findings<br>`cpp/fprime/float-division-guard` 0 findings |
| 3.28 | Verify all array accesses are checked to be within array index bounds | 🟠 NO @553c6596c0f3 | `cpp/fprime/unchecked-array-index` Svc/Ccsds/CfdpManager/Channel.cpp:145 Index m_channelId is not checked against the array bounds before this access.<br>`cpp/fprime/unchecked-array-index` Svc/Ccsds/CfdpManager/Channel.cpp:146 Index m_channelId is not checked against the array bounds before this access.<br>`cpp/fprime/unchecked-array-index` Svc/Ccsds/CfdpManager/Channel.cpp:448 Index q_index is not checked against the array bounds before this access.<br>`cpp/fprime/unchecked-array-index` Svc/Ccsds/CfdpManager/Channel.cpp:537 Index q_index is not checked against the array bounds before this access.<br>`cpp/fprime/unchecked-array-index` Svc/Ccsds/CfdpManager/Channel.cpp:576 Index q_index is not checked against the array bounds before this access.<br>`cpp/fprime/unchecked-array-index` Svc/Ccsds/CfdpManager/TransactionTx.cpp:856 Index sub_state is not checked against the array bounds before this access.<br>... 68 more |
| 3.29 | Verify there are no function declarations within a function. | 🟢 YES @553c6596c0f3 | `cpp/fprime/no-function-decl-in-function` 0 findings |
| 3.30 | Verify that the three expressions in all for statements only concern flow control | 🟠 NO @553c6596c0f3 | `cpp/fprime/for-header-flow-control` Svc/Ccsds/CfdpManager/Channel.cpp:182 This for-statement header expression modifies the non-loop-control variable cw. |
| 3.31 | Verify that there are no dependencies on signed integer overflow behavior | 🟢 YES @553c6596c0f3 | `cpp/fprime/signed-overflow` 0 findings |
| 3.32 | Verify return values are used or voided otherwise. | 🟠 NO @553c6596c0f3 | `cpp/fprime/jpl-c/checking-return-values` Svc/Ccsds/CfdpManager/Chunk.cpp:60 The return value of non-void function memset is not checked.<br>`cpp/fprime/jpl-c/checking-return-values` Svc/Ccsds/CfdpManager/Chunk.cpp:167 The return value of non-void function memmove is not checked.<br>`cpp/fprime/jpl-c/checking-return-values` Svc/Ccsds/CfdpManager/Chunk.cpp:169 The return value of non-void function memcpy is not checked.<br>`cpp/fprime/jpl-c/checking-return-values` Svc/Ccsds/CfdpManager/Chunk.cpp:179 The return value of non-void function memmove is not checked.<br>`cpp/fprime/jpl-c/checking-return-values` Svc/Ccsds/CfdpManager/Chunk.cpp:188 The return value of non-void function memmove is not checked.<br>`cpp/fprime/jpl-c/checking-return-values` Svc/Ccsds/CfdpManager/Engine.cpp:256 The return value of non-void function appendTlv is not checked.<br>... 31 more |
| 3.33 | Verify units are incorporated into variable name, where applicable | 🟠 NO @d9a99225831d by review | Durations in seconds without a unit in the name: timerDuration (Timer.hpp:42, Timer.cpp:25, Engine.cpp:111) and interval (CfdpManager.cpp:571, CfdpManager.hpp:429). FPP interval (Commands.fppi:30) and ack_timer, inactivity_timer (Types/Types.fpp:82-83) carry it in the annotation. |
| 3.34 | Verify that all invariant numbers are in enums, static constexpr or #defines. Enums or static constexpr must be used unless #define is only way to specify constant. | 🟠 NO @553c6596c0f3 | `cpp/fprime/magic-numbers` Svc/Ccsds/CfdpManager/Types/MetadataPdu.cpp:124 Magic number 6; consider a named constant (enum, static constexpr, or #define).<br>`cpp/fprime/magic-numbers` Svc/Ccsds/CfdpManager/Types/MetadataPdu.cpp:181 Magic number 6; consider a named constant (enum, static constexpr, or #define).<br>`cpp/fprime/magic-numbers` Svc/Ccsds/CfdpManager/Types/PduHeader.cpp:126 Magic number 5; consider a named constant (enum, static constexpr, or #define).<br>`cpp/fprime/magic-numbers` Svc/Ccsds/CfdpManager/Types/PduHeader.cpp:189 Magic number 5; consider a named constant (enum, static constexpr, or #define).<br>`cpp/fprime/define-constant` 0 findings |
| 3.35 | Verify no use of printf | 🟢 YES @553c6596c0f3 | `cpp/fprime/no-printf` 0 findings |
| 3.36 | Does the component use platform independent standard data types (e.g. I32, F32 etc.) rather than primitive data types (e.g. int, float etc.)? | 🟢 YES @553c6596c0f3 | `cpp/fprime/jpl-c/basic-int-types` 0 findings |
| 3.37 | Does the component pass static analysis? | 🟠 NO @553c6596c0f3 | I4: Svc/Ccsds/CfdpManager/Channel.cpp:527: [medium] cpp/fprime/checking-parameter-values: Parameter history is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>I4: Svc/Ccsds/CfdpManager/Channel.cpp:528: [medium] cpp/fprime/checking-parameter-values: Parameter history is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>I4: Svc/Ccsds/CfdpManager/Channel.cpp:636: [medium] cpp/fprime/checking-parameter-values: Parameter txn is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>I4: Svc/Ccsds/CfdpManager/Channel.cpp:639: [medium] cpp/fprime/checking-parameter-values: Parameter txn is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>I4: Svc/Ccsds/CfdpManager/Channel.cpp:640: [medium] cpp/fprime/checking-parameter-values: Parameter txn is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>I4: Svc/Ccsds/CfdpManager/Channel.cpp:649: [medium] cpp/fprime/checking-parameter-values: Parameter txn is dereferenced without first being checked (e.g. with FW_ASSERT or a condition).<br>... 150 more |
| 3.38 | Does the implementation address all component requirements and remains consistent with the documented design? | 🟢 YES @d9a99225831d by review |  |

## 4. Unit Testing

| # | Item | Status | Notes |
|---|------|--------|-------|
| 4.1 | Have all test output/results been published? | 🟢 YES @553c6596c0f3 | U1 pass (CI: 1 test(s) ran; results in the CTest report of the run [Framework / unit-tests (https://github.com/nasa/fprime/actions/runs/49911217172)]) |
| 4.2 | Are all component unit test source dependencies listed in the CMakeLists.txt file for the component? | 🟠 NO @553c6596c0f3 | U3: unit-test dependency 'Fw/Com' (from #include "Fw/Com/ComPacket.hpp") is not declared in the module's CMake files (add it to UT_DEPENDS/DEPENDS)<br>U3: unit-test dependency 'Os' (from #include "Os/File.hpp") is not declared in the module's CMake files (add it to UT_DEPENDS/DEPENDS)<br>U3: unit-test dependency 'TestUtils' (from #include "TestUtils/RuleBasedTesting.hpp") is not declared in the module's CMake files (add it to UT_DEPENDS/DEPENDS) |
| 4.3 | Have input data ranges been tested for boundary conditions? | 🟠 NO @d9a99225831d by review | MaxFilePathSize (Channel.cpp:822-826, Engine.cpp:437): past tested (testRxDestPath TOO_LONG CfdpManagerEventTests.cpp:341-350; testPlaybackDirEntrySourcePathTooLong :3833), but no test accepts a path of exactly MaxFilePathSize. channelId >= NumChannels (CfdpManager.cpp:116) past at CfdpManagerCommandTests.cpp:428; pollId (CfdpManager.cpp:563) past at Rules/Cfdp.cpp:178. Test bodies read: partially (14k lines, targeted by bound). |
| 4.4 | Do the unit tests pass a memory leak check? | 🟢 YES @553c6596c0f3 | U4 pass (CI: 1 test(s) passed under AddressSanitizer with leak detection [Framework / unit-tests (https://github.com/nasa/fprime/actions/runs/49911217172)]) |
| 4.5 | Is there sufficient code coverage? | 🟢 YES @553c6596c0f3 | U5 pass (CI: line coverage 93.14% (threshold 80.00%) [Coverage Update / coverage-update (https://github.com/nasa/fprime/actions/runs/49912297421)]) |

## 5. Close-Out

| # | Item | Status | Notes |
|---|------|--------|-------|
| 5.1 | Verify no TBDs, TODOs or printfs in the code (no incomplete code). | 🟠 NO @553c6596c0f3 | `cpp/fprime/incomplete-code` Svc/Ccsds/CfdpManager/TransactionRx.cpp:601 Comment contains the incomplete-code marker TODO.<br>`cpp/fprime/no-printf` 0 findings |
| 5.2 | Verify that component can be instantiated, connected, and compiled along with the Topology for all applicable targets. | 🟠 NO @553c6596c0f3 | C1: not instantiated in any deployment CI built (8 read: CuriosityReference-samd21g17, ExamplesDeployment, LedBlinker-aarch64-linux, LedBlinker-raspberrypi, MlpackExampleDeployment, Ref ...); 2 expected deployment build(s) did not report: BreadboardGds-va416x0, CfsReference |
| 5.3 | Verify that the flight deployment with component instantiation/connections runs successfully on a hardware platform. Indicate hardware platform used for checkout in Notes. | 🟠 NO @553c6596c0f3 | Human: Run the flight deployment that instantiates this component on the target hardware and record platform, deployment, commit, date, result and tester in docs/hardware-run.md (check C2 validates the record).<br>C2: no docs/hardware-run.md: record the hardware run (Platform, Deployment, Commit, Date, Result, Tester) |
| 5.4 | Update the SDD to accurately reflect the final state of the component. Add any additional design detail, including any known idiosyncrasies. | 🟢 YES @553c6596c0f3 | D7 pass (11 port(s) checked)<br>D8 pass (114 dictionary item(s) checked)<br>D9 pass (external references table: Standard CCSDS 727.0-B-5, Issue 5, July 2020 (with Editorial Change 1): [CCSDS File Delivery Protocol (CFDP)](https://ccsds.org/Pubs/727x0b5e1.pdf))<br>SDD pass (tier gold) |
| 5.5 | Validate that CI passes. | 🟠 NO @553c6596c0f3 | C3: check 'Orchestrate' has not completed (queued)<br>C3: check 'Post checklist summary' has not completed (queued)<br>C3: check 'Orchestrate' concluded failure: https://github.com/nasa/fprime/actions/runs/49921293266/job/153860618769<br>C3: check 'Post checklist summary' has not completed (queued)<br>C3: check 'Soak Test' concluded failure: https://github.com/nasa/fprime/actions/runs/49918631758/job/153850997178<br>C3: check 'Orchestrate' concluded cancelled: https://github.com/nasa/fprime/actions/runs/49917640303/job/153847515187<br>... 1 more |
