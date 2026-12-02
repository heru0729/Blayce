# FAQ and Troubleshooting

## Does NEXUS send my data anywhere?

No telemetry or cloud inference. Models, prompts, settings, conversations, and
benchmark history stay local. The API Server only listens on loopback unless
explicitly reconfigured.

## Which models are supported?

GGUF v3 Llama-architecture models with a SentencePiece BPE tokenizer. Validated:
TinyLlama 1.1B, Mistral 7B, stories15M/260K. F32, Q8_0, Q4_0, Q4_1, Q5_0, Q5_1,
Q4_K, Q5_K, and Q6_K are supported for inference. GPT-2 BPE, Qwen, Gemma, and
other graphs are not implemented.

## NEXUS does not use my GPU

1. Run `nexus gpu info` and check for a compute-capable Vulkan device.
2. Run `nexus gpu selftest`.
3. Use `--backend vulkan` to require GPU; `auto` falls back to CPU.
4. Check VRAM: full GPU needs weights + KV + scratch. Try a smaller context or
   quantized model, or `--gpu-layers N` for a hybrid split.
5. If a VRAM/RAM budget rejected placement, raise it or reduce the context.

## Why is the first token slow?

The prompt is prefilled first. Batched prefill is enabled by default
(`--prefill-batch 32`); TTFT includes prefill. A long prompt on CPU or a hybrid
GPU split is expected to be slower.

## GPU memory is not released after a generation

KV pages are reused and trimmed; the Engine keeps a reservation until it is
destroyed. Unload/switch the model in Hub or destroy the Engine to release it.
`gpu_kv_trim_after_generation` compacts unused pages, but driver allocator
behavior can retain some memory.

## `VRAM budget cannot hold one layer`

The model/context does not fit even one GPU layer under the cap. Raise
`--vram-budget-mib`, reduce `--context`, use a smaller quantization, or let the
automatic backend fall back to CPU (explicit Vulkan intentionally fails).

## Japanese/space path fails

NEXUS uses wide argv and UTF-8 path conversion on Windows. Quote paths in the
shell. For API Server use `--api-key-file` and quote `--model`. If a third-party
tool constructs paths from ANSI bytes, convert with `nexus::runtime::path_from_utf8`.

## API Server returns 401

Set `Authorization: Bearer <key>` on every route except `/health`. The key can
come from `--api-key`, `--api-key-file`, or `NEXUS_API_KEY`.

## API Server returns 503

The bounded client pool is full. Increase `--workers`/`--max-queue` or wait for
the active generation. Generation itself is serialized by the Engine.

## Streaming disconnects

The server sends `text/event-stream` with `Connection: close` and a final
`data: [DONE]`. A client that stops reading causes send failure and cancels the
generation. Disable proxy buffering for SSE.

## Can I expose the API to the LAN?

Only with a key and a trusted network, or preferably behind a TLS reverse proxy
bound to loopback. Read `docs/API_SERVER_SECURITY.md`. Built-in TLS is not
implemented.

## Where are logs and conversations?

- Logs: stderr, and optionally a local log file when configured by the app.
- Conversations: `%LOCALAPPDATA%\NEXUS\conversations`.
- Settings: `%LOCALAPPDATA%\NEXUS`.
- Models: `%LOCALAPPDATA%\NEXUS\models` by default.

## Uninstall removes my models?

The installer preserves `%LOCALAPPDATA%\NEXUS` user data by default. Remove
models manually if desired. RC.4 and RC.5 artifacts are kept under `release/`.

## Why are some tests skipped?

Missing GPU, missing model fixtures, or Windows-only APIs. SKIP is not counted
as PASS. The reference fixtures use the `stories260K.gguf` checkpoint; set
`NEXUS_TEST_MODEL` to it for the complete Windows run.
