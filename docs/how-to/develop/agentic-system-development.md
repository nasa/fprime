# Develop a System with AI Agents

This guide shows how to develop an F´ deployment with AI coding agents: the agents write the system requirements, decompose them into inherited and new components, build and test the deployment, and run it for record.

This guide covers a whole project or deployment.

*Contents*

1. [Prerequisites](#prerequisites)
2. [Overview](#overview)
3. [Step 1: Make the Request](#step-1-make-the-request)
4. [Step 2: Let the Agents Design](#step-2-let-the-agents-design)
5. [Step 3: Approve the SSDD](#step-3-approve-the-ssdd)
6. [Step 4: Let the Agents Develop](#step-4-let-the-agents-develop)
7. [Step 5: Read the RDD](#step-5-read-the-rdd)
8. [Best Practices](#best-practices)
9. [Additional Resources](#additional-resources)

---

## Prerequisites

Before starting, you should have:

- Read [Develop a Component with AI Agents](./agentic-component-development.md).
- A project repository for the deployment, and the list of repositories that the agents may inherit components from, each at a fixed version.
- A test bench that the agents can reach: the target hardware, its devices, links and power control, and a ground data system.
- An AI coding agent that can read the repositories, run shell commands, and start separate agent sessions.

> [!CAUTION]
> This guide assumes that the agents are allowed to iterate and to develop every component without asking: after you approve the system design, no component is brought to you for a separate approval. Say so in the request, and ask for the loop plan to be attached to the SSDD package; without that approval each component gets a single development pass.

---

## Overview

The three concepts of the component guide apply at system level as follows:

| Concept | Meaning |
|---|---|
| Skills codify the standards | The [`fprime-project-campaign`](https://github.com/nasa/fprime/blob/devel/.claude/skills/fprime-project-campaign/SKILL.md) skill sequences one skill per job: decomposition, allocation, topology, system-test design, and run-for-record. The standard that matters most at this level is *inherit without change wherever possible*. |
| Adversarial review | The system requirements, the decomposition, the allocation, the system test plan, and every new component's SDD are each reviewed by a separate agent session. |
| Gating tests | The system test plan is written from the requirements before any new component exists. Unit tests gate each component; system tests gate the deployment. The final results come from the *run for record*: one final, audited run of each new component, and then of the system, on the frozen deployment. |

Two documents carry the work:

| Document | Contents | Written by |
|---|---|---|
| System Software Design Document (SSDD), `docs/ssdd.md` | The system requirements and their allocation, the architecture with one table of elements, the red flags (inherited components that must be modified), and the system tests | The agents |
| Release Description Document (RDD) | Every component of the release with its evidence, the system verification and validation (V&V) matrix, and open items | A tool, from the SSDD and the test records. No agent writes or edits it. |

The process has two human review gates:

```mermaid
flowchart TB
    ask([Request]) --> design
    subgraph design ["SYSTEM DESIGN: each step adversarially reviewed"]
        direction LR
        sysreq[System requirements] --> arch[Decomposition and allocation] --> plan[System test plan] --> sdds[Component SDDs]
    end
    design --> proto[Prototype runs on the bench]
    proto -- "fails: redesign, at most three passes" --> design
    proto --> approve{{"Human gate: Approve SSDD"}}
    approve -- rejected --> design
    approve -- approved --> dev
    subgraph dev ["DEVELOPMENT"]
        direction LR
        comps[Component development] --> systests[System tests]
    end
    dev --> rfr[Run for record: each component, then the system]
    rfr --> rdd{{"Human gate: Read RDD"}}
```

| Human gate | When | What you read | What you decide |
|---|---|---|---|
| Approve SSDD | After system design and a prototype that ran; before development | The SSDD package: the SSDD and the SDD of every new component | Whether the system design, each red flag, and each new component's design are correct |
| Read RDD | After the run for record | The RDD | Whether the release is accepted |

The agents run everything else. Outside the gates they return to you only when they cannot proceed without you: for example, for system behavior you did not state, a change to an approved requirement or test, a red flag, a test result that needs your judgment, a prototype they cannot make work, or an input that only you can supply.

---

## Step 1: Make the Request

Open a fresh agent session and tell the agent to read and follow the [`fprime-project-campaign`](https://github.com/nasa/fprime/blob/devel/.claude/skills/fprime-project-campaign/SKILL.md) skill. Give it:

- **The ask and your goals**: what the deployment must do. The agents quote it verbatim to every session they start.
- **The project repository** and its branch workflow.
- **The catalogs**: the repositories that components may be inherited from, each at a fixed version.
- **The bench facts**: the platform, devices, links, power control, and ground data system.

---

## Step 2: Let the Agents Design

The agents design in this order. Each part is followed by an adversarial review before the next begins:

1. **System requirements**: one-sentence, verifiable requirements, including the fault scenarios.
2. **Decomposition**: the elements of the deployment (components, subtopologies), a topology sketch with its diagram, and the element, set of elements, or whole system that answers each requirement.
3. **Allocation**: for each element, whether it is inherited unchanged, inherited with a modification (a red flag), or new.
4. **System test plan**: at least one system test for every requirement that is not verified inside a new component's own development.
5. **Component SDDs**: the design phase of the component guide, once per new component. The agent running this process (the project agent), not you, passes each component's Approve SDD gate at this point.

The agents then build a prototype, the *base deployment*, from the inherited components alone, unmodified, and run it on the bench. If it fails to boot or differs from the SSDD, they correct the design and try again, at most three times, before returning to you. If a review finds system behavior that you did not state, the agents ask you, at most once per review round.

---

## Step 3: Approve the SSDD

This is the first gate. The agents hand you the SSDD package, with a message of at most ten lines. Review it as you would a human-written system design:

- **Red flags**: approve or strike each proposed modification of an inherited component, by name. Ask why an adapter around the unchanged component would not do.
- **Requirements**: does each requirement state something you asked for, and is anything missing?
- **Architecture**: is each element needed, and is anything listed as new that a catalog already provides?
- **Tests**: does each requirement trace to a system test, or to the SDD of the new component that verifies it?
- **Component SDDs**: review each as in the component guide. This is your only review of a component's design.

The message also gives the result of the prototype run and the items that the reviews left for you; settle each before you approve. A struck red flag returns the agents to allocation, and a rejected component SDD returns that component to its design phase.

---

## Step 4: Let the Agents Develop

The agents now work without a human gate:

1. Make and requalify each approved modification to an inherited component, file an upstream issue for it, and rebuild the base deployment.
2. Develop each new component against the base deployment as in the component guide: tests first, then code, in a test-and-review loop. The project agent checks each result and records its ruling in the project ledger, its decision log.
3. Wire the new components into the deployment, build the system test harness from the approved plan, and run the system tests on the bench.
4. Freeze the deployment and run each new component, and then the system, for record. These runs are not retried.

A system test failure is traced to its cause. A harness defect is fixed in place; a component defect reopens that component's development. A change to an approved requirement or test is not made silently: the agents send you the difference and wait.

---

## Step 5: Read the RDD

This is the second gate. The agents deliver the RDD as the tool built it, with the project ledger and the run logs. Before you accept the release, confirm that:

1. Every system requirement in the V&V matrix passes, or the RDD shows that its failure was expected.
2. Every new component is listed with its SDD, checklist, coverage, and run-for-record result. An inherited component may show *unavailable* records.
3. No row is marked *stale* (its result does not match the frozen deployment), unless you waived it by name, and the RDD is not marked incomplete.
4. The open items, and the differences between the SSDD's elements and the built topology, are acceptable.

---

## Best Practices

- Spend your attention on the SSDD. After that gate the agents build what it says, for every component.
- Inherit first. Each new component adds a development cycle; each modified one adds a risk that you own.

## Additional Resources

- [Develop a Component with AI Agents](./agentic-component-development.md)
- [Develop Subtopologies](./develop-subtopologies.md)
- [F´ Development Process](../../user-manual/overview/development-practice.md)
- [`fprime-system-decomposition`](https://github.com/nasa/fprime/blob/devel/.claude/skills/fprime-system-decomposition/SKILL.md) and [`fprime-system-allocation`](https://github.com/nasa/fprime/blob/devel/.claude/skills/fprime-system-allocation/SKILL.md): the SSDD skills.
- [`fprime-run-for-record`](https://github.com/nasa/fprime/blob/devel/.claude/skills/fprime-run-for-record/SKILL.md): the final test run and its audit.
