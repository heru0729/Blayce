# Attributions

## OpenCode

- Project: OpenCode
- Copyright: Copyright (c) 2025 opencode
- License: MIT
- Source: https://github.com/anomalyco/opencode
- License text: `LICENSE` in this directory

The MIT license requires the copyright notice and permission notice to be
included in all copies or substantial portions of the software. This directory
preserves that notice even though the audit found no copied OpenCode source in
the NEXUS build or distribution.

## Design reference

NEXUS's interactive CLI was informed by OpenCode's terminal UX at the product
level: a four-region layout (menu, conversation, input, status), session tabs, a
fuzzy command palette, and Plan/Build terminology. The NEXUS implementation is
independent C++20 code written for NEXUS; it is not a copy or translation of
OpenCode source files.

## NEXUS original work

The following remain NEXUS-original and are not claimed as OpenCode-derived:

- NEXUS Runtime and the inference engine.
- CPU and Vulkan backends and GPU kernels.
- Model loading, GGUF handling, tokenizer, sampling, and context planning.
- NEXUS API server, Python/TypeScript/C++ SDKs, and MCP integration.
- Installer, PowerShell distribution scripts, and release packaging.
- NEXUS data formats and user-data handling.

## Other third parties

No other third-party code was identified inside the OpenCode-related set during
this audit. Existing NEXUS third-party dependencies (GoogleTest, volk,
Vulkan-Headers) are documented in `docs/LICENSES.md` and are unrelated to
OpenCode.
