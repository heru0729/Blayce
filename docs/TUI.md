# NEXUS CLI Interactive TUI

Date: 2026-12-03
Status: development implementation.

`nexus tui` is the interactive terminal front end to the NEXUS Runtime. It is
separate from the Hub GUI and from the non-interactive CLI commands.

## Launch

```powershell
nexus                         # TUI when stdin/stdout are an interactive console
nexus tui                     # explicit TUI
nexus tui --plain             # line-oriented fallback for pipes/dumb terminals
nexus tui --model model.gguf  # load a model at startup
```

`nexus` with no arguments still prints usage when stdin/stdout are redirected, so
existing scripts are not changed.

Useful options:

| Option | Meaning |
|---|---|
| `--model PATH` | load a GGUF at startup |
| `--models-dir DIR` | model discovery directory |
| `--data-dir DIR` | NEXUS data directory |
| `--backend auto\|cpu\|vulkan` | backend preference |
| `--threads N` | CPU threads (0 = auto) |
| `--context N` | context length (0 = model metadata) |
| `--max-tokens N` | generation limit (default 256) |
| `--plain` | no full-screen/raw terminal mode |
| `--no-color` | no ANSI color |
| `--width N`, `--height N` | fixed render size (testing/embedded use) |
| `--cancel-after-first-token` | test hook for cancellation |

## Layout

The full-screen view has:

- Header: NEXUS version, current model, backend, status.
- Chat area: user/assistant messages, basic Markdown and code-block display,
  streaming output, scrollable viewport.
- Input area: multi-line buffer and command input.
- Status bar: CPU, GPU, process-local VRAM budget/usage, RAM, tokens/sec,
  context usage, backend. Values the platform cannot report are shown as `N/A`;
  no values are estimated. GPU utilization is not exposed by the current
  portable API and is shown as `N/A`.

`--plain` uses the same command/generation state but prints lines and avoids
ANSI/raw mode. It is used for SSH-like terminals, redirection, and automated
tests.

## Commands

| Command | Behavior |
|---|---|
| `/help` | show commands and keys |
| `/exit`, `/quit` | leave the TUI |
| `/model [index\|name\|path]` | list or load a model |
| `/models` | list models with architecture, quantization, size, current marker |
| `/session [show\|new\|save\|open\|rename\|delete\|list]` | session management |
| `/sessions` | list saved sessions |
| `/clear` | clear the conversation |
| `/history` | print the current conversation |
| `/stats` | last TTFT/decode/tokens/sec and context/KV |
| `/hardware` | CPU, RAM, DXGI VRAM, Vulkan device |
| `/backend [auto\|cpu\|vulkan]` | show/set backend preference |
| `/settings [threads\|context\|max-tokens\|backend\|save]` | show/change settings |
| `/benchmark` | one measured 16-token run on the loaded engine |
| `/cancel` | request cancellation while generating |

Invalid commands and arguments are reported without leaving the TUI.

## Keys

- Enter: send.
- Shift+Enter: newline on Windows Console/Windows Terminal. On terminals that
  cannot distinguish Shift+Enter, Ctrl+J is the newline fallback.
- Ctrl+C: stop generation (or clear the input when idle).
- Ctrl+D: exit when input is empty.
- Ctrl+L: clear the screen.
- Up/Down: input history.
- PgUp/PgDn: scroll the chat viewport.
- Tab: command, model, and saved-session completion.
- Esc: close transient info.

The Windows full-screen TUI uses the normal console input mode
(`ENABLE_WINDOW_INPUT`, without `ENABLE_VIRTUAL_TERMINAL_INPUT`) so
`ReadConsoleInputW` retains `SHIFT_PRESSED` and Ctrl state. Enabling VT input
made Shift+Enter indistinguishable from Enter in Windows Terminal. ConPTY
verification still passes with the normal mode.

## Sessions and Hub interoperability

The TUI uses the same data directory as the Hub:

```text
%LOCALAPPDATA%\NEXUS\conversations\<name>.txt
%LOCALAPPDATA%\NEXUS\conversations\last-chat.txt
```

The text format is `You:` / `NEXUS:` turns, so the Hub History page can open TUI
sessions and the TUI can open Hub conversations. Writes use a temporary file and
rename. A malformed line is shown as informational text rather than crashing.

`NEXUS_HUB_DATA_DIR` overrides the data directory for portable/testing use.
The TUI stores its own `tui-settings.ini`; it reads the Hub `settings.ini` for
models/backend/last-model defaults but does not rewrite the Hub file.

Startup diagnostics are appended to `%TEMP%\nexus-tui.log`; set
`NEXUS_TUI_LOG` to choose another path. The log records TTY/plain mode, terminal
initialization, dimensions, model load result, backend, and fatal exceptions.

## Architecture boundary

- The TUI links only the public `nexus_runtime` API (`Engine`, `Tokenizer`,
  `GgufParser`, `run_benchmark`, system metrics).
- Inference, cancellation, KV management, and sampling stay in the Runtime.
- TUI rendering/input is in `cli/src/tui.cpp`.
- Hub and TUI share model/session paths and the conversation text format; no
  server or external AI service is required.
- Cancellation is passed through `Engine::generate`'s atomic flag and callback.

## Testing

Automated:

- `nexus_cli_tui_tests`: option/command parsing, session save/load/corrupt
  handling, plain/screen rendering.
- `scripts/verify-cli-tui.ps1`: help, plain startup, ANSI-free mode, model
  listing/loading, streaming generation, session save/open/rename/delete,
  commands, Japanese input, cancellation, JSON, stdin, invalid arguments, and
  legacy no-argument behavior.
- `scripts/verify-tui-conpty.py`: optional ConPTY acceptance using
  `pywinpty` and `pyte` (not bundled). It drives the full-screen TUI, checks
  startup, `/help` + Enter, prompt submission, streamed completion with stats,
  and `/exit`. It uses `ReadConsoleInputW` via a Pseudo Console, so it validates
  the Windows input path but not a specific physical terminal host.
- Windows CPU/Vulkan and Linux builds.
- Phase 1 Windows Terminal automated smoke: startup/header, `/help`, Shift+Enter
  multiline input, Enter submission, Ctrl+C cancellation, and Ctrl+D exit.
- `verify-tui-conpty.py`: 4/4 PASS on the normal console input mode.

Manual / hardware-dependent:

- Real Windows Terminal / PowerShell / legacy Console visual acceptance.
- Physical per-monitor DPI and resize during active streaming.
- Narrator/accessibility announcements.
- Japanese IME composition/candidate behavior.
- SSH/remote terminal key differences (Shift+Enter detection is terminal
  dependent; Ctrl+J fallback).
- Long-session scrollback ergonomics.
