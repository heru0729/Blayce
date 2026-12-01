# RC.3 Independent Security and Robustness Report

Date: 2026-12-01
Scope: NEXUS 1.0.0-rc.3 source, installer, SDK, GGUF parser, downloader, file
handling, and available sanitizers.
Hardware/OS: AMD Ryzen 7 5700X, Windows 11 x64, GCC 15.2.0.

## Tool availability

| Tool | Status | Detail |
|---|---|---|
| AddressSanitizer (ASAN) | **NOT AVAILABLE** | GCC configure/link failed: `cannot find -lasan`; MinGW-w64 installation has no ASAN runtime. No ASAN result is claimed. |
| UndefinedBehaviorSanitizer | **NOT AVAILABLE** | No `libubsan` in the MinGW-w64 installation. |
| Valgrind | **NOT AVAILABLE** | Windows environment; Valgrind is not installed/usable. |
| Compiler warnings | PASS | Release Vulkan and CPU builds use `-Wall -Wextra -Wpedantic -Wshadow -Werror`; both compile cleanly. |
| GoogleTest suites | PASS | Actual gtest counts listed in `docs/RC3_TEST_RESULTS.md`. |

Because no memory sanitizer or Valgrind ran, this report does **not** claim
freedom from use-after-free, heap overflow, or undefined behavior. Those remain
unverified.

## GGUF parser malformed-input testing

Corpus: 38 files derived from `stories260K.gguf`:

- 6 truncations (0, 4, 64, 1 KiB, 64 KiB, 512 KiB)
- 2 random-byte files (1 KiB, 64 KiB)
- 30 valid-size files with 1-15 random byte mutations in the first 100 KiB

Results:

- `models info`: 19 files rejected (exit 1), 19 accepted (mutations in metadata
  that do not affect the inspected summary). No crashes or access-violation exit
  codes.
- `models verify`: same split; invalid tensor/metadata cases rejected. No crash.

This is a bounded corpus test, not coverage-guided fuzzing. No claim of parser
immunity beyond the tested inputs.

## Validation of numeric/configuration inputs

| Input | Result |
|---|---|
| context 1 with a 5-token prompt + 8 new tokens | `out_of_range`, exit 1 |
| context 999999 and negative context | error, exit 1 |
| temperature -1 | `invalid_argument` |
| top_k -1 | `invalid_argument` |
| top_p 0 and 1.1 | `invalid_argument` |
| repetition_penalty 0 | `invalid_argument` |
| max_new_tokens 0 | `invalid_argument` |
| invalid GGUF / random file | `io_error`/parse error, exit 1 |
| unreachable/malformed download URL | explicit error message |
| SHA-256 mismatch | file/partial removed, explicit mismatch message |

No integer-overflow crash was observed in the tested paths. Tensor/Shape overflow
guards and malformed GGUF tests already exist in the suite and pass. Because
ASAN/UBSAN are unavailable, overflow/UB freedom is not proven.

## Download security tests

A standalone harness linked the shipped `download_manager.cpp` and exercised it
against a local HTTP server:

| Case | Result |
|---|---|
| `file:///...` | rejected: only HTTP(S) |
| `ftp://...` | rejected: only HTTP(S) |
| `http://` (no host) | rejected: only HTTP(S) |
| `javascript:...` | rejected: only HTTP(S) |
| missing file (404) | `Server returned HTTP 404` |
| correct SHA-256 | downloaded file retained |
| wrong SHA-256 | checksum mismatch, partial file removed |
| HTTPS to local plain HTTP server | request failed (TLS), no file retained |

Filename sanitization replaces `<>:"/\|?*` and control characters and strips
trailing dots/spaces. This was verified by code inspection; no path-traversal
exploit test with a hostile server was executed.

## File path handling

- ASCII paths with spaces: `models info`, `models verify`, `generate`, and
  `models import` all work.
- Unicode path (`ü`): CLI fails with `io_error` (path not found) because Windows
  `main(int,char**)` receives ANSI arguments. This is a confirmed open bug and
  is documented in `docs/LIMITATIONS.md`.
- Hub uses wide Windows APIs for its settings/model paths; the Unicode CLI bug
  does not automatically apply to Hub, but Hub Unicode model paths were not
  separately automated.

## License audit

- NEXUS code: MIT (`LICENSE`).
- Vulkan-Headers: Apache-2.0 (`third_party/vulkan-headers/LICENSE.md`).
- volk: MIT (`third_party/volk/LICENSE`).
- GoogleTest: BSD-3-Clause (test-only, `third_party/googletest/LICENSE`).
- MinGW runtime DLLs bundled in the installer are covered by GCC runtime
  exception terms; no source redistribution.
- `docs/LICENSES.md` still says "Runtime 0.5.0"; stale version text, no missing
  license files found for the distributed components.
- Model weights are not distributed by NEXUS.

## Product/security behavior

- Explicit `--backend vulkan` fails rather than silently changing backend when
  Vulkan is unavailable.
- Automatic backend falls back to CPU when the Vulkan ICD is unavailable or the
  model does not fit VRAM.
- Uninstaller removes the install directory but does not remove user data
  (`settings.ini`, models, conversations) outside it; verified.
- No code signing, external audit, or Windows Defender/AppLocker testing was
  performed.

## Security conclusion

No exploitable crash was found in the bounded malformed-file and downloader
tests. RC.3 still has an open Unicode-path bug and, more importantly, the GPU
top-p sampling correctness bug documented in `docs/RC3_QUALITY_REPORT.md`.
ASAN/UBSAN/Valgrind and coverage-guided fuzzing remain **not performed**.
