# CLI Failure Analysis

Date: 2026-12-03
Branch: `development`
HEAD at investigation start: `32422f7a5aae14796cbcf4145637f59a5295226d`

## Symptom

`nexus tui` did not work in the user's installed environment. The installed
executable reported:

```text
Unknown or incomplete command: tui
Run 'nexus --help' for available commands.
```

The process exited with status 2.

## Reproduction and evidence

The executable actually launched by the Start Menu shortcut is:

```text
%LOCALAPPDATA%\Programs\NEXUS\nexus.exe
```

At the start of the investigation it was an old RC.9 build:

| Item | Value |
|---|---|
| Size | 1,801,310 bytes |
| SHA-256 | `40863904C25CB3CBA8A84BF88063B9F7F3E272CE3D914F75C3C74DE98B7C9534` |
| Timestamp | 2026-12-03 06:41 |
| `nexus tui --help` | exit 2, unknown command |
| `nexus --help` | no `tui` command |

The current development build contains TUI:

| Item | Value |
|---|---|
| Built `nexus.exe` initially | 2,047,155 bytes |
| `nexus tui --help` | exit 0 |
| `nexus_cli_tui_tests` | 8/8 PASS |
| `verify-cli-tui.ps1` | 34/34 PASS |

The installed executable was not rebuilt/reinstalled after the TUI commit. The
Start Menu shortcut itself was correct; its target was the stale binary.

The local installer at `dist/NEXUS-1.0.0-rc.9-Setup.exe` was rebuilt from the
development source and its staged/managed install contained TUI. The RC.9
release artifacts under `release/rc9/` were not modified.

## Root cause

**Primary cause:** the user's installed `nexus.exe` predated the TUI feature.
The installer/release artifact in use did not include the new `tui` command, so
`nexus tui` was parsed as an unknown command. This is a deployment/version
mismatch, not a Runtime or model-loading failure.

**Secondary usability issue:** `%LOCALAPPDATA%\Programs\NEXUS` is not on the
user PATH in this environment. Typing bare `nexus` from an arbitrary terminal
therefore fails before the executable runs. The supported Start Menu shortcut
points to the installed executable; a terminal user must use the shortcut or the
full path.

## Fix applied

1. Backed up the old installed CLI to the temporary directory.
2. Replaced the installed `nexus.exe` with the current development build, then
   refreshed it again after the TUI input/ConPTY fix (2,063,194 bytes, SHA-256
   `BCEB8A815B0117540638F92E807B0E5ECB574CA033C0738EC446B2C58394FD5B`).
3. Verified the installed binary:

```text
nexus 1.0.0-rc.9
NEXUS Runtime 1.0.0-rc.9
NEXUS Interactive TUI
Usage: nexus tui [options]
```

4. Rebuilt the installer from current source and verified a staged silent
   install, `nexus tui --help`, and uninstall in an isolated directory.

The existing `%LOCALAPPDATA%\NEXUS` user data was not deleted or rewritten.

## Non-causes investigated

- Runtime model loading: the stories model loads and generates normally.
- TUI plain mode: startup, commands, inference, sessions, JSON, Japanese text,
  cancellation all pass `verify-cli-tui.ps1`.
- Missing TUI source: confirmed present in current HEAD.
- Missing runtime DLLs: installed CLI starts and reads `--version`.
- Model path: default/space/Japanese paths were tested separately.

## TUI input regression found during Phase 1

The first ConPTY fix enabled `ENABLE_VIRTUAL_TERMINAL_INPUT`. A real Windows
Terminal test showed that this mode collapses Shift+Enter and Ctrl+J into a bare
`Enter`/newline character with no modifier state. The TUI therefore sent a
multi-line prompt on Shift+Enter and could not use Ctrl+J.

Fix: use the normal console input mode
(`ENABLE_EXTENDED_FLAGS | ENABLE_WINDOW_INPUT`) and let `ReadConsoleInputW`
provide `VK_RETURN`, `SHIFT_PRESSED`, and Ctrl state. After the change:

- ConPTY verification still passes 4/4.
- Windows Terminal automated key injection produced `L1`, Shift+Enter, `L2` as
  two input lines; Enter sent both lines to the model.
- Ctrl+C cancelled a real TinyLlama CPU generation (`finish: cancelled`,
  generated 0).
- Ctrl+D exited the TUI.
- TUI unit tests remain 8/8 and `verify-cli-tui.ps1` remains 34/34.

Japanese IME composition, physical scroll/selection, cursor-restoration
visuals, and legacy Console behavior remain manual.

## Diagnosis support added

`nexus tui` now appends startup diagnostics to
`%TEMP%\nexus-tui.log` (override with `NEXUS_TUI_LOG`):

- plain/TTY mode, data/models directories
- terminal initialization/ANSI/size
- model path, backend, context, load failure
- uncaught fatal exception

`CLI_FAILURE_ANALYSIS.md`, `docs/TUI.md`, and MVQ-10 record the version mismatch
and the remaining real-terminal checks.

## Remaining verification

- Actual human visual/keyboard acceptance in Windows Terminal, Windows
  PowerShell console, and legacy Console is still manual (MVQ-10). Automated
  key injection is not a substitute for physical keyboard/IME testing.
- ConPTY automation passes with `scripts/verify-tui-conpty.py`
  (`pywinpty` + `pyte`): startup, `/help` + Enter, prompt submission,
  streamed completion, and `/exit`.
- Automated Windows Terminal smoke passes startup, `/help`, Shift+Enter
  multiline input, Enter submission, Ctrl+C cancellation, and Ctrl+D exit.
- Japanese IME composition, scrollbar/selection acceptance, and cursor-state
  restoration remain manual.
- `nexus` bare command is not on PATH; the Start Menu `NEXUS CLI` shortcut is
  the supported entry point in this environment and points to the updated
  installed executable.
- The final v1.0.0 installer must be rebuilt from the final source after manual
  gates; RC.9 artifacts remain immutable.
