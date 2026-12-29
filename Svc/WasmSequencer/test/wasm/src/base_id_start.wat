;; Reads the sequencer's ID base from the module's Wasm `start` function, the natural
;; place for a sequence to compute the ids of the instance running it before main.
;; base_id() -> i64
;; LOAD runs the start function (LOAD_RUNNING_START). Its base_id call pauses the
;; interpreter in the start phase and resumes through hostResumeI64, as it does in main.
;; The result is stored in the exported global g_base_id for the test to read back with
;; GLOBAL_GET. g_base_id starts at -1, which no U32 ID base produces when zero-extended,
;; so reading -1 back means the start function never stored a result.
(module
  (import "fprime_v1" "base_id" (func $base_id (result i64)))
  (memory 1 (pagesize 1))
  (export "memory" (memory 0))
  (global $g (export "g_base_id") (mut i64) (i64.const -1))
  (export "main" (func $main))
  (func $start
    call $base_id
    global.set $g)
  (func $main)
  (start $start))
