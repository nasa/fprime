@ the number of seconds to wait before giving up
@ on a host function/command. if <= 0 or greater than U32 max, never time out.
@ accuracy of this timeout is determined by the rate group driving this
@ component. it will be rounded up.
param HOST_FUNCTION_TIMEOUT_SECS: F32 default 60

@ Number of Wasm instructions to execute per interpreter cycle.
@ Larger numbers will effect the responsiveness of the interpreter to
@ `PAUSE` commands. The interpreter will always pause before commands.
@
@ Larger numbers make the interpreter faster because the engine doesn't
@ need to feed itself through a queue to fuel more cycles.
param INSTRUCTION_FUEL: FwSizeType default Wasm.DEFAULT_INSTRUCTION_FUEL

@ A literal prefix prepended to every requested sequence file path before
@ resolution following the rules of Os::File::open. When non-empty it
@ also acts as a containment boundary: a requested name with a ".." component is
@ rejected rather than being allowed to escape the prefix. The base directory,
@ a '/' separator when the base does not end in one, and the file name must
@ total at most FileNameStringSize characters; a longer path is rejected with
@ SequenceFilePathTooLong.
param SEQ_BASE_DIR: string size FileNameStringSize \
    default Wasm.DEFAULT_SEQ_BASE_DIR

@ Emit SequenceBacktrace, the guest call stack, at each telemetry and parameter
@ read. Off by default since a sequence polling a channel emits one event per
@ read. Command responses and failure events carry their call stack regardless.
param READ_BACKTRACE_ENABLED: bool default false

@ Controls whether the custom `fp1` section that holds a CRC32 for validating the sequence
@ is enforced at load-time by the engine.
@ If this is false and the component has the `fp1` section, it is still
@ validated and rejected on a mismatch.
param REQUIRE_CRC: bool default Wasm.DEFAULT_REQUIRE_CRC
