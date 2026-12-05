# NEXUS UI redesign v2

This folder is the visual audit and acceptance set for the conversation-first
redesign.

## Folders

- `current/` — the previous design before this pass (Hub cards/composer and
  the old TUI frames). Use it only for comparison.
- `final/` — the v2 Hub and TUI captures.

## Hub acceptance set

| File | What to check |
|---|---|
| `hub-chat-empty-1320x860-en-dark.png` | first launch: flat shell, Chat header, one composer |
| `hub-chat-seeded-1320x860-en-dark.png` | right user bubble, left NEXUS mark/name/reply |
| `hub-chat-answer-1320x860-en-dark.png` | completed live reply and Copy/Regenerate actions |
| `hub-chat-1100x720-en-dark.png` | minimum window, no overlap |
| `hub-chat-1280x720-en-dark.png` | small desktop |
| `hub-chat-1366x768-en-dark.png` | common laptop |
| `hub-chat-1920x1080-en-dark.png` | desktop, centred 1000 px column |
| `hub-chat-2560x1440-en-dark.png` | large desktop, same column cap |
| `hub-chat-rich-1100x720-en-dark.png` | long answer, code block, table-like text |
| `hub-chat-history-1100x720-en-dark.png` | long conversation, auto-scroll to last turn |
| `hub-chat-streaming-1320x860-en-dark.png` | user sent, streaming indicator, Stop |
| `hub-model-menu-1320x860-en-dark.png` | in-conversation model picker |
| `hub-model-search-1320x860-en-dark.png` | model search filtered |
| `hub-attach-menu-1320x860-en-dark.png` | compact attach popover |
| `hub-attach-file-1320x860-en-dark.png` | attached file chip |
| `hub-generation-settings-1320x860-en-dark.png` | generation drawer |
| `hub-chat-light-1320x860-en.png` | light theme |
| `hub-chat-light-1100x720-en.png` | light theme at minimum size |
| `hub-chat-ja-1320x860-dark.png` | Japanese, dark |
| `hub-chat-ja-1320x860-light.png` | Japanese, light |
| `hub-chat-collapsed-1320x860-en-dark.png` | rail collapsed, chat expands |
| `hub-settings-1100x720-en-dark.png` | Settings remains usable |
| `hub-models-1100x720-en-dark.png` | Model management remains usable |
| `hub-history-1100x720-en-dark.png` | History remains usable |
| `hub-tools-1100x720-en-dark.png` | tool permissions, dark checkboxes |
| `hub-developer-api-1100x720-en-dark.png` | API server page |
| `hub-logs-1100x720-en-dark.png` | local logs |
| `hub-about-1100x720-en-dark.png` | about/data locations |
| `hub-dashboard-1100x720-en-dark.png` | dashboard |
| `hub-hardware-1100x720-en-dark.png` | hardware/runtime data |
| `hub-performance-1100x720-en-dark.png` | benchmark page |

## TUI acceptance set

- `tui-80x24-en-start.png`
- `tui-100x30-en-start.png`
- `tui-100x30-en-palette.png`
- `tui-100x30-en-help.png`
- `tui-100x30-en-chat.png`
- `tui-120x40-en-start.png`
- `tui-160x50-en-start.png`
- `tui-100x30-ja-start.png`
- `tui-100x30-ja-help.png`
- `tui-100x30-ja-chat.png`

TUI images are rendered from the actual `pywinpty` + `pyte` cell buffer by
`scripts/capture-tui.py`; they are not hand-drawn mocks.

## Known visual gaps

- File attachment is implemented (picker and drag/drop) and captured with a
  chip; image/vision attachment is explicitly unsupported by the current
  runtime path.
- Markdown tables and math are shown as text; code lines wrap rather than
  horizontally scroll inside one block.
- Human IME, Narrator, physical mixed-DPI, and clean-VM review remain manual.
