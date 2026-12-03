# UI Automation and Accessibility Verification

Date: 2026-12-03
Build: current development Hub (`NEXUSHub.exe`).
Scripts: `scripts/verify-uia.ps1`, `hub/tests/test_hub_ui.cpp`.

## Automated checks

`HubUiTest` now has nine tests. In addition to the previous navigation,
minimum-size layout, synthetic DPI, long transcript/model-name, onboarding,
Runtime generation, API Server, and Japanese-language checks, it verifies:

- the top-level Hub is a `WS_EX_CONTROLPARENT` control parent;
- the tab chain contains the prompt, Clear, and API Server navigation controls;
- static labels are not tab stops;
- every visible tab stop is enabled/visible and every button has a non-empty
  accessible name;
- the tab chain remains non-empty on Models, Hardware, Benchmarks, Settings,
  History, and API Server;
- the big and small `WM_GETICON` handles are non-null (numeric icon resource);
- Japanese core labels and the empty prompt work under `NEXUS_HUB_LANG=ja`;
- Hardware `Unload Model` releases the engine and disables itself.

`verify-uia.ps1` checks the UI Automation tree:

- window name/type and minimum size;
- `AutomationId` and accessible `Name` for the model combo, Browse, Send, Clear,
  Save Chat, all seven navigation buttons, and the API Server button;
- the transcript is exposed as a `Document` control and is keyboard-focusable;
- the first-run TaskDialog exposes `CommandLink_1001` with the name
  `Start chatting`; the command link is focusable and dismisses the dialog;
- after dismissal, the Hub is alive and `settings.ini` records `first_run=1`;
- with `NEXUS_HUB_LANG=ja`, the Chat navigation and Send button are rendered
  as `チャット` and `送信`, and the prompt still starts empty;
- after a real generation, Hardware's `Unload Model` releases the engine and
  becomes disabled.

Result: **PASS with one warning** (see below).

## Accessibility fixes

The investigation found two gaps:

1. The custom top-level window did not route Tab through the dialog manager, so
   keyboard users could not rely on standard Tab traversal.
2. `make_control()` added `WS_TABSTOP` to every control, including static
   empty-state labels.

Changes:

- `hub/src/main.cpp` now sends `VK_TAB` through `IsDialogMessageW()` and uses
  `WS_EX_CONTROLPARENT` on the top-level window. Only Tab is intercepted, so
  `Enter`/`Shift+Enter`, IME composition, and `Escape` keep their existing
  behavior.
- Static controls are created without `WS_TABSTOP`.

The nine UI tests pass on the Windows Vulkan development build; the earlier
eight-test suite passed on the CPU-only and ASAN/UBSAN builds, which should be
re-run for the final candidate.

## Warning and remaining manual checks

The scripted UIA session reported the prompt editor's UIA `Name` as the empty
state text even though its Win32 text and `AutomationId`/class were correct.
The prompt now starts empty, so this warning is retained for the next
Narrator/UIA pass rather than claimed as a PASS.

Still manual:

- Narrator reading quality and focus announcements.
- Physical per-monitor DPI transitions and visual clipping on real displays.
- Japanese IME composition and candidate window behavior.
- Contrast, font rendering, and subjective Markdown/code readability.

These are not claimed as automated PASS.
