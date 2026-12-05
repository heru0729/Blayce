# NEXUS Design System

## Principles

1. **Conversation first.** The composer and transcript are the product; other
   surfaces are supporting tools.
2. **One dominant action per context.** New chat in the rail, Send in the
   composer, Load/Import on Models.
3. **Progressive disclosure.** Generation parameters, tool permissions, and
   documentation details open on demand.
4. **Quiet chrome.** Surfaces, spacing, and type carry hierarchy; borders are
   subtle and sparse.
5. **One brand.** The node-N mark and aurora palette appear on every surface.
6. **Truthful state.** Loading, local-only, model, context, and errors are
   visible and specific, never invented.

## Color tokens

### Dark (default)

| Token | Hex | Use |
|---|---|---|
| background | `#070A12` | app canvas |
| sidebar | `#0A0F1A` | navigation rail |
| surface | `#0F1623` | cards, transcript |
| surface-raised | `#151F2F` | composer, search, inset |
| surface-hover | `#1B283C` | hover/pressed neutral |
| border | `#233044` | 1px separators/cards |
| text | `#F2F6FC` | primary copy |
| muted | `#8E9DB5` | metadata/secondary |
| accent | `#7C8CFF` | primary actions/selection |
| accent-hover | `#9AA7FF` | primary hover |
| accent-dim | `#1C2B52` | active nav / user message field |
| accent-alt | `#56E1E9` | local-only dot, active icon |
| accent-3 | `#B08CFF` | brand gradient end |
| success | `#4ADE80` | ready/loaded |
| warning | `#FBBF24` | pending/limits |
| danger | `#FB7185` | errors/destructive |

### Light

| Token | Hex |
|---|---|
| background | `#F5F7FC` |
| sidebar | `#ECF1F8` |
| surface | `#FFFFFF` |
| surface-raised | `#F4F7FD` |
| surface-hover | `#E9EEF8` |
| border | `#D8E1EE` |
| text | `#152033` |
| muted | `#62718A` |
| accent | `#5B6EF5` |
| accent-hover | `#4558E8` |
| accent-dim | `#E4E9FF` |
| accent-alt | `#0E9AA7` |

## Type scale

| Role | Font | Size | Weight |
|---|---|---|---|
| Page title | Segoe UI | 22 pt | Semibold |
| Empty-state title | Segoe UI | 22 pt | Semibold |
| Section heading | Segoe UI | 12 pt | Semibold |
| Body / control | Segoe UI | 10 pt | Regular |
| Meta / status | Segoe UI | 9 pt | Regular |
| Uppercase group label | Segoe UI | 9 pt | Semibold |
| Code | Consolas | 9 pt | Regular |

Transcript text: 10.5 pt, code 9.5 pt, user/assistant blocks separated with
space-before/after and a soft user field.

## Spacing and radius

- Base spacing unit: 6 px (metadata gaps), 8 px (control gaps), 12 px (group),
  18 px (section), 32 px (page gutter).
- Card radius: 14 px.
- Control radius: 10 px.
- Sidebar width: 244 px expanded, 72 px collapsed.
- Page gutter: 32 px.
- Minimum window: 1100x720.

## Components

### Sidebar navigation

- 36 px item height, 38 px pitch.
- Icon 16 px at x=14; label x=48.
- Active: `accent-dim` fill, 3 px `accent-alt` bar, accent icon.
- Hover: `surface-hover` pill.
- Collapsed: icon-only 38 px square with tooltip.

### Buttons

- Primary: accent fill, white text, 10 px radius.
- Secondary: raised surface, border, text.
- Ghost: transparent, accent text; used for message actions.
- Danger: surface with danger border/text.
- Icon-only: 34x30 or 36x30; accessible window text retained; focus ring.
- Disabled: surface fill, muted text.

### Chat empty state

- 64 px brand mark.
- 22 pt "How can I help?".
- One-line trust message.
- Three prompt chips; clicking fills the composer.

### Composer

- One raised card, 154 px tall.
- Prompt: borderless multiline EDIT, 72 px, Enter sends, Shift+Enter newline.
- Right: Send (primary), Stop (danger/secondary) stacked.
- Footer: attach, generation controls, model selector, Browse, Load, clear, save,
  context/language.
- Generation drawer opens to the right of the transcript.

### Transcript

- RichEdit on `surface`, borderless.
- Header row with "CONVERSATION", inline status, message actions.
- Empty state uses the same card.
- User messages use a soft accent field; assistant messages stay on surface.
- Code blocks use Consolas and raised surface.
- Copy/regenerate/edit/copy-code are hidden when there is no conversation.

### Model management

- Search and compact actions above the list.
- Model list + details on the same page.
- Download/add-model controls remain in a compact bottom card.
- Destructive action uses danger semantics.

### Status and trust

- Header: green dot + "Local only".
- Sidebar bottom: model state + runtime version.
- Chat header: model/load/generation status.
- Errors inline in the transcript or status; modal only for destructive exits.

## Brand assets

- Mark: `branding/nexus-mark.svg`
- Banner: `branding/nexus-banner.svg`
- ICO: `hub/nexus.ico` (multi-size)
- Website: `website/assets/nexus-mark.svg`, `nexus.ico`
- Installer: `installer/nexus-welcome.bmp`, `installer/nexus-header.bmp`
- README: `docs/assets/nexus-banner.png`

## Motion

The native app uses short state transitions only (no decorative animation).
Hover/pressed/focus changes are immediate. Reduced motion is respected by the
website's existing `prefers-reduced-motion` rule.
