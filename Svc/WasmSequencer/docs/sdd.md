# Svc::WasmSequencer

## 1. Introduction

`Svc::WasmSequencer` is an active component.

A sequence engine based around a WebAssembly (Wasm) interpreter.

WasmSequencer is a component that implements the F´ sequencing paradigm to dispatch commands, events, read telemetry parameters and more. It is based around the [WebAssembly](https://webassembly.org/) standard.

The component integrates a [WebAssembly interpreter](https://github.com/nasa/spacewasm) capable of loading validating and executing WebAssembly modules. Two state machines to manage the life-cycle and execution of the interpreter.

## 2. Requirements

| Name         | Description                                                                                                                                                                                    | Rationale                                                                                                                                                                                                                                                                                      | Validation      |
| ------------ | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | --------------- |
| WASM-SEQ-001 | The sequencer shall support loading and validating WebAssembly modules.                                                                                                                        | Sequences are distributed as WebAssembly binaries; a module must be decoded and validated before execution so a malformed or untrusted binary cannot corrupt the host.                                                                                                                         | Unit Test       |
| WASM-SEQ-002 | The sequencer shall support loading multiple named modules so that the exports of one module may be referenced by another.                                                                     | Larger sequences are composed from reusable library modules; naming lets inter-module imports and exports resolve within a single store.                                                                                                                                                       | Unit Test       |
| WASM-SEQ-003 | The sequencer shall allocate its module store for a fixed, configured capacity and shall reset it on a failed load.                                                                            | Flight software forbids heap fragmentation; a fixed-capacity store with a full reset on failure keeps allocation deterministic and returns to a known-good state.                                                                                                                              | Unit Test       |
| WASM-SEQ-004 | The sequencer shall resolve sequence file paths relative to a configurable base directory.                                                                                                     | Onboard sequence storage varies by deployment; a parameterized base directory avoids hard-coding filesystem layout into the flight software.                                                                                                                                                   | Unit Test       |
| WASM-SEQ-005 | The sequencer shall support running sequences with arguments.                                                                                                                                  | Passing arguments at dispatch time lets a single sequence binary be parameterized, so operators can reuse one module across scenarios instead of rebuilding per run.                                                                                                                           | Not Implemented |
| WASM-SEQ-006 | The sequencer shall support invoking a previously loaded module's entry point on demand.                                                                                                       | Decoupling load from invoke lets a module be validated and staged ahead of time, then executed without re-reading the file.                                                                                                                                                                    | Unit Test       |
| WASM-SEQ-007 | The sequencer shall support both blocking and non-blocking sequence execution.                                                                                                                 | Blocking lets a controlling sequence or operator wait for completion; non-blocking allows fire-and-forget dispatch. Both are needed depending on the caller's intent.                                                                                                                          | Unit Test       |
| WASM-SEQ-008 | The sequencer shall bound the number of interpreter instructions executed per cycle.                                                                                                           | Fuelling the interpreter keeps a long-running or malicious guest from starving the component thread and preserves responsiveness to pause and cancellation.                                                                                                                                    | Unit Test       |
| WASM-SEQ-009 | The sequencer shall support pausing a running sequence before the next directive and later resuming it.                                                                                        | Operators need to halt a sequence at a safe point for inspection or intervention and resume it without restarting from the beginning.                                                                                                                                                          | Unit Test       |
| WASM-SEQ-010 | The sequencer shall support cancelling a loading, ready, or running sequence and returning to the idle state.                                                                                  | An operator must be able to abort a misbehaving or unneeded sequence at any point and clear the store to a known-good idle state.                                                                                                                                                              | Unit Test       |
| WASM-SEQ-011 | The sequencer shall fail a sequence whose current blocking host function does not complete within a configurable timeout.                                                                      | A command or serial reply that never arrives would block the sequencer indefinitely; a per-host-function timeout bounds the wait and fails the sequence safely.                                                                                                                                | Unit Test       |
| WASM-SEQ-012 | The sequencer shall let a sequence read the current spacecraft time, telemetry channel values, and parameter values.                                                                           | Time-aware and conditional sequences must branch on the host's authoritative time, live telemetry, and configured parameters rather than guest-local state.                                                                                                                                    | Unit Test       |
| WASM-SEQ-013 | The sequencer shall support dispatching commands.                                                                                                                                              | Command dispatch is the primary mechanism by which a sequence actuates the spacecraft.                                                                                                                                                                                                         | Unit Test       |
| WASM-SEQ-014 | The sequencer shall let a sequence emit events at the non-reserved F´ severities.                                                                                                              | Guest programs need operator-visible logging; restricting to `WARNING_LO`/`HI`, `ACTIVITY_LO`/`HI` and `DIAGNOSTIC` severities prevents untrusted code from triggering the FATAL handler or spoofing command events.                                                                           | Unit Test       |
| WASM-SEQ-015 | The sequencer shall let a sequence sleep for a relative or absolute duration.                                                                                                                  | Sequences must pace their actions against wall-clock time (settling delays, timed maneuvers) without busy-waiting and consuming interpreter fuel.                                                                                                                                              | Unit Test       |
| WASM-SEQ-016 | The sequencer shall let a sequence support invoking a serial output port at a given index.                                                                                                     | General communication with other components (or sequencers) is useful for synchronizing actions or communicating state. Projects can decide how and what capabilities are exposed to sequences.                                                                                                | Unit Test       |
| WASM-SEQ-017 | The sequencer shall let a sequence read a message from a serial input port, either blocking until one arrives or returning immediately when none is queued.                                    | The inverse of WASM-SEQ-016 is needed to support general communication between other components or sequences. Blocking and non-blocking receives are useful mechanisms to implement event driven and polling workloads.                                                                        | Unit Test       |
| WASM-SEQ-018 | The sequencer shall treat a sequence that terminates with a zero return value or a zero exit code as a success, and a non-zero return value, a non-zero exit code, or a panic as a failure.    | Guests need a clean way to end execution; treating a zero return or exit(0) as success and any non-zero return value, non-zero exit code, or panic as a failure lets the host report the correct verdict to the awaiting command.                                                              | Unit Test       |
| WASM-SEQ-019 | The sequencer shall validate all host-function arguments from the guest and never fault the host on invalid input, reporting an event and failing or trapping the sequence instead.            | Untrusted guest code must never be able to crash the host. This covers oversized/undersized buffers, out-of-range or unconnected serial ports, invalid guest memory pointers, and reserved-severity event requests, all of which are rejected gracefully rather than asserting.                | Unit Test       |
| WASM-SEQ-020 | The sequencer shall report its current state, running sequence name, and most recent trap reason as telemetry.                                                                                 | Operators need continuous visibility into what the sequencer is doing and why a sequence stopped without pulling a full event log.                                                                                                                                                             | Unit Test       |
| WASM-SEQ-021 | The sequencer shall count and report sequences succeeded, failed, and cancelled, and commands dispatched and failed.                                                                           | Aggregate counters give operators a quick health indicator and let ground trend sequence and command reliability over a mission.                                                                                                                                                               | Unit Test       |
| WASM-SEQ-022 | The sequencer shall let a running sequence grow its linear memory via `memory.grow` in strictly O(1) time complexity. Disallowed growth shall telemetry reason to operator.                    | Guests that size working buffers at run time need `memory.grow`. Certain kinds of memory growth are O(1) (i.e. increment a counter) while others require O(n) data copy or move (these are not allowed).                                                                                       | Unit Test       |
| WASM-SEQ-023 | The sequencer shall let an operator read, and write (when mutable), a loaded module's exported globals addressed by module and global name.                                                    | Exposing module globals lets ground inspect and adjust sequence state (tuning constants, flags, thresholds) without reloading, and enables coordination through shared globals; type mismatches, immutable targets, and unknown module/global names are rejected without disturbing the store. | Unit Test       |
| WASM-SEQ-024 | The sequencer shall reject a `RUN`, `LOAD`, or `INVOKE` request that arrives while it is already loading or running a sequence, responding `BUSY` without disturbing the in-progress sequence. | The store and interpreter serve one sequence at a time. Reject overlapping requests with `BUSY` keeps execution deterministic and prevents a late or spurious request from corrupting an in-flight sequence.                                                                                   | Unit Test       |
| WASM-SEQ-025 | The sequencer shall report the outcome of every port-requested sequence run on `seqDoneOut`.                                                                                                   | A caller such as `Svc::SeqDispatcher` reserves a sequencer slot the instant it makes the request and releases it only on a done report, so an unreported outcome retires that sequencer for the rest of the mission.                                                                           | Unit Test       |
| WASM-SEQ-026 | The sequencer shall report the guest call stack, as interpreter program counters innermost first, with each command response (`CommandComplete` / `CommandError`), when a sequence reads telemetry or a parameter while the `READ_BACKTRACE_ENABLED` parameter is set (`SequenceBacktrace`), and with the event reporting a sequence that trapped, panicked or failed while awaiting a host function (`SequenceTrapped` / `SequencePanic` / `SequenceHostFailure`). | Ground resolves the program counters against the sequence's symbol file (`fprime-wasm backtrace`) to the source lines that made each call, so operators can trace a sequence's execution and locate a fault without a full instruction trace. Program counters are store-wide: they resolve directly only when a single module is loaded. | Unit Test       |
| WASM-SEQ-027 | The sequencer shall refuse to load a module whose `fp1` CRC32 does not match the bytes that follow it, and shall refuse a module without a leading `fp1` section while the `REQUIRE_CRC` parameter is set. | A sequence corrupted between the ground and the store (uplink, file storage, a partial write) must not run. Clearing `REQUIRE_CRC` admits modules from toolchains that do not yet write the section, with a warning, without weakening the check on modules that carry one. | Unit Test       |
| WASM-SEQ-028 | The sequencer shall let a sequence read the ID base of the sequencer instance executing it. | A deployment may run the same sequence on any of several sequencer instances, each with its own ID base. Reading the ID base lets the sequence derive the command opcodes, telemetry channel ids and event ids of the instance running it (for example, to read its own telemetry) instead of hard-coding one deployment's ids. | Unit Test       |
| WASM-SEQ-029 | The sequencer shall return the key received on `pingIn` on `pingOut` from its own thread, whether idle or running a sequence. | `Svc::Health` detects a hung sequencer thread by a missing ping reply, as it does for `Svc::CmdSequencer`. | Unit Test |

### 2.1. External References

| Document | Identifier / Revision | Type | Governs |
|---|---|---|---|
| [WebAssembly](https://webassembly.org/) | - | Standard | Format and semantics of the modules the sequencer loads, validates and executes |
| [spacewasm](https://github.com/nasa/spacewasm) | - | Software library | Module loading, validation, and instruction execution |

## 3. Design

### 3.1. Component Diagram

![Component Svc.WasmSequencer](img/WasmSequencer.svg)

The design of this component is tightly coupled with the [spacewasm](https://github.com/nasa/spacewasm) WebAssembly engine, which performs module loading, validation, and instruction execution. `Svc::WasmSequencer` is an active component built around two FPP state machines: a **controller** that manages the module lifecycle (load, validate, initialize, run) and an **interpreter** that executes Wasm instructions and services the host functions a running sequence calls.

### 3.2. Ports

| Name | Kind | Type | Description | Requirements |
|---|---|---|---|---|
| `cmdOut` | `output` | `Fw.Com` | Dispatches commands to the command dispatcher (backs the guest `cmd`). | WASM-SEQ-013 |
| `cmdResponseIn` | `async input` | `Fw.CmdResponse` | Receives responses to dispatched commands. | WASM-SEQ-013 |
| `getTlmChan` | `output` | `Fw.TlmGet` | Reads telemetry channel values (backs the guest `tlm`). | WASM-SEQ-012 |
| `getParam` | `output` | `Fw.PrmGet` | Reads parameter values (backs the guest `prm`). | WASM-SEQ-012 |
| `checkTimers` | `async input` | `Svc.Sched` | Periodically drives sleep-wake and host-function-timeout checks. | WASM-SEQ-011, WASM-SEQ-015 |
| `writeTelemetry` | `sync input` | `Svc.Sched` | Optional periodic telemetry write. | WASM-SEQ-020, WASM-SEQ-021 |
| `serialOut` | `output [Wasm.MAX_SERIAL_OUT_PORTS]` | `serial` | Serial output triggered by the guest `serial_send`. | WASM-SEQ-016 |
| `serialIn` | `guarded input [Wasm.MAX_SERIAL_IN_PORTS]` | `serial` | Inbound serial messages, queued per port. | WASM-SEQ-017 |
| `seqRunIn` | `async input` | `Svc.CmdSeqIn` | Request to run a sequence (as the `RUN` command). | WASM-SEQ-025 |
| `seqCancelIn` | `sync input` | `Svc.CmdSeqCancel` | Request to cancel the running sequence (as `CANCEL`). | WASM-SEQ-010 |
| `pingIn` | `async input` | `Svc.Ping` | Health ping request. Dropped when the queue is full. | WASM-SEQ-029 |
| `pingOut` | `output` | `Svc.Ping` | Returns the ping key to `Svc::Health`. | WASM-SEQ-029 |
| `seqStartOut` | `output` | `Svc.CmdSeqIn` | Signalled when a sequence begins running. | - |
| `seqDoneOut` | `output` | `Fw.CmdResponse` | Signalled when a sequence run ends. See the run-reporting contract. | WASM-SEQ-025 |
| `writeTelemetryInternal` | `internal` | - | Performs the `writeTelemetry` work on the component thread. Queued asynchronously, with an overflow hook. | WASM-SEQ-020, WASM-SEQ-021 |
| `cmdIn` | `command recv` | `Fw.Cmd` | Receives the sequencer commands. | WASM-SEQ-001, WASM-SEQ-002, WASM-SEQ-006, WASM-SEQ-007, WASM-SEQ-009, WASM-SEQ-010, WASM-SEQ-023, WASM-SEQ-024 |
| `cmdRegOut` | `command reg` | `Fw.CmdReg` | Registers the sequencer commands. | - |
| `cmdResponseOut` | `command resp` | `Fw.CmdResponse` | Reports status of the sequencer commands. | WASM-SEQ-001, WASM-SEQ-002, WASM-SEQ-006, WASM-SEQ-007, WASM-SEQ-009, WASM-SEQ-010, WASM-SEQ-023, WASM-SEQ-024 |
| `logOut` | `event` | `Fw.Log` | Emits events. | WASM-SEQ-014, WASM-SEQ-018, WASM-SEQ-019, WASM-SEQ-022, WASM-SEQ-023, WASM-SEQ-024, WASM-SEQ-026, WASM-SEQ-027 |
| `logTextOut` | `text event` | `Fw.LogText` | Emits text events. | - |
| `tlmOut` | `telemetry` | `Fw.Tlm` | Emits telemetry channels. | WASM-SEQ-020, WASM-SEQ-021 |
| `timeCaller` | `time get` | `Fw.Time` | Gets the current time. | WASM-SEQ-012 |
| `prmGet` | `param get` | `Fw.PrmGet` | Loads the sequencer's own parameters. | WASM-SEQ-004, WASM-SEQ-008, WASM-SEQ-011, WASM-SEQ-026, WASM-SEQ-027 |
| `prmSet` | `param set` | `Fw.PrmSet` | Saves the sequencer's own parameters. | WASM-SEQ-004, WASM-SEQ-008, WASM-SEQ-011, WASM-SEQ-026, WASM-SEQ-027 |

**Run-reporting.**

`seqStartOut` is emitted once a run has actually entered its `main` function, for a run requested either by the `RUN` command or over `seqRunIn`. `seqDoneOut` then reports how that run ended.

A run can also end *before* it starts:

- Rejected as `BUSY` because the sequencer was already loading or running
- Unable to open or decode its file, missing a usable `main`
- Failing at call setup, trapping in its `start` function, or cancelled while loading.

In that case no `seqStartOut` was emitted. `seqDoneOut` is emitted only if the originating request was from a `seqRunIn` port call.

`LOAD` and `INVOKE` are outside this contract and report neither port.

The serial-port array bounds come from the `Wasm.MAX_SERIAL_OUT_PORTS` / `Wasm.MAX_SERIAL_IN_PORTS` constants in `config/WasmSequencerCfg.fpp`. The component also uses the standard command, event, telemetry, parameter, and time special ports.

### 3.3. State

#### State Machines

This component is driven by two state machines whose (flattened) leaf states are reported in telemetry.

##### Controller

The controller owns the module lifecycle: load, validate, and run. It starts in `IDLE` with no store. `LOAD` reads and validates a module into the store executes it's optional start function and settles in `READY`. `RUN` resets the store, does the same load, and then chains into the module's optional start function and its `main` entry point before returning to `READY`. In the `READY` state an operator may `INVOKE` a loaded module to execute the `main` function. A module's state (memory and globals) is maintained across successful `INVOKE`s. If any failure occurs, the controller will return to `IDLE` which clears the store and drops all state.

A few rules apply regardless of which state the controller is in:

- **A failed load invalidates the whole store.** spacewasm cannot partially roll back a load, so any load failure sends the controller back to `IDLE`, whose entry rebuilds a fresh store.
- **Acknowledgement timing depends on `BLOCK`.** A `NO_BLOCK` caller is acknowledged as soon as the sequence finishes loading (i.e. After the option start finishes running). a `BLOCK` caller (and any pending `WAIT`) is acknowledged only once the `main` run finishes. A run only counts as a success if it exits with a zero return/exit code.
- **The controller rejects concurrent requests.** A `RUN`/`LOAD`/`INVOKE` that arrives while the controller is already loading or running is rejected with `BUSY`.
- **Cancellation goes through the interpreter.** `CANCEL` signals the interpreter, which unwinds execution and reports back so the controller can count the sequence as cancelled. Cancellation will return the controller to idle which clears the store.

The diagram below traces a `RUN`'s nominal life cycle end-to-end. `LOAD` follows the same load/start path but settles in `READY` without invoking `main`. `INVOKE` skips straight to the main-invoke step on a module already loaded by an earlier `LOAD`.

```mermaid
sequenceDiagram
    actor Caller
    participant Ctrl as Controller
    participant Engine as spacewasm
    participant Interp as Interpreter

    Caller->>Ctrl: RUN(file, block)
    Note over Ctrl: enter LOADING*
    Ctrl->>Engine: load module
    Engine-->>Ctrl: loadSucceeded

    opt module has a start function
        Ctrl->>Engine: invokeStart
        Ctrl->>Interp: runEngine
        Note over Ctrl: enter RUNNING_START*
        Interp-->>Ctrl: engineFinished
    end

    Ctrl->>Caller: OK (NO_BLOCK reply, sequence has started)

    Ctrl->>Engine: invokeMain
    Ctrl->>Interp: runEngine
    Note over Ctrl: enter RUNNING_MAIN
    Interp-->>Ctrl: engineFinished
    Ctrl->>Caller: OK (BLOCK caller + any pending WAIT)
    Note over Ctrl: enter READY
```

The full state machine including all the failure points is much more complex though captures the full scope of what the controller manages:

![Controller State Machine Diagram](ControllerStateMachine.svg)

The controller manages the following failure points during a module's load, initialization and execution:

- A module fails to load/validate.
- A cancellation mid-load.
- A module with given name could not be found in the during an `INVOKE`<sup>+</sup>.
- A module's start function could not be invoked<sup>*</sup>.
- A module has an invalid `main` (missing or invalid signature)<sup>+</sup>.
- A module's `main` function could not be invoked<sup>*</sup>.
- The start function exited with error (or trapped).
- The `main` function exited with error (or trapped).

Most failures will clear the store and return to `IDLE`.

**<sup>*</sup>** Function invocations can fail if the stack frame required to run the function overflows the interpreter's allocated stack.

**<sup>+</sup>** Recoverable errors during `INVOKE` that will return to `READY` _without_ clearing the store.

##### Interpreter

![Interpreter State Machine Diagram](InterpreterStateMachine.svg)

The interpreter executes the loaded program and services the host functions it calls, one fuel-bounded slice at a time.

- **Slices are fuel-bounded.** Each slice spins the interpreter loop until it finishes, traps, exhausts its `INSTRUCTION_FUEL`, or a host function call pauses it. Running out of fuel simply starts another slice. A pending `PAUSE` or `CANCEL` is checked between slices, which is where either takes effect.
- **Every host function pauses the interpreter and is dispatched through `AWAITING_RESPONSE`**, but most resolve immediately within that same dispatch: reading time, telemetry, parameters, or the sequencer's ID base, emitting an event, and sending serial output all signal their own resume before the guest ever waits.
- **Two host functions wait for an asynchronous reply.** A dispatched command (`cmd`) awaits its response on `cmdResponseIn`, and a blocking `serial_recv` awaits an inbound message on `serialIn`. Both are bounded by the `HOST_FUNCTION_TIMEOUT_SECS` parameter, checked on each `checkTimers` tick.
- **Sleeps run on their own timer.** `rsleep`/`asleep` wait on a guest-requested wake time rather than the host-function timeout, but are likewise checked each `checkTimers` tick.
- **Completion hands back execution to the controller.** When the program ends, the interpreter records why — a normal finish (with its return code), a guest `exit`/`panic` (with its code), or a byte-code trap (with its reason) — and signals the controller, which emits the matching completion event.

### 3.4. Configuration and Setup

WasmSequencer configuration has two layers: **per-instance runtime setup** through the required `configure()` call (memory-pool sizes and per-port serialIn policy, chosen when the instance is created in the topology), and **compile-time constants** split across three files with different audiences.

#### Per-instance setup: `configure()`

Each instance **must** be configured exactly once at setup — in the topology's `configComponents` phase, after `init()` and before the instance runs anything (see the [Serial Ports](#315-serial-ports) example). `configure()` takes a single `Config` struct plus the allocator; it allocates the instance's backing pools from the supplied `Fw::MemAllocator` (retained so the destructor can free them) and creates the initial interpreter store:

```cpp
void configure(const Config& cfg, Fw::MemAllocator& mallocator);
```

`Config` is default-constructed and then populated field by field. All fields have sensible defaults, so a minimal setup only overrides what it needs:

```cpp
struct SerialInQueueConfig {
    FwSizeType                size         = 0;  // queue size in bytes; 0 = no queue
    SerialInQueueFullBehavior fullBehavior = SerialInQueueFullBehavior::DROP_NEWEST;  // overflow policy
};

struct Config {
    FwSizeType heapPages       = 8;      // interpreter-heap pages to allocate (<= SPACEWASM_MAX_PAGES)
    FwSizeType guestMemorySize = 8192;   // bytes for the shared guest linear-memory pool
    FwSizeType stackSize       = 1024;   // Wasm operand-stack size in 32-bit words (carved from the heap pool)
    FwSizeType maxCodePages    = 256;    // capacity of the code-page pointer table (see below)
    U8         maxGuestModules = 8;      // max modules loadable into the store (<= 255)
    FwSizeType maxDecoderControlFrames = 64;  // validator control frames (max block nesting per function)
    FwSizeType maxDecoderOperands      = 256; // validator operand slots (max operand-stack depth per function)
    FwSizeType serialOutMax    = 0;      // max serial_send payload; 0 leaves serialOut unconfigured
    SerialInQueueConfig serialIn[NUM_SERIALIN_INPUT_PORTS];  // per-index queue size + overflow policy
};
```

For example, in an `instances.fpp`:

```fpp
instance wasmSeq: Svc.WasmSequencer base id 0x10007000 \
    queue size Default.QUEUE_SIZE \
    stack size Default.STACK_SIZE \
    priority 20 {
      phase Fpp.ToCpp.Phases.configObjects """
        Svc::WasmSequencer::Config wasmConfig;
        """
      phase Fpp.ToCpp.Phases.configComponents """
        {
            Svc::WasmSequencer::Config& wasmConfig = ConfigObjects::MyTopology_wasmSeq::wasmConfig;
            wasmConfig.heapPages       = 4;
            wasmConfig.guestMemorySize = 1024 * 8;
            wasmConfig.stackSize       = 1024 * 2;   // 32-bit words
            wasmConfig.serialOutMax    = 0;
            // serialIn queues left at their defaults (all sizes 0)
            wasmSeq.configure(wasmConfig, memAllocator);
        }
        """
    }
```

To use the default settings (serial ports disabled)

```fpp
instance wasmSeq: Svc.WasmSequencer base id 0x10007000 \
  queue size Default.QUEUE_SIZE \
  stack size Default.STACK_SIZE \
  priority 20 {
    phase Fpp.ToCpp.Phases.configComponents """
      wasmSeq.configure(Svc::WasmSequencer::Config(), memAllocator);
      """
  }
```


| Field                     | Purpose                                                                                                                                                                                                                                                                                                                                                                                      |
| ------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `heapPages`               | Number of `SPACEWASM_PAGE_SIZE` pages for the interpreter heap (store + compiled IR). Must be `> 0` and `<= SPACEWASM_MAX_PAGES`.                                                                                                                                                                                                                                                            |
| `guestMemorySize`         | Size in bytes of the guest linear-memory pool, shared by every loaded module (see [Guest Memory](#310-guest-memory)).                                                                                                                                                                                                                                                                            |
| `stackSize`               | Wasm operand-stack size in 32-bit words, carved from the heap pool when the store is created.                                                                                                                                                                                                                                                                                                |
| `maxCodePages`            | Capacity of the compiled-code-page pointer table across all loaded modules. Costs `maxCodePages * sizeof(void*)` in the heap pool up front; the code pages themselves (512 bytes each) are allocated lazily.                                                                                                                                                                                 |
| `maxGuestModules`         | Maximum number of modules loadable into the store. The store's per-module bookkeeping is allocated from the heap pool when the store is created, so a larger value needs a larger heap pool. Capped at `255` by its `U8` type (SpaceWasm addresses modules with a single byte).                                                                                                              |
| `maxDecoderControlFrames` | Validator control-frame capacity lent to spacewasm for each module load; bounds the `block`/`loop`/`if` nesting depth of any one function (the function body counts as one frame). A deeper function fails to load with `ERR_OUT_OF_MEMORY`. Must be `> 0` (asserted in `configure()`). Allocated once in `configure()` (`12` bytes per frame).                                              |
| `maxDecoderOperands`      | Validator operand-stack capacity lent to spacewasm for each module load; bounds the operand-stack depth of any one function. A deeper function fails to load with `ERR_OUT_OF_MEMORY`. SpaceWasm uses at most `32767` slots; storage configured beyond that is allocated but never used. Must be `> 0` (asserted in `configure()`). Allocated once in `configure()` (`2` bytes per operand). |
| `serialOutMax`            | Largest `serial_send` payload copied out of guest memory; a larger request traps the guest. `0` leaves `serialOut` unconfigured (any send traps).                                                                                                                                                                                                                                            |
| `serialIn`                | Per-`serialIn`-index queue config (`.size` in bytes, `.fullBehavior` policy). A `.size` of `0` leaves that index without a queue (all inbound frames on it are dropped). See below.                                                                                                                                                                                                          |
| `mallocator`              | `Fw::MemAllocator` used for every allocation above; the same instance is retained and used to free the pools at destruction.                                                                                                                                                                                                                                                                 |

Each `serialIn[]` element defaults to size `0` (unconfigured indices drop all inbound frames) and `DROP_NEWEST`, then is populated per port index:

```cpp
Svc::WasmSequencer::Config cfg;
cfg.serialIn[PORT] = {
    /* size         */ /* bytes */,   // 0 leaves that index without a queue
    /* fullBehavior */ Svc::WasmSequencer::SerialInQueueFullBehavior::DROP_OLDEST  // or DROP_NEWEST / ASSERT
};
```

Each `serialIn` frame is stored framed as `[U32 length][payload]`, so size a queue as `N * (sizeof(U32) + maxPayload)` to hold `N` messages. The overflow policy applies when a new frame does not fit: `DROP_OLDEST` evicts oldest frames until it fits, `DROP_NEWEST` drops the incoming frame, and `ASSERT` faults the component (reserve this for ports where losing a message is a mission failure).

#### `config/WasmSequencerConfig.hpp`

C++ compile-time constants consumed directly by the component. Per-instance memory sizing — heap page count, guest pool size, Wasm stack size, code-page table capacity, max guest modules, decoder limits, serialOut buffer size, and each serialIn queue's size and overflow policy — is **not** compile-time; it is passed to `configure()` when the instance is set up (see the [Serial Ports](#315-serial-ports) example).

| Constant                       | Value   | Purpose                                                                                     |
| ------------------------------ | ------- | ------------------------------------------------------------------------------------------- |
| `SPACEWASM_PAGE_SIZE`          | -       | Must map to `WASM_SEQ_SPACEWASM_PAGE_SIZE` in `WasmSequencerSpacewasmConfig.h` (see below). |
| `SPACEWASM_MAX_PAGES`          | -       | Must map to `WASM_SEQ_SPACEWASM_MAX_PAGES` in `WasmSequencerSpacewasmConfig.h` (see below). |
| `MAX_BACKPATCH_ITERATIONS`     | `32768` | Upper bound on the control-flow backpatch-resolution loop during module load.               |
| `LOAD_READ_CHUNK_SIZE`         | `512`   | Buffer size for streaming a module file into the decoder.                                   |
| `MAX_CONCURRENT_WAIT_COMMANDS` | `8`     | Maximum number of concurrent `WAIT` commands each WasmSequencer can service.                |

#### `config/WasmSequencerSpacewasmConfig.h`

Shared preprocessor constants that must agree between the C++ component and the Rust `spacewasm` crate; single-sourced here and read on the Rust side by `build.rs` so the two languages cannot drift:

| Constant                       | Value  | Purpose                                                                                                                                                                                                                         |
| ------------------------------ | ------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `WASM_SEQ_SPACEWASM_PAGE_SIZE` | `8192` | Size in bytes of each page served to the spacewasm interpreter heap.                                                                                                                                                            |
| `WASM_SEQ_SPACEWASM_MAX_PAGES` | `32`   | Maximum interpreter-heap pages a single instance may allocate; caps `configure()`'s `Config::heapPages`                                                                                                                         |
| `WASM_SEQ_MAX_SEQUENCERS`      | `8`    | Maximum number of WasmSequencer instances that may register a global allocator slot process-wide (Rust `ALLOCATORS` array length). A component instantiated beyond this count fails allocator registration with `ERR_CAPACITY`. |

#### `config/WasmSequencerCfg.fpp`

FPP dictionary constants and the serial-port index enums:

| Constant / Enum            | Value  | Purpose                                                                                                                                  |
| -------------------------- | ------ | ---------------------------------------------------------------------------------------------------------------------------------------- |
| `DEFAULT_SEQ_BASE_DIR`     | `""`   | Default value of the `SEQ_BASE_DIR` parameter: a literal prefix prepended to each requested sequence file path.                          |
| `MODULE_NAME_STRING_SIZE`  | `16`   | Buffer size (bytes) for a WebAssembly module name (LOAD/INVOKE and the commands/events that reference a loaded module by name).          |
| `GLOBAL_NAME_STRING_SIZE`  | `16`   | Buffer size (bytes) for a WebAssembly global export name (`GLOBAL_SET_*`/`GLOBAL_GET` and their events).                                 |
| `GUEST_EVENT_MESSAGE_SIZE` | `128`  | Maximum length (bytes) of a guest-emitted event message (`event` host function).                                                         |
| `DEFAULT_INSTRUCTION_FUEL` | `1000` | Default value of the `INSTRUCTION_FUEL` parameter: number of Wasm instructions to execute per interpreter cycle.                         |
| `DEFAULT_REQUIRE_CRC`      | `true` | Default value of the `REQUIRE_CRC` parameter: whether a module must begin with an [`fp1`](#fp1) CRC32 section to load.                   |
| `BACKTRACE_DEPTH`          | `4`    | Maximum call-stack frames (interpreter PCs, innermost first) carried by `CommandComplete`, `CommandError`, `SequenceBacktrace`, `SequenceTrapped`, `SequencePanic` and `SequenceHostFailure`; deeper stacks are truncated. |
| `MAX_SERIAL_OUT_PORTS`     | `5`    | Number of `serialOut` port indices per instance. Each port index can map to other input ports in a project's topology.                   |
| `MAX_SERIAL_IN_PORTS`      | `5`    | Number of `serialIn` port indices per instance. Each port index includes it's own serial queue which can be polled/read by the sequence. |

Runtime behavior is controlled through the `WasmSequencerConfig.hpp` parameters above.

#### Build Dependencies

The [spacewasm](https://github.com/nasa/spacewasm) engine is written in Rust and compiled into a static library at build time, so building this component requires a [Rust toolchain](https://www.rust-lang.org/tools/install) (`cargo` and `rustc`) on the `PATH`. This is the framework's only Rust dependency, so it is treated as optional: `cmake/required.cmake` detects `cargo`, and `Svc/CMakeLists.txt` skips `Svc::WasmSequencer`.

SpaceWasm uses Rust `1.87` therefore `Svc::WasmSequencer` depends on Rust `>= 1.87` using the 2024 Edition of Rust.

### 3.5. Port Handlers

The Ports table states what each handler does.

### 3.6. WebAssembly Overview

This section describes some important WebAssembly concepts and how WasmSequencer interacts with them. For complete documentation, see the [WebAssembly 1.0 Specification](https://www.w3.org/TR/wasm-core-1/).
#### Types

There are four distict types who share the same name (and meaning) with their F´ equivalents: `i32`, `i64`, `f32`, `f64`.

Notice that these are a _subset_ of the typical representable scalars. These types are used to describe global variables, function parameters, return values, local variables etc. Wasm can still operate on memory using aribtrary bit-width scalars. This is similar to a standard computer instruction set with 32 and 64-bit floating and integer registers.

#### Functions

A function in Wasm consists of the following properties:

- A set of local variables defined as a set of (n, type) pairs where `n` is the number of locals and `type` the set of local's type.
- A signature that specifies the function's parameters and returns as lists of types.
  - For example: `[i32, i64] -> [f32]` describes a function that accepts an `i32` and `i64` parameter and returns an `f32`.
  - Wasm 1.0 only allows zero or one value in the return.

Functions can be invoked and executed by the engine. The combination of the parameters and locals creates a _frame_.

> [!NOTE]
> Functions do _not_ have names. They have a signature, local variables and a body (instruction sequence). Names are given only to _exported_ definitions (see section below).

#### Modules

A module is a basic loadable Wasm unit. A `.wasm` file represents a single module.
Modules are represented as lists of certain definitions which you can read about in the [spec](https://www.w3.org/TR/wasm-core-1/#modules%E2%91%A0).
This document focuses on a subset of these members.

- **Functions**: A list of functions referenced by their index.
- **Start**: An optional function index. This function must be signature `[] -> []` and will be run when the module is _loaded_ before the entrypoint is run.
- **Globals**: A value that can be written/read externally and by the guest program. Optionally mutable.
- **Memory**: A region of RAM that can be accessed by the guest program.
  - The size is specified in the Wasm module. A `min` and optional `max` size is specified up-front.
  - The memory is instantiated at the `min` size. `memory.grow` is supported subject to the restrictions in [Guest Memory](#310-guest-memory).
  - Only a _single_ memory per module is supported in Wasm 1.0.
- **Imports**: Members of _other_ modules that are added to this module (linking). Imports specify both a module name (names another previously loaded module) and a definition's name (name of export in external module). The following imports are supported in WebAssembly:

  - Functions. Includes an expected signature.
  - Globals. Includes an expected type/mutability.
  - [More](https://www.w3.org/TR/wasm-core-1/#imports%E2%91%A0). These are typically not utilized and are not described in this document.

- **Exports**: Definitions in this module that are made accessible to other modules in the store. Exports have the following three properties:
  - Kind: Function, global, [etc](https://www.w3.org/TR/wasm-core-1/#exports%E2%91%A0).
  - Name: A string naming the definition. Another module can link to this export by naming it as an import.
  - Index: Index in the corresponding list in this module.

> [!TIP]
> Exports can name/re-export a definition listed as an _import_.

 - **Custom Sections**: An unspecified set of data. Custom sections can be placed between other sections. Every custom section has a UTF-8 name. WasmSequencer specifies it's own custom section in the [custom section section](#custom-sections).

#### Store

Holds the set of loaded modules. As a module is loaded, it is _linked_ against the store and the imports are resolved against exports of previously loaded modules.

> [!TIP]
> The name of a module is not defined inside the module itself. It is provided when loading the module. A module can be named by the `LOAD` command in WasmSequencer. See [linking](#38-modules-names-and-linking).

#### Engine

The engine encompasses the [store](#store) and the interpreter. The engine can load and validate modules, invoke functions and execute Wasm instructions in the interpreter. The interpreter holds the state of the Wasm execution. The interpreter state is initially seeded by a function _invocation_. The interpreter state consists of:

- `pc`: The program counter.
- `sp`: The stack pointer.
- `fp`: The frame pointer.
- [More](https://github.com/nasa/spacewasm/blob/main/src/engine.rs).

#### Guest

The Wasm guest refers to the execution context _inside_ of the Wasm runtime. When you load a `.wasm` module and invoke it's entrypoint, the program executes as a guest. The engine isolates the guest from the rest of the flight-software.

#### Host

The Wasm host refers to the context that surrounds the Wasm engine and provides access outside of the guest. WasmSequencer is the host. The host can provide special modules to the store called _host modules_. Host modules can bind native C++ functions (and other definitions) as Wasm exports. Guest modules can import host functions to interact with curated FSW behaviors. See [host functions](#313-host-functions) for a full description of the built-in `fprime_v1` host module.

#### Custom Sections
WasmSequencer defines a single custom section `fp1`.

##### `fp1`

The `fp1` section is a custom section that holds a 32-bit cyclic redunancy check (CRC32). This section must be the _first_ section before any other section. The CRC32 checksum is computed over the entire file _after_ the checksum. It is computed using the IEEE 802.3 CRC32 with a `0x82608EDB` polynomial when expressed as a reverse reciprocal form. The checksum is encoded in big-endian form. When loading a module, the WasmSequencer computes a checksum from the bytes in the module after the `fp1` section. If the checksum that is embedded into the `fp1` section does not match the computed checksum, the WasmSequencer will fail to load the module and report an error (`ModuleChecksumMismatch`).

The checksum is computed over the whole file even when the load fails part way through it.

The `REQUIRE_CRC` parameter will control the behavior of the WasmSequencer on module load when this section does _not_ exist. When this parameter is `true`, the engine will _fail_ to load the module if the `fp1` section is not the first section or does not exist in the module. When this parameter is `false`, a missing `fp1` section will simply report an event. The parameter's default comes from `DEFAULT_REQUIRE_CRC` in [`config/WasmSequencerCfg.fpp`](#configwasmsequencercfgfpp) (`true`).

> [!NOTE]
> If this section exists as the first section. The `REQUIRE_CRC` will not change the behavior of the WasmSequencer. A failing checksum match will fail the module load regardless of the `REQUIRE_CRC` parameter value.

### 3.7. WebAssembly Engine

The engine, [spacewasm](https://github.com/nasa/spacewasm), implements the official WebAssembly [specification](https://www.w3.org/TR/2019/REC-wasm-core-1-20191205/) with the following features:

| Feature                                                                                                      | Description                                                                            |
| ------------------------------------------------------------------------------------------------------------ | -------------------------------------------------------------------------------------- |
| [MVP](https://github.com/WebAssembly/design/blob/main/MVP.md)                                                | The Wasm MVP                                                                           |
| [Import/Export of mutable globals](https://github.com/WebAssembly/mutable-global)                            | Mutable globals (part of Wasm 1.0)                                                     |
| [Custom Page Sizes](https://github.com/WebAssembly/custom-page-sizes)                                        | Linear memory page sizes < 64 KiB                                                      |
| [Sign-extension operators](https://github.com/WebAssembly/sign-extension-ops)                                | `i32.extend8_s`, `i32.extend16_s`, `i64.extend8_s`, `i64.extend16_s`, `i64.extend32_s` |
| [Non-trapping float-to-int conversions](https://github.com/WebAssembly/nontrapping-float-to-int-conversions) | `*.trunc_sat_*`: saturate on NaN, infinity, or out-of-range input instead of trapping  |

Unlike most production-grade Wasm engines, spacewasm is an _interpreter_ — more precisely an _IR interpreter_: during load it translates Wasm byte-code into a resolved intermediate representation (IR) that it then decodes and executes in a loop. This is slower than a typical production just-in-time (JIT) compiler but provides determinism and safety guarantees as well as an extremely low memory footprint. This document does not cover the engine's internals, see the [spacewasm repository](https://github.com/nasa/spacewasm) for more details. A few of its design choices drive this component:

- **Fuel**: The interpreter loop runs at most a bounded number of IR instructions per call and then yields. A long-running or malicious guest cannot starve the component thread and `PAUSE`/`CANCEL` stay responsive. The bound is the `INSTRUCTION_FUEL` parameter. This bounds per-cycle work, not total CPU; see [Scheduling and CPU Budget](#312-scheduling-and-cpu-budget). This parameter is clamped to be greater than zero so that each execution slice progresses the program counter.
- **Dynamic memory**: spacewasm allocates its module data structures and compiled IR from a "global allocator" the embedder (WasmSequencer) provides. This component backs it with a per-instance pool of up to `SPACEWASM_MAX_PAGES` fixed-size (`SPACEWASM_PAGE_SIZE`) pages, allocated up front in `configure()`, keeping peak memory deterministic and free of heap fragmentation. Guest linear memory is served from a second per-instance pool, also sized in `configure()`. See [Heap Memory](#311-heap-memory) and [Guest Memory](#310-guest-memory).
- **Panics**:
  - **Guest Panics**: The Wasm guest can panic due to some invariant which fails the sequence execution and emits an event with the reason. The store is reset.
  - **Rust Panics**: spacewasm is written in Rust and compiled with `panic = "abort"`. A panic is routed through a `spacewasm_panic` callback that logs the location to `Os::Console` and then `FW_ASSERT(false)`. This path is reserved for an engine invariant violation: untrusted or malformed module bytes are contractually handled by graceful `SPACEWASM_ERR_*` load-failure codes (surfaced as load-failure events), not panics. To keep the panic path from firing on arbitrary input, the upstream engine is [fuzzed](https://github.com/nasa/spacewasm/tree/main/fuzz/fuzz_targets) against valid and invalid Wasm modules using industry standard practices.

**Specification divergences.** spacewasm diverges from the spec in a few documented ways for determinism and adherence to flight-software standards:

1. A failed module load invalidates the whole store, so the controller rebuilds the store from scratch on any load failure — the behavior required by WASM-SEQ-003.
2. A module's optional `start` function must resolve to a Wasm function (not a host function), so it can be driven through the same fuel-bounded run loop as `main`.
   - This divergence is a minor detail/technicality and cannot surface to users as start function must be of signature `[] -> []` and WasmSequencer does not expose any `[] -> []` host functions.
3. `memory.grow` has some restrictions when using multiple modules. This is not imposed by SpaceWasm but by how WasmSequencer implements the memory allocator to adhere to FSW restrictions. See [guest memory](#310-guest-memory).

### 3.8. Modules, Names, and Linking

Each WasmSequencer holds a single store with a fixed-capacity table of up to `Config::maxGuestModules` guest modules (chosen per instance in `configure()`) plus the reserved host module. Each guest module is loaded under a **name**, which is how other modules (and later commands) refer to it. Loading is additive: each `LOAD` adds another module to the current store.

- **`LOAD`** loads a module under a caller-chosen name (which must not already be in use). Naming a module is what lets _another_ module import its exports, and lets `INVOKE`, `GLOBAL_GET`, and `GLOBAL_SET` address it afterward. An empty name is the single-module shorthand.
- **`INVOKE`** runs the `main` entry point of an already-loaded module named by the caller (the empty name for a module loaded without one). See [guest module entry point](#39-guest-module-entry-points).
- **`RUN`** is the one-shot convenience for a self-contained module: it _resets the store_, loads the file under the empty name, and invokes its `main`. Because it resets the store first, `RUN` discards any modules previously staged with `LOAD`.

**Linking.** A guest module's Wasm imports are `(module, field)` pairs resolved at load time against what is already in the store: the reserved host module `fprime_v1` (with functions listed in [Host Functions](#313-host-functions)) and any guest module already loaded under the referenced name. `fprime_v1` is always available in the store (restored when the store is reset). Since resolution happens at load time, **a library module must be loaded before the module that imports it**. A multi-module sequence therefore stages its libraries first:

```
LOAD    mathlib.wasm  "math"    ; exports add, mul
LOAD    app.wasm      "app"     ; imports ("math", "add"), ...
INVOKE  "app"
```

A module's exported globals can be printed in an event using `GLOBAL_GET` and written to (if mutable) using `GLOBAL_SET`.

### 3.9. Guest Module Entry Points

`LOAD` only decodes, validates, and links a module into the store. It has no entry-point requirements. A module intended purely as a library (imported by another module, or only read/written via `GLOBAL_GET`/`GLOBAL_SET`) needs neither a `main` nor a `start` function.

`RUN` and `INVOKE` require an exported `main` function with the one following signatures:

- `[] -> []`. In C: `void main()`. A sequence that returns from this function is counted as a successful run. Sequences with void returns can exit with failure by using the `exit` with a non-zero code or `panic` host functions.
- `[] -> [i32]` In C: `int main()`. Supports `exit`/`panic` like the void return version. Returning from this function has the same behavior as `exit` (zero for success, non-zero for failure).

`start` is optional and, if present, runs once before `main`. It is indended for host-side setup. It is the Wasm-spec `start` section (not a named export), so it can only be a guest-defined function, never a host import (checked at load time), and the spec fixes its signature to `[] -> []`. `LOAD` will execute the optional `start` function before completing.

### 3.10. Guest Memory

This section describes the restrictions that WasmSequencer places on guest (linear) memory and it's growth (`memory.grow` instruction). First it is important to give a bit of context on how linear memory works in Wasm. Wasm defines every guest memory (linear memory) in units of _pages_. Wasm 1.0 defines each page as 64KiB however SpaceWasm implements the [custom page sizes](https://github.com/WebAssembly/custom-page-sizes) proposal which also allows pages to be 1 byte, effectively allowing arbitrarily sized linear memory allocations. Wasm memories are defined as a single minimum size and an optional maximum in page units (1 or 64k bytes). When a module is first instantiated, the linear memory (if defined) is sized to the minimum size. Finally, Wasm 1.0 defines a single instruction `memory.grow` that allows the guest to request a linear memory to grow by given number of pages. The total pages a module can request is bounded by the memory maximum (if it exists) _and_ 4GiB as Wasm 1.0 uses a 32-bit address space.

Now we will define how WasmSequencer implements guest linear memory. Guest memory in WasmSequencer is a single pool of memory allocated in the `configure()` stage of the component initialization. This pool provides the guest memory pages across every module loaded into the store. WasmSequencer keeps track of the currently allocated memory in this pool using an offset relative to the start of the pool (starts at zero). When a new module is loaded, WasmSequencer's guest allocator will bump this offset up to the guest pool size. Once the guest pool size has been reached, new guest memory allocations are rejected.

Since the guest memory allocator is a simple bump allocator, `memory.grow` can _only_ succeed if the requested growth is at the tail end of the bump allocator. The guest allocator does not implement any sort of `realloc`-like move as this would be very complex and cause memory fragmentation.

For example:

```mermaid
packet-beta
0-7: "Memory A (8B)"
8-15: "Memory B (8B)"
16-31: "Free (16B)"
```

In this scenario, only Memory B can service a `memory.grow` up to `24B` to fill the free space. See [appendix](#disallowed-memorygrow) for a detailed explanation of this restriction.

This means that only the _final_ allocated linear memory (usually in the last module) can actually service `memory.grow`s. For single module stores, there is no `memory.grow` restriction.

Happy `malloc`ing!

### 3.11. Heap Memory

SpaceWasm never calls a general-purpose allocator itself. Every allocation comes from a heap memory pool the component supplies up front (see the _Dynamic memory_ bullet under [WebAssembly Engine](#37-webassembly-engine) for what those two pools are and how they're sized). SpaceWasm exposes only one active allocator process-wide with no per-call context, so a deployment running more than one `WasmSequencer` needs its own bookkeeping to share it safely.

- **Each instance holds a registry slot.** A fixed-capacity registry (capacity `MAX_SEQUENCERS`) of per-instance page pools tracks a single "currently active" slot. An instance registers its slot at construction and releases it at destruction, which caps the number of live instances at `MAX_SEQUENCERS`.
- **A process-wide mutex.** Store creation, store teardown, and module load each take a process-wide mutex, select the calling instance's slot as active for their duration, and release it afterward. An assertion-checked internal integrity check backs this up, but it can never fire under correct locking; the mutex is what does the work.
- **Execution runs outside the lock.** Outside of the three noted points, WasmSequencer does not hold the process-wide mutex. No heap-pool (store/IR) allocation happens during execution; a running guest can still grow its linear memory via `memory.grow`, which draws from the separate per-instance guest pool (not this lock — see [Guest Memory](#310-guest-memory)).
- **Limitation: a load holds the lock for as long as its file read takes.** Loading streams the module file from disk while holding the lock, so a slow or large load blocks every other instance's store creation, teardown, or load (though not their execution) for its duration. This is acceptable because loads are infrequent and module files are small and complete in milliseconds (depending on the module).

### 3.12. Scheduling and CPU Budget

The interpreter runs a loaded program in fuel-bounded slices: each slice executes at most `INSTRUCTION_FUEL` instructions and then yields. The bound is per slice, not a total budget, so a guest that loops forever simply keeps producing slices. Between slices the component drains its own message queue, which keeps `PAUSE`, `CANCEL`, and the host-function timeout responsive while a sequence runs.

**Fuel yields to the component queue, not the OS scheduler.** Yielding between slices does not sleep the thread: a compute-only guest that never blocks on a host function or sleep stays in the run loop and can consume a full core. `INSTRUCTION_FUEL` trades responsiveness for throughput; it does not cap total CPU. Fairness between threads is the OS scheduler's job, set by task priority.

**Operator guidance.** Give the `WasmSequencer` instance a task priority below the deployment's mission-critical threads (rate groups, the command dispatcher, control loops) so a runaway guest cannot starve them, and keep the scheduler preemptive. Priority is set where the instance is defined in the topology.

### 3.13. Host Functions

A running sequence reaches the host through a single Wasm import module, `fprime_v1`. These imports are the programming interface exposed to guest programs. Exact signatures, parameter/return semantics, and status enums are declared in [`spacewasm_include/fprime.h`](../spacewasm_include/fprime.h), the canonical guest header a Wasm module is compiled against. The table below only summarizes intent.

| Import              | Purpose                                                                                                         |
| ------------------- | --------------------------------------------------------------------------------------------------------------- |
| `exit` / `panic`    | End the sequence with an exit code / abort it with a panic code.                                                |
| `time`              | Read the current spacecraft time.                                                                               |
| `tlm` / `prm`       | Read a telemetry channel / parameter value.                                                                     |
| `cmd`               | Dispatch an F´ command and await its response.                                                                  |
| `event`             | Emit an F´ event the given string content. Only `WARNING_[LO/HI]`, `ACTIVITY_[LO/HI]` and `DIAGNOSTIC` allowed. |
| `rsleep` / `asleep` | Sleep for a relative / absolute duration.                                                                       |
| `serial_send`       | Send bytes out a serial port. (See [serial ports](#315-serial-ports)).                                              |
| `serial_recv`       | Read bytes from a serial input port (blocking or non-blocking). (See [serial ports](#315-serial-ports)).            |
| `base_id`           | Read the ID base of the sequencer instance running the sequence.                                                |

Guest arguments are validated on every call; invalid input (bad pointers, oversized/undersized buffers, out-of-range or unconnected ports, reserved event severities) fails or traps the sequence and emits a warning event rather than faulting the host (WASM-SEQ-019).

> [!WARNING]
> An `args` function also exists backwards compatibility but will always return 0 bytes.

### 3.14. Timeouts

This section describes asynchronous host function reply timeouts and how late replies are handled. Timeout length is controlled by the `HOST_FUNCTION_TIMEOUT_SECS` parameter. Timeouts can be disabled by setting the parameter to `0` (or `<0`). Two host functions are subject to timeouts: `cmd` and a blocking `serial_recv`.

A blocking `serial_recv` timeout simply fails the sequence. Later messages coming in on `serialIn` will be added to the serial queue. If a serial port index implements the standard F´ asynchronous send/reply pattern, it is recommended that before the `serial_out`, the queue is unloaded by calling `serial_recv` (non-blocking) and discarding any lingering items in the queue.

Every command dispatch will block until a response (or timeout) is reached. Each command is dispatched with a unique identifier (UID). The UID consists of the following:

-  **Sequence Execution ID** (`seqId`): Incremented every time the interpreter starts executing a start/main. Limited to 16-bits.
-  **Command Index** (`cmdId`): Incremented on every command dispatch. Limited to 16-bits.

The UID is sent to the `CmdDispatcher` along with the `ComBuffer` holding the serialized command. Once the implementing component responds, the dispatcher will reply to WasmSequencer with a reply code and the same UID.

When a command response times out, the sequence exits with failure, and its `SequenceHostFailure` event carries the call stack of the command that never completed. If the operator starts another sequence, `seqId` will be incremented and `cmdId` will be cleared. If the timeout from the previous `seqId` comes during the execution of this new sequence, WasmSequencer will drop response and emit a `CmdResponseFromOldSequence` event.

Both the `seqId` and `cmdId` are limited to 16-bit counters and wrap around once they overflow. There exists a scenario where 65,536 sequences run and finish followed by a reply from a previously timed-out command. This would cause an aliased UID.

### 3.15. Serial Ports

Most of the host functions in `fprime_v1` interface with F´ framework functionality. The two serial functions `serial_out` and `serial_recv` provide generic functionality where projects can interface with any other components in F´ outside of the interfaces of the base framework. This allows arbitrary data to be passed across the sequence/flight-software boundary as needed by a project.

Serial ports (both in and out) can utilize each index for a distinct purpose. There are a couple of patterns that are important to understand when using this functionality. This section will outline an example that show-cases these patterns.

In this example we will instantiate two WasmSequencer instances with different behaviors assigned to their serial ports. The first sequencer is responsible for performing a "visual odometry" for a rover and sending a pose refinement after tracking subsequent images. The second sequence is responsible to responding faults that are announced on an input.

It is best practice is to specify the serial interface up-front in FPP using `dictionary` type definition so that sequences that rely on the dictionary-defined types can serialize the data-structures properly:

```fpp
#############
# Vo Seq    #
#############

dictionary struct VoRefinePoseParam {
    dx: F64  @< Delta X to apply to position estimate in meters
    dy: F64  @< Delta Y to apply to position estimate in meters
    dz: F64  @< Delta Z to apply to position estimate in meters
    dh: F64  @< Delta heading to apply to quaternion estimate in radians
}

dictionary struct GetImageParam {
    camId: CameraId  @< Which camera to take picture with
}

@ Port index for voSeq (output ports)
dictionary enum VoSequencerOutPorts {
    @ Take a picture and get it's contents (asynchronously through SerialInPortIndex = 1)
    ACQUIRE_IMAGE = 0

    @ VoRefinePoseParam. Apply a VO refinement to the current pose. No reply.
    VO_REFINE = 1
}

array ImageData = [512 * 512] U8 default 0

dictionary struct GetImageReply {
    camId: CameraId
    data: ImageData
}

@ Port index for voSeq (input ports)
dictionary enum VoSequencerInPorts {
   @ GetImageReply. An asynchronous reply from `ACQUIRE_IMAGE`
   REPLY_IMAGE = 0
}

#############
# Fp Seq    #
#############

dictionary struct FaultAnnouncement {
    $id: FaultId
    context: U32
}

dictionary enum FpPortInPorts : U8 {
    @ FaultAnnouncement. Fault announcement from any component implementing a monitor
    FAULT_ANNOUNCEMENT = 0
}
```

Now let's instantiate the sequencer instances and connect this to an example topology:

```fpp
instance voSeq: Svc.WasmSequencer base id 0x10007000 \
    queue size Default.QUEUE_SIZE \
    stack size Default.STACK_SIZE \
    priority 20 {
        phase Fpp.ToCpp.Phases.configObjects """
        // Default-constructed here (namespace scope); populated in configComponents below.
        Svc::WasmSequencer::Config wasmConfig;
        """

        phase Fpp.ToCpp.Phases.configComponents """
        {
            Svc::WasmSequencer::Config& wasmConfig = ConfigObjects::AwesomeTopology_voSeq::wasmConfig;
            wasmConfig.heapPages       = Svc::WasmSequencerConfig::SPACEWASM_MAX_PAGES;
            wasmConfig.guestMemorySize = ImageData::SERIALIZED_SIZE + 4096;  // an image plus guest scratch
            wasmConfig.stackSize       = 256;   // 32-bit words
            wasmConfig.serialOutMax    = 256;
            // Size the REPLY_IMAGE queue to hold a single image plus its 4-byte length frame,
            // and keep the latest image if an unprocessed one is still queued.
            wasmConfig.serialIn[VoSequencerInPorts::REPLY_IMAGE] = {
                /* size         */ sizeof(U32) + ImageData::SERIALIZED_SIZE,
                /* fullBehavior */ Svc::WasmSequencer::SerialInQueueFullBehavior::DROP_OLDEST
            };
            voSeq.configure(wasmConfig, mallocator);
        }
        """
    }

instance fpSeq: Svc.WasmSequencer base id 0x10008000 \
    queue size Default.QUEUE_SIZE \
    stack size Default.STACK_SIZE \
    priority 20 {
        phase Fpp.ToCpp.Phases.configObjects """
        Svc::WasmSequencer::Config wasmConfig;
        """

        phase Fpp.ToCpp.Phases.configComponents """
        {
            Svc::WasmSequencer::Config& wasmConfig = ConfigObjects::AwesomeTopology_fpSeq::wasmConfig;
            wasmConfig.heapPages       = Svc::WasmSequencerConfig::SPACEWASM_MAX_PAGES;
            wasmConfig.guestMemorySize = 4096;
            wasmConfig.stackSize       = 256;   // 32-bit words
            wasmConfig.serialOutMax    = 0;     // fpSeq only receives faults; no serialOut
            // Hold up to 10 FaultAnnouncement messages (each with its 4-byte length frame),
            // and assert if we don't process them fast enough!
            wasmConfig.serialIn[FpPortInPorts::FAULT_ANNOUNCEMENT] = {
                /* size         */ 10 * (sizeof(U32) + FaultAnnouncement::SERIALIZED_SIZE),
                /* fullBehavior */ Svc::WasmSequencer::SerialInQueueFullBehavior::ASSERT
            };
            fpSeq.configure(wasmConfig, mallocator);
        }
        """
    }

topology AwesomeTopology {
    instance voSeq
    instance fpSeq

    instance cameraMgr
    instance scAttitude

    instance monitor1
    instance monitor2

    connections VoSerial {
        # Camera connections asynchronous send/reply
        voSeq.serialOut[VoSequencerOutPorts.ACQUIRE_IMAGE] -> cameraMgr.takeImage
        cameraMgr.replyImage -> voSeq.serialIn[VoSequencerInPorts.REPLY_IMAGE]

        # Vo refinement (out only)
        voSeq.serialOut[VoSequencerOutPorts.VO_REFINE] -> scAttitude.refineIn
    }

    connections FpSerial {
        # Fault announcement (in only)
        monitor1.faultAnnounce -> fpSeq.serialIn[FpPortInPorts.FAULT_ANNOUNCEMENT]

        monitor2.faultAnnounce -> fpSeq.serialIn[FpPortInPorts.FAULT_ANNOUNCEMENT]
    }
}
```

This lengthy example show-cases three serial port patterns:

1. Asynchronous send/reply using output and input serial ports
   - `ACQUIRE_IMAGE` -> `REPLY_IMAGE`
2. Synchronous port invocation using only an output serial port
   - `VO_REFINE`
3. Event-driven input queues using only an input serial port
   - `FAULT_ANNOUNCEMENT`

When using serial ports on WasmSequencer, size each `serialIn` queue and pick its overflow policy per that port's purpose through the `serialIn[]` field of the `Config` passed to `configure()`: `DROP_OLDEST` for latest-value streams (e.g. imagery), `DROP_NEWEST` to preserve an existing backlog, or `ASSERT` for events that must never be dropped. `serialOut` carries no queue — a guest `serial_send` synchronously invokes the connected input port.

The Wasm guest and host do not share address spaces. This means that pointers in Wasm (`i32`) are simply offsets in the respective linear memory not true pointers. Pointers from the host cannot be accessed by the guest. When passing data across the guest/host boundary, the data must be serialized by _value_ rather than by reference (no serializing addresses) otherwise the data will not be accessible from the other end.

### 3.16. Appendix

#### Disallowed `memory.grow`

This section will describe the disallowed form of `memory.grow` and explain why it is not allowed in WasmSequencer.

We start with two memories allocated and some free space:

```mermaid
packet-beta
0-7: "Memory A (8B)"
8-15: "Memory B (8B)"
16-31: "Free (16B)"
```

Now when we try to `memory.grow` Memory A to 16B we must either move Memory B out of the way:

```mermaid
packet-beta
0-15: "Memory A (16B)"
16-23: "Memory B (8B)"
24-31: "Free (8B)"
```

...or move memory A to another slot:

```mermaid
packet-beta
0-7: "Free (8B)"
8-15: "Memory B (8B)"
16-31: "Memory A (16B)"
```

Both of these behaviors are _NOT_ supported in WasmSequencer's guest allocator. In this scenario we would reject any Memory A `memory.grow` requests. Only Memory B growth requests are allowed. Guest memory growth failures emit an event noting the reason for the failure (not last memory or out of memory). This restriction allows `memory.grow` to have O(1) time complexity and avoids any memory fragmentation.

## 4. Ground Interface

### 4.1. Commands

All commands are asynchronous except `CANCEL`, which is synchronous.

| Command | Kind | Description | Requirements |
|---|---|---|---|
| `RUN` | async | Reset the store, then load, invoke `main`, and run a module in one step; waits for completion when `$block == BLOCK`. | WASM-SEQ-001, WASM-SEQ-007, WASM-SEQ-024 |
| `LOAD` | async | Load and validate a module into the store under the given name (an empty name for a single standalone module); its exports can then be referenced by other modules. | WASM-SEQ-001, WASM-SEQ-002, WASM-SEQ-024 |
| `INVOKE` | async | Invoke `main` on an already-loaded module. | WASM-SEQ-006, WASM-SEQ-007, WASM-SEQ-024 |
| `WAIT` | async | Wait for the running sequence to finish and return its result. | WASM-SEQ-007 |
| `CANCEL` | sync | Cancel a loading/running sequence and return to idle. | WASM-SEQ-010 |
| `PAUSE` | async | Pause the running sequence at the next boundary. | WASM-SEQ-009 |
| `CONTINUE` | async | Resume the sequence from a paused state | WASM-SEQ-009 |
| `GLOBAL_SET_I32` | async | Set an exported, mutable global of the given type. | WASM-SEQ-023 |
| `GLOBAL_SET_I64` | async | Set an exported, mutable global of the given type. | WASM-SEQ-023 |
| `GLOBAL_SET_F32` | async | Set an exported, mutable global of the given type. | WASM-SEQ-023 |
| `GLOBAL_SET_F64` | async | Set an exported, mutable global of the given type. | WASM-SEQ-023 |
| `GLOBAL_GET` | async | Read an exported global's value and report it in an event. | WASM-SEQ-023 |

### 4.2. Parameters

| Parameter                    | Type         | Default | Description                                                                                                                | Requirements |
| ---------------------------- | ------------ | ------- | -------------------------------------------------------------------------------------------------------------------------- | --- |
| `SEQ_BASE_DIR`               | `string`     | `""`    | Base directory that sequence file paths are resolved against.                                                              | WASM-SEQ-004 |
| `INSTRUCTION_FUEL`           | `FwSizeType` | `1000`  | IR instructions executed per interpreter cycle. Larger values run faster but respond to `PAUSE` and `CANCEL` less quickly. | WASM-SEQ-008 |
| `HOST_FUNCTION_TIMEOUT_SECS` | `F32`        | `60`    | Timeout in seconds for a blocking host function. See [timeouts](#314-timeouts). `<= 0` disables it.                            | WASM-SEQ-011 |
| `READ_BACKTRACE_ENABLED`     | `bool`       | `false` | Emit `SequenceBacktrace` (the guest call stack) at each telemetry and parameter read. Off by default: a sequence polling a channel would emit one event per read. Command and failure events carry their call stack regardless. | WASM-SEQ-026 |
| `REQUIRE_CRC`                | `bool`       | `true`  | Whether a module must begin with the [`fp1`](#fp1) CRC32 section to load. A module that has the section is checked against it and refused on a mismatch either way. Defaults to `Wasm.DEFAULT_REQUIRE_CRC`. | WASM-SEQ-027 |

### 4.3. Telemetry

The full set of telemetry channels and events, with their arguments, is defined in the FPP model and enumerated in the generated dictionary.

In summary, the component reports telemetry for (WASM-SEQ-020, WASM-SEQ-021):

- Controller and interpreter state-machine states
- Cumulative counters (sequences succeeded / failed / cancelled, commands dispatched / failed)
- Most recent trap reason
- Running sequence name

| Channel | Type | Description | Requirements |
|---|---|---|---|
| `ControllerState` | `ControllerStateMachine.State` | Current executing state of the sequencer controller | WASM-SEQ-020 |
| `InterpreterState` | `InterpreterStateMachine.State` | Current executing state of the WebAssembly interpreter engine | WASM-SEQ-020 |
| `SequencesSucceeded` | `U64` | Sequences successfully completed | WASM-SEQ-021 |
| `SequencesFailed` | `U64` | Sequences that failed to validate or execute | WASM-SEQ-021 |
| `SequencesCancelled` | `U64` | Sequences that were cancelled | WASM-SEQ-021 |
| `CommandsDispatched` | `U64` | Commands dispatched total | WASM-SEQ-021 |
| `CommandsFailed` | `U64` | Number of commands that failed | WASM-SEQ-021 |
| `LastTrapReason` | `TrapReason` | Reason last sequence trapped | WASM-SEQ-020 |
| `SeqName` | `string size FileNameStringSize` | Currently running sequence name. When a module is loaded under an empty name (`RUN`, or `LOAD` with no name) the name is the filename without `.wasm`; otherwise it is the module name provided to `LOAD` | WASM-SEQ-020 |

### 4.4. Events

Events cover:

- Module-load and file errors, including a missing or mismatched [`fp1`](#fp1) checksum (`ModuleChecksumMismatch`, `ModuleMissingChecksumIgnored`, WASM-SEQ-027)
- The sequence lifecycle (`SequenceStarting` carries the sequence name) and its per-branch completion outcomes
- Each command a sequence sends, when its response returns (`CommandComplete` / `CommandError`)
- The guest call stack at telemetry and parameter reads (`SequenceBacktrace`, WASM-SEQ-026), when the `READ_BACKTRACE_ENABLED` parameter is set. The failure events carry the call stack where the sequence failed
- Guest-argument-validation failures
- Guest-emitted log events produced by the `event` host function

| Event | Severity | Description | Requirements |
|---|---|---|---|
| `StoreAllocationSucceeded` | diagnostic | The interpreter store was allocated with capacity for the given number of modules | - |
| `ControllerCannotInvoke` | warning low | A command was issued in a state where it is not valid | - |
| `ControllerBusy` | warning low | A command was issued in a state where it is not valid | WASM-SEQ-024 |
| `ModuleNotFound` | warning low | Failed to find a loaded module with the requested name | - |
| `MemoryGrowRejected` | warning low | A guest memory.grow could not be serviced by the guest bump allocator and was rejected. The guest sees memory.grow return -1; execution continues. | WASM-SEQ-022 |
| `GlobalSetFailed` | warning low | Failed to set a global value for the given module and global name | WASM-SEQ-023 |
| `GlobalGetFailed` | warning low | Failed to get a global value for the given module and global name | WASM-SEQ-023 |
| `GlobalValueI32` | activity low | Value of an i32 global, reported for the given module and global name | WASM-SEQ-023 |
| `GlobalValueI64` | activity low | Value of an i64 global, reported for the given module and global name | WASM-SEQ-023 |
| `GlobalValueF32` | activity low | Value of an f32 global, reported for the given module and global name | WASM-SEQ-023 |
| `GlobalValueF64` | activity low | Value of an f64 global, reported for the given module and global name | WASM-SEQ-023 |
| `FileOpenError` | warning high | Failed to open the requested Wasm module file | - |
| `SequenceFilePathTooLong` | warning high | The SEQ_BASE_DIR base directory joined with the requested sequence file path exceeds the file-path buffer; the load will fail to open the truncated path. | - |
| `SequenceFilePathNotContained` | warning high | A ground-supplied sequence file name contained a ".." path-traversal component while SEQ_BASE_DIR was configured, so it could escape the base directory. The load is rejected rather than opening a path outside the configured base dir. | - |
| `ModuleLoadFailed` | warning high | A module failed to decode/validate while loading | - |
| `ModuleMainInvokeFailed` | warning high | Failed to invoke a module's main entrypoint | - |
| `ModuleStartInvokeFailed` | warning high | Failed to invoke a module's start function | - |
| `TooManyBlockingCommands` | warning high | A blocking command could not be queued because too many commands are already waiting on the sequencer to finish | - |
| `BufferTooLarge` | warning high | A guest host function supplied a buffer larger than the host maximum for that call | WASM-SEQ-019 |
| `BufferTooSmall` | warning high | A guest host function supplied a buffer too small to hold the host value being returned | WASM-SEQ-019 |
| `HostFunctionInvalidPointer` | warning high | Failed to read a guest pointer in a host function | WASM-SEQ-019 |
| `InvalidBlockingTypeValue` | warning high | Invalid blocking type value passed to serial_recv | WASM-SEQ-019 |
| `HostFunctionInvalidPort` | warning high | A guest serial port host function requested a port index outside the configured range | WASM-SEQ-019 |
| `SerialPortSendFailed` | warning high | A guest serial port payload could not be serialized onto the serial output port (the receiving port rejected the guest-supplied bytes) | WASM-SEQ-019 |
| `SerialInFrameTooLarge` | warning high | An inbound serial frame was larger than the receiving queue could ever hold and was dropped. serialIn is fed by external hardware/ground data, so an oversized frame is rejected here rather than asserting on flight software. | - |
| `HostFunctionInvalidSeverity` | warning high | The guest requested an event at a severity that is not permitted for guest programs (an out-of-range id, or FATAL/COMMAND which are reserved for the host). The guest message is preserved and reported here at WARNING_HI. | WASM-SEQ-019 |
| `SequenceStarting` | activity high | A sequence is starting after the main entrypoint was invoked | - |
| `SequenceSucceeded` | activity high | The interpreter ran a program to completion | WASM-SEQ-018 |
| `SequenceCancelled` | activity high | The sequence was cancelled | - |
| `SequenceExited` | warning high | The sequence finished with a non-zero code: the guest returned a non-zero value from main, or called fprime.exit with a non-zero code | WASM-SEQ-018 |
| `SequencePanic` | warning high | The guest called fprime.panic. `pcs` is the guest call stack at the panic, innermost first, padded with zeros past the outermost frame. | WASM-SEQ-018, WASM-SEQ-026 |
| `SequenceTrapped` | warning high | The interpreter aborted the sequence with a byte-code trap. `pcs` is the guest call stack at the trap, innermost first, padded with zeros past the outermost frame. | WASM-SEQ-026 |
| `SequenceHostFailure` | warning high | A host function the sequence was awaiting failed: an error reply, a reply timeout, an unexpected reply, or an incomparable timer. `pcs` is the guest call stack at the failed host call (e.g. a command whose response timed out), innermost first, padded with zeros past the outermost frame. | WASM-SEQ-026 |
| `CommandComplete` | activity low | A command sent by the sequence completed successfully. `pcs` is the guest call stack at the command, innermost first, padded with zeros past the outermost frame. | WASM-SEQ-026 |
| `CommandError` | warning high | A command sent by the sequence completed with an error. `pcs` is the guest call stack at the command, innermost first, padded with zeros past the outermost frame. | WASM-SEQ-026 |
| `SequenceBacktrace` | diagnostic | The guest call stack at a telemetry or parameter host call, for tracing a sequence's reads. `depth` is the full stack depth; only the innermost BACKTRACE_DEPTH PCs are carried in `pcs` and the rest of the array is zero. Faults carry their call stack in their own event (SequenceTrapped, SequencePanic, SequenceHostFailure) instead. Emitted only while the READ_BACKTRACE_ENABLED parameter is set, once per read. | WASM-SEQ-026 |
| `ModuleMissingChecksumIgnored` | warning low | The module has no `fp1` checksum section and loading continued because `REQUIRE_CRC` is false. | WASM-SEQ-027 |
| `ModuleChecksumMismatch` | warning high | The module's stored `fp1` CRC32 does not match the checksum computed over the file; the module is refused. | WASM-SEQ-027 |
| `SequencePaused` | activity high | Execution was paused at a breakpoint | - |
| `SequenceNotRunning` | warning low | No sequence is running so we cannot continue from a pause | - |
| `SleepDurationTooLarge` | warning high | The guest requested a sleep whose duration (in microseconds) does not fit the host timer representation (its whole-seconds part overflows U32) | WASM-SEQ-019 |
| `HostFunctionInvalidId` | warning high | A guest host function supplied a 64-bit id (telemetry channel or parameter id) that does not fit in the narrower id type used by the framework. Casting it directly would silently alias a different, valid id, so the request is rejected rather than truncated. | WASM-SEQ-019 |
| `CmdResponseFromOldSequence` | warning low | A command response arrived carrying a context (cmdUid) from a previous sequence run. Reported (not failed) because a late reply after CANCEL is nominal. | - |
| `WrongCmdResponseIndex` | warning high | A command response arrived for the correct opcode from this sequence, but for a different dispatch instance than the one currently being awaited. | - |
| `InvalidModuleEntrypoint` | warning high | The module at the given index does not have a valid 'main' entrypoint | - |
| `LogWarningHi` | warning high | A WARNING_HI event emitted by the guest program | WASM-SEQ-014 |
| `LogWarningLo` | warning low | A WARNING_LO event emitted by the guest program | WASM-SEQ-014 |
| `LogActivityHi` | activity high | An ACTIVITY_HI event emitted by the guest program | WASM-SEQ-014 |
| `LogActivityLo` | activity low | An ACTIVITY_LO event emitted by the guest program | WASM-SEQ-014 |
| `LogDiagnostic` | diagnostic | A DIAGNOSTIC event emitted by the guest program | WASM-SEQ-014 |

## 5. Example Uses

No example use is recorded for this component.

## 6. Idiosyncrasies

| Documented | Observed |
|---|---|
| WebAssembly specification: a failed module load leaves the store usable | A failed load invalidates the whole store; the controller returns to `IDLE` and rebuilds it (WASM-SEQ-003) |
| WebAssembly specification: a module's `start` function may be any function, including an imported host function | The `start` function must resolve to a Wasm function, not a host function |
| WebAssembly specification: `memory.grow` may succeed for any memory up to its maximum | Only the last allocated linear memory of a store can grow; other requests are rejected with `MemoryGrowRejected` (see Guest Memory) |

## 7. Tests

Most tests exercise the interpreter by running a tiny WebAssembly module — one per host function or error path — staged from prebuilt fixtures in `test/wasm/`, assembled from the human-readable `.wat` sources in `test/wasm/src/`.

To add a new fixture, write a `.wat` file in `test/wasm/src/`, then regenerate all `.wasm` binaries with:

```
python3 test/wasm/build_wasm.py
```

This requires [`wat2wasm`](https://github.com/WebAssembly/wabt) (from WABT) on `PATH`, built with custom-page-size support, and [`fprime-wasm`](https://github.com/fprime-community/fprime-wasm) on `PATH`: the script gives every module the [`fp1`](#fp1) header with `fprime-wasm transform --only header`, as a flight sequence would carry, so the fixtures load under the default `REQUIRE_CRC`. The `crc_*.wasm` fixtures, derived from `empty.wasm`, exercise the checksum paths (missing, misplaced, short and corrupted headers, and an intact and a corrupted module the decoder refuses long before the end of the file). The `.wasm` binaries are committed alongside their `.wat` sources so the unit tests don't depend on WABT or `fprime-wasm` being installed to build or run.

These tests are meant to test the WasmSequencer rather than every instruction and Wasm behavior. The SpaceWasm engine includes it's own set of unit and integration [tests](https://github.com/nasa/spacewasm).

To run the unit tests with coverage:

```
fprime-util check --coverage
```

Component Development Checklist: [published checklist](https://nasa.github.io/fprime/Svc/WasmSequencer/checks/index.html)
