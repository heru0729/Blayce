# CI/CD Report (Phase 18)

Date: 2026-12-02

## Added

- `.github/workflows/ci.yml` with:
  - Windows MSYS2 CPU-only build and gtest.
  - Windows MSYS2 Vulkan build and gtest (GPU tests may skip without a device).
  - Ubuntu CPU-only build and gtest.
  - Ubuntu Clang ASAN/UBSAN build and gtest.
  - gtest logs uploaded as artifacts.
- Local build/test procedure remains `cmake -G Ninja`, `cmake --build`, direct
  gtest execution.
- `GgufFuzzSmokeTest` runs in the normal suite when a test model is available.

## Local verification (this environment)

| Build | gtest tests | Passed | Skipped |
|---|---:|---:|---:|
| Windows Vulkan + Hub + Server | 200 | 188 | 12 |
| Windows CPU-only + Hub + Server | 197 | 172 | 25 |
| Hub core tests (TinyLlama env) | 4 | 4 | 0 |

The full runs left `NEXUS_TEST_MODEL` unset because the reference fixtures are
pinned to a Mistral v0.2 checkpoint only v0.3 is available. API/server tests
(5/5) and the GGUF fuzz smoke ran separately with TinyLlama Q4_K_M and passed.
CTest totals include hub tests and count skipped tests as passed; the table
above is from direct gtest output and is the authoritative count.

## Not done

- GitHub Actions workflow has **not been executed** (no remote/runner in this
  environment). CI success is not claimed.
- No coverage-guided fuzzing (libFuzzer/AFL) or sanitizer-enabled CI.
- No Linux/macOS actual build validation in this session.
- No installer build/test in CI.
- No code signing/reproducible-build verification.
- No artifact retention policy beyond workflow uploads.

## Requirements for a real CI gate

1. Run the workflow on a GitHub-hosted or self-hosted runner.
2. Fail/annotate skipped tests explicitly rather than relying on CTest's
   "passed" summary.
3. Add ASAN/UBSAN job on a toolchain that provides the runtimes.
4. Add SDK compile test and installer smoke test.
5. Add API server integration test against a small model artifact stored out of
   band.
