# NEXUS 1.0.0 Release Checklist

Date: 2026-12-07
Branch: `development`

## Code and build

- [x] Runtime builds on Windows with CPU and Vulkan.
- [x] Runtime builds on Linux CPU.
- [x] Hub is OFF by default and excluded from product packaging.
- [x] API Server builds with `NEXUS_BUILD_SERVER=ON`.
- [x] TUI and CLI primary commands build.
- [x] `nexus update` and `nexus uninstall` dispatch to installed PowerShell
      scripts.
- [x] No source removal of the retained legacy Hub tests.

## Tests

- [x] Windows product CTest: **307/307**.
- [x] Linux CPU CTest: **251/251**.
- [x] Linux ASAN/UBSAN CTest: **251/251**.
- [x] Coverage gate: **64.72% total**, engine 82.44%, shared 79.52%.
- [x] `scripts/verify-cli-tui.ps1`: PASS (streaming, cancel, Japanese, sessions,
      benchmark, JSON, stdin).
- [x] PowerShell 5.1 distribution verifier: PASS.
- [x] PowerShell 7.7 distribution verifier: PASS.
- [x] Portable ZIP extract test: version/status/doctor/TUI help/selftest PASS.
- [x] Installer isolated profile E2E: PASS.
- [x] Installer full verification: PASS.

## Package

- [x] `NEXUS-windows-x64.zip` builds.
- [x] `checksums.txt` builds with SHA-256.
- [x] ZIP contains `bin/nexus.exe`, `bin/nexus-server.exe`, Runtime DLLs, docs,
      licenses, `VERSION`, update/uninstall/offline scripts.
- [x] ZIP contains no `NEXUSHub.exe`.
- [x] ZIP rejects traversal entries at install time.
- [x] Models are not bundled.
- [x] User data is outside the installation directory.

## Installer behavior

- [x] Windows 11 x64 check.
- [x] PowerShell 5.1+ check.
- [x] HTTPS-only download.
- [x] SHA-256 verification.
- [x] Safe ZIP extraction.
- [x] Backup and rollback.
- [x] Installer path validation rejects drive roots and the user-data tree.
- [x] User PATH update without duplicates.
- [x] Legacy GUI cleanup.
- [x] `nexus doctor` after install.
- [x] Update same-version no-op.
- [x] Update new-version replacement.
- [x] Uninstall preserves user data by default.
- [x] Purge requires explicit option.
- [x] Reinstall preserves user data.

## Website and documentation

- [x] `install.ps1` copied to website dist root.
- [x] Download page shows the PowerShell install command and release caveat.
- [x] README starts with PowerShell installation.
- [x] INSTALL, CLI, TUI, CHANGELOG, and IMPLEMENTATION_STATUS updated.
- [x] Website build/verify passes (38 pages).

## Release actions requiring separate approval

- [ ] Create `v1.0.0` tag.
- [ ] Publish GitHub Release.
- [ ] Upload `NEXUS-windows-x64.zip` and `checksums.txt` to the release.
- [ ] Verify `irm https://blayce.f5.si/install.ps1 | iex` against the published
      release on a clean Windows 11 VM.
- [ ] Record the final release SHA-256.

The public install URL is served, but the install path intentionally reports a
clear no-release error until the approved release assets exist.
