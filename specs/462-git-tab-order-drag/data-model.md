# Data Model: 462

## Stored (registry, `Plugins Configuration\GITCLIENT`, only with *Save history*)

| Value | Type | Meaning | Change |
|---|---|---|---|
| `OpenTabs` | UTF-8 text, top levels joined by `\n` | the repository tabs to restore | now always in the strip's order (also after a move) |
| `OpenTabsActive` | DWORD | index into `OpenTabs` of the tab active when last saved | new; absent or out of range = 0; deleted with `OpenTabs`; *Clear History* resets it |

## In memory

- `CGcConfig::OpenTabsActive` (int, -1 = none).
- `CGcTabRepo::Rank` (int, -1 = none): index in the start's saved list, set only for a tab added
  while restores are pending and named in that list.
- `CGcFrame::SessionOrder` (vector of top levels): the saved list at `CreateFrame` (empty with
  *Restore tabs* off).
- `CGcFrame::WantActive` (top level, empty = none) + `WantActivePage` (serial of the start page):
  the saved active tab still awaited; cleared when it arrives, when its restore ends without a
  tab, or when it no longer matters.
- `CGcFrame::PagePos()` = `Tabs.size()` (replaces the stored `CGcNewTabPage::Pos`).
- `CGcTabs` drag state: `PressItem`, `PressPt`, `Dragging`, `DragFrom`, `DragSlot`, `DragCount`.

## States of a drag

`idle` → (press on a repository tab) `pressed` → (moved ≥ drag distance, ≥ 2 repository tabs)
`dragging` → (release) `idle` + `WM_GC_TABMOVE` if the slot changed / (Esc, capture lost, the tab
set changed) `idle`, order restored. `pressed` → (release) `idle` + the ordinary click.
