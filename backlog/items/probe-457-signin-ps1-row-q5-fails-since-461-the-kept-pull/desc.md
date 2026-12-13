---
title: Probe 457 signin.ps1 row Q5 fails since 461: the kept pull result locks the repository
type: tech-debt
status: open
severity: 2
area: tooling
source: leftover:461
who: agent
created: 2026-12-12
updated: 2026-12-13
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Probe 457 signin.ps1 row Q5 fails since 461: the kept pull result locks the repository

## Problem

Feature 457's sign-in probe `specs/457-git-sign-in-credentials/probe/signin.ps1` fails row **Q5
remember** at HEAD (`pulled=False`) - only the probe is stale, the product works. Q5 answers a
pull's sign-in question with *Remember* and then starts a second pull without closing the first
pull's result. Since feature 461 a run that asked a question keeps its result window (FR-007), and
a kept result locks the repository (repository commands refused with a beep), so the probe's second
`CM_PULL` never starts. 461 adapted the older probes 449 / 451 / 452 to the kept window and the
lock, but not 457's `signin.ps1`. Anyone re-running the probe as a regression sees a false FAIL.

## Evidence

Measured 2026-12-12 at `600f0496`, hidden desktop, Debug build, `signin.ps1 -SkipBackground`:

- unchanged probe: `ROWS: 21, FAIL 1` - `Q5 remember FAIL ... next pull asked=False, pulled=False`
  (`evidence/signin_600f0496.txt`);
- a scratch copy that read the window before the second pull printed
  `view heading 'Pull finished.', locked=1, busy=False`; after `Close-Failure $frame; Idle $frame`
  it printed `locked=0`, and the whole probe passed: `ROWS: 21, FAIL 0`
  (`evidence/signin_600f0496_q5close.txt`).

The site: `signin.ps1`, block `# ---- Q5: remember`, between `$after1 = Store-Desc; $plain =
Store-HasPlain` and `New-Upstream 'q5b'`. The lock: `TcGit.Locked`, `SalGitRunLocks` in
`src/common/salgitprogress.h` (461).

## Expected

`signin.ps1` closes the kept result (`Close-Failure $frame; Idle $frame`) before Q5's second pull,
and the probe passes with 0 FAIL on the hidden desktop (Q2 included when run without
`-SkipBackground`).

## Notes

Found while measuring backlog item `git-client-no-failure-view-after-a-cancelled-or-refused-sign`
(closed as not reproduced: its rows Q4 / Q6 pass at `600f0496`, fixed by 461's
`SalGitWindowWanted`). A one-line probe change; other rows of the probe may meet the same lock in
runs that do not close a kept result - check each pull sequence while at it.

## Log

- 2026-12-12 — created (source leftover:461)
- 2026-12-13 — moved to Next
