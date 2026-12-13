---
title: Git Client hides the stash-kept line after a cut long filter error
type: bug
status: open
severity: 3
area: git-client
source: review:458
who: agent
created: 2026-12-08
updated: 2026-12-13
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Git Client hides the stash-kept line after a cut long filter error

## Problem

When a job that stashed fails with more than 1 MiB of stderr from a multi-line filter, the message line saying the changes were kept in the stash is hidden by the second redaction.

## Evidence

gcops.cpp:879-881 redacts the cut Err before appending IDS_E_STASHKEPT; Message() redacts again via SalGitRunMessage; review round 17 SHOULD 1.

## Expected

The plug-in own lines appended to Git text stay readable; the redaction is applied once.

## Notes

- **Measured (feature 458 review round 17, at d5cc9426):**
  - In round 17's 400-file fixture, the stash line is hidden in 1,157 of 1,171 cut positions.
  - The same happens with real Git 2.51.1 stderr of `filter.x.clean=$'export T=S3CRET\nexit 3'` with `required=true`, flagged as cut. Git's `fatal: b.dat: clean filter 'x' failed` turns into `***' failed`.
  - Nothing leaks and the stash stays.
- **Why severity 3:** the user loses the hint that the changes are in the stash. It needs more than 1 MiB of stderr from a failing multi-line filter that the user configured.
- **Possible fix:** keep the plug-in's own text in a separate field and append it in `Message()` after `SalGitRunMessage`, or make the re-redaction idempotent.
- **Also:** the pre-redaction runs before `SalGitDropInternalLines`, so an internal line not in Git's form shows as `***`.
- **Moved to the Inbox:** the maintainer decided on 2026-12-08 that findings of severity 1-3 are not fixed inside feature 458.

## Log

- 2026-12-08 — created (source review:458)
- 2026-12-08 — related item git-client-sign-in-security-audit done in feature 458
- 2026-12-13 — moved to Next
