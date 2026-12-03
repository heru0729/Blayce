# Context Management Audit and Design

Date: 2026-12-04
Shared implementation: `shared/include/nexus/shared/context.h`,
`shared/src/context.cpp`.

## Before this phase

| Client | Behavior |
|---|---|
| TUI | Rebuilt the full conversation every turn and prefilled all of it. Context status was exact only after a completed generation. |
| Hub | Sent only the current prompt plus the system prompt. Previous turns were visible in the transcript but not sent to the model. |
| API Server | Handles a request at a time; no cross-request conversation store. |
| Shared | No shared context policy, compression, or budget. |

## Shared Context Manager

### Inputs

- System prompt (already includes the answer-language instruction).
- Optional existing summary.
- Verbatim history (`user`/`assistant` messages).
- Maximum context tokens.
- Exact token counter supplied by the caller (Runtime tokenizer).
- Policy ratios (defaults: 60 / 75 / 85 / 95%).

### Actions

| Ratio | Action | Behavior |
|---|---|---|
| < 60% | `none` | Send all turns |
| 60-75% | `warning` | Send all; UI can warn |
| 75-85% | `prepare` | Send all; UI can prepare |
| 85-95% | `compress` | Keep a contiguous recent window, summarize the removed prefix |
| >= 95% or over max | `rebuild` | Compress, shrink summary, drop older verbatim turns if required |

Thresholds are configurable through `ContextPolicy`.

### Generation and current-message reserve

`plan_context` accepts an explicit `reserve_tokens` value. Clients pass:

- the configured maximum new tokens, plus
- the exact token count of the current user message, plus
- a small template overhead allowance.

The planner subtracts that reserve from the model context and plans history
against the remainder. This keeps room for the current message and generation
instead of merely making the old history fit. `plan.budget_tokens` exposes the
usable budget, and `plan.fits=false` means even the protected system prompt or
the newest message cannot fit; the client refuses before generation.

The default post-compression target is 80% of the usable budget
(`ContextPolicy::target_ratio`). It is configurable. This leaves additional
headroom for the next user turn and sampling/template overhead.

### Compression rules

- The client's full history is never mutated; only the planned request changes.
- A contiguous newest window is retained (default target 60% of the window).
- The removed prefix is summarized extractively:
  - first and last removed user turns,
  - turns containing explicit constraints/decisions/TODOs/errors,
  - existing summary text.
- The summary is labelled `[Extractive conversation summary; original turns
  remain in the saved history]`.
- Summary size is capped (default 20% of the window). If the request still does
  not fit, the summary is truncated, then the oldest recent turns are dropped.
- If the current user message plus `max_new_tokens` alone exceeds the window,
  the client refuses before generation with a visible error.
- No model-generated summary is implemented. Nothing is invented or paraphrased
  as fact by the shared library.

### Metrics

`ContextPlan` records original/planned tokens, removed turn count, action, and
whether an extractive summary was used. Clients also record compression time.

## Client integration

### TUI

- Builds a plan before every generation using `Engine::tokenizer()`.
- Formats the prompt from `system + summary + planned turns + current message`.
- Rechecks the exact formatted prompt token count and reserves
  `max_new_tokens`; drops older turns/summary if needed.
- Shows a transient `Context <action>: A -> B tokens | summarized N turns |
  extractive | X ms` notice.
- `/stats` shows the last policy action and prefix-cache reuse.
- Original session messages remain unchanged and are saved normally.

### Hub

- Maintains a `chat_history_` vector for the active conversation.
- Uses the same `plan_context` and `format_chat_messages` path as the TUI.
- Appends the user turn before generation and the assistant reply on success.
- Regenerate/Edit remove the last exchange from the model history (not from the
  visible transcript) before resending.
- Opening a saved conversation parses `You:`/`NEXUS:`/`Assistant:` turns back
  into `chat_history_`.
- New Chat clears the model history.
- The context meter and `cache: N reused / M prefill` line report measured
  values from the Runtime.

### API Server

Not changed in this phase. Each request is stateless; a stateful session API
would be required for cross-request compression. This is explicitly P1.

## Limitations

- Extractive summaries can miss subtle context. Original transcripts remain on
  disk, and the summary is labelled.
- Hub History parsing is textual; malformed lines are ignored.
- Compression is recomputed per generation; no persistent summary cache.
- The API Server does not use the Context Manager yet.
- No automatic background compression (compression happens at request time).
- A model-generated summary would require an explicit user opt-in to spend
  inference time and will be added separately if needed.

## Verification

- `nexus_shared_tests`: threshold actions, compression, constraint retention,
  no mutation, unknown maximum, reserve/target headroom, protected system prompt,
  impossible single-message fit, and budgets 256/512/1024/2048/4096.
- `verify-tui-ux.py`: forced compression shows `Context policy:` and
  `summarized`; nonzero prefix reuse appears in `/stats`.
- Hub UI test with `NEXUS_TEST_MODEL`: two consecutive turns complete; the
  transcript reports cache reuse and the context meter remains present.
