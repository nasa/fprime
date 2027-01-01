# Build Several Deployments in One Project

This How-To describes how to keep several [deployments](../../user-manual/overview/proj-dep.md) in one project
repository: deployments that share everything, deployments for different platforms, and deployments that need
different configuration or libraries. It is intended for engineers who can already create a project, a component and
a deployment and now need a second deployment next to the first.

## Applicability

The answer depends on what differs between the deployments. The rule behind every case is the same: **one project
has one configuration, one `settings.ini` and one set of libraries.** A project is a directory whose `CMakeLists.txt`
calls `project()`. Deployments that agree on all three share a project; a deployment that needs a different one gets
its own project folder.

| The deployments differ in | What to do | Section |
| --- | --- | --- |
| Topology only | Add both to the project | [Deployments That Share a Configuration](#deployments-that-share-a-configuration) |
| Platform or toolchain only | Guard each deployment with `restrict_platforms()` | [Deployments for Different Platforms](#deployments-for-different-platforms) |
| Libraries used, when every deployment's build can include all of them | List every library in the project's `settings.ini` | [Deployments That Use Different Libraries](#deployments-that-use-different-libraries) |
| Configuration, `settings.ini` values, or a library another deployment's build cannot include | Make each deployment directory its own project folder | [Deployments With Different Configuration, Settings or Libraries](#deployments-with-different-configuration-settings-or-libraries) |

## Current Limits

These are limits of F´ today, not of the layouts below.

- **Configuration is per project, not per deployment.** Configuration files are matched by file name across the whole
  build and the last registered override wins (see
  [How Configuration Is Assembled](../../user-manual/build-system/configuration.md#how-configuration-is-assembled)).
  If two deployments in the same project each override `CdhCoreConfig.fpp`, both deployments are built with the copy
  registered last. The build does not warn about this.
- **`settings.ini` is per project, not per deployment.** `fprime-util` and CMake read the `settings.ini` beside the
  `CMakeLists.txt` that calls `project()`. Every deployment in that project gets the same `library_locations`,
  default toolchain and CMake options.
- **There is no command that builds several projects or several toolchains.** Each project folder and each toolchain
  is generated and built by its own `fprime-util` commands.
- **The GDS finds a deployment automatically only when it was built for the host platform**, see
  [Run the GDS](#run-the-gds).

## Project Layout

The examples use a project created with `fprime-bootstrap project` named `my-project`, with two deployments,
`FlightDeployment` and `SimDeployment`, created by running `fprime-util new --deployment` twice in the project root,
and one component, `Blinker`, created with `fprime-util new --component` in `MyProject/Components`.

```
my-project/
├── CMakeLists.txt          # calls project(); adds MyProject and the deployments
├── settings.ini            # one per project
├── lib/fprime/
├── MyProject/
│   └── Components/
│       └── Blinker/        # shared by both deployments
├── FlightDeployment/
│   ├── CMakeLists.txt      # register_fprime_deployment()
│   ├── Main.cpp
│   └── Top/
└── SimDeployment/
    ├── CMakeLists.txt
    ├── Main.cpp
    └── Top/
```

Code used by more than one deployment belongs in the project-wide directory (`MyProject/` above), which the project
`CMakeLists.txt` adds before any deployment. Each topology then instantiates the shared component:

```
# FlightDeployment/Top/instances.fpp and SimDeployment/Top/instances.fpp
instance blinker: MyProject.Blinker base id 0x10005000 \
  queue size Default.QUEUE_SIZE \
  stack size Default.STACK_SIZE \
  priority 39
```

```
# FlightDeployment/Top/topology.fpp and SimDeployment/Top/topology.fpp
instance blinker
```

A group of connected components shared by several deployments is a subtopology; see
[Develop Subtopologies](develop-subtopologies.md). Code shared between projects is a library; see
[Develop an F´ Library](develop-fprime-libraries.md).

## Deployments That Share a Configuration

When the deployments use the same platform, libraries and configuration, add each one to the project
`CMakeLists.txt`. `fprime-util new --deployment` offers to do this.

```cmake
# my-project/CMakeLists.txt
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/MyProject")
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/FlightDeployment/")
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/SimDeployment/")
```

Generate once in the project root. Building in the project root builds every deployment; building in a deployment
directory builds that deployment only.

```bash
fprime-util generate
fprime-util build                           # FlightDeployment and SimDeployment

cd FlightDeployment
fprime-util build                           # FlightDeployment only
```

Each deployment is installed to its own directory, with its own dictionary:

```
build-artifacts/Linux/FlightDeployment/{bin,dict,lib}
build-artifacts/Linux/SimDeployment/{bin,dict,lib}
```

Configuration changes go in one project-wide override module, as described in
[Overriding Configuration in a Project](../../user-manual/build-system/configuration.md#overriding-configuration-in-a-project),
and apply to every deployment.

## Deployments for Different Platforms

Each toolchain has its own build cache (`build-fprime-automatic-<toolchain>`), so deployments that differ only in
platform can share a project when each deployment is skipped in the build caches it does not belong to. Call
`restrict_platforms()` as the first statement of the deployment's `CMakeLists.txt`. It takes toolchain names, platform
names or `Posix`, and returns from the file when none match, so nothing below it is added to the build.

```cmake
# FlightDeployment/CMakeLists.txt
restrict_platforms(aarch64-linux)

add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/Top/")

register_fprime_deployment(
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/Main.cpp"
    DEPENDS
        ${FPRIME_CURRENT_MODULE}_Top
)
```

```cmake
# SimDeployment/CMakeLists.txt
restrict_platforms(native)
# ... the same structure as above
```

`native` is the toolchain name of a build that does not cross-compile. Both deployments here run on the `Linux`
platform, so they are told apart by toolchain name, not by platform name.

Generate and build one cache per toolchain from the project root. The toolchain is repeated on every command that is
not for the default toolchain. Toolchain setup is covered in the
[cross-compilation tutorial](../../tutorials/cross-compilation.md).

```bash
fprime-util generate
fprime-util build                           # SimDeployment only

fprime-util generate aarch64-linux
fprime-util build aarch64-linux             # FlightDeployment only
```

`fprime-util generate` reports each skipped deployment:

```
-- Neither toolchain native nor platform Linux supported for module FlightDeployment
```

The results are installed by toolchain:

```
build-artifacts/Linux/SimDeployment/{bin,dict,lib}
build-artifacts/aarch64-linux/FlightDeployment/{bin,dict,lib}
```

The deployments still share the project's configuration, `settings.ini` and libraries. Deployments that also need
different configuration become
[their own project folders](#deployments-with-different-configuration-settings-or-libraries).

> [!NOTE]
> Running `fprime-util build` in the directory of a deployment that is restricted out of the selected build cache
> prints `ninja: no work to do.` and succeeds without building anything. Pass the toolchain:
> `fprime-util build aarch64-linux`.

> [!NOTE]
> `build-artifacts/hashes.txt` is written by every toolchain's build cache, so it holds only the entries of the
> toolchain built last. Projects that decode file-ID assertions must keep a copy per toolchain.

## Deployments With Different Configuration, Settings or Libraries

A deployment that needs its own configuration, `settings.ini` values or `library_locations` must be its own project.
Make each deployment directory a project folder: its `CMakeLists.txt` calls `project()` and a `settings.ini` sits
beside it. Shared code stays in `MyProject/` and every project folder adds it. The repository root is no longer a
project.

```
my-project/
├── lib/
│   ├── fprime/
│   ├── lib-a/
│   └── lib-b/
├── MyProject/                  # shared code, added by every project folder
├── FlightDeployment/
│   ├── CMakeLists.txt          # calls project(FlightDeployment)
│   ├── settings.ini
│   ├── config/                 # configuration of this deployment
│   ├── Main.cpp
│   └── Top/
└── SimDeployment/
    ├── CMakeLists.txt          # calls project(SimDeployment)
    ├── settings.ini
    ├── config/
    ├── Main.cpp
    └── Top/
```

### Convert Each Deployment

Replace the generated `CMakeLists.txt` of each deployment. The project name must be the name of the deployment
directory, and the topology dependency is written `${PROJECT_NAME}_Top` because `FPRIME_CURRENT_MODULE` is not set
in the file that calls `project()`.

```cmake
# SimDeployment/CMakeLists.txt
cmake_minimum_required(VERSION 3.24.2)
project(SimDeployment C CXX)

include("${CMAKE_CURRENT_LIST_DIR}/../lib/fprime/cmake/FPrime.cmake")
fprime_setup_included_code()

add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/../MyProject")
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/config/")
add_fprime_subdirectory("${CMAKE_CURRENT_LIST_DIR}/Top/")

register_fprime_deployment(
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/Main.cpp"
    DEPENDS
        ${PROJECT_NAME}_Top
        LibB_Util
)
```

Add a `settings.ini` with paths relative to the deployment directory. `project_root` still names the repository
root, so module names and include paths are the same in every project folder. `LibB_Util` above is a module of
`lib-b`; `FlightDeployment` lists `../lib/lib-a` and depends on `LibA_Util` instead.

```ini
; SimDeployment/settings.ini
[fprime]
project_root: ..
framework_path: ../lib/fprime
library_locations: ../lib/lib-b

default_cmake_options:  FPRIME_ENABLE_FRAMEWORK_UTS=OFF
                        FPRIME_ENABLE_AUTOCODER_UTS=OFF
```

Create `config/` in the deployment, copy each configuration file to override into it (here
`lib/fprime/Svc/Subtopologies/CdhCore/CdhCoreConfig/CdhCoreConfig.fpp`), edit the copy, and register it:

```cmake
# SimDeployment/config/CMakeLists.txt
register_fprime_config(
        SimDeploymentConfig
    CONFIGURATION_OVERRIDES
        "${CMAKE_CURRENT_LIST_DIR}/CdhCoreConfig.fpp"
    INTERFACE
)
```

### Remove the Root Project

Delete the files that `fprime-bootstrap` generated for the root project, and its build output:

```bash
git rm CMakeLists.txt settings.ini CMakePresets.json
rm -rf build-fprime-automatic-* build-artifacts
```

> [!WARNING]
> Do not keep a root project beside the project folders. `fprime-util` uses the nearest project above the current
> directory, so with a root project a plain `fprime-util build` in `MyProject/Components/Blinker` succeeds and builds
> the component with the root's configuration, which no deployment uses. Without one, the same command stops with
> `Could not detect project directory`.

### Build

Run `fprime-util` in the deployment directory, or name the project folder with `-r` from a shared directory:

```bash
cd SimDeployment
fprime-util generate
fprime-util build                           # SimDeployment, with its own configuration and libraries

cd ../MyProject/Components/Blinker
fprime-util build -r ../../../SimDeployment # Blinker, as built for SimDeployment
```

The build cache and the installed files are kept inside each project folder:
`SimDeployment/build-fprime-automatic-native` and `SimDeployment/build-artifacts/Linux/SimDeployment`. A project
folder is cross-compiled like any project: `fprime-util generate aarch64-linux` in `FlightDeployment`.

`fprime-util new --component` needs a project as well: in `MyProject/Components`, run
`fprime-util new --component -r "$PWD/../../SimDeployment"`.

Each project folder compiles the framework, the libraries and the shared project code again. Two deployments built
this way take about twice the time and disk space of two deployments in one project.

## Deployments That Use Different Libraries

Separate project folders are only needed when a library cannot be part of a deployment's build at all. In the common
case, keep one project, list every library in its `settings.ini` and let each deployment depend on the modules it
uses:

```ini
; my-project/settings.ini
library_locations: ./lib/lib-a:./lib/lib-b
```

```cmake
# FlightDeployment/CMakeLists.txt
register_fprime_deployment(
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/Main.cpp"
    DEPENDS
        ${FPRIME_CURRENT_MODULE}_Top
        LibA_Util
)
```

Every library in `library_locations` is configured in every build cache, but a library module is compiled only when
something being built depends on it. A module of `lib-b` that does not compile for the flight platform therefore does
not break `FlightDeployment` as long as `FlightDeployment` does not depend on it. `fprime-util build --all` and
`fprime-util check --all` build every module and do fail on it.

What cannot be avoided this way is a library that fails while the build cache is being generated, for example one
that requires a package missing from the cross-compilation toolchain. Either the library guards the affected modules
with `restrict_platforms()`, or the deployment that cannot use it becomes
[its own project folder](#deployments-with-different-configuration-settings-or-libraries) whose `settings.ini` leaves
the library out. Per-deployment `library_locations` within one project is not supported; this is tracked in
[nasa/fprime#3869](https://github.com/nasa/fprime/issues/3869).

## Run the GDS

`fprime-gds` looks for `build-artifacts/<host platform>/<name of the current directory>` in the project that
contains the current directory, and otherwise uses the only deployment installed there for the host platform.

```bash
cd FlightDeployment
fprime-gds                                              # finds build-artifacts/Linux/FlightDeployment

cd ..
fprime-gds -d build-artifacts/Linux/SimDeployment       # names the deployment explicitly
```

In the project root with more than one deployment installed, `fprime-gds` stops with
`Multiple deployments found in .../build-artifacts/Linux. Choose using: --deployment`.

> [!WARNING]
> A cross-compiled deployment is not installed under the host platform directory and is never found automatically.
> Run in its directory, `fprime-gds -n` falls back to the only host deployment when there is exactly one, and loads
> that deployment's dictionary without an error. Always name a cross-compiled deployment:
> `fprime-gds -n -d build-artifacts/aarch64-linux/FlightDeployment`.

When each deployment is its own project folder, `fprime-gds` run in the deployment directory finds that deployment.
Elsewhere in the repository it stops with `Not in fprime project and no deployment path provided`; name the
deployment: `fprime-gds -d SimDeployment/build-artifacts/Linux/SimDeployment`.

## Run Unit Tests

Unit tests are built in their own build cache, generated with `--ut`, and that build cache follows the same rules as
the others: one per toolchain and project, holding one configuration. Run in the project root, `fprime-util check`
runs the unit tests of the project's own modules; run in a module directory, it runs that module's tests.

```bash
fprime-util generate --ut
fprime-util check
```

When each deployment is its own project folder, shared code is tested once per project folder, against that
deployment's configuration and libraries:

```bash
cd SimDeployment
fprime-util generate --ut
fprime-util check --all                     # every unit test in this project folder

cd ../MyProject/Components/Blinker
fprime-util check -r ../../../SimDeployment # Blinker's tests, as built for SimDeployment
```

A plain `fprime-util check` in the deployment directory runs only the deployment's own tests and fails with
`No tests were found!!!` when it has none.

## Not Supported

- Two deployments in one project with different contents for the same configuration file.
- A `settings.ini` per deployment within one project, including per-deployment `library_locations`.
- One `fprime-util` command that generates or builds several project folders or toolchains.
- `fprime-util new --deployment` in a repository without a root project. Create the deployments before removing the
  root project.
- The `config_directory` setting, which older answers recommend for per-deployment configuration, is
  [obsolete](../../user-manual/build-system/settings.md).
