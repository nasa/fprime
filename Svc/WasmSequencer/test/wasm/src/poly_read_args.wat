;; Calls poly_read once, taking every argument from an exported mutable global, so a
;; test can LOAD it, override one argument with GLOBAL_SET_*, then INVOKE it. The
;; defaults are a valid call: entry 2, an 11-byte time at 0, a 12-byte value buffer
;; at 16. Memory is 64 bytes, so a pointer of 10000 is out of bounds.
;; poly_read(entry_id:i64, time_ptr, time_size, value_ptr, value_size) -> i32(status)
(module
  (import "fprime_v1" "poly_read"
    (func $poly_read (param i64 i32 i32 i32 i32) (result i32)))
  (memory 64 (pagesize 1))
  (export "memory" (memory 0))
  (global $id (export "id") (mut i64) (i64.const 2))
  (global $time_ptr (export "time_ptr") (mut i32) (i32.const 0))
  (global $time_size (export "time_size") (mut i32) (i32.const 11))
  (global $value_ptr (export "value_ptr") (mut i32) (i32.const 16))
  (global $value_size (export "value_size") (mut i32) (i32.const 12))
  (export "main" (func $main))
  (func $main
    global.get $id
    global.get $time_ptr
    global.get $time_size
    global.get $value_ptr
    global.get $value_size
    call $poly_read
    drop))
