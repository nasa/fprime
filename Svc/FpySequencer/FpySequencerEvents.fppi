event InvalidCommand($state: I32) \
    severity warning high \
    format "Cannot execute command in state {}"

event InvalidSeqRunCall($state: I32) \
    severity warning high \
    format "Cannot run sequence from a port in state {}"

event InvalidSeqCancelCall($state: I32) \
    severity warning high \
    format "Cannot cancel sequence from a port in state {}"

event FileOpenError(
    filePath: string
    errorCode: I32
) \
    severity warning high \
    format "File open error encountered while opening {}: {}"

event FileWriteError(
    writeSize: FwSizeType
    filePath: string
    errorCode: I32
) \
    severity warning high \
    format "File write error encountered while writing {} bytes to {}: {}"

event FileReadError(
    readStage: FileReadStage
    filePath: string
    errorCode: I32
) \
    severity warning high \
    format "File read error encountered while reading {} of file {}: {}"

event EndOfFileError(
    readStage: FileReadStage
    filePath: string
) \
    severity warning high \
    format "End of file encountered unexpectedly while reading {} of file {}"

event FileReadDeserializeError(
    readStage: FileReadStage
    filePath: string
    errorCode: I32
    buffLeft: U64
    buffLength: U64
) \
    severity warning high \
    format "Deserialize error encountered while reading {} of file {}: {} ({} bytes left out of {})"

event WrongSchemaVersion(
    expected: U8
    actual: U8
) \
    severity warning high \
    format "Expected schema version {}, found {}"

event WrongCRC(
    expected: U32
    actual: U32
) \
    severity warning high \
    format "Expected CRC {}, actual was {}"

event ExtraBytesInSequence(
    remaining: FwSizeType
) \
    severity warning high \
    format "File had {} extra bytes at the end"

event InsufficientBufferSpace(
    bufferSize: U64
    filePath: string
) \
    severity warning high \
    format "Buffer capacity of {} was not big enough for sequence {}"

event FileApiError(
    filePath: string
    errorCode: I32
) \
    severity warning high \
    format "File system API error encountered while operating on file {}: {}"

event SequenceFilePathTooLong(
    baseDir: string
    fileName: string
) \
    severity warning high \
    format "Sequence file path was truncated: base directory {} and file name {} together exceed the maximum path length"

# runtime

event CommandFailed(
    opCode: FwOpcodeType
    stmtIdx: U32
    filePath: string
    response: Fw.CmdResponse
) \
    severity warning high \
    format "Failed to execute command opcode {} index {} in sequence file {}: response was {}"

event SequenceDone(
    filePath: string
) \
    severity activity high \
    format "Completed sequence file {}"

event SequenceCancelled(
    filePath: string
) \
    severity activity high \
    format "Cancelled sequence file {}"

event SequenceExitedWithError(
    filePath: string
    errorCode: I32
) \
    severity warning high \
    format "Sequence {} exited with error code {}"

event UnknownSequencerDirective(
    $opcode: U8
    stmtIdx: U32
    filePath: string
) \
    severity warning high \
    format "Unknown sequencer directive id {} at index {} in file {}"

event CmdResponseWhileNotRunningSequence(
    $state: I32
    $opcode: FwOpcodeType
    response: Fw.CmdResponse
) \
    severity warning low \
    format "Received a command response while not running a sequence (was in state {} opcode was {} response code {})"

event CmdResponseFromOldSequence(
    $opcode: FwOpcodeType
    response: Fw.CmdResponse
    oldSequenceIdx: U16
    currentSequenceIdx: U16
) \
    severity warning low \
    format "Received a response from cmd opcode {} (response {}), but it was from a previous sequence, not the current one (old idx: {}, current idx: {})"

event CmdResponseWhileNotAwaiting(
    $opcode: FwOpcodeType
    response: Fw.CmdResponse
) \
    severity warning high \
    format "Received a response from cmd opcode {} (response {}) from this sequence, but was not awaiting a response"

event CmdResponseWhileAwaitingDirective(
    $opcode: FwOpcodeType
    response: Fw.CmdResponse
    expectedDirectiveOpcode: U8
) \
    severity warning high \
    format "Received a response from cmd opcode {} (response {}) from this sequence, but was awaiting directive opcode {}"

event WrongCmdResponseOpcode(
    $opcode: FwOpcodeType
    response: Fw.CmdResponse
    expectedOpcode: FwOpcodeType
) \
    severity warning high \
    format "Received a response from cmd opcode {} (response {}) from this sequence, but was expecting a response from command opcode {}"

event WrongCmdResponseIndex(
    $opcode: FwOpcodeType
    response: Fw.CmdResponse
    actualCmdIdx: U16
    expectedCmdIdx: U16
) \
    severity warning high \
    format "Received a response from the correct cmd (opcode {} response {}), but it was for a different instance of that opcode in the same sequence (actual idx {} expected {})"

# TODO make sure to call this with appropriate stmt idx when directive is dynamically constructed
event DirectiveDeserializeError(
    $opcode: U8
    stmtIdx: U32
    errorCode: I32
    buffLeft: U64
    buffLength: U64
) \
    severity warning high \
    format "Deserialize error encountered while reading directive opcode {} at index {}: {} ({} bytes left out of {})"

event MismatchedTimeBase(
    internalTimeBase: I32
    otherTimeBase: I32
) \
    severity warning high \
    format "getTime() time base was {}, but tried to operate on it with time base {}"

event MismatchedTimeContext(
    internalTimeContext: I32
    otherTimeContext: I32
) \
    severity warning high \
    format "getTime() time context was {}, but tried to operate on it with time context {}"

event CommandTimedOut(
    opCode: FwOpcodeType
    stmtIdx: U32
    filePath: string
) \
    severity warning high \
    format "A command opcode {} at index {} timed out in sequence {}, causing the sequence to fail"

event DirectiveTimedOut(
    opCode: U8
    stmtIdx: U32
    filePath: string
) \
    severity warning high \
    format "A directive opcode {} at index {} timed out in sequence {}, causing the sequence to fail"

event TooManySequenceArgs(
    count: U8
    max: U8
) \
    severity warning high \
    format "A sequence specified it had {} args but the max was {}"

event TooManySequenceDirectives(
    count: U16
    max: U16
) \
    severity warning high \
    format "A sequence specified it had {} directives but the max was {}"

event ArgSizeMismatch(
    expected: Fpy.StackSizeType
    actual: FwSizeType
    filePath: string
) \
    severity warning high \
    format "Expected {} bytes of arguments, but received {} in sequence file {}"

event ArgSizeExceedsCapacity(
    actual: FwSizeType
    capacity: FwSizeType
) \
    severity warning high \
    format "Argument size {} exceeds the {} byte argument buffer"

event ArgTotalSizeExceedsStackLimit(
    argSize: Fpy.StackSizeType
) \
    severity warning high \
    format "Arguments of size {} would exceed max stack size."

event SequencePaused(
    stmtIdx: U32
) \
    severity activity high \
    format "Sequence paused before dispatching directive index {}"

event BreakpointSet(
    breakpointIdx: U32
    breakOnce: bool
) \
    severity activity high \
    format "Breakpoint set before directive index {}. Will break once: {}"

event BreakpointCleared() \
    severity activity high \
    format "Breakpoint cleared"

event LogFatal(
    filePath: string
    message: string
) \
    severity fatal \
    format "Sequence {}: {}"

event LogWarningHi(
    filePath: string
    message: string
) \
    severity warning high \
    format "Sequence {}: {}"

event LogWarningLo(
    filePath: string
    message: string
) \
    severity warning low \
    format "Sequence {}: {}"

event LogCommand(
    filePath: string
    message: string
) \
    severity command \
    format "Sequence {}: {}"

event LogActivityHi(
    filePath: string
    message: string
) \
    severity activity high \
    format "Sequence {}: {}"

event LogActivityLo(
    filePath: string
    message: string
) \
    severity activity low \
    format "Sequence {}: {}"

event LogDiagnostic(
    filePath: string
    message: string
) \
    severity diagnostic \
    format "Sequence {}: {}"

event DirectiveWhileNotAwaiting(
    directive: Fpy.DirectiveId
    $state: I32
) \
    severity warning low \
    format "Ignored directive {} because the sequencer was not awaiting a statement response (was in state {})"

event DirectiveFromOldSequence(
    directive: Fpy.DirectiveId
    oldSequenceIdx: U64
    currentSequenceIdx: U64
) \
    severity warning low \
    format "Ignored directive {} because it was from a previous sequence, not the current one (old idx: {}, current idx: {})"

event FileOutsideSandbox(
    filePath: string
    sandboxDir: string
) \
    severity warning high \
    format "File {} is outside the configured sandbox directory {}"

event StackDumped(
    filePath: string
    writeSize: FwSizeType
) \
    severity activity high \
    format "Dumped stack to {} ({} bytes)"
