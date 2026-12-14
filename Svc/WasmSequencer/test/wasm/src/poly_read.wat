;; Reads PolyDb entry 2 and VALIDATES the round trip: the measurement status, all 11
;; bytes of the serialized time, the serialized I32 value, and that the host wrote only
;; the value's serialized bytes (8 of the 12-byte buffer).
;; The test returns time TB_WORKSTATION_TIME (2), context 7, 1000 s, 2000 us, which
;; serializes big-endian as 00 02 | 07 | 00 00 03 e8 | 00 00 07 d0.
;; poly_read(entry_id:i64, time_ptr, time_size, value_ptr, value_size) -> i32(status)
(module
  (import "fprime_v1" "poly_read"
    (func $poly_read (param i64 i32 i32 i32 i32) (result i32)))
  (memory 64 (pagesize 1))
  (export "memory" (memory 0))
  (export "main" (func $main))
  (func $main
    ;; Sentinel past the 8 serialized bytes of an I32 value: the host must not touch it
    i32.const 24
    i32.const 0xA5A5A5A5
    i32.store
    i64.const 2    ;; entry id
    i32.const 0    ;; time_ptr
    i32.const 11   ;; time_size == Fw::Time::SERIALIZED_SIZE
    i32.const 16   ;; value_ptr
    i32.const 12   ;; value_size == FPRIME_POLY_VALUE_MAX_SIZE
    call $poly_read
    ;; Require Svc::MeasurementStatus::STALE (2), not the default OK
    i32.const 2
    i32.ne
    if
      unreachable
    end
    ;; Time bytes 0..3: time base 2, context 7, seconds MSB (i32.load is little-endian)
    i32.const 0
    i32.load
    i32.const 0x00070200
    i32.ne
    if
      unreachable
    end
    ;; Time bytes 3..6: seconds 1000
    i32.const 3
    i32.load
    i32.const 0xE8030000
    i32.ne
    if
      unreachable
    end
    ;; Time bytes 7..10: microseconds 2000
    i32.const 7
    i32.load
    i32.const 0xD0070000
    i32.ne
    if
      unreachable
    end
    ;; Type tag: big-endian FPRIME_POLY_TYPE_I32 (6)
    i32.const 16
    i32.load
    i32.const 0x06000000
    i32.ne
    if
      unreachable
    end
    ;; Value: big-endian 0x11223344
    i32.const 20
    i32.load
    i32.const 0x44332211
    i32.ne
    if
      unreachable
    end
    ;; The sentinel is intact
    i32.const 24
    i32.load
    i32.const 0xA5A5A5A5
    i32.ne
    if
      unreachable
    end))
