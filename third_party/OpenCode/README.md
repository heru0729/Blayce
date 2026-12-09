# OpenCode attribution and provenance

This directory (`third_party/OpenCode` in Git; `THIRD_PARTY\OpenCode`
resolves to the same directory on Windows) collects the license, attribution,
and provenance information
for the OpenCode project as it relates to NEXUS. It exists so that the origin of
OpenCode-derived material is traceable without moving or rewriting NEXUS source
code.

## What this directory covers

- The MIT license of the OpenCode reference project.
- The copyright and notice required by that license.
- Where the OpenCode reference snapshot came from and what version it is.
- Which NEXUS components were informed by OpenCode's UX and which were not.
- A file-level manifest of the verified related files.

## What this directory does not cover

- The NEXUS Runtime, CPU/Vulkan backends, inference code, model management, API,
  SDKs, MCP integration, installer, or distribution scripts. These are NEXUS
  work and are not OpenCode-derived.
- Third-party dependencies of the OpenCode snapshot. The snapshot in
  `opencode/` contains no `node_modules`; its own dependency licenses are not
  redistributed by NEXUS.

## Provenance policy

1. NEXUS does not treat its own code as OpenCode-derived.
2. No OpenCode source file has been copied into the NEXUS build or distribution
   according to the audit recorded in `MANIFEST.json`.
3. The interactive CLI (`cli/src/tui.*`) is an independent C++20 implementation.
   OpenCode informed product-level UX ideas and visual measurements: 42-column
   sidebar (36-72 range), 2-column session padding, heavy-left-rule user blocks,
   3-column assistant indent, prompt metadata/footer composition, fuzzy command
   palette, and the dark `opencode` palette. No OpenCode source file was copied;
   the implementation, text, and data structures are NEXUS work.
4. If OpenCode code is copied or adapted in the future, the copied files must be
   listed in `MANIFEST.json` and `ATTRIBUTIONS.md`, and the MIT copyright and
   permission notice must be preserved.
5. The reference snapshot at `D:\NEXUS\opencode` is not tracked by NEXUS Git,
   is not part of any CMake target, and is not included in release packages.

## Files

- `LICENSE` - full MIT license from the OpenCode snapshot.
- `NOTICE` - copyright and usage notice.
- `SOURCES.md` - upstream URL, local snapshot, version, and revision status.
- `ATTRIBUTIONS.md` - copyright holder, license, and acknowledgment.
- `COMPONENTS.md` - NEXUS components and their relationship to OpenCode.
- `MANIFEST.json` - verified files, SHA-256 values, origin, and usage.

## Maintenance

When the reference snapshot changes, re-check `opencode/package.json`,
`opencode/CHANGELOG.md`, and `opencode/LICENSE`, then update `SOURCES.md`,
`MANIFEST.json`, and the hashes. Do not delete this attribution set while any
OpenCode-derived material or reference snapshot remains in use.
