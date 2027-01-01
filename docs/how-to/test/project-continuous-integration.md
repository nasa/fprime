# Set Up Continuous Integration for an F´ Project

This guide shows how to add continuous integration (CI) to a project repository that uses F´. It gives one GitHub Actions workflow file to start from. On every pull request that workflow builds the project, runs its unit tests, and runs its integration tests against a running deployment.

Setting CI up when the project is new costs one file. Adding it later means first repairing every test that broke while nothing was running them.

---

## Prerequisites

Before starting, you should have:

* A project created with `fprime-bootstrap project`, with F´ as a git submodule at `lib/fprime` (see [Installing F´](../../getting-started/installing-fprime.md)).
* At least one deployment (`fprime-util new --deployment`) registered in the project's CMake files.
* The project hosted on GitHub. The workflow uses GitHub Actions and the composite actions in [nasa/fprime-actions](https://github.com/nasa/fprime-actions).

The examples use a project named `my-project` with the namespace `MyProject`, a component `Blinker`, and a deployment `MyDeployment`. Replace these names with your own.

---

## What CI Should Run

A new project should run three checks. Each one is a command you already run locally:

| Check | Local command | What it catches |
| --- | --- | --- |
| Build | `fprime-util generate` then `fprime-util build` | FPP model errors, compile errors and link errors in every deployment |
| Unit tests | `fprime-util generate --ut` then `fprime-util check --all` | Component behavior regressions |
| Integration tests | `fprime-gds`, the deployment binary, then `pytest` | Topology wiring and end-to-end command, event and telemetry errors |

All three run from the project root. The build and the unit tests each configure CMake once, in separate build caches, and each covers every module and deployment that the root `CMakeLists.txt` registers. A compile error therefore fails both the build check and the unit-test check.

---

## Step 1 — Check the Project Layout

The workflow depends on these paths. This is the layout produced by `fprime-bootstrap project`, `fprime-util new --component` and `fprime-util new --deployment`, plus the two files this guide adds:

```
my-project/
├── .github
│   └── workflows
│       └── ci.yml                                  <- added in Step 4
├── CMakeLists.txt
├── settings.ini
├── requirements.txt
├── lib
│   └── fprime                                      <- F´ git submodule
└── MyProject
    ├── CMakeLists.txt
    ├── Components
    │   ├── CMakeLists.txt
    │   └── Blinker
    │       ├── CMakeLists.txt
    │       ├── Blinker.fpp
    │       ├── Blinker.cpp
    │       ├── Blinker.hpp
    │       └── test
    │           └── ut                              <- unit tests
    └── MyDeployment
        ├── CMakeLists.txt
        ├── Main.cpp
        ├── Top
        └── test
            └── int
                └── my_deployment_integration_test.py   <- added in Step 3
```

Other generated files, such as `README.md` and `CMakePresets.json`, are left out.

The generated `settings.ini` turns the framework's own unit tests off, so CI builds and runs only the project's tests:

```ini
[fprime]
project_root: .
framework_path: ./lib/fprime

default_cmake_options:  FPRIME_ENABLE_FRAMEWORK_UTS=OFF
                        FPRIME_ENABLE_AUTOCODER_UTS=OFF
```

Keep these options. See [`settings.ini`](../../user-manual/build-system/settings.md) for the full list.

---

## Step 2 — Register a Unit Test

The unit-test job runs every unit test registered with `register_fprime_ut`. The `CMakeLists.txt` that `fprime-util new --component` generates has that call commented out, so a new component has no unit test until you enable it.

Generate the test files from the component directory while the `register_fprime_ut` call is still commented out:

```bash
cd MyProject/Components/Blinker
fprime-util generate --ut
fprime-util impl --ut
```

This writes `BlinkerTestMain.template.cpp`, `BlinkerTester.template.cpp` and `BlinkerTester.template.hpp` into `test/ut/`. Rename each file to drop `.template`, then uncomment the `register_fprime_ut` call in the component's `CMakeLists.txt`:

```cmake
register_fprime_ut(
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/Blinker.fpp"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/BlinkerTestMain.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/BlinkerTester.cpp"
    DEPENDS
        STest # For rules-based testing
    UT_AUTO_HELPERS
)
```

Regenerate the unit-test build cache so it picks up the new test, then run it:

```bash
fprime-util generate --ut -f
fprime-util check
```

> [!NOTE]
> The order matters. The build cache does not generate while `register_fprime_ut` lists source files that do not exist yet.

Writing the tests themselves is covered in [Test-Driven Development in F Prime](test-driven-development.md) and [Rule-Based Testing](rule-based-testing.md).

---

## Step 3 — Add an Integration Test

An integration test is a `pytest` file that talks to a running deployment through the GDS. Start with one test that proves the deployment starts and accepts a command. Create `MyProject/MyDeployment/test/int/my_deployment_integration_test.py`:

```python
"""Integration tests for MyDeployment, run against a live deployment through the GDS."""


def test_send_no_op(fprime_test_api):
    """A no-op command is dispatched and reported as completed."""
    fprime_test_api.send_and_assert_command("CdhCore.cmdDisp.CMD_NO_OP", max_delay=5)
    fprime_test_api.assert_event("CdhCore.cmdDisp.NoOpReceived", timeout=5)
```

`CdhCore.cmdDisp` is the command dispatcher instance in the deployment that `fprime-util new --deployment` generates. The `fprime_test_api` fixture is described in the [GDS Integration Test API Guide](../../user-manual/gds/gds-test-api-guide.md). To also run the tests that ship with framework components, see [Reusable Integration Tests](../../user-manual/gds/reusable-integration-tests.md).

---

## Step 4 — Add the Workflow

Create `.github/workflows/ci.yml` with this content:

```yaml
name: CI

on:
  push:
    branches: [ main ]
  pull_request:

concurrency:
  group: ${{ github.workflow }}-${{ github.event.pull_request.number || github.sha }}
  cancel-in-progress: ${{ github.event_name == 'pull_request' }}

permissions:
  contents: read

jobs:
  build:
    name: "Build and Integration Tests"
    runs-on: ubuntu-22.04
    steps:
      - name: "Checkout project"
        uses: actions/checkout@v4
        with:
          submodules: recursive
      - name: "Setup F´ toolchain"
        uses: nasa/fprime-actions/setup@devel
        with:
          location: lib/fprime
      - name: "Build"
        uses: nasa/fprime-actions/build@devel
        with:
          jobs: "4"
      - name: "Integration Tests"
        uses: nasa/fprime-actions/run-integration-tests@devel
        with:
          gds-working-directory: "."
          test-working-directory: "MyProject/MyDeployment/test/int"
          binary: "build-artifacts/Linux/MyProject_MyDeployment/bin/MyProject_MyDeployment"
          gds-args: "--dictionary build-artifacts/Linux/MyProject_MyDeployment/dict/MyDeploymentTopologyDictionary.json"
          pytest-args: "--dictionary ${{ github.workspace }}/build-artifacts/Linux/MyProject_MyDeployment/dict/MyDeploymentTopologyDictionary.json"
      - name: "Archive logs"
        if: always()
        uses: actions/upload-artifact@v4
        with:
          name: gds-logs
          path: |
            gds-logs
            MyProject/MyDeployment/test/int/logs
            !MyProject/MyDeployment/test/int/logs/**/*.xlsx
          if-no-files-found: ignore
          retention-days: 5

  unit-tests:
    name: "Unit Tests"
    runs-on: ubuntu-22.04
    steps:
      - name: "Checkout project"
        uses: actions/checkout@v4
        with:
          submodules: recursive
      - name: "Setup F´ toolchain"
        uses: nasa/fprime-actions/setup@devel
        with:
          location: lib/fprime
      - name: "Unit Tests"
        uses: nasa/fprime-actions/run-unit-tests@devel
        with:
          jobs: "4"
```

Change these values for your project:

| Value | Change it to |
| --- | --- |
| `branches: [ main ]` | The project's default branch |
| `MyProject/MyDeployment/test/int` | The directory holding the deployment's integration tests. It appears in the "Integration Tests" step and twice in the `path` of the "Archive logs" step |
| `MyProject_MyDeployment` | `<Namespace>_<Deployment>`, the name of the directory the build creates under `build-artifacts/Linux/` |
| `MyDeploymentTopologyDictionary.json` | `<Deployment>TopologyDictionary.json` |

What each step does:

* **Checkout project** fetches the project and the F´ submodule. Without `submodules: recursive`, `lib/fprime` is empty.
* **Setup F´ toolchain** creates a Python virtual environment, installs `lib/fprime/requirements.txt` into it, and puts `fprime-util`, `fprime-gds` and the FPP tools on the `PATH`. CI therefore uses the tool versions pinned by the F´ revision the project has checked out. It also enables `ccache`.
* **Build** runs `fprime-util generate` and `fprime-util build` from the project root.
* **Integration Tests** starts `fprime-gds` without a GUI, starts the deployment binary, waits ten seconds, and runs `pytest` in `test-working-directory`. `binary` and `gds-args` are relative to `gds-working-directory`; `pytest-args` are relative to `test-working-directory`, which is why the dictionary path there is absolute.
* **Archive logs** uploads the logs so a failed run can be diagnosed. The GDS and flight software logs are in `gds-logs`. `pytest` writes `event.log`, `command.log`, `channel.log` and `pytest.log` to a `logs/` directory under the deployment's `test/int`. The line starting with `!` leaves out the `.xlsx` test report in that directory: its file name contains colons, and `actions/upload-artifact` rejects such a name and fails the step.
* **Unit Tests** runs `fprime-util generate --ut`, `fprime-util build --all --ut` and `fprime-util check --all` from the project root.

The two jobs run in parallel because the unit-test build uses a separate build cache from the deployment build.

If the project has no integration tests yet, delete the "Integration Tests" and "Archive logs" steps. Add them back when the first test exists.

The checks write files that do not belong in the repository, and the generated `.gitignore` covers neither. Add these lines to the project's `.gitignore`:

```text
gds-logs/
__pycache__/
```

Commit the files and open a pull request. Both jobs appear as checks on the pull request.

---

## Run the Same Checks Locally

Each job is a short list of commands. Run them from the project root, with the project's virtual environment active, to reproduce a CI failure:

```bash
# Build job
fprime-util generate
fprime-util build -j4

# Integration tests, after the build
fprime-gds -n -g none -l gds-logs \
    --dictionary build-artifacts/Linux/MyProject_MyDeployment/dict/MyDeploymentTopologyDictionary.json &
GDS_PID=$!
build-artifacts/Linux/MyProject_MyDeployment/bin/MyProject_MyDeployment -a 127.0.0.1 -p 50000 &
FSW_PID=$!
sleep 10
(cd MyProject/MyDeployment/test/int && pytest \
    --dictionary "$PWD/../../../../build-artifacts/Linux/MyProject_MyDeployment/dict/MyDeploymentTopologyDictionary.json")
pkill -P "$GDS_PID"            # the processes fprime-gds started
kill "$GDS_PID" "$FSW_PID"

# Unit-test job
fprime-util generate --ut
fprime-util build --all --ut -j4
fprime-util check --all -j4 --pass-through --output-on-failure
```

---

## Which Actions a Project Can Use

[nasa/fprime-actions](https://github.com/nasa/fprime-actions) holds more actions than this workflow uses. Its top-level README does not describe them for project use; each action's inputs are in its own `action.yml`.

These actions take their paths as inputs and make no assumption about the repository:

| Action | What it does |
| --- | --- |
| `setup` | Installs the F´ tools from the requirements file of the F´ checkout at `location` |
| `build` | `fprime-util generate` and `fprime-util build` |
| `run-unit-tests` | `fprime-util generate --ut`, `build --all --ut` and `check --all` |
| `run-integration-tests` | Starts the GDS and the deployment, then runs `pytest` |
| `ccache`, `output-cleaner` | Called by `setup` and `build`; a workflow does not need to call them itself |
| `setup-aarch64-toolchain` | Downloads an AArch64 Linux cross-compiler from `toolchain-url` and adds it to the `PATH`; see [Cross-Compile in CI](#cross-compile-in-ci) |
| `build-with-aarch64-toolchain` | Does the same, then runs `fprime-util generate aarch64-linux` and `fprime-util build aarch64-linux` in the current directory. It has no inputs for the working directory or job count. |
| `run-tsan-tests` | Builds and runs the unit tests with ThreadSanitizer |
| `make-space` | Deletes preinstalled software from an Ubuntu runner to free disk space |

The remaining actions are built around the F´ repository's own process. They are not a starting point for a new project:

| Actions | What they assume |
| --- | --- |
| `coverage-common`, `coverage-check`, `coverage-update`, `coverage-comment`, `component-checks`, `codeql-publish` | A `coverage/<branch>` baseline branch that CI writes to and pull requests are compared against |
| `checklist-setup`, `checklist-run`, `checklist-evidence`, `checklist-collect`, `checklist-summary`, `clang-tidy-scan` | The F´ Component Development Checklist and its tooling |
| `soak-setup`, `soak-test`, `soak-summary` | A target machine that keeps a deployment and a GDS running between workflow runs |
| `timing-check` | A history of successful runs to compare job durations against |
| `workflows-done` | Several workflows whose combined completion starts a follow-up `workflow_run` job |
| `external-repository-setup`, `get-pr-branch`, `upgrade-package` | A second repository, or a matching branch in one, used together with the repository under test |
| `ccb-resolver` | A GitHub Projects board that records Change Control Board decisions |

The reusable workflows in the F´ repository's `.github/workflows/` (`reusable-project-builder.yml`, `reusable-project-ci.yml`) are of the same kind. They check out another repository and overlay the F´ revision under test onto it. Do not call them from a project.

---

## Cross-Compile in CI

The starter workflow builds for the runner itself. To also compile for AArch64 Linux, add a job that installs a cross-compiler before the build and passes the toolchain name to `build`:

```yaml
  cross-compile:
    name: "Cross-Compile (aarch64-linux)"
    runs-on: ubuntu-22.04
    steps:
      - name: "Checkout project"
        uses: actions/checkout@v4
        with:
          submodules: recursive
      - name: "Setup F´ toolchain"
        uses: nasa/fprime-actions/setup@devel
        with:
          location: lib/fprime
      - name: "Setup aarch64-linux toolchain"
        uses: nasa/fprime-actions/setup-aarch64-toolchain@devel
        with:
          toolchain-url: https://developer.arm.com/-/media/Files/downloads/gnu-a/10.2-2020.11/binrel/gcc-arm-10.2-2020.11-x86_64-aarch64-none-linux-gnu.tar.xz
      - name: "Build"
        uses: nasa/fprime-actions/build@devel
        with:
          target-platform: aarch64-linux
          jobs: "4"
```

`toolchain-url` is required. The URL above is the one `build-with-aarch64-toolchain` uses by default. The binary is written to `build-artifacts/aarch64-linux/MyProject_MyDeployment/bin/`. It cannot run on the runner, so this job has no integration-test step.

For any other target, install its compiler in a step of your own and pass the toolchain name as `target-platform`. See [CMake Toolchains](../../user-manual/build-system/cmake-toolchains.md).

---

## A Component Library

A repository that holds an [F´ library](../develop/develop-fprime-libraries.md) can run the build and unit-test checks on itself. A library alone has no root `CMakeLists.txt`, no `settings.ini` and no F´ checkout, so add all three to the library repository:

```text
my-library/
├── CMakeLists.txt
├── library.cmake
├── settings.ini
├── lib/
│   └── fprime/                 # F´ as a git submodule
└── MyLibrary/
    └── Components/
        └── Blinker/
```

The root `CMakeLists.txt` loads F´ and registers no module of its own:

```cmake
cmake_minimum_required(VERSION 3.24.2)
project(MyLibrary C CXX)

include("${CMAKE_CURRENT_LIST_DIR}/lib/fprime/cmake/FPrime.cmake")
fprime_setup_included_code()
```

`settings.ini` names the repository itself as a library, which makes the build read `library.cmake`:

```ini
[fprime]
project_root: .
framework_path: ./lib/fprime
library_locations: .

default_cmake_options:  FPRIME_ENABLE_FRAMEWORK_UTS=OFF
                        FPRIME_ENABLE_AUTOCODER_UTS=OFF
```

With these files, `fprime-util generate` and `fprime-util build` compile the modules listed in `library.cmake`, and the unit-test commands build and run their unit tests. Use the workflow from Step 4 without the "Integration Tests" and "Archive logs" steps.

This layout has no deployment, so it does not check that the components link into a topology and it runs no integration tests. This guide does not cover adding a test deployment to a library repository.

---

## Current Limits

* **The actions have no releases.** `nasa/fprime-actions` has one branch, `devel`, and no tags. `@devel` follows every change to the actions. To freeze them, replace `@devel` with a commit SHA.
* **One configuration per CMake run.** Every deployment registered in the root `CMakeLists.txt` builds in the same CMake run, so they must share one configuration and one toolchain. A deployment that needs a different configuration cannot be built by the same `build` step.
* **Integration tests run on native Linux only.** The paths under `build-artifacts/Linux/` and the `ubuntu-22.04` runner are specific to a native Linux build. A cross-compiled binary cannot run on the runner, and the only toolchain action is for AArch64 Linux (see [Cross-Compile in CI](#cross-compile-in-ci)).
* **No coverage in the starter workflow.** The coverage actions compare against a `coverage/<branch>` baseline branch. This guide does not cover setting that up in a project.
* **Fixed startup delay.** `run-integration-tests` waits a fixed `startup-delay` (default ten seconds) before running `pytest`. Raise it if the deployment is slow to start on the runner.
* **Pull requests only read the compiler cache.** A pull request run restores `ccache` data but does not save it; only `push` runs save. Until the workflow has run once on the default branch, every pull request compiles from scratch. A job that fails saves no cache.
* **Old compiler caches are not deleted.** Each `push` run saves a new copy of the cache and then tries to delete the copies saved by earlier runs. Deleting a cache needs the `actions: write` permission. With `permissions: contents: read`, as in the starter workflow, the run logs the warning `Could not prune superseded ccache copies: HTTP Error 403` and still passes. The old copies stay until GitHub evicts them. Adding `actions: write` to `permissions` is what the action expects for deletion; this guide has not run the workflow with it.
