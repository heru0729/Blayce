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

## Context compression: forced narrow window

Context 256, 4 long turns, extractive compression:

- Policy: `rebuild`
- original 1,248 -> planned 248 tokens (one current message; history removed)
- summarized 8 turns
- compression work: ~18 ms
- final context: 250 / 256 (97%)

Context 1024, 5 turns triggered an earlier rebuild (1,248 -> 939, 3 turns
summarized, ~24 ms) with 74% prefix reuse on the next measured turn. The exact
plan varies with history and threshold timing.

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
- Real AMD Vulkan numbers for prefix reuse (CPU-only).
