# NEXUS CLI Guide

`nexus` is the developer/administrator command-line interface to the
NEXUS Runtime. The primary user interface is the Web GUI served by
`nexus-server`; the CLI covers diagnostics, model management,
generation, benchmarks, server launch, update, and uninstall.
The full command reference is in [CLI_REFERENCE.md](CLI_REFERENCE.md).

## Starting the Web GUI

```powershell
nexus server --open   # GUI opens in the browser; --model is optional
nexus                             # no arguments: usage + GUI guidance
nexus --help
```

`nexus server` passes its arguments through to `nexus-server`, so
options such as `--open`, `--model`, `--gui-dir`, `--no-gui`, `--host`,
`--port`, and `--api-key` work through this path. Without `--model`,
the last used model is reopened or the GUI starts unloaded. See [API_SERVER.md](API_SERVER.md)
for the HTTP API and [`../gui/README.md`](../gui/README.md) for the GUI.

## Common commands

```powershell
nexus --version
nexus status        # version, directories, backends, GPU budget
nexus doctor        # runtime and environment checks (exit 1 on failure)
nexus info          # runtime info + backend list
nexus config        # models/data directories and defaults
nexus models        # list model files
nexus sessions      # list saved conversation files
nexus generate model.gguf --prompt "Hello" --max-new-tokens 64
nexus benchmark --help
nexus update
nexus uninstall [--purge-user-data] [--yes] [--install-dir PATH]
```

Run `nexus --help` or `nexus <command> --help` for the current options
of each command. Models, saved conversations, and settings live under
`%LOCALAPPDATA%\NEXUS` on Windows and are preserved on uninstall by
default.
