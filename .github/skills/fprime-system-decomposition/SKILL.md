---
name: fprime-system-decomposition
description: >-
  Decompose an F Prime project ask and its system requirements into the
  elements a deployment needs — components, subtopologies, component sets
  and whole-system properties — with a topology sketch and a
  requirement-to-element allocation table, written into the system SDD
  (SSDD). Use at the start of a project campaign, before any component
  exists, and whenever a system requirement changes. Keywords: F Prime,
  system design, SSDD, decomposition, allocation, topology sketch,
  subtopology, system requirement, project campaign.
---

# Skill: F Prime system decomposition

Turns the human's ask and the approved system requirements into the
architecture section of the SSDD: what elements the deployment is made
of and which element answers each requirement. It names *functions*
(command dispatch, UART link, FRAM manager), not repositories; the
inheritor (`fprime-system-allocation`) decides what is inherited and what
is new. Reviewed by `system-decomposition-review.agent.md` under
`_shared/phase-review-loop.md`.

## 1. Inputs

- The ask (the "Request + goals" of the project campaign). It is an input
  to this work, not SSDD content: the SSDD does not quote it.
- The approved system requirements table: `REQ-<System>-NNN` rows in the
  `fprime-component-requirements` Step 2 form, reviewed by
  `requirements-review.agent.md`. Decomposition does not edit it; a
  requirement the decomposition cannot place reopens requirements.
- Bench facts the human supplied: target platform, devices, links, ground
  system (contract §0 "complete testbed"). They are inputs to the design
  and content of the test plan, not SSDD content (§5 SD-2, SD-3).
- The F Prime catalog read-only: `Svc/`, `Drv/`, `Svc/Subtopologies/`
  (`Svc/Subtopologies/*/docs/sdd.md`), the project's libraries.

## 2. Allocation kinds

A system requirement rarely maps to one component. Every requirement
gets exactly one *kind*; the kind fixes where it is verified.

| Kind | Meaning | Verified by |
|---|---|---|
| `component` | One component's observable behaviour satisfies it | The component campaign's tests (its SDD `## Requirements` carries a child `REQ-<Component>-NNN` that traces to this id) |
| `subtopology` | A standard or project subtopology satisfies it as wired (e.g. `CdhCore`, `ComCcsds`, `DataProducts`, `FileHandling`) | A system test on the subtopology's observables; component-level evidence is inherited |
| `set` | Two or more components must cooperate (a data path, a command → action → telemetry chain) | A system test spanning the set; each member's child requirement traces here |
| `system` | A property of the whole deployment (boot time, memory ceiling, rate-group margin, downlink budget, fault response of the whole) | A system test only; never a component |

A requirement that needs more than one kind is two requirements
(requirements reopen, never silent split here).

## 3. Procedure

1. **Quote the ask and list its elements** before reading the
   requirements (the same anti-anchoring rule as `requirements-review`
   RS-1); then list every requirement id. Both lists are the breadth check
   the reviewer reruns.
2. **Name the elements.** From the requirements, the bench facts and the
   catalog derive the element list: every subtopology the deployment uses,
   every component outside those subtopologies, a driver for every device
   and external link. One row each in the single `### Elements` table
   (§5 SD-1): `element | kind (component / subtopology / process) | class | function (≤ 20 words) | instances | origin | SDD | grade | upstream checklist and tests`.
   This skill fills element, kind, function and instances; the device or
   link an element serves is said in its function. Instances are one
   succinct cell (`camera0` to `camera9`), with no rate group, queue or
   note. `fprime-system-allocation` fills the other columns.
   Prefer a standard subtopology to a hand-picked set of its members;
   state why when you do not.
3. **Sketch the topology.** Instances of the elements, rate groups and
   who drives them, the command/event/telemetry spine, the comm stack to
   the ground system, hardware links to the bench devices. Write the
   sketch as an FPP topology over the elements (imports of the
   subtopologies, instances, the connections of the spine; port-only
   component definitions for elements that do not exist yet — nothing is
   built) and generate the diagrams from it with `fpp-diagram-render`
   (fpp-tools, `editors/code/cli`):
   `fpp-diagram-render --kind topology --name <Module.Topology> --document docs/img --hide-pattern-connections --theme light <fpp files>`.
   It writes one image per topology with each imported subtopology
   collapsed to one box, and `<name>.md`: the top-level image followed by
   one `<details>` block per subtopology, with a table under each image
   naming every connection of each bus (`/N` line). Paste that fragment
   under `### Topology` unedited. This tool is the only source of the
   topology diagrams: no Mermaid, ASCII or other hand-written diagram
   stands in for it. Where it is not installed, build it (fpp-tools
   `editors/code/cli/README.md`) or stop and report.
   There is no instance table: instances are a column of `### Elements`.
   Base ids, priorities, stack sizes and rate-group membership are fixed
   by `fprime-topology-development` in the base-deployment lane.
4. **Allocate.** Two columns added to the `## Requirements` table, one
   row per requirement (§5 SD-1; there is no separate map):
   `ID | Requirement | Allocated to (element, subtopology, set members, or "system") | Observable the verdict reads | Verification`.
   The kind (§2) is not a column: it follows from the allocation and the
   verification cell. Every `component`-kind row names exactly one
   element; every `set` row lists its members; every `system` row names
   the measurement in its observable.
5. **Fault and degraded modes.** For every fault scenario in the
   requirements (`requirements-review` RS-2) name the element that detects
   it and the element that responds; a scenario with no detector is a
   requirements reopen, not a note.
6. **Write the SSDD sections** (`docs/ssdd.md` in the deployment
   repository): `## Introduction` (what the deployment does — a few
   sentences in the document's own words; the ask is not quoted; no bench,
   no named ground system), `## Requirements` (the approved table with
   the two allocation columns of step 4, requirement text unchanged —
   `fth` reads this heading, contract §3), `## Architecture`
   (`### Elements`, `### Topology`, `### Fault detection and response`:
   tables and the generated diagram only, no bulleted notes), then
   leave the remaining `### Elements` columns and `## Red flags` to
   `fprime-system-allocation` and `## Tests` to
   `fprime-system-test-design`. Budgets as `fprime-development.agent.md` §6:
   one row per element, one row per requirement, no prose where a table
   serves. Design rationale of one component (how it pairs a notice with
   a confirmation, why a directory per boot) belongs in that component's
   SDD; a rationale the human must rule on is a red flag; the rest is a
   ledger line.
7. **Hand off** the element list (step 2) and the allocation (step 4) to
   `fprime-system-allocation`; the system test plan takes every row whose
   final verification (after allocation) is a system test — every
   `subtopology`, `set` and `system` row and every `component` row not
   owned by a new component's own campaign.

## 4. Rules (reviewer's checklist, `system-decomposition-review`)

- **DC-1 Every requirement allocated once.** One row per `REQ-<System>-NNN`,
  one kind, one target; none missing, none twice.
- **DC-2 Right kind.** A row is `component` only if one element's own
  observables decide it; a chain of elements is `set`; a whole-deployment
  measurement is `system`. Over-allocating to `component` hides integration
  risk; over-allocating to `system` hides where the fix goes.
- **DC-3 Every element earns its place.** Each element is the target of
  at least one row, or a member of a subtopology/set that is. An element with
  no requirement is gold-plating or a missing requirement — ask.
- **DC-4 Standard before bespoke.** A standard subtopology or `Svc`/`Drv`
  component is preferred to a hand-rolled element of the same function; a
  deviation states the constraint (memory, platform, licence, missing
  feature) in one line.
- **DC-5 Boundaries served.** Every device and external link the
  requirements name is served by exactly one element, said in that
  element's function. The SSDD names no bench device and no ground
  system product (SD-2, SD-3).
- **DC-6 Faults detected and answered.** Every fault scenario has a
  detecting element and a responding element in the allocation.
- **DC-7 Observable verdicts.** Every row names an observable a system or
  component test can read (event, channel, data product, file, bench
  instrument); "by inspection" is allowed only with the requirement's
  verification column saying so.

## 5. SSDD writing rules (reviewer's checklist, every SSDD section)

These hold for the whole document, not only the sections this skill
writes; `fprime-system-allocation` and the `## Tests` table follow them.

- **SD-1 One table per subject.** The elements have one table
  (`### Elements`: function, class, origin, SDD, grade, instances); the
  requirements have one table (text, allocation, observable,
  verification). Two tables keyed by the same thing (an architecture
  list and an inventory and an instance list; a requirements table and
  a requirement map) are a must-fix: merge them. The search record of
  allocation (catalogs searched, candidates rejected, campaign ids) is
  design record, not an SSDD column.
- **SD-2 No test-bench specifics.** Host names, mount points and paths,
  device serial numbers, the state of a bench unit ("capped", "broken"),
  capture tools and installed packages are test-plan content
  (`test/system/plan.md`, bench section). The SSDD says "a directory set
  at startup", "a USB3 slot", "a Linux x86-64 computer". The `## Tests`
  purposes are generated into the SSDD and obey this rule too.
- **SD-3 No ground-system specifics.** The SSDD names no ground product
  and puts no requirement on one. It says what the flight software does
  at its own boundary: "transmitted as CFDP files byte-identical to the
  stored products", "while the remote connection is lost", "the
  dictionary defines every command, event and packet". Which ground
  system the tests use is a test-plan line.
- **SD-4 Test support is not a system element requirement.** A
  simulator or other test-support program has no row in the system
  requirements; its requirements are in its own SDD, and the test plan
  states that it is used. It may appear in `### Elements` as a
  `process`.
- **SD-5 Platform by family and dependencies.** The platform requirement
  names the operating-system family and architecture and lists the
  library dependencies, not a distribution release, a host or the
  absence of a product.
- **SD-6 No notes list in Architecture.** No bulleted design notes under
  `## Architecture`. Each note is a component SDD paragraph, a red flag,
  or a ledger line (step 6).

## Anti-patterns

- Naming repositories or deciding reuse here (that is allocation).
- Fixing base ids, priorities, stack sizes or connections port-by-port
  (that is the base-deployment lane).
- Splitting or rewording a requirement to make it fit a kind.
- Diagrams with every port; the sketch shows elements and the spine.
- A `system`-kind row whose measurement nobody can take on the bench.
