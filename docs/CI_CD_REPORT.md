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
| Windows Vulkan + Hub + Server | 206 | 203 | 3 |
| Windows CPU-only + Hub + Server | 203 | 175 | 28 |
| Linux CPU (GCC, no Windows server tests) | 187 | 163 | 24 |
| Hub core tests (TinyLlama env) | 4 | 4 | 0 |

The full runs left `NEXUS_TEST_MODEL` unset because the reference fixtures are
pinned to a Mistral v0.2 checkpoint only v0.3 is available. API/server tests
(7/7), prefill/benchmark tests (5/5), UTF-8 path tests, the queue backpressure
test, and the GGUF fuzz smoke ran separately with TinyLlama Q4_K_M and passed.
CTest totals include hub tests and count skipped tests as passed; the table
above is from direct gtest output and is the authoritative count.

## Not done

- GitHub Actions workflow has **not been executed** (no remote/runner in this
  environment). CI success is not claimed.
- Windows ASAN/UBSAN is unavailable with MinGW; Linux CPU ASAN/UBSAN/Valgrind
  and libFuzzer smoke were executed locally (see below).
- No macOS/ARM build, no Linux GPU build, no clean Windows VM.
- No installer build/test in CI.
- No code signing/reproducible-build verification.
- No artifact retention policy beyond workflow uploads.

## Executed sanitizer/fuzz runs (Linux/WSL)

| Check | Command | Result |
|---|---|---|
| ASAN+UBSAN | Clang 21, `-fsanitize=address,undefined` | 163 PASS / 24 SKIP, no report |
| ASAN models | TinyLlama K-quants + stories15M | PASS |
| Valgrind | engine/KV/quant + stories15M | 0 errors, 0 definite/indirect leaks |
| libFuzzer JSON | 60 s | 3,348,308 runs, no crash |
| libFuzzer GGUF | 60 s | 449,046 runs, no crash |
| Cppcheck | engine/server, warning/performance/portability | no critical findings |

The ASAN run uses `allocator_may_return_null=1` because
`MemoryPoolTest.InvalidRequestsRejected` intentionally requests an invalid huge
allocation. The CI workflow uses the same option.

## Requirements for a real CI gate

1. Run the workflow on a GitHub-hosted or self-hosted runner.
2. Fail/annotate skipped tests explicitly rather than relying on CTest's
   "passed" summary.
3. Run the existing ASAN/UBSAN job (locally validated on WSL) and keep
   `allocator_may_return_null=1` for the intentional allocation test.
4. Add SDK compile test and installer smoke test.
5. Add API server integration test against a small model artifact stored out of
   band.
