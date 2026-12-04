# Phase 4 Research: KV Quantization, Speculative Decoding, and Architectures

Date: 2026-12-05

This is a design evaluation, not an implementation claim. None of the features
below is available in the current build.

## KV cache quantization

Current state:

- The paged KV cache stores K/V values in the runtime's floating-point cache
  format; paged allocation/reuse is implemented and measured.
- Full-GPU and hybrid prefix reuse use the existing KV rewind path.
- There is no Q8/Q4 KV storage, per-page scale, or quantized attention kernel.

Compatibility:

- CPU attention could dequantize a page before the dot product, but that adds a
  conversion step to every layer/token and may erase the memory-bandwidth gain.
- Vulkan would need shader changes, per-page scale storage, and careful handling
  of the paged cache and prefix rewind.
- Session JSON does not store KV data, so persistence is unaffected.

Expected effect:

- Q8 KV is roughly half the KV bytes; Q4 is roughly one quarter, before scales
  and alignment.
- Accuracy impact must be measured with greedy-token and perplexity-style
  checks, not assumed.
- The current 8 GB GPU can fit the tested Mistral context; the largest benefit
  would be for longer contexts or smaller VRAM.

Cost/risk:

- Medium-high implementation cost; new CPU/Vulkan kernels, page metadata,
  tests for quantize/dequantize, prefix-cache equality, and cancellation.
- Risk of subtle attention errors and slower decode.
- Decision: **defer** until a measured memory need justifies it. Do not display
  it as available.

## Speculative decoding

Current state:

- Generation is a single-model decode loop with sampling and cancellation.
- There is no draft model, token-tree verification, or multi-token acceptance
  path.

Compatibility:

- Requires a compatible draft model/tokenizer and a verification pass that
  accepts/rejects multiple tokens while keeping KV state consistent.
- The API would need to expose draft-model selection and report accepted-token
  statistics; the CLI/Hub would need a clear fallback when no draft model is
  available.
- Prefix cache and paged KV must handle rollback of rejected tokens.

Expected effect:

- Potential speedup depends on draft acceptance and the target/draft cost ratio;
  it cannot be claimed without measurement.
- Memory cost increases because two models are resident.

Cost/risk:

- High implementation and validation cost; high regression risk in sampling,
  KV state, and cancellation.
- Decision: **defer**; no speculative-decoding claim.

## Qwen2 / Qwen2.5

The local Qwen2.5-1.5B-Instruct Q4_K_M file is inspectable but its architecture
is reported as `qwen2` with transformer inference unavailable.

Differences from the implemented llama path include QKV bias handling, GQA
configuration, RoPE settings, tokenizer/vocabulary size, and architecture
metadata. The GGUF parser already reads the metadata, but a new graph/tokenizer
validation path and reference tests are required. Mistral/TinyLlama llama
results must not be presented as Qwen2 results.

Cost/risk: medium-high; no inference claim until a real-model output test
passes.

## Gemma 2

Gemma 2 adds sliding-window/global attention alternation, logit soft-capping,
and its own normalization/activation details. These change the attention mask,
sampling path, and numerical behavior. The existing llama graph cannot be
reused without an architecture-specific implementation.

Cost/risk: high; defer.

## Phi-3

Phi-3 is closer to a llama-style decoder but still needs its own RoPE scaling,
fused/partitioned projection layout, tokenizer behavior, and reference output
checks. Metadata inspection is not inference support.

Cost/risk: medium-high; defer.

## Regression and release impact

- Adding any of these features would require the full Windows/Linux CTest,
  ASAN/UBSAN, real Mistral regression, Hub E2E, and soak reruns.
- Phase 4 did not make release quality depend on these unimplemented features.
- The website and docs mark them Planned/Not implemented; no competitor or
  architecture performance is inferred.

## Decision

Keep the current llama-family CPU/full-GPU/hybrid path as the supported runtime
surface. Revisit KV quantization or speculative decoding only with a measured
memory/latency target, a reference implementation plan, and dedicated
correctness tests.
