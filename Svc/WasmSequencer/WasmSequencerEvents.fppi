@ The interpreter store was allocated with capacity for the given number of modules
event StoreAllocationSucceeded(moduleCount: U16) \
    severity diagnostic \
    format "Successfully allocated store with {} modules"

@ A command was issued in a state where it is not valid
event ControllerCannotInvoke \
    severity warning low \
    format "Cannot invoke a module when no module is loaded"

@ A command was issued in a state where it is not valid
event ControllerBusy(
    signalSource: SignalSource
    $state: ControllerStateMachine.State
) \
    severity warning low \
    format "Controller cannot process signal {} in state {}"

@ Failed to find a loaded module with the requested name
event ModuleNotFound(module_name: string size Wasm.MODULE_NAME_STRING_SIZE) \
    severity warning low \
    format "Module with name {} is not loaded into the store"

@ A guest memory.grow could not be serviced by the guest bump allocator and was rejected.
@ The guest sees memory.grow return -1; execution continues.
event MemoryGrowRejected(
    $reason: MemoryGrowFailReason  @< why the grow was rejected
    requestedSize: U64             @< the requested new linear-memory size in bytes
) \
    severity warning low \
    format "Guest memory.grow rejected: {} (requested {} bytes)"

event GlobalSetFailed(
    module_name: string size Wasm.MODULE_NAME_STRING_SIZE
    globalName: string size Wasm.GLOBAL_NAME_STRING_SIZE
    reason: Status
) \
    severity warning low \
    format "Failed to set global value for module {} global name {}: {}"

event GlobalGetFailed(
    module_name: string size Wasm.MODULE_NAME_STRING_SIZE
    globalName: string size Wasm.GLOBAL_NAME_STRING_SIZE
    reason: Status
) \
    severity warning low \
    format "Failed to get global value for module {} global name {}: {}"

event GlobalValueI32(
    module_name: string size Wasm.MODULE_NAME_STRING_SIZE
    globalName: string size Wasm.GLOBAL_NAME_STRING_SIZE
    value: I32
) \
    severity activity low \
    format "Global value module={} name={} value={}"

event GlobalValueI64(
    module_name: string size Wasm.MODULE_NAME_STRING_SIZE
    globalName: string size Wasm.GLOBAL_NAME_STRING_SIZE
    value: I64
) \
    severity activity low \
    format "Global value module={} name={} value={}"

event GlobalValueF32(
    module_name: string size Wasm.MODULE_NAME_STRING_SIZE
    globalName: string size Wasm.GLOBAL_NAME_STRING_SIZE
    value: F32
) \
    severity activity low \
    format "Global value module={} name={} value={}"

event GlobalValueF64(
    module_name: string size Wasm.MODULE_NAME_STRING_SIZE
    globalName: string size Wasm.GLOBAL_NAME_STRING_SIZE
    value: F64
) \
    severity activity low \
    format "Global value module={} name={} value={}"

@ Failed to open the requested Wasm module file
event FileOpenError(fileName: string size FileNameStringSize, status: I32) \
    severity warning high \
    format "Failed to open Wasm module file {}: status {}"

@ The SEQ_BASE_DIR base directory joined with the requested sequence file path
@ exceeds the file-path buffer; the load will fail to open the truncated path.
event SequenceFilePathTooLong(
    baseDir: string size FileNameStringSize
    fileName: string size FileNameStringSize
) \
    severity warning high \
    format "Sequence file path too long: base dir {} + file {}"

@ A ground-supplied sequence file name contained a ".." path-traversal component
@ while SEQ_BASE_DIR was configured, so it could escape the base directory. The
@ load is rejected rather than opening a path outside the configured base dir.
event SequenceFilePathNotContained(
    baseDir: string size FileNameStringSize
    fileName: string size FileNameStringSize
) \
    severity warning high \
    format "Sequence file {} is not contained within base dir {} (path traversal rejected)"

enum ChecksumStatus : U8 {
    @ The checksum exists in the module and matches against the computed checksum
    CHECKSUM_MATCH

    @ The fp1 section is missing entirely or it is not the first section
    CHECKSUM_MISSING

    @ The fp1 section is missing, which REQUIRE_CRC == false allows: the checksum is not checked
    CHECKSUM_MISSING_IGNORED

    @ The checksum exists in the wasm file but it does not match the computed checksum
    CHECKSUM_MISMATCH

    @ The checksum was not compared: the file could not be read to its end, or its
    @ leading bytes could not be read to look for the fp1 section
    CHECKSUM_NOT_EVALUATED
}

@ A module failed to decode/validate while loading
event ModuleLoadFailed(status: Status, checksumStatus: ChecksumStatus) \
    severity warning high \
    format "Module load failed: {}, {}"

event ModuleMissingChecksumIgnored \
    severity warning low \
    format "Module does not contain an fp1 checksum section. Continuing as REQUIRE_CRC == false"

event ModuleChecksumMismatch(storedChecksum: U32, computedChecksum: U32) \
    severity warning high \
    format "Module's stored and computed checksum do not match. Stored 0x{x}, Computed 0x{x}"

@ Failed to invoke a module's main entrypoint
event ModuleMainInvokeFailed(status: Status) \
    severity warning high \
    format "Module main invoke failed: {}"

@ Failed to invoke a module's start function
event ModuleStartInvokeFailed(status: Status) \
    severity warning high \
    format "Module start invoke failed: {}"

@ A blocking command could not be queued because too many commands are already
@ waiting on the sequencer to finish
event TooManyBlockingCommands \
    severity warning high \
    format "Too many commands blocking on sequencer finish"

@ A guest host function supplied a buffer larger than the host maximum for that call
event BufferTooLarge(host_function: HostFunction, $size: U32, maxSize: U32) \
    severity warning high \
    format "Host function {} buffer payload size {} larger than host maximum size {}"

@ A guest host function supplied a buffer too small to hold the host value being returned
event BufferTooSmall(host_function: HostFunction, $size: U32, valueSize: U32) \
    severity warning high \
    format "Host function {} buffer payload size {} smaller than host value size {}"

event HostFunctionInvalidPointer(host_function: HostFunction, code: Status) \
    severity warning high \
    format "Failed to read guest pointer in host function {}: {}"

event InvalidBlockingTypeValue(invalidValue: I32) \
    severity warning high \
    format "Invalid blocking type value passed to serial_recv: {}"

@ The guest passed a measurement status to poly_write that is not a Svc.MeasurementStatus
event InvalidMeasurementStatusValue(invalidValue: I32) \
    severity warning high \
    format "Invalid measurement status value passed to poly_write: {}"

@ Which guest-supplied buffer of a host-function call an event refers to
enum GuestBuffer : U8 {
    TIME   @< The serialized Fw::Time buffer
    VALUE  @< The serialized value buffer
}

@ The guest passed a buffer that does not hold a valid serialized host value: for example
@ an Fw::Time with an unknown time base or a microseconds field of a second or more, or an
@ Fw::PolyType with an unknown or empty type tag
event HostFunctionDeserializeFailed(
    host_function: HostFunction
    guestBuffer: GuestBuffer
    status: I32  @< The Fw::SerializeStatus the deserialization returned
) \
    severity warning high \
    format "Host function {} could not deserialize the guest {} buffer: serialize status {}"

@ Why a PolyDb value could not cross the guest boundary
enum PolyValueRejectReason : U8 {
    NO_VALUE  @< The entry has never been written, so its value has no type to serialize
    POINTER   @< The value is a host pointer: meaningless in guest memory, and reading it would disclose a host address
}

@ A PolyDb value could not be passed between the guest and PolyDb, so the sequence fails
event PolyValueRejected(
    host_function: HostFunction
    $entry: PolyDbCfg.PolyDbEntry
    reason: PolyValueRejectReason
) \
    severity warning high \
    format "Host function {} rejected the value of PolyDb entry {}: {}"

@ A guest serial port host function requested a port index outside the configured range
event HostFunctionInvalidPort(
    host_function: HostFunction
    index: I32
    numPorts: U32
) \
    severity warning high \
    format "Host function {} requested invalid serial port index {} (have {} ports)"

@ A guest serial port payload could not be serialized onto the serial output port
@ (the receiving port rejected the guest-supplied bytes)
event SerialPortSendFailed(host_function: HostFunction, status: I32) \
    severity warning high \
    format "Host function {} failed to send on serial port: serialize status {}"

@ An inbound serial frame was larger than the receiving queue could ever hold and was
@ dropped. serialIn is fed by external hardware/ground data, so an oversized frame is
@ rejected here rather than asserting on flight software.
event SerialInFrameTooLarge(portIndex: U32, $size: U32, maxSize: U32) \
    severity warning high \
    format "Serial input port {} dropped oversized frame of {} bytes (queue max {})"

@ The guest requested an event at a severity that is not permitted for guest
@ programs (an out-of-range id, or FATAL/COMMAND which are reserved for the
@ host). The guest message is preserved and reported here at WARNING_HI.
event HostFunctionInvalidSeverity(
    raw: I32
    msg: string size Wasm.GUEST_EVENT_MESSAGE_SIZE
) \
    severity warning high \
    format "Guest event at invalid/forbidden severity '{}': {}"

@ A sequence is starting after the main entrypoint was invoked
event SequenceStarting(
    index: ModuleIdx
    name: string size FileNameStringSize  @< As reported by SeqName: the module name, or the file name without .wasm
) \
    severity activity high \
    format "Sequence at index {} ({}) starting"

@ The interpreter ran a program to completion
event SequenceSucceeded(index: ModuleIdx) \
    severity activity high \
    format "Sequence at index {} finished successfully"

@ The sequence was cancelled
event SequenceCancelled(index: ModuleIdx, $phase: SequencePhase) \
    severity activity high \
    format "Sequence at index {} was cancelled during {}"

enum ExitReason : U8 {
    UNKNOWN               @< We did not explicitely set the exit reason, bug?
    INTERPRETER_FINISHED  @< The interpreter exited normally and set m_exitCode
    INTERPRETER_TRAP      @< The interpreter ran into a byte-code trap
    HOST_EXIT             @< The interpreter exited via HOST_TRAP but a host function indicated it was a standard exit()
    HOST_PANIC            @< The interpreter exited via HOST_TRAP and we indicated HOST_PANIC in the host function
    REPLY_TIMEOUT         @< An async reply timeout overran while waiting for a host function reply
    HOST_FAILURE          @< An async host function replied with an error
    UNEXPECTED_REPLY      @< We got an unexpected async reply which caused us to abort
    CANCEL                @< A cancel signal was sent and we exited the interpreter
    TIMER_INCOMPARABLE    @< A sleep or host-function timer became incomparable (time base changed) and could not be evaluated
}

@ The sequence finished with a non-zero code: the guest returned a non-zero
@ value from main, or called fprime.exit with a non-zero code
event SequenceExited(index: ModuleIdx, $phase: SequencePhase, code: I32) \
    severity warning high \
    format "Sequence at index {} exited during {} with non-zero code {}"

@ The guest called fprime.panic. `pcs` is the guest call stack at the panic,
@ innermost first, padded with zeros past the outermost frame.
event SequencePanic(
    index: ModuleIdx
    $phase: SequencePhase
    code: I32
    pcs: PcBacktrace
) \
    severity warning high \
    format "Sequence at index {} panicked during {} with code {} at {}"

@ The interpreter aborted the sequence with a byte-code trap. `pcs` is the guest
@ call stack at the trap, innermost first, padded with zeros past the outermost frame.
event SequenceTrapped(
    index: ModuleIdx
    $phase: SequencePhase
    reason: TrapReason
    pcs: PcBacktrace
) \
    severity warning high \
    format "Sequence at index {} trapped during {}: {} at {}"

@ A host function the sequence was awaiting failed: an error reply, a reply
@ timeout, an unexpected reply, or an incomparable timer. `pcs` is the guest call
@ stack at the failed host call (e.g. a command whose response timed out),
@ innermost first, padded with zeros past the outermost frame.
event SequenceHostFailure(
    index: ModuleIdx
    $phase: SequencePhase
    reason: ExitReason
    hostFunction: HostFunction
    pcs: PcBacktrace
) \
    severity warning high \
    format "Sequence at index {} failed during {}: {} while awaiting host function {} at {}"

@ A command sent by the sequence completed successfully. `pcs` is the guest call
@ stack at the command, innermost first, padded with zeros past the outermost frame.
event CommandComplete($opcode: FwOpcodeType, pcs: PcBacktrace) \
    severity activity low \
    format "Command (opcode {}) complete at {}"

@ A command sent by the sequence completed with an error. `pcs` is the guest call
@ stack at the command, innermost first, padded with zeros past the outermost frame.
event CommandError(
    $opcode: FwOpcodeType
    response: Fw.CmdResponse
    pcs: PcBacktrace
) \
    severity warning high \
    format "Command (opcode {}) completed with error {} at {}"

@ The guest call stack at a telemetry, parameter or PolyDb host call, for tracing a
@ sequence's reads (and PolyDb writes). `depth` is the full stack depth; only the innermost
@ BACKTRACE_DEPTH PCs are carried in `pcs` and the rest of the array is zero.
@ Faults carry their call stack in their own event (SequenceTrapped,
@ SequencePanic, SequenceHostFailure) instead.
@ Emitted only while the READ_BACKTRACE_ENABLED parameter is set, once per call.
event SequenceBacktrace(
    hostFunction: HostFunction
    depth: U32
    pcs: PcBacktrace
) \
    severity diagnostic \
    format "Backtrace at host function {} (depth {}): {}"

@ Execution was paused at a breakpoint
event SequencePaused() severity activity high format "Sequence execution paused"

@ No sequence is running so we cannot continue from a pause
event SequenceNotRunning() \
    severity warning low \
    format "Sequence cannot continue when interpreter is not running"

@ The guest requested a sleep whose duration (in microseconds) does not fit the
@ host timer representation (its whole-seconds part overflows U32)
event SleepDurationTooLarge(host_function: HostFunction, micros: U64) \
    severity warning high \
    format "Host function {} requested a sleep of {} us that overflows the host timer"

@ A guest host function supplied a 64-bit id (telemetry channel or parameter
@ id) that does not fit in the narrower id type used by the framework. Casting
@ it directly would silently alias a different, valid id, so the request is
@ rejected rather than truncated.
event HostFunctionInvalidId(host_function: HostFunction, $id: I64) \
    severity warning high \
    format "Host function {} requested id {} outside representable id range"

@ A command response arrived carrying a context (cmdUid) from a previous
@ sequence run. Reported (not failed) because a late reply after CANCEL is nominal.
event CmdResponseFromOldSequence(
    $opcode: FwOpcodeType
    response: Fw.CmdResponse
    oldSequenceIdx: U16
    currentSequenceIdx: U16
) \
    severity warning low \
    format "Command response (opcode {}, response {}) was from a previous sequence (old idx {}, current idx {})"

@ A command response arrived for the correct opcode from this sequence, but for a
@ different dispatch instance than the one currently being awaited.
event WrongCmdResponseIndex(
    $opcode: FwOpcodeType
    response: Fw.CmdResponse
    actualCmdIdx: U16
    expectedCmdIdx: U16
) \
    severity warning high \
    format "Command response (opcode {}, response {}) was for a different command instance (actual idx {}, expected {})"

event InvalidModuleEntrypoint(moduleIdx: ModuleIdx, status: Status) \
    severity warning high \
    format "Module at index {} does not have a valid 'main' entrypoint: {}"

# ----------------------------------------------------------------------
# Guest-emitted events (fprime.event host function). One event per guest-
# permitted F´ severity; the host function switches on the requested
# severity id to emit the matching one so the event carries the correct
# FPP severity. FATAL and COMMAND are intentionally NOT guest-emittable
# (FATAL would let untrusted guest code trigger the FatalHandler; COMMAND
# is reserved for the command dispatcher). A guest request for either, or
# for an out-of-range id, is reported via HostFunctionInvalidSeverity.
# ----------------------------------------------------------------------

@ A WARNING_HI event emitted by the guest program
event LogWarningHi(msg: string size Wasm.GUEST_EVENT_MESSAGE_SIZE) \
    severity warning high \
    format "{}"

@ A WARNING_LO event emitted by the guest program
event LogWarningLo(msg: string size Wasm.GUEST_EVENT_MESSAGE_SIZE) \
    severity warning low \
    format "{}"

@ An ACTIVITY_HI event emitted by the guest program
event LogActivityHi(msg: string size Wasm.GUEST_EVENT_MESSAGE_SIZE) \
    severity activity high \
    format "{}"

@ An ACTIVITY_LO event emitted by the guest program
event LogActivityLo(msg: string size Wasm.GUEST_EVENT_MESSAGE_SIZE) \
    severity activity low \
    format "{}"

@ A DIAGNOSTIC event emitted by the guest program
event LogDiagnostic(msg: string size Wasm.GUEST_EVENT_MESSAGE_SIZE) \
    severity diagnostic \
    format "{}"
