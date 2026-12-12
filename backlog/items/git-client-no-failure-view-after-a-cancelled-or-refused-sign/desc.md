---
title: Git Client: no failure view after a cancelled or refused sign-in (probe 457 Q4, Q6 fail)
type: bug
status: open
severity: 6
area: privacy-security
source: measure:459
who: agent
created: 2026-12-09
updated: 2026-12-12
verified: -
effort: ?
feature: -
related: []
depends-on: []
reason: -
---

# Git Client: no failure view after a cancelled or refused sign-in (probe 457 Q4, Q6 fail)

## Problem

Feature 457's sign-in probe `specs/457-git-sign-in-credentials/probe/signin.ps1` now fails two
rows that passed when 457 closed and when 458 re-ran it as a regression (2026-12-08 18:16,
`specs/458-git-credential-security-audit/probe/regress457/result_signin.txt`: 21 rows, 0 FAIL):

- **Q4 cancel**: a pull asks for the password, the probe presses Cancel; the probe waits 10 s for
  the run's failure view (the progress window, `TcGit.ProgressHwnd`) with the note "The sign-in was
  cancelled." - it never comes (`note '-' after 10140 ms`).
- **Q6 refused**: the stored password is refused by the server; no failure view is found
  (`failure note '-', Sign In button=-`), so the note "... refused the user name and password Git
  sent ... Choose Sign In... to replace it." and its Sign In button are not seen. The store's
  `refused` mark and the next question's warning still work.

If the product is at fault, a user whose sign-in was cancelled or refused gets no failure report
with its reason and its Sign In button - every failed authenticated pull / fetch / push.

## Evidence

Measured in feature 459 (branch `459-git-window-always-tab`, 2026-12-09), hidden desktop, the
same results on two builds:

- the build of `a479276a` (main before 459): `ROWS: 22, FAIL 3` (Q4, Q6 and one more);
- the 459 build: `ROWS: 21, FAIL 2` (Q4, Q6) - recorded in
  `specs/459-git-window-always-tab/probe/regress457_signin.txt`.

459 does not touch the progress window or the sign-in flow (its only change in `gcsignin.cpp` is
the storage of the question queue, finding F2 of 459), so the change came earlier. Candidates:
the 458 commits after the regression record - `90cb99ea` (review 16: shell echoes hide earlier
lines of a stream) and `4a437cd9` (review 17: a cut text ends as if an echo marker followed it),
both changing the failure message, the command log and the window's text.

## Expected

After a cancelled sign-in the run's failure view shows "The sign-in was cancelled."; after a
refused stored password it shows the "refused ... Choose Sign In... to replace it." note with the
Sign In button - and `signin.ps1` passes again (0 FAIL), or, if only the probe is stale, the probe
is updated to what 458 decided and passes.

## Notes

Not verified whether the product or the probe is at fault: the run of 459 measured only the probe
rows. Severity 6 if the product is at fault (a function does not work, the command log is the
workaround, every failed sign-in); only the probe stale would make it a `tooling` item of
severity 2. Start by bisecting `fd2c08fe..a479276a` with `signin.ps1 -SkipBackground`.

## Log

- 2026-12-09 — created (source measure:459)
- 2026-12-12 — moved to Next position 2
