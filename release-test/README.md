# NEXUS Friend Test Kit

Start here:

1. Read `FRIEND_TEST_GUIDE.md`.
2. Verify `NEXUS-windows-x64.zip` against `checksums.txt`.
3. Install with `install.ps1` and the local ZIP.
4. Fill in `REPORT_TEMPLATE.md`.
5. Send the completed report and logs back.

Contents:

- `NEXUS-windows-x64.zip` - portable application package
- `checksums.txt` - SHA-256
- `install.ps1`, `update.ps1`, `uninstall.ps1` - local test scripts
- `INSTALL.md` - short install/update/uninstall instructions
- `RELEASE_NOTES.md` - scope and known limitations
- `FRIEND_TEST_GUIDE.md` - full acceptance procedure
- `REPORT_TEMPLATE.md` - results form

No build environment is required. Models are not bundled; the guide explains a
small supported model and the CPU-only fallback.
