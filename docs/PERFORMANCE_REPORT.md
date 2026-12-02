# Performance Report (Phase 16 / development branch)

Date: 2026-12-02
Hardware: AMD Ryzen 7 5700X (8C/16T, AVX2/FMA), AMD Radeon RX 9060 XT
(7.95 GiB device-local, Vulkan 1.4.359), 32 GB DDR4.
OS/toolchain: Windows 11 x64, GCC 15.2.0, Release.

All values are measured. GPU session-to-session variance is significant; only
same-session comparisons are used for change claims.

## RC.4 baseline (same-session controlled)

| Workload | RC.2 | RC.4 | Change |
|---|---:|---:|---:|
| TinyLlama Q4_K_M 64 tok, Vulkan | 116.21 tok/s | 135.61 tok/s | +16.7% |
| Mistral 7B Q4_K_M 64 tok, Vulkan | 23.67 tok/s | 24.07 tok/s | +1.7% |
| TinyLlama 338-token prefill, Vulkan | 125.23 tok/s | 200.63 tok/s | +60.2% |
| Mistral 338-token prefill, Vulkan | 23.20 tok/s | 25.81 tok/s | +11.2% |
| TinyLlama 64 tok, CPU | 18.94 tok/s | 19.22 tok/s | +1.5% |
| Mistral 64 tok, CPU | 3.11 tok/s | 3.18 tok/s | +2.3% |

Measurement conditions: `Once upon a time` prompt, 8 threads, context 512
(TinyLlama) / 4096 (Mistral), 3-run medians, no concurrent GPU workload.
The RC.2 CLI has no `--prefill-batch`, so its prefill is sequential.

## RC.7 measured (2026-12-02, pre-soak session)

| Workload | RC.7 measured | RC.4 reference |
|---|---:|---:|
| TinyLlama Q4_K_M 64 tok, Vulkan | 139.60 tok/s | 135.61 |
| Mistral 7B Q4_K_M 64 tok, Vulkan | 24.49 tok/s | 24.07 |
| TinyLlama 338-token prefill, Vulkan | 200.42 tok/s | 200.63 |
| Mistral 338-token prefill, Vulkan | 26.69 tok/s | 25.81 |
| TinyLlama 64 tok, CPU | 21.32 tok/s | 19.22 |
| Mistral 64 tok, CPU | 3.39 tok/s | 3.18 |

Conditions: `Once upon a time` for decode, `prompt-338.txt` for prefill,
8 threads, context 512/4096, 3-run medians, no concurrent GPU workload.
The RC.4 column is a prior-session reference; GPU clock/thermal variance means
these are not claimed as a controlled RC.4-to-RC.7 speedup.

### Post-soak thermal-state reference

An immediate RC.7 rerun after the 2-hour GPU soak produced lower values
(TinyLlama Vulkan 93.42 tok/s, Mistral Vulkan 18.30 tok/s, TinyLlama CPU 15.84
tok/s, Mistral CPU 2.67 tok/s, TinyLlama prefill 147.89 tok/s, Mistral prefill
25.14 tok/s) with the same inference code. These are reported as thermal/system
state, not as a code regression or a controlled comparison.

## Development branch impact

The Phase 15–21 work in this branch does not change transformer math or GPU
kernels. It adds:
- device metadata and multi-GPU planning (CLI only),
- memory diagnostics,
- actual-size GPU allocation accounting,
- a local API server,
- Hub dark theme/sidebar.

No inference performance regression is expected. Hub Chat generation on the
dark UI measured **131.28 tok/s** decode and **144.82 tok/s** prefill for
TinyLlama Q4_K_M (3 generated tokens, full Vulkan, context 512).

## API server overhead

The API server runs the same Engine synchronously. It adds HTTP parsing and JSON
serialization but no model copy. Generation is serialized; a bounded worker
pool serves health/API clients and returns 503 under backpressure.

TinyLlama Q4_K_M, full Vulkan, context 512, 16 generated tokens, one
`/v1/completions` request:

```text
prompt 133.75 tok/s | decode 141.19 tok/s | TTFT 37.61 ms
prefill 37.38 ms | decode 106.24 ms
```

These are Runtime timings reported through the HTTP response; they include the
same Engine work as the CLI, not JSON/HTTP parsing time.

## Memory measurements

See `docs/MEMORY_OPTIMIZATION_REPORT.md`. Key points:
- Hub idle: 22.7 MiB working set.
- Hub + TinyLlama full GPU: 733.4 MiB working set, 650 MiB GPU dedicated.
- API server + Mistral full GPU after a short generation: 4.34 GiB working set,
  5.15 GiB GPU dedicated, 1.00 GiB of which is flat KV.

## GPU KV paging (new)

Mistral context 4096, flat vs paged:

| Case | Flat GPU KV | Paged GPU KV | Pages |
|---|---:|---:|---|
| 5-token prompt + 4 gen | 1.00 GiB | 128 MiB | 4 / 1 |
| ~1025-token prompt, after trim | 1.00 GiB | 288 MiB | 9 / 9 |

Repeated generation (TinyLlama 200 iterations, Mistral 50) kept KV at 1/4 pages
and stable GPU totals (TinyLlama ~677 MiB total, Mistral ~4.24 GiB total);
RSS did not grow monotonically. Three 1025-token Mistral runs kept 9/9 KV pages
(288 MiB) after trimming, with stable RSS. A 2-hour four-phase model-switch soak
(12270 TinyLlama + 3247 Mistral generations, 0 errors, 76 cancellations) kept KV
at 1/4 pages and stable RSS with Engine reloads between phases.

Decode (64 tokens, context 4096): TinyLlama flat 140.37 → paged 138.83 tok/s;
Mistral flat 24.67 → paged 24.60 tok/s. 338-token prefill: TinyLlama 200.01 →
200.91, Mistral 26.70 → 26.59 tok/s. Paging overhead is ~1% on TinyLlama decode
and within noise on Mistral; the memory saving is 896 MiB on short Mistral runs.

## Not measured

- Multi-GPU execution (no hardware).
- Multi-hour paged-KV/fragmentation soak (only 200/50-generation runs).
- Distributed execution (not implemented).
- ASAN/Valgrind timing effects.
- Long-duration thermal/clock characterization.
- NVIDIA/Intel/ARM.

## Benchmark protocol for future work

Record CPU/GPU model, OS, driver, backend, model name and SHA-256, quantization,
context, prompt/generation tokens, batch size, GPU layers, warm-up count, run
count, mean/median/min/max, peak RAM, peak VRAM, shared GPU memory, prefill and
decode tok/s, TTFT, temperature/clocks when available. Do not compare different
sessions as if they were controlled A/B runs.
