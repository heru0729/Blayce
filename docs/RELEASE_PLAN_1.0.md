# NEXUS 1.0.0 Release Plan

## 1. Current state

- `development` contains the TUI/CLI-first product, portable ZIP packaging, and
  PowerShell install/update/uninstall scripts.
- Local Windows, Linux, ASAN/UBSAN, coverage, CLI/TUI, installer, and
  PowerShell 5.1/7 distribution tests pass.
- No public release assets exist yet.

## 2. Remaining steps before a public 1.0.0

1. Run the full Windows and Linux test matrix from the final commit.
2. Run `release-package.yml` on the final commit and download the artifact.
3. Record the final ZIP and checksums SHA-256.
4. Install the artifact on a clean Windows 11 x64 VM with a fresh user profile
   using PowerShell 5.1 and PowerShell 7.
5. Verify fresh install, `nexus`, `nexus tui`, `nexus doctor`, `nexus update`,
   `nexus uninstall`, reinstall, and user-data preservation in the clean VM.
6. Upload the artifact and `checksums.txt` to a GitHub pre-release or release
   only after explicit approval.
7. Verify `irm https://blayce.f5.si/install.ps1 | iex` against the published
   assets.
8. Update the checklist and record the final release SHA-256.

## 3. Commands

Build and package:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DNEXUS_ENABLE_VULKAN=ON -DNEXUS_BUILD_HUB=OFF `
  -DNEXUS_BUILD_SERVER=ON -DNEXUS_BUILD_CLI=ON
cmake --build build -j
powershell -ExecutionPolicy Bypass -File scripts\package-release.ps1 -BuildDirectory build
```

Verify distribution:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\verify-powershell-distribution.ps1
pwsh -NoProfile -ExecutionPolicy Bypass -File scripts\verify-powershell-distribution.ps1
```

Publish (after approval only):

```text
Create tag v1.0.0
Publish GitHub Release
Upload dist/NEXUS-windows-x64.zip
Upload dist/checksums.txt
Verify the public install URL
```

## 4. Rollback

- The installer backs up the previous installation and restores it on failure.
- The updater uses the same verified install path.
- If a published release is found to be defective before a fix is approved,
  remove the release assets and re-run the previous approved package. Do not
  move or delete existing tags without approval.
