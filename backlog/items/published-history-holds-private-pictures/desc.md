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

Feature 543 cleaned the pictures in the tree, but Git keeps every earlier version. The public repository therefore still holds, in older commits and release tags, eight pictures whose window frame shows what was on the maintainer's real screen, and the unmasked versions of 75 pictures with real folder, volume and recent-file names. Only the maintainer can decide whether that is worth rewriting a published history.

## Evidence

All 3,007 different pictures of all branches and tags were looked at (`specs/543-probe-capture-privacy/fix-log.md`, *Measured before any change*).

- **The real screen itself, published:** `specs/511-dark-pictview-menus/probe/captures_after8/hotkey_{disabled,enabled,focus,idle}_{DARK,DEFAULT}.png` as committed in ad3b4d4b7 (2026-12-17), in `origin/main` and tag `v0.6.1`; masked in the tree since 610c4816c. Only a thin frame of each picture is affected, not a whole screen.
- **Private names, published:** the versions before 543 of the 75 pictures listed in `specs/543-probe-capture-privacy/probe/masks543.tsv`: 6 of 032 / 033 / 034, 2 of 039, 3 of 071, 64 of 512. Those of 032 - 039 are in every tag from `v0.1.0`, those of 071 from `v0.1.6`, those of 512 in `v0.6.1`.
- **The real screen itself, never published:** 12 pictures `specs/512-dark-program-wide/probe/captures_before/*-window-surface__*.png` in commit 0e4a088bd, reachable only from the local branches `worktree-agent-a3290219041f6ffae`, `worktree-agent-a41dfc1a8ddaf6fdb` and `worktree-agent-aec45d5753c60095f` (their worktrees are in `.claude/worktrees/`). `git push --all` or `--mirror` would publish them.
- **Pictures the maintainer attached to items, left unchanged by 543, with names from the real machine:** `specs/453-modern-folder-picker/evidence/attachments/03-modern-dialog.png`, `specs/508-git-history-background-tab/evidence/attachments/tandemcommander_5Qhm98o7nU.png`, `specs/511-dark-pictview-menus/evidence/attachments/pictview_dark_1.png` and `pictview_dark_2.png`, `specs/512-dark-program-wide/evidence/attachments/codeview_2.png` and `mdview_1.png`; also the pictures of the 452 research and of the issue in 427.

## Expected

The maintainer chooses an option; for B, C or D the chosen steps are done by the maintainer (they need a force push or change the maintainer's own files), or become a work item where an agent can prepare them.

## Question

Is the published history left as it is, or rewritten so that these pictures disappear from it?

## Options

- **A - leave the history.** Nothing changes; the pictures stay reachable to anyone who opens the old commits or tags. The tree is clean and the build guard keeps new ones out.
- **B - rewrite the history.** `git filter-repo` replaces the listed files in all commits, then a force push of `main` and of all tags. Costs: every commit hash from July 2026 on changes, so the hashes quoted in `specs/`, `backlog/` and the changelog point nowhere, clones and forks must be made again, the tags of published releases move. It is not complete by itself: GitHub keeps the old commits reachable by hash until its support removes them on request, and existing clones and forks keep them.
- **C - also mask the attached pictures in the tree** (can be combined with A or B). An agent can do it with `specs/543-probe-capture-privacy/probe/mask543.py` once the maintainer says which names matter; their old versions stay in the history under A.
- **D - remove the three local branches** (can be combined with all). `git worktree remove` for each, then `git branch -D`. Check first that nothing in them is still needed: they are 6 to 10 commits ahead of `main`. Until then, push only `main` and tags by name.

## Recommendation

A and D. The published pictures show a thin frame and folder names, no credentials and no documents were seen in them, and a rewrite breaks every recorded commit hash without being able to recall the copies. B is right if any of the listed names or frames is sensitive to the maintainer - look at the eight pictures of 511 before deciding (`git show ad3b4d4b7:specs/511-dark-pictview-menus/probe/captures_after8/hotkey_idle_DARK.png`, saved outside the repository). C is a matter of taste.

## Log

- 2026-12-23 — created (source leftover:543)
