# NEXUS Unified Architecture

Date: 2026-12-04

## Components and responsibilities

```text
+----------------------------- NEXUS Runtime -----------------------------+
| Model Loader | Tokenizer | Chat Template | Prefill | Decode | Sampling    |
| Attention    | KV Cache  | CPU Backend   | Vulkan  | Cancellation          |
| GenerationStats (tokens, TTFT, prefill/decode, cache reuse)              |
+----------------------------------+---------------------------------------+
                                   |
+--------------------------- nexus_shared --------------------------------+
| Preferences (answer language)                                             |
| Context Manager (budget, thresholds, extractive compression)             |
| Context formatting helpers (used/max/percent/near-limit)                  |
| Verified model catalog (metadata, search, fit estimate)                   |
+------------------+------------------+------------------+------------------+
                   |                  |                  |
              NEXUS CLI/TUI       NEXUS Hub GUI      NEXUS API Server
                   |                  |                  |
             sessions/models     sessions/models     one request at a time
```

## Dependency rules

- Only the Runtime performs inference and owns KV/cache state.
- Shared code must not depend on a UI toolkit or Windows.
- CLI/TUI and Hub must not reimplement context budgeting, language priority, or
  catalog metadata; they call `nexus_shared`.
- The API Server uses the Runtime directly and keeps its HTTP/auth layer
  separate from inference.
- Model files, sessions, and preferences stay under `%LOCALAPPDATA%\NEXUS`
  (or `NEXUS_HUB_DATA_DIR` for portable/testing use).

## Request flow (CLI/TUI and Hub)

1. User submits a message.
2. Client resolves the answer language (explicit message > conversation hint >
   saved preference > auto).
3. Client asks `plan_context` with exact token counts from the Runtime
   tokenizer.
4. Client formats the system prompt + summary + selected turns + current
   message with the model's chat template.
5. Client tokenizes the exact formatted prompt and reserves `max_new_tokens`.
   If it still does not fit, the client refuses before generation.
6. Runtime reuses a safe CPU prefix when possible, prefills the suffix, and
   generates with cancellation checks.
7. Client stores the full original conversation; only the request was
   compressed.
8. Stats go back to the status bar/transcript.

## Data and persistence

| Data | Location | Notes |
|---|---|---|
| Hub settings/UI language | `settings.ini` | Existing format preserved |
| Answer language | `preferences.ini` | Shared by CLI/TUI and Hub |
| TUI settings | `tui-settings.ini` | Existing format preserved |
| Conversations | `conversations/*.txt` | Hub/TUI compatible |
| Models | configured models directory | No automatic download |
| Benchmark history | Hub `benchmarks.tsv` | Existing format |

## Concurrency

- One Engine serializes generation with an internal mutex.
- The TUI and Hub each run one generation worker; UI threads are not blocked.
- API Server requests are serialized/limited by its existing pool/rate limits.
- Prefix cache is per Engine and cannot be shared across models/conversations.

## Non-goals in this phase

- External inference runtimes inside NEXUS.
- Distributed inference, P2P, and real multi-GPU (ADR 0003).
- Automatic model downloads.
- Weakening API authentication or TLS guidance (ADR 0004).
