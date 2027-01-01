# Write a System Software Design Document

A System Software Design Document (SSDD) describes one deployment as a whole: its requirements, the elements it is built from, how they are connected, and how the system is tested. A component is described by its own Software Design Document (`docs/sdd.md`); the SSDD says which components the system uses and where each one comes from. The SSDD is also the input of the [Release Description Document](generate-release-description.md).

This guide starts the SSDD of a project from its FPP model with `ssdd-template`, and then fills in what the tool cannot know.

*Contents*
1. [Prerequisites](#prerequisites)
2. [Generate the Template](#generate-the-template)
3. [Fill in the Authored Sections](#fill-in-the-authored-sections)
4. [Classify the Elements](#classify-the-elements)
5. [Regenerate after the Model Changes](#regenerate-after-the-model-changes)
6. [Conclusion](#conclusion)

## Prerequisites

- A project with a deployment and a generated build cache (`fprime-util generate`), so the FPP model can be analysed.
- The `rdd-creator` package, which provides `ssdd-template`, and the diagram renderer it draws with. See [Install the Tools](generate-release-description.md#install-the-tools).

## Generate the Template

Run the tool on the project directory:

```bash
ssdd-template MyProject
```

It writes `MyProject/docs/ssdd.md` and the topology pictures in `MyProject/docs/img/`. The tool writes no prose. It generates two blocks from the model and marks every other section `TBD`:

| Section | Written by |
| --- | --- |
| Introduction, Terms | Author |
| Requirements | Author |
| Idiosyncrasies | Author |
| Architecture: Elements | Generated; the class and function of each element are stated by the author |
| Architecture: System modes | Author |
| Architecture: Topology | Generated |
| Architecture: Fault detection and response | Author |
| Red flags | Author |
| Tests | Author |
| External References | Author |

The Elements table has one row per component and subtopology of the top-level topology, with its origin (this repository, the framework, or a library, each at the revision checked out). The Topology section holds one picture of the top-level topology and one of each subtopology it imports. In the top-level picture an imported subtopology is a single node, and parallel connections are drawn as one line.

## Fill in the Authored Sections

Replace every `TBD`. The Release Description Document reads these tables, so keep their columns:

- **Requirements**: one row per system requirement: `ID`, `Requirement`, `Allocated to`, `Observable` and `Verification`.
- **Tests**: one row per system test, with the requirements it verifies. A requirement that no test cites is reported as open.
- **Idiosyncrasies**: behavior of the system a user or tester would not expect. Idiosyncrasies of a single component stay in that component's SDD.
- **Red flags**: every inherited element the project has to change, and anything else the reviewer must approve explicitly.

## Classify the Elements

State the class of each row of the Elements table:

| Class | Meaning |
| --- | --- |
| `INHERITED` | Taken unchanged from the framework or a library |
| `INHERITED-MODIFIED` | Inherited, and changed by the project. List it under Red flags |
| `NEW` | Developed by the project |
| `NEW-SUBTOPOLOGY` | A subtopology the project defines |

A component inside a subtopology takes the class of its subtopology unless it has its own row. A component the project itself defines must have a row.

## Regenerate after the Model Changes

When instances or connections change, regenerate the two generated blocks and keep everything else:

```bash
ssdd-template MyProject --update
```

The classes, functions and SDD links stated in the Elements table are kept; origins and pictures are regenerated from the checkout.

## Conclusion

The project now has an SSDD whose element list and pictures match its model. Continue with [Generate a Release Description Document](generate-release-description.md).
