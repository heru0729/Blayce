# Phase 17 Report — Security, Licensing, Quality Assurance

Date: 2026-12-01
Status: COMPLETE for the available environment/scope.

## Security work

- GGUF parser already validates header/version, metadata types, tensor shape,
  alignment, offsets/sizes, block alignment and supported dtypes; malformed
  corpus tests remain in the suite.
- Download URL validation now accepts only `http://` and `https://`.
- Download filenames are sanitized; path separators and traversal-like names
  cannot escape the download directory.
- Downloads are written to `.part` and renamed only after completion.
- Optional SHA-256 verification is implemented; mismatch removes the partial
  file.
- Hub settings clamp threads to 0..256 and context to 0..1,048,576.
- Hub rejects invalid input/backend/Vulkan requests explicitly; unavailable
  backends are not shown as usable.
- No secrets or credentials are stored or logged. Settings contain local paths
  only.
- Model files are not executed or unpacked; they are parsed/mapped read-only.

## License decision

NEXUS original source code is now released under the **MIT License** (`LICENSE`).
This does not relicense third-party components, model weights, tokenizers or
MinGW runtime DLLs. The installer includes `LICENSE` and `LICENSES.md`.

Third-party status:

- Vulkan-Headers: Apache-2.0 (build-time headers).
- volk: MIT (compiled into the Vulkan build).
- GoogleTest: BSD-3-Clause (tests).
- NSIS: zlib/libpng (build-time installer).
- MinGW runtime DLLs: GCC runtime exception terms (bundled in installer).
- llama.cpp: external reference oracle only, not linked.
- Models: TinyLlama and Mistral are Apache-2.0; model files are not
  redistributed by NEXUS.

## Quality checks

- Release build, CPU-only build, Vulkan build.
- 159 tests on the Vulkan build; 151 passed / 8 skipped on CPU-only.
- Real TinyLlama and Mistral inference.
- Installer install/uninstall and offline verification.
- GPU VRAM OOM behavior was observed explicitly when a second model was loaded;
  the second request failed rather than silently using the GPU.

## Gaps

- No external security audit or fuzzing framework.
- No ASAN/Valgrind run in this MinGW environment.
- No signed installer/executables.
- CUDA/HIP/Intel backends are not built or security-reviewed.
