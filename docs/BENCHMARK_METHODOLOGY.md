# Benchmark Methodology

Date: 2026-12-04
Purpose: make NEXUS performance claims reproducible and comparable without
installing or modifying competitor products.

## Required conditions

Record all of the following with every result:

- OS and build number
- CPU model, physical/logical cores, RAM
- GPU model, driver, Vulkan runtime version
- NEXUS version and commit
- Model filename and SHA-256
- Architecture and quantization
- Backend (`cpu`/`vulkan`), GPU layers
- Context length
- Prompt text and token count
- Generated token count
- Sampling (temperature, top-k, top-p, repetition, seed)
- Warmup vs measured run
- Number of runs
- Prefix cache enabled/disabled
- Context policy action, if compression occurred

## Commands

Single measured run:

```powershell
nexus benchmark <model.gguf> --backend cpu --max-new-tokens 64
nexus benchmark <model.gguf> --backend vulkan --max-new-tokens 64
```

Repeated same-condition comparison (llama-bench pp512/tg128 style;
1 warmup + 3 measured runs, median reported, prefix cache off by
default so prefill is cold every run):

```powershell
nexus benchmark <model.gguf> --backend vulkan --context 8192 --prompt-tokens 512 --max-new-tokens 128 --runs 3
nexus benchmark <model.gguf> --backend cpu --threads 8 --context 8192 --prompt-tokens 512 --max-new-tokens 128 --runs 3
```

CLI multi-turn prefix test:

```powershell
nexus --model <model.gguf> --context 2048
# send N turns, then /stats
```

Disable prefix reuse for a control run:

```powershell
nexus --model <model.gguf> --context 2048 --no-prefix-cache
```

## Separation rules

1. **Cold load** includes model mapping, tokenizer construction, workspace
   allocation, and GPU initialization.
2. **Warm generation** is the second or later call on an already loaded Engine.
3. **TTFT** includes tokenization + prefill + first sample. With prefix reuse,
   record cached and prefilled token counts.
4. **Decode tok/s** uses `(generated-1) / decode_ms`, as reported by the Engine.
5. Do not compare a cold Vulkan run with a warm CPU run.
6. Report median and spread when more than one run is used. A single run is
   labelled as such.

## Competitor comparison

If Ollama and LM Studio become available:

- Use the same model file (copy, same SHA-256), quantization, context, prompt,
  generation length, sampling, and backend.
- Record their versions and server settings.
- Use each product's OpenAI-compatible `/v1/chat/completions` with streaming.
- Measure wall-clock TTFT at the first non-empty content delta and total decode
  time at the finish event.
- Do not install or reconfigure competitor software without explicit approval.
- If a competitor is not installed, record `NOT RUN`. Never estimate its result.

## Claim checklist

A result may be published only if it names:

- the model and quantization,
- the exact prompt/token count,
- backend and warmup state,
- context and cache state,
- run count,
- whether the value is measured or estimated.

Tiny-model numbers must not be presented as representative of 7B models.
