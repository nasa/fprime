;; A call stack deeper than Wasm.BACKTRACE_DEPTH (4): main recurses 12 frames
;; into $down, which traps. SequenceBacktrace carries the innermost BACKTRACE_DEPTH PCs and
;; the full depth.
(module
  (export "main" (func $main))
  (func $down (param $n i32)
    local.get $n
    i32.eqz
    if
      unreachable
    end
    local.get $n
    i32.const 1
    i32.sub
    call $down)
  (func $main
    i32.const 11
    call $down))
