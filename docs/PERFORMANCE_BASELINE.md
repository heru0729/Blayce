# Performance Baseline

Date: 2026-12-05
Machine: Windows development PC, 31.93 GiB RAM, AMD Ryzen 7 5700X,
AMD Radeon RX 9060 XT 8 GB (Vulkan).
Available models: `stories260K.gguf` (1.12 MiB weights),
`stories15M.gguf` (98 MB file), `Mistral-7B-Instruct-v0.3-Q4_K_M.gguf`
(4.37 GB, Phase 4), TinyLlama-1.1B-Chat Q4_K_M, and quantized test variants.
Qwen2.5-1.5B-Instruct Q4_K_M is supported on CPU and Vulkan. The CPU prefill
weight-row-reuse measurement is recorded in
[`PERFORMANCE_QWEN2_CPU_PREFILL.md`](PERFORMANCE_QWEN2_CPU_PREFILL.md).

Mistral-7B-Instruct Q4_K_M is now present and was measured in Phase 4. The
earlier 24.09 tok/s / 627.6 ms TTFT baseline from a different run was not
reproduced; the measured Phase 4 values below are the current evidence. No
competitor comparison is claimed.

## Benchmark: tiny model, 16 generated tokens, greedy

Command shape:

```powershell
nexus benchmark .cache\models\stories260K.gguf --backend cpu --max-new-tokens 16
```

| Backend | TTFT | Decode | Generation | Wall incl. load | Working set | KV capacity |
|---|---:|---:|---:|---:|---:|---:|
| CPU | 2.050 ms | 1.266 ms | 11,848.3 tok/s | 4.404 ms | 11.06 MiB | 2.50 MiB |
| Vulkan | 0.996 ms | 9.152 ms | 1,639.0 tok/s | 180.347 ms | 77.61 MiB | 3.12 MiB |

Vulkan wall time is dominated by first-use initialization, not steady-state
decode. Do not present it as a steady-state decode comparison.

## Prefix cache: CLI, 5 turns, context 2048

Prompt: `"The quick brown fox jumps over the lazy dog. " * 8`, repeated for 5
turns, `max_new_tokens=2`, CPU, greedy. Final prompt: 1,248 tokens.

| Configuration | Cached / prefilled | TTFT | Generation | Context |
|---|---:|---:|---:|---:|
| Prefix reuse | 998 / 250 (79%) | 498.3 ms | 447.7 tok/s | 1,250 / 2,048 (61%) |
| `--no-prefix-cache` | 0 / 1,248 (0%) | 1,441.4 ms | 375.7 tok/s | 1,250 / 2,048 (61%) |

Relative TTFT improvement in this specific run: **65.4%**. This measures prompt
reuse, not model quality. It is not extrapolated to Mistral.

## GPU prefix cache: full Vulkan, 3 turns, context 1024

AMD Radeon RX 9060 XT, `stories260K.gguf`, greedy, `max_new_tokens=2`, final
prompt 760 tokens:

| Configuration | Cached / prefilled | TTFT | Generation |
|---|---:|---:|---:|
| Prefix reuse | 506 / 254 (66%) | 33.5 ms | 316.4 tok/s |
| `--no-prefix-cache` | 0 / 760 (0%) | 54.7 ms | 498.0 tok/s |

GPU initialization is excluded from per-turn CLI TTFT. The test compares token
outputs against a second engine with prefix cache disabled.

## Repeated prefix-cache trials (Phase 3)

`stories260K.gguf`, 67-76-token prompts, context 512, 5 paired trials per
placement, `max_new_tokens=4`, greedy. The server was restarted for each cache
mode; `--no-prefix-cache` disables reuse.

| Placement | Cache | TTFT mean ± SD | Median | Reuse |
|---|---|---:|---:|---:|
| CPU | ON | 2.31 ± 0.52 ms | 2.08 ms | 94.03% |
| CPU | OFF | 12.29 ± 0.69 ms | 12.16 ms | 0% |
| Full GPU Vulkan | ON | 2.86 ± 1.14 ms | 3.39 ms | 94.37% |
| Full GPU Vulkan | OFF | 5.10 ± 0.63 ms | 4.97 ms | 0% |
| Hybrid Vulkan 1/5 | ON | 3.94 ± 0.87 ms | 3.72 ms | 94.74% |
| Hybrid Vulkan 1/5 | OFF | 42.80 ± 2.58 ms | 43.94 ms | 0% |

Greedy token IDs matched the no-cache baseline in the hybrid test. These are
tiny-model results and do not generalize to Mistral scale.

## Mistral-7B-Instruct-v0.3 Q4_K_M (Phase 4)

AMD Radeon RX 9060 XT 8 GB, Ryzen 7 5700X, context 2048 unless noted, greedy.
The model file is 4,372,812,000 bytes; SHA256 is in
`docs/PHASE4_VERIFICATION.md`.

### Single-request generation

| Placement | Generation | TTFT (short prompt) | Working set |
|---|---:|---:|---:|
| CPU, 8 threads | 2.76 tok/s | 5.4 s | 4.33 GiB |
| Full Vulkan, 32/32 layers | 18.0-19.7 tok/s | 0.60-0.62 s | 4.5-4.7 GiB |
| Hybrid Vulkan, 8/32 layers | 3.46 tok/s | 4.79 s | 1.21 -> 4.76 GiB |

Full GPU 977-token prompt at context 4096: prefill 38.5 s, TTFT 38.6 s,
generation 17.5 tok/s. Hybrid 8/32 at context 8192: 1,218-token prompt prefill
**436.5 s**, TTFT 436.7 s, generation 2.36 tok/s. The hybrid long-context path
is not interactive.

### Prefix cache, 5 trials

Identical prompts for cache ON/OFF, `max_new_tokens=4`. All Greedy outputs
matched.

| Placement | Cache | TTFT mean ± SD | Median | Reuse | Gen tok/s |
|---|---|---:|---:|---:|---:|
| CPU | ON | 1,353.4 ± 4.6 ms | 1,350.8 ms | 89.19% | 2.80 |
| CPU | OFF | 12,219.5 ± 115.7 ms | 12,156.7 ms | 0% | 2.81 |
| Full GPU | ON | 166.4 ± 6.4 ms | 164.5 ms | 89.74% | 20.68 |
| Full GPU | OFF | 1,516.4 ± 9.1 ms | 1,512.4 ms | 0% | 21.45 |
| Hybrid 8/32 | ON | 1,131.6 ± 8.4 ms | 1,129.5 ms | 90.24% | 3.53 |
| Hybrid 8/32 | OFF | 11,536.6 ± 78.8 ms | 11,513.4 ms | 0% | 3.50 |

These are one-machine, one-model, prompt-reuse measurements. They are not
competitor results and are not extrapolated to other models.

## Context compression: reserve-aware policy

Context 512, 5 long turns, extractive compression:

- Policy: `rebuild`
- original 1,248 -> planned 311 tokens
- summarized 7 turns
- compression work: ~16 ms
- final context: 313 / 512 (61%), leaving generation/next-turn headroom

Context 320 with a 293-token current message correctly dropped history and
still refused nothing; final context 295/320 (92%). This demonstrates the
generation/current-message reserve: compression never merely packs history up to
100%.

## Cancellation

CPU tiny model, long prompt, Ctrl+C immediately after Enter:

- `Cancelled` observed in **172-185 ms** across three runs
- `generated 0`
- exercises the prefill cancellation path

Mistral-scale cancellation latency, GPU-dispatch cancellation, and real
keyboard/IME timing are not measured.

## What is not measured

- Qwen/Gemma/Phi performance.
- Ollama, LM Studio, and llama.cpp comparison (not installed under equal
  conditions).
- Sustained generation over minutes beyond the 30-minute API soak.
- RAM/VRAM under many simultaneous clients.
- Quantized KV and speculative decoding (not implemented).
- A large-to-large zero-downtime model switch on this 8 GB GPU.
- Interactive hybrid long-context performance; the measured 1,218-token
  prefill was 436.5 s.
