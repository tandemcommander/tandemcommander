# Closing report - 455-git-client-audit
Backlog item: git-client-audit-stabilization - Git Client audit: security holes, data loss, hangs and wrong-tab actions
Outcome: closed

## What changed

Seven independent reviewers (security, user data, threads, parsers, UI and text rules, host
integration, every operation end to end) audited the Git Client plug-in. They found 55 defects,
consolidated into 48 ids (S1-S6, D1-D10, T1-T3, P1-P9, O1-O6, G1-G8, H1-H6). All 48 are fixed,
each with a test that fails before and passes after. Main points:

- **Security.** *Open Safely* lists every submodule, nested ones included. A submodule the scan
  cannot read, a reparse point or a cap counts as a finding. It neutralizes every program setting
  Git has, by name, and forbids every transport (`protocol.<x>.allow=never`). Diffs and Reset's
  lost-file list do not enter an unresolved submodule (`diff.ignoreSubmodules=dirty`).
- **User data.**
  - Discard, Remove, Reset, Abort / Skip and the conflict checkouts never touch a submodule's work
    (`--no-recurse-submodules`, `-c submodule.recurse=false`).
  - Reset Hard lists untracked files in the way and keeps them in its snapshot.
  - *Unstage All* keeps a merge.
  - Undo refuses only what it cannot undo safely (`SalGitUndoIndexGate`) and brings a resolved
    conflict back. A checkout is undone with `switch`.
- **Wrong tab.** Every follow-up job carries its tab id. A follow-up question waits while
  another question of the window is open (`WhenNoModal`), then shows its own tab. A repository
  opened meanwhile waits too (`OpenPathDone`).
- **Hangs.**
  - More than ten Git calls on the window's thread moved to workers (`GcRunPumped` / `GcPumped`).
    The ownership question's `safe.directory` read and write are among them.
  - Console merge tools are refused.
  - Diff reads are capped at 32 MiB.
  - A process-wide registry ends every Git process at a forced unload and at an unattended close.
- **Output and operations.**
  - Error messages keep their `fatal:` line.
  - The first-parent graph is right, and unusual commit messages no longer split the history.
  - A pull of a branch and a tag with the same name takes the branch.
  - A typed branch name in Checkout is that branch (G8).

## Measurements (before / after, commands)

- **Step 3, on `main` at `e71249a0`:** `measure.py` replays the plug-in's exact argument lists
  with Git 2.51.1. Before: S1 / S2 marker programs ran, D5 lost `MERGE_HEAD`, D1 lost the
  submodule's line, G2 pulled the tag. See `fix-log.md`, *Measure first*.
- **After:** the same defects are gone in the probes:
  - parts A-E plus the S3 replay: the plug-in before 455 has 48 FAIL rows, after has 0;
  - probe F (rows from the review rounds): after 0 FAIL; round 1's build 3; the pre-review build 5;
    the plug-in before 455 5.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict`: TOTAL: 0 finding(s).
- `build.cmd`: BUILD SUCCEEDED. `build.cmd full` ran with the translation refresh (198 language
  modules, `ba2c7fcb`); no UI string changed after that.
- saltests: 329,229 before, 647,434 after, 0 failed.
- Probes on the hidden desktop, registry restored identical after every run. On the final build:
  - A: 18 PASS;
  - B: 20 PASS, 2 NOT DRIVEN;
  - C: 19 PASS, 2 NOT DRIVEN;
  - D: 4 PASS;
  - E: 10 PASS, 1 NOT DRIVEN;
  - F: 8 rows PASS;
  - LEAKS, EXIT and BUGREPORTS PASS in every part.

  The NOT DRIVEN rows and their reasons are in `fix-log.md`, *Proof*.
- Regression probes of 449, 451 and 452: compared row by row with the plug-in before 455. One
  455 regression was found and fixed (G8 Checkout). The other failures exist before 455 too
  (Inbox).

## Reviews (findings and what was done)

The three rounds are in `fix-log.md`, *Review*.

- **Round 1:** 3 MUST and an S1 edge, all fixed and probed (probe F):
  - M1: a follow-up switched the tab under an open question;
  - M2: the D9 gate removed Undo of every resolve;
  - M3: Reset Hard recursed into submodules.

  S-1 and P6 went to the Inbox.
- **Round 2:**
  - MUST-1 (sev 6): a repository opened under a question took over the tab. Fixed.
  - MUST-2 (sev 4): the ownership question's Git calls ran on the window thread. Fixed.
  - MUST-3 (sev 4): H4 had no probe row. The row was added.
  - SHOULD-1 (sev 6): Abort / Skip recursed into submodules. Fixed.
  - SHOULD-2 (sev 3): every follow-up question is now held. Done.
  - SHOULD-3: FR-D9 / FR-T1 amended.
  - NOTE-1 / NOTE-2 (sev 2): to the Inbox.
  - NOTE-3: accepted with reasons.
- **Round 3:** no MUST. One SHOULD (sev 3) and three NOTEs (sev 1-2), all about the held-question
  queue. They went to the Inbox under the maintainer's rule for a round with only severity 1-3
  findings.

## Owed to a person (the lines added to the release checklist)

Two lines were added to `manual-checks-owed-before-the-next-release`:
- G7: delete a remote branch mapped by a `team/*` refspec from the sidebar;
- S6 / P9: Git detection in Options while a refresh runs, with Git LFS (no program from the
  repository's folder starts).

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The S1 edge (round 1).
- MUST-2, MUST-3, SHOULD-2 and SHOULD-3 (round 2).
- Stale NOT DRIVEN texts in probes B and C now point to the parts that drive those rows.

## New Inbox items (slug - title)

- `git-client-gui-probes-of-449-451-and-452-fail-rows-on-the`: GUI probes of 449, 451 and 452 fail
  rows on the plug-in before 455 too (leftover:455, sev 3).
- `git-client-ownership-question-and-unload-still-wait-on-git`: Git Client: closing the program
  waits up to 10 s for a background fetch (review:455, sev 2).
- `git-client-undo-of-a-discard-or-a-reset-during-a-conflict`: Git Client: Undo of a discard or a
  reset during a conflict restores only part (review:455, sev 2).
- `git-client-a-held-question-dropped-at-a-tab-close-leaves-a`: Git Client: a held question dropped
  at a tab close leaves a pull stash unannounced (review:455, sev 3).
