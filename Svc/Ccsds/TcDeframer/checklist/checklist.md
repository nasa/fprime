# F´ (F Prime) Component Development Checklist

**Component Name:** TcDeframer  
**Component Owner:** _[Owner Name]_  
**Component Contributors:** _[Contributor Names]_  
**Review Date:** 2026-12-30  
**Checklist Version:** 1.2.0

_Pre-filled by fprime-auto-checklist 0.5.0 for `Svc/Ccsds/TcDeframer` at `ea3fc9362f00`. 🟢 YES 58, 🟠 NO 5, ⚪ N/A 10, 🔵 REVIEW 0, ⚫ UNCHECKED 0._
_Section fingerprints (inputs each section judges): 1=f3c35209cb64 2=3de702aa9cbd 3=11ca345d48c0 4=9209a67c5641 5=fcf0b702482f_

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

_clang-tidy: 46 rules run; 52 finding(s) in autocoded files were set aside (autocoder, not component)._

## 1. Requirements

| # | Item | Status | Notes |
|---|------|--------|-------|
| 1.1 | Do requirements exist in the component SDD that define the component's expected operational behaviors? | 🟢 YES @d9a99225831d by review | STALE: the SDD changed since d9a99225831d; re-review. |
| 1.2 | Do requirements exist in the component SDD that define input data expected to be received and handled by the component? | 🟢 YES @d9a99225831d by review | STALE: the SDD changed since d9a99225831d; re-review. |
| 1.3 | Do requirements exist in the component SDD that define output data expected to be produced by the component? | 🟢 YES @d9a99225831d by review | STALE: the SDD changed since d9a99225831d; re-review. |
| 1.4 | Do requirements exist in the component SDD for all relevant memory usage constraints for the component? | ⚪ N/A @d9a99225831d by review | Component holds no buffers; frames are trimmed in place and passed on (TcDeframer.cpp:26-123). Memory requirements are not required for this core component; RAM-heavy ones are tracked in lestarch-autobot/fprime#511.<br>STALE: the SDD changed since d9a99225831d; re-review. |
| 1.5 | Do requirements exist in the component SDD for all relevant hardware I/O usage constraints for the component? | ⚪ N/A @d9a99225831d by review | No hardware port or driver in TcDeframer.fpp.<br>STALE: the SDD changed since d9a99225831d; re-review. |
| 1.6 | Do requirements exist in the component SDD for all relevant runtime performance constraints for the component? | ⚪ N/A @d9a99225831d by review | Runtime-performance requirements are not required for this core F Prime component (project direction); timing-heavy components are tracked in lestarch-autobot/fprime#511. sdd.md states no timing requirement.<br>STALE: the SDD changed since d9a99225831d; re-review. |
| 1.7 | Does every requirement specify a verification method? | 🟢 YES @ea3fc9362f00 | R8 pass (12 requirement(s) checked) |
| 1.8 | Are there any relevant external interface or functional requirements documented elsewhere such as ICDs/FDDs? If so, please specify in notes. | 🟢 YES @ea3fc9362f00 | D9 pass (external references table: Standard CCSDS 232.0-B-4 (October 2021, with Technical Corrigendum 1): [TC Space Data Link Protocol](https://ccsds.org/Pubs/232x0b4e1c1.pdf)) |

## 2. Design

| # | Item | Status | Notes |
|---|------|--------|-------|
| 2.1 | Is the high level component functionality documented/described in the SDD? | 🟢 YES @ea3fc9362f00 | SDD pass (tier gold) |
| 2.2 | Is the component block diagram documented in the SDD and consistent with the FPP model? | 🟢 YES @ea3fc9362f00 | D9 pass (external references table: Standard CCSDS 232.0-B-4 (October 2021, with Technical Corrigendum 1): [TC Space Data Link Protocol](https://ccsds.org/Pubs/232x0b4e1c1.pdf)) |
| 2.3 | Is the component port table documented in the SDD and consistent with the FPP model? | 🟢 YES @ea3fc9362f00 | D7 pass (5 port(s) checked) |
| 2.4 | Are the component input port behaviors described in the SDD? | 🟢 YES @ea3fc9362f00 | D10 pass (2 input port(s) checked) |
| 2.5 | Are the component input port handlers defined? | 🟢 YES @ea3fc9362f00 | D1 pass (2 input port(s) checked) |
| 2.6 | Are the component command handlers defined? | ⚪ N/A @ea3fc9362f00 | D2: no commands declared |
| 2.7 | Are the component sequence diagrams documented? | 🟢 YES @ea3fc9362f00 | D9 pass (external references table: Standard CCSDS 232.0-B-4 (October 2021, with Technical Corrigendum 1): [TC Space Data Link Protocol](https://ccsds.org/Pubs/232x0b4e1c1.pdf)) |
| 2.8 | Are component state machines and use-cases described in the SDD? | 🟢 YES @ea3fc9362f00 | D9 pass (external references table: Standard CCSDS 232.0-B-4 (October 2021, with Technical Corrigendum 1): [TC Space Data Link Protocol](https://ccsds.org/Pubs/232x0b4e1c1.pdf)) |
| 2.9 | Are the state machine actions defined? | ⚪ N/A @ea3fc9362f00 | D3: no state machines declared |
| 2.10 | Are component commands, telemetry, events and parameters documented in the SDD (and consistent with the FPP model)? | 🟢 YES @ea3fc9362f00 | D8 pass (5 dictionary item(s) checked) |
| 2.11 | Are component data products documented and consistent with the FPP model? | 🟢 YES @ea3fc9362f00 | D8 pass (5 dictionary item(s) checked) |
| 2.12 | Are all data product containers assigned a default priority? | ⚪ N/A @ea3fc9362f00 | D4: no data product containers declared |
| 2.13 | Does each component port in the FPP model have a known/planned use-case? | 🟢 YES @ea3fc9362f00 | R6 pass (5 port(s) traced against 12 requirement(s); 5 covered by companion/SDD evidence)<br>D10 pass (2 input port(s) checked) |
| 2.14 | Are port directions and types as expected? | 🟢 YES @ea3fc9362f00 | D7 pass (5 port(s) checked) |
| 2.15 | Is the component type as expected (passive, queued or active)? | 🟢 YES @ea3fc9362f00 | D9 pass (external references table: Standard CCSDS 232.0-B-4 (October 2021, with Technical Corrigendum 1): [TC Space Data Link Protocol](https://ccsds.org/Pubs/232x0b4e1c1.pdf)) |
| 2.16 | Are all the component requirements mapped to design description and/or artifacts? | 🟢 YES @ea3fc9362f00 | D5 pass (12 requirement(s) checked) |
| 2.17 | Does the component FPP compile and generate auto-code? | 🟢 YES @ea3fc9362f00 | D6 pass (CI: 1 auto-coded source file(s) generated and built in build-fprime-automatic-native [Framework / build (https://github.com/nasa/fprime/actions/runs/51552733915)]; 1 auto-coded source file(s) generated and built in build-fprime-automatic-native [Ref / build (https://github.com/nasa/fprime/actions/runs/51552737987)]; 1 auto-coded source file(s) generated and built in build-fprime-automatic-native [Framework / build (https://github.com/nasa/fprime/actions/runs/51760778969)] (+11 more)) |

## 3. Implementation

| # | Item | Status | Notes |
|---|------|--------|-------|
| 3.1 | Are all component source dependencies listed in the CMakeLists.txt file for the component? | 🟠 NO @ea3fc9362f00 | I1: CI: dependency 'Svc/Ccsds/Utils' (from #include "Svc/Ccsds/Utils/CRC16.hpp") is not declared in CMakeLists.txt (add it to DEPENDS as Svc_Ccsds_Utils) [Framework / build (https://github.com/nasa/fprime/actions/runs/51552733915)]<br>I1: CI: dependency 'Svc/Ccsds/Utils' (from #include "Svc/Ccsds/Utils/CRC16.hpp") is not declared in CMakeLists.txt (add it to DEPENDS as Svc_Ccsds_Utils) [Framework / build (https://github.com/nasa/fprime/actions/runs/51760778969)]<br>I1: CI: dependency 'Svc/Ccsds/Utils' (from #include "Svc/Ccsds/Utils/CRC16.hpp") is not declared in CMakeLists.txt (add it to DEPENDS as Svc_Ccsds_Utils) [Framework / build (https://github.com/nasa/fprime/actions/runs/51926215917)]<br>I1: CI: dependency 'Svc/Ccsds/Utils' (from #include "Svc/Ccsds/Utils/CRC16.hpp") is not declared in CMakeLists.txt (add it to DEPENDS as Svc_Ccsds_Utils) [Framework / build (https://github.com/nasa/fprime/actions/runs/52086042053)]<br>I1: CI: dependency 'Svc/Ccsds/Utils' (from #include "Svc/Ccsds/Utils/CRC16.hpp") is not declared in CMakeLists.txt (add it to DEPENDS as Svc_Ccsds_Utils) [Framework / build (https://github.com/nasa/fprime/actions/runs/52263821998)]<br>I1: CI: dependency 'Svc/Ccsds/Utils' (from #include "Svc/Ccsds/Utils/CRC16.hpp") is not declared in CMakeLists.txt (add it to DEPENDS as Svc_Ccsds_Utils) [Framework / build (https://github.com/nasa/fprime/actions/runs/52488588180)]<br>... 1 more |
| 3.2 | Does the component compile without warnings for all required targets? | 🟢 YES @ea3fc9362f00 | I2 pass (CI: built with -Werror in build-fprime-automatic-native [Framework / build (https://github.com/nasa/fprime/actions/runs/51552733915)]; built with -Werror in build-fprime-automatic-native [Framework / build (https://github.com/nasa/fprime/actions/runs/51760778969)]; built with -Werror in build-fprime-automatic-native [Framework / build (https://github.com/nasa/fprime/actions/runs/51926215917)] (+4 more)) |
| 3.3 | Are all loops properly terminated/bounded? | 🟢 YES @ea3fc9362f00 | `cpp/fprime/jpl-c/loop-bounds` 0 findings |
| 3.4 | Has gating been provided for any potential cyclic error/status messages (e.g. log messages, events)? | 🟢 YES @ea3fc9362f00 | `cpp/fprime/unthrottled-cyclic-event` 0 findings |
| 3.5 | Do all switch statements have a break after each case and terminate with a default case? | 🟢 YES @ea3fc9362f00 | `cpp/fprime/switch-default` 0 findings<br>`cpp/fprime/switch-case-fallthrough` 0 findings |
| 3.6 | Verify all non-empty case statements that fall through to the following case statement are explicitly commented as such | 🟢 YES @ea3fc9362f00 | `cpp/fprime/switch-case-fallthrough` 0 findings |
| 3.7 | Are all variables locally defined unless global or specific visibility is required? | 🟢 YES @ea3fc9362f00 | `cpp/fprime/global-mutable-variable` 0 findings |
| 3.8 | Are all class members defined appropriately using private, public and protected keywords? | 🟢 YES @ea3fc9362f00 | `cpp/fprime/public-data-member` 0 findings |
| 3.9 | Verify that no floating point expressions are tested for equality/inequality | 🟢 YES @ea3fc9362f00 | `cpp/fprime/float-equality` 0 findings |
| 3.10 | Is the precision of floating point numbers sufficient to ensure accuracy and floating-point equivalence is evaluated with margin (i.e. safe floating-point usage), and is not used in a loop control? | 🟢 YES @ea3fc9362f00 | `cpp/fprime/float-narrowing` 0 findings<br>`cpp/fprime/float-loop-control` 0 findings<br>`cpp/fprime/float-equality` 0 findings |
| 3.11 | Are all variables initialized before use? | 🟢 YES @ea3fc9362f00 | `cpp/fprime/uninitialized-member` 0 findings<br>`cpp/uninitialized-local` 0 findings |
| 3.12 | Are the priorities of all data products produced by the component configurable via command(s) or parameter(s)? | ⚪ N/A @ea3fc9362f00 | I3: no data product containers declared |
| 3.13 | Are all commands acknowledged with success/failure? | 🟢 YES @ea3fc9362f00 | `cpp/fprime/command-response` 0 findings<br>`cpp/fprime/duplicate-command-response` 0 findings |
| 3.14 | Do all validation failure cases for port and command handlers include a return statement to avoid unintended code execution beyond validation failures? | 🟢 YES @ea3fc9362f00 | `cpp/fprime/validation-failure-return` 0 findings |
| 3.15 | Are all internal port interfaces invoked via the auto-coded internal port invoke() function? | 🟢 YES @ea3fc9362f00 | `cpp/fprime/internal-port-invoke` 0 findings |
| 3.16 | All pointer arguments to functions are checked to be not nullptr using FW_ASSERT | 🟢 YES @ea3fc9362f00 | `cpp/fprime/checking-parameter-values` 0 findings |
| 3.17 | Assumptions on software state are validated using FW_ASSERT. | 🟢 YES @ea3fc9362f00 | `cpp/fprime/jpl-c/use-of-assertions-density` 0 findings |
| 3.18 | Assertions shall not be used to validate state that could be dependent on hardware or user input. | 🟢 YES @ea3fc9362f00 | `cpp/fprime/assert-on-untrusted-input` 0 findings |
| 3.19 | Verify all ISR code is free of floating point operations | 🟢 YES @ea3fc9362f00 | `cpp/fprime/no-float-in-isr` 0 findings |
| 3.20 | Has the ISR code been optimized to minimize length/execution time? | 🟢 YES @ea3fc9362f00 | `cpp/fprime/isr-complexity` 0 findings |
| 3.21 | Verify any software state that's expected upon receive of an interrupt is configured prior to enabling/setting conditions that would allow the interrupt to trigger. | ⚪ N/A @d9a99225831d by review | No ISR and no interrupt enable/mask operation in TcDeframer.cpp/.hpp/.fpp (case-insensitive grep for isr, interrupt, irq: 0 hits). |
| 3.22 | Verify there are no blocking operations in ISRs | 🟢 YES @ea3fc9362f00 | `cpp/fprime/no-blocking-in-isr` 0 findings |
| 3.23 | Verify any relevant interrupt enables and interrupts are cleared during initialization and re-enabled selectively as needed. | ⚪ N/A @d9a99225831d by review | No ISR and no interrupt enable/mask operation in TcDeframer.cpp/.hpp/.fpp (case-insensitive grep for isr, interrupt, irq: 0 hits). |
| 3.24 | Are RateGroup schedule calls non-blocking? | 🟢 YES @ea3fc9362f00 | `cpp/fprime/no-blocking-in-sched-handler` 0 findings |
| 3.25 | Verify no synchronous file access is done within a critical region (e.g. SchedIn) | 🟢 YES @ea3fc9362f00 | `cpp/fprime/no-file-access-in-critical` 0 findings |
| 3.26 | Verify that all loops and if/else statements are compound statements (i.e. always use brackets {}) | 🟢 YES @ea3fc9362f00 | `cpp/fprime/compound-statements` 0 findings |
| 3.27 | Verify that all divisions first check for small numbers (including zero) | 🟢 YES @ea3fc9362f00 | `cpp/fprime/division-guard` 0 findings<br>`cpp/fprime/float-division-guard` 0 findings |
| 3.28 | Verify all array accesses are checked to be within array index bounds | 🟢 YES @ea3fc9362f00 | `cpp/fprime/unchecked-array-index` 0 findings<br>`cpp/fprime/checking-parameter-values` 0 findings |
| 3.29 | Verify there are no function declarations within a function. | 🟢 YES @ea3fc9362f00 | `cpp/fprime/no-function-decl-in-function` 0 findings |
| 3.30 | Verify that the three expressions in all for statements only concern flow control | 🟢 YES @ea3fc9362f00 | `cpp/fprime/for-header-flow-control` 0 findings |
| 3.31 | Verify that there are no dependencies on signed integer overflow behavior | 🟢 YES @ea3fc9362f00 | `cpp/fprime/signed-overflow` 0 findings |
| 3.32 | Verify return values are used or voided otherwise. | 🟢 YES @ea3fc9362f00 | `cpp/fprime/jpl-c/checking-return-values` 0 findings |
| 3.33 | Verify units are incorporated into variable name, where applicable | ⚪ N/A @d9a99225831d by review | No member, argument or event argument carries a physical quantity; IDs, CRCs and byte lengths (total_frame_length) only. No telemetry or commands. |
| 3.34 | Verify that all invariant numbers are in enums, static constexpr or #defines. Enums or static constexpr must be used unless #define is only way to specify constant. | 🟢 YES @ea3fc9362f00 | `cpp/fprime/magic-numbers` 0 findings<br>`cpp/fprime/define-constant` 0 findings |
| 3.35 | Verify no use of printf | 🟢 YES @ea3fc9362f00 | `cpp/fprime/no-printf` 0 findings |
| 3.36 | Does the component use platform independent standard data types (e.g. I32, F32 etc.) rather than primitive data types (e.g. int, float etc.)? | 🟢 YES @ea3fc9362f00 | `cpp/fprime/jpl-c/basic-int-types` 0 findings |
| 3.37 | Does the component pass static analysis? | 🟢 YES @ea3fc9362f00 | I4 pass (0 finding(s) in module; threshold medium) |
| 3.38 | Does the implementation address all component requirements and remains consistent with the documented design? | 🟢 YES @d9a99225831d by review |  |

## 4. Unit Testing

| # | Item | Status | Notes |
|---|------|--------|-------|
| 4.1 | Have all test output/results been published? | 🟢 YES @ea3fc9362f00 | U1 pass (CI: 1 test(s) ran; results in the CTest report of the run [Framework / unit-tests (https://github.com/nasa/fprime/actions/runs/51552733915)]; 1 test(s) ran; results in the CTest report of the run [Framework / unit-tests (https://github.com/nasa/fprime/actions/runs/51552733915)]; 1 test(s) ran; results in the CTest report of the run [Framework / unit-tests (https://github.com/nasa/fprime/actions/runs/51760778969)] (+11 more)) |
| 4.2 | Are all component unit test source dependencies listed in the CMakeLists.txt file for the component? | 🟠 NO @ea3fc9362f00 | U3: CI: unit-test dependency 'Svc/Ccsds/Utils' (from #include "Svc/Ccsds/Utils/CRC16.hpp") is not declared in the module's CMake files (add it to UT_DEPENDS/DEPENDS) [Framework / unit-tests (https://github.com/nasa/fprime/actions/runs/51552733915)]<br>U3: CI: unit-test dependency 'Svc/Ccsds/Utils' (from #include "Svc/Ccsds/Utils/CRC16.hpp") is not declared in the module's CMake files (add it to UT_DEPENDS/DEPENDS) [Framework / unit-tests (https://github.com/nasa/fprime/actions/runs/51552733915)]<br>U3: CI: unit-test dependency 'Svc/Ccsds/Utils' (from #include "Svc/Ccsds/Utils/CRC16.hpp") is not declared in the module's CMake files (add it to UT_DEPENDS/DEPENDS) [Framework / unit-tests (https://github.com/nasa/fprime/actions/runs/51760778969)]<br>U3: CI: unit-test dependency 'Svc/Ccsds/Utils' (from #include "Svc/Ccsds/Utils/CRC16.hpp") is not declared in the module's CMake files (add it to UT_DEPENDS/DEPENDS) [Framework / unit-tests (https://github.com/nasa/fprime/actions/runs/51760778969)]<br>U3: CI: unit-test dependency 'Svc/Ccsds/Utils' (from #include "Svc/Ccsds/Utils/CRC16.hpp") is not declared in the module's CMake files (add it to UT_DEPENDS/DEPENDS) [Framework / unit-tests (https://github.com/nasa/fprime/actions/runs/51926215917)]<br>U3: CI: unit-test dependency 'Svc/Ccsds/Utils' (from #include "Svc/Ccsds/Utils/CRC16.hpp") is not declared in the module's CMake files (add it to UT_DEPENDS/DEPENDS) [Framework / unit-tests (https://github.com/nasa/fprime/actions/runs/51926215917)]<br>... 8 more |
| 4.3 | Have input data ranges been tested for boundary conditions? | 🟠 NO @d9a99225831d by review | Frame-length field minimum (TcDeframer.cpp:78, total_frame_length < header+trailer) has no limit and no past test (testInvalidLengthToken TcDeframerTester.cpp:123 only sets length+1; testFrameTooShort :149 stops at cpp:53). Buffer minimum size (TcDeframer.cpp:53): past testFrameTooShort :149-170, limit (8 bytes) only at random in testNominalDeframing :50. Test bodies read: fully. |
| 4.4 | Do the unit tests pass a memory leak check? | 🟢 YES @ea3fc9362f00 | U4 pass (CI: 1 test(s) passed under AddressSanitizer with leak detection [Framework / unit-tests (https://github.com/nasa/fprime/actions/runs/51552733915)]; 1 test(s) passed under AddressSanitizer with leak detection [Framework / unit-tests (https://github.com/nasa/fprime/actions/runs/51760778969)]; 1 test(s) passed under AddressSanitizer with leak detection [Framework / unit-tests (https://github.com/nasa/fprime/actions/runs/51926215917)] (+4 more)) |
| 4.5 | Is there sufficient code coverage? | 🟢 YES @ea3fc9362f00 | U5 pass (CI: line coverage 100.00% (threshold 80.00%) [Coverage Update / coverage-update (https://github.com/nasa/fprime/actions/runs/51552664916)]; line coverage 100.00% (threshold 80.00%) [Coverage Update / coverage-update (https://github.com/nasa/fprime/actions/runs/51760725366)]; line coverage 100.00% (threshold 80.00%) [Coverage Update / coverage-update (https://github.com/nasa/fprime/actions/runs/51926175088)] (+4 more)) |

## 5. Close-Out

| # | Item | Status | Notes |
|---|------|--------|-------|
| 5.1 | Verify no TBDs, TODOs or printfs in the code (no incomplete code). | 🟢 YES @ea3fc9362f00 | `cpp/fprime/incomplete-code` 0 findings<br>`cpp/fprime/no-printf` 0 findings |
| 5.2 | Verify that component can be instantiated, connected, and compiled along with the Topology for all applicable targets. | 🟠 NO @ea3fc9362f00 | C1: CI: deployment yamcs-reference.YamcsDeployment built on Linux [External CI: fprime-community/fprime-yamcs-reference / ci.yml (https://github.com/fprime-community/fprime-yamcs-reference/actions/runs/51760985056)]<br>C1: CI: deployment ZephyrReference-pico2 built on pico2 [External Repo: Zephyr Reference / build (https://github.com/nasa/fprime/actions/runs/52263787207)]<br>C1: CI: deployment ZephyrReference-teensy41 built on teensy41 [External Repo: Zephyr Reference / build (https://github.com/nasa/fprime/actions/runs/52263787207)]<br>C1: CI: deployment yamcs-reference.YamcsDeployment built on Linux [External CI: fprime-community/fprime-yamcs-reference / ci.yml (https://github.com/fprime-community/fprime-yamcs-reference/actions/runs/52718808012)]<br>C1: CI: deployment yamcs-reference.YamcsDeployment built on Linux [External CI: fprime-community/fprime-yamcs-reference / ci.yml (https://github.com/fprime-community/fprime-yamcs-reference/actions/runs/52718808012)]<br>Override dropped: a reviewer had overridden this row to YES at 29eb80340aa4; the component changed since then, so the tool's verdict stands. Override again if it still applies. |
| 5.3 | Verify that the flight deployment with component instantiation/connections runs successfully on a hardware platform. Indicate hardware platform used for checkout in Notes. | 🟢 YES @ea3fc9362f00 | C2 pass (CI: deployment LedBlinker-aarch64-linux run on hardware on aarch64-linux [External Repo: AArch64 Linux LedBlinker / aarch64-integration (https://github.com/nasa/fprime/actions/runs/51552673656)]; deployment LedBlinker-aarch64-linux run on hardware on aarch64-linux [External Repo: AArch64 Linux LedBlinker / aarch64-integration (https://github.com/nasa/fprime/actions/runs/51760731761)]; deployment LedBlinker-aarch64-linux run on hardware on aarch64-linux [External Repo: AArch64 Linux LedBlinker / aarch64-integration (https://github.com/nasa/fprime/actions/runs/51926179485)] (+11 more))<br>Attested by the hardware run checked by C2 (a record, or a CI deployment run on hardware). |
| 5.4 | Update the SDD to accurately reflect the final state of the component. Add any additional design detail, including any known idiosyncrasies. | 🟢 YES @ea3fc9362f00 | D7 pass (5 port(s) checked)<br>D8 pass (5 dictionary item(s) checked)<br>D9 pass (external references table: Standard CCSDS 232.0-B-4 (October 2021, with Technical Corrigendum 1): [TC Space Data Link Protocol](https://ccsds.org/Pubs/232x0b4e1c1.pdf))<br>SDD pass (tier gold) |
| 5.5 | Validate that CI passes. | 🟠 NO @ea3fc9362f00 | C3: check 'cFS Build and Integration Tests' concluded failure: https://github.com/nasa/fprime/actions/runs/52718481068/job/163158245693<br>C3: check 'Orchestrate' concluded failure: https://github.com/nasa/fprime/actions/runs/52718521697/job/163158151833 |
