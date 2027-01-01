;; A telemetry read from a call stack deeper than Wasm.BACKTRACE_DEPTH (4): main
;; recurses 12 frames into $down, which reads channel 42. SequenceBacktrace carries
;; the full depth (13) and the innermost BACKTRACE_DEPTH PCs.
;; tlm(id:i64, time_ptr, time_size, value_ptr, value_size) -> i32(valid)
(module
  (import "fprime_v1" "tlm"
    (func $tlm (param i64 i32 i32 i32 i32) (result i32)))
  (memory 64 (pagesize 1))
  (export "memory" (memory 0))
  (export "main" (func $main))
  (func $down (param $n i32)
    local.get $n
    i32.eqz
    if
      i64.const 42   ;; channel id
      i32.const 0    ;; time_ptr
      i32.const 11   ;; time_size == SERIALIZED_SIZE
      i32.const 16   ;; value_ptr
      i32.const 4    ;; value_size
      call $tlm
      drop
      return
    end
    local.get $n
    i32.const 1
    i32.sub
    call $down)
  (func $main
    i32.const 11
    call $down))
