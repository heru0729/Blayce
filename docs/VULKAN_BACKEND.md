# Vulkan Backend

NEXUS 0.5.0 adds an optional Vulkan compute backend. The CPU backend remains
the default fallback and is fully functional without Vulkan.

## Build requirements

- Khronos Vulkan-Headers (vendored under `third_party/vulkan-headers`).
- volk (vendored under `third_party/volk`, MIT).
- A C compiler (volk is C) and a Vulkan 1.0-capable driver at runtime.
- The Vulkan SDK/import library is **not** required. `vulkan-1.dll` is loaded at
  runtime.

CMake options:

```cmake
-DNEXUS_ENABLE_VULKAN=ON   # default; uses vendored headers + volk
-DNEXUS_ENABLE_VULKAN=OFF  # CPU-only runtime; Vulkan tests skip
```

If headers or volk are missing, the build automatically uses the stub
implementation.

## Shader regeneration

Shaders live in `engine/shaders/*.comp`. Precompiled SPIR-V and the embedded C++
arrays are committed, so a Vulkan SDK / `glslc` is not needed for normal builds.

To regenerate after editing a shader, run `engine/shaders/build_shaders.ps1`
with `glslc` on `PATH`. The script compiles for Vulkan 1.0 and rewrites
`engine/src/vulkan/shaders_spv.h`.

## Device discovery

`nexus/runtime/vulkan.h` exposes:

- `enumerate_vulkan_devices()`
- `query_preferred_vulkan_device()`
- `vulkan_loader_available()`

Enumeration selects a physical device with a compute queue, preferring discrete
GPUs and AMD devices, then device-local memory. Reported fields include device
name, API version, driver/vendor string, device-local bytes, and compute-queue
availability. No benchmark estimates are used.

`nexus gpu info` prints the runtime view. `nexus hardware` also shows the
preferred GPU.

## Compute infrastructure

`nexus/runtime/vulkan_compute.h` is a small synchronous compute context used by
self-tests and tools. It owns an instance/device/queue, a command buffer, fence,
descriptor pool, pipelines and buffers.

`nexus gpu selftest` runs a real matrix multiply and compares it to a CPU
reference. `nexus gpu benchmark --size N --runs N` measures the reference
shader with GPU timestamps and reports GFLOP/s. It is explicitly not a GPU
transformer benchmark.

The transformer path lives in `engine/src/transformer/gpu_llama.cpp` and uses
device-local buffers with host-visible staging copies. Its pipelines are:

- GEMV (M=1 projections)
- RMSNorm
- RoPE
- GQA causal attention
- residual add
- SiLU-gated multiply

The matmul shader in `engine/shaders/matmul.comp` is used by the standalone
self-test/benchmark, not by the token path.

## Full GPU and hybrid modes

`EngineOptions`:

```cpp
EngineOptions options;
options.backend = BackendPreference::automatic; // or cpu / vulkan
options.gpu_layers = 0; // 0 = automatic; N = force hybrid split
```

Automatic selection:

1. Query the preferred Vulkan device.
2. Estimate F32 weight bytes, KV cache bytes and output-head bytes.
3. Reserve 512 MiB or 10% of device-local VRAM.
4. Use full GPU if everything fits, otherwise the largest hybrid split that
   fits, otherwise CPU.

Full GPU runs all layers, attention, KV cache and the output head on the GPU.
Hybrid runs layers `[0, gpu_layers)` on the GPU and the remainder on the CPU.
Logits are always sampled on the CPU.

`EngineInfo` reports `gpu_name`, `gpu_layers`, `gpu_weight_bytes`,
`gpu_kv_cache_bytes`, `gpu_allocated_bytes`, and a backend name that clearly
distinguishes CPU, full GPU and hybrid.

## Weight storage

GPU weights are F32. Quantized GGUF tensors are expanded one tensor at a time
during upload. This makes the GPU path work with Q4_0/Q5_0/Q8_0 and
Q4_K/Q5_K/Q6_K models without GPU quantized kernels, at the cost of roughly 4
bytes per parameter in VRAM.

Weights are transposed during upload so adjacent GEMV lanes read contiguous
columns. The CPU copy remains quantized (mmap-backed) and is not modified.

## Synchronization

Each token records all layer dispatches into one primary command buffer.
Barriers order transfer -> compute, compute -> compute, compute -> transfer and
transfer -> host. The CPU submits once and waits on a fence. Logits and the
hybrid hidden state are copied through a host-visible staging buffer.

## Supported GPU graph

- Llama architecture, bias-free graphs.
- F32 or direct-compute quantized weights (quantized storage stays packed).
- Context length up to 32768 (8192 validated; attention shared-memory dependent).
- `head_dim <= 128`.
- Batched prefill for full-GPU placement and single-token decoding.
- CPU tokenizer; GPU sampling when the output head is on GPU, CPU fallback
  otherwise.

Unsupported models fall back to CPU under `automatic`; `vulkan` reports an
explicit error.

## Troubleshooting

- `GPU: unavailable` means `vulkan-1.dll` or a compute-capable physical device
  was not found. Install a GPU driver; the CPU backend still works.
- `Vulkan is available but the VRAM budget cannot hold one layer` means the
  model is too large even for a one-layer hybrid split. Use a smaller/quantized
  model or raise `--vram-budget-mib`.
- A model with `head_dim > 128` or context > 32768 is rejected by the GPU path.
- `gpu selftest` fails if the reference shader cannot be created; check the
  driver and that the embedded SPIR-V matches the compiled shader sources.

## Honest limits

The backend does not claim GPU quantized execution, batched prefill, GPU
sampling, multi-GPU, or peak GEMM throughput. It is a working full-GPU/hybrid
Llama path with measured behavior, not a llama.cpp GPU replacement.
