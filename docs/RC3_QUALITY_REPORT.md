# RC.3 Independent Quality Report

Date: 2026-12-01
Verifier: independent verification run on branch `rc3-verification`
Target: NEXUS 1.0.0-rc.3, commit `5d1195b`, tag `v1.0.0-rc.3`
Hardware: AMD Ryzen 7 5700X; AMD Radeon RX 9060 XT (Vulkan 1.4.359)

## Scope

This review verified the shipped RC.3 source, installer, SDK, Phase 14 features,
error handling, security-relevant behavior, and product workflows. RC.2 and RC.3
artifacts were not modified. The RC.3 tag and commit were preserved.

## Result summary

| Area | Result |
|---|---|
| Clean Vulkan/CPU builds | PASS |
| Full regression tests | PASS (actual counts differ from shipped report) |
| Batched prefill 5/32/338/1024 | PASS, sequential parity on CPU/Vulkan |
| Flash Attention numeric parity | PASS (max abs logit error <= 1.05e-05) |
| Flash fallback | PASS (legacy 8192 rejected, Flash 8192 works) |
| Paged CPU KV | PASS (allocation/reuse/exception tests, long-run memory) |
| GPU KV paging | NOT IMPLEMENTED (flat Vulkan KV; not claimed) |
| GPU sampling | **FAIL in RC.3** for top-p when top-k mass < top_p |
| Transfer optimization | PASS, counters verify 512 B vs 7.81 MiB |
| Installer/SDK | PASS |
| Hub generation/settings/restart | PASS |
| Hub version label | FAIL (shows RC2); fixed on `rc4-fixes` |
| Unicode CLI model path | FAIL (ANSI argv); open limitation |
| ASAN/Valgrind | NOT AVAILABLE in this environment |

## Findings

### F-01 (High) GPU top-p sampling collapses to one token

**Affected:** RC.3 `engine/shaders/sampling.comp`, GPU sampling path.

When the top-k cumulative probability is below `top_p`, the shader's survivor
count stayed zero and was forced to one. The CPU keeps all ranked entries in
this case. With flat logits (top_k=10, top_p=0.9), 2000 stratified targets all
returned the first token; CPU probabilities were 0.1 for each of ten tokens.

**Evidence:** `sampling-dist.txt` (RC.3) vs `sampling-dist-final.txt` (fixed).

**Fix:** `rc4-fixes` defaults survivors to all ranked entries when cumulative
mass never reaches `top_p`, and adds
`GpuSamplingTest.TopPKeepsAllWhenTopKMassIsBelowThreshold`. After the fix the
maximum empirical probability deviation is 2.70e-06 / 1.56e-05 / 6.20e-06 for
the tested cases, with zero support mismatch.

**Impact:** RC.3 stochastic GPU sampling can silently become greedy for flat
distributions; greedy decoding itself was correct. RC.3 is not suitable as the
final candidate.

### F-02 (Medium) Hub displays RC2

The Hub window title and first-run dialog were hardcoded `NEXUS Hub 1.0.0 RC2`.
Observed on the installed RC.3 Hub and the source build. Fixed on `rc4-fixes`
to derive the title from `runtime::kVersionString`.

### F-03 (Medium) Shipped test counts are inaccurate

RC.3's report claims `174/174` and `172/172` with 0 skipped. CTest counts skipped
tests as passed. Actual gtest results:

- Vulkan: 170 tests run, 170 passed, 0 skipped.
- CPU-only: 168 tests run, 157 passed, 11 skipped (Vulkan/GPU tests).

The corrected counts and skip lists are in `docs/RC3_TEST_RESULTS.md`; RC.4
reporting uses actual gtest counts.

### F-04 (Medium) Unicode CLI paths fail

A model at `C:\Temp\NEXUS path ünicode2\model file.gguf` is rejected by the
installed RC.3 CLI with `io_error` (path not found). ASCII paths with spaces
work. Cause: Windows `main(int, char**)` receives ANSI arguments, and the CLI
passes narrow strings to `std::filesystem::path`/GGUF open. This remains an open
limitation in RC.4; it is documented rather than silently claimed as fixed.

### F-05 (Low) Documentation/license staleness

`docs/LICENSES.md` still identifies the Runtime as 0.5.0, and the Hub download
user agent was `NEXUS Hub/0.5`. The user agent is corrected in RC.4; the license
document should be updated with the next release. This does not affect runtime
behavior.

## Correctness evidence

- Exact prompts of 5, 32, 338, and 1024 tokens produced identical greedy token
  sequences with sequential and 32-token batched prefill on CPU and Vulkan.
- Flash vs legacy attention final-logit max abs error: 1.05e-05 (6 tokens),
  6.68e-06 (339 tokens), 7.63e-06 (1025 tokens); argmax identical.
- Mistral 8192 context works with Flash; legacy kernel correctly rejects it.
- Paged KV: 9 pages allocated and reused across three 128-token generations;
  resident bytes stable at 6,488,064; invalid writes/lengths leak no memory.
- GPU sampling: greedy exact; after fix, top-p distribution parity with CPU on
  identical logits. CPU/Vulkan stochastic streams differ because backend logits
  differ (max abs 1.34e-05 TinyLlama, 1.43e-05 Mistral), not because of RNG.
- Full-GPU transfer: GPU sampling downloads 512 B per 64-token run; CPU sampling
  fallback downloads 7.81 MiB.
- VRAM exhaustion: automatic CPU fallback, explicit Vulkan clean error, forced
  hybrid works.
- Malformed GGUF corpus (38 files): no crashes; invalid files rejected.
- Downloader: non-HTTP schemes rejected, SHA mismatch removes partial file,
  404 reported.

## Verdict

**RC.3 is not accepted as the final candidate (option 2: fix and create RC.4).**

RC.4 branch `rc4-fixes` contains the GPU top-p fix, Hub title fix, corrected
documentation, and a regression test. RC.4 passed 171/171 Vulkan gtest tests and
157/168 CPU-only tests (11 expected Vulkan skips). RC.4 artifacts:

```text
d05025ddee63dba0af739d4fe4af928942675c88a1095e8dca984afcbc92cfa8  Setup
92afeb281efab975870fd7dc72903af072cf137d0fb3dbb3728f30d670a36214  SDK
```

Official 1.0.0 remains withheld: NVIDIA/Intel/ARM/Multi-GPU are unvalidated,
ASAN/Valgrind are unavailable, Vulkan KV is not paged, Hub UI import/delete
dialogs were not automated, and Unicode CLI paths fail.
