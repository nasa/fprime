;; Calls `cmd` with len == FW_COM_BUFFER_MAX_SIZE (512) - sizeof(FwPacketDescriptorType) (2) = 510,
;; the largest payload the host accepts: the command is dispatched (boundary of cmd_toobig.wasm).
(module
  (import "fprime_v1" "cmd" (func $cmd (param i32 i32) (result i32)))
  (memory 512 (pagesize 1))
  (export "memory" (memory 0))
  (export "main" (func $main))
  (func $main
    i32.const 0
    i32.const 510
    call $cmd
    drop))
