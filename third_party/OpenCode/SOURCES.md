# Sources

## Upstream project

- Name: OpenCode
- Description: AI-powered development tool (`opencode` package)
- Repository: https://github.com/anomalyco/opencode
- License: MIT
- Copyright: Copyright (c) 2025 opencode

## Local reference snapshot

- Path: `D:\NEXUS\opencode` (referenced as `D:\NEXUS\OpenCode` in the task;
  Windows paths are case-insensitive)
- Package version: `2.4.6` (`opencode/package.json`)
- Changelog head: `v2.4.6 - 2026-12-08` (`opencode/CHANGELOG.md`)
- Snapshot size at audit time: 16,067 files
- `node_modules`: absent
- Git metadata: absent (`opencode/.git` does not exist)
- Exact upstream commit: **unknown**; it cannot be derived from this snapshot
  without Git metadata or an upstream archive checksum. Do not invent one.
- Snapshot role: local design/reference checkout only. It is untracked by NEXUS
  Git and is not used by CMake, tests, packaging, or the installer.

## Verified upstream files

| File | SHA-256 |
|---|---|
| `opencode/LICENSE` | `625f0f619133f89bbbb2abe37369613dfa1885eba1e50d02170deb62bb42cb6b` |
| `opencode/package.json` | `ca52661d31f30db4ca211c1953b914cf4cb60e699af73be76587e1f42e991d2f` |
| `opencode/CHANGELOG.md` | `9b4ff64555de4a28b4f304c05e723436e9af65b0765df34270a225a5a54855aa` |

## Audit date

2026-12-09 (local time).

## What was checked

- `git grep -i opencode` over NEXUS tracked files (excluding the untracked
  snapshot and generated website output): only three documentation mentions
  were found, all describing the CLI as "OpenCode-style".
- NEXUS build, test, packaging, CI, and installer files contain no OpenCode
  references or imports.
- The NEXUS CLI sources are C++20; the OpenCode snapshot is TypeScript/Go/Rust
  application code. No file-level copy was found.

## UI files consulted for the visual reproduction

These OpenCode files were read to reproduce the terminal layout and palette.
No source file was copied into NEXUS; NEXUS implements the same visual
structure in C++20.

- `opencode/packages/cli-rs/crates/tui/src/frame/layout.rs`
  (session/sidebar widths and breakpoints)
- `opencode/packages/cli-rs/crates/tui/src/routes/session/mod.rs`
  (session column padding)
- `opencode/packages/cli-rs/crates/tui/src/routes/session/sidebar.rs`
  (sidebar surface, padding, title, footer)
- `opencode/packages/cli-rs/crates/tui/src/routes/session/messages/user.rs`
  (raised user block, heavy left rule, padding)
- `opencode/packages/cli-rs/crates/tui/src/routes/session/messages/assistant.rs`
  (assistant left indent and Markdown)
- `opencode/packages/cli-rs/crates/tui/src/prompt/editor.rs`
  (prompt surface, left rule, metadata/footer placement)
- `opencode/packages/cli-rs/crates/tui/src/prompt/metadata.rs`
  (agent/model/provider labels)
- `opencode/packages/cli-rs/crates/ui/src/theme/generated/themes.json`
  (dark `opencode` palette)
- `opencode/packages/cli-rs/crates/ui/src/palette.rs`
  (command palette search behavior)
