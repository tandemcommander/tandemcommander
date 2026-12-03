# Quickstart — validating the Git Client (449)

## Prerequisites

- Git for Windows ≥ 2.41 on `PATH` (`git --version`), optionally Git LFS (`git lfs version`).
- VS2022 build tools; Python (encoding guard).
- During development `plugins.cfg` carries `gitclient=on` **unstaged** (research D29); the
  committed line stays `off` until the closing change.

## Build

```batch
build.cmd                 :: Debug x64 incremental, builds gitclient when plugins.cfg says on
build.cmd full            :: + language modules (the closing change: gitclient .slt files)
build\tandemcommander\Debug_x64\saltests\saltests.exe   :: pure rules incl. git449_tests.inc
python tools\check_encoding.py --strict
python tools\brand\fluent-icons\check_iconset.py
```

## Fixture repositories (no network)

`powershell -File specs\449-git-client-plugin\probe\make_fixtures.ps1` creates under
`%TEMP%\tc449\`: `linear` (100 commits), `branches` (merges, octopus, criss-cross, tags,
stash), `status` (staged / unstaged / untracked / renamed / conflicted, names with `*`, `[`,
emoji, a leading `-`, a CP1250 file, a CRLF file, a file without final newline, a 12 MB
binary), `remote.git` (bare) + `clone` (ahead 2 / behind 1), `lfs` (when Git LFS exists),
`big` (generated 100,000 commits for the performance probe).

## Scenarios (each a probe row, hidden desktop)

| # | Scenario | Expected |
|---|---|---|
| 1 | Panel in `%TEMP%\tc449\branches\sub`, Ctrl+Shift+G | Git window on the repository root, History rows within 1 s |
| 2 | Same repository again via a SUBST drive | the existing tab activates |
| 3 | Panel inside an archive / on FTP | containing folder opens / message with Recent and Browse |
| 4 | History of `branches` | graph golden image rows (lanes continuous, colours), badges |
| 5 | Select a file in History, no *Show Diff* | no `git diff` in the command log (SC-015) |
| 6 | *Show Diff* (Ctrl+D) | diff window, unified ↔ side-by-side toggle |
| 7 | File Status of `status`: stage hunk, stage 3 lines, commit | commit equals `git add -p` result byte for byte (SC-006) |
| 8 | Discard a hunk, then Undo | file bytes restored from the snapshot ref |
| 9 | Discard an untracked file | in the Recycle Bin |
| 10 | Fetch / pull / push against `remote.git` | progress, ahead/behind counts |
| 11 | Branch, merge with conflict, Mine / Theirs, continue | banner and conflict list behave |
| 12 | Theme switch Dark ↔ Light with the window open | full repaint, pixel probe finds no light chrome in Dark |
| 13 | Window widths 1280 / 1000 / 860 / 720 | collapse steps; screenshots for the visual review |
| 14 | Close the program during a long local write | *Wait for it / Cancel closing*; git not killed |
| 15 | `big`: open History | first rows ≤ 0.5 s, UI responsive, full graph ≤ 3 s |

Rows that need a real keyboard, the clipboard, a credential prompt or a real network server are
NOT DRIVEN and become release-checklist lines.
