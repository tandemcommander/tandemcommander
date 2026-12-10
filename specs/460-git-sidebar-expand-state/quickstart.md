# Quickstart: validating 460 (Git Client sidebar fold state)

## Prerequisites

- Built Debug x64: `build.cmd` from the repository root.
- Git for Windows on `PATH`.
- No `tandemcommander.exe` running (the probe refuses otherwise; it backs up and restores
  `HKCU\Software\Tandem Commander`).

## 1. Pure rules

```bat
build\tandemcommander\Debug_x64\saltests\saltests.exe
```

Expected: `0 failed`; the 460 checks are `TestGit460` (defaults, stored form, bounds, prune,
can-toggle) — see `contracts/sidebar-state.md`.

## 2. GUI probe (hidden desktop)

```bat
powershell -NoProfile -File tools\run_on_hidden_desktop.ps1 -Log specs\460-git-sidebar-expand-state\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\460-git-sidebar-expand-state\probe\probe460.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"
```

Expected: `FAIL rows: 0` — DEFAULTS (US2), TOGGLE, REOPEN-TAB, RESTART (US1), OTHER-REPO
(per repository), FILTER-NOFLIP (US3), STORED (FR-008 form), PRUNE (FR-006), LEAKS, EXIT,
BUGREPORTS PASS; CLICK-EMPTY NOT DRIVEN; registry restored identical.

## 3. Regression

The same runner with `specs\459-git-window-always-tab\probe\probe459.ps1` and
`specs\452-git-client-new-tab-panel\probe\probe452.ps1` — 0 FAIL each.

## 4. By hand (owed: *manual-checks-owed-before-the-next-release*)

1. Open a repository never opened before: WORKSPACE and BRANCHES expanded, TAGS, REMOTES,
   STASHES collapsed (Light, Dark, High Contrast).
2. Expand TAGS, collapse a branch folder, close the program, start it, open the repository: the
   same folds.
3. With no stashes, click the STASHES header: nothing changes; type in *Filter branches*, click
   headers, clear the filter: every fold as before.
