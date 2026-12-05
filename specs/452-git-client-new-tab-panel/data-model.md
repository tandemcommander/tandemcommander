# Data model - 452

## CGcNewTabPage (in CGcFrame; never saved)

| Field | Type | Meaning | Rules |
|---|---|---|---|
| Exists | bool | the strip holds the page | at most one page (FR-003) |
| Pos | int | index into `Tabs` before which the page sits (0..Tabs.size()) | "+" creates it at `Tabs.size()`; closing a tab before it decrements; a repository replacing it is inserted at `Pos` |
| Serial | unsigned | identity of this page instance | new for every created page (1, 2, ...); requests from the page carry it; 0 = not from a page |
| Folder | wstring | the folder it was shown for (not inside a repository) | set by a not-a-repository result (FR-021/023), kept by "+", cleared when the page closes or is replaced |
| PrevTabId | int | `CGcTabRepo::Id` active before the page was activated | the close target (FR-007); 0 = none |

Derived: `PageActive = Exists && Active < 0`. Strip item count = `Tabs.size() + (Exists ? 1 : 0)`.

### State transitions

```text
        "+" / Ctrl+T / not-a-repo result                 select a repo tab
 none ──────────────────────────────────► active ─────────────────────────► inactive (in strip)
  ▲                                         │  ▲                                  │
  │  Esc / × / Ctrl+W / middle click        │  └──── "+" / Ctrl+T / not-a-repo ───┘
  ├─────────────────────────────────────────┤        result / select the page
  │  a repository chosen on the page        │
  └─────────────────────────────────────────┘  (also from inactive: a late result of this
                                                serial replaces it in place, activated)
```

## Panel item (CGcWelcome::Item)

| Field | Meaning |
|---|---|
| Cmd | `CM_B_WELCOME_OPEN` / `CLONE` / `INIT`, or `CM_W_RECENT0 + n` |
| IconId, Text, Sub | as today |
| Path, Identity | recent items: the entry's top level and identity at `Rebuild` (the command acts on these) |
| Open | recent items: open in a tab of this window (removal refused) |

## Recent entry (CGcConfig::Recent, unchanged layout)

`CGcRepoSettings` (path, identity, last use, trust hash, view, scope, order, pull mode, ...).
New operation `GcRepoForget(identity, path)`: removes the matching entry (`GcSameRepo`), returns
whether one was removed. The panel shows the first 8 entries; the *Recent* menu up to 20.

## Request origin

`OpenPath(request, interactive, pageSerial)`; `pageSerial` != 0 only for the panel's commands
on a page and for the dialogs / clone / trust question started from them.
