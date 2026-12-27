# F´ (F Prime) Component Development Checklist

**Component Name:** DpCatalog  
**Component Owner:** _[Owner Name]_  
**Component Contributors:** _[Contributor Names]_  
**Review Date:** 2026-12-15  
**Checklist Version:** 1.2.0

_Pre-filled by fprime-auto-checklist 0.2.16 for `Svc/DpCatalog` at `f4ef61a6a23f`. 🟢 YES 7, 🟠 NO 3, ⚪ N/A 3, 🔵 REVIEW 0, ⚫ UNCHECKED 60._

_This file records reviewer decisions only. Rows a tool decides are filled in by CI every night: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html)._
_Section fingerprints (inputs each section judges): 1=c009c063588f 2=c50c5fc24833 3=551d333fb6b7 4=21ec41a97cc1 5=34b822a078f9_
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
| 1.1 | Do requirements exist in the component SDD that define the component's expected operational behaviors? | 🟢 YES @f01e4e138608 by review |  |
| 1.2 | Do requirements exist in the component SDD that define input data expected to be received and handled by the component? | 🟢 YES @f01e4e138608 by review |  |
| 1.3 | Do requirements exist in the component SDD that define output data expected to be produced by the component? | 🟢 YES @f01e4e138608 by review |  |
| 1.4 | Do requirements exist in the component SDD for all relevant memory usage constraints for the component? | 🟠 NO @f01e4e138608 by review | No requirement bounds the number of catalog entries or directories (DP_MAX_FILES, DP_MAX_DIRECTORIES, DpCatalog.cpp:35, :43) or the allocator memory taken at configure; sdd.md:31-58 has none. Tracked in lestarch-autobot/fprime#511. |
| 1.5 | Do requirements exist in the component SDD for all relevant hardware I/O usage constraints for the component? | ⚪ N/A @f01e4e138608 by review | DpCatalog.fpp:35-72 has no driver or hardware port; storage is reached through the Os file APIs. |
| 1.6 | Do requirements exist in the component SDD for all relevant runtime performance constraints for the component? | 🟠 NO @f01e4e138608 by review | No requirement bounds BUILD_CATALOG time (DpCatalog.fpp:118) or the work per dispatch; sdd.md:31-58 states no timing requirement. Tracked in lestarch-autobot/fprime#511. |
| 1.7 | Does every requirement specify a verification method? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 1.8 | Are there any relevant external interface or functional requirements documented elsewhere such as ICDs/FDDs? If so, please specify in notes. | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |

## 2. Design

| # | Item | Status | Notes |
|---|------|--------|-------|
| 2.1 | Is the high level component functionality documented/described in the SDD? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 2.2 | Is the component block diagram documented in the SDD and consistent with the FPP model? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 2.3 | Is the component port table documented in the SDD and consistent with the FPP model? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 2.4 | Are the component input port behaviors described in the SDD? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 2.5 | Are the component input port handlers defined? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 2.6 | Are the component command handlers defined? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 2.7 | Are the component sequence diagrams documented? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 2.8 | Are component state machines and use-cases described in the SDD? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 2.9 | Are the state machine actions defined? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 2.10 | Are component commands, telemetry, events and parameters documented in the SDD (and consistent with the FPP model)? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 2.11 | Are component data products documented and consistent with the FPP model? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 2.12 | Are all data product containers assigned a default priority? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 2.13 | Does each component port in the FPP model have a known/planned use-case? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 2.14 | Are port directions and types as expected? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 2.15 | Is the component type as expected (passive, queued or active)? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 2.16 | Are all the component requirements mapped to design description and/or artifacts? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 2.17 | Does the component FPP compile and generate auto-code? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |

## 3. Implementation

| # | Item | Status | Notes |
|---|------|--------|-------|
| 3.1 | Are all component source dependencies listed in the CMakeLists.txt file for the component? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.2 | Does the component compile without warnings for all required targets? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.3 | Are all loops properly terminated/bounded? | 🟢 YES @d9a99225831d overridden by reviewer | `cpp/fprime/jpl-c/loop-bounds` Svc/DpCatalog/DpCatalog.cpp:1448 This loop does not have a fixed bound.<br>`cpp/fprime/jpl-c/loop-bounds` Svc/DpCatalog/DpCatalog.cpp:1461 This loop does not have a fixed bound.<br>Reviewed: the loops at DpCatalog.cpp:1448 and :1461 iterate Fw::RedBlackTreeSet<DpStateEntry, DP_MAX_FILES> from begin() to end() with ++iter only; the walk is bounded by the fixed capacity DP_MAX_FILES. The tool does not accept iterator loops. |
| 3.4 | Has gating been provided for any potential cyclic error/status messages (e.g. log messages, events)? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.5 | Do all switch statements have a break after each case and terminate with a default case? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.6 | Verify all non-empty case statements that fall through to the following case statement are explicitly commented as such | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.7 | Are all variables locally defined unless global or specific visibility is required? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.8 | Are all class members defined appropriately using private, public and protected keywords? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.9 | Verify that no floating point expressions are tested for equality/inequality | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.10 | Is the precision of floating point numbers sufficient to ensure accuracy and floating-point equivalence is evaluated with margin (i.e. safe floating-point usage), and is not used in a loop control? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.11 | Are all variables initialized before use? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.12 | Are the priorities of all data products produced by the component configurable via command(s) or parameter(s)? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.13 | Are all commands acknowledged with success/failure? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.14 | Do all validation failure cases for port and command handlers include a return statement to avoid unintended code execution beyond validation failures? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.15 | Are all internal port interfaces invoked via the auto-coded internal port invoke() function? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.16 | All pointer arguments to functions are checked to be not nullptr using FW_ASSERT | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.17 | Assumptions on software state are validated using FW_ASSERT. | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.18 | Assertions shall not be used to validate state that could be dependent on hardware or user input. | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.19 | Verify all ISR code is free of floating point operations | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.20 | Has the ISR code been optimized to minimize length/execution time? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.21 | Verify any software state that's expected upon receive of an interrupt is configured prior to enabling/setting conditions that would allow the interrupt to trigger. | ⚪ N/A @d9a99225831d by review | No ISR or interrupt handler in the component .cpp/.hpp (grep for isr, interrupt, irq, intLock, sigaction is empty on this branch); handlers run on port or task context. |
| 3.22 | Verify there are no blocking operations in ISRs | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.23 | Verify any relevant interrupt enables and interrupts are cleared during initialization and re-enabled selectively as needed. | ⚪ N/A @d9a99225831d by review | No interrupt enable, mask or clear operation in the component .cpp/.hpp (grep for isr, interrupt, irq, intLock is empty on this branch). |
| 3.24 | Are RateGroup schedule calls non-blocking? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.25 | Verify no synchronous file access is done within a critical region (e.g. SchedIn) | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.26 | Verify that all loops and if/else statements are compound statements (i.e. always use brackets {}) | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.27 | Verify that all divisions first check for small numbers (including zero) | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.28 | Verify all array accesses are checked to be within array index bounds | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.29 | Verify there are no function declarations within a function. | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.30 | Verify that the three expressions in all for statements only concern flow control | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.31 | Verify that there are no dependencies on signed integer overflow behavior | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.32 | Verify return values are used or voided otherwise. | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.33 | Verify units are incorporated into variable name, where applicable | 🟢 YES @d9a99225831d by review |  |
| 3.34 | Verify that all invariant numbers are in enums, static constexpr or #defines. Enums or static constexpr must be used unless #define is only way to specify constant. | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.35 | Verify no use of printf | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.36 | Does the component use platform independent standard data types (e.g. I32, F32 etc.) rather than primitive data types (e.g. int, float etc.)? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 3.37 | Does the component pass static analysis? | 🟢 YES @d9a99225831d overridden by reviewer | I4: Svc/DpCatalog/DpCatalog.cpp:1448: [medium] cpp/fprime/jpl-c/loop-bounds: This loop does not have a fixed bound.<br>I4: Svc/DpCatalog/DpCatalog.cpp:1461: [medium] cpp/fprime/jpl-c/loop-bounds: This loop does not have a fixed bound.<br>Reviewed: the only findings are the 3.3 loop reports at DpCatalog.cpp:1448 and :1461, iterator walks of a container of fixed capacity DP_MAX_FILES. |
| 3.38 | Does the implementation address all component requirements and remains consistent with the documented design? | 🟢 YES @f4ef61a6a23f by review |  |

## 4. Unit Testing

| # | Item | Status | Notes |
|---|------|--------|-------|
| 4.1 | Have all test output/results been published? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 4.2 | Are all component unit test source dependencies listed in the CMakeLists.txt file for the component? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 4.3 | Have input data ranges been tested for boundary conditions? | 🟠 NO @f4ef61a6a23f by review | File size >= MIN_PACKET_SIZE (DpCatalog.cpp:591): past (header-only file) at DpCatalogTester.cpp:1224-1260 but a file of exactly MIN_PACKET_SIZE (dataSize 0) only via random pick (:726). Covered: numDirs :35 (:1179,:1201), DP_MAX_FILES (:1308-1332,:1508-1533), path length :578 (:4291), priority range :1041 (:1894-1927), state dir :203 (:2783). Old throttle gap out of scope. Tests read: partial. |
| 4.4 | Do the unit tests pass a memory leak check? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 4.5 | Is there sufficient code coverage? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |

## 5. Close-Out

| # | Item | Status | Notes |
|---|------|--------|-------|
| 5.1 | Verify no TBDs, TODOs or printfs in the code (no incomplete code). | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 5.2 | Verify that component can be instantiated, connected, and compiled along with the Topology for all applicable targets. | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html).<br>Override dropped: a reviewer had overridden this row to YES at 29eb80340aa4; the component changed since then, so the tool's verdict stands. Override again if it still applies. |
| 5.3 | Verify that the flight deployment with component instantiation/connections runs successfully on a hardware platform. Indicate hardware platform used for checkout in Notes. | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 5.4 | Update the SDD to accurately reflect the final state of the component. Add any additional design detail, including any known idiosyncrasies. | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |
| 5.5 | Validate that CI passes. | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/DpCatalog/checks/index.html). |

## Hand-off

Review queue for the **closeout** stage (3 row(s)); record each with `fprime-auto-checklist decide`:

- **3.17** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **4.1** (read the tool's finding; override only if it is wrong) — ⚫ UNCHECKED
- **5.5** (read the tool's finding; override only if it is wrong) — ⚫ UNCHECKED
