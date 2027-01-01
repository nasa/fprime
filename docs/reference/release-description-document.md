# Release Description Document

The Release Description Document (RDD) is the description of one release of an F Prime project or library. It is built by the `rdd` tool of the `rdd-creator` package from the files of the repository. The tool is deterministic: it uses no language model, every value is copied from an input or computed from one, and the same inputs give byte-identical output.

The RDD adds to the design documents what is specific to the release: test information, a roll-up of idiosyncrasies, and highlights such as the topology and the command and telemetry dictionary. Design information stays in the System Software Design Document (SSDD) and the component Software Design Documents (SDD), which the RDD links.

To build one, see [Generate a Release Description Document](../how-to/test/generate-release-description.md).

## Kinds

| Kind | Chosen when | Describes |
| --- | --- | --- |
| Project | The directory has `docs/ssdd.md` | One deployment: its elements, system verification, topology and dictionary |
| Library | The directory is the F Prime framework (`cmake/FPrime.cmake`) or holds a `library.cmake`, and has no `docs/ssdd.md`; or `--library` | Every component and topology the library defines for its users |

## Inputs

| Input | Where | Kind |
| --- | --- | --- |
| SSDD | `docs/ssdd.md`: the `### Elements` table (element, class, origin, SDD), `## Requirements`, `## Tests` and the idiosyncrasies table | Project |
| Topology | The FPP model of the top-level topology, analysed against the `locs.fpp` of the build cache | Project |
| System records | `docs/rdd.json` beside the SSDD | Project |
| Components | The `.fpp` files of the library | Library |
| Element records | SDD, checklist, unit-test coverage, integration coverage and grade of each element | Both |

### Element Records

The records of each element are resolved in this order:

1. The published F Prime quality index at <https://nasa.github.io/fprime/>, for elements of the framework: grade, checklist, unit-test coverage, integration coverage and static analysis.
2. Files beside the element: `docs/sdd.md`, `docs/checklist.md`, `docs/coverage/`, `docs/int-coverage/`.
3. `unavailable`.

The published index is used when it grades the F Prime revision the project is built with: the index of the release tag checked out, or the `devel` index when it grades the commit checked out. `--release` or `--site` names another index; a revision that differs from the project's is then an open item.

### System Records

`docs/rdd.json` names the system coverage report and the system test reports. Every sha256 is verified.

```json
{
  "system_coverage": {"path": "<file>", "sha256": "<hash>"},
  "test_reports": [{"path": "<file>", "sha256": "<hash>"}]
}
```

Paths are relative to the manifest and must be inside the project. Test reports are JUnit XML. Any other key is refused.

### Element Classes

| Class | Meaning | Missing SDD, checklist or unit-test coverage |
| --- | --- | --- |
| `INHERITED` | Unchanged from the framework or a library | Reads `unavailable` |
| `INHERITED-MODIFIED` | Inherited and changed by the project | Reads `unavailable`; open item |
| `NEW` | Developed by the project | Refused |
| `NEW-SUBTOPOLOGY` | A subtopology the project defines | Its components are held to `NEW` |

## Output

```
docs/rdd/
├─ rdd.html             the primary page
├─ topology/            interactive topology viewer; needs no server
├─ dictionary.html      commands, telemetry, events and parameters, searchable
├─ ssdd.html            the SSDD
├─ sdd/<Element>.html   each SDD that is a file of the project
└─ rdd.sha256           checksums; check with sha256sum -c rdd.sha256
```

A library package holds `rdd.html`, `sdd/` and `rdd.sha256` only.

### Sections of the Primary Page

| Section | Content | Project | Library |
| --- | --- | --- | --- |
| Components | Class, origin, grade, SDD link, checklist, unit-test and integration coverage, static analysis, and where the records came from | Yes | Yes, without class |
| Other graded modules | Modules the published index grades that are not components: types, ports, OS layer | No | Yes |
| Differences | Elements of the SSDD that are not in the topology, and the reverse | Yes | No |
| System VnV matrix | Each requirement, the tests that cite it, and their outcomes in the test reports | Yes | No |
| Open items | What a new or modified component lacks, differences, requirements without a passing test | Yes | What any component lacks |
| Idiosyncrasies | One row per document that has an idiosyncrasies table: the number of rows and a link to the table | Yes | Yes |
| Topology | The top-level topology drawn inline, the link to the interactive viewer, and one picture per imported topology | Yes | No |
| C&DH dictionary | Counts and the link to `dictionary.html` | Yes | No |
| Inputs | Every file read, with its sha256 | Yes | Yes |

Grades are shown as Bronze, Silver, Gold and Platinum badges. The checklist cell shows how many rows are answered yes of how many, and links the checklist. Checklist rows and idiosyncrasy rows are not copied into the RDD.

## Refusals

A project RDD is refused, and nothing is written, when:

- the SSDD is missing, or has no `### Elements` table with a class column;
- the FPP model does not analyse, or has no single top-level topology;
- a `NEW` component is not in the topology, or has no SDD, checklist or unit-test coverage;
- a component the project defines has no row in the Elements table;
- `docs/rdd.json` is missing, incomplete, or states a sha256 that is not the file's;
- an element has an unknown class, or a linked SDD or image is missing or outside the project;
- the topology picture or the dictionary cannot be produced;
- the output directory holds a file that an earlier `rdd.sha256` does not list.

`--allow-incomplete` turns the missing-SSDD, missing-manifest and incomplete-`NEW` refusals into a draft, marked `DRAFT — INCOMPLETE` at its top and in its title. A library RDD is not refused for missing records.

## Options

| Option | Meaning | Default |
| --- | --- | --- |
| `--ssdd` | The SSDD | `<project>/docs/ssdd.md` |
| `--fpp` | Topology `.fpp` file or directory; repeatable | The project's topology directories |
| `--locs` | `locs.fpp` of the build cache | `<project>/build-fprime-*/locs.fpp` |
| `--topology` | Qualified name of the top-level topology | The only one that no other imports |
| `--allow-incomplete` | Build a draft | Off |
| `--library` | Describe a library | Detected |
| `--site` | Published quality index, URL or path | The project's release, else `devel` |
| `--release` | Release tag whose published index is read | The tag checked out |
| `--no-site` | Do not consult the published index | Off |
| `--diagram-render` | The `fpp-diagram-render` program | `$FPP_DIAGRAM_RENDER`, else `PATH` |
| `-o`, `--output` | Output directory | `<project>/docs/rdd` |
