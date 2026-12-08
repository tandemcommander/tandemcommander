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
- [ ] Implement: sequential group agents (rules `scratchpad/IMPL_RULES.md`) - G1 running (started ~09:50) -> G4 -> G2 -> G3 -> G5 -> G6; each finding with a test failing before / passing after.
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

### G1 pure rules (T001-T012)

Tests: `src/saltests/git458_tests.inc` (registered in `saltests.cpp`, `TestGit458`). Before: the
rows compiled by a scratch driver (`git457_tests.inc` + `git458_tests.inc`, `cl /std:c++latest`)
against the header copies of HEAD `1d45df16`: **342 checks, 35 failed - every failure a 458 row,
the 457 rows all passed**; new functions (no "before" in the header) shown by a scratch harness
against the old header / the old plug-in logic and by Git 2.51.1 runs. After: the same driver 436
checks, 0 failed; `build.cmd` BUILD SUCCEEDED; saltests **647,929 checks, 0 failed** (baseline
647,760); `check_encoding.py --strict` TOTAL 0.

- **R3-1** (port kept): `SalGitParseCredUrl` keeps a written port (`https://h:443/x` -> Git's
  `host=h:443`); `SalGitCredHostKey` / `SalGitCredHostEqual` (default port = none) used by
  `SalGitCredFind`, `SalGitCredHostAllowed`, `SalGitCredUrlMatch` and the plug-in's host compares
  (`gcsignin.cpp` remote selection, Remove, `GcSiStoreHas`, Passwords page duplicates). Before:
  `HostOf(Parse("https://h:443/x"))=="h"`, R3 rows A1 / A2 / A3 FAIL (remote `http://127.0.0.1:80`
  did not allow Git's `host=127.0.0.1:80`; a Sign-In entry for `:443` not found by Git's get);
  after PASS, plus: an entry stored as `example.com` (457) answers `example.com:443`.
- **R3-2 / R3-6 / R4-2 / R4-10** (decoded once): user, host and path percent-decoded once in
  `SalGitParseCredUrl` (Git's `url_decode`: only `%XX` with two hex digits), the path's leading
  slashes trimmed before and trailing ones after the decoding, a decoded C0 / DEL -> not Ok;
  comment corrected. `SalGitCredUrlOf` writes an address from decoded parts so it reads back the
  same (used by `SalGitAuthFailure`, `SalGitParsePrompt`, `gccred.cpp` helper lookup, Sign-In
  helper lookup, Passwords page server field). `GcSiHttpPath` no longer decodes (it returns the
  parsed path). R4-2 resolved: prompt matching compares Git's request fields with Git's raw and
  encoded texts, not the parse - rows show `https://User%40Corp.com@example.com` and the raw form
  both still match. Before: R3 C1 / C2 / G1 / G2 FAIL (`User%40Corp.com` kept, `git%68ub.com`,
  IPv6 zone not allowed), `repo%2F` kept, `%0A` accepted; after PASS. A remote whose address
  decodes to a control character now shows `IDS_SI_BADURL` in the Sign-In dialog instead of the
  user-name error (R4-10's path-specific message).
- **R3-3** (case): `SalGitPromptNames` compares scheme and host ASCII case-insensitively, user and
  path exactly. Before: R3 E1 / E2 FAIL (`http://LOCALHOST:18631` vs the lower-cased request);
  after PASS; `https://Bob@...` for user `bob` and `/Org` for path `org` still refused.
- **R3-9** (refused heals): `SalGitCredDecide(gcoStore)` in the foreground - Git's-setup mode too -
  returns `gcaReplace` for the refused entry's own secret. Before: R3 R1 FAIL (`gcaNone`); after
  PASS; background and another secret unchanged (`gcaNone`).
- **R4-5** (partial patterns): `SalGitCredUrlMatch` compares a pattern without `://` as Git's
  `match_partial_url` (host with port, user and whole path when named, as they are). Before:
  `UrlMatch("example.com","https://example.com/x")==0`, R4 test2 partial-host helper missing;
  after 1 and the helper listed. Callers now pass the user (`gcsignin.cpp` describe, `gccred.cpp`
  question) so user-scoped helpers are found.
- **R4-6** (useHttpPath): new `SalGitCredUseHttpPath` (every matching
  `credential[.<pattern>].useHttpPath` in reading order, last wins, partial hosts; Git's boolean
  values via `SalGitConfigBool`; `CSalGitScopedConfig::NoValue` for a key without `=`);
  `GcSiHttpPath` uses it on the records the dialog already reads (one Git process less). Before
  (Git 2.51.1, private config): order `[credential "https://example.com"] true` then
  `[credential] false`: `--get-urlmatch` = true, Git sent no `path=`; order `[credential] false`
  then `[credential "example.com"] true`: `--get-urlmatch` = false, Git sent `path=`. After: the
  rule gives false / true, as Git.
- **R5-5** (SSH hosts): `SalGitSshHostOf` (ssh URLs and scp-like, `[host]:port` for a port other
  than 22), `SalGitSshHostNorm`, `SalGitSshHostIn` (a password question names no port);
  `gccred.cpp` `GcSessionAllowed` / `HostIsRemote` use them. Before (scratch harness, old header
  and old plug-in logic): `SshHosts=[git.example]`, host key question `[git.example]:2222`,
  `HostIsRemote=0` (false warning); after `SalGitSshHostIn(...) == TRUE`. The `ssh_config` alias
  part of R5-5 (`ssh -G`) is not in G1 (see the report).
- **R5-1 / R8-3** (rule): `CSalGitRunClass` (values of `CGcClass`), `SalGitRunMayReachRemote`
  (every class but read, Git itself) and `SalGitRefuseAction` (data-model.md table: network /
  background -> end job, write https -> answer no, write SSH / other -> end ssh, read -> answer
  no; a write class decides before *background* - a write step is never ended). Before: the
  plug-in's `GcMayRunSsh` / `GcCredWants` list (fetch, pull, push, clone, ls-remote, lfs,
  submodule, remote) - `checkout` gave FALSE; after `SalGitRunMayReachRemote(grcWrite,false)`
  TRUE. Callers: G4 (T013 / T014).
- **R2-2** (name rule): `SalGitPortableStoreHashInput(MachineGuid, SID)` and
  `SalGitPortableStoreName(SID, digest)` -> `credentials-<SID>-<16 hex>.dat`, no digest -> the
  457 SID-only name, a malformed SID -> "" (no store). Before: the name was SID-only
  (`gccred.cpp` `GcCredStorePath`); caller and adoption: G3 (T023).
- **R6-3** (`SalGitCredEraseWiped`): wipes the erased record and each slot before it is overwritten,
  then the vacated last slot. Before (scratch harness: `GcWipe` + `recs.erase` as
  `gcsignin.cpp` does): 2 copies of the last secret left in the vector's storage; after 1 (its own
  slot), the erased secret 0. Call sites: G3 (T028).
- **R2-7** (shared limit): `SALGIT_CRED_STORE_MAX` / `SalGitCredStoreSizeOk` (16 MiB), used by the
  store read in `gccred.cpp`; the write check: G3 (T024).

457 rows changed (they encoded the old behaviour): `git457_tests.inc` `TestGitCredUrl457` -
`HTTPS://User:secret@GitHub.com:443/a/b.git` now has `Port == "443"` (R3-1: Git's host is
`github.com:443`); `TestGitAuthFailure457` - the failure URL `https://github.com/a/b.git` without
the trailing slash (R4-10: Git trims trailing slashes after decoding).

### Strings

- `IDS_SI_BADURL` (1709, new): "This remote's address contains a line break or another control
  character. Git does not sign in to such an address." (R4-10).

## Review

(rounds)
