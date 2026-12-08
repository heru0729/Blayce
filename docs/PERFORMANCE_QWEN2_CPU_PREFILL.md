# Qwen2 CPU Prefill: Weight-Row Reuse Measurement

Date: 2026-12-08
Machine: AMD Ryzen 7 5700X, 32 GiB RAM, Windows 11.
Model: Qwen2.5-1.5B-Instruct Q4_K_M (`qwen2.5-1.5b-instruct-q4_k_m.gguf`).
Backend: CPU, 8 threads, context 2048, greedy, 4 generated tokens.
Prompt: `"The quick brown fox jumps over the lazy dog. " * 24`
(240 prompt tokens).

## Comparison

- Before: commit `2fb7cd9` (parent of `22a15a8 perf(cpu): share quantized
  weight decode across prefill rows`), CPU-only release build.
- After: `1.0.0-dev` development tree with the optimization, CPU backend.

The same model file, prompt text, thread count, context length, sampling
(greedy), and generation limit were used for every run. Three runs were made per
side.

## Results

| Run | Before prefill | Before prompt tok/s | After prefill | After prompt tok/s |
|---|---:|---:|---:|---:|
| 1 | 14,598.3 ms | 16.44 | 8,372.7 ms | 28.67 |
| 2 | 14,324.8 ms | 16.75 | 8,572.4 ms | 28.00 |
| 3 | 14,113.3 ms | 17.01 | 8,448.4 ms | 28.41 |
| Mean | **14,345.5 ms** | **16.73** | **8,464.5 ms** | **28.36** |

- Prefill time reduction: **41.0%**
- Prompt processing speedup: **1.70x**
- TTFT followed prefill (mean 14,346.0 ms -> 8,465.5 ms)
- Generation speed after prefill was unchanged within noise:
  - Before mean: ~11.98 tok/s
  - After mean: ~11.48 tok/s
- Working set after generation remained ~1.00 GiB.

## Interpretation

The optimization targets multi-row quantized prefill by sharing decoded weight
rows across prompt rows. The measured effect is on prompt processing/TTFT, which
matches the intended scope. Generation throughput is not claimed as improved.

This is a single-machine, single-model measurement and is not a competitor
comparison.

## Vulkan reference (current build)

Same prompt/model, full Vulkan on AMD Radeon RX 9060 XT:

| Metric | Value |
|---|---:|
| Prefill | 2,247.0 ms |
| Prompt processing | 106.81 tok/s |
| TTFT | 2,247.7 ms |
| Generation | 43.26 tok/s |
| KV resident/peak | 28.00 MiB / 28.00 MiB |
| Working set after generation | 1.22 GiB |

## Reproduction

```powershell
$prompt = (("The quick brown fox jumps over the lazy dog. ") * 24).Trim()
.\build\cli\nexus.exe benchmark .\qwen2.5-1.5b-instruct-q4_k_m.gguf `
  --prompt $prompt --max-new-tokens 4 --threads 8 --context 2048 --backend cpu
```

For the before side, check out `22a15a8^`, configure with
`-DNEXUS_ENABLE_VULKAN=OFF -DNEXUS_BUILD_TESTS=OFF`, build the `nexus` target,
and run the same command.
