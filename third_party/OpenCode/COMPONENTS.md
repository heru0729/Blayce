# Components and relationship to OpenCode

| Component | Path | Relationship | OpenCode code copied? | Notes |
|---|---|---|---|---|
| Interactive CLI UI | `cli/src/tui.cpp`, `cli/src/tui.h` | Design reference + visual reproduction | No | Independent C++20 implementation. Consulted OpenCode's session layout (`frame/layout.rs`: 42-column sidebar, 36-72 range, 64/44 content widths), session padding (`routes/session/mod.rs`: 2 columns), sidebar surface/padding (`routes/session/sidebar.rs`), prompt composition (`prompt/editor.rs`: left rule, padding, metadata row, footer), user-message block (`routes/session/messages/user.rs`: raised background, heavy left rule, padding 2), assistant indent (`messages/assistant.rs`: left padding 3), and the dark `opencode` theme palette (`ui/src/theme/generated/themes.json`). No OpenCode source file was copied; NEXUS renders its own C++ data model. |
| CLI documentation | `docs/CLI.md` | Terminology mention | No | Describes the layout as "OpenCode-style"; documents NEXUS behavior, not OpenCode internals. |
| CLI reference | `docs/CLI_REFERENCE.md` | Terminology mention | No | Same design-reference note. |
| Testing guide | `docs/TESTING.md` | Terminology mention | No | Records the tested "OpenCode-style" regions. |
| OpenCode reference snapshot | `opencode/` | Upstream reference | Not part of NEXUS | Untracked local checkout (16,067 files, no `.git`, no `node_modules`). Not built, shipped, or imported. UI files consulted: `packages/cli-rs/crates/tui/src/frame/layout.rs`, `routes/session/{mod,sidebar}.rs`, `routes/session/messages/{user,assistant}.rs`, `prompt/editor.rs`, `prompt/metadata.rs`, `ui/src/theme/generated/themes.json`, `ui/src/palette.rs`. |
| Attribution set | `third_party/OpenCode/` | License/notice | n/a | This directory. |

## Explicitly not OpenCode-derived

- `engine/`, `shared/`, `server/`, `cli/src/main.cpp` (runtime entry and
  non-interactive commands), `sdk/`, `mcp/`.
- `scripts/install.ps1`, packaging scripts, CI workflows, website.
- Model catalog and download metadata: verified against Hugging Face repository
  listings, not OpenCode.

## If code is added later

Record each copied or adapted file in `MANIFEST.json` with its origin (file and
upstream commit, if known), the modification type (copy/adaptation), and the
retained MIT notice. Do not describe copied code as NEXUS-original.
