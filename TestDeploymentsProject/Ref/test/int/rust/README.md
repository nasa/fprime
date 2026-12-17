# ref_int_sequences

Rust sequences for the Ref deployment's integration tests, built with
[`fprime-wasm`](https://github.com/fprime-community/fprime-wasm) and run on board by
`Ref.wasmSeq` (`Svc::WasmSequencer`). `../test_rust.py` builds this crate against the
running deployment's dictionary, uplinks and runs its sequences, and checks what they
report.

## Dependencies

```shell
rustup target add wasm32v1-none
cargo install fprime-wasm   # or `cargo binstall fprime-wasm`
```

`fprime-wasm` carries its own `wasm-opt` and runs it on every release build; set
`SPACEWASM_WASM_OPT` to run a different one.

## Dictionary

`build.rs` generates the sequences' typed API from the Ref dictionary named by
`REF_DICTIONARY`, which `test_rust.py` sets to the one the GDS is running with. Without
it, the first `TestDeploymentsProject/build-artifacts/*/Ref/dict/RefTopologyDictionary.json`
is used, so build Ref (`fprime-util build` in `TestDeploymentsProject`) first.

## Sequences

Each sequence in `src/bin/` has a ground test in `tests/` and a live test in
`../test_rust.py`, which runs it on `Ref.wasmSeq`. `../test_rust.py` also checks the
sequencer's ground-command error paths (missing file, non-module file, a path outside
`SEQ_BASE_DIR`, `CONTINUE` when idle, `GLOBAL_GET` of a missing module), which need no
sequence.

| Sequence     | What it does                                                                 | Live test         |
| ------------ | ---------------------------------------------------------------------------- | ----------------- |
| `host_calls` | Every kind of host call: commands (one refused), telemetry, a parameter, time, sleep, events | `test_host_calls`, `test_read_backtraces_off_by_default` |
| `panics`     | A command refused in `Checked` mode, which panics the sequence               | `test_panics`     |
| `traps`      | Executes `unreachable`, which traps the sequence                             | `test_traps`      |
| `exits`      | Exits with code 7, which fails the sequence without a fault                  | `test_exits`      |
| `base_id`    | Finds the sequencer running it by its base ID, and commands that instance    | `test_base_id`    |

A line ending in `// backtrace: <KIND>...` makes a call the sequencer reports a call
stack for. The live test resolves that call stack through the sequence's `.sym` and
checks it names the marked line. The kinds are `COMMAND` and `COMMAND_ERROR`
(`CommandComplete` / `CommandError`), `TELEMETRY` and `PARAMETER`
(`SequenceBacktrace`), and `TRAP`, `PANIC` and `HOST_FAILURE` (`SequenceTrapped`,
`SequencePanic` and `SequenceHostFailure`). Keep each marked call on a single line.

`fprime-wasm add <name>` adds a sequence and a template for its ground test.

## Ground tests

```shell
fprime-wasm test     # every test in tests/, on the ground interpreter
fprime-wasm verify   # load each sequence against sequencer.toml, as LOAD would
```

`sequencer.toml` matches `Ref.wasmSeq`'s configuration in `Ref/Top/instances.fpp`
(`Svc::WasmSequencer::Config()` defaults).

## Resolving a backtrace

```shell
fprime-wasm backtrace <sequence> --pc <pc>,<pc>,...
```

Names the source lines for the PCs a `CommandComplete`, `CommandError`,
`SequenceBacktrace`, `SequenceTrapped`, `SequencePanic` or `SequenceHostFailure`
event carries, using the
`target/wasm32v1-none/release/<sequence>.sym` built with the `.wasm`.
