# NEXUS Release Readiness Decision

Date: 2026-12-01
Reviewed candidate: NEXUS 1.0.0-rc.3 (commit `5d1195b`, tag `v1.0.0-rc.3`)
Decision: **Option 2 — fix the defects and create RC.4. RC.3 is not fixed as
the final candidate.**

## Why RC.3 is not accepted

1. **GPU top-p sampling correctness (High).** RC.3's GPU sampler collapses to
   one token when the extracted top-k probability mass never reaches `top_p`.
   A 2000-sample test with flat logits returned one token 100% of the time,
   while CPU probabilities were 0.1 for ten tokens. Fixed on `rc4-fixes` with a
   regression test.
2. **Hub version label (Medium).** Installed RC.3 Hub displays
   `NEXUS Hub 1.0.0 RC2`. Fixed on `rc4-fixes` to use `kVersionString`.
3. **Test-count documentation (Medium).** RC.3 reports "174/174, 0 skipped" and
   "172/172, 0 skipped"; actual gtest results are 170/170 (Vulkan) and
   168 run / 157 passed / 11 skipped (CPU-only). Corrected in RC.4 documents.
4. **Unicode CLI path (Medium, open).** A model path containing `ü` fails with
   `io_error`. This remains an open limitation in RC.4; it is documented, not
   silently claimed fixed.

## RC.4 fix scope

Branch: `rc4-fixes` (branched from `5d1195b`; RC.3 tag and commit are untouched)

- `engine/shaders/sampling.comp`: keep all ranked entries when cumulative top-k
  mass is below `top_p`, matching the CPU sampler.
- `engine/src/vulkan/shaders_spv.h` / `sampling.spv`: regenerated.
- `tests/test_gpu_sampling.cpp`: regression test for the top-p case.
- `hub/src/main.cpp`: window and first-run titles derive from the runtime
  version; no hardcoded RC2.
- `hub/src/download_manager.cpp`: user agent updated from 0.5 to 1.0.0.
- Version bumped to `1.0.0-rc.4` in Runtime, CLI, installer, and scripts.
- RC.4 verification reports added.

## RC.4 verification status

| Item | Result |
|---|---|
| Vulkan clean build | PASS |
| CPU-only clean build | PASS |
| Vulkan gtest | 171 run / 171 passed / 0 skipped |
| CPU-only gtest | 168 run / 157 passed / 11 expected Vulkan skips |
| GPU top-p distribution | PASS after fix (max deviation 2.7e-06 to 1.56e-05) |
| Greedy CPU/Vulkan parity | PASS |
| Batched prefill 5/32/338/1024 | PASS, sequential parity |
| Flash vs legacy logits | PASS, max abs <= 1.05e-05 |
| Paged CPU KV allocation/reuse | PASS |
| Installer/SDK | PASS (see RC.4 artifacts below) |
| Hub title | PASS (`NEXUS Hub 1.0.0-rc.4`) |

RC.4 artifacts (built from `rc4-fixes`):

```text
NEXUS-1.0.0-rc.4-Setup.exe
SHA-256 d05025ddee63dba0af739d4fe4af928942675c88a1095e8dca984afcbc92cfa8

NEXUS-1.0.0-rc.4-SDK.zip
SHA-256 92afeb281efab975870fd7dc72903af072cf137d0fb3dbb3728f30d670a36214
```

They are stored under `release/rc4/` with `SHA256SUMS.txt`.

## Is official 1.0.0 ready?

**No.** RC.4 is the best tested candidate, but official 1.0.0 should remain
withheld until:

1. NVIDIA, Intel, ARM64, and multi-GPU support are either implemented and
   validated on real hardware or explicitly excluded from the 1.0.0 support
   declaration.
2. ASAN/UBSAN or Valgrind-equivalent memory checking is run, plus
   coverage-guided GGUF fuzzing.
3. Unicode CLI paths are fixed or formally excluded.
4. Hub UI import/delete dialogs are automated and verified.
5. Vulkan KV paging is implemented or the flat-KV limitation is accepted in the
   support matrix.
6. A clean Windows VM install/upgrade test and long-duration thermal soak are
   performed.

## Recommended release action

- Preserve RC.2 and RC.3 artifacts and tags.
- Publish RC.4 only after its installer/SDK are rebuilt from the fixed branch,
  installed, and verified.
- Keep the public support declaration limited to AMD Ryzen CPU / AMD Vulkan GPU
  until cross-vendor validation exists.
