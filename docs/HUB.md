# NEXUS Hub

NEXUS Hub is the native Windows desktop application for NEXUS 1.0.0-rc.6. It links
`nexus_runtime` directly. No localhost inference server and no external GUI
toolkit are required.

## Tabs

### Chat

- Select a GGUF model discovered in the configured models directory.
- Load with backend `Auto`, `CPU only`, or `Vulkan (require GPU)`.
- `GPU layers` 0 uses automatic placement; a positive value forces a hybrid
  split (reduced if it does not fit).
- Threads, context, temperature, top-p, max tokens and seed are editable.
- Generation streams tokens on a worker thread; the UI stays responsive.
- `Stop` cancels between tokens. The result reports finish reason, TTFT,
  prefill/decode time, throughput and KV bytes.
- `Save Chat` writes the transcript to
  `%LOCALAPPDATA%\NEXUS\conversations\<timestamp>.txt`.
- `Copy Reply` copies the last generated reply; `Regenerate` re-runs the last
  prompt (it appends a new turn to the transcript).
- `Edit Last` puts the last prompt back in the editor; `Copy Code` copies the
  contents of fenced code blocks from the last reply.
- Keyboard: `Ctrl+Enter` sends from the prompt editor, `Escape` requests stop,
  and standard Tab focus navigation remains available.
- System-DPI-aware manifest and layout scaling; per-monitor DPI transitions and
  visual acceptance remain a manual check.
- Basic Markdown styling is applied when generation completes: headings, bold
  spans, inline code, and fenced code blocks use RichEdit character formats.
  Raw Markdown markers remain in the saved transcript; this is not a full HTML
  renderer.
- The `History` tab lists saved conversations, supports Open, Delete, and New
  Chat, and automates navigation/open/delete checks (`HubUiTest`).
- The latest conversation is also written atomically to `last-chat.txt`.

### Models

- Lists `.gguf` files in the models directory with size, architecture,
  quantization summary and structural readiness.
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
- CPU temperature is shown as unavailable (no supported sensor API is wired)

The page refreshes every two seconds while visible.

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
- Settings are stored atomically at `%LOCALAPPDATA%\NEXUS\settings.ini`.
- `NEXUS_HUB_DATA_DIR` can override the data directory for portable/testing use.
- First launch shows a setup prompt and opens Settings.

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

## Known Hub limitations

- Full Markdown/HTML rendering is not implemented. The transcript applies
  basic RichEdit styling to headings, bold spans, inline code, and fenced code
  blocks; raw markers stay in saved text. Message edit is limited to loading
  the last prompt.
- No conversation export beyond plain-text save, and no virtualized transcript
  for extremely long chats.
- No theme switcher.
- Download manager handles direct URLs only; no model search/catalog.
- Pause/resume depends on server Range support; otherwise the download restarts.
- No model checksum verification except optional download SHA-256.
- GPU quantized weights use direct packed storage; activations remain F32. See
  `docs/VULKAN_BACKEND.md`.
- No installer auto-update.
