---
title: Published history still holds pictures of the real screen and of private folders
type: decision
status: new
severity: 5
area: privacy-security
source: leftover:543
who: person
created: 2026-12-23
updated: 2026-12-23
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: -
---

# Published history still holds pictures of the real screen and of private folders

## Problem

Feature 543 cleaned the pictures in the tree, but Git keeps every earlier version. The public repository therefore still holds, in older commits and release tags, pictures whose window frame shows what was on the maintainer's real screen, and the unmasked versions of 77 pictures with names from the maintainer's computer - among them a long list of project folders that names customers. Only the maintainer can decide whether that is worth rewriting a published history.

## Evidence

All 3,007 different pictures of all branches and tags were looked at (`specs/543-probe-capture-privacy/fix-log.md`, *Measured before any change*).

- **Names of the maintainer's projects and customers, published:** the versions before 543 of `specs/033-replace-app-icon/screenshots/main-window-dark.png` and `main-window-light.png` (commit bd723dfd9). They list the folder of the projects, by year and customer. In `origin/main` and every tag from `v0.1.0`.
- **The real screen itself, published:** 14 files (8 different pictures) `specs/511-dark-pictview-menus/probe/captures_after8/hotkey_{disabled,enabled,focus,idle,key,partial,set}_{DARK,DEFAULT}.png` as committed in ad3b4d4b7 (2026-12-17), in `origin/main` and tag `v0.6.1`; masked in the tree since 610c4816c. Only the frame of the window is affected (31 rows at the top, 8 pixels at the other edges); it shows the desktop wallpaper.
- **Other private names, published:** the versions before 543 of the other pictures in `specs/543-probe-capture-privacy/probe/masks543.tsv`: the main windows of 032 and 034 (4 files, from `v0.1.0`) list the root of drive C, 2 of 039 (from `v0.1.0`) and 3 of 071 (from `v0.1.6`) show a strip of another window, 2 of 458 (from `v0.5.0`) the identifier (SID) of the Windows account, 64 of 512 (`v0.6.1`) the desktop's files, recent pictures and folders and the identifiers of the volumes.
- **The real screen itself, perhaps still on GitHub:** the pictures of 512 before its branch was rewritten. The records contradict each other: the closing report of 512 says the branch "was never pushed"; the item `manual-checks-owed-before-the-next-release` (line *Before the next push*, 2026-12-18) says the GitHub branch `512-dark-program-wide` had been pushed before the rewrite, with 212 unmasked captures, and was deleted. According to the 512 report eight of its captures showed a browser window with readable tab titles, the others the wallpaper or other screen content. GitHub keeps commits of a deleted branch reachable by their hash. Not checked by the run, which sends nothing out; the maintainer can: `gh api repos/tandemcommander/tandemcommander/commits/77dcd2a55` (the last commit before the rewrite) and the same with `0e4a088bd`. An answer with the commit = still there; `No commit found` = gone.
- **The same, on this computer:** 12 of these pictures (`specs/512-dark-program-wide/probe/captures_before/*-window-surface__*.png`, commit 0e4a088bd) are in the local branches `worktree-agent-a3290219041f6ffae`, `worktree-agent-a41dfc1a8ddaf6fdb` and `worktree-agent-aec45d5753c60095f` (worktrees in `.claude/worktrees/`). `git push --all` or `--mirror` would publish them.
- **Pictures the maintainer supplied, left unchanged by 543, with names or identifiers of the real machine:** `specs/067-fix-drive-info-encoding/informace_o_jednotce.png` (identifier and serial number of a volume), `specs/453-modern-folder-picker/evidence/attachments/03-modern-dialog.png`, `specs/508-git-history-background-tab/evidence/attachments/tandemcommander_5Qhm98o7nU.png`, `specs/511-dark-pictview-menus/evidence/attachments/pictview_dark_1.png` and `pictview_dark_2.png`, `specs/512-dark-program-wide/evidence/attachments/codeview_2.png` and `mdview_1.png`; also the pictures of the 452 research and of the issue in 427.
- **Not pictures, seen on the way:** about a hundred committed text logs of probes hold the account's SID (features 292 - 297, 390, 391, 406, 425, 458, 473, 495, 504, 519).

## Expected

The maintainer chooses an option; for B, D and E the steps are the maintainer's (a force push, a request to GitHub, branches to delete), C becomes a work item.

## Question

Is the published history left as it is, or rewritten so that these pictures disappear from it?

## Options

- **A - leave the history.** The pictures stay reachable to anyone who opens the old commits or tags, the customer names of 033 included. The tree is clean and the build guard keeps new ones out.
- **B - rewrite the history.** `git filter-repo` replaces the listed files (by path: all 14 of 511 and every file of `masks543.tsv`) in all commits, then a force push of `main` and of all tags. Costs: every commit hash from July 2026 on changes, so the hashes quoted in `specs/`, `backlog/` and the changelog point nowhere, clones and forks must be made again, the tags of published releases move. It is not complete by itself: GitHub keeps the old commits reachable by hash until its support removes them on request (as E), and existing clones and forks keep them.
- **C - also mask the supplied pictures and the SID in the text logs, in the tree** (can be combined with all). An agent can do it with `specs/543-probe-capture-privacy/probe/mask543.py`; the old versions stay in the history under A.
- **D - remove the three local branches** (can be combined with all). `git worktree remove` for each, then `git branch -D`. Check first that nothing in them is still needed: they are 6 to 10 commits ahead of `main`. Until then push only `main` and tags by name.
- **E - ask GitHub support to remove the unreachable commits of the deleted branch 512** (can be combined with all), when the check above still finds them. It changes no hash of `main`.

## Recommendation

First the check of the deleted 512 branch, and E if the commits are still there; D in any case. Between A and B the customer names decide: if any of them must not be public (a contract, a confidentiality clause), B with the request to GitHub support is the only way to take them out, and the sooner the fewer copies exist; if they are known publicly anyway, A - the frames of 511 show only the wallpaper and no picture seen holds a password or a document. To look: `git show bd723dfd9:specs/033-replace-app-icon/screenshots/main-window-dark.png`, saved outside the repository.

## Log

- 2026-12-23 — created (source leftover:543)
