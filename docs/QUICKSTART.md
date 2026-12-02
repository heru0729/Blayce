# NEXUS Quick Start

## 1. Install

Run `NEXUS-1.0.0-rc.9-Setup.exe`. It is per-user and installs to
`%LOCALAPPDATA%\Programs\NEXUS` by default. The installer includes the Hub, CLI,
API Server, Runtime DLLs, and documentation.

Verify offline:

```powershell
& "$env:LOCALAPPDATA\Programs\NEXUS\verify-offline.ps1"
```

## 2. Add a model

Use Hub → Models → Import, or copy a `.gguf` file into
`%LOCALAPPDATA%\NEXUS\models`.

CLI check:

```powershell
nexus models list
nexus models info "C:\models\tinyllama.gguf"
nexus models verify "C:\models\tinyllama.gguf"
```

## 3. Use the Hub

1. Open NEXUS Hub.
2. Select the model and `Load`.
3. Leave backend on `Auto`, or choose `Vulkan` to require the GPU.
4. Enter a prompt and press `Send` (or `Ctrl+Enter`).
5. `Stop` or `Escape` cancels between tokens.
6. Use `Copy Reply`, `Copy Code`, `Regenerate`, `Edit Last`, and `Save Chat`.
7. The `History` tab opens or deletes saved conversations.

## 4. Use the CLI

```powershell
nexus generate "C:\models\tinyllama.gguf" --prompt "Once upon a time" `
  --max-new-tokens 64 --threads 8 --context 512 --backend vulkan
nexus benchmark "C:\models\tinyllama.gguf" --max-new-tokens 64 `
  --threads 8 --context 512 --backend vulkan
nexus gpu info
nexus gpu selftest
```

## 5. Start the API Server

Hub's **API Server** page can start the installed server with a selected model,
bind address, port, backend, and a generated API key.

Or start it from the CLI:

```powershell
nexus server --model "C:\models\tinyllama.gguf" --port 8080 --backend auto
# equivalent: nexus-server --model ...
curl.exe http://127.0.0.1:8080/health
```

Use an API key file for non-health routes:

```powershell
nexus server --model "C:\models\tinyllama.gguf" `
  --api-key-file "$env:LOCALAPPDATA\NEXUS\api-key.txt"
```

Streaming:

```powershell
curl.exe -N http://127.0.0.1:8080/v1/completions `
  -H "Authorization: Bearer <key>" -H "Content-Type: application/json" `
  -d '{"prompt":"Once upon a time","max_tokens":16,"stream":true}'
```

## 6. First troubleshooting

- `Vulkan unavailable`: run `nexus gpu info`; install the GPU driver. CPU still
  works.
- `VRAM budget cannot hold one layer`: raise `--vram-budget-mib`, reduce
  `--context`, or use CPU/automatic.
- `401`: add `Authorization: Bearer <key>`.
- `503/429`: worker queue or rate limit is full; wait or raise limits.

More: [`README.md`](../README.md), [`HUB.md`](HUB.md),
[`CLI_REFERENCE.md`](CLI_REFERENCE.md), [`API_SERVER.md`](API_SERVER.md),
[`FAQ.md`](FAQ.md).
