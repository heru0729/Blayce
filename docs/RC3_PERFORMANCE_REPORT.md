# RC.3 Independent Performance Report

Date: 2026-12-01
Hardware: AMD Ryzen 7 5700X (8C/16T, AVX2/FMA);
AMD Radeon RX 9060 XT (Vulkan 1.4.359, driver 2.0.416, 7.95 GiB VRAM).
OS/toolchain: Windows 11 x64, GCC 15.2.0, Release builds.

All numbers are measured. No estimated values are used. The machine was checked
for lingering Hub/benchmark processes holding GPU memory before the controlled
runs. Each 64-token value is the median of three runs; prefill rows are medians
of three runs unless stated otherwise.

## Important measurement note

Run-to-run GPU variance is significant on this machine. An earlier RC.3 session
reported 128.49 tok/s for TinyLlama 64-token decode; a later clean session with
the same RC.3 binary measured 138.39 tok/s. The RC.2-vs-RC.4 comparison below
was performed **in one clean session with both binaries** to avoid mixing
thermal/clock states. Do not compare numbers from different sessions as if they
were a controlled A/B test.

## RC.2 vs RC.4 (controlled same-session comparison)

RC.2 baseline commit `9dde50c`, RC.4 fixed branch `rc4-fixes`. RC.4's GPU
sampling fix does not affect greedy benchmark results.

| Workload | RC.2 | RC.4 | Change |
|---|---:|---:|---:|
| TinyLlama Q4_K_M 64 tok, Vulkan | 116.21 tok/s | 135.61 tok/s | +16.7% |
| Mistral 7B Q4_K_M 64 tok, Vulkan | 23.67 tok/s | 24.07 tok/s | +1.7% |
| TinyLlama 64 tok, CPU | 18.94 tok/s | 19.22 tok/s | +1.5% |
| Mistral 7B 64 tok, CPU | 3.11 tok/s | 3.18 tok/s | +2.3% |
| TinyLlama 338-token prefill, Vulkan | 125.23 tok/s | 200.63 tok/s | +60.2% |
| Mistral 7B 338-token prefill, Vulkan | 23.20 tok/s | 25.81 tok/s | +11.2% |

The RC.2 CLI has no `--prefill-batch` option; RC.2 prefill rows are sequential
token processing. RC.4 uses a 32-token chunk.

## RC.3 vs RC.4 (same-session)

The only runtime difference in RC.4 is the GPU top-p survivor fix and Hub
version string; decode/prefill performance is unchanged within noise.

| Workload | RC.3 | RC.4 |
|---|---:|---:|
| TinyLlama 64 tok, Vulkan | 138.39 tok/s | 138.25 tok/s |
| Mistral 7B 64 tok, Vulkan | 24.23 tok/s | 24.10 tok/s |
| TinyLlama 338-token prefill, Vulkan | 200.62 tok/s | 201.23 tok/s |
| Mistral 7B 338-token prefill, Vulkan | 26.21 tok/s | 26.19 tok/s |

## Batched prefill scaling (RC.3)

Exact token counts; greedy output identical to sequential at all sizes.
`prefill-batch 0` vs `prefill-batch 32`.

| Tokens | Backend | Sequential TTFT | Batched TTFT | Sequential tok/s | Batched tok/s |
|---:|---|---:|---:|---:|---:|
| 5 | CPU | 302.8 ms | 246.3 ms | 16.52 | 20.31 |
| 32 | CPU | 1595.9 ms | 1408.4 ms | 20.06 | 22.73 |
| 338 | CPU | 19515.0 ms | 15720.4 ms | 17.34 | 21.53 |
| 1024 | CPU | 81871.1 ms | 68049.1 ms | 12.54 | 15.10 |
| 5 | Vulkan | 48.9 ms | 41.1 ms | 102.78 | 122.32 |
| 32 | Vulkan | 248.7 ms | 171.2 ms | 128.98 | 187.55 |
| 338 | Vulkan | 2574.5 ms | 1688.9 ms | 132.49 | 202.89 |
| 1024 | Vulkan | 9520.5 ms | 5376.3 ms | 110.03 | 197.94 |

The 1024-token run used context 2048. Longer prompts increase attention cost
(sequential and batched), so batch throughput converges toward the compute limit
at 1024 tokens.

## Long generation

| Workload | Generation | Peak working set | Resident KV |
|---|---:|---:|---:|
| TinyLlama CPU, 1024 tok | 12.36 tok/s | 670.15 MiB | 44.69 MiB |
| TinyLlama Vulkan, 1024 tok | 90.78 tok/s | 762.44 MiB | 88.00 MiB (flat) |
| Mistral CPU, 256 tok | 3.26 tok/s | 4.09 GiB | 68.00 MiB |
| Mistral Vulkan, 256 tok | 20.21 tok/s | 4.24 GiB | 1.00 GiB (flat) |

Context: TinyLlama 2048, Mistral 4096. CPU KV is paged; Vulkan KV is flat and
preallocated.

## Transfer measurements

TinyLlama 64-token generation:

| Sampling path | Host→GPU | GPU→host | Generation |
|---|---:|---:|---:|
| GPU sampling | 544 KiB | 512 B | 128.6 tok/s |
| CPU sampling fallback (`--repeat-penalty 1.1`) | 544 KiB | 7.81 MiB | 114.5 tok/s |

Mistral 7B, 48-token prompt + 64 generated tokens, GPU sampling:
1.58 MiB host→GPU, 512 B GPU→host.

## Flash Attention error

Instrumented comparison of Flash vs legacy attention on the same logits:

| Prompt tokens | Context | Max abs logit error | Mean abs error | Argmax |
|---:|---:|---:|---:|---|
| 6 | 512 | 1.05e-05 | 1.67e-06 | same |
| 339 | 2048 | 6.68e-06 | 1.20e-06 | same |
| 1025 | 2048 | 7.63e-06 | 1.50e-06 | same |

Mistral 4096: max abs 5.72e-06, argmax same. Greedy text matched.

## GPU sampling performance and distribution

- Greedy GPU sampling: 130.14 tok/s (TinyLlama, 32 generated tokens).
- Temperature/top-k/top-p GPU sampling: 116.77 tok/s.
- CPU fallback top_k=0: 74.28 tok/s; top_k=129: 96.66 tok/s; repetition
  penalty: 95.95-114.61 tok/s.
- After the RC.4 top-p fix, 2000-sample distributions match CPU probabilities
  within 2.70e-06 / 1.56e-05 / 6.20e-06 for the tested cases (see
  `docs/RC3_TEST_RESULTS.md`).

## Caveats

- No NVIDIA/Intel/ARM/Multi-GPU measurements exist.
- No per-op GPU timestamp profile; timings are whole-run wall clock.
- No thermal soak; GPU clocks and driver state can change results between
  sessions.
- CPU numbers are single-socket desktop measurements, not server/NUMA results.
