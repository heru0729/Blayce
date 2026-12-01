# Phase 12 Report — Large Models and Cross-Vendor Validation

Date: 2026-12-01
Status: PARTIAL. 7B validated on AMD Vulkan/CPU; NVIDIA/Intel/ARM hardware was
not available.

## 1. Validated hardware

| Component | Present | Validated |
|---|---|---|
| AMD Ryzen 7 5700X (x86-64, AVX2/FMA) | yes | yes |
| AMD Radeon RX 9060 XT (Vulkan 1.4.359) | yes | yes |
| NVIDIA GPU | no | no |
| Intel GPU | no | no |
| ARM64 CPU | no | no |
| Multiple Vulkan GPUs | no | no |

There is no CUDA toolkit, HIP/ROCm toolkit, Intel oneAPI/Level Zero toolchain, or
NVIDIA/Intel device on this machine. No cross-vendor inference result is claimed.

## 2. Real model validation

### TinyLlama-1.1B (Apache-2.0)

Previously validated. Phase 11 adds direct Vulkan Q4_0/Q5_0/Q4_K_M/Q5_K_M/Q6_K
generation; all matched the reference 20-token completion.

### Mistral-7B-Instruct-v0.3 Q4_K_M (Apache-2.0)

Source: `bartowski/Mistral-7B-Instruct-v0.3-GGUF`, 4.37 GB Q4_K_M.

- GGUF: llama architecture, SentencePiece tokenizer, 32 layers, 4096 hidden,
  32768 context, 291 tensors.
- Full GPU, context 4096: 32/32 layers, 4.00 GiB quantized weights,
  1.00 GiB GPU KV.
- Raw completion (`Once upon a time`, 32 tokens, greedy) matched llama.cpp
  exactly:
  `, there was a young man named Jack. Jack was a hardworking and ambitious individual who dreamed of making a name for himself in the world of business.`
- Chat completion with a system prompt matched llama.cpp `/v1/chat/completions`
  exactly for 20 tokens using the Mistral template.
- 256-token generation completed at context 4096.
- CPU context 8192 and 16384 loaded and generated successfully; GPU context is
  limited to 4096 by the attention shared-memory kernel.

## 3. Measured performance

Mistral-7B Q4_K_M, context 4096, prompt 38, 64 generated tokens, greedy,
threads 8, one measured run:

| Backend | Load ms | TTFT ms | Prompt tok/s | Generation tok/s | Weights | KV | Peak working set |
|---|---|---|---|---|---|---|---|
| CPU AVX2 | 143 | 10758 | 3.53 | 3.59 | 4.07 GiB | 1.00 GiB | 5.02 GiB |
| Vulkan full GPU | 2373 | 1575 | 24.13 | 24.37 | 4.00 GiB | 1.00 GiB | 5.24 GiB |

GPU is about 6.8x the CPU generation rate. These are single-run measurements
and are not universal 7B performance claims.

## 4. Model sizes and gaps

- 1B: validated (TinyLlama).
- 7B: validated (Mistral 7B).
- 3B/8B: not downloaded/validated in this environment.
- 14B+: no 14B Q4 model was validated; 8 GB VRAM would require hybrid/CPU and
  likely a much larger memory budget.
- Qwen2.5-1.5B (Apache-2.0) was downloaded for tokenizer work, but `qwen2`
  architecture inference (biases/QKV bias) is not implemented and is not
  claimed.

## 5. Result

Phase 12 is **partial**: 7B CPU/GPU and long-context CPU are real and measured.
NVIDIA, Intel, ARM, 3B/8B/14B and multi-GPU validation remain uncompleted.
