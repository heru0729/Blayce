# Phase 1 — Reference Analysis

The full reference library and citation table are in `learning/`. This page
records the design conclusions used for NEXUS.

## Sources actually captured

| Product | Evidence | Usable? |
|---|---|---|
| Ollama | public landing, docs, pre-existing local onboarding screenshot | yes |
| LM Studio | public landing, docs, pre-existing workspace screenshots (unverified provenance) | yes |
| ChatGPT | public page blocked by challenge | no visual claim |
| OpenAI Codex | public GitHub repository and developer docs | partial |
| Claude | public product page; claude.ai blocked | yes (brand/tone) |
| Gemini | logged-out public chat entry | yes |
| DeepSeek | public landing; logged-in chat blocked | yes (composer) |

No logged-in competitor application was accessed. No competitor asset is used
in NEXUS.

## Conclusions

1. The best chat products make one prompt/composer the visual center and hide
   configuration until requested.
2. A persistent model/status control near the work is more useful than a
   separate model dashboard.
3. History and new chat belong in the left rail; settings and developer tools
   should not compete with the conversation.
4. Brand quality comes from a consistent mark, type scale, spacing, and neutral
   surfaces, not from many colors or effects.
5. Content actions (copy, regenerate) belong with the transcript, not in a
   global button strip.
6. Empty states should teach the product with a short promise and a few
   example prompts.
7. Light and dark themes must share the same hierarchy; dark mode is not a
   separate design.

## NEXUS translation

- Left rail: brand, new chat, search, conversation history, grouped tools.
- Center: one conversation card; branded empty state; readable markdown.
- Composer: one surface with model, attach, settings, context, send, stop.
- Generation settings: collapsible drawer.
- Brand: node-N mark in aurora colors across EXE/ICO/installer/website/README.
- Reference study is preserved under `learning/` and excluded from product
  assets and Git packaging.

See `learning/analysis/design-analysis.md` for the detailed per-product notes and
`learning/README.md` for source URLs and capture status.
