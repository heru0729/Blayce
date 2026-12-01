# Phase 1 / Phase 2 Completion Report

> Historical milestone report. Phase 3 and Phase 3.5 (F32 + direct quantized
> Llama inference) are now implemented; see `PHASE_3_REPORT.md` and
> `PHASE_3_5_REPORT.md`. Statements below about inference being unimplemented
> describe the Phase 2 milestone, not current HEAD.

Date: 2026-11-30
Build: Release, MinGW-w64 GCC 15.2.0, CMake 4.3.3, Ninja 1.12.1

## Scope delivered

### Phase 1

- CMake project with `nexus_runtime` static library and `nexus` CLI.
- C++20 public API headers.
- Typed error model, process-wide logger, CPU/memory queries.
- Persistent thread pool with exception propagation and concurrent callers.
- GoogleTest integration and CTest discovery.
- Warnings treated as errors for project targets.

### Phase 2

- Shape, DType, Tensor, 64-byte-aligned MemoryPool with live allocation stats.
- Read-only memory mapping for GGUF files.
- GGUF v2/v3 parser with metadata, tensor directory, validation, and limits.
- Decoders for F32, F16, BF16, Q4_0, Q4_1, Q5_0, Q5_1, Q8_0, Q8_1.
- Explicit quantization/architecture capability registry.
- CPU backend scalar reference kernels.
- AVX2 + FMA kernels for matmul, vector ops, RMSNorm, LayerNorm and dot.
- Runtime dispatch; safe scalar fallback.
- Validated F32 ops API.
- CLI subset: runtime info/selftest, hardware, models list/info/verify.

## Verification executed

### Automated tests

Command:

```powershell
ctest --test-dir build --output-on-failure
```

Result: **82/82 passed**, 0 failed, total wall time about 1.3 seconds.

Coverage by file:

| File | Focus |
|---|---|
| `test_core.cpp` | version, CPU/memory info, logger, backend contract, registry |
| `test_error.cpp` | error codes and messages |
| `test_dtype_shape.cpp` | shape math, overflow, dtype sizes, FP16/BF16 |
| `test_quant.cpp` | block decoders with hand-built blocks |
| `test_memory_tensor.cpp` | alignment, accounting, views, lifetime |
| `test_thread_pool.cpp` | scheduling, exceptions, concurrent callers |
| `test_cpu_ops.cpp` | scalar vs AVX2 vs double-precision references |
| `test_gguf.cpp` | valid/malformed GGUF corpus, model access, vocabulary |

Compiler warnings: build completed with `-Wall -Wextra -Wpedantic -Wshadow
-Wnon-virtual-dtor -Werror`.

### Real GGUF file

File: `tinyllamas/stories260K.gguf` (public model, 1,185,376 bytes)
Downloaded manually for this validation and not committed.

```text
GGUF version: 3
Architecture: llama
Tensors: 48
Storage: f32
Context length: 2048
Vocabulary tokens: 512
All tensors supported: yes
```

`nexus models verify --checksum` opened all 48 tensors through the mmap path and
reported PASS. Tensor checksum was computed over real F32 values. No inference
was performed and none is claimed.

### CPU self-test

Environment: Ryzen 7 5700X, 8 worker threads, AVX2/FMA dispatch.

- Correctness: max absolute error 4.93e-07 vs a double-precision reference on
  64×48 × 48×40.
- Throughput: 512×512×512 F32 matmul × 10, five runs on the same build:
  **96.12–139.42 GFLOP/s** (individual runs included 105.99, 104.87, 139.42,
  96.12 and 126.35). A responsive desktop was in use, so turbo state and
  background load caused wide variance.
- 31.93 GiB RAM reported by the OS; 17.58 GiB available at measurement time.

The throughput number is a single-machine, multi-run range. It is not a
cross-engine comparison and is not stored as a Benchmark Center record.
A controlled benchmark mode with pinning, warm-up and repeated trials belongs
to Phase 5.

## Known gaps after Phase 2

- No inference: no tokenizer, sampler, KV cache, transformer or streaming.
- No Vulkan backend or GPU memory management.
- No Hub UI.
- No Q4_K/Q5_K/Q6_K or IQ support; typical modern 4-bit models cannot load.
- No large-model load test.
- No ASAN/Valgrind run.
- No download manager, benchmark center, or persistence layer.

## Next milestone

Phase 3 begins with tokenizer and sampling fixtures, then KV cache, then a
llama-family F32 reference transformer, then end-to-end streaming generation on
a small model. Acceptance criteria are in `ROADMAP.md`.

No Phase 3 claim should be made until:
- tokenizer round-trip tests pass on a real vocabulary,
- deterministic generation is reproducible,
- measured TTFT/tokens-per-second are recorded with hardware and settings.
