;; Reads the sequencer's ID base and stores it in an exported global for the test to
;; read back with GLOBAL_GET.
;; base_id() -> i64
;; wasmBaseId pauses; dispatchBaseId resumes the interpreter with the ID base
;; (hostResumeI64).
;;
;; main calls base_id twice: the first result goes into g_base_id, and main traps
;; (UNREACHABLE) unless the second result matches it. The second call also proves the
;; first left no pending host function behind. g_base_id starts at -1, which no U32 ID
;; base produces when zero-extended, so reading -1 back means main never stored a result.
(module
  (import "fprime_v1" "base_id" (func $base_id (result i64)))
  (memory 1 (pagesize 1))
  (export "memory" (memory 0))
  (global $g (export "g_base_id") (mut i64) (i64.const -1))
  (export "main" (func $main))
  (func $main
    call $base_id
    global.set $g
    call $base_id
    global.get $g
    i64.ne
    if
      unreachable
    end))
