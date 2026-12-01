# Release Readiness Report (Post-RC.4 Development)

Date: 2026-12-02
Baseline: NEXUS 1.0.0-rc.4, commit `7774b3f`, tag `v1.0.0-rc.4`
Development branch: `development` (version `1.1.0-dev`)
RC.4 artifacts: **unchanged** (`release/rc4/`, SHA-256 previously recorded)

## Decision

**Not ready for official 1.0.0.** The development branch contains a foundation
for Phases 15–21, but several required areas are explicitly partial or not
implemented. No new release tag was created for this branch.

## Phase status

| Phase | Status | Evidence / gap |
|---|---|---|
| 15 Multi-GPU | PARTIAL | detection + planning + 10 unit tests; no multi-device execution; one GPU |
| 16 Performance/Memory | PARTIAL | paged/trimmed Vulkan KV, accounting, process-wide GPU reservation, VRAM/RAM budgets; no multi-hour soak |
| 17 Cross-platform/compat | PARTIAL | Windows x64 only validated; no GPT-2/Qwen/Gemma; no Linux/ARM validation |
| 18 Security/QA | PARTIAL | build/tests/fuzz smoke/CI workflow; no ASAN/Valgrind; CI not run |
| 19 Hub UI/UX | PARTIAL | dark theme + sidebar + generation + copy/regenerate; no Markdown/component library/UI dialog automation |
| 20 Distributed | PARTIAL | local API server + SSE streaming/node info; no P2P discovery/scheduler/execution |
| 21 Product integration | PARTIAL | dev Setup/SDK built and smoke-tested; installer includes server; docs updated |

## Test counts

| Build | Passed | Skipped |
|---|---:|---:|
| Windows Vulkan + Hub + Server | 188 | 12 |
| Windows CPU-only + Hub + Server | 172 | 25 |
| Hub core tests (TinyLlama env) | 4 | 0 |

Actual gtest counts; CTest's "passed" summary counts skips as passed. The full
runs left `NEXUS_TEST_MODEL` unset because the reference fixtures are pinned to
a Mistral v0.2 checkpoint; only v0.3 is available locally. The five API/server
tests and the GGUF fuzz smoke were run separately with TinyLlama Q4_K_M and
passed. See `docs/MEMORY_OPTIMIZATION_REPORT.md` for Mistral measurements.

## Release criteria checklist

| Criterion | Status |
|---|---|
| No critical known bug | RC.3 top-p bug fixed in RC.4; development branch not fully audited |
| Major regression tests PASS | Yes on this machine |
| Exact test/skip counts reported | Yes in this report |
| Memory issues resolved | Partial - paged/trimmed Vulkan KV, process-wide in-process reservation, VRAM/RAM budgets; cross-process GPU use and multi-hour soak missing |
| Major leaks verified | No — no ASAN/Valgrind |
| Hub UI major functions work | Chat/settings/nav verified; import/delete dialogs not automated |
| CPU/Vulkan inference | Yes on AMD hardware |
| SDK usable | Yes (RC.4 SDK unchanged; dev SDK in `release/dev/`) |
| CLI usable | Yes |
| Installer/uninstaller | RC.4 verified; `NEXUS-1.1.0-dev` installer built and smoke-tested |
| Security critical issues | API server hardened for local use; no audit/TLS |
| License accuracy | RC.4 license docs; `LICENSES.md` version text stale |
| Supported/unsupported environments documented | In progress |
| Known issues documented | Yes, across reports |
| Artifact SHA-256 recorded | Yes for RC.4 and `release/dev/` |

## Development artifacts

Development artifacts are stored under `release/dev/`; SHA-256 values are
recorded in `release/dev/SHA256SUMS-dev.txt`:

- `NEXUS-1.1.0-dev-Setup.exe`:
  `6bbcb7de6433c0496e46df337606e832a644588ef87fc275973382a4fd7290cc`
- `NEXUS-1.1.0-dev-SDK.zip`:
  `190d4aaef20df26256f616118617224536c1d9c34d1ce5e9b376ca719339c7f3`

The installer contains `nexus-server.exe`; silent install, offline
verification, and uninstall were re-run with these artifacts. They are
development artifacts, not a release tag and not official 1.0.0.

## Supported declaration (current, conservative)

- Windows 11 x64.
- AMD Ryzen CPU with AVX2/FMA.
- AMD Vulkan GPU (RX 9060 XT tested).
- Llama architecture, SentencePiece BPE tokenizer, validated quantizations.
- Local API server on loopback; LAN only with explicit API key.

Everything else is unsupported/unvalidated.

## Next gates

1. Run a long-duration KV paging soak and add cross-process GPU budget telemetry.
2. Add real multi-GPU execution only with hardware; keep planning labeled
   simulation until then.
3. Add GPT-2 BPE/Qwen/Gemma support with model-level validation.
4. Complete Hub UI (Markdown, components, accessible dialogs, import/delete UI).
5. Implement P2P discovery/authentication/scheduler before claiming distributed
   inference.
6. Run ASAN/UBSAN/Valgrind and coverage-guided fuzzing.
7. Run CI on a real runner; the development installer/SDK are built but not
   release-signed.
