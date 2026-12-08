# Fix log - 458-git-credential-security-audit

Backlog item `git-client-sign-in-security-audit`; the maintainer's request of 2026-12-08 in the
session (autonomous, AFK): an independent audit of the Git Client by at least five reviewers of
separate areas, the password store first; every Git Client finding fixed in this run whatever
its severity.

## Progress

- [x] Preconditions: lock free, `main` clean, `BL check` TOTAL 0; item created, moved to Next #1
  on the maintainer's request (commit `25a60858` = HEAD0), lock acquired.
- [x] Baseline at `25a60858`: `build.cmd` BUILD SUCCEEDED; saltests 647,760 checks, 0 failed.
- [x] Audit: coordinator agent mapped the surface and defined 8 areas; 8 reviewers (R1-R8) ran
  in parallel (harnesses, Git 2.51.1 runs, local 401 HTTP and logging SSH servers, code traces;
  no GUI). Findings: `evidence/FINDINGS.md`; harnesses `evidence/R1` .. `R8`.
- [x] Specify: branch `458-git-credential-security-audit`, spec.md (commit `f124a502`).
- [x] Decision agent (Q1-Q9; decisions.md) -> clarify (2 more autonomous answers: time limits, ssh cost).
- [x] Plan (groups G1, G4, G2, G3, G5, G6), tasks (56), analyze: 0 CRITICAL / 0 HIGH; 1 MEDIUM (T019 test seam - left to G4), 2 LOW accepted.
- [ ] Implement (groups by area), each finding with a test failing before / passing after.
- [ ] Translations (gitclient module) if texts change; build full; saltests; encoding guard.
- [ ] Probes (serial, hidden desktop): 457 `signin.ps1` / `rm_askpass.ps1` regression + new rows.
- [ ] Refute-first review rounds until nothing is left to fix.
- [ ] Close: FEATURE-HISTORY, CHANGELOG, closing report, PRIVACY.md, fast-forward `main`.

## Tooling of the run

- Long commands run under `scratchpad\guard.ps1` (hard timeout, stall kill of its own process
  tree, heartbeat file); tested with a looping (killed at the timeout) and a silent command
  (killed after the stall time). Two session crons: hang watchdog and resume watchdog
  (15 min each).
- The Spec Kit branch script's `--dry-run` hung on `git ls-remote` (network / credential
  prompt); killed; the number 458 computed locally (highest `specs/` and branch number 457);
  the real run with `GIT_BRANCH_NAME` does not query the remote.

## Audit (measure first)

Areas and reviewers' summaries (details and reproductions in `evidence/FINDINGS.md`):

- R1 askpass channel: 4 findings (R1-2 severity 6: the askpass's server check identifies the
  pipe name's creator, not the instance - a squatter instance passed it in `r1.exe squat`;
  R1-1 severity 4: Low-integrity read-only clients pinned 1000 server threads).
- R2 DPAPI store: 9 findings (R2-1 severity 6: on a volume without persistent ACLs the owner is
  the stand-in Everyone, so no left copy is ever recovered and it is deleted two writes later -
  measured on a CDFS image; fuzzing 585,781 parser checks, 0 failures).
- R3 routing: 9 findings <= 4; no password reaches a wrong host (redirects, insteadOf,
  submodules, case, IDN, ports, https vs http all fail closed).
- R4 configuration and trust: 10 findings <= 4; no repository-named program runs on any
  sign-in path (marker programs for every helper / askpass / ssh key: none ran).
- R5 askpass and SSH: 6 findings (R5-1 severity 7: checkout / reset in a partial or LFS clone
  sent 6 / 78 empty SSH passwords to a local logging server; R5-2 severity 6: same in the
  background fetch with `core.sshCommand`).
- R6 secrets: 8 findings <= 3 (freed unwiped copies of the typed password, inline helper text).
- R7 UI and threads: 4 findings (R7-1 severity 4: Sign-In dialog's Git calls block the window
  thread without limit - an 8 s helper measured).
- R8 plumbing: 8 findings <= 4 (R8-1 a cancelled clone question leaves the folder; R8-2 a
  cancelled question kills a write step - `index.lock` left).

## Decisions of the run

(filled after the decision agent)

## Findings fixed

(per id: before / after, the test)

## Review

(rounds)
