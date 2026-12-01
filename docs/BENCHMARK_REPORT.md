# NEXUS Benchmark Report

Date: 2026-12-01
Version: 0.5.0
Status: measured on the validation machine; no estimated numbers.

## Environment

- CPU: AMD Ryzen 7 5700X, 8 physical / 16 logical cores
- RAM: 31.93 GiB
- GPU: AMD Radeon RX 9060 XT, Vulkan 1.4 driver, 7.95 GiB reported device-local
- OS: Windows, MinGW-w64 GCC, Release build (`-O3 -DNDEBUG`)
- Reference: llama.cpp built in `.cache/llama_ref`, greedy decoding

All NEXUS numbers below come from real execution. Timing varies with desktop
load and driver state. CPU and GPU rows use one measured run unless stated.

## GPU compute self-test

`nexus gpu selftest` (reference matmul shader):

| Shape | Max abs error vs CPU | GPU ms |
|---|---|---|
| 37x53x29 | 9.54e-07 | 0.032 |
| 64x48x96 | 3.81e-06 | 0.087 |
| 128x128x128 | 6.68e-06 | 0.142 |

`nexus gpu benchmark --size 512 --runs 5`:

- GPU time min/mean: 0.811 / 0.856 ms
- Throughput: 313.4 GFLOP/s (timestamp-derived)
- Max abs error vs CPU: 3.8e-5

This is the naive reference shader. It is not the token-generation GEMV and it
is not a claim of peak GPU throughput.

## TinyLlama-1.1B generation

Model: TinyLlama-1.1B-Chat-v1.0 (Apache-2.0), locally derived Q4_K_M file.
Context 2048, prompt 38 tokens, 64 generated tokens, greedy, 8 threads.

| Backend | Load ms | TTFT ms | Prompt tok/s | Generation tok/s | GPU weights | Peak working set |
|---|---|---|---|---|---|---|
| CPU AVX2 | 25 | 1800 | 21.1 | 20.6 | 0 | 713 MiB |
| Vulkan full GPU | 6794 | 691 | 55.0 | 55.3 | 3.85 GiB | 1.52 GiB |
| Vulkan hybrid 8/22 | 2457 | 1624 | 23.4 | 23.5 | 1.31 GiB | 807 MiB |
| Vulkan hybrid 16/22 | 4776 | 1152 | 33.0 | 32.2 | 2.63 GiB | 807 MiB |

Full GPU is 2.7x the CPU generation rate and 2.6x prompt processing on this
machine. Hybrid scales with the number of GPU layers; 8 layers is only slightly
faster than CPU because the remaining CPU layers dominate.

Hub Benchmark Center, same model/backend with 3 measured runs, context 512,
64 tokens per run:

- Backend: NEXUS Vulkan Backend (full GPU), 22/22 layers
- Mean TTFT: 235.0 ms
- Mean generation: 55.64 tok/s
- Max generation: 56.06 tok/s
- Results persisted to `%LOCALAPPDATA%\NEXUS\benchmarks.tsv`

## Phase 11: quantized Vulkan weights

TinyLlama-1.1B, 20 generated tokens, greedy, context 2048, one run each:

| Format | GPU weights | Load ms | Generation tok/s | Reference |
|---|---|---|---|---|
| Q4_0 | 586.5 MiB | ~700 | 175.8 | exact |
| Q5_0 | 702.0 MiB | ~570 | 151.9 | exact |
| Q4_K_M | 601.0 MiB | ~525 | 113.8 | exact |
| Q5_K_M | 702.1 MiB | ~573 | 84.4 | exact |
| Q6_K | 809.6 MiB | ~617 | 60.8 | exact |
| F32 (old path) | 3.85 GiB | 6794 | 55.3 | exact |

Q4_K_M packed GPU storage is 630,214,656 bytes, about 6.5x smaller than the
F32 path.

## Phase 12: Mistral-7B-Instruct-v0.3 Q4_K_M

Context 4096, prompt 38, 64 generated tokens, greedy, threads 8, one run:

| Backend | Load ms | TTFT ms | Prompt tok/s | Generation tok/s | Weights | KV | Peak |
|---|---|---|---|---|---|---|---|
| CPU AVX2 | 143 | 10758 | 3.53 | 3.59 | 4.07 GiB | 1.00 GiB | 5.02 GiB |
| Vulkan full GPU | 2373 | 1575 | 24.13 | 24.37 | 4.00 GiB | 1.00 GiB | 5.24 GiB |

Raw 32-token greedy completion matched llama.cpp exactly. 256-token GPU
generation completed at context 4096. CPU context 8192 and 16384 loaded and
generated. RC.3 Flash Attention validated GPU context 8192; see
`docs/PHASE_14_REPORT.md` for the newer measurements.

The full-GPU load time includes dequantizing and transposing all weights to F32
and uploading them to device-local memory. It is not steady-state cost.

## K-quant CPU baseline (Phase 3.6)

Same TinyLlama model, context 2048, prompt 38, greedy, 8 threads, one measured
run after the K-specific AVX2 optimization:

| Format | TTFT ms | Prompt tok/s | Generation tok/s | Weight MiB | Peak MiB |
|---|---|---|---|---|---|
| Q4_K_M | 1770 | 21.5 | 20.9 | 636.18 | 712.45 |
| Q5_K_M | 1870 | 20.3 | 20.4 | 745.11 | 813.61 |
| Q6_K | 1679 | 22.6 | 22.4 | 860.86 | 921.03 |

Before the K AVX2 optimization, Q4_K_M/Q5_K_M/Q6_K measured about
13.5/12.2/5.4 tok/s. The optimized integer-subblock path improved the measured
rate; it was kept because the improvement was measured, not assumed.

## Legacy quantized CPU baseline (Phase 3.5)

The Phase 3.5 report contains the Q8_0/Q4_0/Q4_1/Q5_0/Q5_1 tables. They remain
valid for CPU execution; this report does not replace them.

## Real-model correctness

- TinyLlama F32 and Q4_K_M full-GPU 20-token greedy output matched llama.cpp
  exactly for the tested prompt.
- The 4-layer hybrid run matched the same 20-token reference.
- Automated GPU tests check 12-token completions for full GPU, hybrid,
  quantized-weight expansion and automatic selection.

## Benchmark API

`nexus/runtime/benchmark.h` exposes `run_benchmark()` and `benchmark_model()`.
Both run greedy generation for a requested number of runs, reset the KV cache
through `Engine::generate`, and report only measured fields:

- TTFT, prefill, decode
- prompt and generation tokens/s
- generated token count, finish reason, KV cache bytes
- mean/min/max aggregates
- backend, GPU layer count, GPU weights and load time

The CLI benchmark remains the source of the tables above.

## Interpretation and limits

- The GPU GEMV is bandwidth-oriented and processes one token at a time. Batched
  prefill would improve prompt throughput.
- GPU weights are F32, so VRAM use is about 4 bytes/parameter. Quantized GPU
  storage is not implemented.
- Hybrid timings include CPU layers, GPU layers and hidden-state transfers.
- No 7B/13B model has been validated yet.
- No thermal throttling or long-duration stability test has been run.
- Numbers are from one machine and one run per row; do not present them as
  universal performance claims.
