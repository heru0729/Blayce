# NEXUS API Server

`nexus-server` is a local HTTP API process that links the NEXUS Runtime
directly. It does not use a central service and does not wrap an external
inference engine.

## Build

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DNEXUS_ENABLE_VULKAN=ON
cmake --build build --target nexus-server
```

The executable is `build/server/nexus-server.exe`.

## Run

```powershell
.\build\server\nexus-server.exe --open
```

`--model` is optional. Without it, the server reopens the last
successfully loaded model (recorded as `last_model` in
`preferences.ini`, other lines preserved) when that file still exists;
otherwise it starts with no model loaded and generation endpoints
return `503 model_not_loaded` until a model is loaded through the GUI
or `POST /v1/models/load`. An explicit `--model` that fails to load is
still a hard startup error, while a stale remembered model only warns.
`--open` opens the Web GUI in the default browser after a successful
start (Windows `ShellExecute`; elsewhere the URL is printed) and never
opens a browser when startup fails. The installed Start Menu shortcut
"NEXUS" runs `nexus.exe server --open`.

```powershell
.\build\server\nexus-server.exe `
  --model .\models\tinyllama.gguf `
  --host 127.0.0.1 --port 8080 `
  --api-key-file "$env:TEMP\nexus-key.txt" `
  --context 4096 --threads 8 --backend auto
```

- Default host is `127.0.0.1`. LAN access is opt-in from the GUI
  settings (`POST /v1/lan`): when enabled and no `--host` is given, the
  server binds `0.0.0.0` on the next start and non-loopback clients
  must present the generated LAN API key. See "LAN access, statistics,
  backups, and MCP" below.
- Prefer `--api-key-file PATH` or `NEXUS_API_KEY` over `--api-key` so the secret
  does not appear in shell history or process listings.
- LAN bind always requires an API key; `--allow-insecure-lan` is deprecated
  and does not bypass authentication.
- The CLI server owns its model and supports REST load/unload. A server
  constructed with an external `Engine&` keeps the old explicit `501` behavior
  because it does not own the model lifetime.

Model and session options:

```text
--gpu-layers N          0=auto
--prefill-batch N       Runtime prefill batch size
--max-generation-inflight N  concurrent generation slots (default 1)
--generation-queue N     bounded generation wait queue (default 1)
--generation-queue-timeout-ms N  wait limit before 503 (default 2000)
--cors-origin URL        exact browser origin for API Explorer (default off)
--embeddings off|pooled pooled token embeddings (experimental)
--session-dir PATH      persist sessions as JSON files (default: memory only)
--session-max-count N   default 128
--session-max-messages N default 512
--session-max-bytes N   per-session file limit (default 8 MiB)
--no-prefix-cache       disable prefix-cache reuse for measurements
```

## Endpoints

| Method | Path | Notes |
|---|---|---|
| GET | `/health` | open even when an API key is configured |
| GET | `/v1/models` | current model and load state |
| GET | `/v1/models/{id}` | loaded model metadata |
| GET | `/v1/models/{id}/status` | loaded/loading/unloaded/error state, progress, backend, KV |
| POST | `/v1/models/load` | `{"path":"..."}`; starts a background load, returns 202 |
| POST | `/v1/models/unload` | drops the current model; in-flight requests keep a safe snapshot |
| POST | `/v1/models/load/cancel` | cooperative cancel request for an active load |
| GET | `/v1/node` | runtime/GPU/RAM descriptor plus API/session settings |
| GET | `/metrics` | Prometheus text metrics (requires the API key when configured) |
| POST | `/v1/completions` | text completion |
| POST | `/v1/chat/completions` | multi-turn chat, tool calls, structured output |
| POST | `/v1/embeddings` | experimental pooled token embeddings; explicit opt-in |
| POST | `/v1/sessions` | create a session |
| GET | `/v1/sessions` | list sessions |
| GET | `/v1/sessions/{id}` | session metadata and messages |
| POST | `/v1/sessions/{id}/messages` | append a user/assistant/system message |
| POST | `/v1/sessions/{id}/completions` | continue generation with shared Context planning |
| DELETE | `/v1/sessions/{id}` | delete a session and its file |
| GET | `/v1/saved-conversations` | list saved conversation files (read-only) |
| GET | `/v1/saved-conversations/{file}` | parsed saved conversation messages (read-only) |
| DELETE | `/v1/saved-conversations` | delete all saved conversation `.txt` files in the conversations directory; returns `{"deleted": N, "failed": M}` |
| GET | `/v1/catalog` | builtin model catalog (15 entries); `runtime_supported` marks llama/qwen2 inference support, `recommended` marks Qwen2.5-7B-Instruct, each entry merges its `download` state |
| POST | `/v1/catalog/{id}/download` | start a catalog download: 202 started, 200 already installed, 409 another download active, 404 unknown id, 501 unsupported platform |
| GET | `/v1/catalog/{id}/download` | download state: `idle`/`downloading`/`verifying`/`completed`/`failed`/`cancelled`/`already_installed`, with `bytes_downloaded`, `total_bytes`, `percent`, `error`, `path` |
| DELETE | `/v1/catalog/{id}/download` | cooperative cancel of the active download (202; 409 when none active). `POST .../download/cancel` is an alias |
| GET | `/v1/installed-models` | `.gguf` files in the models directory with size, GGUF `general.architecture`, and `support` (`supported`/`unsupported`/`unknown`) |
| GET | `/v1/preferences` | shared `response_language` preference plus selectable languages |
| POST | `/v1/preferences` | `{"response_language":"ja"}`; saves to `preferences.ini` preserving other lines |
| POST | `/v1/update/apply` | start the in-app update: 202 started, 409 already updating / generation or catalog download in progress, 501 unsupported platform. No request input is honoured |
| GET | `/v1/update/status` | in-app update state: `idle`/`checking`/`downloading`/`verifying`/`launching`/`installing`/`up_to_date`/`failed`, with `current_version`, `latest_version`, `bytes_downloaded`, `total_bytes`, `percent`, `active`, `supported`, `error` |
| GET | `/v1/update/check` | latest-release metadata only (no download): `current_version`, `latest_version`, `update_available`, `supported`; 409 while an update is in progress, 502 when the check fails. Used by the tray menu |
| GET | `/v1/lan` | LAN access state: `enabled`, `active`, `restart_required`, `addresses[]`, `api_key_required`, and `api_key` (loopback callers only) |
| POST | `/v1/lan` | `{"enabled":true}` opt in to LAN binding (generates an API key; `{"regenerate_key":true}` rotates it). Takes effect on restart |
| GET | `/v1/stats` | persistent usage statistics: `since`, total prompt/completion/reasoning tokens, per-model requests/tokens/`active_seconds` |
| POST | `/v1/backup/create` | back up conversations, preferences, statistics, and sessions into `%LOCALAPPDATA%\NEXUS\backups\backup-<timestamp>` |
| GET | `/v1/backup/list` | backup generations (newest first), `interval_hours`, `max_generations`, `directory` |
| POST | `/v1/backup/config` | `{"interval_hours":24}` automatic backup interval; `0` disables |
| GET | `/v1/mcp/status` | MCP enable state, `allow_chat`, tool list with `allowed` flags, `config_path` |
| POST | `/v1/mcp/config` | `{"enabled":true,"allow_chat":false}`; applies when an MCP client next launches `mcp/nexus_mcp.py` |
| GET | `/v1/model-settings` | stored per-model settings (`model`, `context_length`) |
| POST | `/v1/model-settings` | `{"model":"<file.gguf>","context_length":8192}` (`0` clears); applied at next load of that model |

All endpoints except `/health` require `Authorization: Bearer <key>` when a key
is configured. `stream=true` on either completion endpoint returns
`text/event-stream` over the HTTP socket with OpenAI-like chunk objects and a
final `data: [DONE]` frame. A client disconnect cancels generation. Direct
`handle_request()` unit calls still return HTTP 501 for `stream=true` because
they have no streaming sink.

In-app update (`POST /v1/update/apply`) updates NEXUS in place
without a page visit. The server fetches the latest-release metadata
from the fixed official endpoint
(`api.github.com/repos/heru0729/NEXUS/releases/latest`), then downloads
`NEXUS-Setup.exe` and `checksums.txt` for exactly that version from
the fixed official download origin
(`github.com/heru0729/NEXUS/releases/download/v<version>/...`). Asset
URLs from the API response are never used, and no request input can
influence which URL is fetched or which file is executed. The
installer lands in `%LOCALAPPDATA%\NEXUS\updates\` as a resumable
`.part` file (transient failures retry up to 3 attempts), is verified
against the SHA-256 recorded in `checksums.txt`, and is launched as a
silent in-place update (`/VERYSILENT /SUPPRESSMSGBOXES /NORESTART
/NEXUSUPDATE=1`) only when the hash matches; a mismatch deletes the
download and nothing is executed. The installer never downgrades,
preserves user data and the autostart/desktop-shortcut settings,
stops the resident tray/server before replacing files, and relaunches
the tray (which opens the GUI) when done; the server also exits on
its own once the installer is running. The endpoints sit behind the
same API-key auth as every other route, a second apply while one is
in progress returns `409`, and apply is refused with `409` while a
generation or catalog download is running. Non-Windows builds return
`501`. Every stage (check, download attempts, verification, installer
launch, failure reason) is logged with an `[update]` prefix to
`%LOCALAPPDATA%\NEXUS\logs\nexus-server.log`, and the installer writes
its own log to `nexus-setup-update.log` in the same directory. The
installer is launched with `CREATE_BREAKAWAY_FROM_JOB` so it survives
stopping the resident tray, whose kill-on-close job object would
otherwise terminate the installer along with the server. The tray
right-click menu also offers server restart/stop, update check, and
apply update. Real-machine verification of a full in-app update is
only possible once a newer release than the running build exists.

Catalog downloads fetch the exact catalog file over HTTPS (Windows
WinHTTP; redirects are followed except https -> http downgrades, which
covers the Hugging Face resolve -> CDN chain) into
`%LOCALAPPDATA%\NEXUS\models\<file>.part`, verify size and SHA-256
against the catalog entry, then rename to the final name. One download
runs at a time. Failure or cancellation keeps the `.part` file and the
next start resumes it with an HTTP Range request (restarting when the
server ignores ranges); transient failures retry automatically up to
3 attempts, and a disk-space precheck returns `507` before transferring
bytes that cannot land. Only a size/SHA-256 mismatch deletes the
`.part` file. Status JSON includes `bytes_per_second`, `eta_seconds`
(-1 when unknown), `attempt`, `resumed_bytes`, and `resumable`. An
existing final file is never overwritten and is reported
as `already_installed`. Non-Windows builds have no download transport
and return `501`. Downloading a runtime-unsupported entry (Gemma/Phi)
does not make it runnable. Real-machine verification of a full-size
download is still pending.

## Reasoning models and reasoning effort

Models with a think block (DeepSeek-R1 family and similar) have their
reasoning separated by the engine at the token level: `<think>` /
`</think>` are special tokens that never appear in the output text, so
the boundary does not exist in the text stream. Chat responses return
the answer in `message.content` and the reasoning in
`message.reasoning_content` (omitted when empty); streaming chunks use
`delta.reasoning_content` alongside `delta.content`. Text completions
put `reasoning_content` on the choice. Usage reports
`completion_tokens_details.reasoning_tokens`, and the `nexus` stats
object adds `reasoning_tokens` / `reasoning_truncated`.

`reasoning_effort` caps how many tokens the model may spend thinking
before `</think>` is forced and the answer begins:

| Value | Reasoning-token cap |
|---|---|
| `auto` (default) | no reasoning-specific cap |
| `none` | 0 (reasoning skipped) |
| `low` (`minimal` accepted) | 128 |
| `medium` | 512 |
| `high` | 2048 |

`max_reasoning_tokens` (0..32768, or -1 for the effort level)
overrides the level with an exact cap. The overall `max_tokens` budget
still applies. Models without think tokens ignore both fields.
Unknown `reasoning_effort` values return `400`. The GUI sends its
推論レベル setting (default `medium`) as `reasoning_effort`.

## Chat and multi-turn messages

`POST /v1/chat/completions` accepts 1-128 messages with roles:

- `system` (or the newer `developer`): text content; multiple system
  messages are joined.
- `user`: non-empty text content.
- `assistant`: text content or null; may include `tool_calls` (or a
  legacy `function_call`).
- `tool`: text content plus `tool_call_id`; optional `name`. Legacy
  `function` messages with `name` are also accepted.

Content may be a string or an array of content parts
(`{"type":"text","text":"..."}`); image and other part types return
`400` because this Runtime is text-only. `max_completion_tokens` is
accepted as the current name for `max_tokens` (preferred when both are
sent), and `n` other than 1 is rejected with `400` instead of being
silently ignored.

Assistant tool calls use the OpenAI-shaped history form:

```json
{
  "role": "assistant",
  "content": null,
  "tool_calls": [{
    "id": "call-1",
    "type": "function",
    "function": {"name": "clock", "arguments": "{\"zone\":\"UTC\"}"}
  }]
}
```

The server formats these turns through the detected chat template. Tool-call
history is represented as JSON envelopes in the prompt; it is not native
model-specific function-token formatting.

## Tool calling (prompt-based, caller-executed)

`tools`, `tool_choice`, `parallel_tool_calls`, and `max_tool_calls` are
supported on `/v1/chat/completions`.

```json
{
  "messages": [{"role": "user", "content": "What time is it in UTC?"}],
  "tools": [{
    "type": "function",
    "function": {
      "name": "clock",
      "description": "Read the local clock",
      "parameters": {
        "type": "object",
        "properties": {"zone": {"type": "string"}},
        "required": ["zone"]
      }
    }
  }],
  "tool_choice": "auto",
  "parallel_tool_calls": true,
  "max_tool_calls": 4
}
```

- Up to 32 tools; names must match `[A-Za-z0-9_-]{1,64}`.
- Tool parameter schemas use the supported JSON Schema subset below.
- `tool_choice`: `auto` (default), `none`, `required`,
  `{"type":"function","function":{"name":"..."}}`, or the flat
  `{"type":"function","name":"..."}`.
- Legacy `functions` + `function_call` are accepted and mapped onto the
  same protocol; combining them with `tools`/`tool_choice` is a `400`.
- `max_tool_calls` is 1-8. `parallel_tool_calls=false` sets the limit to one.
- `tools` and `response_format` cannot be combined in this build.
- Tool calling with `stream=true` is supported: generation is buffered
  (a tool call is only valid as a whole), then emitted as OpenAI
  `delta.tool_calls` chunks with `finish_reason="tool_calls"`. Prose
  answers are delivered as one content delta. A validation failure is
  sent as an SSE `error` event.
- Model output is accepted in the documented
  `{"tool_calls":[...]}` envelope, as a bare
  `{"name":...,"arguments":...}` object, with an OpenAI-style
  `function` wrapper per call, or in the Qwen/Hermes native
  `<tool_call>{...}</tool_call>` block format (prose around the blocks
  is returned as message `content`).

A successful model request returns:

```json
{
  "choices": [{
    "message": {
      "role": "assistant",
      "content": null,
      "tool_calls": [{
        "id": "call-12-0",
        "type": "function",
        "function": {"name": "clock", "arguments": "{\"zone\":\"UTC\"}"}
      }]
    },
    "finish_reason": "tool_calls"
  }],
  "nexus": {
    "tool_calling": {
      "protocol": "prompt_json_v1",
      "validated": true,
      "auto_executed": false,
      "call_count": 1
    }
  }
}
```

The server **never executes a tool**. The caller must:

1. Inspect the call.
2. Approve it according to its own policy.
3. Execute it with an application-owned executor.
4. Send the real result back as a `tool` message and continue the chat.

Invalid names, undeclared tools, schema-invalid arguments, too many calls, or a
missing required call return HTTP 422 with `type="tool_call_error"`. The server
does not fabricate a tool result. Python and TypeScript SDKs provide bounded,
approval-gated `run_tool_loop` helpers; the C++ SDK exposes the same protocol
with manual history helpers.

The prompt policy is deliberately explicit: call a tool only for an explicit
request or live/external data; do not use a tool merely to repeat an answer;
never invent missing required arguments or coerce wrong-typed values; and obey
a forced `tool_choice` exactly. A compact reminder is appended to the final user
turn. This is still prompt-based JSON, not native function-call tokens.

Real Mistral-7B-Instruct-v0.3 Q4_K_M measured 17/17 prompt-based quality cases
after policy and schema fixes; see
`docs/PHASE4_REAL_MODEL_TOOL_CALLING.md`. Do not treat that number as general
model quality or native tool-calling quality.

## Structured Outputs

`response_format` accepts:

- `{"type":"json_object"}`
- `{"type":"json_schema","json_schema":{"schema":{...}}}`

The schema subset supports `object`, `array`, `string`, `number`, `integer`,
`boolean`, `null`, `properties`, `required`, and `items`. Unsupported
composition keywords (`oneOf`, `anyOf`, `allOf`, `$ref`, `not`) are rejected
with 400. The model is instructed to emit JSON, then the output is parsed and
validated. Invalid output returns HTTP 422 with
`type="structured_output_error"`.

This is **post-generation validation, not grammar-constrained decoding**.
Structured output with `stream=true` is rejected in this build.

## Embeddings

Embeddings are **disabled by default**. Start the server explicitly:

```powershell
.\build\server\nexus-server.exe --model model.gguf --embeddings pooled
```

`POST /v1/embeddings` follows the OpenAI response shape (`object`, `data[]`,
`model`, `usage`) and accepts a string or a string array (1-64 entries). The
vector is a normalized mean of the model's token-embedding rows. This is a real
deterministic computation on model weights, but it is **not a dedicated
embedding model** and may be weaker for semantic search. The response includes
`nexus.method="mean_token_embedding"` and an explicit note. Without
`--embeddings pooled`, the endpoint returns 501.

## Stateful Sessions

The default is in-memory. Set `--session-dir PATH` to persist sessions. Each
session stores its model id, system prompt, message history, context usage, and
compression state; completions use the shared Context Manager with reserves for
the current message and `max_tokens`.

```powershell
$headers = @{ Authorization = 'Bearer change-me' }
$session = Invoke-RestMethod http://127.0.0.1:8080/v1/sessions `
  -Method Post -Headers $headers -ContentType 'application/json' `
  -Body '{"system_prompt":"Be concise."}'
Invoke-RestMethod "http://127.0.0.1:8080/v1/sessions/$($session.id)/completions" `
  -Method Post -Headers $headers -ContentType 'application/json' `
  -Body '{"prompt":"Hello","max_tokens":32}'
Invoke-RestMethod "http://127.0.0.1:8080/v1/sessions/$($session.id)" `
  -Headers $headers
Invoke-RestMethod "http://127.0.0.1:8080/v1/sessions/$($session.id)" `
  -Method Delete -Headers $headers
```

Persistence details:

- JSON schema version 1, one file per session.
- Atomic replace with `MoveFileExW(MOVEFILE_REPLACE_EXISTING |
  MOVEFILE_WRITE_THROUGH)` on Windows.
- One `.bak` snapshot per session.
- A corrupt primary file is moved to `.corrupt-<time>`; a valid backup is
  restored automatically.
- Unknown schema versions are ignored explicitly; no silent migration is
  claimed.
- `--session-max-count`, `--session-max-messages`, and
  `--session-max-bytes` reject growth with 507 `session_limit_error` rather than
  silently evicting sessions.
- The server holds an exclusive `sessions.lock` for the directory lifetime. A
  second server pointed at the same directory returns HTTP 503 rather than
  writing concurrently.
- Files stay under the user-selected local directory. The API server does not
  upload session data.

Same-session requests are serialized. A session belongs to the model that
created it; after a model switch, completion returns `409
session_model_mismatch` until a new session is created.

## Model Lifecycle

Startup still requires `--model`. The CLI server owns the initial Engine and
can replace it:

- `POST /v1/models/load` validates a local file path and starts a background
  load. It returns 202 immediately.
- While a new model is loading, the old model remains available for requests.
- `GET /v1/models/{id}/status` reports `state`, `loading`, `progress`,
  `elapsed_ms`, the last load error, and loaded model metadata.
- Progress is coarse and real: `queued`, `opening_model`, `loading_tokenizer`,
  `loading_weights`, `allocating_workspace`, `selecting_backend`, `finalizing`,
  `ready`, `cancelled`, `failed`.
- `POST /v1/models/load/cancel` requests cooperative cancellation at load phase
  boundaries. It cannot interrupt a single large tensor copy.
- A failed load leaves the old model serving and reports `state="error"`.
- `POST /v1/models/unload` drops the server's owner reference. In-flight
  generation keeps a shared snapshot; new generation returns 503
  `model_not_loaded` until a model is loaded. The real socket path now returns
  that JSON 503 instead of closing the connection without a response.
- Non-owning API server instances return explicit 501 for lifecycle calls.
- Loads use the server's startup engine options. With `--context 0` (the
  default), each model uses min(its metadata context, 8192) so KV/workspace
  sizing does not push GPU placement into a slow hybrid/CPU split; pass an
  explicit `--context` for longer contexts. An explicit startup context
  larger than the new model's context makes that load fail explicitly.
- Large-model manual check: `stories15M` loaded over REST on CPU and full
  Vulkan, served a chat, unloaded, and `stories260K` reloaded successfully.
- Mistral-7B-Instruct Q4_K_M was loaded, served, unloaded, and reloaded on CPU
  and Full Vulkan; TinyLlama-Chat was loaded and Mistral was restored on Full
  Vulkan. A switch target whose model context is smaller than the explicit
  server context fails explicitly, and a large-to-large zero-downtime switch
  needs enough VRAM for both models. Unload first when that is not available.

## LAN access, statistics, backups, and MCP

These settings persist as extra `key=value` lines in `preferences.ini`
(`lan_enabled`, `lan_api_key`, `backup_interval_hours`, `mcp_enabled`,
`mcp_allow_chat`, `model_context.<file>`); the shared preferences
writer preserves them, and older builds simply ignore them.

**LAN access** is off by default and the server binds `127.0.0.1` only.
`POST /v1/lan {"enabled":true}` records the opt-in and generates an API
key; the bind change applies on the next server start
(`restart_required` in the response reports a pending change, `active`
reports whether the current listener accepts LAN connections). When
LAN is enabled and no `--host`/`--api-key` is configured, startup binds
`0.0.0.0` and non-loopback clients must send
`Authorization: Bearer <lan api key>` on every `/v1` route; loopback
clients (the local GUI) keep working without a key. A configured
`--api-key` is still required from everyone. `GET /v1/lan` returns the
machine's non-loopback IPv4 `addresses` and discloses `api_key` only
to loopback callers. The static GUI files and `/health` remain
reachable without a key so a phone browser can load the page; the API
behind it stays key-protected. This is plain HTTP on your LAN — use a
TLS reverse proxy for untrusted networks (see
[`API_SERVER_SECURITY.md`](API_SERVER_SECURITY.md)).

**Usage statistics** (`GET /v1/stats`) accumulate in
`%LOCALAPPDATA%\NEXUS\usage-stats.json` after every completed
generation (chat, completions, streaming, sessions): prompt,
completion, and reasoning tokens plus request count and generation
`active_seconds` per model, with totals and a `since` timestamp.

**Backups** copy saved conversations (`conversations/*.txt`),
`preferences.ini`, `usage-stats.json`, and session JSON files (when
`--session-dir` is set) into
`%LOCALAPPDATA%\NEXUS\backups\backup-YYYYMMDD-HHMMSS\` with a
`manifest.json`. Model files are never copied, files over 64 MiB are
skipped and noted in the manifest, and creating a backup never deletes
user data. Automatic backups run every `backup_interval_hours`
(default 24, `0` disables; first check one minute after startup) and
old generations are pruned beyond 10 — only backup directories with a
manifest are ever removed. Restore by copying files back while NEXUS
is stopped.

**MCP management** (`GET /v1/mcp/status`, `POST /v1/mcp/config`)
controls the stdio MCP server in `mcp/nexus_mcp.py`: `enabled` is the
master switch (default on, matching previous behavior) and
`allow_chat` exposes the `nexus_chat` tool (default off). The MCP
server reads the same `preferences.ini` keys at launch;
`NEXUS_MCP_ALLOW_TOOLS` still overrides the allowlist when set. Tools:
`nexus_health`, `nexus_models`, `nexus_model_status`, `nexus_stats`
(read-only), and `nexus_chat` when allowed.

**Per-model settings** (`GET`/`POST /v1/model-settings`) store a
context length per model file name, applied whenever that model is
loaded (GUI load, remembered-model reopen, or explicit `--model`
without `--context`). `POST /v1/models/load` also accepts an optional
`context_length`, which is applied and remembered. Sampling
preferences stay in the GUI; only load-time settings need the server.

## Limits

- 1 MiB request body by default (configurable in `ApiServer::Config`).
- 64 KiB headers, 8 KiB request line.
- 128 messages per chat request; 32 tool definitions; 8 tool calls.
- `Transfer-Encoding` is rejected.
- Bounded worker pool: 4 workers and 16 queued clients per worker by default
  (`--workers`, `--max-queue`). Excess connections receive HTTP 503.
- Global token-bucket rate limit: 100 requests/second by default
  (`--rate-limit N`, 0 disables). Excess requests receive HTTP 429.
- Socket read/write timeout: 120000 ms by default (`--request-timeout-ms N`).
- Generation is serialized by the Engine; health/models/node requests can be
  served concurrently. No multi-generation parallelism or built-in TLS.
- Generation admission is separate from the HTTP worker pool. The default is
  one active generation, one bounded waiter, and a 2 s wait limit. Excess
  generation requests receive HTTP 503 `server_busy` with `Retry-After: 1`
  instead of waiting for a client timeout. Health, models, node, and session
  metadata do not acquire a generation slot. Set the three
  `--max-generation-inflight`, `--generation-queue`, and
  `--generation-queue-timeout-ms` options explicitly for stress tests.
- Waiters are served in strict arrival order by ticket. A waiter that times out
  or whose TCP client disconnects is removed without consuming a slot; the
  server records `generation_disconnected` and the next ticket proceeds.
- `/v1/node` reports `generation_active`, `generation_waiters`,
  `generation_max_inflight`, `generation_queue_capacity`,
  `generation_rejected`, `generation_timeouts`, `generation_disconnected`, and
  `generation_completed`.
- `/metrics` exposes Prometheus text metrics for HTTP count/errors/duration,
  generation active/waiters/rejected/timeouts/disconnected/completed, model
  state, sessions, RAM, and device-local VRAM when available. User input and
  prompts are not included.
- `--cors-origin URL` enables exact-origin CORS (default off) for the local API
  Explorer. Preflight is supported. Keep it loopback-only.
- The OpenAPI 3.1 document is `website/openapi.json` (served as
  `/openapi.json` by the development website).
- `--max-generation-inflight` is a capacity limit, not a promise of parallel
  generation; the Engine still serializes the actual decode.
- Tool definitions consume context. With the final tool policy, a forced clock
  request used 713 tokens with the tiny stories260K tokenizer and 364 with the
  Mistral tokenizer. When the prompt exceeds the model context, generation
  returns HTTP 422 `context_error` instead of a generic 400. Reduce
  tool definitions/prompt/max_tokens or raise the model context; on the tiny
  model, context 512 is already insufficient for that tool request.

Security guidance, API-key file usage, and TLS reverse-proxy examples are in
[`docs/API_SERVER_SECURITY.md`](API_SERVER_SECURITY.md).

For a verified first run, see [`QUICKSTART.md`](QUICKSTART.md). Status codes,
error types, retry guidance, and the generation capacity limit are in
[`API_ERRORS.md`](API_ERRORS.md).

This is a local-first API foundation, not a production internet-facing service.
