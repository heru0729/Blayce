# UI/UX Redesign Report (Phase 19)

Date: 2026-12-02
Target: NEXUS Hub native Win32 application
Status: **PARTIAL — visual system and sidebar navigation implemented; advanced
chat components and full accessibility work remain.**

## Implemented in the development branch

- Dark design palette with background, surface, raised surface, border, text,
  muted text, accent, accent-dim, and danger colors.
- Sidebar navigation replacing the visible tab strip:
  - Chat, Models, Hardware, Benchmarks, Settings.
  - Owner-drawn buttons with active accent bar and keyboard focus rectangle.
  - Existing tab control is retained hidden so page visibility and worker code
    remain unchanged.
- Dark title bar request via DWM (`DWMWA_USE_IMMERSIVE_DARK_MODE`, fallback 19).
- Sidebar surface and divider painting; window background brush.
- Text/edit controls colored through `WM_CTLCOLORSTATIC/EDIT/LISTBOX`.
- Model and benchmark list views use dark background/text; headers use
  `DarkMode_Explorer`.
- Progress bar background/accent colors.
- Minimum window size `1100 x 720`; content rect recomputed for the sidebar.
- The existing page controls, worker threads, model store, download manager,
  settings persistence, and message payloads are unchanged.

## Verification

- Built with GCC 15.2.0 (`-Wall -Wextra -Wpedantic -Wshadow -Werror`).
- Hub launched with an isolated `NEXUS_HUB_DATA_DIR`.
- Sidebar buttons switched Chat ⇄ Models; page visibility changed correctly.
- Loaded TinyLlama Q4_K_M full Vulkan and generated through the Chat UI:
  `finish: max_tokens | prompt: 5 | generated: 3`, TTFT 34.7 ms,
  prompt 144.82 tok/s, generation 131.28 tok/s.
- Settings save/restart and model scanning were verified in RC.4 and remain on
  the same code paths.
- Hub memory: idle 22.7 MiB WS; TinyLlama loaded 733.4 MiB WS / 650 MiB GPU
  dedicated.

No screenshots were captured; visual verification is limited to control
visibility, colors set by code, and interaction tests.

## Not implemented

- Full component library (cards, toasts, badges, dialogs, tables, tooltips).
- Basic RichEdit Markdown styling (headings, bold, inline code, fenced code)
  with code copy; Ctrl+Enter send, Escape stop, per-monitor DPI handling, and
  conversation export. Full Markdown/HTML rendering and message edit remain
  partial.
- Streaming token coalescing/backpressure (still one Win32 message per token).
- Persisted theme/nav state (sidebar collapse itself is implemented; state is not saved).
- High-contrast fallback (system high-contrast mode is not specially handled).
- DPI awareness rework; layout remains raw-pixel with DPI-scaled font only.
- Dark native push buttons, combo drop-downs, scrollbars, message boxes, and
  file/folder dialogs.
- Automated UI tests for import/delete dialogs and long-chat behavior.
- CSV export for benchmark history.

## Risks

- Native controls stay partly light; visual consistency is incomplete.
- Existing fixed-pixel layouts may clip at the minimum size or high DPI; the
  minimum window size reduces but does not eliminate this.
- The transcript is an unbounded read-only EDIT and the per-token message queue
  can accumulate if the UI thread is blocked.
- Sidebar collapse state is not persisted across restart.
- No accessibility audit (screen reader, tab order beyond standard controls,
  color contrast measurement).

## Next steps

1. Extract theme constants into `hub_theme.h` and add a high-contrast fallback.
2. Replace the transcript with a virtualized/RichEdit view and coalesce tokens.
3. Implement Markdown/code blocks, message edit, and persist sidebar state.
4. Add a deterministic UI smoke harness for model import/delete and long chats.
5. Fix DPI scaling and test 125/150/200% scaling.
