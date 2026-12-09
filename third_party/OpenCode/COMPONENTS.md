# Components and relationship to OpenCode

| Component | Path | Relationship | OpenCode code copied? | Notes |
|---|---|---|---|---|
| Interactive CLI UI | `cli/src/tui.cpp`, `cli/src/tui.h` | Design inspiration | No | Independent C++20 implementation of a four-region layout, session tabs, fuzzy palette, Plan/Build modes, attachments, and queued messages. OpenCode informed the product-level UX only. |
| CLI documentation | `docs/CLI.md` | Terminology mention | No | Describes the layout as "OpenCode-style"; documents NEXUS behavior, not OpenCode internals. |
| CLI reference | `docs/CLI_REFERENCE.md` | Terminology mention | No | Same design-reference note. |
| Testing guide | `docs/TESTING.md` | Terminology mention | No | Records the tested "OpenCode-style" regions. |
| OpenCode reference snapshot | `opencode/` | Upstream reference | Not part of NEXUS | Untracked local checkout (16,067 files, no `.git`, no `node_modules`). Not built, shipped, or imported. |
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
