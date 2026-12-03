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
   `F223C4832C35E2A6D154555856D0676CE52803AEFDEBE5982057E88A7AADDC1A`).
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

- Actual full-screen key handling in Windows Terminal, PowerShell, and legacy
  Console is still manual (MVQ-10).
- ConPTY automation now passes with `scripts/verify-tui-conpty.py`
  (`pywinpty` + `pyte`): startup, `/help` + Enter, prompt submission,
  streamed completion, and `/exit`. This covers a Pseudo Console, not a
  physical console host; Windows Terminal/PowerShell/legacy Console and
  Japanese IME still require manual acceptance.
- `nexus` bare command is not on PATH; the Start Menu shortcut is the supported
  entry point in this environment.
- The final v1.0.0 installer must be rebuilt from the final source after manual
  gates; RC.9 artifacts remain immutable.
