# NEXUS Interactive CLI (historical)

> **Status update (2026-12-14): the interactive terminal UI was removed in
> the GUI-first transition.** The general-user interface is now the Web GUI
> served by `nexus-server` (see [`gui/README.md`](../gui/README.md)); start
> it with `nexus server --model <file.gguf>` and open
> http://127.0.0.1:8080/. Running `nexus` with no arguments prints usage
> plus GUI launch guidance. The `nexus` CLI keeps developer/administrator
> commands only (info/status/doctor/config/runtime/models/generate/
> benchmark/server/update/uninstall). The rest of this document describes
> the removed interactive CLI and is kept as historical record; features
> that have no GUI equivalent yet are listed as unported in
> `gui/README.md`.

Date: 2026-12-04
Status: historical (removed 2026-12-14).

`nexus` is the interactive terminal front end to the NEXUS Runtime and the
primary NEXUS interface. It uses the same Runtime API as the non-interactive
CLI commands.

## Launch

```powershell
nexus                         # CLI when stdin/stdout are an interactive console
nexus --plain             # line-oriented fallback for pipes/dumb terminals
nexus --model model.gguf  # load a model at startup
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
| `--no-prefix-cache` | disable CPU prompt-prefix reuse (control runs) |
| `--width N`, `--height N` | fixed render size (testing/embedded use) |
| `--cancel-after-first-token` | test hook for cancellation |

## Layout

The full-screen view follows OpenCode's session layout. The docked sidebar is
42 columns wide (36-72 range), uses a raised dark surface with 2-column
horizontal padding, a session title, a flat menu, and a recent-sessions list;
it appears at 120+ columns and can be toggled (`Ctrl+X B`) or focused
(`Ctrl+B`). The conversation uses a session header (`NEXUS CLI · # title` with
right-aligned context), tabs, and a scrollable transcript. User prompts are
raised blocks with a heavy left rule and padding; assistant replies are plain
Markdown with a 3-column indent. The prompt is a separate left-ruled surface
with a metadata row (`Build · model · backend`) and an interrupt/shortcut
footer. Colors follow OpenCode's dark "opencode" theme (`#080808` base,
`#141414` raised, `#ffffff` text, `#808080` muted, `#7699fe` accent, green
success, red error, amber warning) mapped to the xterm-256 palette for
compatibility. The status bar under the input keeps measured Runtime values.
`Ctrl+X B` toggles the sidebar; narrow terminals hide it and keep every action
available through `/` and `Ctrl+X` chords.

Session tabs keep independent conversations. `Ctrl+N` (or `/new`) opens a new
tab, `Ctrl+X L` opens the session picker, and the tab row truncates with a
`+N more` marker when it no longer fits.

On first run (and after `/settings welcome reset`) the conversation area shows
a short guide with the model, backend, local/catalog model counts, recommended
catalog model, working directory, and next steps. The guide disappears as soon
as the user types or a conversation exists. Its state is stored in
`cli-settings.ini` as `welcome_shown`.

The layout adapts to small terminals and wide terminals: from 40 to 200
columns the renderer keeps every row inside the terminal width, wraps long
words/URLs and CJK text by display width, and hides the sidebar below 120
columns. Under 60 columns the status line switches to a compact `RAM · Ctx`
form instead of truncating five fields. Runtime notices (model load, catalog
guidance, errors) are shown in a small band above the composer, never inside
the assistant's answer. Below 18 rows the header collapses to two lines, the
input keeps its single visible line, and suggestion panels are capped so the
input and status bar remain visible. `--no-color` removes SGR sequences while
keeping the same structure.

Markdown blocks are rendered explicitly: headings lose their leading `#` and
use a `▌` marker, `-`/`*`/`+` bullets become `•`, block quotes use `│`, rules
become horizontal lines, inline emphasis/backticks are removed, and fenced
code keeps a `│` gutter with its original indentation. Control sequences and
non-printing bytes in model output are stripped before rendering. Generation
completion details (finish reason, token count, tok/s) are written to
`nexus-cli.log` and the status bar, not appended to the answer; model-load and
other runtime notices sit in a separate band above the composer.

`--plain` uses the same command/generation state but prints lines and avoids
ANSI/raw mode. It is used for SSH-like terminals, redirection, and automated
tests.

The full-screen renderer produces a complete frame for testability, but the
terminal writer compares it with the previous frame and writes only changed
rows. Idle frames therefore do not clear the screen. A resize, `Ctrl+L`, or a
color-mode change forces a full redraw. The input caret remains a drawn block
inside the input box; the real terminal cursor is hidden only while the
alternate screen is active.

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

`Ctrl+P` opens the command palette. The palette uses fuzzy subsequence matching
against command names and descriptions, and Enter runs the highlighted command.
Opening a palette or a suggestion panel never loads a model or starts inference.

Typing an exact argument (for example `demo` after `/session delete`) closes
the argument panel so Enter can submit the command instead of re-accepting the
same candidate.

## Commands

| Command | Behavior |
|---|---|
| `/help` | categorized help: start, input, models, sessions, agents, runtime, other |
| `/exit`, `/quit` | leave the CLI |
| `/model [index\|name\|path]` | list local models and runtime-supported catalog candidates, or load a local model |
| `/new` | start a new session in a new tab (current tab is kept) |
| `/undo`, `/redo` | revert or restore the last conversation turn (per tab) |
| `/agent [show\|plan\|build]` | show or change the agent mode |
| `/attach [path...\|list\|clear]` | include file contents in the next message (max 8 files) |
| `/write <path> <text>` | create a file relative to the working directory (Build mode only) |
| `/commands` | list every command and key binding |
| `/session [show\|new\|save\|open\|rename\|delete\|list]` | session management |
| `/sessions` | list saved sessions |
| `/clear` | clear the conversation |
| `/copy` | copy the last NEXUS reply to the clipboard (Windows) |
| `/history` | print the current conversation |
| `/stats` | last TTFT/decode/tokens/sec and context/KV |
| `/hardware` | CPU, RAM, DXGI VRAM, Vulkan device |
| `/backend [auto\|cpu\|vulkan]` | show/set backend preference |
| `/lang [list\|auto\|ja\|en\|ko\|zh\|fr\|de\|es]` | show/set the shared answer language |
| `/catalog [list\|search\|recommend\|info\|download]` | verified reference models, estimated fit, and copyable download/import commands |
| `/settings [threads\|context\|max-tokens\|backend\|agent\|sidebar\|welcome\|save]` | show/change settings |
| `/benchmark` | one measured 16-token run on the loaded engine |
| `/cancel` | request cancellation while generating (also drops queued messages) |

`/models` is intentionally not a command: `/model` covers model selection and
shows both local and catalog candidates.

Invalid commands and arguments are reported without leaving the CLI.

In the interactive CLI, `/session delete` asks for confirmation before removing
a file. In `--plain` mode the command keeps the existing immediate-delete
behavior so scripted tests and pipelines are unchanged.

### Agent modes

`/agent plan` is read-only: the system prompt asks for analysis and a
step-by-step plan, and `/write` is refused. `/agent build` additionally allows
`/write` to create files under the working directory. NEXUS never executes
code, tests, or shell commands by itself in either mode; `Shift+Tab` toggles
the mode, and the choice is persisted in `cli-settings.ini`.

### Attachments and queued messages

`/attach <path>` reads up to 8 files (8 KiB each) and prefixes the next message
with their contents. `/attach clear` removes them. Sending while a generation
is running queues the message; it runs automatically after the current one
finishes, and `/cancel` stops both the generation and the queue.

## Models and defaults

The CLI separates two lists:

- **Local models** are GGUF files found under the configured models directory.
  Only these can be loaded with `/model`.
- **Catalog candidates** are verified references from
  `shared/model_catalog.cpp`. They show family, quantization, size, estimated
  fit, and Runtime support. They are not downloaded automatically.

`/model` (or `Ctrl+X M`) shows both lists. Catalog entries are clearly labelled
`(not downloaded)` and their completion opens `/catalog info <n>`. `/catalog
download <n>` shows the verified source page, quantization, target directory,
and the `nexus models import` step. It does not start a network transfer or
pretend the repository page is a direct file URL.

On startup the CLI selects, in order:

1. an explicit `--model` path;
2. the saved `last_model` if the file still exists;
3. a recommended local model (Qwen2 under 2 GiB first, then any loadable local
   file);
4. otherwise it stays unloaded and shows the recommended catalog model plus
   import guidance.

A successful load writes `last_model` to `cli-settings.ini`, so the choice is
restored on the next start. If the saved model was deleted, the CLI falls back
to another local model instead of trying to load a missing file.

The default system prompt asks for concise answers, one code block when code is
requested, and no unrequested multi-language examples. Japanese is preferred
when the request language is ambiguous. The user can still override the answer
language with `/lang` or an explicit request in a message.

## Keys

- Enter: send; when a suggestion panel is open, accept the highlighted item.
- Shift+Enter: newline on Windows Console/Windows Terminal. On terminals that
  cannot distinguish Shift+Enter, Ctrl+J is the newline fallback.
- Ctrl+P: open/close the command palette (fuzzy filtering).
- Ctrl+N: new session tab.
- Ctrl+O: recent sessions (`/session open` candidates).
- Ctrl+B: focus/unfocus the sidebar (wide terminals); Up/Down move, Enter
  activates, Esc returns to the composer.
- Ctrl+X chords: `B` sidebar on/off, `M` model picker, `L` session picker,
  `A` agent picker, `T` terminal status note (NEXUS has no built-in terminal).
- Shift+Tab: toggle the agent mode when no panel is open; otherwise previous
  candidate.
- Ctrl+C: stop generation and drop queued messages (or clear the input / close
  the palette when idle).
- Ctrl+D: exit when input is empty.
- Ctrl+L: clear and redraw the screen.
- Up/Down: candidate navigation when a panel is open, otherwise input history.
- PgUp/PgDn: scroll the chat viewport.
- Mouse wheel: scroll three lines (Windows console input mode; terminal-level
  selection remains available in Windows Terminal).
- Tab: accept a candidate, or complete a command/argument when no panel is open.
- Esc: close the palette or suggestion panel (also cancels a pending Ctrl+X
  chord); with no panel open, clear transient info lines.

Enter on a bare command such as `/lang` or `/model` runs the command instead of
silently accepting its first argument candidate. Enter on a partial argument
still accepts the highlighted candidate.

During Japanese IME composition the CLI ignores `VK_PROCESSKEY` records, so the
Enter that confirms a conversion candidate is not treated as "send". Terminals
that cannot report composition state at all can use Shift+Enter/Ctrl+J for
newlines and verify the composed text before pressing Enter.

The Windows full-screen CLI uses the normal console input mode
(`ENABLE_WINDOW_INPUT`, without `ENABLE_VIRTUAL_TERMINAL_INPUT`) so
`ReadConsoleInputW` retains `SHIFT_PRESSED` and Ctrl state. Enabling VT input
made Shift+Enter indistinguishable from Enter in Windows Terminal. ConPTY
verification still passes with the normal mode.

The terminal is restored on normal exit, `/exit`, and unexpected exceptions,
including the cursor visibility and the alternate screen. A crash that kills the
process without running destructors cannot be recovered by the CLI itself.

## Context planning and prefix reuse

Before each generation the CLI asks the shared Context Manager for a plan using
exact token counts from the active model tokenizer:

- below 60%: send all turns;
- 60-75%: warning;
- 75-85%: preparation notice;
- 85-95%: compress;
- 95% or over: rebuild.

Compression keeps a contiguous recent window and builds an extractive summary
of removed turns (explicit constraints, decisions, TODOs, first/last user turn).
The original messages are never deleted or rewritten; only the request is
compressed. The summary is labelled as extractive. If the current message plus
`--max-tokens` alone exceeds the context, the CLI refuses before generation and
restores the input so it can be shortened.

The Runtime reuses an identical prompt prefix from the previous generation on CPU and full-GPU Vulkan. Hybrid placement falls back to a full prefill.
`/stats` reports `Prefix cache: reused N / prefill M`, and the status bar shows
`Cache: N%`. Prefix reuse is cleared on cancellation, model change, or explicit
`Engine::clear_prefix_cache()`. Use `--no-prefix-cache` for a control run.

`/hardware` shows measured CPU/RAM/GPU data and, when a model is loaded, an
advisory `Recommendation (estimated)` for threads/backend/context/GPU layers.
Manual `/settings` and `/backend` values are preserved; the plan is not applied
automatically.

## Sessions

Conversation files are stored under:

```text
%LOCALAPPDATA%\NEXUS\conversations\<name>.txt
%LOCALAPPDATA%\NEXUS\conversations\last-chat.txt
```

The text format is `You:` / `NEXUS:` turns. Writes use a temporary file and
rename. A malformed line is shown as informational text rather than crashing.

`NEXUS_DATA_DIR` is retained as a compatibility override for the data
directory. The CLI stores its settings in `cli-settings.ini` and migrates
existing `cli-settings.ini` values when present.

The preferred answer language is stored in
`%LOCALAPPDATA%\NEXUS\preferences.ini` (`response_language=auto|ja|en|ko|zh|fr|de|es`).
The `/lang` command changes this preference.

Language priority is: explicit request in the current message, an earlier
explicit request in the same conversation, the saved preference, then automatic
follow-the-input. The instruction is appended to the existing system prompt and
uses the model's detected chat template; template delimiters are unchanged.
Model compliance is not guaranteed and is not claimed as measured.

Startup diagnostics are appended to `%TEMP%\nexus-cli.log`; set
`NEXUS_CLI_LOG` to choose another path. The log records TTY/plain mode, terminal
initialization, dimensions, model load result, backend, and fatal exceptions.

## Architecture boundary

- The CLI links only the public `nexus_runtime` API (`Engine`, `Tokenizer`,
  `GgufParser`, `run_benchmark`, system metrics) plus the small
  `nexus_shared` library for answer language, context formatting, and the
  reference catalog.
- Inference, cancellation, KV management, and sampling stay in the Runtime.
- Prefill cancellation is checked before prefill and between prefill chunks, in
  addition to the existing between-token decode checks. A single blocking GPU
  dispatch still cannot be interrupted inside the driver call.
- CLI rendering/input is in `cli/src/tui.cpp`.
- Cancellation is passed through `Engine::generate`'s atomic flag and callback.

## Testing

- `nexus_shared_tests`: language parsing, context formatting, catalog status.
- (Historical, removed 2026-12-14) `nexus_cli_tui_tests` and
  `scripts/verify-cli-tui.ps1` covered the interactive CLI; both were
  deleted with `cli/src/tui.cpp`. CLI smoke coverage now lives in CTest
  (`CliNoArgsHelp`, `CliStatus`, `CliDoctor`, etc.).
- Windows CPU/Vulkan and Linux builds, ASAN/UBSAN, and coverage.

Manual / hardware-dependent:

- Real Windows Terminal / PowerShell / legacy Console visual acceptance.
- Physical per-monitor DPI and resize during active streaming.
- Narrator/accessibility announcements.
- Japanese IME composition/candidate behavior.
- SSH/remote terminal key differences.

## Verification (2026-12-08)

- Windows product CTest: **310/310 PASS**.
- Linux CPU: **254/254**; Linux ASAN/UBSAN: **254/254**.
- Coverage: **64.68% total**, gate PASS.
- PowerShell 5.1 and PowerShell 7.7 distribution verifiers: PASS.
- scripts/verify-cli-tui.ps1: PASS, including plain mode, sessions, Japanese
  input, cancellation, JSON, and stdin.
- Real Qwen2.5-1.5B Q4_K_M inference: CPU and Vulkan PASS.

Manual acceptance remains for physical IME/Narrator/DPI, legacy Console, SSH
key differences, and visual review on a clean Windows 11 machine.
