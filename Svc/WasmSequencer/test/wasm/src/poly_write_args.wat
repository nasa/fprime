;; Calls poly_write once, taking every argument from an exported mutable global, so a
;; test can LOAD it, override one argument with GLOBAL_SET_*, then INVOKE it. The
;; defaults are a valid call: entry 2, status STALE, the time at 0 and the I32 value
;; at 16. The data segments hold the serialized times and values the tests point at.
;; Memory is 128 bytes, so a pointer of 10000 is out of bounds.
;; poly_write(entry_id:i64, status, time_ptr, time_size, value_ptr, value_size)
(module
  (import "fprime_v1" "poly_write"
    (func $poly_write (param i64 i32 i32 i32 i32 i32)))
  (memory 128 (pagesize 1))
  (export "memory" (memory 0))
  ;; 0: Fw::Time: TB_WORKSTATION_TIME (2), context 7, 1000 s, 2000 us
  (data (i32.const 0) "\00\02\07\00\00\03\e8\00\00\07\d0")
  ;; 16: I32 0x11223344 (8 bytes)
  (data (i32.const 16) "\00\00\00\06\11\22\33\44")
  ;; 32: Fw::Time with 1000000 us, which Fw::Time rejects
  (data (i32.const 32) "\00\02\07\00\00\03\e8\00\0f\42\40")
  ;; 48: a pointer (tag 12) (12 bytes)
  (data (i32.const 48) "\00\00\00\0c\00\00\00\00\de\ad\be\ef")
  ;; 64: an unknown type tag, 99 (8 bytes)
  (data (i32.const 64) "\00\00\00\63\00\00\00\00")
  ;; 72: the no-type tag, 0 (4 bytes)
  (data (i32.const 72) "\00\00\00\00")
  ;; 80: F64 1.5 (12 bytes: the largest serialized value)
  (data (i32.const 80) "\00\00\00\0a\3f\f8\00\00\00\00\00\00")
  (global $id (export "id") (mut i64) (i64.const 2))
  (global $status (export "status") (mut i32) (i32.const 2))
  (global $time_ptr (export "time_ptr") (mut i32) (i32.const 0))
  (global $time_size (export "time_size") (mut i32) (i32.const 11))
  (global $value_ptr (export "value_ptr") (mut i32) (i32.const 16))
  (global $value_size (export "value_size") (mut i32) (i32.const 8))
  (export "main" (func $main))
  (func $main
    global.get $id
    global.get $status
    global.get $time_ptr
    global.get $time_size
    global.get $value_ptr
    global.get $value_size
    call $poly_write))
