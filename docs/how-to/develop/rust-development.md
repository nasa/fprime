# Develop Components in Rust

This guide shows how to implement F Prime components in Rust, build and run a deployment that contains them, and command them from a sequence.

[`fprime-rust`](https://github.com/lestarch-autobot/fprime-rust) is an F Prime autocoder plugin with a small Rust runtime. It autocodes the bindings between a component's C++ base class and an implementation written in Rust, so that the rest of the system calls the Rust component like any other component. The FPP model stays the source of truth: Rust replaces only the hand-written `.cpp` and `.hpp` of the component.

For a complete project, see the [F Prime Rust Reference](https://github.com/lestarch-autobot/fprime-rust-reference). The commands and examples below come from it.

> [!IMPORTANT]
> This guide needs the branch [`rust-archive`](https://github.com/lestarch-autobot/fprime/tree/rust-archive) of the fork `lestarch-autobot/fprime`. The part of the build system that builds Rust code into an executable is not in `nasa/fprime`. The reference project already uses the branch; [Project Setup](#project-setup) shows how to use it in your own project.

---

## Contents

- [When to Use This](#when-to-use-this)
- [Why Rust](#why-rust)
- [Prerequisites](#prerequisites)
- [Rust in F Prime](#rust-in-f-prime)
- [One Rust Archive per Executable](#one-rust-archive-per-executable)
- [Panics](#panics)
- [Project Setup](#project-setup)
- [Create the Component](#create-the-component)
- [Set Up the Deployment](#set-up-the-deployment)
- [Build and Run](#build-and-run)
- [Command Rust Components from a Sequence](#command-rust-components-from-a-sequence)
- [Passing Data Between Rust and F Prime](#passing-data-between-rust-and-f-prime)
- [Testing](#testing)
- [Known Limits](#known-limits)
- [Troubleshooting](#troubleshooting)
- [References](#references)

## When to Use This

Use this guide when you:

- Have existing Rust code that you wish to integrate into an F Prime project
- Want the memory safety of Rust for a component without leaving the F Prime component model
- Want to explore F Prime development through Rust

## Why Rust

Reasons to implement a component in Rust rather than C++:

1. Rust checks memory and thread safety at compile time and has no garbage collector, which rules out whole classes of memory errors.
2. Rust compiles to a static library linked into the deployment executable: there is no interpreter, no extension module, and no change to how the deployment starts or runs.
3. The generated bindings expose the component's commands, events, telemetry, parameters, and ports as plain Rust methods, so the implementation reads like the C++ one.

Prefer C++ for a component whose interface uses types `fprime-rust` does not yet support (structs, arrays, `Fw.Buffer`, see [Rust in F Prime](#rust-in-f-prime)), or that must share code with existing C++ libraries. The FPP model does not change when a component moves between the two languages.

> [!CAUTION]
> `fprime-rust` is a young project (version 0.1.0) and has not been through a flight qualification. A Rust panic is a FATAL event, as a failed `FW_ASSERT` is, and with F Prime's `Svc.FatalHandler` it ends the flight software (see [Panics](#panics)). The Rust standard library is available to components, so avoiding memory allocation after initialization is up to the author of the component. Evaluate with care before electing to use `fprime-rust` on a flight system.

## Prerequisites

- A working F Prime development environment and an F Prime project
- Python 3.10 or newer in the virtual environment used to build the project
- A Rust toolchain installed with [`rustup`](https://rustup.rs), providing `cargo` and `rustc` on the `PATH`. F Prime needs Rust 1.81 or newer, and 1.87 or newer for a deployment that includes `Svc.WasmSequencer`. Versions older than 1.87 have not been tested.

    ```bash
    curl https://sh.rustup.rs -sSf | sh -s -- -y && source ~/.cargo/env
    cargo --version
    ```

- Linux x86_64. `fprime-rust` reads the FPP model with [`fprime-fpp-python`](https://pypi.org/project/fprime-fpp-python/), which publishes wheels for Linux x86_64, macOS arm64, and Windows x64 only, and only Linux x86_64 has been tested.
- Basic familiarity with FPP, topologies, and Rust development

Tested versions:

| What | Rust | Where |
| --- | --- | --- |
| `fprime-rust` tests, with Rust components and `Svc.WasmSequencer` in one executable | 1.87.0 and 1.100.0 | CI |
| The reference project, with its unit, sequence, and integration tests | 1.100.0 | CI |
| The commands in this guide | 1.100.0 | Ubuntu 22.04 x86_64, GCC 11, Python 3.10, F Prime `rust-archive` at `582b2110e6e` |
| [Project Setup](#project-setup) and [Create the Component](#create-the-component) in a new project, without `Svc.WasmSequencer` | 1.100.0 | The same machine and F Prime revision |

## Rust in F Prime

A component marked for Rust is modeled in FPP, registered in CMake, and implemented in a `<Component>.rs` file next to its model. The build does the rest:

1. For each component annotated `@ fprime-rust`, the `fprime-rust-ac` autocoder reads the FPP model and generates a C++ *shim* and a Rust *base module* into the component's build directory. The shim derives from the autocoded `<Component>ComponentBase` and forwards every handler across an `extern "C"` boundary. The base module declares a `Component` trait with one method per handler and a `Context` type giving the implementation its output ports, events, telemetry channels, and parameters.
2. The build wraps each Rust component in a Cargo library package, a *crate*, and registers it with F Prime. The crate is generated in the build directory too.
3. F Prime compiles the crates that an executable depends on into one static library and links it. See [One Rust Archive per Executable](#one-rust-archive-per-executable).

Components written in C++ run unchanged beside those written in Rust, and the ground system cannot tell them apart: the Rust component has the same commands, events, channels, and parameters, under the same names, as it would in C++.

For each Rust component the build writes these files into its build directory, `build-fprime-automatic-native/<path to component>/`, next to the `<Component>ComponentAc.*` files. None of them is edited by hand:

| Generated file | Contents |
| --- | --- |
| `<Component>.hpp`, `<Component>.cpp` | The C++ shim: a `final` class deriving from `<Component>ComponentBase` whose handlers call into Rust. The topology instantiates this class under the component's usual name. |
| `<component>_base.rs` | The Rust base module: the `Component` trait, `Context`, `InitContext`, and the `extern "C"` entry points. The lower-case component name is the module name. |
| `<Component>.template.rs` | A complete stub implementation of the trait, regenerated whenever the model changes. |

A Rust component may not use the following. Each is rejected with an error naming the offender and the reason:

- Struct and array types, and `Fw.Buffer` or `Fw.Com` arguments
- Serial ports
- State machine instances
- Data product containers
- `ref` port parameters
- A `string` without a `size` as a parameter or port return value

## One Rust Archive per Executable

Every Rust static library contains its own copy of the Rust standard library, or of its `core`, and a panic handler. Two of them in one executable fail to link or leave two Rust runtimes in one process. F Prime therefore builds **one static library per executable**, its *Rust archive*. The archive holds:

- every Rust component the executable depends on, from any module of the project and from any F Prime library
- every other crate the executable depends on, such as the interpreter of `Svc.WasmSequencer`
- one Rust standard library, and F Prime's crate that receives panics

```mermaid
flowchart LR
  A[Rust components of the project] --> S[Rust archive of the executable]
  B[Rust components of F Prime libraries] --> S
  W[fprime_spacewasm, the crate of Svc.WasmSequencer] --> S
  P[fprime_panic, the panic support of F Prime] --> S
  S --> E[deployment executable]
  C[C++ components and generated shims] --> E
```

Nothing in a project configures this. Do not add a `Cargo.toml` to a component, do not link a Rust static library yourself, and do not list the generated `.rs` or `.cpp` files in CMake. An executable without Rust code is left alone: `cargo` does not run for it. Each unit-test executable gets an archive of its own with the components it tests.

**Registering crates.** Rust code enters an archive in one way: a module registers a crate with the CMake function `register_fprime_rust_crate` and lists the crate's target under `DEPENDS`. `fprime-rust` does this for each Rust component. `Svc.WasmSequencer` does it for its WebAssembly interpreter, the third-party package `spacewasm`:

```cmake
register_fprime_rust_crate(Svc_WasmSequencer_spacewasm
    CRATE "${FPRIME_SPACEWASM_DIR}"
    NO_STD
    ENVIRONMENT "WASM_SEQ_CONFIG_DIR=${WASM_SEQ_CONFIG_DIR}"
)
```

Call the function yourself only for Rust code that is not a component, for example a Rust library that a C++ component calls through a C interface. [Rust Code in F´ Executables](https://github.com/lestarch-autobot/fprime/blob/rust-archive/docs/user-manual/build-system/rust.md) in the user manual describes the function and what such a crate has to look like.

**Versions.** The archive uses the third-party versions pinned by the `Cargo.lock` of each crate. For `spacewasm` that is the file in F Prime. The build fails if two crates pin different versions of a package where Cargo can only use one.

**Cargo profile and target.** The profile follows the CMake build type: `Debug`, which unit-test builds use, selects `dev`, where an integer overflow panics; every other build type selects `release`, where it wraps. To run a deployment with the `dev` profile, generate it with `fprime-util generate -DCMAKE_BUILD_TYPE=Debug`, which also builds the C++ code for debugging. Because the two profiles differ, use checked, saturating, or wrapping arithmetic where a value can overflow. The target is the `RUST_TARGET_TRIPLE` of the CMake toolchain file, or else the host.

**Check of the link.** The link fails when it takes Rust code from outside the archive, for example from a Rust static library built by other means. The new executable is deleted and not installed; one that an earlier build put in `build-artifacts/` stays there. A successful check prints nothing. The check has two limits:

- It runs with CMake's Ninja generator, the default of `fprime-util`, and with its Makefile generators. With any other generator CMake warns that the check does not run.
- It guards against mistakes, not intent. It does not find Rust code whose origin was removed on purpose.

**Compiler wrappers.** To compile through a program such as `sccache`, set `RUSTC_WRAPPER` or `CARGO_BUILD_RUSTC_WRAPPER` in the environment of `fprime-util build`. Cargo runs only one wrapper and F Prime needs its own, which then runs yours. A `rustc-wrapper` set in a Cargo configuration file compiles nothing for the archive: the build is slower without it, and its result is the same.

**Network access.** The first `fprime-util build` of a deployment with `Svc.WasmSequencer` downloads `spacewasm`, `spacewasm_c_api`, and `libm` from crates.io into Cargo's home directory (`~/.cargo` by default) and checks them against F Prime's `Cargo.lock`. Later builds need no network. For a machine without network access, run this on a connected machine and copy Cargo's home directory over:

```bash
cargo fetch --locked --manifest-path lib/fprime/Svc/WasmSequencer/fprime_spacewasm/Cargo.toml
```

## Panics

A Rust panic takes the path of a failed `FW_ASSERT`:

1. The message of the panic is logged through `Fw::Logger`, and an F Prime assertion is raised at the Rust file and line.
2. In a deployment with `Svc.AssertFatalAdapter`, which the `CdhCore` subtopology includes, the assertion becomes the FATAL event `AF_ASSERT_0`. Without an assertion hook, F Prime's default assertion handling terminates the program.
3. `Svc.FatalHandler` decides what follows. F Prime's handler waits one second on Linux and terminates the process.
4. The panicking thread does not continue. If the handler of your project keeps the flight software running, the thread waits forever.

The waiting thread keeps every lock it holds, among them the lock of the component whose handler panicked. Any thread that then calls a `sync` or `guarded` port of the component waits forever too, and the queue of an active component fills up. Respond to the FATAL event by restarting; do not carry on with the component.

A failed memory allocation takes the same path, with the size in the message. `Vec::try_reserve` and similar functions therefore raise the assertion instead of returning an error.

These cases do not reach the assertion, because stable Rust offers no way to prevent them:

- A second panic on a thread that is already handling one aborts the process, for example in a Rust component that receives the FATAL event.
- A failed internal check of the Rust standard library (`fatal runtime error`) aborts the process.
- Code that calls `std::process::abort` or `std::process::exit` ends the process, and code that calls `std::panic::set_hook` replaces this path. Do not use them in a component.
- A stack overflow is a segmentation fault, as in C++.

Avoid panics in the first place: validate inputs and use checked arithmetic. The design is described in the [`Fw/Rust` SDD](https://github.com/lestarch-autobot/fprime/blob/rust-archive/Fw/Rust/docs/sdd.md).

## Project Setup

The reference project is already set up this way; these steps are for your own project.

1. Switch the project's F Prime to the branch `rust-archive` of the fork. This assumes that F Prime is the submodule `lib/fprime`, as in a project made with `fprime-bootstrap`:

    ```bash
    git submodule set-url lib/fprime https://github.com/lestarch-autobot/fprime.git
    git submodule set-branch --branch rust-archive lib/fprime
    git -C lib/fprime fetch origin rust-archive
    git -C lib/fprime checkout FETCH_HEAD
    git -C lib/fprime submodule update --init --recursive
    ```

2. Add `fprime-rust` to the project as a submodule that tracks its `devel` branch:

    ```bash
    git submodule add -b devel https://github.com/lestarch-autobot/fprime-rust.git lib/fprime-rust
    ```

3. List it as an F Prime library in the project's `settings.ini`. Separate multiple libraries with `:`.

    ```ini
    [fprime]
    library_locations: ./lib/fprime-rust
    ```

4. Install it into the project's virtual environment, after the F Prime requirements. This installs the `fprime-rust-ac` autocoder with its dependencies, `fprime-fpp-python` and `fprime-cpp-codegen`:

    ```bash
    pip install -r lib/fprime/requirements.txt
    pip install -e lib/fprime-rust
    ```

5. In the project's top-level `CMakeLists.txt`, include `FprimeRust` after `FPrime.cmake` and before `fprime_setup_included_code()`:

    ```cmake
    include("${CMAKE_CURRENT_LIST_DIR}/lib/fprime/cmake/FPrime.cmake")
    include(FprimeRust)
    fprime_setup_included_code()
    ```

    This registers the `fprime_rust` autocoder for normal and unit-test builds. F Prime finds `cargo` and builds the Rust code.

6. Generate the build cache from the root of the project:

    ```bash
    fprime-util generate
    ```

    The output names the Rust toolchain:

    ```
    -- [rust] cargo found at: /home/user/.cargo/bin/cargo
    ```

    F Prime takes `cargo` and `rustc` from the `PATH`. To use another `cargo`, add `-DCARGO=<path to cargo>`; `rustc` must still be on the `PATH`.

## Create the Component

A Rust component consists of an FPP model, a Rust implementation, and a `CMakeLists.txt`. It has no C++ implementation files. Create it in either of two ways. The examples add a component `HelloRust` to `FprimeRustReference/Components` of the reference project; to follow along, clone and build that project first as in [Build and Run](#build-and-run).

**From the template (recommended).** Point `fprime-util new` at the Rust component cookiecutter in `settings.ini`:

```ini
[fprime]
component_cookiecutter: ./lib/fprime-rust/cookiecutters/component
```

Then, from the directory that will hold the component, run:

```bash
fprime-util new --component
```

Answer the prompts for the component's name, description, namespace, and kind (active, passive, or queued), and add the component to the build when asked. Answer **no** to `Generate implementation files?`: that step generates C++ implementation files, which a Rust component does not have. The new component is complete: its model is the one shown [below](#model-the-component), with the name you chose. Continue at [Set Up the Deployment](#set-up-the-deployment), and return to the following sections when changing the component.

**From a C++ component.** Convert an existing component, or one created with F Prime's default cookiecutter (no `component_cookiecutter` in `settings.ini`):

1. Annotate the model as described below.
2. Delete `<Component>.cpp` and `<Component>.hpp`.
3. Remove the `.cpp` file from the component's `CMakeLists.txt`, and the `SOURCES` keyword when nothing is left under it.
4. Run `fprime-util generate -f`, which creates `<Component>.rs` with a stub for each handler.

### Model the Component

Annotate the component with `@ fprime-rust` on its own line directly above the component definition. Everything else is modeled as for a C++ component, including the standard ports that commands, events, telemetry, and parameters require.

```fpp
module FprimeRustReference {
    @ Greets from Rust
    @ fprime-rust
    active component HelloRust {

        @ Place-holder command: reports the greeting it is sent as a Hello event
        async command HELLO(
            greeting: string size 40 @< Greeting to report
        )

        @ Place-holder event: the greeting received by the HELLO command
        event Hello(
            greeting: string size 40 @< Greeting received
        ) severity activity high format "Hello: {}"

        @ Place-holder telemetry channel: count of HELLO commands received
        telemetry HelloCount: U32

        ###############################################################################
        # Standard AC Ports: Required for Channels, Events, Commands, and Parameters  #
        ###############################################################################
        @ Port for requesting the current time
        time get port timeCaller

        @ Port for sending command registrations
        command reg port cmdRegOut

        @ Port for receiving commands
        command recv port cmdIn

        @ Port for sending command responses
        command resp port cmdResponseOut

        @ Port for sending textual representation of events
        text event port logTextOut

        @ Port for sending events to downlink
        event port logOut

        @ Port for sending telemetry channels to downlink
        telemetry port tlmOut

        @ Port to return the value of a parameter
        param get port prmGetOut

        @ Port to set the value of a parameter
        param set port prmSetOut
    }
}
```

### Implement the Component

1. Register the model in the component's `CMakeLists.txt`. No C++ file belongs there:

    ```cmake
    register_fprime_module(
        AUTOCODER_INPUTS
            "${CMAKE_CURRENT_LIST_DIR}/HelloRust.fpp"
    )
    ```

    The build finds `HelloRust.rs` next to the model. List it under `SOURCES` only once it exists: F Prime rejects a listed file that is missing. An implementation split into several files with `mod` needs no entry either: Cargo reports the files it read, and editing one of them rebuilds the archive. List the modules whose ports or types the model uses under `DEPENDS`, as for a C++ component.

2. Generate the build cache:

    ```bash
    fprime-util generate -f
    ```

    `-f` replaces an existing build cache. When the component has no `<Component>.rs`, this creates it with a stub for each handler in the model. It replaces `fprime-util impl`. An existing `<Component>.rs` is never overwritten.

    Every build also writes `<Component>.template.rs` into the component's build directory. After a later change to the model, copy the stubs of the new handlers from there into `<Component>.rs`.

3. Implement the handlers in `<Component>.rs`. The file starts by importing the generated base module, named after the component in lower case:

    ```rust
    //! `FprimeRustReference.HelloRust`: Greets from Rust
    use crate::hellorust_base::*;

    #[derive(Default)]
    pub struct HelloRust {
        hello_count: u32,
    }

    impl Component for HelloRust {
        fn new() -> Self {
            Self::default()
        }

        fn HELLO_cmd_handler(&mut self, ctx: &mut Context<'_>, greeting: &str) -> CmdResponse {
            self.hello_count = self.hello_count.wrapping_add(1);
            ctx.log_ACTIVITY_HI_Hello(greeting);
            ctx.tlmWrite_HelloCount(self.hello_count);
            CmdResponse::Ok
        }
    }
    ```

    The struct holds the component's state; the trait methods are the handlers. Each handler receives `&mut self` and a `Context` for the duration of the call. The names follow the C++ ones:

    | FPP element | Rust |
    | --- | --- |
    | `async`/`sync`/`guarded` input port `p` | `fn p_handler(&mut self, ctx: &mut Context<'_>, port_num: FwIndexType, <args>)` |
    | Output port `p` | `ctx.p_out(port_num, <args>)` |
    | Command `C` | `fn C_cmd_handler(&mut self, ctx: &mut Context<'_>, <args>) -> CmdResponse`; the response is sent for you |
    | Event `E` of severity `S` | `ctx.log_S_E(<args>)`, e.g. `ctx.log_WARNING_LO_Saturated(value, threshold)` |
    | Telemetry channel `T` | `ctx.tlmWrite_T(value)` |
    | Parameter `P` | `ctx.paramGet_P() -> (value, ParamValid)`; `fn parameter_updated(&mut self, ctx: &mut Context<'_>, id: FwPrmIdType)` is called after a `P_PRM_SET` command |
    | Command `C` with an overflow `hook` | `fn C_overflow_hook(ctx: &mut HookContext<'_>, opcode: FwOpcodeType, cmd_seq: u32) -> CmdResponse` |

    `Component::new()` builds the state when the topology constructs the component; `init(&mut self, ctx: &InitContext<'_>)` runs during component initialization. `new` is required; `init` and `parameter_updated` have empty default implementations.

    > [!CAUTION]
    > `new` and `init` run while the topology initializes its components, before any port is connected. Initialize Rust state there, but do not send events, write telemetry, or call ports: `InitContext` deliberately offers none of them.

4. Rebuild. Editing `<Component>.rs` alone needs no `fprime-util generate`; `fprime-util build` rebuilds the Rust archive of every executable that contains the component. When nothing changed, `cargo` does not run.

### Queued Components

A queued Rust component drains its message queue whenever one of its `sync` or `guarded` inputs is called, before that input's handler runs, so that a thread of the deployment delivers the queued messages. Model one such input, typically a `Svc.Sched` port driven by a rate group, and make the other inputs `async`. The reference `RustMonitor` is queued:

```fpp
    @ fprime-rust
    queued component RustMonitor {
        @ Drains the queue once per cycle
        sync input port run: Svc.Sched

        @ Count to check against the limit; dropped when the queue is full
        async input port countIn: FprimeRustReference.Count drop

        @ Set the count limit; zero is rejected; on a full queue the overflow hook responds BUSY
        async command SET_LIMIT(limit: U32) opcode 0 hook
```

Its handlers show a command rejecting an argument, and the overflow hook for a `hook` command:

```rust
    fn SET_LIMIT_cmd_handler(&mut self, ctx: &mut Context<'_>, limit: u32) -> CmdResponse {
        if limit == 0 {
            ctx.log_WARNING_LO_InvalidLimit(limit);
            return CmdResponse::ValidationError;
        }
        self.limit = limit;
        ctx.log_ACTIVITY_LO_LimitSet(limit);
        ctx.tlmWrite_Limit(limit);
        CmdResponse::Ok
    }

    fn SET_LIMIT_overflow_hook(
        _ctx: &mut HookContext<'_>,
        _opcode: FwOpcodeType,
        _cmd_seq: u32,
    ) -> CmdResponse {
        CmdResponse::Busy
    }
```

`Context::last_dispatch()` reports the status of the drain that preceded the call, and `Context::num_msgs_dropped()` the messages dropped so far.

Synchronous connections between Rust components must not form a cycle. Break a cycle with an `async` port, as the reference does: `rustCounter.countOut` reaches `rustMonitor.countIn`, an `async` port, through the C++ `relay` component.

## Set Up the Deployment

A Rust component is instantiated and connected like any other. The deployment needs no annotation and no change to `Main.cpp` or its `CMakeLists.txt`: the build finds the Rust components among an executable's dependencies by itself.

1. **Instantiate the component.** Define the instance in `Top/instances.fpp`:

    ```fpp
    instance helloRust: FprimeRustReference.HelloRust base id 0x10030000 \
      queue size Default.QUEUE_SIZE \
      stack size Default.STACK_SIZE \
      priority 17
    ```

    Then add it to the topology in `Top/topology.fpp`. Without this line the build succeeds, but the component is not part of the deployment:

    ```fpp
    instance helloRust
    ```

2. **Connect it.** Connect its ports in `Top/topology.fpp` as for a C++ component. The standard command, event, telemetry, parameter, and time ports connect automatically through the `command`, `event`, `telemetry`, `param`, and `time` connection graphs.

3. **List its channels.** If the deployment defines telemetry packets (`Top/ReferenceDeploymentPackets.fppi` in the reference), add the component's channels to a packet or to the `omit` list, as for any component. For `HelloRust` that is `helloRust.HelloCount`.

4. **Build.** Run `fprime-util build` from the root of the project.

The reference deployment has three Rust components of three kinds, from two F Prime libraries, and one C++ component between them:

| Component | Kind | Language | Purpose |
| --- | --- | --- | --- |
| `FprimeRustReference.RustCounter` | active | Rust | Counter with commands, events, telemetry, and a `THRESHOLD` parameter |
| `FprimeRustReference.RustMonitor` | queued | Rust | Compares each count with a commanded limit |
| `RustUtilities.RollingStats` | passive | Rust | Statistics of the counts. Lives in a second library, `lib/rust-utilities`, listed in `library_locations` |
| `FprimeRustReference.Relay` | passive | C++ | Forwards counts from `RustCounter` to `RustMonitor` |

A count travels from Rust to C++ to Rust to Rust:

```fpp
rustCounter.countOut -> relay.countIn
relay.countOut       -> rustMonitor.countIn
rustMonitor.sampleOut -> rollingStats.sampleIn
```

## Build and Run

1. Clone the reference with its submodules, and install its requirements into a virtual environment:

    ```bash
    git clone --branch devel --recurse-submodules https://github.com/lestarch-autobot/fprime-rust-reference.git
    cd fprime-rust-reference
    python3 -m venv fprime-venv
    . fprime-venv/bin/activate
    pip install -r requirements.txt
    ```

2. Build from the root of the project:

    ```bash
    fprime-util generate
    fprime-util build
    ```

    `fprime-util generate` lists the crates of the deployment's Rust archive:

    ```
    -- [rust] FprimeRustReference_ReferenceDeployment links the Rust crates: fprimerustreference_rustcounter, fprimerustreference_rustmonitor, Svc_WasmSequencer_spacewasm, rustutilities_rollingstats
    ```

    The build then compiles them (paths left out):

    ```
    Building the Rust archive of FprimeRustReference_ReferenceDeployment
       Compiling libm v0.2.16
       Compiling fprime-rust v0.1.0
       Compiling spacewasm_c_api v0.8.0-rc.6
       Compiling fprime_spacewasm v0.0.0
       Compiling fprime_panic v0.0.0
       Compiling fprimerustreference_rustcounter v0.1.0
       Compiling fprimerustreference_rustmonitor v0.1.0
       Compiling rustutilities_rollingstats v0.1.0
       Compiling spacewasm v0.8.0-rc.6
       Compiling fprime_rust_FprimeRustReference_ReferenceDeployment v0.0.0
        Finished `release` profile [optimized] target(s)
    ```

    The executable and the dictionary are installed to `build-artifacts/<platform>/FprimeRustReference_ReferenceDeployment/`.

3. Start the GDS from the root of the project. It also starts the flight software, and serves its GUI at `http://127.0.0.1:5000`:

    ```bash
    fprime-gds --app build-artifacts/*/FprimeRustReference_ReferenceDeployment/bin/FprimeRustReference_ReferenceDeployment
    ```

    > [!NOTE]
    > The flight software runs in the directory of its executable, so uplinked files and `PrmDb.dat` are stored there. Without `--app`, the GDS looks for the only file in that directory and stops with `Multiple app candidates` once there are more.

4. Send commands to the Rust components from the GDS GUI, or with `fprime-cli` from the root of the project in a second terminal with the same virtual environment:

    ```bash
    fprime-cli command-send ReferenceDeployment.rustCounter.RESET
    fprime-cli command-send ReferenceDeployment.rustMonitor.SET_LIMIT --arguments 20
    fprime-cli command-send ReferenceDeployment.rustCounter.BUMP --arguments 42
    fprime-cli command-send ReferenceDeployment.rustCounter.THRESHOLD_PRM_SET --arguments 50
    fprime-cli command-send ReferenceDeployment.rustCounter.BUMP --arguments 42
    sleep 2
    fprime-cli command-send ReferenceDeployment.rollingStats.REPORT
    ```

    `rustMonitor` handles its queue once per second, hence the pause before the report. The *Events* tab shows these events among those of the command dispatcher; the events of `rustMonitor` may arrive later than listed:

    ```
    RustCounter reset to 0
    RustMonitor limit set to 20
    RustCounter bumped to 42
    RustCounter saturated at 50 (threshold 50)
    RustMonitor count 42 exceeds limit 20
    RustMonitor count 50 exceeds limit 20
    RollingStats: 3 samples, min 0, max 50, mean 30.667
    ```

    The *Channels* tab shows `rustCounter.Counter` at 50, `rustMonitor.Exceedances` at 2, and `rustMonitor.MeanCount` at 30.67. `THRESHOLD_PRM_SET` is the parameter-set command FPP generates for the `THRESHOLD` parameter; the Rust implementation reads the new value with `ctx.paramGet_THRESHOLD()`.

    With `helloRust` added to the deployment as in [Set Up the Deployment](#set-up-the-deployment), this command reports the event `Hello: hello from Rust` and increments `HelloCount`:

    ```bash
    fprime-cli command-send ReferenceDeployment.helloRust.HELLO --arguments "hello from Rust"
    ```

    To watch from the command line instead of the GUI, start `fprime-cli events` and `fprime-cli channels` before sending the commands: they report what arrives after they connect.

5. See what a panic does. The reference's `RustCounter` has a command that panics:

    ```bash
    fprime-cli command-send ReferenceDeployment.rustCounter.PANIC
    ```

    The *Events* tab shows the FATAL event `AF_ASSERT_0` with the file and line of the `panic!` in `RustCounter.rs`, and the flight software ends one second later. The command is never reported as completed, because its handler did not return.

6. Stop the GDS and the flight software with CTRL-C. Start the GDS again to go on.

## Command Rust Components from a Sequence

A Rust component is commanded from a sequence like any other. The reference deployment includes both `Svc.CmdSequencer` (`cmdSeq`) and `Svc.WasmSequencer` (`wasmSeq`), which runs sequences compiled to WebAssembly. [Advanced Sequencing in F´ with Rust](../../user-manual/gds/wasm-rust.md) explains how to write them. The sequences of the reference are in `test/int/sequences`; `rust_components` commands all three Rust components, reads their telemetry back, and handles a refused command.

1. Install the WebAssembly target and [`fprime-wasm`](https://github.com/fprime-community/fprime-wasm):

    ```bash
    rustup target add wasm32v1-none
    cargo install --locked fprime-wasm@0.2.0-rc.8
    ```

2. After building the deployment, whose dictionary the sequences are compiled against, build the sequences, test them against a simulated deployment, and check that they fit the limits of the sequencer:

    ```bash
    cd test/int/sequences
    fprime-wasm build
    fprime-wasm test
    fprime-wasm verify
    cd ../../..
    ```

    `fprime-wasm verify` ends with `All 2 modules fit.`

3. With the GDS running as [above](#build-and-run), uplink the sequence in the *Uplink* tab: enter `.` as the *Destination Folder*, add the file `test/int/sequences/target/wasm32v1-none/release/rust_components.wasm`, and select *Begin Uplink*. The destination is a folder, not a file name; `.` is the directory the flight software runs in. The event `FileReceived` reports `Received file ./rust_components.wasm`.

4. Run it from the *Commanding* tab with this command string:

    ```
    ReferenceDeployment.wasmSeq.RUN, "rust_components.wasm", BLOCK
    ```

    or from the command line:

    ```bash
    fprime-cli command-send ReferenceDeployment.wasmSeq.RUN --arguments rust_components.wasm BLOCK
    ```

    The events of the three Rust components follow, and the run ends with `Rust components answered as expected` and `Sequence at index 0 finished successfully`. The warnings `RustMonitor count 42 exceeds limit 20` and `RustMonitor rejected limit 0` are part of the sequence.

> [!TIP]
> A sequence issues its commands back to back, so it can log more events at once than the default event queue of `CdhCore` holds, 10. Events that do not fit are dropped and counted in `CdhCore.events.EventsDropped`. Raise `CdhCoreConfig.QueueSizes.events` in a deployment that runs such sequences.

## Passing Data Between Rust and F Prime

- FPP numeric types map to the Rust type of the same width and signedness: `U8`..`U64` to `u8`..`u64`, `I8`..`I64` to `i8`..`i64`, `F32`/`F64` to `f32`/`f64`, `bool` to `bool`. Type aliases resolve to their underlying type.
- An FPP enum maps to a Rust enum of the same name. Two enums with the same simple name in different modules cannot both be used by one component.
- Strings arrive in handlers as `&str` and are passed to events, telemetry, and output ports as `&str`. The shim copies them into the F Prime string of the declared size: a string that does not fit is truncated to that size, and at the first NUL character it contains. A `string` parameter or port return value must declare a `size`, which becomes the Rust buffer length.
- `CmdResponse` mirrors `Fw::CmdResponse` (`Ok`, `InvalidOpcode`, `ValidationError`, `FormatError`, `ExecutionError`, `Busy`); `ParamValid` mirrors `Fw::ParamValid`.
- `Context` borrows the shim's stack frame for one call: it is neither `Send` nor `Sync`, and cannot be stored in the component's state. Store values, not contexts.
- A panic in a handler is not recoverable: it is raised as an F Prime assertion, see [Panics](#panics). Validate inputs and use checked arithmetic instead of letting a panic happen.

## Testing

**Unit tests.** A Rust component is unit tested with the standard C++ test harness: `register_fprime_ut` with a `Tester` class deriving from the autocoded `<Component>GTestBase`. The tester sends commands and invokes ports on the shim, which runs the Rust handlers, and the usual `ASSERT_EVENTS_*`, `ASSERT_TLM_*`, and `ASSERT_from_*` macros check the results. The reference's `RustCounter` registers its tests beside the module:

```cmake
register_fprime_ut(
    AUTOCODER_INPUTS
        "${CMAKE_CURRENT_LIST_DIR}/RustCounter.fpp"
    SOURCES
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/RustCounterTester.cpp"
        "${CMAKE_CURRENT_LIST_DIR}/test/ut/RustCounterTestMain.cpp"
    DEPENDS
        FprimeRustReference_Components_RustCounter
        STest
    UT_AUTO_HELPERS
)
```

and drives the Rust command handler through the queue:

```cpp
this->paramSet_THRESHOLD(100, Fw::ParamValid::VALID);
this->component.loadParameters();
this->sendCmd_BUMP(0, 10, 5);
this->component.doDispatch();
ASSERT_EVENTS_Bumped(0, 5);
```

Build and run the unit tests of the reference, four executables, from the root of the project:

```bash
fprime-util generate --ut
fprime-util check --all
```

> [!CAUTION]
> `fprime-util check --all` also builds the deployment for the unit tests, and F Prime installs it over the one in `build-artifacts/`. The reference prevents this in its top-level `CMakeLists.txt`, between the inclusion of `FPrime.cmake` and `fprime_setup_included_code()`. Do the same in your project, or run `fprime-util build` again before starting the GDS:
>
> ```cmake
> if (BUILD_TESTING)
>     set(FPRIME_INSTALL_DEST "${CMAKE_BINARY_DIR}/build-artifacts")
> endif()
> ```

**Integration tests.** From the ground, a Rust component is indistinguishable from a C++ one, so the [GDS integration test API](../../user-manual/gds/gds-test-api-guide.md) applies unchanged. The tests of the reference, in `test/int`, command the Rust components directly and through sequences on `wasmSeq`. They build the sequences themselves, so `fprime-wasm` must be installed. After `fprime-util build`, start the GDS and the flight software in one terminal:

```bash
. fprime-venv/bin/activate
fprime-gds --gui none --app build-artifacts/*/FprimeRustReference_ReferenceDeployment/bin/FprimeRustReference_ReferenceDeployment
```

and run the tests in a second one:

```bash
. fprime-venv/bin/activate
pytest test/int --dictionary build-artifacts/*/FprimeRustReference_ReferenceDeployment/dict/ReferenceDeploymentTopologyDictionary.json
```

All nine tests pass in about one minute. The last one makes `RustCounter` panic and checks that the FATAL event arrives. It ends the flight software, so start the GDS again before the next run.

A tenth test shows that the panic itself stops only the thread that panicked. It needs the deployment of the unit-test build, which has a FATAL handler that does nothing; the [README of the reference](https://github.com/lestarch-autobot/fprime-rust-reference/blob/devel/README.md#testing) has the commands.

## Known Limits

- **F Prime version.** `fprime-rust` needs the fork branch named at the beginning of this guide. It does not build with `nasa/fprime`.
- **Platforms.** Rust components have been built and run on Linux x86_64 only: not on macOS or Windows, and not on a target they were cross-compiled for.
- **Shared libraries.** A shared library that an executable links takes the Rust code from the executable. One that is loaded at run time has a Rust archive of its own, so a process with Rust code that loads it holds two Rust runtimes. Link the code into the executable instead.
- **Third-party crates.** A Rust component can use the Rust standard library and its own files, but no other crate: its generated `Cargo.toml` has no place to name one.
- **Panics.** [Panics](#panics) lists the cases that end the process without a FATAL event.
- **Interfaces.** The FPP elements listed in [Rust in F Prime](#rust-in-f-prime) are not supported.

## Troubleshooting

| Symptom | Cause |
| --- | --- |
| `This F Prime has no register_fprime_rust_crate` at `fprime-util generate` | `lib/fprime` is a version of `nasa/fprime`. Switch it to the fork branch as in [Project Setup](#project-setup). |
| `[rust] <executable> depends on the Rust crate <crate>: cargo not found`, or `ReferenceDeployment requires Rust 1.87 or newer` in the reference | No Rust toolchain on the `PATH`, or one that is too old. Install or update it with `rustup`, and run `source ~/.cargo/env`. |
| `[rust] rustc cannot build for <target> with the Rust standard library` | `rustc` is not on the `PATH`, or the standard library of a cross-compilation target is missing: `rustup target add <target>`. |
| ``failed to get `spacewasm` as a dependency`` at `fprime-util build` | The first build of a deployment with `Svc.WasmSequencer` has no network access and Cargo's home directory lacks the crates. See *Network access* in [One Rust Archive per Executable](#one-rust-archive-per-executable). |
| `it links Rust code that is not from its Rust archive: ...` | The executable links another Rust static library. Register that code with `register_fprime_rust_crate`, or keep it out of the executable. |
| `[fprime_rust] fprime-rust-ac failed for <module>` | The model uses an element `fprime-rust` rejects. The message that follows names it: `unsupported element <name>: <reason>`. |
| `Could not find FPRIME_RUST_AC` | The autocoder is not installed in the active virtual environment: `pip install -e lib/fprime-rust`. |
| `error: invalid telemetry packet set` | A new channel is not listed in the deployment's telemetry packets or `omit` list. |
| `` error[E0425]: cannot find type `<Component>` `` or `` error[E0046]: not all trait items implemented `` from `cargo build` | `<Component>.rs` does not define the struct, or lacks a handler, that the model asks for. Copy it from `<Component>.template.rs`. |
| `Multiple app candidates in binary location` from `fprime-gds` | An uplinked file or a parameter file is next to the executable. Pass `--app` as in [Build and Run](#build-and-run). |
| `Address already in use` from `fprime-gds` | A GDS or flight software from an earlier run is still running. Stop it: `pgrep -af fprime` lists the processes. |
| `FileOpenError` after an uplink from the GUI | The *Destination Folder* names a file or a folder that does not exist. Enter `.`. |
| `fprime-cli events` shows no events for commands already sent | The command-line tools report only what arrives after they connect. Start them first, or use the GDS GUI. |
| The FATAL event `AF_ASSERT_0` names a Rust source file, and the flight software ends | A Rust handler or the sequencer's interpreter panicked, or an allocation failed. The message in the log of the flight software, before the assertion, gives the reason. See [Panics](#panics). |
| A component stops responding after a FATAL event, and the flight software runs on | The FATAL handler does not end the process, and the thread that panicked waits forever with the component's lock. Restart the flight software. |

## References

- [F Prime Rust](https://github.com/lestarch-autobot/fprime-rust): autocoder, runtime, and the [software design document](https://github.com/lestarch-autobot/fprime-rust/blob/devel/docs/sdd.md) with the type table and requirements
- [F Prime Rust Reference](https://github.com/lestarch-autobot/fprime-rust-reference/tree/devel)
- [Rust Code in F´ Executables](https://github.com/lestarch-autobot/fprime/blob/rust-archive/docs/user-manual/build-system/rust.md) and the [`Fw/Rust` SDD](https://github.com/lestarch-autobot/fprime/blob/rust-archive/Fw/Rust/docs/sdd.md): how F Prime builds Rust code and handles panics
- [`fprime-rust` runtime crate](https://github.com/lestarch-autobot/fprime-rust/blob/devel/runtime/README.md)
- [Advanced Sequencing in F´ with Rust](../../user-manual/gds/wasm-rust.md) and the [`Svc.WasmSequencer` SDD](../../../Svc/WasmSequencer/docs/sdd.md)
- [Develop Components in Python](./python-development.md): the same approach for Python
- [Unit Testing](../../user-manual/overview/unit-testing.md)
- [The Rust Programming Language](https://doc.rust-lang.org/book/) and [`rustup`](https://rustup.rs)
