# Develop a Component with AI Agents

This guide shows how to develop an F´ component with an AI coding agent using an iterative approach: the agent writes the requirements, model, tests, and code; a separate agent reviews each of them; and a human approves the design before any code exists and reviews the test results before the code is submitted.

This guide covers a single component. The agent also drafts a system test plan and writes component integration tests as part of the same process; those, system-level testing, and whole-project development are outside the scope of this guide.

*Contents*

1. [Prerequisites](#prerequisites)
2. [Overview](#overview)
3. [Step 1: Make the Request](#step-1-make-the-request)
4. [Step 2: Let the Agent Design](#step-2-let-the-agent-design)
5. [Step 3: Approve the SDD](#step-3-approve-the-sdd)
6. [Step 4: Let the Agent Iterate](#step-4-let-the-agent-iterate)
7. [Step 5: Perform the Final Review](#step-5-perform-the-final-review)
8. [Best Practices](#best-practices)
9. [Additional Resources](#additional-resources)

---

## Prerequisites

Before starting, you should have:

- A working F´ development environment in which `fprime-util check` runs, and experience reading an FPP model and a unit test.
- An understanding of [test-driven development in F´](../test/test-driven-development.md).
- An AI coding agent that can read the repository, run shell commands, and start separate agent sessions.
- Read the [F´ Generative AI Usage Guidelines](https://github.com/nasa/fprime/blob/devel/AI_POLICY.md). A contribution to F´ starts from an approved issue, and its pull request must disclose the AI usage.

> [!CAUTION]
> This guide assumes that the agent is allowed to iterate: to build, test, review, and fix repeatedly without asking between rounds. Say so in the request; the agent does not run the loop without that approval.

---

## Overview

The approach rests on three concepts:

| Concept | Meaning |
|---|---|
| Skills codify the standards | A *skill* is a short, version-controlled procedure that tells an agent how to do one job. F´ keeps its requirements, FPP design, C++, and unit-test standards as skills in [`.claude/skills/`](https://github.com/nasa/fprime/tree/devel/.claude/skills), listed in [`AGENTS.md`](https://github.com/nasa/fprime/blob/devel/AGENTS.md). The agent follows them instead of improvising. |
| Adversarial review | An agent that reviews its own work tends to agree with it. Each artifact is reviewed by a *separate* agent session whose job is to find what is wrong. The author fixes the *must-fix* findings and the reviewer verifies the fixes. A review the author performed on its own work does not pass a gate. |
| Gating unit tests | The unit-test list is written from the requirements and the FPP model, and approved by you with the SDD, before any code is written. Each test is written before the code it exercises, implementation is not complete until `fprime-util check` passes, and the agent never weakens a test to make it pass. |

The process has two phases and two human review gates:

```mermaid
flowchart TB
    request([Request]) --> design
    subgraph design ["DESIGN: each step adversarially reviewed"]
        direction LR
        req[Requirements] --> fpp[FPP model] --> tests[Test list]
    end
    design --> approve{{"Human gate: Approve SDD"}}
    approve -- rejected --> design
    approve -- approved --> dev
    subgraph dev ["DEVELOPMENT: at most five iterations"]
        direction LR
        code[Code + unit tests] --> review[Local adversarial review]
        review -- findings --> code
    end
    dev --> final{{"Human gate: Final review"}}
```

| Human gate | When | What you read | What you decide |
|---|---|---|---|
| Approve SDD | After design phase; before code | The component's Software Design Document (SDD), `docs/sdd.md` | Whether the requirements, the design, and the tests are correct |
| Final review | After the loop exits; before the pull request | The test results and the verification and validation (V&V) matrix | Whether the code is ready to submit |

The agent runs everything else and returns to you between gates only when it cannot proceed without you.

---

## Step 1: Make the Request

Start the [`fprime-development`](https://github.com/nasa/fprime/blob/devel/.claude/agents/fprime-development.md) agent and ask it to use the [`fprime-iterative-development`](https://github.com/nasa/fprime/blob/devel/.claude/skills/fprime-iterative-development/SKILL.md) skill. Claude Code and GitHub Copilot start the agent by name; in any other tool, open a fresh session and tell the agent to read that file and follow it. State what the component must do, where it lives, that the agent may iterate, and any constraint the agent cannot discover from the repository.

> [!TIP]
> Do not restate a standard in the request. If the agent produces something that would be wrong for other components too, propose a change to the skill; otherwise correct the request or the SDD.

---

## Step 2: Let the Agent Design

The agent writes three SDD sections in order. Each is followed by an adversarial review, at most three rounds by default, before the next begins:

1. **Requirements**: a table of one-sentence, verifiable requirements.
2. **Design**: the `.fpp` model and the `docs/sdd.md` draft.
3. **Test design**: the unit-test list in the SDD, one row per test with the requirements it verifies.

No implementation or test code is written in this step, and you approve nothing until all three sections are reviewed. If a review finds behavior that you have not specified, the agent asks you, at most once per review round, and waits; it does not invent the answer.

---

## Step 3: Approve the SDD

This is the first gate. The agent hands you one document, the component's `docs/sdd.md`, with a review summary of at most ten lines and its plan for the loop in Step 4. Review the SDD as you would a human-written design:

- **Requirements**: does each requirement state something you asked for, and is anything missing?
- **Design**: do the ports, commands, events, telemetry, and parameters fit the deployment?
- **Tests**: does each requirement that is verified by unit test trace to a test that would fail if the requirement were not met?

The summary lists what the reviews left for you. Before you approve:

- Settle every open item: questions referred to you, disagreements between author and reviewer, and must-fix findings still open or unverified when a review reached its round limit.
- Check that no review is marked *inline*, meaning that the author reviewed its own work. An inline review does not pass the gate; start the reviewer in a separate session first.

Approve or reject. A rejection returns the agent to the affected phase; approval releases the agent to write code.

---

## Step 4: Let the Agent Iterate

The agent writes each listed unit test, then the code that passes it, and then repeats this loop on its own:

1. Build and run the unit tests, then the component's integration tests and a manual check through the ground data system.
2. Run the pull-request reviewers of [`review-orchestrator`](https://github.com/nasa/fprime/blob/devel/.claude/agents/review-orchestrator.md) locally against the diff. Nothing is posted to GitHub.
3. Fix the test failures and valid findings. Record each finding that it accepts as designed or defers to future work, with a reason, in a ledger.

The loop succeeds when all tests pass and no new significant findings appear. It stops without success when the finding count stops falling across two iterations, or after five iterations; the agent then reports what remains and you decide how to proceed. The agent also returns to you early when a requirement or an expected test result is ambiguous, when a fix would change the approved design, or when it lacks access to something the tests need.

---

## Step 5: Perform the Final Review

This is the second gate. The agent presents the test results with coverage and the V&V matrix: one row per SDD requirement, with its verification method, the tests or inspection that verify it, and the result. Before the pull request is opened, confirm that:

1. Every requirement verified by test has a passing test, and every other requirement shows its verification method and result.
2. Every test in the approved list appears in the results, all tests pass, and coverage meets the 95% target of the unit-test skill.

The review output and the ledger are attached as a supporting record; you are not required to read them. The pull-request description may summarize the review outcome and must disclose the AI usage; the raw review output is not posted.

> [!TIP]
> The pull request is still reviewed as any other contribution is. This gate decides only whether the code is ready to submit.

---

## Best Practices

- Keep requests small. One component per request keeps the SDD short enough to read properly.
- Spend your attention on the SDD. An error approved there is faithfully implemented and tested.
- Do not ask the agent to skip a review because the change is small. A short artifact takes a short review.

## Additional Resources

- [F´ Development Process](../../user-manual/overview/development-practice.md)
- [Test-Driven Development in F Prime](../test/test-driven-development.md)
- [Write Rule-Based Tests for F Prime Components](../test/rule-based-testing.md)
- [`fprime-component-development`](https://github.com/nasa/fprime/blob/devel/.claude/skills/fprime-component-development/SKILL.md): the component lifecycle skill and the skills it sequences.
