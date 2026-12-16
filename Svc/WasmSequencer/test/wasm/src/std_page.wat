;; One standard 64 KiB WebAssembly page (no custom page size), as emitted by a
;; Wasm 1.0 toolchain. Its memory is requested from the guest allocator with
;; 64 KiB-page alignment rather than the 1-byte alignment of (pagesize 1).
(module
  (memory 1)
  (export "memory" (memory 0))
  (export "main" (func $main))
  (func $main))
