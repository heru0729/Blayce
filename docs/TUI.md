# NEXUS CLI Interactive TUI

Date: 2026-12-04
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

The full-screen view has four clear regions:

- Header: NEXUS version, current model, backend, model state, session name,
  discovered model count.
- Conversation: user/assistant turns, basic Markdown and code-block display,
  streaming output, and a scrollable viewport.
- Input box: multi-line buffer, placeholder hints, and the command palette.
- Status bar: state, backend, context usage, RAM, process-local VRAM, CPU, GPU,
  and tokens/sec. Values the platform cannot report are shown as `N/A`; no
  values are estimated. GPU utilization is not exposed by the current portable
  API and is shown as `N/A`.

On first run (and after `/settings welcome reset`) the conversation area shows
a short guide with the model, backend, and next steps. The guide disappears as
soon as the user types or a conversation exists. Its state is stored in
`tui-settings.ini` as `welcome_shown`; it is not stored in the Hub settings.

The layout adapts to small terminals: below 18 rows the header collapses to two
lines, the input box keeps a single visible line, and suggestion panels are
capped so the input and status bar remain visible. `--no-color` removes SGR
sequences while keeping the same structure.

`--plain` uses the same command/generation state but prints lines and avoids
ANSI/raw mode. It is used for SSH-like terminals, redirection, and automated
tests.

## Command discovery and completion

Typing `/` opens a suggestion panel. Suggestions support:

- Prefix and substring matching against commands and arguments, ignoring ASCII
  case.
- Labelled descriptions plus a usage hint such as `/model <name|index|path>`.
- Tab to accept the highlighted completion, Shift+Tab to move backwards,
  Up/Down to move, Enter to accept, Esc to dismiss.
- Argument candidates for existing data only:
  - `/model` lists real `models_*`/`.gguf` files with size, context, and a
    `current` marker.
  - `/backend` lists `auto` plus backends that are actually available.
  - `/session open` and `/session delete` list real saved session files with
    message count, size, and last-modified time.
  - `/settings backend` lists `auto|cpu|vulkan`; `/settings welcome` offers
    `reset`.
- A localized "no matching commands/candidates" message when nothing matches.

`Ctrl+P` opens the command palette. The palette searches the same command list
with live filtering, and Enter runs the highlighted command. Opening a palette
or a suggestion panel never loads a model or starts inference.

Typing an exact argument (for example `demo` after `/session delete`) closes
the argument panel so Enter can submit the command instead of re-accepting the
same candidate.

## Commands

| Command | Behavior |
|---|---|
| `/help` | categorized help: start, input, models, sessions, runtime, other |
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
| `/settings [threads\|context\|max-tokens\|backend\|welcome\|save]` | show/change settings |
| `/benchmark` | one measured 16-token run on the loaded engine |
| `/cancel` | request cancellation while generating |

Invalid commands and arguments are reported without leaving the TUI.

In the interactive TUI, `/session delete` asks for confirmation before removing
a file. In `--plain` mode the command keeps the existing immediate-delete
behavior so scripted tests and pipelines are unchanged.

## Keys

- Enter: send; when a suggestion panel is open, accept the highlighted item.
- Shift+Enter: newline on Windows Console/Windows Terminal. On terminals that
  cannot distinguish Shift+Enter, Ctrl+J is the newline fallback.
- Ctrl+P: open/close the command palette.
- Ctrl+C: stop generation (or clear the input / close the palette when idle).
- Ctrl+D: exit when input is empty.
- Ctrl+L: clear and redraw the screen.
- Up/Down: candidate navigation when a panel is open, otherwise input history.
- Shift+Tab: move to the previous candidate.
- PgUp/PgDn: scroll the chat viewport.
- Tab: accept a candidate, or complete a command/argument when no panel is open.
- Esc: close the palette or suggestion panel; with no panel open, clear
  transient info lines.

During Japanese IME composition the TUI ignores `VK_PROCESSKEY` records, so the
Enter that confirms a conversion candidate is not treated as "send". Terminals
that cannot report composition state at all can use Shift+Enter/Ctrl+J for
newlines and verify the composed text before pressing Enter.

The Windows full-screen TUI uses the normal console input mode
(`ENABLE_WINDOW_INPUT`, without `ENABLE_VIRTUAL_TERMINAL_INPUT`) so
`ReadConsoleInputW` retains `SHIFT_PRESSED` and Ctrl state. Enabling VT input
made Shift+Enter indistinguishable from Enter in Windows Terminal. ConPTY
verification still passes with the normal mode.

The terminal is restored on normal exit, `/exit`, and unexpected exceptions,
including the cursor visibility and the alternate screen. A crash that kills the
process without running destructors cannot be recovered by the TUI itself.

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

- `nexus_cli_tui_tests` (12 tests): option/command parsing, session
  save/load/corrupt handling, plain/screen rendering, first-run guide,
  suggestion panels, no-color, small terminals, long conversations, and
  Japanese text preservation.
- `scripts/verify-cli-tui.ps1`: help, plain startup, ANSI-free mode, model
  listing/loading, streaming generation, session save/open/rename/delete,
  commands, Japanese input, cancellation, JSON, stdin, invalid arguments, and
  legacy no-argument behavior.
- `scripts/verify-tui-ux.py`: optional ConPTY state-machine acceptance using
  `pywinpty` and `pyte` (not bundled). It drives `/` suggestions, Tab and
  Shift+Tab, Up/Down, Enter, Esc, no-match text, `Ctrl+P` palette filtering and
  acceptance, model picker argument completion, backend/session/settings
  candidates, session save/open/delete confirmation (cancel and confirm), a
  40x12 no-color terminal, and checks that no SGR color sequences are emitted.
- `scripts/verify-tui-conpty.py`: optional ConPTY acceptance for full-screen
  startup, `/help` + Enter, prompt submission, streamed completion with stats,
  and `/exit`.
- Windows CPU/Vulkan and Linux builds.

Manual / hardware-dependent:

- Real Windows Terminal / PowerShell / legacy Console visual acceptance.
- Physical per-monitor DPI and resize during active streaming.
- Narrator/accessibility announcements.
- Japanese IME composition/candidate behavior, including whether the candidate
  window overlaps the input box.
- SSH/remote terminal key differences (Shift+Enter detection is terminal
  dependent; Ctrl+J fallback).
- Long-session scrollback ergonomics and mouse selection/copy.

The automated ConPTY scripts validate the state machine and the Windows input
path, not a human visual/IME acceptance. Use them as regression checks before
the manual items above.

## Current development verification (2026-12-04)

- CTest: 220/220 passed.
- `nexus_cli_tui_tests`: 12/12 passed.
- `scripts/verify-tui-ux.py`: 35/35 checks passed on Windows Terminal ConPTY.
- `scripts/verify-tui-conpty.py`: 4/4 passed, including streaming completion.
- ASAN/UBSAN (`build-asan-clang64-full`): TUI unit tests 12/12, the 35-check UX
  run, and the 4-check ConPTY run passed with no sanitizer report.
- `scripts/verify-cli-tui.ps1`: PASS, including plain mode, sessions, Japanese
  input, cancellation, JSON, and legacy no-argument behavior.
- Installed development CLI
  `%LOCALAPPDATA%\Programs\NEXUS\nexus.exe` was replaced with the
  `build-verify-vk` binary after a backup in `%TEMP%`; SHA-256
  `ADE57C977EE1FD03F75FC29A6D9BFC2208BE6068B883A45E4B4DBD367435DA3A`.
  RC.7/RC.8/RC.9 artifacts, `dist/stage`, user data, and tags were not changed.

These are automated results only. Japanese IME, Narrator, legacy Console,
physical DPI transitions, mouse selection, and SSH remain manual.
