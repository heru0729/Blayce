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
| 16 Performance/Memory | PARTIAL | paged Vulkan KV, GPU accounting, memory diagnostics, VRAM budget cap; no process-wide reservation/long soak |
| 17 Cross-platform/compat | PARTIAL | Windows x64 only validated; no GPT-2/Qwen/Gemma; no Linux/ARM validation |
| 18 Security/QA | PARTIAL | build/tests/fuzz smoke/CI workflow; no ASAN/Valgrind; CI not run |
| 19 Hub UI/UX | PARTIAL | dark theme + sidebar + generation; no Markdown/component library/UI dialog automation |
| 20 Distributed | PARTIAL | local API server/node info; no P2P discovery/scheduler/execution |
| 21 Product integration | PARTIAL | dev Setup/SDK built and smoke-tested; installer includes server; docs updated |

## Test counts

| Build | Passed | Skipped |
|---|---:|---:|
| Windows Vulkan + Hub + Server | 193 | 0 |
| Windows CPU-only + Hub + Server | 178 | 12 |
| Hub core tests | 4 | 0 |

Actual gtest counts; CTest's "passed" summary counts skips as passed.

## Release criteria checklist

| Criterion | Status |
|---|---|
| No critical known bug | RC.3 top-p bug fixed in RC.4; development branch not fully audited |
| Major regression tests PASS | Yes on this machine |
| Exact test/skip counts reported | Yes in this report |
| Memory issues resolved | Partial - paged Vulkan KV + VRAM budget cap added; process-wide reservation/driver page release missing |
| Major leaks verified | No — no ASAN/Valgrind |
| Hub UI major functions work | Chat/settings/nav verified; import/delete dialogs not automated |
| CPU/Vulkan inference | Yes on AMD hardware |
| SDK usable | Yes (RC.4 SDK; new server not in SDK) |
| CLI usable | Yes |
| Installer/uninstaller | RC.4 verified; development installer not built |
| Security critical issues | API server hardened for local use; no audit/TLS |
| License accuracy | RC.4 license docs; `LICENSES.md` version text stale |
| Supported/unsupported environments documented | In progress |
| Known issues documented | Yes, across reports |
| Artifact SHA-256 recorded | RC.4 recorded; development artifacts not released |

## Development artifacts

```text
dist\NEXUS-1.1.0-dev-Setup.exe
SHA-256 43d007665747105715ade5079e8ad73ff1287638bbdec248e8be058db0de6ccb

dist\NEXUS-1.1.0-dev-SDK.zip
SHA-256 6f0a643c6d8efe2af1b0ba81268e5a37cd94f22cb2cdb3ecbb49059a418315fa
```

Also preserved under `release/dev/` with `SHA256SUMS-dev.txt`. The installer
contains `nexus-server.exe`; silent install/uninstall was verified. These are
development artifacts, not a release tag and not official 1.0.0.

## Supported declaration (current, conservative)

- Windows 11 x64.
- AMD Ryzen CPU with AVX2/FMA.
- AMD Vulkan GPU (RX 9060 XT tested).
- Llama architecture, SentencePiece BPE tokenizer, validated quantizations.
- Local API server on loopback; LAN only with explicit API key.

Everything else is unsupported/unvalidated.

## Next gates

1. Implement a process-wide GPU reservation manager and long-duration KV paging soak.
2. Add real multi-GPU execution only with hardware; keep planning labeled
   simulation until then.
3. Add GPT-2 BPE/Qwen/Gemma support with model-level validation.
4. Complete Hub UI (Markdown, components, accessible dialogs, import/delete UI).
5. Implement P2P discovery/authentication/scheduler before claiming distributed
   inference.
6. Run ASAN/UBSAN/Valgrind and coverage-guided fuzzing.
7. Run CI on a real runner and produce a development installer/SDK.
