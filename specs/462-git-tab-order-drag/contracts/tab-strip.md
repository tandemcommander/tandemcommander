# Contract: the Git Client tab strip (462; extends 452 `page-rules.md`, 459)

## Pure rules (`src/common/salgitpage.h`, saltests `git452_tests.inc`)

| Rule | Signature | Result |
|---|---|---|
| page place | callers pass `pagePos = tabs` | the page is the last strip item |
| `SalGitRestoreInsertAt` | `(const int* ranks, int n, int rank)` | `rank < 0` → `n`; else the first `i` with `ranks[i] < 0 \|\| ranks[i] > rank`, else `n` |
| `SalGitRestorePlace` | `(CSalGitPlace pl, bool restore, bool waiting, bool wanted, bool startPageActive)` | not a restore or not waiting → `pl`; `sgplNone` stays; wanted → `startPageActive ? sgplReplacePage : sgplAppendQuiet`; another restore → `sgplReplacePage` / `sgplAppendActivate` become `sgplAppendQuiet` |
| `SalGitDragSlot` | `(const int* widths, int count, int slot, int maxSlot, int x)` | widths in visual order (the dragged item at `slot`), `x` relative to the strip's first item; returns the new slot in `0..maxSlot`; stable (no oscillation) |
| `SalGitTabMoveTarget` | `(int index, int delta, int tabs)` | `index + delta` when inside `0..tabs-1` and `delta != 0`, else `-1` |

## Messages

| Message | Sender → receiver | Parameters |
|---|---|---|
| `WM_GC_TABMOVE` (`WM_APP + 4498`) | strip → frame (posted) | `wParam` = strip index dragged, `lParam` = strip index of its landing slot |
| `GC_TABS_ITEMRECT` (`WM_USER + 1`) | probe → strip (sent) | `wParam` = strip index; returns `MAKELRESULT(left, right)` in client pixels, `-1` out of range |

## Commands and keys

| Command | Key | Where | Enabled |
|---|---|---|---|
| `CM_MOVETABLEFT` | Ctrl+Shift+PgUp | repository tab context menu (*Move Tab Left*) | a repository tab active and not the first |
| `CM_MOVETABRIGHT` | Ctrl+Shift+PgDn | repository tab context menu (*Move Tab Right*) | a repository tab active and not the last repository tab |

Both work while the active repository is locked by a run (461): moving a tab does not touch the
repository.

## Observable state (probes)

- Strip window text: the items' titles in strip order joined by `" | "` (the page: *New Tab*).
- `TcGit.PagePos` = the page's strip index (now always `TcGit.Tabs`), `TcGit.StripActive`.
- Registry after the program's exit: `OpenTabs`, `OpenTabsActive`.
