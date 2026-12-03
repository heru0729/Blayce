# Clean-Environment Investigation and Installer Recovery

Date: 2026-12-03
Setup: `release/rc9/NEXUS-1.0.0-rc.9-Setup.exe`
Scripts: `scripts/verify-isolated-profile.ps1`,
`scripts/verify-installer-recovery.ps1`.

## Clean Windows environment investigation

| Option | Finding |
|---|---|
| Windows Sandbox | `C:\Windows\System32\WindowsSandbox.exe` is absent; the optional feature is not enabled. Enabling it requires elevation and a reboot. |
| Hyper-V VM management | `HvHost` and `vmcompute` are running for WSL, but `vmms` is absent and `Get-VM` is unavailable. Creating a Hyper-V VM would require installing/enabling management features with elevation. |
| VirtualBox | VirtualBox 7.1.10 is installed. Existing VMs are `Sequosia` (macOS) and `MuscatOS` (Ubuntu). No Windows 11 VM or Windows ISO was found. |
| Existing Windows image | No Windows `.wim`/`.esd` or Windows `.vhdx` was found; only the WSL Ubuntu VHDX exists. |
| WSL | Ubuntu WSL2 is available and was used for Linux builds, but it is not a clean Windows environment. |
| Fresh user profile | Creating a local Windows user requires elevation. A temporary `USERPROFILE`/`LOCALAPPDATA`/`APPDATA`/`TEMP` environment was used instead. |

A clean Windows 11 VM E2E is therefore **NOT RUN**. The isolated-profile test is
not a substitute for a clean OS/driver/installer state. The normal-profile
`verify-installer.ps1` was re-run on the same host: install, CLI CPU/Vulkan,
installed API, Hub launch/resize, offline verification, uninstall, reinstall,
and second uninstall all passed.

## Isolated-profile E2E

The test used a temporary profile directory and a Japanese/space-containing
install path. It did **not** use the real `%LOCALAPPDATA%\NEXUS`; the real tree
was fingerprinted before and after and was unchanged.

| Check | Result |
|---|---|
| Silent install | PASS |
| CLI/Hub/server files installed | PASS |
| CLI version and isolated data directory | PASS |
| CLI CPU generation | PASS |
| Invalid model path fails cleanly | PASS |
| Hub starts under isolated `LOCALAPPDATA` | PASS |
| Hub startup log under isolated profile | PASS |
| Real `%LOCALAPPDATA%\NEXUS` unchanged | PASS |
| Corrupted settings recovery | PASS |
| API health / no-key 401 / key 200 / generation | PASS |
| Invalid model server exits nonzero | PASS |
| Uninstall removes install tree | PASS |
| Isolated user data preserved | PASS |
| Reinstall and second uninstall | PASS |
| Real profile unchanged after full cycle | PASS |

Total: 25 PASS, 0 FAIL.

## Installer anomaly and recovery tests

| Check | Result |
|---|---|
| Baseline install | PASS |
| Truncated server and missing DLL repaired by reinstall | PASS |
| Install interrupted by process kill, then resumed | PASS |
| Uninstall interrupted by process kill, then retried | PASS |
| Invalid install path rejected without creating a tree | PASS |
| ACL-denied directory: installer terminates | PASS |
| ACL-denied directory: no install tree | PASS |
| Final uninstall and directory removal | PASS |
| Real `%LOCALAPPDATA%\NEXUS` unchanged | PASS |

Total: 13 PASS, 0 FAIL.

Interruption was attempted by killing the installer/uninstaller after 40 ms and
30 ms respectively; both processes were still running at that point, so the
interruption path was exercised. The recovery install/uninstall then completed.

## Not tested

- Clean Windows 11 VM (OS/driver/redistributable/SmartScreen state).
- A second Windows user account created by the OS (requires elevation).
- Actual default `%LOCALAPPDATA%\NEXUS` retention in a clean profile. The
  isolated-profile test verifies the environment-variable path; it does not
  prove shell-known-folder behavior for a fresh OS account.
- SmartScreen and code signing (certificate not available).
