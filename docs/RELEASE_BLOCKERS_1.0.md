# NEXUS 1.0.0 Release Blockers

Status: **CONDITIONAL READY**. The code and local distribution path are ready for
release approval. The following items prevent declaring an official public 1.0.0
release today.

## Blocking release publication

1. **No approved tag or GitHub Release.**
   - No `v1.0.0` tag has been created.
   - No GitHub Release has been published.
   - `NEXUS-windows-x64.zip` and `checksums.txt` are not yet attached to a
     public release.
   - `https://blayce.f5.si/install.ps1` is served, but the installer exits with
     a clear no-release error until the assets exist.

2. **Clean Windows 11 VM acceptance is not complete.**
   - The PowerShell 5.1 and PowerShell 7 paths pass on the development machine.
   - A clean user profile/VM install has not been executed for this final
     package.
   - Clean-VM acceptance is required before claiming general availability.

3. **Public URL end-to-end install is not verified against real release assets.**
   - The local archive path is fully verified.
   - The GitHub Release API path is implemented but cannot be exercised until a
     release exists.

## Non-blocking limitations

- Automatic model download is not implemented. `install.ps1` never downloads
  models; `/catalog download` prints a source page and import instructions.
- Gemma2/Phi-3 inference, KV cache quantization, speculative decoding, vision,
  CUDA/HIP/Intel GPU, and Multi-GPU remain out of 1.0 scope.
- Agent/Provider UI parity with OpenCode and multi-agent UI remain future work.
- Markdown tables/math and full syntax highlighting are incomplete.
- Exact 7B catalog files have not been run; Qwen2.5-1.5B and other reference
  models have.
- Physical IME/Narrator/DPI/legacy-console acceptance remains manual.
- No Authenticode signing certificate is available; the package is checksummed,
  not signed.

## Release decision

The software is suitable for an approved release candidate and for publishing
the GitHub Release assets. Official 1.0.0 should be declared only after the
blocking items above are closed and the release checklist is signed off.
