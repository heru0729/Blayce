# Manual Verification Queue

This queue is for checks that cannot be completed by the automated test suite in
the current environment. Automated work continues independently; these items are
presented together at release time to minimize manual effort.

Automated support scripts: `scripts/verify-cli.ps1`,
`scripts/verify-installer.ps1`, `scripts/verify-installer-recovery.ps1`,
`scripts/verify-isolated-profile.ps1`, `scripts/verify-sdk.ps1`,
`scripts/verify-uia.ps1`, `scripts/verify-virtual-lan.ps1`,
`scripts/verify-api-stress.ps1`, `scripts/verify-cli-tui.ps1`,
`scripts/verify-tui-conpty.py`, `scripts/verify-tui-ux.py`,
`scripts/verify_workflow.py`, plus `HubUiTest`,
ASAN/UBSAN/Valgrind and libFuzzer harnesses.

Phase 1 installed-build snapshot (2026-12-04, development HEAD `b945960` at
verification start; report commit follows):

- Installed CLI SHA-256 `1FDE33E45DD06391A57631BEC100A2B05C1488F1896CB6B5AA33592FB1233668`.
- Installed Hub SHA-256 `89EE0372A6A7674912699E878F659FFAD6FB7032647FBCDD60E64311F8B56C19`.
- Installed Server SHA-256 `E767C8F01D8CBD4CBFF319F600D7C6D49B3F3B30F12BFCEB46D35085421C644B`.
- Installed binaries match the development build; Start Menu/registry were
  restored and are preserved by the isolated installer tests.
- Current source: CTest 254/254, Vulkan runtime 213/213, CPU runtime
  195 PASS/15 SKIP, Hub core 6 cases (4 passed/2 skipped), Hub UI 9/9, Hub
  surface 1/1, CLI TUI 13/13, shared 22/22, UIA 54 PASS/1 warning,
  installer/recovery/isolated-profile PASS.
- Current ASAN/UBSAN: runtime 213/213 (unchanged runtime source), CLI TUI 13/13,
  shared 22/22; the TUI UX run (57 checks) and ConPTY run (4 checks) also passed
  with no sanitizer report. This rerun rebuilt the ASAN CLI, shared library, and
  TUI tests; it was not a full clean sanitizer rebuild.
- Windows Terminal automated smoke: Shift+Enter multiline, Enter send, Ctrl+C
  cancel, Ctrl+D exit. This is not a human visual/IME acceptance.
- ConPTY UX state machine: `verify-tui-ux.py` PASS (57 checks: `/` panel, Tab /
  Shift+Tab, arrows, Enter, Esc, palette filtering/acceptance, argument
  completion, session delete confirm/cancel, `/lang`, `/catalog`
  search/info/recommend, idle differential redraw, 40x12 no-color). ConPTY
  streaming: 4/4 PASS.
- Hub UI: `HubUiTest` 9/9 and `HubSurfaceTest` 1/1 cover page layout, sidebar,
  Chat model filter, context meter, answer-language selector, and shared
  preference persistence. Real visual/DPI/IME acceptance remains manual.
- Installer script compiles with the per-user PATH add/remove logic. A full
  install/uninstall PATH E2E was not run in this pass (backup/restore of the
  real shortcuts and environment is required).
- Manual visual inspection is still required for scrollbars, input appearance,
  selection bars, chat readability, IME, Narrator, physical DPI, and legacy
  Console.

Phase 2 snapshot (2026-12-04, development HEAD after Phase 2 commits):

- CTest 271/271; ASAN/UBSAN 214 passed, 20 skipped.
- API 10/10; tool-calling 9/9; Python SDK 7/7; TypeScript SDK 6/6;
  C++ SDK 3/3; MCP 6/6.
- Hub UI 9/9 and surface 2/2; new Dashboard/Logs/About automated checks pass.
- Installed binaries refreshed; backup
  `%TEMP%\nexus-phase2-backup-20261204-212237`.
- CLI SHA-256 `385FCDDEC13896653DD6DD64C2CDDB4C8A95E8B3241DD77BEE1727F865B9189A`;
  Hub `287D2A254E26EA212C2B3CBDE64BED2CC7D2CBA7E94B6D68364F43DB1D764615`;
  Server `829367C5C820CAD3F140AC8F6A55CCCDDAE9AF8C1D8FEEE44FCA5FAF728B1C86`.
- Hybrid Vulkan prefix measurement: 16/20 cached (80%), TTFT 8.6 -> 3.4 ms,
  single paired tiny-model run.

Phase 3 snapshot (2026-12-04, development HEAD before final Phase 3 commits):

- Windows clean build: CTest 277/277; Windows ASAN/UBSAN 220 Pass / 20 Skip.
- Linux clean CPU build (WSL Ubuntu): 222/222; Linux ASAN/UBSAN 171 Pass /
  28 Skip.
- Hub UI 9/9; Hub surface 3/3 including tool approval/denial.
- TUI ConPTY 4/4; TUI UX PASS; CLI PASS.
- Installer `NEXUS-1.1.0-phase3-dev-Setup.exe` install/uninstall/reinstall/PATH
  smoke PASS; RC tags/artifacts untouched.
- axe-core: 0 WCAG A/AA violations on all 30 audited pages; gradient
  contrast incomplete/manual; Contact and Explorer included.
- Real Mistral-7B-Instruct Q4_K_M is present locally and was measured; no model
  was downloaded. **Historical Phase 3 result: 14/17**; the final increment
  reached **17/17** after prompt-policy and JSON Schema fixes (see below).
- 30-minute API soak: **PASS** with admission control (68,350 requests,
  0 failures, 29,560 expected 503, 0 timeouts, 0 unexpected 5xx, 0 crashes).
  Pre-admission timeout runs are retained as historical failures. See
  `docs/PHASE4_VERIFICATION.md`.

Final 1.0.0 increment snapshot (2026-12-05, `development`):

- Windows CTest **289/289**; Linux CTest **225/225** (including C++ SDK).
- Windows ASAN/UBSAN **232 passed / 20 skipped**; Linux ASAN/UBSAN **171
  passed / 28 skipped**; C++ SDK 3/3 on both platforms.
- Real Mistral prompt-based tool calling **17/17** after policy and JSON Schema
  fixes; missing/empty arguments and wrong types now return 422.
- FIFO admission and queued-client disconnect E2E **PASS**; disconnect counter
  reaches 1 and waiters return to 0.
- 60-minute soak **PASS**: 17,600 requests, 0 failures, 6,893 expected 503,
  240 expected 422, 0 timeouts/5xx/crash; p95 2,031 ms. Final FIFO build also
  passed a 10-minute soak with 2,966 requests and 0 failures.
- OpenAPI 3.1 validator PASS (16 paths, 18 operations); API Explorer browser
  E2E returned 200; Prometheus `/metrics` PASS.
- Website 30 pages; Contact and Explorer; axe 0 violations on all 30 pages.
- Installer rebuilt and verified; isolated-profile E2E PASS. Clean VM still
  NOT RUN because Windows Sandbox is absent.
- Coverage gate PASS (engine 82.56%, shared 78.80%, SDK 71.68%, non-test total
  62.58%; exact values in the final report).

Earlier RC.9/post-RC.9 evidence remains in the referenced reports. Manual items
below remain.

New automation scripts: `verify-uia.ps1`, `verify-virtual-lan.ps1`,
`verify-isolated-profile.ps1`, `verify-installer-recovery.ps1`,
`verify-api-stress.ps1`, and `verify_workflow.py`. Results are in
`docs/UI_AUTOMATION_REPORT.md`, `docs/VIRTUAL_LAN_VERIFICATION.md`, and
`docs/CLEAN_ENVIRONMENT_AND_INSTALLER_RECOVERY.md`.

Status values: PASS, FAIL, NEEDS MANUAL, NOT RUN, BLOCKED, PENDING, READY,
REQUIRED, COMPLETED, CANCELLED.

| ID | Verification | Priority | Environment | Estimated | Release required | Status |
|---|---|---|---|---|---|---|
| MVQ-01 | Clean Windows 11 VM end-to-end: install, Hub launch, model load/inference, CLI, API Server, update, uninstall, user-data retention, Japanese/space paths | P0 | Clean Windows 11 x64 VM, no MinGW/Vulkan SDK | 30-45 min | Yes | NOT RUN (Windows Sandbox absent; isolated-profile E2E PASS on same OS/user) |
| MVQ-02 | Windows-specific memory-safety run: ASAN/UBSAN covering Win32, Winsock, Hub, Server/API, and Vulkan | P1 | Windows with Clang64 ASAN/UBSAN runtime | 30-60 min | Yes | PASS (Clang64 current source) |
| MVQ-02b | MSVC-ABI ASAN/UBSAN run | P2 | MSVC Build Tools/Windows SDK + MSVC sanitizer runtime | 30-60 min | Recommended | BLOCKED |
| MVQ-03 | Hub visual/DPI/accessibility acceptance: 100/125/150/200% scaling, resize, keyboard focus, Markdown/code styling, History open/delete/new, copy/regenerate/edit-last, tool approval panel | P1 | Windows desktop, 1080p and high-DPI display | 25-35 min | Yes | NEEDS MANUAL (automated 9 UI + 3 surface PASS) |
| MVQ-04 | TLS reverse-proxy/LAN security: certificate validation, API key, SSE unbuffered, 401/429/503, client disconnect/cancel, multiple clients | P1 | Second machine or LAN + Caddy/nginx + certificate | 20-30 min | Yes if LAN is supported | NEEDS MANUAL (virtual LAN PASS; client-disconnect E2E PASS; real LAN/TLS NOT RUN) |
| MVQ-05 | Code signing / SmartScreen / Defender scan of Setup and executables | P2 | Signing certificate and clean Windows VM | 15 min | Recommended | NOT RUN |
| MVQ-10 | Interactive TUI acceptance: Windows Terminal / PowerShell / legacy Console, Shift+Enter, Ctrl+C, resize, scrolling, Japanese IME, SSH | P1 | Real terminals and Japanese IME | 20-30 min | Yes | NEEDS MANUAL (WT/ConPTY automated PASS incl. /lang, /catalog, differential redraw; IME/mouse/legacy Console NOT RUN) |
| MVQ-11 | Shared language/context consistency: set `response_language` in Hub, verify `/lang` in TUI; explicit-message override; context meter near limit | P1 | CLI + Hub on one Windows profile | 10 min | Yes | NEEDS MANUAL (persistence/format automated; cross-client visual NOT RUN) |
| MVQ-12 | Official website acceptance: all EN/JA pages, mobile nav, language persistence, contrast/keyboard, OG preview, 404 | P1 | Desktop and mobile browser | 20 min | Recommended | NEEDS MANUAL (30-page build/link/HTTP/OpenAPI automated; Contact/Explorer/mobile automated; visual/a11y NOT RUN) |
| MVQ-13 | Tool calling quality: model actually emits valid tool calls, forced/parallel limits, multi-turn tool result, no auto execution | P1 | Real instruct model with tool protocol | 20 min | Yes | **PASS**: real Mistral 17/17 prompt-based cases after policy/schema fixes; not native tool tokens |
| MVQ-14 | Persistent-session acceptance: user-selected directory, restart restore, backup/corruption recovery, capacity limits, delete, no external send, second-server lock | P1 | Windows profile + local API server | 15 min | Yes | NEEDS MANUAL (automated restart/recovery/concurrency/lock PASS) |
| MVQ-15 | Hub new pages: Dashboard actions, Logs open/copy, About license/data actions, Tools permissions, resize/DPI/keyboard/Japanese | P1 | Windows desktop | 15 min | Yes | NEEDS MANUAL (UI/layout/tool approval tests PASS; visual/a11y NOT RUN) |
| MVQ-18 | NEXUS conversation-first redesign: dark/light, EN/JA, 1100x720, composer/markdown/generation drawer, installer/website brand | P1 | Windows desktop + mobile browser | 20 min | Recommended | NEEDS MANUAL: automated screenshots/axe/UI tests PASS; human visual/IME/DPI review pending |
| MVQ-16 | MCP client/agent manual connection: external MCP client, reconnect after failure, timeout/cancel, permission denial | P2 | MCP client + local NEXUS API | 15 min | Recommended | AUTOMATED PASS (9 external-peer tests + real Mistral echo/deny agent); human third-party server review remains |
| MVQ-17 | 30-minute API soak and long-running memory/error review | P1 | Windows local API + Mistral/tiny model | 30 min | Yes | **PASS**: 60-minute final soak plus 30-minute high-load admission run; details in `docs/PHASE4_VERIFICATION.md` |
| MVQ-06 | Subjective output quality/Japanese generation on TinyLlama/Mistral, CPU and GPU, long prompt | P2 | Validated AMD machine + models | 15 min | Recommended | NEEDS MANUAL (Mistral Japanese/128-token smoke PASS; quality review pending) |
| MVQ-07 | CI execution on a real runner (GitHub Actions or self-hosted) with artifacts and failed-test propagation | P1 | Remote repository/runner and push approval | 20-30 min | Yes | BLOCKED (hosted); local graph PASS |
| MVQ-08 | NVIDIA/Intel/ARM64/Linux GPU, real multi-GPU, P2P multi-PC | P3 | Unavailable hardware/network | - | No (1.x scope) | CANCELLED |
| MVQ-09 | Final release approval: confirm manual results, authorize `v1.0.0` tag and any push/publication | P0 | User decision | Review report and approve | 5 min | Yes | PENDING |

## Details and fallback evidence

### MVQ-01 - Clean Windows VM

- **Environment audit:** Windows Sandbox is not installed/enabled
  (`WindowsSandbox.exe` absent). Hyper-V management (`vmms`, `Get-VM`) is not
  available; `HvHost`/`vmcompute` only support WSL. VirtualBox 7.1.10 has macOS
  and Ubuntu VMs but no Windows 11 VM/ISO. No Windows `.wim`/`.esd`/`.vhdx`
  image was found. Enabling Sandbox/Hyper-V or downloading a Windows evaluation
  ISO would require elevation, a reboot, or a multi-GB install and was not
  performed.
- **Automatic fallback already done:** RC.9 Setup silently installed to a
  Japanese/space-containing path, launched/resized Hub with a Unicode data
  directory, ran with restricted PATH, passed `verify-offline.ps1`, started the
  installed API with a key and generated text, linked the SDK, and uninstalled
  completely. `verify-installer.ps1`, `verify-upgrade.ps1`, and
  `verify-hub-smoke.ps1` automate this sequence; RC.8 to RC.9 in-place upgrade
  passed with preserved settings/conversations.
- **Post-RC.9 isolated-profile test:** `verify-isolated-profile.ps1` used a
  temporary `USERPROFILE`/`LOCALAPPDATA`/`APPDATA`/`TEMP` and a Japanese/space
  install path. It ran install, CLI, Hub, corrupted settings, API auth/
  generation, invalid model path, uninstall, reinstall, and second uninstall
  (25/25 PASS). The real `%LOCALAPPDATA%\NEXUS` tree was fingerprinted before
  and after and was unchanged. This is not a clean-OS test.
- **Impact if skipped:** Unknown clean-machine deployment failure.
- **Checklist:** use a clean Windows 11 VM (or Windows Sandbox) with no MinGW/
  Vulkan SDK; install both default and custom Unicode paths; launch Hub; import
  a model; generate on CPU and Vulkan; run CLI/API/SDK checks; reinstall after
  uninstall; verify default `%LOCALAPPDATA%\NEXUS` retention; uninstall again.

### MVQ-02 - Windows sanitizers

- **Automated result:** Windows Clang64 21.1.8 ASAN+UBSAN build completed.
  Phase 1 current run: runtime 213/213 PASS including Vulkan; Hub core 5/5;
  Hub UI 9/9; CLI TUI 8/8. Earlier runs also passed the separate GGUF fuzz
  smoke 1/1 and the virtual-LAN/TLS suite (27 checks) against the ASAN server.
  No ASAN/UBSAN report was produced.
- **Leak detection:** LeakSanitizer is not supported on Windows
  (`detect_leaks=0`); Linux ASAN/UBSAN and Valgrind remain the leak evidence.
- **MSVC-ABI status (MVQ-02b, BLOCKED):** `clang-cl` targets MSVC, but the
  machine has no MSVC Build Tools/Windows SDK, `libcmt.lib`/`oldnames.lib`, or
  the MSVC `clang_rt.asan_*` runtime. A compile-only sanitizer check succeeds;
  the link fails with missing MSVC CRT/ASAN libraries. This is not the same as
  the Clang64 PASS. See `docs/MSVC_ABI_SANITIZER.md`.
- **CI:** A `windows-asan` job using the same Clang64 configuration was added.
  GitHub-hosted execution remains `MVQ-07`.

### MVQ-03 - Hub visual/DPI/accessibility

- **Why not automated:** `HubUiTest` verifies window/control presence,
  navigation, tab-chain structure, and bounds, but it cannot judge clipping,
  contrast, Narrator speech, physical per-monitor DPI transitions, or Japanese
  IME composition.
- **Automatic fallback already done:** 9 UI tests cover seven-page minimum
  bounds, synthetic 125/150/200% DPI, onboarding, long transcript/model names,
  model load/generation, API page start/stop, keyboard tab-chain structure
  (static labels excluded; prompt/Clear/API navigation included), and Japanese
  core Chat labels under `NEXUS_HUB_LANG=ja`. The Hub now routes `VK_TAB`
  through `IsDialogMessageW` and uses `WS_EX_CONTROLPARENT`.
  `verify-uia.ps1` checks window/control names and AutomationIds, the transcript
  `Document`, the `Start chatting` CommandLink, dialog dismissal, and
  `first_run=1`. Dark/light captures were inspected at 1440x900 and 1100x720;
  Japanese captures were inspected at 1440x900. Phase 1 additionally verified
  the installed Hub title, minimize/maximize/restore/close, nonzero big/small
  icon handles, the numeric icon resource, and persisted en/ja startup labels.
  Narrator quality and Japanese IME candidate-window behavior remain manual.
- **UIA warning:** the scripted session reported the prompt's UIA `Name` as the
  empty-state text; Win32 text, AutomationId, and class were correct, and a
  direct probe in another session matched. Narrator semantics remain manual.
- **Impact if skipped:** Visual, DPI, or screen-reader defects may remain.
- **Checklist:** resize to minimum/maximized; switch tabs; open/delete a
  conversation; Markdown/code/contrast; copy/regenerate/edit-last/code-copy;
  Tab/Shift+Tab through every page; Narrator announcements; Japanese IME;
  100/125/150/200% physical per-monitor transitions.

### MVQ-04 - TLS reverse proxy and LAN

- **Why not automated:** A real second host, public CA, DNS, and production
  proxy buffering cannot be reproduced with a host-only adapter.
- **Automatic fallback already done:** loopback HTTP/TLS tests, API-key tests,
  rate limit (429), worker queue (503), SSE, disconnect cancellation, request
  limits, a 24-health/4-generation load smoke, and an actual Caddy 2.11.9 test
  (`verify-caddy.ps1`). `verify-virtual-lan.ps1` adds a host-only virtual
  adapter test (27 checks): 16 concurrent health clients, 4 concurrent
  generations, 4 separate processes, auth, SSE, disconnect/reconnect, rate
  limiting, queue backpressure, socket timeout, trusted/untrusted certificate,
  wrong hostname, and TLS disconnect. The same suite passes against the
  Clang64 ASAN server.
- **Defect fixed:** the server used to close 429/503 sockets before reading the
  request, which could turn the response into a TCP reset. It now half-closes
  and drains before close; concurrent 429/503 delivery is verified.
- **Impact if skipped:** Real LAN deployment could fail TLS/SSE or expose
  plaintext; host-only tests do not prove public CA/proxy behavior.
- **Checklist:** follow `docs/API_SERVER_SECURITY.md`; use a second host and
  public certificate, verify chain/Authorization/SSE/429/503/disconnect, and
  confirm plaintext LAN without a key is refused.

### MVQ-10 - Interactive TUI acceptance

- **Why not automated:** Full-screen raw key handling, Shift+Enter detection,
  physical resize, Japanese IME candidate windows, Narrator announcements, and
  SSH terminal behavior require real terminal/OS input.
- **Automatic fallback already done:** `nexus_cli_tui_tests` (13/13) and
  `nexus_shared_tests` (22/22) cover option/command parsing, session
  save/load/corruption including `last-chat`, plain/screen rendering, first-run
  guide, suggestion panels, no-color/small terminals, long conversations,
  Japanese text preservation, language priority/persistence, context formatting,
  and catalog search/recommendation.
  `verify-cli-tui.ps1` covers plain startup, ANSI-free output, model
  listing/loading, streaming, session save/open/rename/delete, commands,
  Japanese text, cancellation, JSON, stdin, invalid arguments, and legacy
  `nexus` no-argument behavior. `scripts/verify-tui-ux.py` (optional
  `pywinpty`/`pyte`) drives `/` suggestions, Tab/Shift+Tab, arrows, Enter, Esc,
  no-match text, `Ctrl+P` palette filtering/acceptance, model/backend/session/
  settings argument completion, session delete confirmation, `/lang`,
  `/catalog` search/info/recommend, idle differential redraw, and a 40x12
  no-color layout (57 PASS). `scripts/verify-tui-conpty.py` (optional
  `pywinpty`/`pyte`) passes startup, Enter-key command submission, prompt
  streaming/completion, and `/exit` through a Windows Pseudo Console (4/4).
  Phase 1 automated Windows Terminal smoke also passes startup, `/help`,
  Shift+Enter multiline input, Enter submission, Ctrl+C cancel, and Ctrl+D exit.
  The TUI now uses normal console input mode so Windows Terminal preserves
  Shift/Ctrl modifiers. Windows CPU/Vulkan and Linux builds pass.
- **Hub fallback:** `HubUiTest` 9/9 plus `HubSurfaceTest` 1/1 cover page layout
  at the minimum window, sidebar/nav controls, Chat model filter, context meter,
  answer-language selector, and persistence to `preferences.ini`. The
  model-dependent two-turn test verifies that Hub sends prior conversation
  context and records cache reuse. Double buffering, collapsed-rail icon font
  selection, tooltips, and EDIT/RichEdit theming are source-verified and
  build/test-covered, not a human visual check.
- **Known automation limits:** ConPTY verifies the state machine and the
  Windows input path; it cannot verify the real Japanese IME candidate window,
  Narrator speech, physical key labels on a specific keyboard, or a legacy
  Console host. Verifying that generated conversation turns remain visible
  after a large `/help` dump is covered by the interleaved-transient render fix
  and the ConPTY streaming check.
- **Impact if skipped:** A terminal-host-specific key or rendering issue and
  Japanese IME behavior may remain despite the tested TUI state machine and
  ConPTY input path.
- **Checklist:** run in Windows Terminal, Windows PowerShell console, and legacy
  Console; send/stop/newline; resize during streaming; scroll long output;
  mouse-wheel scroll and native text selection/copy; `/lang` priority
  (explicit English request while Japanese is preferred); `/catalog`
  search/info/recommend; context compression at 85%/95% with original history
  retention; nonzero prefix-cache reuse on the second turn on CPU and full-GPU
  Vulkan; hardware recommendation output; context meter accuracy near 100%;
  Japanese IME composition; SSH to a remote terminal; check N/A metrics are not
  fabricated.
  In Hub: collapse/expand the sidebar and verify tooltips/icons; switch every
  workspace and watch for white flash or overlap; change UI language and
  restart; select/answer language and confirm the CLI sees it; use the Chat
  model filter; toggle Models Catalog and verify reference/local/fit details;
  check the context meter; verify EDIT/scrollbar theming; try Narrator and
  100/125/150/200% DPI.

### MVQ-11 - Shared language and context consistency

- **Why not automated:** Cross-process visual confirmation (change Hub Settings,
  run `nexus tui`, inspect `/lang`) and subjective near-limit context behavior
  need a human session.
- **Automatic fallback already done:** `nexus_shared_tests` verifies language
  priority and `preferences.ini` round-trip; `verify-tui-ux.py` verifies `/lang`
  output/persistence and the context status line; `HubSurfaceTest` verifies the
  Hub selector writes `response_language=ja`; `HubUiTest` verifies layout.
- **Checklist:** set Answer language = Japanese in Hub and save; open `nexus`;
  `/lang` must show Japanese; ask in English and confirm the reply is Japanese
  unless the message says "answer in English"; send that explicit request and
  confirm it overrides; open a long conversation and check the context
  used/max/percentage and near-limit warning; change back to Auto in either
  client and confirm the other sees it.
- **Impact if skipped:** A persistence-path or prompt-priority regression could
  make the two clients disagree even though the unit tests pass.

### MVQ-12 - Official website acceptance

- **Why not automated:** Visual polish, keyboard traversal, contrast perception,
  mobile navigation behavior, and social-card previews require a real browser
  and human judgment.
- **Automatic fallback already done:** `website/verify.mjs` checks 28 pages,
  internal links/assets, canonical/OGP/Twitter tags, hreflang, sitemap, robots,
  and external script/style dependencies. `website/verify-http.mjs` checks HTTP
  200 for every EN/JA page, assets, and a 404 response. Desktop and narrow
  screenshots were inspected locally.
- **Checklist:** open `/` and `/ja/`; switch language and navigate; verify the
  choice persists; mobile menu opens/closes; keyboard-only navigation; focus
  outlines; check contrast and text wrapping at 360-500 px; open a product,
  performance, docs, roadmap, changelog, about, contact, and an unknown URL;
  inspect OG images with a preview tool; confirm no console errors.
- **Impact if skipped:** Visual, accessibility, or social-preview defects may
  remain even though links and SEO metadata are correct.

### MVQ-05 / MVQ-06 / MVQ-07

- Code signing/SmartScreen and subjective output quality are recommended release
  checks; automated output-reference tests pass for supported models. RC.9
  artifacts are NotSigned; Defender scanned them without a reported threat. The
  Japanese automated set is in `docs/JAPANESE_QUALITY_REPORT.md`; native-speaker
  scoring remains manual.
- CI is implemented and passes `actionlint`, `scripts/verify_workflow.py`
  (jobs/triggers/permissions/concurrency/timeouts/artifacts), and `act -l`
  (6 jobs). `act -n` cannot execute because no Docker engine is available to
  the Windows binary. GitHub-hosted execution is not performed. Pushing the
  repository or configuring a runner requires explicit user approval; no push
  has been performed.

### MVQ-08 - Out of 1.0.0 scope

ADR 0003 defines 1.0.0 as a single-PC local runner. NVIDIA/Intel/ARM64/Linux GPU,
real multi-GPU execution, and P2P are 1.x extension candidates and must not be
claimed as 1.0.0 features.
