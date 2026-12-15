# F´ (F Prime) Component Development Checklist

**Component Name:** DpWriter  
**Component Owner:** _[Owner Name]_  
**Component Contributors:** _[Contributor Names]_  
**Review Date:** 2026-12-15  
**Checklist Version:** 1.2.0

_Pre-filled by fprime-auto-checklist 0.2.16 for `Svc/DpWriter` at `f4ef61a6a23f`. 🟢 YES 62, 🟠 NO 3, ⚪ N/A 6, 🔵 REVIEW 0, ⚫ UNCHECKED 2._
_Section fingerprints (inputs each section judges): 1=b67ba7f40e18 2=cf030d330548 3=755bdf016730 4=2e59d9c42ed8 5=aaa1449b4ee2_
_Stage: **closeout** (close-out); sections due: 1, 2, 3, 4, 5_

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

_clang-tidy: 45 rules run; 0 finding(s) in autocoded files were set aside (autocoder, not component)._

## 1. Requirements

| # | Item | Status | Notes |
|---|------|--------|-------|
| 1.1 | Do requirements exist in the component SDD that define the component's expected operational behaviors? | 🟢 YES @f4ef61a6a23f by review |  |
| 1.2 | Do requirements exist in the component SDD that define input data expected to be received and handled by the component? | 🟢 YES @f4ef61a6a23f by review |  |
| 1.3 | Do requirements exist in the component SDD that define output data expected to be produced by the component? | 🟢 YES @f4ef61a6a23f by review |  |
| 1.4 | Do requirements exist in the component SDD for all relevant memory usage constraints for the component? | 🟠 NO @f4ef61a6a23f by review | No requirement bounds the largest container accepted, the file-name length or the queue depth (queue sizing is prose only, sdd.md section 3.4). Tracked in lestarch-autobot/fprime#511. |
| 1.5 | Do requirements exist in the component SDD for all relevant hardware I/O usage constraints for the component? | ⚪ N/A @f4ef61a6a23f by review | DpWriter.fpp has no driver or hardware port; disk is reached through Os::File. |
| 1.6 | Do requirements exist in the component SDD for all relevant runtime performance constraints for the component? | 🟠 NO @f4ef61a6a23f by review | No requirement bounds file-write or processing time per container; sdd.md section 2 (SVC-DPWRITER-001..011) states no timing requirement. Tracked in lestarch-autobot/fprime#511. |
| 1.7 | Does every requirement specify a verification method? | 🟢 YES @f4ef61a6a23f | R8 pass (11 requirement(s) checked) |
| 1.8 | Are there any relevant external interface or functional requirements documented elsewhere such as ICDs/FDDs? If so, please specify in notes. | 🟢 YES @f4ef61a6a23f | D9 pass (external references table: None (declared)) |

## 2. Design

| # | Item | Status | Notes |
|---|------|--------|-------|
| 2.1 | Is the high level component functionality documented/described in the SDD? | 🟢 YES @f4ef61a6a23f | SDD pass (tier gold) |
| 2.2 | Is the component block diagram documented in the SDD and consistent with the FPP model? | 🟢 YES @f4ef61a6a23f | D9 pass (external references table: None (declared)) |
| 2.3 | Is the component port table documented in the SDD and consistent with the FPP model? | 🟢 YES @f4ef61a6a23f | D7 pass (5 port(s) checked) |
| 2.4 | Are the component input port behaviors described in the SDD? | 🟢 YES @f4ef61a6a23f | D10 pass (2 input port(s) checked) |
| 2.5 | Are the component input port handlers defined? | 🟢 YES @f4ef61a6a23f | D1 pass (2 input port(s) checked) |
| 2.6 | Are the component command handlers defined? | 🟢 YES @f4ef61a6a23f | D2 pass (5 command(s) checked) |
| 2.7 | Are the component sequence diagrams documented? | 🟢 YES @f4ef61a6a23f | D9 pass (external references table: None (declared)) |
| 2.8 | Are component state machines and use-cases described in the SDD? | 🟢 YES @f4ef61a6a23f | D9 pass (external references table: None (declared)) |
| 2.9 | Are the state machine actions defined? | ⚪ N/A @f4ef61a6a23f | D3: no state machines declared |
| 2.10 | Are component commands, telemetry, events and parameters documented in the SDD (and consistent with the FPP model)? | 🟢 YES @f4ef61a6a23f | D8 pass (24 dictionary item(s) checked) |
| 2.11 | Are component data products documented and consistent with the FPP model? | 🟢 YES @f4ef61a6a23f | D8 pass (24 dictionary item(s) checked) |
| 2.12 | Are all data product containers assigned a default priority? | ⚪ N/A @f4ef61a6a23f | D4: no data product containers declared |
| 2.13 | Does each component port in the FPP model have a known/planned use-case? | 🟢 YES @f4ef61a6a23f | R6 pass (5 port(s) traced against 11 requirement(s); 5 covered by companion/SDD evidence)<br>D10 pass (2 input port(s) checked) |
| 2.14 | Are port directions and types as expected? | 🟢 YES @f4ef61a6a23f | D7 pass (5 port(s) checked) |
| 2.15 | Is the component type as expected (passive, queued or active)? | 🟢 YES @f4ef61a6a23f | D9 pass (external references table: None (declared)) |
| 2.16 | Are all the component requirements mapped to design description and/or artifacts? | 🟢 YES @f4ef61a6a23f | D5 pass (11 requirement(s) checked) |
| 2.17 | Does the component FPP compile and generate auto-code? | 🟢 YES @f4ef61a6a23f | D6 pass (1 FPP file(s) checked) |

## 3. Implementation

| # | Item | Status | Notes |
|---|------|--------|-------|
| 3.1 | Are all component source dependencies listed in the CMakeLists.txt file for the component? | 🟢 YES @f4ef61a6a23f | I1 pass (1 dependency module(s) checked; 4 provided by FPP/implicit framework dependencies) |
| 3.2 | Does the component compile without warnings for all required targets? | 🟢 YES @f4ef61a6a23f | I2 pass (1 target(s) built) |
| 3.3 | Are all loops properly terminated/bounded? | 🟢 YES @f4ef61a6a23f | `cpp/fprime/jpl-c/loop-bounds` 0 findings |
| 3.4 | Has gating been provided for any potential cyclic error/status messages (e.g. log messages, events)? | 🟢 YES @f4ef61a6a23f | `cpp/fprime/unthrottled-cyclic-event` 0 findings |
| 3.5 | Do all switch statements have a break after each case and terminate with a default case? | 🟢 YES @f4ef61a6a23f | `cpp/fprime/switch-default` 0 findings<br>`cpp/fprime/switch-case-fallthrough` 0 findings |
| 3.6 | Verify all non-empty case statements that fall through to the following case statement are explicitly commented as such | 🟢 YES @f4ef61a6a23f | `cpp/fprime/switch-case-fallthrough` 0 findings |
| 3.7 | Are all variables locally defined unless global or specific visibility is required? | 🟢 YES @f4ef61a6a23f | `cpp/fprime/global-mutable-variable` 0 findings |
| 3.8 | Are all class members defined appropriately using private, public and protected keywords? | 🟢 YES @f4ef61a6a23f | `cpp/fprime/public-data-member` 0 findings |
| 3.9 | Verify that no floating point expressions are tested for equality/inequality | 🟢 YES @f4ef61a6a23f | `cpp/fprime/float-equality` 0 findings |
| 3.10 | Is the precision of floating point numbers sufficient to ensure accuracy and floating-point equivalence is evaluated with margin (i.e. safe floating-point usage), and is not used in a loop control? | 🟢 YES @f4ef61a6a23f | `cpp/fprime/float-narrowing` 0 findings<br>`cpp/fprime/float-loop-control` 0 findings<br>`cpp/fprime/float-equality` 0 findings |
| 3.11 | Are all variables initialized before use? | 🟢 YES @f4ef61a6a23f | `cpp/fprime/uninitialized-member` 0 findings<br>`cpp/uninitialized-local` 0 findings |
| 3.12 | Are the priorities of all data products produced by the component configurable via command(s) or parameter(s)? | ⚪ N/A @f4ef61a6a23f | I3: no data product containers declared |
| 3.13 | Are all commands acknowledged with success/failure? | 🟢 YES @f4ef61a6a23f | `cpp/fprime/command-response` 0 findings |
| 3.14 | Do all validation failure cases for port and command handlers include a return statement to avoid unintended code execution beyond validation failures? | 🟢 YES @f4ef61a6a23f | `cpp/fprime/validation-failure-return` 0 findings |
| 3.15 | Are all internal port interfaces invoked via the auto-coded internal port invoke() function? | 🟢 YES @f4ef61a6a23f | `cpp/fprime/internal-port-invoke` 0 findings |
| 3.16 | All pointer arguments to functions are checked to be not nullptr using FW_ASSERT | 🟢 YES @f4ef61a6a23f | `cpp/fprime/checking-parameter-values` 0 findings |
| 3.17 | Assumptions on software state are validated using FW_ASSERT. | 🟢 YES @f4ef61a6a23f | `cpp/fprime/jpl-c/use-of-assertions-density` 0 findings |
| 3.18 | Assertions shall not be used to validate state that could be dependent on hardware or user input. | 🟢 YES @f4ef61a6a23f | `cpp/fprime/assert-on-untrusted-input` 0 findings |
| 3.19 | Verify all ISR code is free of floating point operations | 🟢 YES @f4ef61a6a23f | `cpp/fprime/no-float-in-isr` 0 findings |
| 3.20 | Has the ISR code been optimized to minimize length/execution time? | 🟢 YES @f4ef61a6a23f | `cpp/fprime/isr-complexity` 0 findings |
| 3.21 | Verify any software state that's expected upon receive of an interrupt is configured prior to enabling/setting conditions that would allow the interrupt to trigger. | ⚪ N/A @f4ef61a6a23f by review | No ISR or interrupt handler in the component .cpp/.hpp (grep for isr, interrupt, irq, intLock, sigaction is empty on this branch); handlers run on port or task context. |
| 3.22 | Verify there are no blocking operations in ISRs | 🟢 YES @f4ef61a6a23f | `cpp/fprime/no-blocking-in-isr` 0 findings |
| 3.23 | Verify any relevant interrupt enables and interrupts are cleared during initialization and re-enabled selectively as needed. | ⚪ N/A @f4ef61a6a23f by review | No interrupt enable, mask or clear operation in the component .cpp/.hpp (grep for isr, interrupt, irq, intLock is empty on this branch). |
| 3.24 | Are RateGroup schedule calls non-blocking? | 🟢 YES @f4ef61a6a23f | `cpp/fprime/no-blocking-in-sched-handler` 0 findings |
| 3.25 | Verify no synchronous file access is done within a critical region (e.g. SchedIn) | 🟢 YES @f4ef61a6a23f | `cpp/fprime/no-file-access-in-critical` 0 findings |
| 3.26 | Verify that all loops and if/else statements are compound statements (i.e. always use brackets {}) | 🟢 YES @f4ef61a6a23f | `cpp/fprime/compound-statements` 0 findings |
| 3.27 | Verify that all divisions first check for small numbers (including zero) | 🟢 YES @f4ef61a6a23f | `cpp/fprime/division-guard` 0 findings<br>`cpp/fprime/float-division-guard` 0 findings |
| 3.28 | Verify all array accesses are checked to be within array index bounds | 🟢 YES @f4ef61a6a23f | `cpp/fprime/unchecked-array-index` 0 findings<br>`cpp/fprime/checking-parameter-values` 0 findings |
| 3.29 | Verify there are no function declarations within a function. | 🟢 YES @f4ef61a6a23f | `cpp/fprime/no-function-decl-in-function` 0 findings |
| 3.30 | Verify that the three expressions in all for statements only concern flow control | 🟢 YES @f4ef61a6a23f | `cpp/fprime/for-header-flow-control` 0 findings |
| 3.31 | Verify that there are no dependencies on signed integer overflow behavior | 🟢 YES @f4ef61a6a23f | `cpp/fprime/signed-overflow` 0 findings |
| 3.32 | Verify return values are used or voided otherwise. | 🟢 YES @f4ef61a6a23f | `cpp/fprime/jpl-c/checking-return-values` 0 findings |
| 3.33 | Verify units are incorporated into variable name, where applicable | 🟢 YES @f4ef61a6a23f by review |  |
| 3.34 | Verify that all invariant numbers are in enums, static constexpr or #defines. Enums or static constexpr must be used unless #define is only way to specify constant. | 🟢 YES @f4ef61a6a23f | `cpp/fprime/magic-numbers` 0 findings<br>`cpp/fprime/define-constant` 0 findings |
| 3.35 | Verify no use of printf | 🟢 YES @f4ef61a6a23f | `cpp/fprime/no-printf` 0 findings |
| 3.36 | Does the component use platform independent standard data types (e.g. I32, F32 etc.) rather than primitive data types (e.g. int, float etc.)? | 🟢 YES @f4ef61a6a23f | `cpp/fprime/jpl-c/basic-int-types` 0 findings |
| 3.37 | Does the component pass static analysis? | 🟢 YES @f4ef61a6a23f | I4 pass (0 finding(s) in module; threshold medium) |
| 3.38 | Does the implementation address all component requirements and remains consistent with the documented design? | 🟢 YES @f4ef61a6a23f by review |  |

## 4. Unit Testing

| # | Item | Status | Notes |
|---|------|--------|-------|
| 4.1 | Have all test output/results been published? | ⚫ UNCHECKED @f4ef61a6a23f | U1 not run: not done yet: no published unit-test artifacts given (--artifacts-dir) |
| 4.2 | Are all component unit test source dependencies listed in the CMakeLists.txt file for the component? | 🟢 YES @f4ef61a6a23f | U3 pass (4 dependency module(s) checked) |
| 4.3 | Have input data ranges been tested for boundary conditions? | 🟠 NO @f4ef61a6a23f by review | bufferSize >= MIN_PACKET_SIZE (DpWriter.cpp:46): past guaranteed (Rules/BufferSendIn.cpp, all picks < min) but the exact limit only by random dataSize pick (AbstractState.hpp). Packet-size bound :72 past is guaranteed. Override mask within the configured ports (DpWriter.cpp:203): past guaranteed (ProcOverride MaskInvalid sets a bit at or above DpWriterNumProcPorts, Rules/ProcOverride.cpp:111-134) but the full configured mask only by random pick (:98-99). Throttle gaps out of scope. Tests read: partial. |
| 4.4 | Do the unit tests pass a memory leak check? | 🟢 YES @f4ef61a6a23f | U4 pass (1 unit test executable(s) rebuilt and run directly, clean under LeakSanitizer: Svc_DpWriter_ut_exe) |
| 4.5 | Is there sufficient code coverage? | 🟢 YES @f4ef61a6a23f | U5 pass (line coverage 98.28% (threshold 80.00%)) |

## 5. Close-Out

| # | Item | Status | Notes |
|---|------|--------|-------|
| 5.1 | Verify no TBDs, TODOs or printfs in the code (no incomplete code). | 🟢 YES @f4ef61a6a23f | `cpp/fprime/incomplete-code` 0 findings<br>`cpp/fprime/no-printf` 0 findings |
| 5.2 | Verify that component can be instantiated, connected, and compiled along with the Topology for all applicable targets. | 🟢 YES @f4ef61a6a23f | C1 pass (instance DataProducts.dpWriter through DataProducts.Subtopology in deployment Ref, built by nasa/fprime workflow ref.yml (+4 more); not built by this run)<br>Override dropped: a reviewer had overridden this row to YES at 8b0bab515a37; the component changed since then, so the tool's verdict stands. Override again if it still applies. |
| 5.3 | Verify that the flight deployment with component instantiation/connections runs successfully on a hardware platform. Indicate hardware platform used for checkout in Notes. | 🟢 YES @f4ef61a6a23f | C2 pass (instance DataProducts.dpWriter through DataProducts.Subtopology in deployment LedBlinker of fprime-community/fprime-workshop-led-blinker, built by nasa/fprime workflow ext-aarch64-linux-led-blinker.yml, ext-raspberry-led-blinker.yml and run on hardware (aarch64 Linux and Raspberry Pi))<br>Attested by the hardware run checked by C2 (a record, or a CI deployment run on hardware). |
| 5.4 | Update the SDD to accurately reflect the final state of the component. Add any additional design detail, including any known idiosyncrasies. | 🟢 YES @f4ef61a6a23f | D7 pass (5 port(s) checked)<br>D8 pass (24 dictionary item(s) checked)<br>D9 pass (external references table: None (declared))<br>SDD pass (tier gold) |
| 5.5 | Validate that CI passes. | ⚫ UNCHECKED @f4ef61a6a23f | C3 not run: not done yet: CI status not consulted (needs the repository, the commit and GITHUB_TOKEN) |

## Hand-off

Review queue for the **closeout** stage (2 row(s)); record each with `fprime-auto-checklist decide`:

- **4.1** (read the tool's finding; override only if it is wrong) — ⚫ UNCHECKED
- **5.5** (read the tool's finding; override only if it is wrong) — ⚫ UNCHECKED
