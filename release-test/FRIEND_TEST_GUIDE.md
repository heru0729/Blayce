# NEXUS Friend Acceptance Test Guide

Thank you for testing NEXUS. This guide is written for a clean Windows 11 x64
PC with no C++ build environment.

The package is an unsigned pre-release candidate. Its integrity is protected by
SHA-256, not by an Authenticode signature. Do not disable security software to
run it.

## What you received

- `NEXUS-windows-x64.zip` - portable application package
- `checksums.txt` - SHA-256 for the ZIP
- `install.ps1` - local PowerShell installer
- `update.ps1` - local update checker/installer
- `uninstall.ps1` - uninstaller used by the CLI
- `INSTALL.md`, `RELEASE_NOTES.md`, this guide, and a report template

Do not use a public install URL for this test. The public URL intentionally
stops until an approved GitHub Release exists. Use the local ZIP in this kit.

## Safety rules

1. Do not delete existing files in `%LOCALAPPDATA%\NEXUS`.
2. Do not run a "purge user data" test if you have real NEXUS data you want to
   keep. Use a test Windows account if possible.
3. The default uninstall preserves models, conversations, and settings.
4. Do not report PASS for a test you did not run.
5. Record FAIL and SKIP honestly.

## Requirements

- Windows 11 x64
- Windows PowerShell 5.1 or PowerShell 7
- No administrator rights required
- CPU: x64 with SSE2; AVX2/FMA recommended
- Vulkan: optional. If no compatible Vulkan device is present, skip Vulkan
  tests and complete the CPU tests.
- RAM: 8 GiB minimum for the small test model; 16 GiB recommended
- Free disk: at least 3 GiB for the package and test model

## Verify the package

Open PowerShell in the kit folder:

```powershell
Get-FileHash .\NEXUS-windows-x64.zip -Algorithm SHA256
Get-Content .\checksums.txt
```

The two SHA-256 values must match. If they do not match, stop and report FAIL.

Optional PowerShell version check:

```powershell
$PSVersionTable.PSVersion
```

## 1. Install

From the kit folder:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\install.ps1 `
  -ArchivePath .\NEXUS-windows-x64.zip `
  -ChecksumsPath .\checksums.txt
```

Expected:
- installer reports the version installed
- `nexus doctor` runs
- no administrator prompt
- install path is `%LOCALAPPDATA%\Programs\NEXUS`
- NEXUS CLI starts automatically; use `/exit` to leave it

After exiting, open a **new** PowerShell window so the updated user PATH is
visible.

## 2. Version and help

```powershell
nexus --version
nexus --help
nexus status
nexus doctor
```

Record the reported version and whether `doctor` says PASS.

## 3. CLI

```powershell
nexus
```

Try:
- type a short English prompt and press Enter
- type a Japanese prompt and press Enter
- confirm Japanese text is readable, not `?` or replacement characters
- press `Ctrl+C` during generation
- use `/help`, `/models`, `/sessions`, `/settings`, `/quit`

If full-screen rendering is not visible in your terminal, also try:

```powershell
nexus --plain
```

Record any garbled text, duplicated `NEXUS>` lines, or broken code blocks.

## 4. Model import

NEXUS does not bundle model weights. A small supported test model is:

- **Qwen2.5-1.5B-Instruct Q4_K_M**
- Approximate download size: 1.0 GiB
- Obtain it from the model publisher's official or trusted GGUF repository
  (for example the Qwen organization on Hugging Face).
- Verify the file size and source before use. Do not use an untrusted mirror.

Copy/move the GGUF to any local folder, then:

```powershell
nexus models import "C:\path\to\qwen2.5-1.5b-instruct-q4_k_m.gguf"
nexus models
nexus models inspect "C:\path\to\qwen2.5-1.5b-instruct-q4_k_m.gguf"
```

Then in the CLI use `/model` or `Ctrl+O` to select it.

If you cannot obtain a model, mark the inference tests SKIP and complete the
install, CLI, CLI help, update, uninstall, and data-preservation tests.

## 5. CPU inference

```powershell
nexus run "C:\path\to\qwen2.5-1.5b-instruct-q4_k_m.gguf" `
  --prompt "HelloWorld" --max-new-tokens 16 --threads 8 --backend cpu
```

or use the CLI. Expected: a short answer or a valid completion, no crash.
Record generation tokens/second if printed.

## 6. Vulkan inference (optional)

Only if `nexus doctor` reports an available Vulkan device:

```powershell
nexus run "C:\path\to\qwen2.5-1.5b-instruct-q4_k_m.gguf" `
  --prompt "HelloWorld" --max-new-tokens 16 --backend vulkan
```

If Vulkan is unavailable, mark this SKIP with the `doctor` reason. CPU-only
completion is valid.

## 7. Benchmark

```powershell
nexus benchmark "C:\path\to\qwen2.5-1.5b-instruct-q4_k_m.gguf" `
  --prompt "The quick brown fox jumps over the lazy dog." `
  --max-new-tokens 4 --threads 8 --context 2048 --backend cpu
```

Record prefill, TTFT, prompt tok/s, generation tok/s, and memory if printed.

## 8. API server (optional)

Start the server in one PowerShell window:

```powershell
nexus server "C:\path\to\qwen2.5-1.5b-instruct-q4_k_m.gguf" `
  --host 127.0.0.1 --port 8080 --api-key test-key
```

In another window:

```powershell
Invoke-RestMethod http://127.0.0.1:8080/health
Invoke-RestMethod http://127.0.0.1:8080/v1/models `
  -Headers @{ Authorization = "Bearer test-key" }
```

Stop with `Ctrl+C`. Mark SKIP if you do not need the API test.

## 9. Same-version update

From the kit folder:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\update.ps1 `
  -InstallDir "$env:LOCALAPPDATA\Programs\NEXUS" `
  -ArchivePath .\NEXUS-windows-x64.zip `
  -ChecksumsPath .\checksums.txt
```

Expected: "already up to date" and no damage to the installation.

Private update tests with a newer package are not required for this acceptance.

## 10. Preserve user data

Before uninstalling, note whether these exist:

```powershell
Test-Path "$env:LOCALAPPDATA\NEXUS"
Get-ChildItem "$env:LOCALAPPDATA\NEXUS" -ErrorAction SilentlyContinue
```

Create a harmless test file if the folder exists:

```powershell
New-Item -ItemType Directory -Force "$env:LOCALAPPDATA\NEXUS" | Out-Null
Set-Content "$env:LOCALAPPDATA\NEXUS\friend-test-marker.txt" "keep"
```

## 11. Uninstall

```powershell
nexus uninstall
```

A new PowerShell window starts the uninstaller. After it finishes, open a new
window and check:

```powershell
Test-Path "$env:LOCALAPPDATA\Programs\NEXUS"
Test-Path "$env:LOCALAPPDATA\NEXUS\friend-test-marker.txt"
```

Expected: install directory is gone; user data marker is still present.

Do **not** use `--purge-user-data` for this test unless you are using a
throwaway account and intend to delete user data.

## 12. Reinstall

Run the install command from step 1 again. Expected: install succeeds and the
user data marker remains.

## 13. Optional purge test (throwaway profile only)

Only on a test account with no real data:

```powershell
nexus uninstall --purge-user-data
```

The script asks for `DELETE`. Confirm that it preserves data when you do not
type `DELETE`, or removes only the NEXUS data directory when you do. Do not run
this on a profile containing real models or conversations.

## Logs and evidence

Useful locations:

- `%TEMP%\nexus-tui.log`
- output printed by `nexus doctor`
- PowerShell window transcript, if captured
- exact commands and error text

Do not include secrets, API keys, or private conversation content in the report.

## What to send back

Fill in `REPORT_TEMPLATE.md` and include:
- PASS / FAIL / SKIP for each test
- OS version and build
- CPU model
- GPU model and Vulkan availability
- RAM
- NEXUS version
- error text and logs
- comments

If installation fails, stop and send the console output plus
`%TEMP%\nexus-tui.log` if present. Do not attempt destructive recovery.
