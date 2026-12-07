# NEXUS CLI Interactive TUI

Date: 2026-12-04
Status: primary interactive interface.

`nexus tui` is the interactive terminal front end to the NEXUS Runtime and the
primary NEXUS interface. It is independent of the legacy Hub GUI and of the
non-interactive CLI commands; both use the same Runtime API.

## Launch

```powershell
nexus                         # TUI when stdin/stdout are an interactive console
nexus tui                     # explicit TUI
nexus chat                    # alias for tui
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
| `--no-prefix-cache` | disable CPU prompt-prefix reuse (control runs) |
| `--width N`, `--height N` | fixed render size (testing/embedded use) |
| `--cancel-after-first-token` | test hook for cancellation |

## Layout

The full-screen view has five clear regions:

- Sidebar (wide terminals, 90+ columns): New Chat, Models, Agents, Settings,
  Help, and recent sessions. Press `Ctrl+B` to focus it, use `Up`/`Down` to
  move, `Enter` to activate, and `Esc` to return to the composer. Narrow
  terminals hide the sidebar and keep all commands available through `/`.
- Header: NEXUS version, current model, backend, model state, session name,
  discovered model count.
- Conversation: user/assistant turns with one role prefix per message,
  continuation lines indented, fenced code blocks preserved with original
  indentation and a subtle `│` marker, streaming output, and a scrollable
  viewport.
- Input box: multi-line buffer, placeholder hints, and the command palette.
- Status bar: state, backend, exact context usage (tokens used / maximum and
  percentage), preferred answer language, prefix-cache hit rate, RAM,
  process-local VRAM, CPU, GPU, and tokens/sec. Context counts come from the
  Runtime tokenizer and generation statistics, not a character estimate. At 90%
  or more the meter adds `near limit`. Values the platform cannot report are
  shown as `N/A`; GPU utilization is not exposed by the current portable API and
  is shown as `N/A`.

On first run (and after `/settings welcome reset`) the conversation area shows
a short guide with the model, backend, local/catalog model counts, recommended
catalog model, working directory, and next steps. The guide disappears as soon
as the user types or a conversation exists. Its state is stored in
`tui-settings.ini` as `welcome_shown`; it is not stored in the Hub settings.

The layout adapts to small terminals: below 18 rows the header collapses to two
lines, the input box keeps a single visible line, and suggestion panels are
capped so the input and status bar remain visible. `--no-color` removes SGR
sequences while keeping the same structure.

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
| `/model [index\|name\|path]` | list local models and runtime-supported catalog candidates, or load a local model |
| `/models` | list local models and catalog candidates separately |
| `/session [show\|new\|save\|open\|rename\|delete\|list]` | session management |
| `/session [show\|new\|save\|open\|rename\|delete\|list]` | session management |
| `/sessions` | list saved sessions |
| `/clear` | clear the conversation |
| `/history` | print the current conversation |
| `/stats` | last TTFT/decode/tokens/sec and context/KV |
| `/hardware` | CPU, RAM, DXGI VRAM, Vulkan device |
| `/backend [auto\|cpu\|vulkan]` | show/set backend preference |
| `/lang [list\|auto\|ja\|en\|ko\|zh\|fr\|de\|es]` | show/set the shared answer language |
| `/catalog [list\|search\|recommend\|info\|download]` | verified reference models, estimated fit, and copyable download/import commands |
| `/settings [threads\|context\|max-tokens\|backend\|welcome\|save]` | show/change settings |
| `/benchmark` | one measured 16-token run on the loaded engine |
| `/cancel` | request cancellation while generating |

Invalid commands and arguments are reported without leaving the TUI.

In the interactive TUI, `/session delete` asks for confirmation before removing
a file. In `--plain` mode the command keeps the existing immediate-delete
behavior so scripted tests and pipelines are unchanged.

## Models and defaults

The TUI separates two lists:

- **Local models** are GGUF files found under the configured models directory.
  Only these can be loaded with `/model`.
- **Catalog candidates** are verified references from
  `shared/model_catalog.cpp`. They show family, quantization, size, estimated
  fit, and Runtime support. They are not downloaded automatically.

`/model` and `Ctrl+O` show both lists. Catalog entries are clearly labelled
`(not downloaded)` and their completion opens `/catalog info <n>`. `/catalog
download <n>` shows the verified source page, quantization, target directory,
and the `nexus models import` step. It does not start a network transfer or
pretend the repository page is a direct file URL.

On startup the TUI selects, in order:

1. an explicit `--model` path;
2. the saved `last_model` if the file still exists;
3. a recommended local model (Qwen2 under 2 GiB first, then any loadable local
   file);
4. otherwise it stays unloaded and shows the recommended catalog model plus
   import guidance.

A successful load writes `last_model` to `tui-settings.ini`, so the choice is
restored on the next start. If the saved model was deleted, the TUI falls back
to another local model instead of trying to load a missing file.

The default system prompt asks for concise answers, one code block when code is
requested, and no unrequested multi-language examples. Japanese is preferred
when the request language is ambiguous. The user can still override the answer
language with `/lang` or an explicit request in a message.

## Keys

- Enter: send; when a suggestion panel is open, accept the highlighted item.
- Shift+Enter: newline on Windows Console/Windows Terminal. On terminals that
  cannot distinguish Shift+Enter, Ctrl+J is the newline fallback.
- Ctrl+P: open/close the command palette.
- Ctrl+O: open the model picker (`/model` with local + catalog candidates).
- Ctrl+R: open recent sessions (`/session open` candidates).
- Ctrl+B: focus/unfocus the sidebar (wide terminals); Up/Down move, Enter
  activates, Esc returns to the composer.
- Ctrl+C: stop generation (or clear the input / close the palette when idle).
- Ctrl+D: exit when input is empty.
- Ctrl+L: clear and redraw the screen.
- Up/Down: candidate navigation when a panel is open, otherwise input history.
- Shift+Tab: move to the previous candidate.
- PgUp/PgDn: scroll the chat viewport.
- Mouse wheel: scroll three lines (Windows console input mode; terminal-level
  selection remains available in Windows Terminal).
- Tab: accept a candidate, or complete a command/argument when no panel is open.
- Esc: close the palette or suggestion panel; with no panel open, clear
  transient info lines.

Enter on a bare command such as `/lang` or `/model` runs the command instead of
silently accepting its first argument candidate. Enter on a partial argument
still accepts the highlighted candidate.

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

## Context planning and prefix reuse

Before each generation the TUI asks the shared Context Manager for a plan using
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
`--max-tokens` alone exceeds the context, the TUI refuses before generation and
restores the input so it can be shortened.

The Runtime reuses an identical prompt prefix from the previous generation on CPU and full-GPU Vulkan. Hybrid placement falls back to a full prefill.
`/stats` reports `Prefix cache: reused N / prefill M`, and the status bar shows
`Cache: N%`. Prefix reuse is cleared on cancellation, model change, or explicit
`Engine::clear_prefix_cache()`. Use `--no-prefix-cache` for a control run.

`/hardware` shows measured CPU/RAM/GPU data and, when a model is loaded, an
advisory `Recommendation (estimated)` for threads/backend/context/GPU layers.
Manual `/settings` and `/backend` values are preserved; the plan is not applied
automatically.

## Sessions and legacy Hub interoperability

The TUI uses the same data directory as the legacy Hub:

```text
%LOCALAPPDATA%\NEXUS\conversations\<name>.txt
%LOCALAPPDATA%\NEXUS\conversations\last-chat.txt
```

The text format is `You:` / `NEXUS:` turns, so the Hub History page can open TUI
sessions and the TUI can open Hub conversations. Writes use a temporary file and
rename. A malformed line is shown as informational text rather than crashing.

`NEXUS_HUB_DATA_DIR` overrides the data directory for portable/testing use.
The TUI stores its own `tui-settings.ini`; it reads the Hub `settings.ini` for
models/last-model defaults but does not rewrite the Hub file.

The preferred answer language is shared through
`%LOCALAPPDATA%\NEXUS\preferences.ini` (`response_language=auto|ja|en|ko|zh|fr|de|es`).
The TUI `/lang` command and the Hub Settings selector write the same file, so a
choice made in one client is visible in the other. This is intentionally
separate from the Hub UI language (`settings.ini language=auto|en|ja`).

Language priority is: explicit request in the current message, an earlier
explicit request in the same conversation, the saved preference, then automatic
follow-the-input. The instruction is appended to the existing system prompt and
uses the model's detected chat template; template delimiters are unchanged.
Model compliance is not guaranteed and is not claimed as measured.

Startup diagnostics are appended to `%TEMP%\nexus-tui.log`; set
`NEXUS_TUI_LOG` to choose another path. The log records TTY/plain mode, terminal
initialization, dimensions, model load result, backend, and fatal exceptions.

## Architecture boundary

- The TUI links only the public `nexus_runtime` API (`Engine`, `Tokenizer`,
  `GgufParser`, `run_benchmark`, system metrics) plus the small
  `nexus_shared` library for answer language, context formatting, and the
  reference catalog.
- Inference, cancellation, KV management, and sampling stay in the Runtime.
- Prefill cancellation is checked before prefill and between prefill chunks, in
  addition to the existing between-token decode checks. A single blocking GPU
  dispatch still cannot be interrupted inside the driver call.
- TUI rendering/input is in `cli/src/tui.cpp`.
- Hub and TUI share model/session paths, `preferences.ini`, the conversation
  text format, and the catalog; no server or external AI service is required.
- Cancellation is passed through `Engine::generate`'s atomic flag and callback.

## Testing

Automated:

- `nexus_shared_tests` (23 tests): language parsing/priority/persistence,
  context formatting, catalog metadata/search/local matching/fit estimates,
  runtime-support flags, and Qwen2/Gemma2/Phi-3 catalog status.
- `nexus_cli_tui_tests` (20 tests): option/command parsing, session
  save/load/corrupt handling including `last-chat`, escaped role-like lines and
  Markdown headings, plain/screen rendering, multiline/code-block rendering,
  first-run guide, local/catalog model counts, suggestion panels, no-color,
  small terminals, long conversations, Japanese text preservation, and scripted
  plain-mode commands.
- `scripts/verify-cli-tui.ps1`: help, plain startup, ANSI-free mode, model
  listing/loading, streaming generation, session save/open/rename/delete,
  commands, Japanese input, cancellation, JSON, stdin, invalid arguments, and
  legacy no-argument behavior.
- `scripts/verify-tui-ux.py`: optional ConPTY state-machine acceptance using
  `pywinpty` and `pyte` (not bundled), 56 checks: `/` suggestions, Tab and
  Shift+Tab, Up/Down, Enter, Esc, no-match text, `Ctrl+P` palette,
  model/session/backend/settings completion, delete confirmation, `/lang`,
  `/catalog` search/info/recommendation, context compression, nonzero prefix\n  reuse, idle differential redraw, a 40x12
  no-color terminal, and no-SGR checks.
- `scripts/verify-tui-conpty.py`: optional ConPTY acceptance for full-screen
  startup, command input, prompt submission, streamed completion with stats,
  and `/exit`.
- Hub tests: core settings/model-store/filter tests, the black-box `HubUiTest`,
  and `HubSurfaceTest` for the Chat filter, context meter, answer-language
  selector, and preference persistence.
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

- CTest: 250/250 passed.
- `nexus_shared_tests`: 22/22; `nexus_cli_tui_tests`: 13/13.
- `scripts/verify-tui-ux.py`: 57/57 checks passed on Windows Terminal ConPTY.
- `scripts/verify-tui-conpty.py`: 4/4 passed, including streaming completion.
- ASAN/UBSAN (`build-asan-clang64-full`): shared 22/22, TUI 13/13,
  UX 57/57, and ConPTY 4/4 passed with no sanitizer report.
- `scripts/verify-cli-tui.ps1`: PASS, including plain mode, sessions, Japanese
  input, cancellation, JSON, and legacy no-argument behavior.
- Hub: `HubUiTest` 9/9 and `HubSurfaceTest` 1/1.
- Installed development binaries were replaced with the `build-verify-vk`
  builds after a backup in `%TEMP%`:
  - CLI SHA-256 `1FDE33E45DD06391A57631BEC100A2B05C1488F1896CB6B5AA33592FB1233668`
  - Hub SHA-256 `89EE0372A6A7674912699E878F659FFAD6FB7032647FBCDD60E64311F8B56C19`
  - Server SHA-256 `E767C8F01D8CBD4CBFF319F600D7C6D49B3F3B30F12BFCEB46D35085421C644B`
- `%LOCALAPPDATA%\Programs\NEXUS` was added once to the per-user PATH (backup in
  `%TEMP%`); `where.exe nexus` and `nexus --version` resolve. Machine PATH was
  not changed and the installer now contains the same add/remove logic.
- RC.7/RC.8/RC.9 artifacts, `dist/stage`, user data, and tags were not changed.
- The Mistral-7B measurement baseline could not be reproduced because that model
  is not present locally. Only the tiny test model was measured; no Mistral
  before/after speed claim is made.

These are automated results only. Japanese IME, Narrator, legacy Console,
physical DPI transitions, mouse selection, Hub visual whitespace/flash, and SSH
remain manual.
