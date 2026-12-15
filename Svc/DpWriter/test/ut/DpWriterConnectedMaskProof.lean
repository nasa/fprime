/-
  Formal Verification of `Svc::DpWriter` Connected Processing Port Bitmask Safety
  Lean 4 (v4.24.0) - Pure Kernel Proof (Zero `sorry`, Zero Custom Axioms, Zero External Deps)

  Models `Svc/DpWriter/DpWriter.cpp` (`getConnectedProcMask`, `handleProcOverrideMaskCmd`,
  `applyProcOverride`, `performProcessing`) using bit-exact `BitVec 8`
  (`Fw::DpCfg::ProcType::SerialType = U8`) across all configured port counts `0..8`,
  all `2^8` topology connection bitmasks, all `2^8` override masks, and all `2^8`
  container header `ProcType` bitmasks.
-/

import Std.Tactic.BVDecide

namespace DpWriterConnectedMaskProof

/-- `DPWRITER_CONFIGURED_PROC_MASK` for `numPorts` (`0..8`): low `numPorts` bits set in `BitVec 8`. -/
def configuredMask (numPorts : BitVec 8) : BitVec 8 :=
  if numPorts >= 8#8 then 0xFF#8 else (1#8 <<< numPorts) - 1#8

/-- Runtime `getConnectedProcMask()`: bitwise intersection of topology-wired ports with `configuredMask`. -/
def getConnectedProcMask (numPorts connWiring : BitVec 8) : BitVec 8 :=
  connWiring &&& configuredMask numPorts

inductive CmdResponse where
  | OK
  | VALIDATION_ERROR
  deriving DecidableEq, Repr

/-- `devel` `handleProcOverrideMaskCmd`: validates only against `configuredMask`. -/
def handleProcOverrideDevel (numPorts procTypes : BitVec 8) : CmdResponse :=
  if (procTypes &&& ~~~(configuredMask numPorts)) != 0#8 then
    CmdResponse.VALIDATION_ERROR
  else
    CmdResponse.OK

/-- Patched `handleProcOverrideMaskCmd`: validates against `getConnectedProcMask`. -/
def handleProcOverridePatched (numPorts connWiring procTypes : BitVec 8) : CmdResponse :=
  let connectedMask := getConnectedProcMask numPorts connWiring
  if (procTypes &&& ~~~connectedMask) != 0#8 then
    CmdResponse.VALIDATION_ERROR
  else
    CmdResponse.OK

def applyProcOverride (overrideEnabled : Bool) (overrideMask requested : BitVec 8) : BitVec 8 :=
  if overrideEnabled then overrideMask else requested

/-- Result of `performProcessing` over `BitVec 8`. -/
structure ProcOutcome where
  abortedUnconnectedPort : Bool
  invokedMask            : BitVec 8
  unconnectedSkippedMask : BitVec 8
  writtenHeaderProcTypes : BitVec 8
  reserializedHeader     : Bool
  deriving DecidableEq, Repr

/-- `devel` `performProcessing`: invokes every configured bit in `procTypes` without checking `isConnected`. -/
def performProcessingDevel (numPorts connWiring : BitVec 8)
    (overrideEnabled : Bool) (overrideMask requestedProcTypes : BitVec 8) : ProcOutcome :=
  let cfgMask := configuredMask numPorts
  let connMask := getConnectedProcMask numPorts connWiring
  let procTypes := applyProcOverride overrideEnabled overrideMask requestedProcTypes
  let invoked := procTypes &&& cfgMask
  let aborted := (invoked &&& ~~~connMask) != 0#8
  let didProcess := invoked != 0#8
  let procTypesChanged := procTypes != requestedProcTypes
  let finalHeader :=
    if didProcess || procTypesChanged then
      if procTypesChanged then procTypes else requestedProcTypes
    else
      requestedProcTypes
  { abortedUnconnectedPort := aborted
  , invokedMask            := invoked
  , unconnectedSkippedMask := 0#8
  , writtenHeaderProcTypes := finalHeader
  , reserializedHeader     := didProcess || procTypesChanged }

/-- Patched `performProcessing`: invokes only connected ports, strips unconnected configured bits into
    `effectiveProcTypes`, logs `ProcPortNotConnected`, and re-serializes whenever `didProcess || procTypesChanged`. -/
def performProcessingPatched (numPorts connWiring : BitVec 8)
    (overrideEnabled : Bool) (overrideMask requestedProcTypes : BitVec 8) : ProcOutcome :=
  let cfgMask := configuredMask numPorts
  let connMask := getConnectedProcMask numPorts connWiring
  let selected := applyProcOverride overrideEnabled overrideMask requestedProcTypes
  let invoked := selected &&& connMask
  let skipped := (selected &&& cfgMask) &&& ~~~connMask
  let effective := (selected &&& ~~~cfgMask) ||| invoked
  let aborted := (invoked &&& ~~~connMask) != 0#8
  let didProcess := invoked != 0#8
  let procTypesChanged := effective != requestedProcTypes
  let finalHeader :=
    if didProcess || procTypesChanged then
      if procTypesChanged then effective else requestedProcTypes
    else
      requestedProcTypes
  { abortedUnconnectedPort := aborted
  , invokedMask            := invoked
  , unconnectedSkippedMask := skipped
  , writtenHeaderProcTypes := finalHeader
  , reserializedHeader     := didProcess || procTypesChanged }

/-- Theorem 1 (Concrete PoC Witnesses - Ground Override Crash & Issue #6346 Header Crash on `devel`):
    5 configured ports (`numPorts = 5`, `cfgMask = 0x1F`), only port 0 wired (`connWiring = 0x01`),
    port 1 (`0x02`) requested. -/
theorem devel_crashes_on_unconnected_override_and_header :
    handleProcOverrideDevel 5#8 0x02#8 = CmdResponse.OK /\
    (performProcessingDevel 5#8 0x01#8 true 0x02#8 0x00#8).abortedUnconnectedPort = true /\
    (performProcessingDevel 5#8 0x01#8 false 0x00#8 0x02#8).abortedUnconnectedPort = true := by
  decide

theorem patched_rejects_override_and_safely_strips_unconnected_header :
    handleProcOverridePatched 5#8 0x01#8 0x02#8 = CmdResponse.VALIDATION_ERROR /\
    performProcessingPatched 5#8 0x01#8 false 0x00#8 0x02#8 =
      { abortedUnconnectedPort := false
      , invokedMask            := 0x00#8
      , unconnectedSkippedMask := 0x02#8
      , writtenHeaderProcTypes := 0x00#8
      , reserializedHeader     := true } := by
  decide

/-- Theorem 2 (Universal Command Validation Soundness & Completeness):
    `handleProcOverridePatched` returns `OK` iff `procTypes` contains neither unconfigured bits
    nor unconnected port bits. -/
theorem patched_override_ok_iff_subset_connected (numPorts connWiring procTypes : BitVec 8) :
    (handleProcOverridePatched numPorts connWiring procTypes = CmdResponse.OK) <->
      ((procTypes &&& ~~~(configuredMask numPorts)) = 0#8 /\
       (procTypes &&& ~~~(getConnectedProcMask numPorts connWiring)) = 0#8) := by
  unfold handleProcOverridePatched getConnectedProcMask configuredMask
  by_cases hCfg8 : numPorts >= 8#8
  · simp only [hCfg8, ↓reduceIte]
    constructor
    · intro hOk
      split at hOk
      · contradiction
      · rename_i hZero
        revert hZero
        bv_decide
    · intro hSub
      split
      · rename_i hNonZero
        exfalso
        revert hSub hNonZero
        bv_decide
      · rfl
  · simp only [hCfg8, ↓reduceIte]
    constructor
    · intro hOk
      split at hOk
      · contradiction
      · rename_i hZero
        revert hZero
        bv_decide
    · intro hSub
      split
      · rename_i hNonZero
        exfalso
        revert hSub hNonZero
        bv_decide
      · rfl

/-- Theorem 3 (Universal Unconnected-Port `FW_ASSERT` Unreachability):
    Across ALL `numPorts <= 8`, ALL `2^8` wiring topologies, ALL `overrideEnabled` states,
    ALL `2^8` override masks, and ALL `2^8` container headers, `performProcessingPatched`
    NEVER invokes an unconnected `procBufferSendOut` port. -/
theorem patched_never_invokes_unconnected_port (numPorts connWiring : BitVec 8)
    (overrideEnabled : Bool) (overrideMask requestedProcTypes : BitVec 8) :
    (performProcessingPatched numPorts connWiring overrideEnabled overrideMask requestedProcTypes).abortedUnconnectedPort = false /\
    ((performProcessingPatched numPorts connWiring overrideEnabled overrideMask requestedProcTypes).invokedMask &&&
      ~~~(getConnectedProcMask numPorts connWiring)) = 0#8 := by
  unfold performProcessingPatched getConnectedProcMask applyProcOverride configuredMask
  cases overrideEnabled <;> bv_decide

/-- Theorem 4 (Universal Written Header Integrity):
    In every `.fdp` container produced by `performProcessingPatched`, the written header's
    configured processing bits (`writtenHeaderProcTypes &&& configuredMask`) equal the exact
    bitmask of connected ports that actually processed the container (`invokedMask`). -/
theorem patched_written_header_exact_invoked_ports (numPorts connWiring : BitVec 8)
    (overrideEnabled : Bool) (overrideMask requestedProcTypes : BitVec 8) :
    let out := performProcessingPatched numPorts connWiring overrideEnabled overrideMask requestedProcTypes
    (out.writtenHeaderProcTypes &&& configuredMask numPorts) = out.invokedMask /\
    out.writtenHeaderProcTypes =
      ((applyProcOverride overrideEnabled overrideMask requestedProcTypes &&& ~~~(configuredMask numPorts)) |||
       out.invokedMask) := by
  unfold performProcessingPatched getConnectedProcMask applyProcOverride configuredMask
  cases overrideEnabled <;> bv_decide

/-- Corollary: Whenever the selected mask only uses configured bits (`<= numPorts`),
    every bit recorded in the serialized `.fdp` header is a connected port (`&&& ~~~connectedMask == 0`). -/
theorem patched_configured_request_header_subset_connected (numPorts connWiring : BitVec 8)
    (overrideEnabled : Bool) (overrideMask requestedProcTypes : BitVec 8)
    (hReqCfg : (requestedProcTypes &&& ~~~(configuredMask numPorts)) = 0#8)
    (hOvrCfg : (overrideMask &&& ~~~(configuredMask numPorts)) = 0#8) :
    let out := performProcessingPatched numPorts connWiring overrideEnabled overrideMask requestedProcTypes
    (out.writtenHeaderProcTypes &&& ~~~(getConnectedProcMask numPorts connWiring)) = 0#8 := by
  unfold performProcessingPatched getConnectedProcMask applyProcOverride configuredMask at *
  cases overrideEnabled <;> (revert hReqCfg hOvrCfg; bv_decide)

/-- Theorem 5 (Strict Zero-Regression / Conservative Extension When All Configured Ports Are Connected):
    Whenever every configured port is connected (`getConnectedProcMask = configuredMask`),
    `handleProcOverridePatched` and `performProcessingPatched` behave bit-identically to `devel`. -/
theorem patched_override_cmd_conservative_extension (numPorts connWiring procTypes : BitVec 8)
    (hAllConn : getConnectedProcMask numPorts connWiring = configuredMask numPorts) :
    handleProcOverridePatched numPorts connWiring procTypes =
    handleProcOverrideDevel numPorts procTypes := by
  unfold handleProcOverridePatched handleProcOverrideDevel
  rw [hAllConn]

theorem patched_performProcessing_conservative_extension (numPorts connWiring : BitVec 8)
    (overrideEnabled : Bool) (overrideMask requestedProcTypes : BitVec 8)
    (hAllConn : getConnectedProcMask numPorts connWiring = configuredMask numPorts) :
    performProcessingPatched numPorts connWiring overrideEnabled overrideMask requestedProcTypes =
    performProcessingDevel numPorts connWiring overrideEnabled overrideMask requestedProcTypes := by
  unfold performProcessingPatched performProcessingDevel getConnectedProcMask applyProcOverride configuredMask at *
  cases overrideEnabled <;> (dsimp at *; revert hAllConn; bv_decide)

end DpWriterConnectedMaskProof
