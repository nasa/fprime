# Generate a Release Description Document

A Release Description Document (RDD) describes one release of a project or library: what it is made of, how each part was verified, and what is still open. It is the document a reviewer reads when system testing is closed out. The `rdd` tool builds it from the files of the repository. It writes nothing by hand and uses no language model: every value on the page is copied from an input or computed from one.

This guide generates the RDD of a project and of a library. What the page contains and which inputs it reads are described in the [Release Description Document reference](../../reference/release-description-document.md).

*Contents*
1. [Install the Tools](#install-the-tools)
2. [Generate the RDD of a Project](#generate-the-rdd-of-a-project)
3. [Resolve Refusals](#resolve-refusals)
4. [Generate the RDD of a Library](#generate-the-rdd-of-a-library)
5. [Verify and Deliver the Package](#verify-and-deliver-the-package)
6. [Conclusion](#conclusion)

## Install the Tools

Install the package into the project's virtual environment. It provides `rdd` and `ssdd-template`:

```bash
pip install git+https://github.com/lestarch-autobot/rdd-creator@devel
```

The RDD of a project draws the topology with `fpp-diagram-render` of [fpp-tools](https://github.com/JPL-Devin/fpp-tools). Build it once and name it:

```bash
cd fpp-tools && cargo build --release -p fpp_diagram --bin fpp-diagram
cd editors/code && yarn install && yarn build
export FPP_DIAGRAM_RENDER=$PWD/dist/fpp-diagram-render.js
```

The RDD of a library draws no topology and does not need the renderer.

## Generate the RDD of a Project

A project needs three things before `rdd` will build its release document:

1. A generated build cache (`fprime-util generate`), so the FPP model can be analysed.
2. An SSDD at `docs/ssdd.md`. See [Write a System Software Design Document](write-system-design-document.md).
3. A manifest `docs/rdd.json` that names the system coverage report and the system test reports, each with its sha256:

```json
{
  "system_coverage": {"path": "system-coverage/index.html", "sha256": "<sha256 of the file>"},
  "test_reports": [{"path": "reports/system.xml", "sha256": "<sha256 of the file>"}]
}
```

Paths are relative to the manifest. Test reports are JUnit XML.

Then run the tool on the project directory:

```bash
rdd MyProject
```

The package is written to `MyProject/docs/rdd/`. Open `rdd.html`; it links the interactive topology, the command and telemetry dictionary, the SSDD and the SDDs built beside it.

## Resolve Refusals

`rdd` refuses, and writes nothing, when the release is not complete. Each reason is printed. The common ones:

| Refusal | Resolution |
| --- | --- |
| The SSDD is missing or has no Elements table | Write the SSDD |
| A `NEW` component has no SDD, checklist or unit-test coverage | Add `docs/sdd.md`, `docs/checklist.md` and `docs/coverage/` beside the component |
| A `NEW` component is not in the topology | Instantiate it, or remove its row |
| A component the project defines has no row in the Elements table | Add the row, or run `ssdd-template --update` |
| `docs/rdd.json` is missing, or a sha256 does not match | Write the manifest; recompute the hash after a report changes |

Gaps of inherited elements are not refusals. They read `unavailable` in the table.

To look at the document before the release is complete, build a draft:

```bash
rdd MyProject --allow-incomplete
```

A draft says `DRAFT — INCOMPLETE` at its top and lists what is missing. It is not the document of the release.

## Generate the RDD of a Library

A library, and the F Prime framework itself, has no deployment. Its RDD lists every component and subtopology the library defines for its users, with the grade, SDD, checklist and coverage of each. It has no topology, dictionary or system verification, and it leaves out the library's test projects, tests and templates.

```bash
rdd fprime -o fprime-rdd            # the framework
rdd my-library -o my-library-rdd    # a library: a directory with a library.cmake
```

Library mode is chosen when the directory is the framework or holds a `library.cmake`, and has no `docs/ssdd.md`. `--library` forces it. A library RDD is never refused for a missing record: what a component lacks is listed as an open item.

## Verify and Deliver the Package

The package holds a checksum of every file it wrote. Verify it before delivering the directory:

```bash
cd MyProject/docs/rdd && sha256sum -c rdd.sha256
```

Deliver the whole directory, not `rdd.html` alone: the topology viewer, the dictionary and the SDD pages are separate files.

## Conclusion

The release now has one page that states what it contains and how it was verified, built from the repository alone. To change what the page says, change the input it was read from and run `rdd` again.
