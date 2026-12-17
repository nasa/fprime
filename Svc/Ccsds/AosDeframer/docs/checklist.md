# F´ (F Prime) Component Development Checklist

**Component Name:** AosDeframer  
**Component Owner:** _[Owner Name]_  
**Component Contributors:** _[Contributor Names]_  
**Review Date:** 2026-12-15  
**Checklist Version:** 1.2.0

_Pre-filled by fprime-auto-checklist 0.2.16 for `Svc/Ccsds/AosDeframer` at `f4ef61a6a23f`. 🟢 YES 4, 🟠 NO 1, ⚪ N/A 6, 🔵 REVIEW 0, ⚫ UNCHECKED 62._

_This file records reviewer decisions only. Rows a tool decides are filled in by CI every night: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html)._
_Section fingerprints (inputs each section judges): 1=e44d9d2a8703 2=4ab173e317ab 3=2235639174c7 4=43b7aa09e56c 5=acc885201fc6_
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
| 1.4 | Do requirements exist in the component SDD for all relevant memory usage constraints for the component? | ⚪ N/A @f4ef61a6a23f by review | Memory-usage requirements are not required for this core F Prime component (owner ruling); RAM-heavy components are tracked in lestarch-autobot/fprime#511. SVC-CCSDS-AOS-DEFRAMER-009/-013 name the allocate port but bound no size. |
| 1.5 | Do requirements exist in the component SDD for all relevant hardware I/O usage constraints for the component? | ⚪ N/A @f4ef61a6a23f by review | No hardware port or driver in the FPP model (AosDeframer.fpp imports Deframer and Svc.BufferAllocation, plus Ccsds.ErrorNotify); no Drv port type is used. |
| 1.6 | Do requirements exist in the component SDD for all relevant runtime performance constraints for the component? | ⚪ N/A @f4ef61a6a23f by review | Runtime-performance requirements are not required for this core F Prime component (owner ruling); timing-heavy components are tracked in lestarch-autobot/fprime#511. SVC-CCSDS-AOS-DEFRAMER-001..020 state no timing requirement. |
| 1.7 | Does every requirement specify a verification method? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 1.8 | Are there any relevant external interface or functional requirements documented elsewhere such as ICDs/FDDs? If so, please specify in notes. | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |

## 2. Design

| # | Item | Status | Notes |
|---|------|--------|-------|
| 2.1 | Is the high level component functionality documented/described in the SDD? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 2.2 | Is the component block diagram documented in the SDD and consistent with the FPP model? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 2.3 | Is the component port table documented in the SDD and consistent with the FPP model? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 2.4 | Are the component input port behaviors described in the SDD? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 2.5 | Are the component input port handlers defined? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 2.6 | Are the component command handlers defined? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 2.7 | Are the component sequence diagrams documented? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 2.8 | Are component state machines and use-cases described in the SDD? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 2.9 | Are the state machine actions defined? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 2.10 | Are component commands, telemetry, events and parameters documented in the SDD (and consistent with the FPP model)? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 2.11 | Are component data products documented and consistent with the FPP model? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 2.12 | Are all data product containers assigned a default priority? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 2.13 | Does each component port in the FPP model have a known/planned use-case? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 2.14 | Are port directions and types as expected? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 2.15 | Is the component type as expected (passive, queued or active)? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 2.16 | Are all the component requirements mapped to design description and/or artifacts? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 2.17 | Does the component FPP compile and generate auto-code? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |

## 3. Implementation

| # | Item | Status | Notes |
|---|------|--------|-------|
| 3.1 | Are all component source dependencies listed in the CMakeLists.txt file for the component? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.2 | Does the component compile without warnings for all required targets? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.3 | Are all loops properly terminated/bounded? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.4 | Has gating been provided for any potential cyclic error/status messages (e.g. log messages, events)? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.5 | Do all switch statements have a break after each case and terminate with a default case? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.6 | Verify all non-empty case statements that fall through to the following case statement are explicitly commented as such | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.7 | Are all variables locally defined unless global or specific visibility is required? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.8 | Are all class members defined appropriately using private, public and protected keywords? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.9 | Verify that no floating point expressions are tested for equality/inequality | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.10 | Is the precision of floating point numbers sufficient to ensure accuracy and floating-point equivalence is evaluated with margin (i.e. safe floating-point usage), and is not used in a loop control? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.11 | Are all variables initialized before use? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.12 | Are the priorities of all data products produced by the component configurable via command(s) or parameter(s)? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.13 | Are all commands acknowledged with success/failure? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.14 | Do all validation failure cases for port and command handlers include a return statement to avoid unintended code execution beyond validation failures? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.15 | Are all internal port interfaces invoked via the auto-coded internal port invoke() function? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.16 | All pointer arguments to functions are checked to be not nullptr using FW_ASSERT | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.17 | Assumptions on software state are validated using FW_ASSERT. | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.18 | Assertions shall not be used to validate state that could be dependent on hardware or user input. | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.19 | Verify all ISR code is free of floating point operations | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.20 | Has the ISR code been optimized to minimize length/execution time? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.21 | Verify any software state that's expected upon receive of an interrupt is configured prior to enabling/setting conditions that would allow the interrupt to trigger. | ⚪ N/A @f4ef61a6a23f by review | No ISR-named function and no interrupt enable or mask operation in the component .cpp/.hpp/.fpp sources (case-insensitive grep for isr, interrupt, irq on this branch returned nothing). |
| 3.22 | Verify there are no blocking operations in ISRs | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.23 | Verify any relevant interrupt enables and interrupts are cleared during initialization and re-enabled selectively as needed. | ⚪ N/A @f4ef61a6a23f by review | No ISR-named function and no interrupt enable or mask operation in the component .cpp/.hpp/.fpp sources (case-insensitive grep for isr, interrupt, irq on this branch returned nothing). |
| 3.24 | Are RateGroup schedule calls non-blocking? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.25 | Verify no synchronous file access is done within a critical region (e.g. SchedIn) | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.26 | Verify that all loops and if/else statements are compound statements (i.e. always use brackets {}) | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.27 | Verify that all divisions first check for small numbers (including zero) | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.28 | Verify all array accesses are checked to be within array index bounds | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.29 | Verify there are no function declarations within a function. | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.30 | Verify that the three expressions in all for statements only concern flow control | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.31 | Verify that there are no dependencies on signed integer overflow behavior | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.32 | Verify return values are used or voided otherwise. | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.33 | Verify units are incorporated into variable name, where applicable | ⚪ N/A @f4ef61a6a23f by review | No physical quantity: only byte sizes, offsets and counts (m_fixedFrameSize, dataZoneSize, bytesReceived, vcFrameCount; AosDeframer.cpp:98-103, 226-245). |
| 3.34 | Verify that all invariant numbers are in enums, static constexpr or #defines. Enums or static constexpr must be used unless #define is only way to specify constant. | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.35 | Verify no use of printf | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.36 | Does the component use platform independent standard data types (e.g. I32, F32 etc.) rather than primitive data types (e.g. int, float etc.)? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.37 | Does the component pass static analysis? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 3.38 | Does the implementation address all component requirements and remains consistent with the documented design? | 🟢 YES @f4ef61a6a23f by review |  |

## 4. Unit Testing

| # | Item | Status | Notes |
|---|------|--------|-------|
| 4.1 | Have all test output/results been published? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 4.2 | Are all component unit test source dependencies listed in the CMakeLists.txt file for the component? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 4.3 | Have input data ranges been tested for boundary conditions? | 🟠 NO @f4ef61a6a23f by review | Short frame (testInvalidFrameLength, test/ut/AosDeframerTester.cpp:140-143) and FHP past data zone (testUntrustedFhp, :1082-1094) are tested; untested: configure() limits fixedFrameSize <= AosMaxFrameFixedSize and > minSize, spacecraftId 10 bits, vcId 6 bits, pvnMask (AosDeframer.cpp:44-61) - no test calls configure with a past-limit value (no death test in test/ut). Test bodies partially read (1204-line tester scanned for configure/boundary cases). |
| 4.4 | Do the unit tests pass a memory leak check? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 4.5 | Is there sufficient code coverage? | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |

## 5. Close-Out

| # | Item | Status | Notes |
|---|------|--------|-------|
| 5.1 | Verify no TBDs, TODOs or printfs in the code (no incomplete code). | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 5.2 | Verify that component can be instantiated, connected, and compiled along with the Topology for all applicable targets. | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 5.3 | Verify that the flight deployment with component instantiation/connections runs successfully on a hardware platform. Indicate hardware platform used for checkout in Notes. | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 5.4 | Update the SDD to accurately reflect the final state of the component. Add any additional design detail, including any known idiosyncrasies. | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |
| 5.5 | Validate that CI passes. | ⚫ UNCHECKED @f4ef61a6a23f | Decided by CI: see the [published checklist](https://nasa.github.io/fprime/Svc/Ccsds/AosDeframer/checks/index.html). |

## Hand-off

Review queue for the **closeout** stage (4 row(s)); record each with `fprime-auto-checklist decide`:

- **4.1** (read the tool's finding; override only if it is wrong) — ⚫ UNCHECKED
- **5.2** (read the tool's finding; override only if it is wrong) — 🟠 NO
- **5.3** (read the tool's finding; override only if it is wrong [HW-RUN]) — 🟠 NO
- **5.5** (read the tool's finding; override only if it is wrong) — ⚫ UNCHECKED
