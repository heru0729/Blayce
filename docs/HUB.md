# NEXUS Hub (legacy)

> **Legacy status.** New NEXUS development is TUI/CLI-first. The Hub is no
> longer built or shipped by default (`NEXUS_BUILD_HUB=OFF`), and it is not part
> of the installer. Its source and tests remain for reference and can be built
> explicitly with `-DNEXUS_BUILD_HUB=ON`. Use `nexus tui` / `nexus chat` or the
> CLI commands in [`CLI_REFERENCE.md`](CLI_REFERENCE.md) instead.

NEXUS Hub is the native Windows desktop application for NEXUS 1.0.0-rc.9. It
links `nexus_runtime` directly. No localhost inference server and no external
GUI toolkit are required for Chat. The separate API Server page can launch the
installed `nexus-server.exe` when a managed endpoint is wanted.

The visual system follows the local `learning/` reference images: one
conversation surface, right-aligned user turns, left-aligned NEXUS replies with
the N mark and name, a fixed composer, and a persistent navigation rail.
Cards, borders, and status text are intentionally limited. See
`docs/ui-redesign/v2/README.md` and `learning/analysis/gui-redesign-v2.md` for
the audit and evidence.

## Tabs

### Chat

- Select a GGUF model discovered in the configured models directory. The model
  name in the composer opens a compact searchable picker with an
  `Import model...` action. The compatibility model combo remains available to
  existing automation, but it is not the primary visual control.
- Load with backend `Auto`, `CPU only`, or `Vulkan (require GPU)`.
- `GPU layers` 0 uses automatic placement; a positive value forces a hybrid
  split (reduced if it does not fit).
- Threads, context, temperature, top-p, max tokens, seed, template and system
  prompt are in the Generation drawer.
- The prompt starts empty. The selected model loads on the first Send; changing
  the model releases the loaded engine and the next Send loads the new model.
- `+` opens a compact attachment menu (file, image, drag/drop). Text/code files
  are capped at 1 MiB and shown as a `name (size)` chip with a remove action.
  Image/vision remains explicitly unsupported.
- Generation streams tokens on a worker thread; the UI stays responsive.
- The conversation is a measured bubble view: user turns are right-aligned
  rounded bubbles; NEXUS replies are left-aligned flat text with a 16 px N mark
  and `NEXUS` label. Consecutive NEXUS messages share the header.
- The conversation viewport scrolls independently. Auto-scroll follows new
  tokens only while the reader is near the bottom.
- `Stop` cancels between tokens, with Runtime prefill checkpoints. Runtime
  finish/TTFT/prefill/decode/KV statistics stay out of the bubble text and are
  retained in the saved transcript and status paths.
- The composer shows context in the bottom runtime line, not inside the reply.
- Hub sends the prior conversation turns through the same shared Context
  Manager as the TUI. At 85% it compresses older turns into a labelled
  extractive summary; the visible transcript and saved file keep the originals.
- Regenerate/Edit remove the last exchange from model history before resending.
  Opening a saved conversation parses `You:`/`NEXUS:` turns back into model
  history. New Chat clears it.
- The finish stats include `cache: N reused / M prefill tokens` in the saved
  transcript.
- The answer-language selector is shared with the CLI TUI through
  `preferences.ini`; explicit language requests in a message take priority.
- `Save Chat` writes the transcript to
  `%LOCALAPPDATA%\NEXUS\conversations\<timestamp>.txt`.
- `Copy Reply` copies the last generated reply; `Regenerate` re-runs the last
  prompt (it appends a new turn to the transcript).
- `Edit Last` puts the last prompt back in the editor; `Copy Code` copies the
  contents of fenced code blocks from the last reply.
- Keyboard: `Enter` sends from the prompt editor, `Shift+Enter` inserts a
  newline, `Escape` requests stop, and standard Tab focus navigation remains
  available. Enter during an active IME composition is passed to the IME and
  does not send.
- System-DPI-aware manifest and layout scaling; per-monitor DPI transitions and
  visual acceptance remain a manual check.
- Basic Markdown styling is applied when generation completes: headings, bold
  spans, inline code, and fenced code blocks use RichEdit character formats.
  Raw Markdown markers remain in the saved transcript; this is not a full HTML
  renderer.
- The `History` tab lists saved conversations, supports Open, Delete, Export,
  and New Chat, and automates navigation/open/delete checks (`HubUiTest`).
- The latest conversation is also written atomically to `last-chat.txt`.

### Models

- Lists `.gguf` files in the models directory with size, architecture,
  quantization summary and structural readiness.
- A search field filters the installed list by name, architecture, or
  quantization. The status line reports the visible/total count.
- `Catalog` toggles the same list to the shared verified reference catalog.
  Columns show name, size, family/quantization, local-possible/reference, and an
  estimated RAM/VRAM fit. Details include developer, parameters, context,
  license, source URL, runtime status, Japanese verification status, and local
  match. `Use in Chat` only selects a locally present match; otherwise it states
  that the GGUF must be downloaded from the source and imported. No catalog
  download is started automatically.
- Selecting a row shows the path, context, layer count, quantization and the
  exact readiness reason from the Runtime.
- `Import...` copies a GGUF file into the models directory.
- `Delete` removes the selected file after confirmation.
- `Use in Chat` selects the model in the Chat tab.
- `Open Folder` opens the models directory.

### Download

The Models tab contains a direct-URL download manager:

- HTTP/HTTPS direct file URLs (for example a Hugging Face GGUF file link).
- Progress bar and byte status.
- Pause keeps a `.part` file; Start resumes with an HTTP Range request when the
  server supports it.
- Cancel removes the partial file.
- Optional SHA-256 verification after download.
- The download is written as `<name>.part` and renamed only after completion
  and checksum verification.

NEXUS does not bundle model files and does not choose a model license for you.
Only download models you are licensed to use.

### Hardware

Read-only, real values only:

- CPU brand, logical/physical cores, SIMD features
- system RAM total/available
- process working set and peak
- Vulkan device name, API version, driver, device-local VRAM, compute queue
- Windows DXGI local VRAM and non-local shared GPU budgets (process usage)
- loaded model backend, GPU layers, weight bytes and KV cache
- `Unload Model` releases the loaded engine; the next Chat Send reloads it
- CPU temperature is shown as unavailable (no supported sensor API is wired)

The page refreshes every two seconds while visible. Unload is disabled while a
generation, import, or benchmark is running.

### Benchmarks

- Model, backend, prompt, generated-token count and run count.
- Runs the Runtime `benchmark_model()` API on a worker thread.
- Reports measured load, TTFT, prefill/decode, prompt and generation tok/s,
  per-run values, means and maximum generation rate.
- Results are appended to `%LOCALAPPDATA%\NEXUS\benchmarks.tsv`.
- History is reloaded at startup and shown in the list. No estimated values
  are presented as measurements.
- The Chat model is unloaded before a benchmark so GPU VRAM is not double
  allocated; reload it in Chat afterward.

### Settings

- Models directory
- Download directory
- Default backend (Auto / CPU / Vulkan)
- Threads (0 = automatic)
- Context length (0 = model metadata)
- Dark or light appearance, persisted across launches
- Language: Auto / English / 日本語, persisted as `language=auto|en|ja`.
  Auto follows the Windows UI language. A changed language is applied after a
  Hub restart and the Settings page states that explicitly.
- Answer language: Auto / Japanese / English / Korean / Chinese / French /
  German / Spanish. This is the model's reply language, shared with the CLI TUI
  through `%LOCALAPPDATA%\NEXUS\preferences.ini`, and is separate from the UI
  language above. It is applied as a system-prompt instruction; compliance is
  not guaranteed.
- Core shell, Chat, Models, Hardware, Benchmarks, Settings, History, and API
  Server labels are localized. Detailed runtime reports and some dynamic
  diagnostics remain in English; model IDs, API paths, and units are not
  translated.
- Settings are stored atomically at `%LOCALAPPDATA%\NEXUS\settings.ini`.
- `NEXUS_HUB_DATA_DIR` can override the data directory for portable/testing use.
  The override accepts Unicode/space paths.
- `NEXUS_HUB_LANG=en|ja` overrides the saved language for automated UI tests
  without rewriting the user's settings.
- First launch shows a TaskDialog with “Start chatting” and “Choose model
  folders” actions.

### API Server

- Start and stop the `nexus-server.exe` shipped beside Hub.
- Select a model, loopback or LAN bind, port, and backend.
- LAN bind requires a non-empty API key; the server also enforces this.
- Generate a 128-bit key from the OS GUID service and copy it to the clipboard.
- Pass the key to the child process through `NEXUS_API_KEY`, not the command
  line, so it does not appear in process listings.
- Show the health, models, completions, and chat-completions endpoint paths.
- The page repeats the ADR 0004 warning: LAN exposure needs a TLS-terminating
  reverse proxy; do not forward the plain HTTP port to the internet.
- Status transitions through Starting / Running / Server stopped, and a
  failed process start is shown as an error.
- The process is stopped when the server is stopped or Hub exits.

## Backend behavior

Hub passes the selected backend to `EngineOptions`:

- `Auto`: full GPU if the F32 model + KV fits in usable VRAM, otherwise hybrid,
  otherwise CPU.
- `CPU only`: no Vulkan initialization.
- `Vulkan`: fails explicitly if Vulkan or VRAM is unavailable rather than
  silently changing backend.

Model files, conversations, benchmark history and settings are local. No
telemetry is sent anywhere. The transcript does not render HTML or execute
links; model output is treated as text and only basic RichEdit styling is
applied.

## Rendering, navigation, and native controls

- The top-level surface is painted into a memory DC in `WM_PAINT` and copied in
  one `BitBlt`; `WM_ERASEBKGND` no longer paints directly to the screen. This
  removes the white erase/flash during page switches.
- `show_tab()` hides every non-target page before showing the target, suspends
  redraw while it updates visibility and layout, then performs one redraw.
- The collapsed sidebar uses the Segoe MDL2 icon font (the same font as the
  expanded rail), centers the glyph, draws a focus border, and provides tooltips
  for every navigation button and the expand/collapse toggle.
- EDIT and RichEdit controls receive the dark/light theme in addition to
  buttons, combos, list views, and progress bars. Client-edge borders and
  scrollbars remain native and are an acknowledged visual/manual item.
- `WM_THEMECHANGED` reapplies control themes without recreating pages.

## Known Hub limitations

- Export copies the selected conversation byte-for-byte to a user-chosen
  `.txt` path; there is no PDF/HTML export.
- Full Markdown/HTML rendering, per-monitor DPI transitions, and a virtualized
  long-chat transcript remain incomplete. Message edit is limited to loading
  the last prompt.
- Japanese localization covers the core UI, but detailed runtime output,
  native file dialogs, and some dynamic diagnostic strings remain English.
  Japanese IME acceptance is still manual.
- The Models page has a Catalog view over the shared verified reference list,
  but catalog downloads require the user to obtain the GGUF from the source URL
  and import it; there is no one-click catalog download. Per-message actions,
  chat bubbles, and multi-agent chat remain incomplete. See
  `docs/UI_UX_AUDIT.md`.
- Download manager handles direct URLs only; no online model search/catalog.
- Pause/resume depends on server Range support; otherwise the download restarts.
- No model checksum verification except optional download SHA-256.
- GPU quantized weights use direct packed storage; activations remain F32. See
  `docs/VULKAN_BACKEND.md`.
- No installer auto-update.
