;; Nested call stack for the backtrace events: main -> $outer -> $inner, where
;; $inner sends a command and then traps. The command response (CommandComplete /
;; CommandError) and the trap (SequenceTrapped) each report a three-deep
;; backtrace, innermost first.
(module
  (import "fprime_v1" "cmd" (func $cmd (param i32 i32) (result i32)))
  (memory 64 (pagesize 1))
  (export "memory" (memory 0))
  (data (i32.const 0) "\de\ad\be\ef\01\02\03\04")
  (export "main" (func $main))
  (func $inner
    i32.const 0
    i32.const 8
    call $cmd
    drop
    unreachable)
  (func $outer
    call $inner)
  (func $main
    call $outer))
