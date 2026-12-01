# RC.3 Independent Test Results

Date: 2026-12-01
Verification branch: `rc3-verification` (RC.3 commit `5d1195b` preserved)
Hardware: AMD Ryzen 7 5700X, 8C/16T, AVX2/FMA; AMD Radeon RX 9060 XT
(Vulkan 1.4.359, driver 2.0.416, 7.95 GiB VRAM).
Toolchain: GCC 15.2.0, CMake 4.3, Ninja, Windows 11 x64.

All values below are measurements from this verification session. No estimated
values are used.

## RC.3 artifacts (unchanged)

```text
NEXUS-1.0.0-rc.3-Setup.exe
SHA-256 60fb8e06a646b70aa0b910499e6c03eff15afca7321bb07332419b2a380e090f

NEXUS-1.0.0-rc.3-SDK.zip
SHA-256 f1c8b5af69871aca76193c4f13a2a2872f8b08f95263a0bca1801ff910307619
```

Both were re-hashed and match `release/rc3/SHA256SUMS.txt`. RC.2 remains
unchanged:

```text
3a1f49ac7c119c785f567d65dc9f680b047472bdaef46ff7bfeea220c8938df3  Setup
c5a4416303f1f0d103d52c492040aa5989bd15bbce34e8e83eb40fa8e3fa7ba8  SDK
```

## Clean builds

| Build | Configuration | Result |
|---|---|---|
| Vulkan | `-DNEXUS_ENABLE_VULKAN=ON -DCMAKE_BUILD_TYPE=Release` | success |
| CPU-only | `-DNEXUS_ENABLE_VULKAN=OFF -DCMAKE_BUILD_TYPE=Release` | success |

`nexus --version` reports `1.0.0-rc.3` for both.

## Test counts (actual gtest results)

RC.3 CTest reports "174/174 passed" and "172/172 passed", but CTest counts skipped
tests as passed. The actual gtest counts are:

| Build | Tests run | Passed | Skipped |
|---|---:|---:|---:|
| Vulkan | 170 | 170 | 0 |
| CPU-only | 168 | 157 | 11 |

The 11 CPU-only skips are Vulkan/GPU tests that require a Vulkan device
(`VulkanTest`, `VulkanComputeTest`, `TinyLlamaGpuTest`). RC.3's shipped report
incorrectly described these as "174/174, 0 skipped" and "172/172, 0 skipped".
This is a documentation defect; it is corrected in RC.4.

## Phase 14 verification

### A. Batched prefill

Exact prompts were constructed with the shipped RC.3 SDK tokenizer and verified
to encode to exactly 5, 32, 338, and 1024 tokens (`--no-bos`,
`prompt_tokens` confirmed by Engine).

Sequential (`prefill-batch 0`) vs batched (`prefill-batch 32`) greedy output
matched token-for-token for every length on CPU and Vulkan.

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

Outputs were identical for all rows. The 1024-token Vulkan result used context
2048 and completed without fallback.

### B. Flash Attention

A separate instrumented build (not shipped) exposed
`NEXUS_DISABLE_FLASH_ATTENTION=1` so the legacy and Flash kernels could be
compared on the same logits. This build was removed after measurement; RC.3
artifacts were not modified.

| Prompt tokens | Context | max abs logit error | mean abs error | argmax match |
|---:|---:|---:|---:|---|
| 6 | 512 | 1.05e-05 | 1.67e-06 | yes |
| 339 | 2048 | 6.68e-06 | 1.20e-06 | yes |
| 1025 | 2048 | 7.63e-06 | 1.50e-06 | yes |

Fallback behavior:

- Mistral 7B, context 4096, Flash off: works and produces the same greedy text
  as Flash on.
- Mistral 7B, context 8192, Flash off: Vulkan initialization fails with
  `GPU shared memory is too small for the attention kernel`.
- Mistral 7B, context 8192, Flash on: full GPU works
  (2.00 GiB GPU KV, ~20 tok/s decode).
- Flash on/off logits for Mistral 4096: max abs 5.72e-06, argmax identical.

### C. Paged KV cache

Unit tests (`KVCacheTest`, `AttentionTest.PagedCacheMatchesAcrossPageSizes`,
`EngineTest.PagedKvCacheMatchesAndReusesPages`) passed.

Independent long-run measurements:

| Workload | Peak working set | Resident KV | Capacity |
|---|---:|---:|---:|
| TinyLlama CPU, 1024 tok, context 2048 | 670.15 MiB | 44.69 MiB | 88.00 MiB |
| TinyLlama Vulkan, 1024 tok, context 2048 | 762.44 MiB | 88.00 MiB | 88.00 MiB |
| Mistral CPU, 256 tok, context 4096 | 4.09 GiB | 68.00 MiB | 1.00 GiB |
| Mistral Vulkan, 256 tok, context 4096 | 4.24 GiB | 1.00 GiB | 1.00 GiB |

- TinyLlama CPU 128-token generation repeated three times on one Engine:
  9 pages allocated, 0 reuses on run 1, 9 reuses on run 2, 18 on run 3;
  resident bytes stayed at 6,488,064 and outputs were identical.
- Internal fragmentation at 128 generated tokens + 5 prompt tokens: 12 slots.
- `ExceptionsDoNotLeakPages` passes; invalid writes/lengths do not leak and
  destruction returns all live bytes to the pool.
- CPU KV is paged. Vulkan KV is flat and fully preallocated; GPU KV paging is
  **not implemented** and is not claimed.

### D. GPU sampling

CPU sampler parity on identical logits (`GpuSamplingTest`) passed for greedy,
temperature, top-k, and top-p cases.

**Finding: RC.3 GPU top-p is incorrect when the extracted top-k probability
mass does not reach `top_p`.** The shader defaulted the survivor count to one
instead of keeping all ranked entries. A 2000-target stratified test with flat
logits (32-token test model, top_k=10, top_p=0.9) returned the first token for
100% of samples; CPU probabilities were 0.1 for each of ten tokens.

The bug is fixed on branch `rc4-fixes`:

- `sampling.comp`: default survivor count is now all ranked entries when the
  cumulative mass never reaches `top_p`.
- Regression test `GpuSamplingTest.TopPKeepsAllWhenTopKMassIsBelowThreshold`.
- After the fix, empirical frequencies match CPU probabilities:

| Case | Max abs probability deviation | Support mismatch |
|---|---:|---:|
| temp 1.0, top_k 10, top_p 0.9 | 2.70e-06 | 0 |
| temp 0.7, top_k 40, top_p 0.95 | 1.56e-05 | 0 |
| temp 1.2, top_k 20, top_p 1.0 | 6.20e-06 | 0 |

Greedy GPU matching returned the CPU argmax. GPU stochastic generation remains
deterministic for a fixed seed. CPU and Vulkan stochastic streams are not
bit-identical because CPU/GPU quantized logits differ (max abs logit difference
1.34e-05 TinyLlama, 1.43e-05 Mistral on the first token; over many tokens the
difference can flip a near-tie).

Fallback conditions observed via transfer counters:

| Parameter case | Sampling path | GPU→host traffic |
|---|---|---:|
| Greedy, repetition disabled | GPU | 256 B |
| temp 0.8, top_k 40, top_p 0.95 | GPU | 256 B |
| temp 0.8, top_k 128, top_p 1.0 | GPU | 256 B |
| temp 0.8, top_k 129, top_p 1.0 | CPU fallback | 3.91 MiB |
| temp 0.8, top_k 0, top_p 1.0 | CPU fallback | 3.91 MiB |
| repetition penalty 1.1 | CPU fallback | 3.91 MiB |

### E. Transfer optimization

Full-GPU decode uses one embedding upload, all layers, and the output head with
no hidden-state download/upload. GPU sampling reads back only the 8-byte result.
Measured TinyLlama 64-token generation:

| Sampling path | Host→GPU | GPU→host | Generation |
|---|---:|---:|---:|
| GPU sampling | 544 KiB | 512 B | 128.6 tok/s |
| CPU sampling fallback | 544 KiB | 7.81 MiB | 114.5 tok/s |

Hybrid execution still transfers the hidden state per token because CPU layers
consume it; this is required, not redundant. No weight/KV relocation occurs
during generation. Transfers are synchronous (one queue, fence wait); no
asynchronous overlap is claimed.

## Stability and abnormal behavior

- TinyLlama Vulkan 1024 tokens: completed, 90.78 tok/s, 762 MiB peak.
- Mistral Vulkan 256 tokens: completed, 20.21 tok/s, 4.24 GiB peak.
- TinyLlama CPU 1024 tokens: completed, 12.36 tok/s, 670 MiB peak.
- Mistral CPU 256 tokens: completed, 3.26 tok/s, 4.09 GiB peak.
- VRAM shortage: Mistral context 16384 with `--backend automatic` falls back to
  CPU (exit 0); explicit Vulkan fails cleanly with `VK_ERROR_OUT_OF_DEVICE_MEMORY`
  (exit 1); forced 8-layer hybrid succeeds.
- Vulkan unavailable (invalid ICD environment): `gpu info` reports unavailable
  and CPU fallback active; automatic generation uses CPU; explicit Vulkan fails
  with `backend_unavailable`.
- Invalid GGUF: 38 truncated/random/mutated files; 19 rejected by
  `models info`/`verify`, 19 harmless metadata mutations accepted; no crash
  (no access-violation exit codes).
- Invalid context: context 1, 999999, and negative values fail with errors.
- Invalid sampling: negative temperature, negative top-k, top-p 0/1.1,
  zero repetition penalty, zero max tokens all fail with `invalid_argument`.
- 404/invalid download URL and SHA mismatch return explicit messages; SHA
  mismatch removes the partial file.

## Product verification

- RC.4 installer installed to an empty directory; CLI reports
  `1.0.0-rc.4`; uninstall exits 0 and removes the install directory.
- RC.4 installed Hub reports `NEXUS Hub 1.0.0-rc.4`, loaded TinyLlama Q4_K_M
  full GPU, and generated 4 tokens through the Chat UI
  (`finish: max_tokens | prompt: 5 | generated: 4`).
- RC.3 installed Hub also loaded the model and generated 8 tokens four times;
  its title showed the RC2 defect.
- User data outside the install directory remains after uninstall.
- Hub settings save/restart restored `threads=6`, `context=512` in both Chat
  and Settings controls.
- Hub model store core tests (import, scan, delete) pass with a real model.
  Hub UI file-dialog import and confirmation-dialog delete were not automated;
  this is recorded as an unverified UI path.
- SDK: extracted RC.3 and RC.4 SDKs; compiled a standalone tool against
  `include/` + `libnexus_runtime.a` + `libnexus_volk.a -lpsapi`; compiled all
  public headers together; both linked and ran.
- Unicode path test: a model path containing `ü` fails at the CLI (`io_error`,
  path not found) because Windows `main(int,char**)` receives ANSI arguments.
  ASCII paths with spaces work. This is an open limitation.

## Verdict

RC.3 has a real GPU sampling correctness bug plus a Hub version-label defect and
inaccurate test-count documentation. RC.3 is **not** fixed as the final
candidate. RC.4 was built with the sampling fix, Hub title fix, corrected
counts, and a regression test.

RC.4 artifacts:

```text
NEXUS-1.0.0-rc.4-Setup.exe
SHA-256 d05025ddee63dba0af739d4fe4af928942675c88a1095e8dca984afcbc92cfa8

NEXUS-1.0.0-rc.4-SDK.zip
SHA-256 92afeb281efab975870fd7dc72903af072cf137d0fb3dbb3728f30d670a36214
```

They are preserved under `release/rc4/` with `SHA256SUMS.txt`.
