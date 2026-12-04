# Performance Baseline

Date: 2026-12-04
Machine: Windows development PC, 31.93 GiB RAM, Ryzen-class CPU,
Vulkan-capable AMD GPU.
Available models: `stories260K.gguf` (1.12 MiB weights),
`stories15M.gguf` (98 MB file).
**Mistral-7B-Instruct-v0.3 Q4_K_M is not present on this machine.** The earlier
24.09 tok/s / 627.6 ms TTFT baseline therefore could not be reproduced.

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

## Prefix cache: TUI, 5 turns, context 2048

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

GPU initialization is excluded from per-turn TUI TTFT. The test compares token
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

- Mistral-7B/Qwen/Gemma/Phi performance.
- Ollama and LM Studio comparison (not installed).
- Sustained generation over minutes.
- RAM/VRAM under multiple simultaneous clients.
- Quantized KV and speculative decoding (not implemented).
- Mistral-7B/Qwen/Gemma/Phi performance.
- Sustained multi-minute generation beyond the 30-minute API soak.
