# NEXUS CLI Reference

`nexus.exe` is the command-line interface to the NEXUS Runtime. It does not
bundle models. Use `nexus-server.exe` for the HTTP API.

## Web GUI (primary interface)

The general-user interface is the Web GUI served by `nexus-server`.
See also the [CLI Guide](CLI.md).

```powershell
nexus server --model model.gguf   # then open http://127.0.0.1:8080/
nexus                             # no arguments: usage + GUI guidance
nexus --help
```

This CLI keeps developer/administrator commands only: diagnostics
(info/status/doctor/config/runtime/hardware/gpu/backend), model management
(models list/import/info/verify), non-interactive generation and benchmarks
(generate/run/benchmark), server launch, update, and uninstall. Saved
saved conversation files are listable with
`nexus sessions`; their on-disk format is documented in
[`../gui/README.md`](../gui/README.md).

## Global

```powershell
nexus --version
nexus version
nexus --help
nexus status               # version, directories, backends, GPU budget
nexus doctor               # runtime and environment checks (exit 1 on failure)
nexus update               # start update.ps1 in a new PowerShell window
nexus uninstall [--purge-user-data] [--yes] [--install-dir PATH]
                           # remove NEXUS; user data is kept by default
nexus uninstall --help    # options and data-preservation behavior
nexus info                 # runtime info + backend list
nexus config               # models/data directories and defaults
```

## Runtime

```powershell
nexus runtime info
nexus runtime memory
nexus runtime selftest --threads 8
nexus backend list
nexus backend test --threads 8
nexus hardware
```

`runtime memory` reports process working set, private bytes, commit, page
faults, and system RAM. `runtime selftest` runs real tensor operations and
prints measured GFLOP/s; it is not a model benchmark.

## Models

```powershell
nexus models list [directory]
nexus models                 # alias for models list
nexus sessions               # list saved CLI conversation files
nexus models import <file.gguf> [directory]
nexus models info <file.gguf> [--tensors]
nexus models inspect <file.gguf>    # alias for info
nexus models verify <file.gguf> [--checksum]
```

`models verify --checksum` dequantizes every tensor and sums values; it is
slower and mainly a storage sanity check. Paths are UTF-8/wide-argv aware on
Windows, including Japanese characters and spaces.

## Generation

```powershell
nexus generate <model.gguf> --prompt "Once upon a time" `
  --max-new-tokens 64 --threads 8 --context 2048 --backend vulkan
nexus run <model.gguf> --prompt "Once upon a time"   # alias for generate
```

Common options:

| Option | Meaning |
|---|---|
| `--prompt TEXT` | prompt text |
| `--chat` | apply the model chat template |
| `--system TEXT` | system prompt for chat |
| `--chat-template auto\|raw\|mistral\|chatml\|llama3\|gemma\|phi3\|deepseek` | template override |
| `--max-new-tokens N` | generation limit (default 128) |
| `--temperature F` | sampling temperature (0 = greedy) |
| `--top-p F`, `--top-k N` | nucleus/top-k sampling |
| `--repeat-penalty F` | repetition penalty |
| `--seed N` | deterministic sampling seed |
| `--threads N` | CPU worker threads |
| `--context N` | context length (0 = min(model metadata, 8192)) |
| `--backend auto\|cpu\|vulkan` | backend selection |
| `--gpu-layers N` | 0 = automatic; positive = requested GPU layers |
| `--prefill-batch N` | prompt chunk size (0 = token-by-token) |
| `--kv-page-size N` | CPU KV positions per page |
| `--kv-cache-dtype f32\|f16` | CPU KV storage precision (default f32; f16 halves CPU KV, changes numerics) |
| `--draft-model FILE` | speculative-decoding draft model (greedy + CPU only) |
| `--draft-tokens N` | draft tokens per speculative round (1..32, default 4) |
| `--gpu-kv-paging 0\|1` | Vulkan paged KV |
| `--gpu-kv-page-size N` | Vulkan KV positions per page |
| `--gpu-kv-trim 0\|1` | compact GPU KV after generation |
| `--vram-budget-mib N` | cap Vulkan placement |
| `--ram-budget-mib N` | reject loads above the estimated RAM budget |
| `--no-stream` | disable token streaming output |
| `--no-bos`, `--no-parse-special` | tokenizer controls |
| `--stop TEXT` | stop sequence (repeatable) |
| `--json` | print one machine-readable JSON object |
| `--prompt -`, `--stdin` | read the prompt from standard input |

Exit status is non-zero on load/generation errors. The CLI prints measured TTFT,
prefill/decode time, token rates, KV bytes, and process memory; it does not print
estimated performance values.

JSON output:

```powershell
nexus generate model.gguf --prompt "Once upon a time" --max-new-tokens 2 --json
"Once upon a time" | nexus generate model.gguf --prompt - --max-new-tokens 2 --json
```

The JSON object contains `model`, `text`, `finish_reason`, `cancelled`,
`prompt_tokens`, `generated_tokens`, `ttft_ms`, `prefill_ms`, `decode_ms`,
`generation_tokens_per_second`, and `kv_cache_bytes`. Model diagnostics remain on
stderr; stdout is the JSON object.

## Benchmark

```powershell
nexus benchmark <model.gguf> --prompt "Once upon a time" `
  --max-new-tokens 64 --threads 8 --context 4096 --backend vulkan
```

Reports model load, tokenization, prefill, TTFT, decode, total time, token
rates, KV pages, memory, and CPU time. Use the same prompt/context/backend when
comparing runs.

## GPU diagnostics

```powershell
nexus gpu info
nexus gpu plan --layers 32 --vram-mib 8192
nexus gpu selftest
nexus gpu benchmark --size 1024 --runs 5
```

GPU diagnostics include the Windows DXGI local VRAM and non-local shared GPU
budgets, in addition to Vulkan device memory. Shared memory is informational and
not enforced as a hard budget. `gpu plan` is a placement simulation; multi-GPU
execution is not implemented. `gpu selftest` compares a Vulkan matmul against
the CPU.

## API Server

```powershell
nexus server --model .\models\tinyllama.gguf --port 8080 --backend auto
```

This locates `nexus-server.exe` next to `nexus.exe` (or in the sibling `server/`
build directory) and forwards all following arguments. It is equivalent to
running `nexus-server.exe` directly. See `docs/API_SERVER.md`.

Automated CLI smoke:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\verify-cli.ps1 `
  -Nexus build\cli\nexus.exe -ModelPath C:\models\tinyllama.gguf
```

## Paths and environment

- Models default to `%LOCALAPPDATA%\NEXUS\models` on Windows and
  `$XDG_DATA_HOME/nexus/model` or `~/.local/share/nexus/model` elsewhere.
- Set `NEXUS_TEST_MODEL`, `NEXUS_TEST_TINYLLAMA_DIR`, and
  `NEXUS_TEST_QUANT_DIR` only for tests. They are not runtime settings.
- The CLI does not log model contents or API keys.
