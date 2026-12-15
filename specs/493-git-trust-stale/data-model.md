# Data model - 493

## CSalGitTrustState (pure, `src/common/salgitrules.h`)

| Field | Meaning |
|---|---|
| `Untrusted` | the tab runs in Open Safely mode |
| `TrustValue` | the value the tab is trusted under (the repository's stored value at the opening; the shown set's value after *Trust*) |
| `Findings` | the findings of the last scan (what *Trust* lists) |
| `Neutralize` | `-c` values switched off (untrusted; only grows until *Trust*) |
| `Rescan` | the findings hold an include: full scan at every batch start |

Transitions: see research R3. Trusted → untrusted only through a scan; untrusted → trusted only through *Trust* with the current set.

## CGcTrustLive (plug-in, `gcgit.h`)

`CSalGitTrustState State` + `Serial` (increments on every change the window shows) + the paths and
context to scan with (`Paths`, `Top`, `Ceiling`, `SafeDir`) + `Watch` (the stamped items) + `Stamp`
(the last stamp text; empty = scan at the next check) + `Owner` / `TabId` (where the change is
posted) + `Lock` (state) and `ScanLock` (check + scan).

## Stamp item

`F <path>` → `exists|size|write|creation|sha256-or-"big"`; `D <path>` → the sorted entries
`name|attributes|size|write|creation`.
