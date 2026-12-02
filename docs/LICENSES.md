# Third-Party Licenses and Provenance

## Runtime

NEXUS Runtime 1.0.0-rc.9 has no third-party inference runtime library
dependency. It uses the C++ standard library, the Windows API / POSIX APIs, and
compiler intrinsics.

The optional Vulkan backend uses:

- **DXGI / OLE32** — Windows system libraries used only for GPU memory budget
  reporting (`query_gpu_memory_budget`). Not distributed separately.
- **Vulkan-Headers** — Apache License 2.0, vendored in
  `third_party/vulkan-headers`. Development/build-time headers only.
- **volk** — MIT License, vendored in `third_party/volk`. Dynamic Vulkan loader,
  compiled into the runtime when Vulkan is enabled.
- **Vulkan loader (`vulkan-1.dll`)** — provided by the GPU driver at runtime; not
  bundled by NEXUS.
- **glslc / shaderc** — used only to regenerate SPIR-V during development. Not
  linked or distributed.

The GGUF container format, GGML block layouts, Llama graph behavior, and
SentencePiece-style BPE tokenizer behavior were implemented from the public
format/specification and independent observation. No llama.cpp source code is
vendored or copied into the runtime. The GPU kernels are NEXUS GLSL, not
llama.cpp shaders.

llama.cpp b12859 was downloaded and executed separately as a **reference
oracle** for token IDs, greedy generation, and top-logprob comparison. It is not
linked, wrapped, embedded, or redistributed. llama.cpp is MIT-licensed:
<https://github.com/ggml-org/llama.cpp>.

## Development models (not redistributed)

The stories validation models were obtained manually from Hugging Face
`ggml-org/models` (API reports the moved repository `ggml-org/models-moved`):

- `tinyllamas/stories260K.gguf`
- `tinyllamas/stories15M.gguf`

The repository README describes them as models for the llama.cpp CI workflow
and says not to use them in production. No explicit license card was found for
these weight artifacts. Upstream code in `karpathy/llama2.c` is MIT-licensed,
but that does not clearly license the weights. Therefore the model files are
kept only in the developer's local cache, are excluded from git, and are **not
redistributed** by NEXUS.

The quantized stories15M files (Q8_0/Q4_0/Q4_1/Q5_0/Q5_1 and mixed) were
derived locally from the same F32 file with llama-quantize. They inherit the
same license caveat and are also not redistributed.

### TinyLlama-1.1B

- Source: `TheBloke/TinyLlama-1.1B-Chat-v1.0-GGUF` on Hugging Face
- Base model: `TinyLlama/TinyLlama-1.1B-Chat-v1.0`
- License: **Apache-2.0** (declared by the model repository)
- NEXUS obtained Q4_0 and Q5_0 files manually.
- The published files use a Q6_K `output.weight`. Early tests requantized only
  that tensor to Q8_0 (`*.output-q8.gguf`); later Q6_K support allows the
  original tensors.
- Q4_K_M/Q5_K_M/Q6_K and F32 test derivatives were produced locally from the
  Q4_0 file with the external llama.cpp quantizer. They are used only for engine
  verification and are **not redistributed** by NEXUS.
- The F32 derivative is used for full-GPU/hybrid validation.

Before distributing any model with NEXUS, verify its own license and terms.

## Tests

### GoogleTest v1.15.2

- License: BSD 3-Clause
- Location: `third_party/googletest` (test-only, not committed)
- Used by: `tests/` and CTest
- License text: see `third_party/googletest/LICENSE` after fetching

## Build tools (not distributed)

- **CMake** — BSD 3-Clause
- **Ninja 1.12.1** — Apache License 2.0, downloaded to `tools/` (ignored by git)
- **MinGW-w64 / GCC** — GPL family with runtime exceptions; not distributed as
  part of NEXUS source
- **NSIS 3.11** — zlib/libpng license; build-time installer tool, not
  distributed with NEXUS
- **MinGW runtime DLLs** (libstdc++-6, libgcc_s_seh-1, libwinpthread-1) —
  GCC runtime exception terms; bundled in the installer so the app runs
  without MSYS2

## Hub GUI

NEXUS Hub is a native Win32 application. The NEXUS icon
(`hub/nexus.ico`) was generated for this project. It will link the Runtime
directly and will not require Qt, Dear ImGui, a browser runtime, or a separate
local inference server. Windows system DLLs are provided by the OS.

If a future Hub component uses an external library, it must be recorded here
with license, version, distribution impact, and whether it is build-time or
runtime.

## Project license

NEXUS original source code is released under the **MIT License**. The full text
is in the repository root `LICENSE` file.

This license applies to NEXUS code only. It does not relicense third-party
components, MinGW runtime DLLs, model weights, tokenizers, or model
redistributions. Those remain under their own terms listed above. Model files
are not distributed by NEXUS.
