# Data model: the Git window's tab states

## States (the strip: repository tabs + at most one page)

| State | Tabs | Page | Shown |
|---|---|---|---|
| Lone page | 0 | active | the page = the window's empty state; "+" off |
| Page active beside tabs | ≥ 1 | active | the page; "+" off |
| Repository active | ≥ 1 | none / behind | the repository; "+" on |
| ~~Empty window~~ | 0 | none | **removed** — unreachable while the window is shown |

## Transitions

| From | Event | To |
|---|---|---|
| (window created) | — | lone page (no folder) |
| lone page | repository found by any interactive route | repository active (takes the page's place) |
| lone page without a folder | a restore of the last session ends | repository active (takes the page's place) |
| lone page with a folder | a restore ends | page active beside tabs (the tab behind it) |
| lone page | folder outside a repository found | lone page with that folder line |
| lone page | Esc / Ctrl+W / x / tab menu Close / middle click | window close (`WM_CLOSE`; refused → lone page) |
| repository active, 1 tab | that tab closed | lone page (existing page with its folder, else a new one) |
| repository active | "+" / Ctrl+T / File > New Tab | page active, folder line cleared |
| page active | "+" / Ctrl+T | no change (off) |

## Saved open tabs (`OpenTabs`)

`tabs' top levels` + `PendingRestores` not among them. `PendingRestores` = the folders the start
posted as `?restore`, each removed when its `OpenPathDone` runs.
