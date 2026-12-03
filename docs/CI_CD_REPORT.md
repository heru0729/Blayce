# CI/CD Report (Phase 18)

Date: 2026-12-03

## Added

- `.github/workflows/ci.yml` with:
  - Windows MSYS2 CPU-only build, server, gtest, and CLI TUI unit tests.
  - Windows MSYS2 Vulkan build, server, and gtest (GPU tests may skip without a device).
  - Windows MSYS2 Clang64 ASAN/UBSAN build, runtime, Hub core/UI, and CLI TUI tests.
  - Ubuntu CPU-only build, gtest, and CLI TUI unit tests.
  - Ubuntu Clang ASAN/UBSAN build and gtest + CLI TUI tests (with `allocator_may_return_null`).
  - Linux Clang libFuzzer smoke jobs for JSON and GGUF.
  - `pipefail` so a failing gtest cannot be hidden by `tee`.
  - gtest/fuzz logs and XML output uploaded as artifacts.
  - Hub core and Hub UI automation steps on the Windows CPU job.
  - NSIS installer build, SDK build (`scripts/build-sdk.ps1`), SDK link check,
    and installer/SDK artifact upload on the Windows Vulkan job (the release
    package flavor).
  - `concurrency`, read-only permissions, and per-job timeouts.
- Local build/test procedure remains `cmake -G Ninja`, `cmake --build`, direct
  gtest execution.
- `GgufFuzzSmokeTest` runs in the normal suite when a test model is available.
- HubUiTest is registered in CTest for the Windows Hub build.
- The workflow passes `actionlint` 1.7.12, PyYAML parsing, and
  `scripts/verify_workflow.py` (job graph, triggers, permissions, concurrency,
  timeouts, sanitizer steps, and artifact wiring).
- `act -l` (nektos/act 0.2.98) lists all six jobs and their triggers. `act -n`
  cannot run because this Windows host has no Docker engine/Desktop; the WSL
  Docker daemon is not exposed to the Windows `act` binary.
- The workflow has no matrix and no `needs` edges; all six jobs are independent
  and start at stage 0. Each job has a timeout. Artifact uploads use
  `if: always()` and `if-no-files-found: warn`.
- CLI TUI unit tests run in the Windows CPU and Windows ASAN jobs and the
  Linux CPU/ASAN jobs; artifacts include `cli-tui*.txt/xml`.
- CI-equivalent Windows CPU and Vulkan builds were run locally from the same
  commands; no GitHub-hosted runner execution is claimed. The Windows CPU
  runtime/Hub commands were also run through Bash with `--gtest_output=xml`
  and `tee`, producing the expected XML/TXT artifact files. The Vulkan build
  produced a local NSIS installer and SDK, and `verify-sdk.ps1` passed on the
  packaged SDK.

## Local verification (this environment)

| Build | gtest tests | Passed | Skipped |
|---|---:|---:|---:|
| Windows Vulkan runtime (all fixtures) | 212 | 212 | 0 |
| Windows Vulkan runtime (no model fixture) | 212 | 179 | 33 |
| Windows Clang64 ASAN/UBSAN runtime (all fixtures) | 212 | 212 | 0 |
| Windows CPU-only runtime | 209 | 194 | 15 |
| Linux CPU (GCC, no Windows server tests) | 190 | 164 | 26 |
| Hub core tests (TinyLlama env) | 5 | 5 | 0 |
| Hub UI automation (TinyLlama env) | 8 | 8 | 0 |
| CLI TUI unit tests | 8 | 8 | 0 |

The all-fixture Windows run sets `NEXUS_TEST_MODEL=stories260K.gguf` plus the
TinyLlama and quant directories; the three hard-coded reference fixtures use
stories260K. The GGUF fuzz smoke was run separately (1 additional test) and
passed. The CPU-only build skips the 15 Vulkan/GPU tests by design. CTest totals
include hub tests and count skipped tests as passed; the table above is from
direct gtest output and is authoritative.

## Not done

- GitHub Actions workflow has **not been executed on GitHub** (no remote/runner
  in this environment). Local workflow lint, graph validation, `act -l`, and
  CI-equivalent builds passed, but hosted CI success is not claimed. A local
  `act` execution is also **NOT RUN** because no Docker engine is available to
  the Windows `act` binary.
- Windows ASAN/UBSAN is available through the MSYS2 Clang64 toolchain and
  passed locally; Windows LeakSanitizer is unsupported. Linux CPU
  ASAN/UBSAN/Valgrind and libFuzzer smoke were also executed locally (see below).
- No macOS/ARM build, no Linux GPU build, no clean Windows VM.
- The installer is built in CI, but a clean-runner install/uninstall test is not
  performed.
- No code signing/reproducible-build verification.
- No artifact retention policy beyond workflow uploads.

## Executed sanitizer/fuzz runs

| Check | Command | Result |
|---|---|---|
| ASAN+UBSAN (Windows Clang64) | Clang 21, `-fsanitize=address,undefined` | 212 PASS plus fuzz 1/1, Hub core 5 PASS, Hub UI 8 PASS, CLI TUI 8 PASS, no report |
| ASAN+UBSAN (Linux) | Clang 21, `-fsanitize=address,undefined` | 164 PASS / 26 SKIP, no report |
| ASAN models | TinyLlama K-quants + stories15M | PASS |
| Valgrind | engine/KV/quant + stories15M | 0 errors, 0 definite/indirect leaks |
| libFuzzer JSON | 60 s | 3,348,308 runs, no crash |
| libFuzzer GGUF | 60 s | 449,046 runs, no crash |
| API TLS proxy | self-signed HTTPS, auth, generation, SSE, disconnect | PASS |
| API TLS with Caddy 2.11.9 | HTTPS, auth, generation, SSE, disconnect | PASS |
| API load | 24 health + 4 generation clients | PASS |
| Cppcheck | engine/server, warning/performance/portability | no critical findings |

The ASAN runs use `allocator_may_return_null=1` because
`MemoryPoolTest.InvalidRequestsRejected` intentionally requests an invalid huge
allocation. Windows uses `detect_leaks=0` because LeakSanitizer is not supported
there; Linux ASAN/Valgrind provide leak detection. The CI workflow uses the same
options.

## Requirements for a real CI gate

1. Run the workflow on a GitHub-hosted or self-hosted runner.
2. Fail/annotate skipped tests explicitly rather than relying on CTest's
   "passed" summary.
3. Run the existing ASAN/UBSAN job (locally validated on WSL) and keep
   `allocator_may_return_null=1` for the intentional allocation test.
4. Add SDK compile test and installer smoke test.
5. Add API server integration test against a small model artifact stored out of
   band.
