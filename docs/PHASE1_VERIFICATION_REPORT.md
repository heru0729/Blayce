# Phase 1 — Installed Build Verification & Recovery

Date: 2026-12-04
Branch: `development`
Start HEAD: `7937cc817ebc9813211907a109582f8dcd719223`
Code-fix commit: `b945960` (`Phase 1: fix installed TUI input, Hub icon resource, and test isolation`)
Verification status: **automated PASS; human manual acceptance NOT COMPLETE.**

This report records the installed CLI, Hub, Server, Runtime, model, memory,
installer, and automated checks performed against the installed development
build. It does not create, move, or push a release tag.

## Environment

| Item | Value |
|---|---|
| OS | Windows 11 x64 |
| CPU | AMD Ryzen 7 5700X, 8C/16T, AVX2/FMA |
| GPU | AMD Radeon RX 9060 XT, Vulkan 1.4, 7.95 GiB device-local |
| RAM | 31.93 GiB |
| Compiler | MinGW-w64 GCC 15.2.0 (release), Clang64 21.1.8 for ASAN |
| Models directory (Hub) | `D:\NEXUS\.cache\models\mistral7b` |
| Model used for smoke | `stories260K.gguf`, TinyLlama Q4_K_M, Mistral-7B Q4_K_M |
| User data | `%LOCALAPPDATA%\NEXUS` (preserved) |

## Installed binaries and source equivalence

Before Phase 1 updates:

- CLI `%LOCALAPPDATA%\Programs\NEXUS\nexus.exe`
  SHA-256 `F223C483...`
- Hub `NEXUSHub.exe` SHA-256 `EE80B920...`
- Server `nexus-server.exe` SHA-256 `7CB25966...`

After Phase 1 fixes:

| Binary | Size | SHA-256 |
|---|---:|---|
| `nexus.exe` | 2,063,194 | `BCEB8A815B0117540638F92E807B0E5ECB574CA033C0738EC446B2C58394FD5B` |
| `NEXUSHub.exe` | 2,204,158 | `267E4AC54892B294ACB65ECAA7323374FBE1439BDACF1AD8E72C2E495F3390B6` |
| `nexus-server.exe` | 1,744,995 | `7CB25966FD4CE325C800F51700E288579937002BA695AF394BCEF252EFF72BD6` |

The installed binaries match `build-verify-vk` exactly by SHA-256. The previous
CLI/Hub/Server were backed up under `%TEMP%\nexus-phase1-backup-*` before
replacement. The existing user data tree was not deleted or rewritten.

Start Menu shortcuts were restored and verified:

```text
NEXUS CLI.lnk  -> %LOCALAPPDATA%\Programs\NEXUS\nexus.exe
NEXUS Hub.lnk  -> %LOCALAPPDATA%\Programs\NEXUS\NEXUSHub.exe
Uninstall NEXUS.lnk -> %LOCALAPPDATA%\Programs\NEXUS\Uninstall.exe
```

Registry `HKCU\Software\NEXUS\InstallDir` and the per-user uninstall entry
point to `C:\Users\user\AppData\Local\Programs\NEXUS`.

`%LOCALAPPDATA%\Programs\NEXUS` is not on user PATH. Start Menu is the supported
launch path in this environment; bare `nexus` from an arbitrary shell is not
found.

## CLI verification

All commands below were run against the installed CLI.

| Command | Exit | Result |
|---|---:|---|
| `nexus --help` | 0 | Usage and commands printed |
| `nexus --version` | 0 | `nexus 1.0.0-rc.9` |
| `nexus tui --help` | 0 | TUI usage printed |
| `nexus info` | 0 | Runtime + backend list |
| `nexus models list` | 0 | 0 models in default `%LOCALAPPDATA%\NEXUS\models` |
| `nexus models list D:\NEXUS\.cache\models\mistral7b` | 0 | 1 Mistral GGUF, inference ready |
| `nexus runtime info` | 0 | CPU info, formats, architectures, Vulkan detected |
| `nexus hardware` | 0 | CPU/RAM/GPU/Vulkan data |
| `nexus backend` | 2 | Documented subcommand required (`list`/`test`) |
| `nexus backend list` | 0 | CPU and Vulkan available |
| `nexus backend test --backend cpu` | 0 | CPU + GPU selftest PASS |
| `nexus config` | 0 | Default models/data paths |
| `nexus runtime memory` | 0 | Process/system memory counters |
| bare `nexus` with redirected stdin | 0 | Legacy usage preserved |
| `nexus tui --definitely-invalid` | 2 | `unknown TUI option` |
| `nexus definitely-invalid` | 2 | `Unknown or incomplete command` |

Runtime/backend note: the CLI `config`/`models list` defaults use
`%LOCALAPPDATA%\NEXUS\models`, while Hub `settings.ini` currently points to
`D:\NEXUS\.cache\models\mistral7b`. This is a documented path difference, not a
failure; the explicit model path and models-directory form were used for tests.

### Generation and error paths

| Test | Result |
|---|---|
| CPU stories short generation, 4 tokens | exit 0, `finish: max_tokens` |
| Vulkan stories generation | exit 0, GPU 5/5 layers |
| JSON output | exit 0, valid one-line JSON |
| stdin prompt + JSON | exit 0, generated 2 tokens |
| Japanese stdin UTF-8 | exit 0, 53 prompt tokens, no U+FFFD |
| Mistral 7B Japanese chat, 32 tokens, Vulkan | exit 0, valid Japanese UTF-8, no U+FFFD |
| Mistral 7B 128-token GPU generation | exit 0, 128 generated, 15.48 tok/s |
| missing GGUF | exit 1, `nexus:io_error` |
| invalid GGUF | exit 1, `nexus:malformed_file` |
| unknown generate option | exit 2 |
| context overflow (601 tokens into 32) | exit 1, `nexus:out_of_range` |
| RAM budget 1 MiB with 667 MB model | exit 1, `nexus:out_of_range`; safe error |
| stale Japanese console display | UTF-8 bytes valid; console code page only affects display |

## TUI verification

- `nexus_cli_tui_tests`: 8/8 PASS.
- `verify-cli-tui.ps1`: 34/34 PASS, exit 0.
- `verify-tui-conpty.py`: 4/4 PASS, exit 0.
- Automated Windows Terminal smoke against the installed CLI:
  - full-screen startup/header/model/backend PASS
  - `/help` + Enter PASS
  - Shift+Enter multiline input (`L1`/`L2`) PASS after the input-mode fix
  - Enter submission and completion PASS
  - Ctrl+C cancellation PASS (`finish: cancelled`, generated 0)
  - Ctrl+D exit PASS
- Test images/logs were captured under
  `%TEMP%\opencode\p1-*.png` and `%TEMP%\opencode\p1-*.log` during the run.

**Manual TUI items still required:** Windows PowerShell console and legacy
Console, real Japanese IME candidate window, scrollbar/selection visual
acceptance, SSH, physical resize during streaming, cursor-state visual check.
Automated key injection is not a human manual PASS.

## Hub verification

| Check | Result |
|---|---|
| Installed Hub launch/exit/relaunch | PASS |
| Title `NEXUS Hub 1.0.0-rc.9` | PASS |
| Big/small icon handles | PASS (nonzero after numeric resource fix) |
| Multi-size ICO resource | 16-256 px |
| Minimize / maximize / restore / close | PASS |
| Minimum client size 1084x681 at 1100x720 | PASS |
| `verify-hub-smoke.ps1` installed Hub | PASS |
| `verify-offline.ps1` installed tree | PASS |
| Hub core tests | 5/5 PASS |
| Hub UI tests | 9/9 PASS |
| CTest | 220/220 PASS |
| `verify-uia.ps1` | 54 PASS / 1 warning |
| English/Japanese persisted startup labels | PASS (`Chat`/`Send`, `チャット`/`送信`) |
| Japanese installed screenshot | inspected at 1440x900 |
| Model load/generate/unload via Hub UI test | PASS |
| Installer package includes fixed Hub/CLI | PASS |

UIA warning remains: the prompt's UIA `Name` is reported as the empty-state text
while its Win32 text, AutomationId, and class are correct. Narrator semantics
remain manual.

**Manual Hub items still required:** physical scrollbar/input/selection-bar
appearance and operability, Japanese IME, clipboard/regenerate/edit-last,
Markdown/code contrast, taskbar icon visual check, physical per-monitor DPI,
Narrator, and a subjective readability pass.

## Memory and resource measurements

Measured with TinyLlama Q4_K_M, CPU backend, 2048 context. Values are process
working set (WS), private bytes, and per-process GPU dedicated memory. They are
measured values, not estimates.

| State | WS | Private | GPU dedicated |
|---|---:|---:|---:|
| Hub start, no model | 25.33 MiB (26,562,560 B) | 6.21 MiB (6,508,544 B) | 0 |
| Model loaded (lazy, before inference) | 43.53 MiB (45,641,728 B) | 31.34 MiB (32,858,112 B) | 0 |
| Generation start (100 ms sample) | 103.00 MiB (108,003,328 B) | 32.06 MiB (33,619,968 B) | 0 |
| Generation ready, weights resident | 658.03 MiB (689,995,776 B) | 37.38 MiB (39,198,720 B) | 0 |
| Unloaded | 28.66 MiB (30,056,448 B) | 12.59 MiB (13,201,408 B) | 0 |
| Idle 1 min | 27.41 MiB | 13.22 MiB | 0 |
| Idle 2 min | 30.41 MiB | 16.23 MiB | 0 |
| Idle 3 min | 30.40 MiB | 16.23 MiB | 0 |
| Idle 4 min | 30.38 MiB | 16.30 MiB | 0 |
| Idle 5 min | 30.90 MiB | 16.05 MiB | 0 |
| Idle 6 min | 30.26 MiB | 16.06 MiB | 0 |
| Idle 7 min | 30.93 MiB | 16.03 MiB | 0 |
| Idle 8 min | 30.51 MiB | 16.55 MiB | 0 |
| Idle 9 min | 31.63 MiB | 16.83 MiB | 0 |
| Idle 10 min | 31.56 MiB | 16.66 MiB | 0 |

Interpretation:

- The loaded sample is low because the model is mapped/lazily touched; the
  first generation makes the weights resident and WS rises to ~658 MiB,
  consistent with the ~638 MB Q4_K_M file.
- Unload returns WS/private close to the no-model baseline.
- The 10-minute idle run shows no monotonic unbounded growth after the first
  two minutes: ~27.4 to 31.6 MiB WS, with a plateau around 30-32 MiB. This is
  not proof that no longer-term leak exists; a multi-hour soak is still needed.
- CPU time increased ~2.3 s/min while the Hardware page timer refreshed
  measurements. No generation status or inference process was running. GPU
  dedicated usage remained 0 for this CPU test.

## Automated tests

| Suite | Result |
|---|---|
| Windows Vulkan runtime | 213/213 PASS, exit 0 |
| Windows CPU runtime | 195 PASS / 15 SKIP, exit 0 |
| Hub core | 5/5 PASS |
| Hub UI | 9/9 PASS |
| CLI TUI unit | 8/8 PASS |
| CTest | 220/220 PASS |
| `verify-cli-tui.ps1` | 34/34 PASS, exit 0 |
| `verify-tui-conpty.py` | 4/4 PASS, exit 0 |
| `verify-uia.ps1` | 54 PASS / 1 warning, exit 0 |
| `verify-hub-smoke.ps1` | PASS, exit 0 |
| `verify-offline.ps1` | PASS, exit 0 |
| `verify-installer.ps1` | PASS, exit 0 |
| `verify-installer-recovery.ps1` | PASS, exit 0 |
| `verify-isolated-profile.ps1` | PASS, exit 0 |

ASAN/UBSAN current source:

| Suite | Result |
|---|---|
| Windows Clang64 runtime | 213/213 PASS |
| Hub core | 5/5 PASS |
| Hub UI | 9/9 PASS |
| CLI TUI | 8/8 PASS |

No ASAN/UBSAN report was produced. LeakSanitizer is unavailable on Windows;
Linux ASAN/Valgrind remain the leak-detection evidence. MSVC-ABI sanitizers
remain BLOCKED.

## Defects found and fixed

### 1. TUI Shift+Enter/Ctrl modifiers were lost

- **Symptom:** Shift+Enter submitted the prompt in real Windows Terminal; Ctrl+J
  did not insert a newline.
- **Root cause:** `ENABLE_VIRTUAL_TERMINAL_INPUT` made Windows Terminal deliver
  `UnicodeChar 13`/`10` with no Shift/Ctrl state. A dedicated keylog test proved
  normal input mode delivers `VK_RETURN` with `SHIFT_PRESSED`.
- **Fix:** use `ENABLE_EXTENDED_FLAGS | ENABLE_WINDOW_INPUT` only.
- **Regression:** ConPTY still 4/4; TUI unit 8/8; real Windows Terminal
  Shift+Enter, Ctrl+C, and Ctrl+D PASS.
- **Commit:** `b945960`.

### 2. Hub icons were loaded from a named resource, not ID 1

- **Symptom:** `WM_GETICON` returned 0 for big/small icons.
- **Root cause:** `hub.rc` wrote `IDI_ICON1 ICON ...` without defining
  `IDI_ICON1`; the resource became a string name, while code used
  `MAKEINTRESOURCEW(1)`.
- **Fix:** `#define IDI_ICON1 1`; added `WM_GETICON` assertions to Hub UI test.
- **Regression:** Hub UI 9/9, ASAN Hub UI 9/9, CTest 220/220.
- **Commit:** `b945960`.

### 3. Installer verification removed real shortcuts/registry

- **Symptom:** after temporary installer tests, the real Start Menu NEXUS
  folder and `HKCU\Software\NEXUS` / uninstall entry were missing while the
  installed app tree remained.
- **Root cause:** temp installs and uninstalls used the same per-user Start
  Menu/Desktop/registry locations as the real install.
- **Fix:** `verify-installer.ps1`, `verify-installer-recovery.ps1`, and
  `verify-isolated-profile.ps1` now back up/restore the real shortcuts and
  registry in all normal/error exits. The real shortcuts/registry were restored.
- **Regression:** final installer, recovery, and isolated-profile runs passed;
  shortcuts and registry remained after each.
- **Commit:** `b945960`.

## Installer artifact

Local development-only installer:

```text
dist\NEXUS-1.0.0-rc.9-Setup.exe
Size: 2,058,266 bytes
SHA-256: 738B3BC6B7A10F6DB952A7CA709BD06AB38EC195AFE495E9DD6EFCC73A3B4AC5
```

This is not an RC.9 release artifact. RC.9 artifacts remain unchanged:

```text
release\rc9\NEXUS-1.0.0-rc.9-Setup.exe
6D34554694D05B39F0EBC8A8B5C0994BFE7D8BC0F826CC1B259EE2D67DE33007
release\rc9\NEXUS-1.0.0-rc.9-SDK.zip
22BC233431396180AF5C0EDF4E023D800123F8FAD2B5776251FE7804B83195FE
```

## Manual Verification Queue status

| Queue item | Phase 1 status |
|---|---|
| MVQ-01 clean Windows 11 VM | NOT RUN |
| MVQ-02 Windows Clang64 ASAN/UBSAN | PASS |
| MVQ-02b MSVC-ABI ASAN/UBSAN | BLOCKED |
| MVQ-03 Hub visual/DPI/accessibility | NEEDS MANUAL (automated 9/9 PASS) |
| MVQ-04 real LAN/public CA/TLS | NEEDS MANUAL (virtual LAN PASS; real LAN NOT RUN) |
| MVQ-05 code signing/SmartScreen | NOT RUN |
| MVQ-06 subjective Japanese/model quality | NEEDS MANUAL (technical smoke PASS) |
| MVQ-07 hosted CI | BLOCKED |
| MVQ-08 unsupported hardware | CANCELLED for 1.x scope |
| MVQ-09 final release approval | PENDING |
| MVQ-10 real terminal TUI/IME | NEEDS MANUAL (Windows Terminal automated smoke PASS) |

## Phase 1 decision

- **Installed CLI/Hub/Server verification:** automated PASS with three fixes.
- **TUI real-terminal automated smoke:** PASS for startup, Shift+Enter, Enter,
  Ctrl+C, Ctrl+D; human/IME/legacy Console acceptance remains.
- **Hub installed smoke/UIA/tests:** PASS with one Narrator warning; human
  visual/IME/DPI acceptance remains.
- **Runtime/model/error/memory:** PASS for the tested CPU/Vulkan paths and safe
  error paths; long-term soak and clean-VM checks remain.
- **Overall Phase 1:** **NOT COMPLETE** as a human manual acceptance phase.
  The automated installed-build verification is complete and no release tag was
  created.
