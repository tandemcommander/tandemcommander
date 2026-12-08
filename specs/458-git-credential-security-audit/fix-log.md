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
- [x] Implement: six sequential group agents (rules `scratchpad/IMPL_RULES.md`): G1 `08247846`, G4
  `1ceb73d2`, G2 `a8916bd1`, G3 `0e88d2f5`, G5 `e304b66c`, G6 `6425ca98`; every finding with a test that
  failed before and passes after (sections below).
- [x] Translations (gitclient: 4 new texts x 8 languages, 11 pins); `build.cmd full` BUILD SUCCEEDED
  (198 language modules); saltests 648,228 checks, 0 failed; encoding guard TOTAL 0.
- [x] Probes (serial, hidden desktop): 457 `signin.ps1` / `rm_askpass.ps1` / `flicker.ps1` regression PASS; `probe458.ps1` after round 17: 32 pass / 0 fail / 1 owed to a person (G2-R1-2).
- [x] Refute-first review rounds: 17; round 17 found nothing of severity 4 or more (severity 1-3 to the Inbox, the maintainer 2026-12-08).
- [x] Close: FEATURE-HISTORY entry, closing report (the CHANGELOG entry in it - no `[Unreleased]` section), PRIVACY.md (G6), 5 release-checklist lines, 6 Inbox items; fast-forward `main`.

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

### G4 process, SSH, the one refusal (T013-T019, G1 leftovers A and B)

Tests: the Debug-only seam `GcTest458Run` (`gcprocess.cpp`, `#ifdef _DEBUG`: the plug-in's own
`GcRun` with its arguments and environment, a stand-in Git window that cancels every question,
the R8-4 fault flags; no product behaviour) driven by `probe/g4/seam.exe` and the fixtures of
`probe/g4/` against the audit's logging SSH server (`evidence/R5/sshsrv.py`, 127.0.0.1:22958) and the
R4 401 server, private `HOME` / `GIT_CONFIG_GLOBAL`. "Before" = the plug-in at `08247846` with the
seam added (built into scratch). Results: `probe/g4/results.log`. Pure rows: `git458_tests.inc`
(`TestGitUrlMatchEscapes458`, `TestGitSshAncestors458`, `TestGitRefuseFor458`,
`TestGitUserPrograms458`, `TestGitSshAlias458`); scratch driver `probe/g4/pure`: before 446 checks,
3 failed (leftover B), after 554 checks, 0 failed. `build.cmd` BUILD SUCCEEDED; saltests **648,047
checks, 0 failed** (G1: 647,929); `check_encoding.py --strict` TOTAL 0.
Command: `bash probe/g4/fixture.sh <plug-in folder> <work folder> t1 ... t11`, `https_bg.sh`,
`timing.sh`.

- **R5-1 / R8-3** (write steps reach a remote with no session and no batch mode): `GcCredWants` =
  `SalGitRunMayReachRemote` for every Git run but the merge tool's and `git credential` (the Sign In
  dialog's approve / reject); `GcRun` gives every such run the ssh handling (SshAsk in the
  foreground with a Git window, `ssh -o BatchMode=yes` otherwise) unless the user chose the ssh
  command (`GIT_SSH`, `GIT_SSH_COMMAND`, `core.sshCommand`). Before: t1 checkout in a blobless
  clone 6 empty passwords, t2 `reset --hard` in an LFS clone 78 (13 connections); t5 (a Git
  window) asked nothing and sent 6. After: t1 0, t2 0 (13 batch-mode connections), t5 one question,
  0 empty, no `index.lock`.
  One `git config --show-scope --show-origin -z --get-regexp ^core\.(sshcommand|askpass)$` per run
  replaces the separate `core.sshCommand` and `core.askPass` queries (`SalGitUserPrograms`).
  Cost (`timing.sh`, 15 runs, median): stage 46 ms / 1 Git process -> 78 ms / 2; commit 63 ms ->
  110 ms (a write step now pays the one query); a network step: 3 Git processes -> 2.
- **R5-2 / R5-3 / R8-4 (unanswered question)** (one refusal function): `GcRefuse` in `gccred.cpp`
  serves every refusal - Cancel, abandoned (run ended, window closed, post failed, unload),
  background, untrusted, no owner, a client that disconnected - before its "no" is written, on
  `SalGitRefuseActionFor` (G1's `SalGitRefuseAction` + below): a network / background run's job
  ends; a write step is never ended - an SSH question ends only the asking ssh. A question of a
  run whose earlier question was cancelled is refused without a dialog. Before: t3 background
  fetch with `core.sshCommand` 6 empty passwords; after: 0, the job ended (exit 1).
- **R8-2** (Cancel killed a write step): before t4 (pull, the LFS smudge's ssh question cancelled):
  the pull's job ended, `index.lock` left; after: `index.lock` no, one question, 0 empty passwords.
  The asking ssh is found by walking up from the askpass client (`GetNamedPipeClientProcessId` ->
  the handle kept from admission, `NtQueryInformationProcess` parent ids, each ancestor opened with
  `PROCESS_TERMINATE | PROCESS_QUERY_LIMITED_INFORMATION`, `IsProcessInJob`, created no later than
  its child, never the run's top-level Git recorded at `GcCredAttach`): `SalGitSshAncestorsToEnd`
  ends every `ssh.exe` up to the first other process, the outermost first. Measured (`chain.cpp`):
  MSYS ssh (`usr\bin\ssh.exe`) runs the askpass from a **fork stub** - askpass <- ssh.exe (stub) <-
  ssh.exe (real) <- git; Windows OpenSSH runs it directly (askpass <- ssh.exe). No verified
  ancestor: the answer is "no" and `Out.SshLeft` records it; `Out.Cancelled` is still set.
- **R8-4** (no job, failed assignment): no job -> no session, ssh in batch mode (t10, Debug fault
  flag 16: `GIT_SSH_COMMAND=ssh -o BatchMode=yes`, 0 empty passwords; HEAD's environment for the
  same run, t10head: 3); a session run whose process cannot be put in its job is ended while
  suspended and reported as a start failure (t11, flag 8: started=0, starterror=5, 0 connections).
- **R5-6** (merge tool): before t6: the tool's Git ran with the plug-in's `SSH_ASKPASS`,
  `SSH_ASKPASS_REQUIRE=force`, `LC_ALL=C`, `LANGUAGE=C`; after: none of them (inherited values
  kept as they are), `GIT_TERMINAL_PROMPT=0` and batch-mode ssh kept, no session.
- **R8-5** (clone's `core.askPass` without includes): before `git config --global --get
  core.askPass` (a named file reads no includes); after the merged query reads all scopes (includes
  on by default - checked: a value from an `[include]` file is listed) and for a clone counts only
  global / system values, any `includeif.*` there as the user's choice of both programs
  (`TestGitUserPrograms458`).
- **R4-4** (untrusted write steps asked the user's helpers): every untrusted non-read run has a
  session (`-c credential.helper=` + the answer-nothing askpass) also in the foreground; the
  inherited `GIT_ASKPASS` / `SSH_ASKPASS` are dropped for untrusted and background runs. Before t7
  (`r4_7.sh` = `evidence/R4/test7.ps1` through the seam): 4 markers (user helper + user
  `GIT_ASKPASS`); after: 0.
- **R5-5 alias** (G1 leftover A): with Git's own ssh only, the session resolves its remotes'
  ssh_config aliases once with `ssh -G [-p port] -- <alias>` (2 s limit, own job;
  `SalGitSshAliasOk`, `SalGitSshConfigHost`); a question for the resolved host is a remote's. Before
  t8 (`Host g4alias` in a private `~/.ssh/config`): remote=0 (the warning); after: remote=1.
- **Leftover B** (`%2F`): `SalGitCredUrlMatch` compared the decoded pattern path, so `a%2Fb` matched
  `a/b`; now both paths are compared in Git's urlmatch form (`SalGitUrlPathKey`: an escape of a
  reserved character stays escaped). Before: 3 rows FAIL (`a%2Fb` vs `a/b`, `a%2fb` vs `a/b/c`,
  `a%3Ab` vs `a:b`); after: pass.

Found and fixed on the way:
- One cancelled LFS question produced 13 dialogs (git-lfs retries every object): a run whose
  question was cancelled gets "no" without a dialog (t4: 13 -> 1 question).
- `git credential approve / reject` (a write step) would have received a session and the Git
  Client's helper among Git's own; excluded in `GcCredWants` (t9: 0 `credential.helper=` options).
- The first cut of the one refusal ended the job for an https question of a background /
  untrusted fetch: Git's "could not read Username for '...'" disappeared, and 457's band note
  names the server from it (`https_bg.sh`: git-message 1 -> 0). `SalGitRefuseActionFor`: an https
  question refused without the user is answered "no" only (Git never sends an empty https
  password); the user's Cancel still ends a network run; SSH as G1's table. After: 1 / 1.
- The Debug seam loads the plug-in without the program: `GcCredStorePath` / `GcCredServerEnsure`
  guard `SalamanderGeneral` (NULL only there).
- `probe/g4/r4_7.sh` runs a copy of `srv401.py` (it logs next to itself - the evidence folder
  stays untouched).

Open (not fixed, for the review; the first two fixed in G2 as L1 / L2):
- t4: the LFS endpoint's question shows remote=0 - `lfs.url` is not among the run's remotes, so
  an LFS-over-ssh question carries the "not one of this repository's servers" warning.
- A user-chosen ssh command in a run whose session could not be made (no job) still gets the
  forced askpass with no channel; it answers nothing, so that ssh may still send empty passwords
  (as before 458).
- The merge tool's run has no session (decision of R5-6: the tool is the user's program).

### G2 the askpass channel (T030-T035, G4 leftovers L1 and L2)

Tests: the Debug-only seams `GcTest458Chan` (`gccred.cpp`) and `GcTest458Purge` (`gcframe.cpp`)
driven by `probe/chan458/chan458.exe` - the plug-in's own server, descriptor builder, accept thread,
`GcServeClient`, `GcHandleAskpass`, `GcSessionAllowed` and WM_DESTROY drain, with the clients of
`evidence/R1/r1.cpp` (Low-IL and Medium opens, 1000 stalled read-only clients, a normal client, an
askpass killed during its question); R1-4 and L2 through G4's `probe/g4/seam.exe` (new flag 32) and
`fixture.sh t12` / `t4` (logging SSH server, private `HOME` / `GIT_CONFIG_GLOBAL`). "Before" = the
plug-in at `1ceb73d2` with the seams added first (no behaviour change; built, copied to scratch, run).
Results: `probe/chan458/results.log`. Pure rows: `git458_tests.inc` `TestGitClientGone458`,
`TestGitLfsSsh458` (a new parameter / function: the rows do not compile against the header before;
the plug-in's behaviour before is the seam's). `build.cmd` BUILD SUCCEEDED; saltests **648,207
checks, 0 failed** (G4: 648,047); `check_encoding.py --strict` TOTAL 0.
Command: `CH=chan458.exe W=<work> bash probe/chan458/run.sh <plug-in folder> label served restart
allowed purge askwatch flood_low flood_med`.

- **R1-1 / R1-2** (no label; FlushFileBuffers): `GcPipeSd` (every instance, first and later) = the
  owner-only DACL + `S:(ML;;NWNR;;;<SID of the process token's TokenIntegrityLevel>)`; no label SID ->
  no descriptor -> no server (fail closed). `GcServeClient` waits for the client's close with a
  1-byte `GcPipeIo` read (10 s, the server's stop ends it) instead of `FlushFileBuffers`. Before:
  `sddl=D:P(A;;GWGR;;;<user>)`, a Low-IL read-only open OPENED; 1000 Low-IL stalled clients held 1000
  server threads, **1000 still running after the stop** (the module stays mapped); 1000 Medium
  stalled clients the same. After: `sddl=D:P(A;;GWGR;;;<user>)S:(ML;;NWNR;;;ME)`, the Low-IL open
  **refused, error 5** (0 of 1000 flood connections, 0 threads); the Medium flood (same level - outside
  the threat model, Q2) holds 1000 threads until the stop and **0 after it** (stop 141 ms); a normal
  client still served (`ok=0` answer to an unknown token) and its worker ended with it (workers=0).
  The elevated-program squat (High vs Medium) needs elevation: probe row `G2-R1-2 NEEDS PERSON`.
- **R1-3** (dead accept thread): the next instance is retried 5 x 200 ms (the stop ends the wait);
  `GcCredServerEnsure` treats an ended accept thread as no server and starts a new one under a new
  name. Sessions keep the name they began with (`CGcCredSession::PipeName`, read under `GcSrvLock`;
  `GcCredEnvironment` no longer reads the global name unlocked). Debug fault seam `failnext <n>` (the
  next n later instances fail). Before: one failure -> the next client `open FAILED, error 2`,
  `GcCredServerEnsure` ok=1 on the same name with `alive=0` (every run got a dead channel until the
  program restarted). After: one failure -> retried, the next client SERVED, alive=1; six failures
  (beyond the retries) -> a client on the old name fails, `GcCredServerEnsure` starts a new name
  (alive=1) and a run's client on it is SERVED.
- **R5-4** (question outlives its client): while a question is shown `GcHandleAskpass` keeps an
  overlapped 1-byte read on the client's pipe in its wait; its end (the client went away, or sent
  data the protocol does not allow) abandons the question - the dialog's `GcSiWatch` timer closes it -
  and refuses through `GcRefuse` with `clientGone`. The refusal rule (`SalGitRefuseActionFor`, new
  parameter) ends nothing for a client that went away: no answer can reach it, ssh already read its
  end, and the one program that ends its askpass on purpose is ssh with a FIDO key's notice
  (`SSH_ASKPASS_PROMPT=none`, ended once the key is touched - the sign-in goes on; ending the job
  would end the sign-in the user just confirmed). Decision of the implementer (decisions Q9 R5-4 asks
  for "abandoned and dialog closed"; Q5's list has no "client gone"); contract C2.4 says so. No askpass
  change (`SSH_ASKPASS_PROMPT` handling would need new UI - Q9). Before (`askwatch`: a network run's
  `alice@127.0.0.1's password:` client killed after the window got the question): `withdrawn=0`
  after 3 s (until the run ended). After: `withdrawn=1 ms=47 job-running=1`. GUI row `G2-R5-4`.
  (Amended by review round 1, V1-5 - see *Review / Round 1*: a password or passphrase question whose
  client went away is now refused as any refusal nobody chose - `askwatch` `job-running=0`; only a
  notice ends nothing.)
- **R1-4** (token copies): `GcCredEnvironment` builds the variable in one reserved buffer and wipes
  the token's conversion; `GcEnvironment` reserves the block once and wipes each variable after
  copying; `GcRunRaw` wipes the block right after `CreateProcessW` and on every way out (a guard).
  Before (seam flag 32, 20 runs of a write step with a session): the token's UTF-16 text found in the
  process's memory at the run's end in 20 / 20 runs (17 x 1, 2 x 2, 1 x 3 - our block). After: 0 in
  15 / 20, 1 in 5 / 20 - the found copy is a whole environment block in the process heap (context
  printed by the seam): the system's own copy (`CreateProcessW`'s process parameters, freed by ntdll
  without wiping) - out of the plug-in's reach; the token is per run and admits nothing once the run
  ended. (The Debug CRT fills freed blocks, so the count shows live and system copies only.)
- **R7-3** (purged questions): `GcFrameDestroyDrain` (the Git window's WM_DESTROY) frees queued
  `WM_GC_SIGNIN` (`GcSignInFreeMessage`: answered "no") and `WM_GC_OPENPATH` (the string) with
  `PeekMessageW(PM_REMOVE)` after `GcSignInWindowDestroyed` cleared the owner; `GcHandleAskpass` posts
  under the session's lock, so nothing is posted to the window after that. The comment at
  `GcFreeDeadWindowMessage` corrected (DestroyWindow removes posted messages). Debug counter
  `CGcSignInRequest::Live`, checked at the plug-in's unload (debug output line). Before (`purge`: a
  question and a path posted, the window destroyed): `requests-alive=1 queued-after-destroy=0`;
  after: `requests-alive=0`.
- **R8-8 a** (allowed set computed per request): `GcSessionClaim` / `GcSessionComputed` - the first
  request computes the session's servers (and its ssh_config aliases), a request at the same time
  waits on a condition variable (the run's end or the server's stop ends the wait). Before
  (`allowed`, 3 remotes / LFS keys): 6 Git processes per computation, 12 / 24 for 2 / 4 requests at
  once; after: 9 for 1, 2 and 4 at once (the 3 more are L1's).
- **L1** (LFS endpoint warned "not a remote"): for a trusted run `GcSessionAllowed` also reads
  `lfs.url`, `lfs.pushurl`, `remote.<name>.lfsurl` / `lfspushurl` from Git's configuration (the same
  `git config -z --get-regexp` call as the submodules; never the repository's `.lfsconfig`, which the
  repository's content names), each rewritten by `ls-remote --get-url` (insteadOf), and the https
  server Git LFS derives from an SSH address (`SalGitLfsSshAllowed`: git-lfs's EndpointFromSshUrl,
  host without user and port). Never for an untrusted run (its questions are refused unseen, F1).
  Why this sends no stored password to a host the repository chooses: the set only decides the "not
  one of this repository's servers" warning and the Remember box of a question the user answers; a
  stored entry is only ever given to Git for the host it was stored for (`SalGitCredFind`).
  (Corrected by review round 1, N3: the earlier text also said "the configuration read is the user's
  own (not the repository's files)" - not so: `submodule.<name>.url` in `.git/config` is copied from
  the repository's `.gitmodules` by `git submodule init`, and `SalGitLfsSshAllowed` is applied to every
  address of the set, the submodules' too; so the set may name a host the repository's content chose -
  it still only decides the warning and the Remember box, and a stored password still goes only to
  its own host.) Before (`allowed`, trusted):
  `http=https://up.example.test ssh=[git.example.test]:2222`; `fixture.sh t4` (LFS over ssh,
  `lfs.url`): `question ... remote=0`. After: trusted adds `https://lfs-push.example.test`,
  `https://lfs.example.test`, `https://git.example.test` (derived), `https://lfs-ssh.example.test`,
  ssh `lfs-ssh.example.test`; untrusted unchanged; t4 `remote=1` (0 empty passwords, no index.lock).
- **L2** (user's ssh command, no job): a run that may reach a remote (`GcCredWants`) whose job cannot
  be created is not started (`StartError` = the job's error, else `ERROR_NOT_ENOUGH_QUOTA`), as a run
  that cannot be put in its job (G4 t11). Before (`fixture.sh t12`: `core.sshCommand ssh`, Debug fault
  flag 16, a Git window): started=1, `SSH_ASKPASS` = the askpass with no channel, **6 empty passwords**;
  after: started=0 starterror=1816, 0 connections. G4's t10 (no job, Git's own ssh) changes the same
  way: was batch mode (0 empty), now not started. The merge tool's run (no session) still runs without
  a job.

Regression (after): `fixture.sh` t1, t3, t4, t5, t11: 0 empty passwords, no `index.lock`, t4 / t5
one question each.

### G3 the store and the Passwords page (T020-T029)

Tests: `probe/store458/` - `store458.cpp` runs the store code **extracted** from `gccred.cpp`
(`// secrets` .. `// sessions`) with shims, every store in the harness's scratch folder (never
`%LOCALAPPDATA%\Tandem Commander`); "before" = the code of `a8916bd1` (HEAD before G3), "after" =
the working tree (`build.sh before|after <dir>`); the FAT rows use the CDFS image of
`evidence/R2/mkiso.ps1` mounted at `H:` (`Mount-DiskImage`, no administrator needed): measured
file system CDFS, flags `0x01080005`, no `FILE_PERSISTENT_ACLS`, and the stand-in descriptor (owner
Everyone) the reviewer measured there. `stress458.ps1` = `evidence/R2/stress.ps1` (3 processes x 4
threads x 60 adds, a scanner holding the files) with a verify that counts lost adds, false failures
and litter. `edits458.cpp`: saltests rows `TestGitApplyEdits458` against HEAD's Apply (copied) and
the new rule, plus the `evidence/R6/heap.cpp` T2 / T8 shapes with a scanning `operator delete`.
Results: `probe/store458/results.log`. Before: **21 FAIL** of the harness rows; after: 0 FAIL.
`build.cmd` BUILD SUCCEEDED; saltests **648,228 checks, 0 failed** (G2: 648,207);
`check_encoding.py --strict` TOTAL 0.

- **R2-1** (FAT / exFAT / CDFS copies never recovered, then deleted): `GcOwnedHere` is TRUE when the
  file's volume has no `FILE_PERSISTENT_ACLS` (`GetVolumeInformationByHandleW`, by path when the file
  cannot be opened) - DPAPI decides (only a copy this account decrypts is taken). Before: S0 the real
  CDFS file -> 0; S2 (store missing, copy {a,b}) read `missing:`, after two writes `ok:c,d,` and the
  copy gone (a, b lost); S3 (older store {a}, newer copy {a,b}) `ok:a,`, b lost. After: S0 -> 1; S2
  `ok:a,b,` then `ok:a,b,c,d,`; S3 `ok:a,b,` then `ok:a,b,c,d,`.
- **R2-3** (a newer copy this account cannot decrypt deleted two writes later): a write removes a
  left copy older than the store it read only when that copy reads here (`GcStoreReadFile` ok).
  Before: S4 the copy gone after two writes; after: kept, byte for byte; a readable superseded copy
  is still removed (control).
- **R2-4** (an access-denied lock file waited 10 s at every call): with the NT status known, busy
  only on `STATUS_DELETE_PENDING`; any other access-denied fails at once; the reason names the lock
  file (`CGcStoreLock::Why`). Before: S5 (a SYSTEM-only `credentials.dat.lock`) read UNREADABLE after
  10,000 ms, update failed after 10,000 ms with "<LOCK busy>"; after: read `ok:a,` in 15 ms (a read
  goes on without the lock, as for read-only media), the update fails in 0 ms with the system's
  "access denied (...credentials.dat.lock)". S5b (control): a lock held 300 ms is waited for (313 ms,
  then the update succeeds).
- **R2-2** (portable store per account only): `GcCredStorePath` names the portable store
  `credentials-<SID>-<16 hex>.dat` (G1's rule; MachineGuid read only from
  `HKLM\SOFTWARE\Microsoft\Cryptography` with `KEY_WOW64_64KEY`, SHA-256 with BCrypt; missing ->
  the 457 SID-only name) and `GcPortableAdopt` adopts the old SID-only file once: only while the new
  file is missing and no copy of it was left (its lock held), and only when the old file - after its
  own recovery, under its own lock - decrypts here; `MoveFileExW` without replace. Rows (child runs
  with `H_PORTABLE` / `H_GUID` / `H_NOGUID`): before - A1 the name `credentials-<SID>.dat` (no
  computer part), A2 a file of another computer is read as this one's store (UNREADABLE), A3 a write
  changed the old file, A6 another computer's MachineGuid gives the same file; after - A1 adopted
  (moved, read `ok:old,` now and at the next start), A2 the foreign file untouched (bytes equal) and
  this computer starts its own store, A3 the old file untouched when this computer's store exists,
  A4 no MachineGuid -> the SID-only name (passed before too: a non-regression row), A5 an old store
  missing with a readable left copy: recovered, then adopted, A6 another computer -> another file.
  Installed edition unchanged (`credentials.dat`). `PRIVACY.md` updated (the portable name, the
  adoption; the copies a write removes; `~RF*.TMP`).
- **R2-7** (a write above the read limit): refused before anything is written (the plain text, then
  the file's content, against `SalGitCredStoreSizeOk`). Before: S6 write 1, read state 2
  (unreadable), the 16 MiB file on disk; after: write 0 (`IDS_CS_ERR_TOOBIG`), no file.
- **R2-8** (a write reported failed whose content landed; `~RF*.TMP` litter): (a) `srrLeftAtTemp` is
  reported as done (the next read takes the copy); measuring the stress run showed two more ways a
  "failed" write landed later, both fixed: ReplaceFileW put the content in place and still failed
  (the replaced store it set aside could not be deleted - the temporary file gone and the store
  holding exactly the bytes written = done), and a failed replace's temporary file the scanner held
  could not be deleted (it is newer and readable: the next read took it). A refused replace is now
  tried again 10 x 50 ms (as the left-at-copy move); a copy that still cannot be deleted counts as
  left at the copy (done). (b) after a finished write, plain `<store>~RF*.TMP` files (the long name
  checked, never a folder or link) no newer than the store the write read are removed under the
  lock (the file ReplaceFileW set aside keeps that store's time - "older than" taken as "not newer
  than", or the write's own leftover would stay until the next write). `salsafereplace.h`
  unchanged. Before: S7 (a replace left at its copy, the copy held 1.5 s) update 0 with the copy's
  name, the next read `ok:a,b,` (a false failure); S8 an older `~RF` file never removed. Stress with
  the scanner: before 483 adds reported successful, 0 missing; 237 reported failed, **6 of them in
  the store**; 1 `~RF*.TMP` left. After (a)+(b) only: still 5-14 false failures per run (the
  reasons recorded: all a sharing violation of the replace); after the two further fixes: 708
  reported successful, 0 missing; 12 reported failed (was 237: the retried replace), **0 of them in
  the store**; 0 `~RF*.TMP`, 0 `.new-*`.
- **R2-5** (Remember / refused mark dropped silently): `CGcSignInOutcome::NotRemembered` (the
  reason) set by the Git Client's helper when the store cannot take what the run was to keep - a
  store Git offers after a sign-in to be remembered (Remember ticked, or the store chosen in Options)
  while the store is unreadable, a failed store update (not a last-use touch), a failed refused mark;
  `GcSignInNotRemembered` makes "Not remembered: <reason>" (`IDS_SI_NOTREMEMBERED`); the progress
  window's note line shows it with the Warning icon (after a failure's headline on its own line);
  `gcops.cpp` keeps it from any step of a job. The question reads the store through
  `GcStoreQuestion`: unreadable -> `CGcSignInRequest::StoreError`, and the question shows the "Not
  remembered" line instead of the Remember box (or the store-mode note). Before: S11 HEAD's question
  read the store only for the refused mark (an unreadable store not told apart); after:
  `GcStoreQuestion` unreadable 1 (`<DECRYPT>`). GUI rows `G3-R2-5a` / `G3-R2-5b`.
- **R2-6** (the Passwords page rebuilt an edited entry): `SalGitCredApplyEdits` (salgitcred.h, the
  page's `CEntry` is a `CSalGitCredEdit`): an edited entry changes in place - Created, LastUsed,
  Extra lines and the refused mark stay; refused is cleared only with a new secret; an entry moved
  to another's key replaces it; a swap of two keys keeps both secrets; erases wipe. An entry with a
  path (`credential.useHttpPath`) shows its whole address in the Server field, **read-only**: its
  server is never changed - the path belongs to that server, and carried to another one it would
  name a repository there nobody chose (decision of the implementer: add a new entry instead; the
  user name and the password stay editable). Before (`edits458.cpp`, HEAD's Apply): 21 checks, 7
  failed (Created / LastUsed / refused / Extra lost on a user-name change; a default-port spelling
  counted as a move; a swap reset Created; R6-4 below); after: 21 checks, 0 failed; the same rows in
  saltests (`TestGitApplyEdits458`). GUI rows `G3-R2-6a` / `G3-R2-6b`.
- **R6-3 / R6-4 / R6-5** (secrets left in freed memory): Remove (Sign In dialog) erases with
  `SalGitCredEraseWiped`, the page's Apply through `SalGitCredApplyEdits` (which does); the lookup
  keys of the get touch and the refused mark are `SalGitCredKeyOf` (protocol, host, path, user - no
  secret, no Extra line); Start a New Store wipes the entries' secrets before `Entries.clear()`.
  Before (`edits458.cpp`, the R6 heap shapes): T2 deleting one of two entries - 1 freed block held the
  other entry's secret; T8 a key of a record whose Extra line holds a secret - 1 block; after: 0 and
  0. R6-5 is the same wipe as the page's destructor (by reading; the page cannot run outside the
  program).
- **R3-7** (refused warning missing for path entries): the question's store lookup carries the
  request's path (`f.Path = last.Path`, `GcStoreQuestion`). Before: S9 HEAD's lookup for a refused
  `org/repo.git` entry - refused 0; after: refused 1. GUI row `G3-R3-7`.
- **R3-9 call site**: the helper's store passes `refused` and `same` (the stored secret compared in
  constant time) to `SalGitCredDecide`, whose G1 rule returns `gcaReplace` for the refused entry's
  own secret in the foreground; the update then sets `Refused = false` - checked by reading, no change
  needed (the rule's rows are G1's `TestGitRefusedHeal458`).

Found and fixed on the way:
- **GcStoreLookup without a user** compared `SalGitLower(e.Host) == f.Host`: Git keeps the address's
  case (`GitHub.com`), and R3-1's default port (`example.com:443` vs a 457 entry `example.com`) was
  not equal - a request without a user found no entry (no answer, no refused mark). Now
  `SalGitCredHostEqual` and a case-blind protocol, as `SalGitCredFind`. Before: S10 `GitHub.com ->
  -1`, `example.com:443 -> -1`; after: 0 and 1.

Left for G5 / the run: the background fetch's band does not show `NotRemembered` (a background run
never asks, and its refused mark is G5's R3-4 / Q4 territory); `PRIVACY.md` updated here for the
store (G6 may reword).

### G5 the Sign In dialog, the sign-in question, the Git window (T036-T047)

Tests: the Debug-only seam `GcTest458SignIn` (`gcsignin.cpp`) driven by `probe/g5/si.exe` and
`probe/g5/fixture.sh` (private `HOME`, no server, the real Credential Manager never run); R8-1 through
G4's seam (`GcTest458Run`, new flag 64) as `probe/g4/fixture.sh t13` against the R5 logging SSH
server. To make the dialog's Git calls testable they were first moved out of the dialog's lambdas into
functions (`GcSiRequest`, `GcSiApprove`, `GcSiReject`, `GcSiReadRemotes`, `GcSiRemoteItem`,
`GcSiGcmPlan`, `GcSiGcmApply`, `GcSiRun`; the clone's cleanup `GcCloneRemoveLeft`) with **no behaviour
change**; that plug-in (HEAD `0e88d2f5` + refactor + seams) is "before", built and copied to scratch.
Results: `probe/g5/results.log`. `build.cmd` BUILD SUCCEEDED; saltests **648,228 checks, 0 failed**
(no pure rule added - G3: 648,228); `check_encoding.py --strict` TOTAL 0. Regression after: G4
`fixture.sh` t1, t3, t5: 0 empty passwords, no `index.lock`.
Command: `GC458_LIMITMS=3000 bash probe/g5/fixture.sh <plug-in folder> <work> d a a2 c wt remotes inline limit`;
`SEAM=<g4 seam.exe> bash probe/g4/fixture.sh <plug-in folder> <work> t13`.

- **R4-1** (fill / approve / reject without the path): `GcSiRequest` always sends the remote's path
  (decoded once by G1's `SalGitParseCredUrl`); Git matches its configuration with the whole address
  and drops the path itself unless `credential.useHttpPath` says otherwise. `GcSiHttpPath` stays only
  for the Git Client's own record (Enter / Remove / Stored for in its store). Before (case d, a helper
  of `[credential "https://example.com/org"]`, useHttpPath off): request `path=`, approve and reject
  ran the helper **0** times (Enter stored nothing, Remove removed nothing, exit 0); after:
  `path=org/repo.git`, the helper ran 1 / 1. (`fill` never runs a command helper - the dialog says
  "not known" for it - so the d-fill row stays 0; its request carries the path too.)
- **R4-3** (Use Git Credential Manager named too few helpers): the confirmation's "Git asks %s first"
  now comes from `git config --includes --show-scope --show-origin -z --get-regexp ^credential\.`
  (Git's reading order, included files where they are included, URL sections) and the place Git puts
  the new line (measured with Git 2.51: `--replace-all` writes it where the last replaced line stood;
  with none, at the end of the file's last `[credential]` section, else a new section at the end); a
  URL section's helper is named with its pattern. Lines of included files and URL sections are never
  removed. Before (case a: `[include] creds.inc` with a helper, a generic helper, a
  `[credential "https://github.com"]` helper): 2 helpers still asked before GCM, the confirmation
  named **none**; after: the replaced line keeps its place, 1 helper (the included one) is asked
  before GCM and the confirmation names it.
- **R4-8** (a failed change lost the helpers): `GcSiGcmApply` writes the target file first
  (`git config --file <file> --replace-all credential.helper manager`) and removes the lines of the
  level's other file only after that succeeded. Before (a2, Debug fault `GC458_FAILWRITE`: Git refuses
  the write): the existing helper line was already gone (`helper-kept=0`); after: kept (1).
- **R4-7** (the confirmation named another file): the file is Git's own answer - `git var
  GIT_CONFIG_GLOBAL` (Git 2.42+; ~/.gitconfig if it exists, else the XDG file if it exists, else
  ~/.gitconfig), for an older Git `GIT_CONFIG_GLOBAL`, else HOME, else HOMEDRIVE+HOMEPATH when that
  folder exists, else USERPROFILE (Git for Windows' rule); "this repository only" names the common
  folder's `config` (a linked worktree's own folder holds none). Before (c: HOME unset): named
  `profile\.gitconfig`, Git wrote `homedrive\.gitconfig`; (wt: a linked worktree) named
  `.git\worktrees\linked\config` while Git wrote `.git\config`; after: the named file is the one
  written and read back (`git config --global --get credential.helper` = manager).
- **R4-9** (remotes read raw): `GcSiReadRemotes` = `git remote` + `git remote get-url --all` and
  `get-url --push --all` (local, no network): insteadOf / pushInsteadOf applied, a different push
  address listed too. Before (`url.https://real.example/.insteadOf short:`, a pushurl): `origin
  short:org/repo.git` only; after: `https://real.example/org/repo.git` and
  `https://push.example/org/repo.git`.
- **R6-7** (token as the user name shown): the Sign In dialog's and the Remotes dialog's lists show
  addresses through `SalGitRedact` (whole user-info): before `https://ghp_g5TOKENg5@github.com/...`
  (token-shown 1), after `https://***@github.com/...` (0). "Stored for" keeps the user name.
- **R6-6** (inline helper shown and logged): `GcStorageName` gives a fixed text for a helper written
  as `!...` (`IDS_SI_ST_INLINE`), also in Use Git Credential Manager's replaced lines and the "not
  known" line; the helper reads (`config --get-regexp ^credential`, `--get-all credential.helper`,
  the `--includes` read) are `Secret` - the command log shows the placeholder. Before: the name
  `the program !f() { echo password=g5SECRETg5; }; f` and the log's output held the secret (2); after 0.
- **R7-1** (Git calls froze the window): every Git call of the Sign In dialog goes through `GcSiRun`
  -> `GcRunWaitBox` (gcframe.cpp): the run on a worker, the window's thread answering sent / posted
  messages, paint and timers (as 455's `GcRunPumped`; no user input), after 0.4 s a box "Waiting for
  the Git operation to finish..." (`IDS_GC_WAITOP`, reused) with Cancel; Cancel ends the run's job,
  approve / reject too (`CGcRun::CancelWrite`), never automatically; the tab's cancel (the window
  closing) ends it as well. Calls that never wait for the user (config reads, `git var`, `--version`,
  `fill`) end after 30 s (`CGcRun::LimitMs`, `CGcResult::TimedOut`, the job ended) and the dialog says
  so (`IDS_SI_E_NOANSWER`); Use Git Credential Manager changes nothing after a read that timed out. The
  failure texts' config reads (workers) get the limit too. The Passwords page reads `--system` and
  `--global` on two threads, each limited to 10 s; the page's thread (TC's main thread from TC's menu)
  waits without dispatching anything (rules 143 / 421). Before (`limit`: a store helper whose file is
  a pipe that never answers): fill returned after **75,188 ms** (when the pipe server gave up),
  timedout 0; after: 3,047 ms with the Debug limit of 3 s, timedout 1. GUI rows `G5-R7-1a/b/c`.
- **R7-2** (the question was not modal to the thread): `GcSiShow` disables every visible enabled
  top-level window of the thread but the question (EnumThreadWindows) in its OnInit and enables those
  that still exist in the new `CGcForm::OnEnd` - called right before `EndDialog` (or at a destruction
  without it) so the owner gets the activation back. Sign-in question only; owner choice and the rule
  143 deferral unchanged. GUI row `G5-R7-2`.
- **R7-4** (closing during a clone): `AnyBusy()` counts a running clone (`CloneCancel`); the close
  asks `IDS_Q_CLOSEBUSY` and waits (`ClosePending`); the clone's completion (after its cleanup)
  re-checks `ClosePending`. GUI row `G5-R7-4`.
- **R8-1** (a cancelled clone question left the folder): `GcCloneRemoveLeft` removes the folder the
  clone created when `(res.Cancelled || res.SignIn.Cancelled) && created`. Before (t13: a clone over
  ssh, the question cancelled - the refusal ended the job): `clone.removed=0 folder-left=1`; after
  `removed=1 folder-left=0`.
- **R8-6**: `GC_PW_BTN_SIGNIN` moves with the other buttons in the expanded progress window's
  WM_SIZE. GUI row `G5-R8-6` (by reading: the list lacked the id).
- **R3-8** (Remember offered for a server that is no remote's): the question shows no Remember box and
  no store line when `!HostIsRemote` (the Git Client's helper never keeps it then - `want` needs
  `inAllowed`); a Git helper's "Git will keep it in ..." line stays (that helper keeps it). No new
  string. GUI row `G5-R3-8`.
- **R3-4** (decisions Q4: background fetch resent a refused password): a background fetch that failed
  as `gafRefused` (Git's 401 "Authentication failed" or 403) pauses the tab's background fetch (in
  memory: `CGcTabRepo::BgPaused`, the server named, the lift sequence when it started); it is lifted
  by a successful foreground run of the tab with a network step (`FinishRun`), a successful Sign In
  Enter / Replace for that server (store and Git's approve) or a Passwords page change of that
  server's entry (`GcBgLiftNote` / `GcBgLiftedSince`, any thread); tab close / restart end it, nothing
  is persisted, foreground runs are never held back, the band keeps its text. Nothing marks an entry
  refused on a 403. GUI row `G5-R3-4`.
- **G3 leftover** (the band and "Not remembered"): a background run can produce it - Git sends `erase`
  for a stored password the server refused, the helper marks it refused also in the background, and a
  store that cannot be written then sets `NotRemembered`. The band now appends `GcSignInNotRemembered`
  (or shows it alone, `IDS_B_BGSIGNIN`). Background stores are last-use touches only (never reported).

Found and fixed on the way:
- The test fixture first checked R4-3 by running `git credential fill` after the change - with
  `manager` in the configuration that starts the real Git Credential Manager against the user's
  Windows store (output discarded, nothing written; it ran twice, before and after). Replaced by
  listing Git's reading order with `git config --includes`; noted here because IMPL_RULES forbid
  touching the real Credential Manager.
- The Sign In dialog's error boxes after a run the user cancelled in the waiting box are not shown
  (approve / reject / Use Git Credential Manager: `!r.Cancelled`).

### G6 secrets hygiene and documents (T048-T050)

Tests: the Debug-only seams `GcTest458Secrets` (`gcform.cpp`: `control`, `conv`, `form`) and
`GcTest458Run` flag 128 (`gcprocess.cpp`) driven by `probe/g6/sec.exe` and `probe/g6/fixture.sh`
(private `HOME` / `GIT_CONFIG_GLOBAL`, `git config` reads only - no credential helper, no server, the
real Credential Manager never run). The measure runs the plug-in's **real** `GcU8` / `GcW`, `CGcForm`
and `GcRun`: the debug heap's allocation hook (`_CrtSetAllocHook`, `GcTestFreedScanBegin` / `End`)
searches every block freed or moved while a step runs for the password (UTF-8 and UTF-16, kept
XOR-masked) before the debug heap fills it - the reviewers' `evidence/R6/heap.cpp` T1 and `edit.cpp`
shapes with the real code in place of their copies (a scan of live memory, as `edit.cpp` does, finds
nothing in a Debug build either way: the debug heap fills freed blocks - reported as
`utf8-copies-after-form`, not used as the verdict; the Release-build scan is GUI row `G6-R6-1`).
"Before" = the plug-in at `e304b66c` with the seams only, built and copied to scratch. Results:
`probe/g6/results.log`. `build.cmd` BUILD SUCCEEDED; saltests **648,228 checks, 0 failed** (no pure
rule added); `check_encoding.py --strict` TOTAL 0; clang-format clean on the four changed sources.
Command: `bash probe/g6/fixture.sh <gitclient.spl> <work>` (`sec.exe` in `<work>/../bin`).

- Control: a copy freed without a wipe is found (`control freed-with-secret=1`) before and after.
- **R6-1** (conversion buffers; a password read on every keystroke): `GcU8` / `GcW` wipe their
  conversion buffer before it is freed, on every way out (a guard; decisions Q8 a - always, not only
  for secrets: the cost is one memset of a buffer just written). `CGcForm::Store(bool secrets = true)`:
  `Get`, `Checked`, `Sel` call `Store(false)` - a password field is never read for another field's
  value; `Secret()` reads only its own field (`StoreSecret`); the closing button's `Store()` reads it
  once (the dialog's answer, read by `Secret()` after `Show`). `UpdateRequired` already measured the
  password field by `GetWindowTextLengthW`; its `Get(i)` of the other fields read the password through
  `Store()`. Before: `conv freed-with-secret=2` (GcU8's 100-byte, GcW's 68-byte buffer); `form`
  (32 keys, each followed by an OnChange's `Get` and `UpdateRequired`): `typing.reads=64
  typing.freed-with-secret=2 secret.reads=1 secret.freed-with-secret=1 close.reads=1
  close.freed-with-secret=1`. After: `conv freed-with-secret=0`; `form typing.reads=0
  typing.freed-with-secret=0 secret.reads=1 secret.freed-with-secret=0 close.reads=1
  close.freed-with-secret=0`, `secret-read=1` (the answer still arrives, also after the dialog ended).
- **R6-2** (a credential run's stdout): a `Secret` run's `r.Out` is reserved once (64 KiB); should the
  output outgrow it, the new buffer is made by hand and the old one wiped before it is freed; the
  64 KiB read buffer is wiped before `free` (every run - one memset). Before: one read (`git config
  --get`, 31 bytes) `freed-with-secret=1` (the 65,536-byte read buffer); 320 KB over many reads
  (`--get-regexp ^credential`, the secret first) `freed-with-secret=8` (the outgrown string buffers
  4,159 .. 294,993 bytes). After: 0 and 0.
- **Documents (T050)**: `specs/457-git-sign-in-credentials/contracts/askpass-channel.md` and
  `credential-store.md` corrected in place with "> Corrected by feature 458" blockquotes (the label on
  every instance; F2 - `GetNamedPipeServerProcessId` names the pipe name's creator, not the instance;
  the 10 s close wait; the restart under a new name; the one refusal function - a write step never
  ended, the asking ssh ended; the portable name per account and computer with the one-time adoption;
  entropy = the UTF-16LE bytes of the text and the description `Tandem Commander Git Client
  credentials` - both checked in `gccred.cpp` and unchanged; the `<store>.lock` file instead of the SRW
  lock + named mutex; the write's copies and recovery; the secrets that were not wiped);
  `research.md` annotated at F2 and R11 (the reasoning kept). `gcprocess.cpp`'s 455 S6 comment
  corrected (R8-7: the handle list keeps the plug-in's runs apart; for microseconds the child's ends
  are inheritable by a process the core starts with every inheritable handle). `PRIVACY.md` checked
  claim by claim against the code: added - the pipe keeps out the account's own lower-integrity
  programs; the plugin overwrites the copies it makes of a password; a repository opened safely runs
  no askpass program of the user's either (R4-4); the Sign In dialog's `git credential fill` (to show
  whether a password is kept: only for helpers that answer from this computer - never Git Credential
  Manager or an unknown helper -, never asking, only the user name kept); corrected - approve / reject
  get the remote's address and Git passes the path on per `credential.useHttpPath` (R4-1); Use Git
  Credential Manager's confirmation names the helpers Git still asks before it, those of included files
  and URL sections too, and never removes their lines (R4-3). Already true and kept: the portable store
  per account and computer with the adoption (G3), recovery of left copies on FAT (R2-1), untrusted
  repositories neither ask for nor give a password. The validity line untouched. Help:
  `configuration_gitclient.htm` (portable store per account and computer; a path entry's address
  read-only), `plugins_gitclient.htm` (no Remember for a server that is no remote's, "Not remembered";
  the background fetch's pause after a refused password; remotes as Git resolves them with the push
  address; the Use Git Credential Manager confirmation; the waiting box with Cancel and the 30 s limit).
- **Consistency read of `git diff 25a60858 -- src`**: no TODO / FIXME / debug print outside Debug
  code (the two hits - `sprintf_s` in `GcTestCountUtf16`, `OutputDebugStringW` at the unload - are in
  `#ifdef _DEBUG`). Every seam line (`GcTest*`, `dllexport`, `GC458_*` variables) of the plug-in and
  its askpass lies in an `#ifdef _DEBUG` region (scratch `impl/G6/seamcheck.py`: 0 outside);
  `plugin_release.props` and `tcgitaskpass.vcxproj` define `NDEBUG` and never `_DEBUG` for Release, so
  no seam is compiled into a Release build. Nothing to fix.

### Strings

- `IDS_SI_NOTREMEMBERED` (1710, new, G3): "Not remembered: %s" (R2-5; the reason is the store's
  error text).
- `IDS_SI_BADURL` (1709, new): "This remote's address contains a line break or another control
  character. Git does not sign in to such an address." (R4-10).
- G4: none.
- G2: none.
- `IDS_SI_ST_INLINE` (1711, new, G5): "a command written into the Git configuration" (R6-6).
- `IDS_SI_E_NOANSWER` (1699, new, G5): "Git or its credential helper did not answer within %d seconds and was stopped." (R7-1).
- G5 reuses `IDS_GC_WAITOP` ("Waiting for the Git operation to finish...") for the waiting box.
- G6: none.
- Review round 1: none (the V1-4 failures show the system's own text of the error).
- `IDS_SI_O_NOTREAD` (1696, new, review round 3 C): "Git's setup was not read: %s" (the Passwords page
  when a level's read did not start or failed otherwise than "no such key"; the reason is the run's
  message). Round 3 reuses `IDS_SI_E_NOANSWER` for a detection whose `git --version` did not end in time
  (Options' Git line, the "Git was not found" box). The `.slt` refresh is the run's (not run here).
- Review round 4 (new; the `.slt` refresh is the run's, not run here): `IDS_SI_E_NOASKPASS` (1697) "Git was
  not started: the ssh command chosen in your Git setup (core.sshCommand, GIT_SSH or GIT_SSH_COMMAND) may
  ask for a password, and the Git Client's sign-in program tcgitaskpass.exe is missing next to the plugin -
  ssh would send empty passwords to the server. Reinstall Tandem Commander." and `IDS_SI_E_NOCHANNEL` (1698)
  "... and the Git Client could not open its sign-in channel - ssh would send empty passwords to the server.
  Try again." (V3-1, free slots of the 1696 bundle); `IDS_PW_OUT_TOOLSTOPPED` (1835, the IDS_OP / IDS_PW
  bundle's free slot) "The merge tool was stopped. The files are still in conflict." (V3-3).
- Review round 5: **CHANGED** `IDS_PW_OUT_TOOLSTOPPED` (1835): English now "The merge tool's run was stopped (a
  tool window may still be open). The files are still in conflict." (V4-2). Not translated here (left to the run):
  the 8 languages' `gitclient.origin` / `.slt` still hold the old text - its key needs `english_fallback` (stop-rules
  §2.13 step 2) and a new merge; the pins of the old text in `translations/ui-overrides.json` (`gitclient`, cs and
  hu `IDS_PW_OUT_TOOLSTOPPED`, round 4) must be replaced or removed, or they put the old meaning back. No new ids.
- Review round 6 (new; the `.slt` refresh is the run's, not run here): `IDS_SI_D_TITLE_NOHOST` (1098) "Sign In" (the
  title of a sign-in question that names no server - a noun in a title, not the button `IDS_SI_D_BTN_SIGNIN`'s verb:
  Czech has "Přihlášení k %s" for the title, "Přihlásit se" for the button) and `IDS_SI_D_OTHER_NOHOST` (1099) "The
  server asks:" (above the asker's own text when no server is named), free slots of the 1088 bundle. No changed
  text; `IDS_SI_F_THESERVER` is no longer used by the question (the failure texts still use it). No dialog resource
  changed (the Passwords page is built at run time).

## Translations

- Entries: 4 new (`IDS_SI_E_NOANSWER` 1699, `IDS_SI_BADURL` 1709, `IDS_SI_NOTREMEMBERED` 1710,
  `IDS_SI_ST_INLINE` 1711), none changed; no `english_fallback` rows in the module before.
- `build.cmd` -> `build_langs.cmd --export-templates --module gitclient` -> dry run: 4 unique gaps,
  ~254 chars per language (8 languages) - as expected -> real merge `--formality prefer_more
  --budget 6100`: DeepL characters sent 2,184, validation failures 0, controls widened 0, accelerators
  reassigned 0, no layout drift (64 insertions in 16 files: 4 rows per `.slt` / `.origin`).
- Read back in all 8 languages against the module's own words; pinned in `translations/ui-overrides.json`
  (`gitclient`, note `_feature_458`): 'credential helper' as IDS 97 says it (sk, de, fr, ro, hu - 5 pins of
  `IDS_SI_E_NOANSWER`; sk also had an ungrammatical 'sa'), 'this remote' as a remote repository (de, fr,
  ro, hu, nl - `IDS_SI_BADURL`; nl also said 'cannot' for 'does not'), hu `IDS_SI_NOTREMEMBERED`
  'Nem emlekszik' (does not recall) -> 'Nincs megjegyezve' as 1767. Merge again: the pins applied as
  human, 0 validation failures. `translate.slt --verify`: round-trip byte-exact (306 files).
- `build.cmd full`: BUILD SUCCEEDED, 198 language modules; saltests 648,228 / 0 failed; encoding TOTAL 0.

- Review round 3: `IDS_SI_O_NOTREAD` (1696, new) merged the same way: dry run 1 gap / ~28 chars per
  language, DeepL 320 characters, 0 validation failures; 4 pins (de, nl, sk, ro) name Git's setup as 1713
  'Git's setup:' does; `slt --verify` byte-exact; `build.cmd full` BUILD SUCCEEDED; saltests 648,309 / 0.

- Review round 4: `IDS_SI_E_NOASKPASS` (1697), `IDS_SI_E_NOCHANNEL` (1698), `IDS_PW_OUT_TOOLSTOPPED` (1835):
  dry run 3 gaps / ~595 chars per language; the first merge stopped at the budget before sk / es (`budget cap`),
  run again for them (DeepL 3,600 + 1,200 characters), 0 validation failures; 5 pins (cs and hu merge tool as
  2020, hu Git-kliens as 1767, ro formal imperative); `slt --verify` byte-exact; `build.cmd full` BUILD
  SUCCEEDED; saltests 648,371 / 0; encoding TOTAL 0.

- Review rounds 5-7: `IDS_PW_OUT_TOOLSTOPPED` (1835) CHANGED (round 5: the tool's run was stopped, a window may stay
  open) - `english_fallback` set in all 8 `gitclient.origin`, the cs / hu pins of the old text rewritten; new
  `IDS_SI_D_TITLE_NOHOST` (1098), `IDS_SI_D_OTHER_NOHOST` (1099, round 6) and `IDS_SI_F_THESERVERMID` (1613,
  round 7): dry run 4 gaps / ~133 chars per language, DeepL 1,104 characters, 0 validation failures. Read back:
  the title without a host is a noun in cs / sk like `IDS_SI_D_TITLE` (pins), ro / es keep the title's imperative
  (pins); "the server" inside a sentence takes the case of each sentence it stands in - de 'den Server', fr 'ce
  serveur', es 'este servidor' (no 'a le' / 'de le' / 'de el'), ro 'server'; the sentences whose preposition
  would need another case were pinned with a case-neutral one (cs / sk `IDS_SI_F_BG` 'na', de `IDS_SI_F_BG` /
  `IDS_SI_F_SSHCHANGED` 'fur', ro `IDS_SI_F_SSHCHANGED` 'pentru', hu `IDS_SI_F_SSHCHANGED` no longer starts with
  the host). 13 pins in all (note `_feature_458`). Merge again: the pins applied, 0 validation failures;
  `slt --verify` byte-exact (306 files); `build.cmd full` BUILD SUCCEEDED; saltests 648,504 / 0; encoding TOTAL 0.

## Review

### Round 1

Fix agent of round 1 (findings V1-1 .. V1-5, notes N1 .. N6). Builds into a separate folder
(`OPENSAL_BUILD_DIR` = scratch `build_r1`, a GUI probe was running against the default build); no
hidden-desktop probe run. "Before" = HEAD `8cc989ca` plus the round's Debug seams only (no behaviour
change; scratch `impl/R1/beforeA`), "after" = the fixed tree; the RESULT lines are appended to each
harness's `results.log`. Seams added: `GcTest458SignIn` ops `wbapprove` / `wbfill` (the dialog's approve
and fill through `GcRunWaitBox`, hidden owner window, freed-block scan); `GcTest458Async` + the Debug
fault seam `GC458_FAILASYNC` (`gcframe.cpp`, `g4/async.cpp`); `GcTest458Run` flags 256 / 512
(`gcprocess.cpp`); chan458 `askwatch_notice`; store458 rows A7 / A8 and `build.sh head`; a stub
`SalamanderDebug` for the seam hosts (`GcTestEnsureDebug`: `CThread` needs one).

- **V1-1** (sev 3, secrets of the Sign In dialog freed unwiped): `GcSiRun` took the run by value,
  `GcRunWaitBox` took it by value and its worker lambda captured another copy, the result came back by
  copy - the approve's Stdin (the password) and a fill's output were freed in up to three unwiped
  copies. Fix: `GcSiRun(CGcRun&)` (plus an `&&` overload for temporaries), `GcRunWaitBox(const CGcRun&)`
  keeps exactly one copy in its shared state whose destructor wipes `Run.Stdin` and, for a Secret run,
  the result's output not handed over; the result leaves with `std::move`; the readers of Secret config
  runs wipe the output (`GcSiReadConfig`, `GcSiUserConfig`, both reads of `GcSiGcmPlan` and the split
  parts); `GcRunPumped` returns by move. Test `g5/fixture.sh wb` (secret in a `store` helper file):
  before `wb-approve freed-with-secret=3` (sizes 96, 96, 96), `wb-fill freed-with-secret=1` (65599);
  after 0 and 0 (stored=1, yes=1). PRIVACY.md's "the plugin overwrites the copies it makes of a password
  before it frees them" now holds for this path too (text unchanged).
- **V1-2** (sev 2, portable adoption tried once): `GcCredStorePath` adopted 457's file only at its first
  call; an old file held for a moment then was never adopted and the first write created the new file
  over it. Fix: `GcCredStorePath` only records the old path; `GcPortableAdoptPending` runs before every
  `GcCredStoreRead` / `Update` / `StartNew` (before their lock; one attempt at a time in the process)
  until settled - by the move, a new file that exists, no old file, or an old file that does not
  decrypt here (`damaged`); while the old file cannot be read now (held, its lock busy) the read reports
  unreadable with the reason and nothing is written. A lock refused while not busy (read-only media)
  goes on as before. Contract C3.5. Test `store458` A7 (the old file held with no sharing at the first
  use, then a password added): before `first=missing users=ok:new, old-left=1` (2 FAIL); after
  `first=UNREADABLE users=ok:old,new, old-left=0`.
- **V1-3** (sev 2, a finished clone deleted): `GcCloneRemoveLeft` removed a clone that finished when a
  question of it had been cancelled (`SignIn.Cancelled`, Git went on). Fix: `&& !res.Ok()`. Test
  `g4/fixture.sh t15` (seam flags 64 + 256, a local clone): before `finished-clone-left=no`; after
  `yes`; t13 (a clone ended by the cancel) still `folder-left=no`.
- **V1-4** (sev 2, busy for ever when no worker): `GcAsync` dropped the work silently when its thread
  could not be made; callers that marked themselves busy first stayed busy (a close waited for ever).
  Fix: `GcAsync` returns the error (`GetLastError`, else `ERROR_NOT_ENOUGH_MEMORY`), `GcAsyncFailText`
  gives the system's text; every caller with a busy state undoes it and says why: `CM_DETECTGIT`,
  discovery and init (`gcdialogs.cpp`: `ShowError` ends the progress), the clone (`CloneCancel` reset,
  `NoteOps`, the run finished as not started, a waiting close posted), `OpenPath`, `Refresh`
  (`Refreshing`), history (`HistoryLoading`, `HistoryError`), the changed files of a selection
  (`Changed.Loading`), background fetch (`BgFetching`, quiet), `GcRunJob` and undo (`EndOp` + the run
  finished as not started), the diff window (`Loading`, `LoadError`). Callers without a busy state
  (`gcchrome.cpp` 1043, `gccommands.cpp` amend / branch delete / reset / external diff x2,
  `gcdiffwnd.cpp` external diff) stay silent no-ops. Test `g4/async.cpp` (`GcTest458Async`, a busy-flag
  caller of the plug-in's `GcAsync`): before `fail=1 caller-told=0 error=0 busy-after=1`; after
  `caller-told=1 error=8 busy-after=0` (control `fail=0` unchanged). GUI row `R1-V1-4` (ROWS.md).
- **V1-5** (sev 2, DECISION of the run - decisions.md "Q5 amended by review round 1", contract C2.4):
  a question whose askpass client went away ended nothing for every kind; OpenSSH reads an askpass that
  died as an empty answer, so the empty SSH password this feature removes could still be sent. Now the
  normal Q5 rule applies as for a refusal nobody chose (https kinds answer no; network-class / background
  SSH kinds end the job; write-class SSH kinds end the asking ssh) - except a notice (`gapOther`), which
  ends nothing. `SalGitRefuseActionFor(..., clientGone)`; saltests `TestGitClientGone458` rewritten
  (every class x background x kind). Pure rows with HEAD's header: 24 FAIL in the loop + 5 explicit rows
  (with N4's 6: `g4/pure/r1_before_rows.log`, 35 of 757); after 0 of 778. chan458: before `askwatch
  job-running=1`; after `askwatch job-running=0`, `askwatch_notice job-running=1` (both: `withdrawn=1`).
- **N1** (`repo->` read after a pumped wait): `GcSignInDialog` read `repo->Paths` and `repo->Title()`
  after `GcSiReadRemotes`, whose wait dispatches posted messages (a tab can close). Fix: paths and title
  copied before, the tab looked up again after (gone: no dialog). Other pumped waits of G5 checked: the
  form's own callbacks use the copied `ctx` / `gitDir` / `commonDir` only; the pull's `config --list`
  re-checks `TabById` already. GUI row `R1-N1` (no harness: the dialog needs a window and a tab).
- **N2** (a session for `git config` writes): `GcCredWants` gave the Use Git Credential Manager writes
  (`gccWrite`) a sign-in session and the ssh/askpass query. Fix: `Args[0] == "config"` excluded. Test
  `g4/fixture.sh t14` (counts the session's `TC_GITCLIENT_ASKPASS`; the first version of the row counted
  `SSH_ASKPASS` too, which every run gets): before `gitprocesses=2 session-vars=1`; after `1` and `0`.
- **N3** (fix-log wording): G2 L1 corrected in place (submodule addresses come from `.gitmodules`;
  `SalGitLfsSshAllowed` applies to them too); the comment in `GcSessionAllowed` says the same. No code
  change: the set decides only the warning and the Remember box.
- **N4** (partial credential patterns case-blind): measured with Git 2.51.1 in scratch (`impl/R1/n4`):
  a partial pattern (`credential.Example.com.helper`) compares the host case-sensitively, a URL pattern
  case-insensitively, and Git's `store` helper compares hosts byte for byte. Fix: `SalGitParseCredUrl(url,
  keepHostCase)`; `SalGitCredUrlMatch`'s partial branch compares the hosts as written. And (N4b, found on
  the way) the Sign In dialog lowercased the remote's host before `git credential approve`, so Git's
  store helper kept `example.com` and Git's own fetch of `https://Example.com/...` never found it:
  `GcSiIsHttp` keeps the host's case (the Git Client's own store still compares case-blind). saltests
  `TestGitPartialCase458R1` (6 rows FAIL with HEAD's header). `g5/fixture.sh case`: before
  `stored-line=https://u:p@example.com git-fetch-finds=no`; after `...@Example.com`, `yes`.
- **N5** (the old store's left copies after the adoption): after the move, `.new-*` copies of the old
  store that read here and are older than the adopted store are deleted (an older Tandem Commander
  reading the old name would bring an earlier state back), and `~RF*.TMP` leftovers as after a write;
  a copy that does not read here is kept. Test `store458` A8: before the readable older copy stays
  (1 FAIL); after removed, the foreign copy kept.
- **N6** (an inline helper's password in the command log): the pull's `config -z --list` output was
  logged after `SalGitRedact` only (URLs and the credential protocol's lines). Verified: `t16`, a
  repository with `credential.helper = !f() { echo password=...; }; f` and `http.extraHeader
  Authorization: Bearer ...`: before `secrets-in-log=2` for `config -z --list` and for gcgit's
  `config --local --list -z --includes`, 0 for `--get-regexp ^remote...url$`. Fix: pure rules
  `SalGitConfigKeyMayHoldSecret` (credential.*, http[.<url>].extraHeader, a last part naming
  pass / token / secret) and `SalGitRedactConfigOutput` (-z and line forms; a `--show-origin` entry
  stays) in `salgitparse.h`; `gcprocess.cpp` `GcConfigLogOut` applies them to every logged `git config`
  listing (`--list`, `--get-regexp`, `--get-urlmatch`) and logs `***` for a `--get` of such a key; the
  pull also wipes the listing after parsing it. Every other `config --list` / `--get-regexp` run
  checked: `gcgit.cpp` (`--local` / `--worktree` / submodule `--list -z`) logged - now redacted; the
  session's `--get-regexp` (`GcSessionGit`), `GcRun`'s sshCommand / askPass query, `GcSiUserConfig` and
  Options' helper read have no log; the Sign In dialog's reads are Secret (placeholder). saltests
  `TestGitConfigLog458R1`. After: `secrets-in-log=0` for all three.

Regression (after): `g4/fixture.sh` t1 t2 t3 t4 t13 t5 t7 t8 t10 t11 t12 t9 as G4 / G2 / G5 recorded
(0 empty passwords, no `index.lock`); `g5/fixture.sh` d a a2 c wt remotes inline limit as G5 recorded
(limit without `GC458_LIMITMS`: the 30 s limit, `timedout=1`); chan458 all tests (`allowed` unchanged,
flood / served / restart / purge as G2); `g6/fixture.sh` as G6 (0 freed copies); store458 all rows
0 FAIL. Build (`build_r1`): BUILD SUCCEEDED; saltests 648,245 checks, 0 failed; encoding guard
TOTAL 0. clang-format on the touched sources (it also re-wrapped a few neighbouring lines in
`gcops.cpp`, `gcdiffwnd.cpp`, `gcframe.cpp`, `gccred.cpp`, `salgitparse.h`). No new UI strings.

### Round 2

Fix agent of round 2 (findings V2-1 .. V2-6 and round 1's open GcAsync callers). Builds into the separate
folder `build_r1` (a GUI probe ran against the default build); no hidden-desktop probe run. "Before" =
HEAD `665bd81c` plus the round's Debug seams and the new functions extracted in HEAD's shape (no
behaviour change; scratch `impl/R2/beforeA`, for V2-5 `beforeB`), "after" = the fixed tree; the RESULT
lines are appended to each harness's `results.log`. Seams added: `GcTest458Secrets` op `pull`
(`GcTestPullConfigScan`, `gccommands.cpp`); `GcTest458Async` modes 2 / 3 (`GcAsyncSay`); `GcTest458SignIn`
op `failure` (`GcSignInFailure` for a given error output); store458 child modes `stalelock` / `rofolder`
and rows A9 / A10; g4 `t17`; g5 `failcase`. saltests `TestGit458R2`: before 23 of 648,283 failed (V2-1 14,
V2-4 6, V2-5 3), after 0.

- **V2-1** (sev 3, a token in a `url.<base>.insteadOf` key in the command log): `SalGitRedactUrls` read the
  scheme back over '.', which a scheme may contain - Git prints the key `url.https://tok@h/.insteadof`, the
  scheme came out `url.https`, not http(s), and a bare token (no ':') was never redacted. Fix: a scheme
  ending in `.http` / `.https` is http(s) like `+http(s)` - the whole user-info goes, as 455 S5 decided for
  every http(s) address (the same rule as the plain command output; decisions R6-7 concerns the Passwords
  page's "Stored for" user name, untouched). `http.https://tok@h/.sslverify` is covered by the same rule.
  `SalGitConfigKeyMayHoldSecret` also names a last part holding `apikey`, `api-key`, `privatekey`,
  `private-key`, or equal to `pat` (any case; `diff.patience`, `foo.path`, `core.compat`,
  `user.signingkey` stay). Tests: saltests rows (`url.https://ghp_SECRET1@github.com/.insteadof`,
  `url.https://SECRET14@h/.pushinsteadof`, `foo.apikey`, `azure.pat`, controls); `g4/fixture.sh t17`
  (`config -z --list`, `--list`, `--get-regexp ^url\.`): before `secrets-in-log=3 / 3 / 2`, after `0 / 0 / 0`.
  The reviewer's `redact.cpp` against the tree: every listed secret redacted except SECRET7 / SECRET8 - a
  multi-line value and a `--show-scope` entry of a listing *without* `-z`, a form the plug-in never runs
  (every `config` listing it starts has `-z`; checked by grep), so not reachable.
- **V2-2** (sev 3, the old portable store's lock refusing without a holder): `GcPortableAdopt` went on
  (`gcaGoOn`) when the old store's `.lock` was refused without being busy - the read reported the new
  store empty, the next update created the new file and the old passwords were never adopted. The new
  store's lock was already held there, so the folder is not read-only media: such a lock file is one left
  behind. Fix: `gcaRetry` with `oldLock.Why()` (the system's reason naming the lock file); `gcaGoOn` stays
  only for the new store's own lock. Test store458 A9 (the old `.lock` a read-only file; a read, a write,
  the lock file removed, a read): before `first=missing ... added=1 new made=1; users=ok:new, old-left=1`
  (3 FAIL); after `first=UNREADABLE (names the lock file 1) added=0 new made=0; users=ok:old, old-left=0`.
- **V2-3** (sev 2, write-protected portable media): the new store's lock refused without a holder makes
  the read lock-less, which opened only the new, missing name - 457 read the old file. Fix:
  `GcCredStoreRead`, lock-less and the new store missing while the adoption is owed: the old store is read
  in place (read-only; an old file that does not decrypt here is another computer's - the result stays
  "missing"). Test store458 A10 (a deny of "create files" on the folder, `icacls`): before `first=missing:`
  (1 FAIL), after `first=ok:old,`; both `added=0 new made=0 old unchanged=1`. Contract C3 rule 5 amended (V2-2 too).
- **V2-4** (sev 2, the command log cut before it redacted): `GcRunRaw` kept `SalGitRedact(...substr(0, 16 /
  64 KiB))` - a URL straddling the cut lost its '@' and the token's start stayed. Fix: pure
  `SalGitLogExcerpt(text, limit)` (`salgitcred.h`): the text to the end of the line the limit falls in,
  without internal lines, redacted, then cut at a whole UTF-8 character (the old cut could split one).
  Found on the way, same defect: `CGcResult::Message` capped at 64 KiB in `SalGitErrorMessage` before
  `SalGitRedact` - now pure `SalGitRunMessage` redacts first. saltests rows: a token straddling the cut (two
  positions), an `ssh://u:pw@` straddle, a secret line, the whole-character cut, a 64 KiB message - before
  6 FAIL, after 0.
- **V2-5** (sev 2, the failure's helper for a host with capitals): `SalGitAuthFailure` built `Url` from the
  lowercased host; after N4 (partial patterns compared as written) the outcome named no / the wrong helper
  for `credential.Example.com.helper` and a remote `https://Example.com/...`. Fix: `Url` from the address
  parsed with `keepHostCase` (`Host`, shown and compared, stays case-blind; `BgPausedUrl` compares hosts
  case-blind). saltests rows (refused / missing, the helper chosen for the URL) - before 3 FAIL;
  `g5/fixture.sh failcase`: before `url=https://example.com/a/b.git ... names-the-helper=0`, after
  `url=https://Example.com/a/b.git ... (from a plain-text file (.../case-store.txt)) names-the-helper=1`.
- **V2-6** (sev 1, the pull's listing copied): `list.Ok() ? list.Out : std::string()` made an unwiped
  temporary copy of the whole configuration; and `SalGitPullConfigFromList` copied every entry, key and
  value (an inline helper's password, a token in an insteadOf key). Fix: `GcPullConfigOf` (`gccommands.cpp`)
  binds to the listing (`static const std::string none`), the parser compares the keys in place
  (`SalGitPullConfigKeyUsed`) and copies only the entries the pull uses. Test `g6` `sec.exe secrets pull`:
  before `freed-with-secret=5 sizes=64,80,80,96,224`, after `0` (`parsed=1`). Other `? x.Out :` copies:
  none in the plug-in (grep); the Sign In dialog's Secret readers wipe their outputs (round 1).
- **GcAsync callers without a busy state** (left open by round 1): the amend's message, a branch's
  unmerged count before the force-delete question, the reset's question data, a file viewed at a commit,
  the conflict comparison, the diff window's external compare and Jump To dropped the request in silence
  when no worker could be made. Fix: `GcAsyncSay(target, work, done, say)` (`gcframe.cpp`) - `say` gets
  `GcAsyncFailText`; the reset and the branch delete say it in the window's error band (`ShowError` with
  their operation), the others in a box (`ShowInfo`). Test `g4/async.cpp` modes 2 / 3 (fault seam): before
  `fail=2 ... said=0`, after `said=1 said-text=<the system's "not enough memory" text>` (control mode 3
  unchanged). GUI row (written here, not in `probe/ROWS.md`, which another agent was editing): **R2-ASYNC**
  setup: Debug build, `GC458_FAILASYNC=1` set in the program's environment once the Git window shows a
  repository; action: Jump To a commit, View a file of a selected commit, Reset to a commit; expected before:
  nothing happens; after: a box / the error band with the system's text, the window goes on. (Moved to `probe/ROWS.md`
  and driven by `probe458.ps1` in round 3.)

Met on the way, not fixed (outside this round's findings): the Sign In dialog parses its Secret config
reads into `CSalGitScopedConfig` records (`GcSiReadConfig`, `GcSiGcmPlan`'s `all`, the helpers derived
from them); an inline helper's text (`!f() { echo password=...; }; f`) lives on in those records and is
freed unwiped when they go. Only an inline helper that embeds a password is affected (G6's measure is the
password typed into the dialog, which never enters these records).

Regression (after, final build): `g4/fixture.sh t16` (0 / 0 / 0); `g5/fixture.sh case` (`git-fetch-finds=yes`);
`g6/fixture.sh` (0 freed copies, control 1); store458 every row 0 FAIL. Build (`build_r1`): BUILD
SUCCEEDED; saltests 648,283 checks, 0 failed; encoding guard TOTAL 0. clang-format on the touched sources
(`salgitprogress.h` is not clang-format clean at HEAD: its hunk is written in the file's style, the file
not re-formatted). No new UI strings.

### Round 3 (GUI probe defects and leftovers)

Fix agent of round 3 (the probe run's product defects A - D, the leftovers E - I). Builds into the default
build folder (no probe was running). "Before" = HEAD `c1e425fe` plus the round's Debug seams only (no
behaviour change; `GcJobStepRun` first extracted in HEAD's shape), "after" = the fixed tree. The RESULT lines
are in `probe/r3/results.log` (A, D, E, G, H); the probe rows ran on the hidden desktop through
`tools/run_on_hidden_desktop.ps1` (`probe458.ps1 -Rows ...`); every run restored the registry and the Git
Client folder (`# the user's Git Client folder: restored, identical=yes`, `# Registry: restored;
identical=True`, SHA-256 equal). Seams added: `GcTest458JobClass` (`gcops.cpp`), `GcTest458Detect`
(`gcgit.cpp`), `GcTest458Chan` op `ownssh` (`gccred.cpp`), `GcTest458SignIn` op `cfgscan` (`gcsignin.cpp`),
the fault file `GC458_FAILASYNCFILE` (`gcframe.cpp`); harnesses `probe/r3/r3.cpp`, `probe/r3/shim.cpp`,
`g5/fixture.sh cfgscan`.

- **A** (a pull's merge step ran as a network run): `GcRunJob` made every step's run with the job's class
  (`ctx.Make(st.Args, j.Class)`), so the merge / rebase / stash pop of a pull (write steps by
  `GcMakeRunStep`) got a network session: the cancelled sign-in question of the merge's LFS smudge ended
  the whole job (`grfEndJob` -> `TerminateJobObject`, exit 1) mid-checkout and `index.lock` stayed. Fix:
  the step loop's run is built by `GcJobStepRun(ctx, j.Class, st, rs)` with **the step's class**
  (`rs.Class`, which already carries 455 P1's exception for cancellable steps); `GIT_LFS_FORCE_PROGRESS`
  still goes by the job's class. Every other place checked (grep `Make(` / `.Class`): `GcRunJob` is the only
  multi-step runner; the clone is one network step; the undo, the snapshot and the readers use their own
  classes. Found with it (same defect): a merge tool's step (455 P1, a network *step*) ran as a write *run*,
  so `GcRun` never waited for the user's Cancel (its cancel thread waits only for a non-write run) - the
  P1 cancel did not work; now `run=network`. A one-command pull (a write step: no Cancel, D3) now refuses
  as a write run too (an SSH question's cancel ends the asking ssh, the fetch fails, nothing local is
  touched). Tests: `r3.exe jobclass` - before `pull-two-step ... merge:step=write,run=network`, `rebase`,
  `stash-pop`, `lfs-checkout`, `tag` the same, `mergetool:step=network,run=write`; after every `run=` equals
  its `step=`. Probe row G4-R8-2: before FAIL (`index.lock left=yes`, `reset -q exit 128 ... index.lock: File
  exists`); after PASS (one question, the merge ends with Git's own exit 128 after 2.5 s, `index.lock
  left=no`, the next `reset` / `switch` exit 0, 0 empty passwords).
- **B** (a failed clone's outcome shown nowhere): the clone's completion sets `IDS_PW_OUT_CLONEGONE`, but a
  clone whose *question* was cancelled fails (the run was not cancelled) with the headline "The sign-in was
  cancelled." - `GcPwNote` returned the headline before the outcome, which it showed for cancelled runs
  only, and the band's tooltip of a failed run was Git's message. Fix: `GcPwOutcome` (a cancelled or a
  failed run's `OutcomeId`) is shown under a failure's headline, also before a kept stash / a "not
  remembered" line (which keep their Warning icon: `GcPwNote` now says where the warned part starts, the
  drawing measures the lines before it), and leads the failed band's tooltip before Git's message; the
  cancelled band's tooltip comes from the same function (with "local changes restored" when so). The other
  producer (`GcRunJob`'s cancel outcomes) is set only for a cancelled run; there a kept stash hid the
  outcome - now both lines show. Probe row G5-R8-1 (amended: a quick clone makes no progress window - the
  band's *Details* opens it): before FAIL (`outcome ''`, the window's note "The sign-in was cancelled."
  only); after PASS ("The sign-in was cancelled. The folder ...\c81 was removed.", folder left=no).
- **C** (Options before any Git window): `GcGitExePath` was set only by a detection, so Options opened from
  Tandem Commander's menu first said "Git was not found" and the Passwords page's reads failed to start -
  "Git keeps no passwords for this remote" for a system configuration with a helper. Fix: Options detects
  Git when it opens (`GcDetectGitFromWindow(false)`: once - the cached result afterwards; on Tandem
  Commander's main thread a worker joined without dispatching anything, rules 143 / 421; on a Git window's
  thread `GcPumped`, 455 P7); the Passwords page says "Git's setup was not read: <reason>" (new
  `IDS_SI_O_NOTREAD`) for a level whose read did not start or failed otherwise than "no such key", never
  "no passwords". Probe row G5-R7-1c (amended: the control's first opening must name the helper): before
  FAIL (`Options' Git line: Git was not found`, `the page named it at the first opening=no`); after PASS
  (`C:\Program Files\Git\cmd\git.exe (Git 2.51.1, LFS 3.7.1)`, `first opening=yes`; the hang run's page
  showed after 9.7 s, WM_NULL 0 of 34 meanwhile).
- **D** (Git calls without a limit on window threads): `GcRunVersion` had no limit - Git for Windows reads the
  system configuration even for `git --version` (measured: both `--version` and `lfs version` hang on a
  never-answering `GIT_CONFIG_SYSTEM`), so Detect Again / the "Git was not found" box hung the window for
  ever. Fix: `GcRunVersion` ends after 10 s (`LimitMs`), `git lfs version` runs beside `git --version`
  (one limit's wait, not two); a detection whose `--version` timed out says "Git or its credential helper
  did not answer within 10 seconds" (`CGcGitInfo::NoAnswer`, `IDS_SI_E_NOANSWER`) instead of "Git was not
  found"; Detect Again and the box run it through `GcDetectGitFromWindow`. Every other Git call on a window
  thread (grep `GcRun(` / `GcRunRaw(` callers): the identity dialog's two `config` writes and the remotes
  dialog's read and its `remote add / rename / set-url / remove` ran directly on the Git window's thread -
  now `GcRunPumped` (writes get no limit: a write is never ended, D3); every other call runs in a worker
  (`GcAsync` / `GcAsyncSay`, a job step's `Prepare`, `GcPumped` / `GcRunPumped`, `GcRunWaitBox`, the
  Passwords page's workers with their 10 s limit). Test `r3.exe detect 45000` with `GIT_CONFIG_SYSTEM` =
  `hangpipe.ps1`'s pipe: before `hung=1 waited-ms=45000`; after `hung=0 ms=10031 state=1` (missing, said as
  no answer); control without the pipe `ms=94..172 state=0` before and after.
- **E** (Debug: "Detected memory leaks!" at every exit): `GcTestTokenWhere = new std::string()` at load,
  never freed. Fix: `nullptr`, pointed at a local of `GcTest458Run` for its run only (as `GcTestDump`); the
  scanner appends only when set. Other seams: no other static allocated at load (grep `= new`). Test
  `r3.exe leak` (the debug heap's blocks left by `LoadLibrary` + `FreeLibrary`): before `normal=2 bytes=56`;
  after `0`. The probe's rows ended without the leak box (G4-https-bg / G2-R7-3 / G5-R3-4 had failed on it).
- **F** (the limit said twice): both levels of the Passwords page hang on the same system configuration and
  each said "did not answer within 10 seconds". Fix: said once (and a "not read" reason once when both
  levels give the same). Probe row G5-R7-1c: before `the page says the limit=yes (2 time(s))`; after `(1
  time(s))`.
- **G** (Git's own ssh of a shim): `GcGitOwnSsh` looked for `usr\bin\ssh.exe` only above `git.exe`; a Git
  program outside the installation (Scoop's `shims\git.exe`; also the stale `GitPath` override
  `C:\tc455_probe\bin\git.exe` of the maintainer's configuration) found none, and the session's ssh_config
  aliases were silently not resolved. Fix: then the installation Git names itself (`git --exec-path`, 2 s
  limit, no repository, once per Git program, cached) and its ssh is looked for above that folder. Test
  `r3.exe ownssh <shim>` (`probe/r3/shim.cpp`: a `git.exe` in a scratch folder that runs the real one):
  before `ownssh=` (empty); after `ownssh=C:\Program Files\Git\usr\bin\ssh.exe ms=47`; the real `cmd\git.exe`
  unchanged (`ms=0`, no Git run).
- **H** (left open by round 2: the Sign In dialog's parsed records freed unwiped): `CSalGitScopedConfig`
  and `CSalGitCredHelper` (`salgitcred.h`) wipe their value (and the record's key) when they go - a record
  is copied, never moved, so every copy is wiped; `SalGitParseScopedConfigZ` wipes its split copies;
  `SalGitCredHelperKind` reads the value in place (it copied it); the Git Credential Manager plan wipes its
  `EarlierValues` and the values a reset forgets; the Passwords page wipes its reads' output. Test
  `g5/fixture.sh cfgscan` (an inline helper with the password in the repository's and the user's
  configuration; the dialog's records, the helpers for the remote, the user's levels, the GCM plan): before
  `freed-with-secret=34`; after a first cut (records and parser) 8 (`SalGitCredHelperKind`'s copy, the
  plan's values); after `0`.
- **I** (the rows of rounds 1 and 2): R2-ASYNC moved into `probe/ROWS.md`; R1-V1-4, R1-N1 and R2-ASYNC
  implemented in `probe458.ps1`. The fault seam reads its count from a file (`GC458_FAILASYNCFILE`) the
  probe writes once the window shows the repository (the running program's environment cannot be
  changed from outside). Results (after): R1-V1-4 PASS (the fault consumed, not busy, the run's view says
  the system's text of error 8 - Czech on this machine -, Refresh ends, History 1 row, the window closed at
  once); R1-N1 PASS (the system configuration pipe hangs once the Sign In is asked for, `GC458_LIMITMS=8000`,
  `CM_CLOSETAB` posted during the remote reads: tabs 1 -> 0, no Sign In dialog, WM_NULL 50 of 50);
  R2-ASYNC PASS (Reset to a commit after the form's OK: no question, the error band's Details say the
  system's text of error 8, the window answers and is not busy; View a file / Jump To NOT DRIVEN by the probe -
  the same `GcAsyncSay` with a box, the seam `g4/async.cpp` mode 2 covers it). (Before: these rows are new; the round 1 / 2 fixes they show have their seams'
  before results in rounds 1 and 2.)

Probe runs of this round (all on the hidden desktop; `-MaxMinutes` below `-WaitSeconds`): before (seams
only) G4-R8-2, G5-R8-1, G5-R7-1c - 0 PASS / 3 FAIL; after G4-R8-2, G5-R8-1, G5-R7-1c - 3 PASS; after
R1-V1-4, R1-N1, R2-ASYNC - 3 PASS; after G2-R7-3, G4-https-bg (E: the rows the leak box had failed) - G4-https-bg PASS, G2-R7-3
FAIL on the row's own control (it wanted debug lines of the program > 0, and with E fixed the program writes
none: its only lines had been the leak report) - the control is now a second DBWIN test line written after
both exits and read (the capture ran through both unloads); run again: G2-R7-3 PASS (no leak box, no "still
alive at unload" line in A or B, the end test line read). Every run: Git Client folder restored, identical=yes; registry
restored, identical=True (SHA-256 `A8F74D88...8071` before and after). The maintainer's real `GitPath` value
(`C:\tc455_probe\bin\git.exe`, a 455 probe's leftover) was left as it is: the probe removes it for its runs
and restores it with the registry - it is the maintainer's to delete.

Regression (after): `g4/fixture.sh t6 t8 t13 t15` as before (t8 0 empty attempts, t13 folder-left=no, t15
finished-clone-left=yes); `g6/fixture.sh` 0 freed copies (control 1). Build (default folder): BUILD
SUCCEEDED; saltests 648,309 checks, 0 failed; encoding guard TOTAL 0; clang-format clean on every touched
source. New UI string `IDS_SI_O_NOTREAD` (see *Strings*).

### Round 4 (review round 3 findings)

Fix agent of round 4 (V3-1 .. V3-3, notes a and b). Builds into the separate folder `build_r1` (a GUI probe
ran against the default build); no hidden-desktop probe run; `probe/probe458/` untouched. "Before" = HEAD
`498a7daf` plus the round's Debug seams only (no behaviour change; scratch `impl/R4/before`), "after" = the
fixed tree. Harnesses `probe/r4/` (`fixture.sh`, `r4.cpp`, `hangshim.cpp`); RESULT lines in
`probe/r4/results.log`. Seams added: `GcTest458Run` flags 1024 (the channel's server cannot start: Debug
fault `GcTestFailServer`, the first pipe instance fails), 2048 (the run cancelled after `GC458_CANCELMS`),
4096 (the freed-block scan for a run that is not Secret) and `starttext=` / `toolstopped=` in its report;
`GcTest458Chan` ops `failstart`, `sleep`, `ownsshretry`; `GcTest458Trust` (`gcgit.cpp`: the trust scan under
the freed-block scan). Command: `bash probe/r4/fixture.sh <plug-in folder> <work> v31fg v31bg v31own
v31userask` with a folder without `tcgitaskpass.exe`, `... v31chan v31retry v33 v33b na nb` with it.

- **V3-1** (sev 5, empty SSH passwords - the user's ssh command and no sign-in session): `GcRun` marks a run
  that may reach a remote whose user chose the ssh command (`GIT_SSH` / `GIT_SSH_COMMAND` of the run or the
  environment - read before the plug-in adds its own batch-mode command -, `core.sshCommand`) and keeps no
  `SSH_ASKPASS` of the user's (`CGcRun::UserSshNoAsk`); `GcRunRaw` does not start such a run when
  `GcCredBegin` gave no session, `StartTextId` = `IDS_SI_E_NOASKPASS` (the askpass program missing,
  `StartError` 2) or `IDS_SI_E_NOCHANNEL` (the channel's server not started, 233); `CGcResult::Message()`
  gives the text. `GcCredServerEnsure` no longer gives up for the rest of the process after one failed start
  (`GcSrvFailed` was permanent): a later run tries again, at most once a second. Before (`fixture.sh`, the
  plug-in without `tcgitaskpass.exe`): v31fg (a Git window) `empty-attempts=6 started=1`, v31bg (background)
  `6, started=1`; v31chan (askpass present, the server failing) `6, started=1`; v31retry: after one failed
  start `ok=0` at once and still `ok=0` 1.5 s later (never again). After: v31fg / v31bg `empty-attempts=0
  connections=0 started=0 starterror=2 starttext=1697`, v31chan `0 / 0 / started=0 starterror=233
  starttext=1698`, v31retry `ok=0` at once (inside the second), `ok=1 alive=1` 1.5 s later. Controls,
  unchanged: v31own (Git's own ssh, no session) `GIT_SSH_COMMAND=ssh -o BatchMode=yes`, 0 empty passwords,
  started (G4); v31userask (the user's own `SSH_ASKPASS` in the foreground - here `chain.exe`, which answers
  nothing) started, as before (the user's program). The merge tool's run (no session by R5-6) is not affected.
  Contract C1.4, spec FR-002.
- **V3-2** (sev 3, secrets of scheme-less proxies and other values in the command log): new pure rules
  `SalGitConfigValueMayHoldSecret` (a value holding `Authorization:`, `PRIVATE-TOKEN:` or `sshpass`, any case,
  under any key) and `SalGitRedactConfigValue` (that, a secret key, or for a key whose last part is `proxy` -
  `http.proxy`, `http.<url>.proxy`, `remote.<name>.proxy` - a value without `://` loses its user-info:
  `***@proxy.corp:8080`, the host stays); `SalGitConfigKeyMayHoldSecret` also names `pwd` and `authkey` /
  `auth-key`. `SalGitRedactConfigOutput` redacts each value through it; `GcConfigLogOut`'s `--get` /
  `--get-all` output too (each value; the value of `--file` / `--type` / `--default` ... is no key). Before
  (the reviewer's `review3/redact.cpp` against HEAD's headers): SECRET1/2/3 (scheme-less proxies), SECRET6
  (`sshpass -p`), SECRET7 (an alias's `PRIVATE-TOKEN:`), SECRET8 (`deepl.authkey`), SECRET10 (`foo.pwd`) kept;
  after: every one redacted (`http.proxy=***@proxy.corp:8080`, `core.sshcommand=***`, ...); a seam check of
  `config --get http.proxy` / `--get core.sshCommand` with the command log: `***@proxy.corp:8080`, `***`.
  saltests `TestGit458R4` (the listing with 14 secrets, controls: a proxy without user-info, a plain ssh
  command, an alias without a header, `core.gitproxy`, a proxy with a path before '@', `http.proxy` is still
  no secret key, the line form's CR and separator) - new functions: the rows do not compile against HEAD's
  header; the reviewer's harness is the before.
- **V3-3** (sev 3, DECISION of the run - decisions.md "Merge tool cancel (review round 3)"): Cancel of a merge
  tool's step still ends the tool; `GcRun` runs the merge tool through `GcRunMergeTool`: a list of the files
  named `<stem>_(BASE|LOCAL|REMOTE|BACKUP)_<digits><ext>` (pure `SalGitMergeToolTemp`, Git's naming in
  git-mergetool) next to each conflicted path before the run; after a cancelled run the new ones are removed -
  never one listed before, never a tracked one (`git ls-files -z --` of them), never a folder or a link,
  nothing when `mergetool.keepTemporaries` is true or a read fails; the BACKUP only while the conflicted file
  still holds exactly its content (implementer's refinement: when the tool saved into the file, the backup is
  the only copy of the file as it was). `CGcResult::ToolStopped`; the cancel outcome comes from the pure
  `SalGitCancelOutcome` (push started > tool stopped > refs moved > restored > nothing changed) and says
  `IDS_PW_OUT_TOOLSTOPPED`. Before (`fixture.sh v33`: a conflict, `mergetool.slow.cmd = sleep 30`, cancelled
  after 4 s through seam flag 2048): `temp-files-left=4` (`f_BACKUP/BASE/LOCAL/REMOTE_31722.txt` untracked),
  the outcome GcRunJob chose for refs that did not move: `IDS_PW_OUT_NOCHANGE`; after: `temp-files-left=0
  control-kept=yes still-conflicted=1 toolstopped=1` (the outcome rows: `SalGitCancelOutcome(false, true,
  true, false, false) == sgcoToolStopped`, saltests). Negative control: a pre-existing untracked
  `f_BASE_99999.txt` kept before and after. v33b (the tool writes `half-done` into `f.txt`, then sleeps):
  before `backup-kept=1 others-left=3`, after `backup-kept=1 others-left=0` (`f.txt` = `half-done`, still in
  conflict). saltests rows for the names (`.gitignore`, no extension, several dots, lower-case kind, the
  `LCONFL` name, another extension, a path given as the name). GUI row `R4-V3-3` (ROWS.md).
- **Note a** (sev 1, a configuration listing's freed copies): `GcRunRaw` treats every `git config` run's output
  as a Secret run's (reserved once, an outgrown buffer wiped before it is freed); `SalGitParseConfigZ` makes
  its entries in place in a vector reserved once (no split copies; the same entries - saltests rows); the trust
  scan's `readConfig` (`gcgit.cpp`, `--local` / `--worktree` / a module's `--file ... --list -z --includes`)
  wipes the listing, the parsed entries and its key / value pairs once used, and moves the findings into its
  result instead of copying them. Before (`fixture.sh na`: an inline helper's password first, then 3000
  branch entries - 258,733 bytes): `config -z --list` (not Secret, flag 4096) `freed-with-secret=10` (the
  outgrown buffers 4,159 .. 210,366 bytes); the trust scan `freed-with-secret=33` (with its result freed inside
  the scan window - the seam's first version). After: `0`; the trust scan `freed-with-secret=0` with its result
  alive, `incl-result=1` (the finding itself - the value shown to the user in the trust question - when it is
  freed; outside this note).
- **Note b** (sev 1, a timed-out `git --exec-path` cached for good): `GcGitOwnSsh` keeps an answer for the rest
  of the process only when Git gave one (`Started && !TimedOut && !Cancelled`); a timed-out ask is repeated
  after 60 s (`GcOwnSshRetryMs`; Debug op `ownsshretry`). Before (`fixture.sh nb`: a shim that does not answer
  once): 1st `ownssh=` 2,047 ms, 2nd `ownssh=` 0 ms, after the retry time 0 (op unknown) `ownssh=` (empty for
  good); after: 1st empty 2,016 ms, 2nd empty 0 ms (inside the 60 s), with the retry time 0 the 3rd
  `ownssh=C:\Program Files\Git\usr\bin\ssh.exe` 47 ms.

Regression (after): `g4/fixture.sh` t1 t2 t3 t4 t5 t6 t8 t9 t10 t11 t12 t13 t14 t15 t16 t17 as G4 / G2 / G5 /
rounds 1-2 recorded (0 empty passwords everywhere, no `index.lock`, t4 / t5 / t8 one question, t10 / t12
`starterror=1816`, t11 `5`, t13 `folder-left=no`, t14 `session-vars=0`, t15 `finished-clone-left=yes`, t16 / t17
`secrets-in-log=0`; t6's mergetool run without the plug-in's askpass). Build (`build_r1`): BUILD SUCCEEDED;
saltests 648,345 checks, 0 failed (round 3: 648,309); encoding guard TOTAL 0; clang-format clean on every
touched source. New UI strings: see *Strings*. GUI rows `R4-V3-1`, `R4-V3-3` in `probe/ROWS.md`.

### Round 5 (review round 4 findings)

Fix agent of round 5 (V4-1 .. V4-5 and round 4's leftover). Builds into the separate folder `build_r1` (a GUI
probe ran against the default build); no hidden-desktop probe run; `probe/probe458/` untouched. "Before" = HEAD
`fd587f45` plus the round's Debug seams only (no behaviour change; scratch `impl/R5/beforeS`, with HEAD's
`tcgitaskpass.exe`), "after" = the fixed tree. Harnesses `probe/r5/` (`fixture.sh`, `holder.cpp`); RESULT lines in
`probe/r5/results.log`. Seams added: `GcTest458Run` flag 8192 (the channel's server is stopped once Git is
admitted: `GcTestStopServerOnAttach`, `gccred.cpp` `GcCredAttach`) and `toollistings=` / `jobemptied=` /
`jobactive-first=` / `jobwait-ms=` in its report. Command: `bash probe/r5/fixture.sh <plug-in folder> <work>`
(`v44fg v44bg v43 v43held v43c v45`), `bash probe/r4/fixture.sh <plug-in folder> <work> na`.

- **V4-4** (empty SSH passwords when the askpass cannot reach its channel): `tcgitaskpass.exe`'s `RunAskpass` - when
  `TC_GITCLIENT_ASKPASS` is set but no usable answer came (no server, the pipe busy beyond its wait, a server that
  failed the F2 check, an unreadable or unusable answer - not the Git Client's own refusal `ok=0`, which already
  ended what it had to) - ends the ssh that asked before it exits 1, for the kinds the new pure rule
  `SalGitAskpassEndsSshUnreached` (`salgitcred.h`) names: ssh's password, passphrase and keyboard-interactive
  questions (kbd-int's texts are the server's: `gapOther`), never a notice / confirmation (`SSH_ASKPASS_PROMPT` set
  - `none`, `confirm`), a host key (an empty answer refuses it) or Git's own user name / password (Git stops when
  its askpass fails). The chain is the askpass's own parents (`NtQueryInformationProcess`
  InheritedFromUniqueProcessId; each opened with terminate + limited-query rights; `SalGitSshAncestorsToEnd`: in a
  job - every run with a session is one -, not created after its child, `ssh.exe`, the walk stops at the first other
  process, no Git pid known = 0), the outermost ssh first, as `GcEndAskingSsh`. Before (`v44fg` / `v44bg`: a fetch
  with `core.sshCommand ssh`, the server stopped after admission): `empty-attempts=6 attempts=6` each (empty
  passwords and empty keyboard-interactive answers); after: `empty-attempts=0 attempts=0` (ssh ended at its first
  question; Git's "Could not read from remote repository"). saltests `TestGit458R5` (the kinds, the hint, the
  chain with Git pid 0) - a new function: the rows do not compile against HEAD's header.
- **V4-1** (sev 2, secrets the command log kept): `SalGitConfigValueMayHoldSecret` also marks `password=`,
  `pass=`, `passwd=`, `token=` anywhere (an alias's inline helper `... echo password=...`), `--password`, plink's
  word `-pw`, curl's / wget's `-u <x>:<y>` / `--user <x>:<y>` (attached, after a space, a quote or `=`);
  `SalGitRedactConfigValue` also takes a scheme-less proxy's user-info whose password holds a '/' (a ':' before the
  first '/': `alice:pa/ss@proxy:8080` -> `***@proxy:8080`; `proxy.corp/path@x` stays). Before (the reviewer's
  `review4/h.cpp` against HEAD's headers): `fails=4` (HUNTER2 in an alias's inline helper, `pa/ss`, `plink -pw
  HUNTER3`, `curl -u alice:PASS6`); after: `fails=0`. saltests rows (those four + 11 more forms; controls: `status
  -uno`, `push -u origin main`, `--username alice`, `-u alice`, `-u alice:`, `--pretty=format:%h`, `ProxyJump=user@
  host:22`, `x-pw y`, `-pwd`, `--word-diff`, a proxy with a path before '@').
- **V4-3** (sev 1, cleanup while the tool's processes end) and **V4-2** (sev 2, "the merge tool was stopped" when a
  tool may stay open): `GcRunRaw` waits, for a cancelled or timed-out merge tool's run, up to 5 s until its job's
  `ActiveProcesses` is 0 (`CGcResult::JobEmptied`); `GcMergeToolCleanup` removes the BACKUP only when the job
  emptied AND the conflicted file still equals it (a run without a job - the merge tool runs without one when the
  job cannot be made - keeps it: only Git was ended). BASE / LOCAL / REMOTE are removed as before (they are Git's
  copies of the index stages). The outcome says a tool window may still be open (V4-2, string below); a tool that
  handed the files to a window it already had open (`code --wait`, BComp -> BCompare) cannot be seen from here -
  the kept BACKUP is visible as an untracked file in the panel (no new text, no log line: the outcome covers it).
  Before (`v43`: the run without a job - Debug fault 16 -, cancelled at 4 s, the tool saves `saved-late` into the
  file at 6 s): `backup-kept=0 file=saved-late` (the file as it was is gone); after: `backup-kept=1
  file=saved-late`. Measure `v43held` (a debugger holds the exit of the tool's shell for 8 s): the job counts a
  terminating process as ended at once (`jobactive-first=0 jobwait-ms=0`) - such a process runs no user code any
  more, so the asynchronous-termination window of a jobbed run was not observable (the reviewer's reasoning; the
  wait is kept as the bound); control `v43c` (the job empties at once): `backup-kept=0` before and after. Regression
  `probe/r4` v33 `temp-files-left=0 control-kept=yes`, v33b `backup-kept=1 others-left=0 file=half-done`.
- **V4-5** (sev 1, a folder listed per argument): `GcMergeToolTemps` groups the run's paths by folder (ordinal,
  case-insensitive), lists each distinct folder once and matches each entry against every conflicted name in it
  (an entry belongs to one name; a path given twice is listed once). Before (`v45`: five files in two folders,
  cancelled): `toollistings=10`; after: `toollistings=4` (2 folders x before / after the run), `temp-files-left=0`.
- **Leftover of round 4** (the trust scan's result freed unwiped): `CSalGitTrustFinding` (`salgitrules.h`) wipes
  its value and key in its destructor (a volatile write; every copy - with the destructor a finding is copied, never
  moved; still an aggregate, the brace lists that build it compile unchanged). Before (`probe/r4/fixture.sh na`):
  `freed-with-secret=0 ... freed-with-secret-incl-result=1`; after: `0 ... 0`.

Regression (after): `probe/r4/fixture.sh` v31chan `0 / 0 / started=0 starterror=233 starttext=1698`, v31own `0,
started`, v31userask `started` (the user's own askpass, 6 as before), v31retry `ok=0, ok=0, ok=1 alive=1`;
`probe/g4/fixture.sh` t1 t2 t3 t4 t5 t8 t11 `empty-attempts=0`, no `index.lock`, t4 / t5 / t8 one question each
(refused by the Git window: the askpass gets `ok=0` and ends nothing itself). Build (`build_r1`): BUILD SUCCEEDED;
saltests 648,387 checks, 0 failed (round 4 in `build_r1`: 648,345); encoding guard TOTAL 0; clang-format clean on
every touched source. GUI row `R4-V3-3` amended (the outcome's new text) in `probe/ROWS.md`.

### Round 6 (GUI probe observations)

Fix agent of round 6 (the coordinator's GUI probe observations 1 - 3). Builds into the default build folder (no
probe was running): `build.cmd` and `build.cmd portable`. "Before" = the default Debug build of `fd587f45` (+ the
`c32d50e8` language modules) and the portable build of 12:58 - `gcform.cpp` and `GcSiShow` are unchanged between
them and HEAD `61fee0cb` -, run with the round's new probe checks; "after" = the fixed tree. The rows ran on the
hidden desktop (`tools\run_on_hidden_desktop.ps1`, `probe458.ps1 -Rows ...`, `-MaxMinutes 8` under `-WaitSeconds
560`); every run: `# the user's Git Client folder: restored, identical=yes`, `# Registry: restored;
identical=True` (SHA-256 `A8F74D88...4988071` before and after). Lines: `probe/probe458/result_r6.txt`.

- **1** (the Passwords page cut the store file's path): `CGcForm` lays a text out with `DrawText(DT_WORDBREAK |
  DT_EDITCONTROL)` - a word wider than the line (a path without spaces) is broken onto the next line and the
  control made that high -, but the static (`SS_LEFT`) paints without `DT_EDITCONTROL`: the word was cut at the
  control's right edge and the measured third line stayed empty (the portable store's
  `...-1001-5b66807939868e9` without `2.dat`; the Options' Git line and every other form text have the same
  control). Fix: `gfkText` and `gfkSection` statics get `SS_EDITCONTROL` (the progress window's note already
  has it, 451 R6) - the static breaks the word as the layout measured it; the whole path is shown, nothing of
  the dialog moves (no dialog resource: the form is built at run time; no layout change). Both themes: the
  static paints itself with the `WM_CTLCOLORSTATIC` colours; the core's Dark subclass
  (`ThemeFlatDisabledTextSubclassProc`) repaints only a *disabled* static - the page's texts are never
  disabled. Test: probe row G3-R2-2 extended - `Fit458::Measure` measures the static's text with its own
  DrawText flags (`DT_EDITCONTROL` only with `SS_EDITCONTROL`) and the form's font (the message font at the
  window's DPI) in its client rectangle. Before: FAIL, `fits=0 w=464 h=45 needW=489 needH=30 editcontrol=0`
  (both parts); after: PASS, `fits=1 w=464 h=45 needW=463 needH=45 editcontrol=1`; the screenshot
  `shots/g3_r2_2_foreign_page.png` shows `...5b66807939868e9` / `2.dat` on the next line (the adopt part's shot
  was taken while the page was still painting its buttons - as the coordinator's shot of the same row).
- **2** (the SSH question "Sign In to The server" / "The server The server asks:"): `GcSiShow` replaced an empty
  host by "The server" (`IDS_SI_F_THESERVER`) and put it into "Sign In to %s" and "The server %s asks:"; a
  notice of ssh (a FIDO key's "Confirm user presence") and every keyboard-interactive question (`gapOther`)
  never carry a host (`gccred.cpp` sets none for them). Fix: the new pure rule `SalGitQuestionWording`
  (`salgitcred.h`) chooses the title, the lead line and the lines that name the host; `GcSiShow` maps it to the
  strings without the fallback: no host -> title "Sign In" (new `IDS_SI_D_TITLE_NOHOST`) and "The server asks:"
  (new `IDS_SI_D_OTHER_NOHOST`) above the asker's own text; with a host "Sign In to <host>" / "The server <host>
  asks:" (unchanged strings). Tests: saltests `TestGit458R6` (new function: does not compile against HEAD; the
  probe is the before); probe rows G2-R5-4 and R4-V3-1 now check the wording (`QWordingBad`: no "to The
  server" title, no doubled "The server", no "The server" inside a sentence; G2-R5-4 also wants the title `Sign
  In` and `The server asks:`; `SignInWins` also finds a question titled `Sign In`). Before: G2-R5-4 FAIL
  `[Sign In to The server] | The server The server asks: | Confirm user presence for key ED25519-SK
  SHA256:probe`; R4-V3-1 FAIL `[Sign In to The server] | The server The server asks: | (alice@127.0.0.1)
  Password:`; after: both PASS, `[Sign In] | The server asks: | ...`.
- **3** (the other kinds with an unknown or empty host), saltests rows of `TestGit458R6` for each kind: https
  user name / password with a host keep their sentences and warnings (not a remote, refused for the user or
  for the host, plain http); without a host (not reached - Git's text is matched to a request with a host,
  and `SalGitParsePrompt` gives no user name / password kind for `https://` or `cert:///...` with no host:
  rows) they get "Sign In" and "The server asks:" with Git's own text, and no line names a host; SSH password:
  `user@host` -> "Enter the password for user@host.", a missing user (`@h's password:`) or host (`alice@'s
  password:`) -> ssh's own text under "The server [<host>] asks:" (was "Enter the password for @h." /
  "alice@The server"); passphrase: its own title, the key file named -> the sentence, none -> ssh's own text
  alone (was "Enter the passphrase for the key ."), never a not-a-remote line (as before); host key: its own
  title and ssh's text (it names the host), the not-a-remote line only with a host; the invariant row: no kind,
  with or without user / key file, puts an empty host into a sentence that names it. Regression on the hidden
  desktop (after): G1-R3-1, G1-R5-5, G4-R5-1, G3-R3-7, G5-R3-8 PASS - the https user name question, the host
  key question, the SSH password question ("[Sign In to 127.0.0.1] | Enter the password for
  alice@127.0.0.1."), the refused line and the not-a-remote warning read as before.

Met on the way (not changed): the failure texts of `GcSignInFailure` keep the "The server" fallback; it reads
naturally where it starts the sentence ("%s refused ...", "%s is not a known SSH host"), not inside one -
`IDS_SI_F_SSHCHANGED` "The SSH host key of %s has changed", `IDS_SI_F_UNTRUSTED` "Git needs a password for %s,
...", `IDS_SI_F_BG` "... could not sign in to %s: ...", `IDS_SI_F_NOHELPER` / `IDS_SI_F_INSTORAGE` "Git has no
password for %s ...". By reading `SalGitAuthFailure`, an https failure carries the address in every message the
rule takes (`could not read Username for '...'`, `Authentication failed for '...'`, `unable to access '...'`)
except a bare `terminal prompts disabled`, and ssh names the host in its "has changed" message - no run of the
probe showed one of them without a host. Left for the coordinator (each would need a sentence of its own).

Build (default folder, `build.cmd` and `build.cmd portable`): BUILD SUCCEEDED; saltests 648,504 checks, 0 failed
(round 5: 648,387); encoding guard TOTAL 0; clang-format clean on `gcform.cpp`, `gcsignin.cpp`, `salgitcred.h`,
`git458_tests.inc`. New strings: see *Strings*. Probe: `probe458.ps1` (`Fit458`, `QWordingBad`, `SignInWins`,
rows G3-R2-2 / G2-R5-4 / R4-V3-1), `README.md` and `probe/ROWS.md` amended.

### Round 7 (round 6 leftover)

- **R6-L1** (severity 1, cosmetic): five sign-in failure texts (`IDS_SI_F_SSHCHANGED`, `IDS_SI_F_UNTRUSTED`,
  `IDS_SI_F_BG`, `IDS_SI_F_NOHELPER`, `IDS_SI_F_INSTORAGE`) put the fallback 'The server' (capital T) in the
  middle of a sentence when Git's or ssh's message names no address (`SalGitAuthFailure` gives an empty host,
  e.g. a bare 'terminal prompts disabled'). The sentences that start with the host (`IDS_SI_F_SSHHOST`,
  `IDS_SI_F_SSHKEY`, `IDS_SI_F_SSHPWD`, `IDS_SI_F_REFUSED*`) keep 'The server'.
  - Fix: `GcSignInFailure` (gcsignin.cpp) uses the new `IDS_SI_F_THESERVERMID` 'the server' (1613, a free slot of
    the bundle 1600) for the five mid-sentence texts; a known host is unchanged.
  - Before: 'Git has no password for The server, and no credential manager ...'; after: '... for the server, ...'
    (the English template `gitclient.slt` exported by `build_langs.cmd --export-templates` holds 1613 "the server";
    the five `GcFormatStr` calls take `hostMid`, the five sentence-start ones `host` - read in the diff). No
    decision rule: the choice is `a.Host.empty()`, already covered by the `SalGitAuthFailure` rows.
  - Translations: see `## Translations`, rounds 5-7 (case per language, pins).
  - Build (default folder) BUILD SUCCEEDED; `build.cmd full` BUILD SUCCEEDED; saltests 648,504 / 0; encoding TOTAL 0.

### Round 8 (review round 7 findings)

Fix agent of round 8. Builds into the separate folder `build_r1` (the coordinator's full GUI probe ran against the
default build); no hidden-desktop probe, no `tandemcommander.exe` started; `probe/probe458/` untouched. "Before" =
the plug-in of `61fee0cb` in `build_r1` (13:28 - `tcgitaskpass.cpp`, `gcprocess.cpp`, `salgitparse.h` are
unchanged between it and HEAD `d2f0c8c2`), "after" = the fixed tree (`build_r1` 14:12). Lines:
`probe/r5/results.log` (section *review round 8*), `probe/r8/results.log`; harness `probe/r8/fakessh.cpp`.

- **SHOULD 1** (sev 3, an inherited `SSH_ASKPASS_PROMPT` switched V4-4 off): ssh sets `SSH_ASKPASS_PROMPT` for its
  askpass itself only for a notice (`none`) or a confirmation (`confirm`) and leaves an inherited one as it is
  for every other question - one in the user's environment reached `tcgitaskpass.exe` on the password question
  too, which took it for ssh's notice and ended nothing when its channel could not be reached. Fix: the new pure
  rule `SalGitEnvSshHintDropped` (`salgitrules.h`): `GcEnvironment` never passes an inherited
  `SSH_ASKPASS_PROMPT` to a run (the user's own SSH_ASKPASS kept in a trusted foreground run included: ssh sets
  its own). The merge tool's run keeps the user's environment as it is - it gets no askpass of the Git Client
  (no `SSH_ASKPASS` / `GIT_ASKPASS` / `TC_GITCLIENT_ASKPASS` of ours; only the user's own programs). The other
  variables of the protocol, checked: `SSH_ASKPASS_REQUIRE` - an inherited one is dropped and the run sets
  `force` (as before); `SSH_ASKPASS` / `GIT_ASKPASS` - decided by `GcEnvironment` (as before); `DISPLAY` - kept:
  with `SSH_ASKPASS_REQUIRE=force` ssh does not look at it, the askpass never reads it (its only variables are
  `TC_GITCLIENT_ASKPASS` and `SSH_ASKPASS_PROMPT`), and X11 forwarding is the user's. Test: new rows `v44fgenv` /
  `v44bgenv` of `probe/r5/fixture.sh` (v44fg / v44bg with `SSH_ASKPASS_PROMPT=confirm` in the environment).
  Before: `empty-attempts=6 attempts=6` each (v44fg without the variable: 0 / 0); after: `empty-attempts=0
  attempts=0` each. saltests `TestGit458R8` (the variable in any case dropped, kept for the merge tool;
  `SSH_ASKPASS`, `SSH_ASKPASS_REQUIRE`, `DISPLAY` not this rule's) - a new function: the rows do not compile
  against HEAD; the fixture is the before.
- **SHOULD 2** (sev 2, secrets the command log kept): `SalGitConfigValueMayHoldSecret` also marks the headers
  `X-Api-Key:` / `Api-Key:` / `ApiKey:` / `Api_Key:`, `Cookie:`, any `...token:` (`X-Auth-Token:`, `Private-Token:`),
  a `Bearer ` anywhere, npm's `_authToken` and `_auth` as a whole name (not `$GIT_AUTHOR_NAME`); an option word
  (after a space or a quote) whose name holds `token`, `secret`, `passw`, `passphrase`, `apikey` / `api-key` /
  `api_key`, `bearer`, `authkey` / `auth-key` - or is `--pass` - followed by a value, attached by `=` or after
  spaces (`--token X`, `--access-token X`, `--api-key=X`, `--oauth2-bearer X`, `--client-secret X`); curl's
  `--proxy-user` / `-U <user>:<password>` (as `--user` / `-u`); a lower-case `-p` with a value glued to it
  (mysql's `-p<password>`). A false positive only hides a configuration value in the log ("***"), it never
  changes what runs - so the safe side is taken: `ssh -p2222` (a port glued to ssh's `-p`) is hidden, as is an
  option naming a token followed by another option (`--show-token --hostname h`), and round 5's control row
  `-pwd` (meant as "not plink's `-pw`") now reads hidden (changed in `TestGit458R5`, commented). Readable as
  before: `-p` alone (`log --graph -p`, `log -p --stat`), `-p 22`, `-P3306`, `code --wait`, `--pretty=format:%h
  --patch`, `--author="$GIT_AUTHOR_NAME ..."`, `--show-token` with nothing after it, `--proxy-users`,
  `--proxy-user alice` without a password, `less -R`, the words cookies / tokens / bearer without a colon or a
  value. Before (the reviewer's `h.cpp` against HEAD's headers, `impl/R8/h`): `fails=14` (X-Api-Key,
  `--oauth2-bearer`, Cookie, `mysql -p`, `--proxy-user`, `--token <value>`, `_authToken` - each in the `-z` and
  the line listing); after: `fails=0`. saltests `TestGit458R8`: those 7 rows in both listings + 17 more forms + 3
  safe-side rows + 13 controls.
- **N1** (sev 1): nl `IDS_SI_D_TITLE_NOHOST` was 'Inloggen' while the module signs in with 'Aanmelden' (45
  'Aanmelden bij %s', the button `IDS_PW_BTN_SIGNIN`): pinned "Aanmelden" in `translations/ui-overrides.json`
  (gitclient, dutch; a note line in `_feature_458`; valid JSON, no duplicate keys - checked with a duplicate-key
  hook). The translation merge is the coordinator's (not run here).
- **N2** (sev 1, a malformed reply taken for a refusal): `RunAskpass` treated every readable reply whose `ok` was
  not `1` as the Git Client's refusal - so a malformed one ended no ssh, against its own comment. Fix: the new pure
  rule `SalGitAskpassReplyRefused` (`salgitcred.h`): a refusal is exactly `ok=0\n` (the one line every refusal of
  `gccred.cpp` writes); any other reply that is not an answer is no usable answer and, for
  `SalGitAskpassEndsSshUnreached`'s kinds, ends the asking ssh (contract C1.5 amended). The answer is used only
  with `ok=1`, as before. Test: `probe/r8/fakessh.cpp` (a copy of itself named `ssh.exe`, in a job, serves a pipe
  of the channel's name shape with one fixed reply and starts the askpass with an SSH password question). Before:
  `bad` (`ok=2`), `empty` (a frame of 0 bytes), `junk` (no `ok` line), `refusemore` (`ok=0` and one more line):
  `ssh-ended=0`; after: `ssh-ended=1` each; controls `refuse` (`ok=0\n`) and `answer` (`ok=1`) `ssh-ended=0`,
  `nosrv` (V4-4) `ssh-ended=1` before and after. saltests rows of `TestGit458R8` (8 replies).

Met on the way (not changed): `GcServeClient` also answers `ok=0\n` to a request whose token admits no session
(`GcAdmit` fails) without ending anything; by the new rule the askpass takes that for a refusal. Not reached by a
run: a session's token is removed only by `GcCredEnd` after the run's processes ended (every run with a session
has a job, ended with it); a stale askpass of a run without a job (only the Debug fault) has no Git left to send
its answer to.

Regression (after): `probe/r5/fixture.sh` v44fg / v44bg `empty-attempts=0 attempts=0`, v43 `backup-kept=1
file=saved-late`, v43c `backup-kept=0`, v45 `toollistings=4 temp-files-left=0`; `probe/r4/fixture.sh` v31chan
`0 / 0 / started=0 starterror=233 starttext=1698`, v31own `0, started`, v31userask `6` (the user's own askpass,
as before), v31retry `ok=0, ok=0, ok=1 alive=1`, v33 `temp-files-left=0 control-kept=yes`, v33b `backup-kept=1
file=half-done` - all as in round 5. Build (`build_r1`): BUILD SUCCEEDED; saltests 648,541 checks, 0 failed;
encoding guard TOTAL 0; clang-format clean on `salgitrules.h`, `salgitparse.h`, `salgitcred.h`, `gcprocess.cpp`,
`tcgitaskpass.cpp`, `git458_tests.inc`. No new or changed string ids (N1 is a pin of an existing one).

### Round 9 (review round 8 findings)

- **R8-S2** (severity 3): `translations/ui-overrides.json` was committed in 672d4046 with CRLF line ends and one lone CR
  (inside the `_feature_458` note list), so Git took it for binary (`git ls-files --eol`: `i/-text`) and `git diff main`
  showed the whole file rewritten (+2845 / -2805). Fix: the file rewritten with LF only; its JSON content compared equal
  before and after (Python `json.loads` of both); `git diff main --stat` now +42 / -2 (the feature's pins and notes);
  `git ls-files --eol` `w/lf`. Cause: a pin script wrote the file in text mode on Windows; the pin scripts of this run
  write bytes (`open(P, "wb")`) - a script that edits the file must too.
- **R8-S1** (severity 2, secrets in alias / command values still reached the command log; fix agent of round 9 -
  builds into `build_r1`, no hidden-desktop probe, no `tandemcommander.exe` started, `probe/probe458/` untouched).
  The value-form rule grew round after round (4 forms in round 5, 14 in round 8, 15 more now), so the fix is
  structural: the new pure rule `SalGitConfigKeyHoldsCommand` (`salgitparse.h`) names the keys whose value is a
  command or a program line, and `SalGitConfigKeyMayHoldSecret` includes it - the WHOLE value of such a key is
  hidden in the log by the key's name, whatever the value: `alias.*`, `pager.*`, `core.pager`, `diff.external`,
  `core.gitProxy`, `core.fsmonitor`; a last part `editor` (core / sequence), `askpass`, `textconv`, `driver`
  (merge.*.driver), `helper`, `args` (lfs.customtransfer.*.args), `receivepack` / `uploadpack` / `vcs`
  (remote.*), `difffilter`; a last part ending in `cmd` / `command` / `program` / `hook` (core.sshCommand,
  difftool / mergetool / browser / guitool / trailer .*.cmd, diff.*.command, hook.*.command, sendemail.*Cmd,
  gpg.program, gpg.*.program, gpg.ssh.defaultKeyCommand, core.alternateRefsCommand,
  uploadpack.packObjectsHook); filter.* / lfs.* `clean` / `smudge` / `process`. Decided: core.editor hidden
  (the safe side - a false positive only shows `***` in the log, it never changes what runs). Kept readable: an
  address (url.*.insteadOf, remote.*.url - the URL user-info redaction stays), a path (include.path,
  includeIf.*.path, *.path, core.hooksPath), a tool's name (merge.tool, diff.tool), color.pager, gpg.format.
  The value-form rule `SalGitConfigValueMayHoldSecret` stays as the second line of defence for other keys.
  Two more paths of the same leak, closed: (1) the logged command line - `GcCommandText` (the log's command and
  the progress step's text, `gcdialogs.cpp` / `gcops.cpp` `BeginStep`) passes the arguments through the new pure
  `SalGitRedactConfigArgs`: the value of each `-c <key>=<value>` before the command and the values after the key
  of `config [<options>] [set|get|...] <key> <value>` by `SalGitRedactConfigValue` (`-c core.sshCommand=***`,
  `config alias.x ***`; also `config --file f --replace-all credential.helper ***` of the GCM step - a
  credential.* key); `switch -c <name>` and other subcommands' `-c` untouched; (2) the line form of a listing:
  a value with a line break goes on over the next lines, which were read as entries of their own - a line that
  does not start with a key as Git prints it, after a hidden value, is hidden whole; and the line form of
  `--show-scope` / `--show-origin` (`<scope>\t<origin>\t<key>=<value>`) now finds the key after the last TAB
  (it took the origin as part of the key, so no key rule matched; the Git Client lists only with `-z`, so this
  was not reached). Callers enumerated: `SalGitConfigKeyMayHoldSecret` - `SalGitRedactConfigValue`,
  `GcConfigLogOut` (`--get` of a command key: the whole output `***`); `SalGitRedactConfigOutput` /
  `SalGitRedactConfigValue` - `GcConfigLogOut` only; `GcCommandText` - the log and two `BeginStep` texts. Nothing
  reads these values back from the log: the log window (`GcShowCommandLog`) only shows it; the Debug seams
  (`GcTest458Run`, the sign-in seam) print it for the probes, and no probe row reads an alias / ssh command / editor
  value from the log (g4 t14 reads its written value with git itself; t16 / t17 count secrets; probe458's
  `Read-LogAll` rows look for `fetch --all --quiet`, `git merge`, Git's "could not read Username" and internal-
  program lines; 457's `signin.ps1` for test passwords). Environment echoes: the run's environment is never
  logged (only the Debug seam's `env:` lines). Changed controls (now hidden by the key, commented in the tests):
  `TestGit458R4` core.sshCommand `ssh -i ...`, alias.lg, core.gitproxy (`foo.gitproxy` added as the readable
  control); `TestGit458R8` core.editor `code --wait`, alias.lg `log --graph -p` (the value rule alone still
  reads them as harmless - checked).
  Test: the reviewer's harness (`probe/r9/h.cpp` = scratch `h8/h.cpp` + a command line part) - before (HEAD
  `53dc69b2` headers, `/DBEFORE`): `fails=21` (the 15 forms in both listings + 6 command lines), after:
  `fails=0`; `probe/r9/fixture.sh` end to end through the Debug seam (before: the plug-in of the round 8 tree -
  `src/` unchanged since `672d4046`): `config -z --list` / `--list` / `--get-regexp ^alias\.` `secrets-in-log=15`
  each, `--get alias.f5` 1, `-c core.sshCommand=plink -pw ...` 1, `-c alias.zz=...` 1, `config alias.f16 ...` 1,
  `config set alias.f17 ...` 1; after: 0 each; controls (user.name, remote.origin.url, branch.main.merge readable)
  1 / 1 / 1 before and after. saltests `TestGit458R9`: the 15 forms under alias.x / core.sshCommand /
  core.sshcommand in the `-z`, `key=value` and `key value` listings and by `SalGitRedactConfigValue`; 40 command
  keys (any value hidden); 18 readable control keys (user.name, core.autocrlf, remote.origin.url,
  branch.main.merge, init.defaultBranch, include.path, url.*.insteadOf, merge.tool, ...); the line form's
  multi-line values and `--show-origin`; `SalGitRedactConfigArgs` 10 hidden + 11 unchanged argument lists - a
  new function: the rows do not compile against HEAD; the harness and the fixture are the before. Results:
  `probe/r9/results.log`.
  Regression (after): round 8's `h.cpp` `fails=0`, round 5's (`review4/h.cpp`) `fails=0` (their printed values
  under alias.* now read `***`); `probe/r5` v45 `toollistings=4 temp-files-left=0`; `probe/r4` v33
  `temp-files-left=0 control-kept=yes`, v33b `backup-kept=1 others-left=0 file=half-done` - as in round 8. Build
  (`build_r1`): BUILD SUCCEEDED; saltests 648,929 checks, 0 failed (round 8: 648,541); encoding guard TOTAL 0;
  clang-format clean on `salgitparse.h`, `gcprocess.cpp`, `git458_tests.inc`, `probe/r9/h.cpp`. No new or changed
  string ids.

### Round 10 (review round 9 findings)

Fix agent of round 10 (the maintainer's rule for this run: every Git Client finding is fixed, whatever its severity).
Builds into `build_r1`; no hidden-desktop probe, no `tandemcommander.exe` started; `probe/probe458/` untouched.
"Before" = HEAD `2bfdbdf5` (its headers for the harnesses; the plug-in of the round 9 tree, scratch `impl/R9/after`,
for the fixture - `src/` is unchanged between them), "after" = the fixed tree (`build_r1` 15:08). Harnesses and
results: `probe/r10/` (`m.cpp` = the reviewer's harness unchanged, `h.cpp`, `fixture.sh`, `results.log`).

- **SHOULD 1** (sev 2, command keys the list missed): `SalGitConfigKeyHoldsCommand` now also hides `imap.tunnel`,
  `instaweb.httpd` (last part `tunnel` / `httpd`), `submodule.<name>.update` (its `!command` form; `checkout` /
  `rebase` / `merge` / `none` hidden too), `sendemail[.<identity>].smtpServer` and `.smtpServerOption` (decided
  hidden: a path there is a sendmail program, the options are its arguments), a tool's program path
  (`browser` / `difftool` / `mergetool` / `man .<tool>.path`, `lfs.customtransfer.<name>.path`) and git-svn's
  `svn.authorsProg` / `svn-remote.<name>.authorsProg` (a last part ending in `prog`). Round 9's control
  `mergetool.bc.path` is hidden now (changed to `mergetool.bc.trustExitCode` in `TestGit458R9`, commented).
  The completeness check, systematic: Git 2.51.1's key list (`git help --config` with `GIT_CONFIG_NOSYSTEM=1`,
  969 keys - scratch `impl/R10/keys.txt`) filtered for names of commands / programs / paths / tools, and every
  configuration variable of the installed documentation (`share/doc/git-doc/*.html`, scratch `scanall.py`: 180
  variables whose description says command / program / shell / executed / run / invoke / script / daemon /
  tunnel - `scanall.txt`), each read. The keys whose value Git runs, each with the rule part that hides it:

  | Key (as Git documents it) | What Git runs | Rule part |
  |---|---|---|
  | `alias.*` | a Git command or, with `!`, a shell command | section `alias` |
  | `pager.<cmd>`, `core.pager` | the pager | section `pager`; exact `core.pager` |
  | `core.editor`, `sequence.editor` | the editor | last `editor` |
  | `core.askPass` | the askpass program | last `askpass` |
  | `core.sshCommand`, `core.alternateRefsCommand`, `gpg.ssh.defaultKeyCommand`, `diff.<driver>.command`, `trailer.<keyAlias>.command`, `tar.<format>.command`, `hook.<name>.command` | a shell command | last ends `command` |
  | `browser.<tool>.cmd`, `difftool.<tool>.cmd`, `mergetool.<tool>.cmd`, `man.<tool>.cmd`, `guitool.<name>.cmd`, `trailer.<keyAlias>.cmd`, `sendemail[.<identity>].sendmailCmd` / `toCmd` / `ccCmd` / `headerCmd` | a shell command | last ends `cmd` |
  | `gpg.program`, `gpg.<format>.program` | the signing program | last ends `program` |
  | `gc.recentObjectsHook`, `uploadpack.packObjectsHook` | a hook command | last ends `hook` |
  | `svn.authorsProg`, `svn-remote.<name>.authorsProg` | git-svn's authors program | last ends `prog` (new) |
  | `core.gitProxy`, `core.fsmonitor`, `diff.external` | a proxy command, the fsmonitor hook, the diff program | exact key |
  | `credential.helper`, `credential.<url>.helper` | a helper / a shell command | `credential.*` (and last `helper`) |
  | `diff.<driver>.textconv` | a filter command | last `textconv` |
  | `merge.<driver>.driver` | the merge driver | last `driver` |
  | `filter.<driver>.clean` / `smudge` / `process`, `lfs.extension.<name>.clean` / `smudge` | a filter command | section `filter` / `lfs` + last |
  | `interactive.diffFilter` | a filter command | last `difffilter` |
  | `remote.<name>.receivepack` / `uploadpack` / `vcs` | a program on the remote side / `git-remote-<vcs>` | last part |
  | `lfs.customtransfer.<name>.args` | the transfer agent's arguments | last `args` |
  | `imap.tunnel` | the tunnel command | last `tunnel` (new) |
  | `instaweb.httpd` | the HTTP daemon command line | last `httpd` (new) |
  | `submodule.<name>.update` | `!command` | section `submodule` + last `update` (new) |
  | `sendemail[.<identity>].smtpServer`, `.smtpServerOption` | a sendmail program when a path, its options | section `sendemail` + last (new) |
  | `browser.<tool>.path`, `difftool.<tool>.path`, `mergetool.<tool>.path`, `man.<tool>.path`, `lfs.customtransfer.<name>.path` | the tool's program | section + last `path`, 3 parts (new) |

  Read, decided readable (their value names a file Git reads, a folder, or a known tool whose program the keys
  above hold): `include.path`, `includeIf.<condition>.path`, `core.hooksPath` (a folder; the hooks in it are files,
  the value runs nothing itself), `merge.tool` / `merge.guitool` / `diff.tool` / `diff.guitool`, `web.browser` /
  `instaweb.browser` / `help.browser`, `man.viewer`, `ssh.variant`, `merge.<driver>.recursive` (another driver's
  name), `gitcvs.dbDriver` (a DBI driver's name), `gc.repackFilterTo` (a path), `core.fsmonitorHookVersion`,
  `guitool.<name>.argPrompt` / `prompt` / `title` (texts). Git LFS's own keys are not in Git's documentation:
  `lfs.customtransfer.*` and `lfs.extension.*` taken from Git LFS's (`git-lfs-config(5)`).
  Tests: saltests `TestGit458R10` - one row for every key of the table (60 keys: `SalGitConfigKeyMayHoldSecret`, the
  `-z`, `key=value` (separator unknown and `'='`) and `key value` listings, `SalGitRedactConfigValue`), the round's 11
  new keys by `SalGitConfigKeyHoldsCommand` (any case); `h.cpp` part 2a the same 60 keys. Before: `h.cpp`
  `browser.ff.path`, `difftool.bc.path`, `imap.tunnel`, `instaweb.httpd`, `man.w3m.path`, `mergetool.bc.path`,
  `sendemail.smtpServer`, `sendemail.smtpServerOption`, `sendemail.work.smtpServer`, `submodule.lib.update`,
  `svn.authorsProg`, `svn-remote.svn.authorsProg`, `lfs.customtransfer.x.path` LEAK in both listings; `m.cpp`
  `submodule.lib.update`, `instaweb.httpd`, `sendemail.smtpServer` LEAK (its `imap.tunnel` / `smtpServerOption`
  values were caught by the value rule); after: none.
- **N1** (sev 1, secret names): `SalGitConfigKeyMayHoldSecret` reads the last part without `-` and `_` and also
  hides a last part that is or ends in `key` (`openai.key`, `foo.accessKey`, `foo.secretKey`), ends in `auth`
  (`foo.auth`, `foo.basicAuth`, `foo.oauth`, `sendemail.smtpAuth`), `cookie` / `cookies`, `session`, or holds
  `credential` (`foo.credentials`), `authorization`, `bearer`, `sessionid` (besides round 1-4's `pass`, `token`,
  `secret`, `apikey`, `privatekey`, `pwd`, `authkey`, `pat`). Hidden too and harmless (only `***` in the log):
  `user.signingKey` (a key's id - round 2's control row in `TestGit458R2` changed, commented), `http.sslKey` (a key file's path), `http.pinnedPubkey`, `trailer.<keyAlias>.key` (a trailer's name).
  Readable controls checked: `user.name`, `user.email`, `core.autocrlf`, `remote.origin.url` (its user-info still
  redacted by `SalGitRedact`), `branch.*.merge`, `init.defaultBranch`, `http.sslVerify`, `http.cookieFile`,
  `http.minSessions`, `core.keyword`, `diff.patience`, `sendemail.smtpServerPort`, `sendemail.smtpUser`
  (`core.sshCommand` is the command rule's). Tests: `TestGit458R10` 36 secret names in all listings + 27 readable
  controls; `h.cpp` part 2b / 2c. Before: `h.cpp` 18 names LEAK (`openai.key`, `foo.KEY`, `foo.accessKey`,
  `foo.access-key`, `foo.auth`, `foo.basicAuth`, `foo.oauth`, `foo.credentials`, `foo.credential`, `foo.cookie(s)`,
  `foo.session`, `foo.sessionId`, `foo.session-id`, `foo.authorization`, `foo.bearer`, `user.signingKey`,
  `sendemail.smtpAuth`), `m.cpp` `openai.key`, `foo.auth`, `foo.credentials`; after: none; controls readable before
  and after.
- **N2** (sev 1, not reached - the Git Client lists only with `-z`): in the line form a hidden value's next line
  that looked like an entry (`foo.bar -u bob -p S` inside `!f() {...}`) started a readable entry. Fix in
  `SalGitRedactConfigOutput`: (a) a hidden value goes on while its text is open as a shell reads it - an unclosed
  `{` or `(`, an unclosed `'` / `"` (with `\` escapes in `"`), a `\` at the end of a line; a `#` comment is skipped;
  (b) after it closes, the next entry must start with a key followed by the listing's separator - the new third
  parameter `sep` (`'='` for `--list` / `config list`, `' '` for `--get-regexp` and the other "key value" forms, `0`
  not known: then `'='`). The safe side: a hidden value that is not shell text and holds an odd quote (a password
  `pa'ss`) hides the rest of the listing. Documented limit: the line form cannot tell a closed value's next line
  from an entry when it looks exactly like one (`alias.x=!echo a\nfoo.bar=b`) - Git's documentation recommends
  `-z`. Found on the way and fixed with it (same function): a subsection holding the separator - `diff.my
  drv.textconv=cmd -p S` (`--list`, the key was cut at the space: `diff.my`) and `diff.my drv.textconv cmd -p S`
  (`--get-regexp`) - left a command value readable; with `sep` known the key ends at that separator, and a later
  separator ends the key when the text before it is a key that holds a command or a secret (only a separator
  after a `.<name>` is tried, within the first 4096 bytes of a line - no quadratic scan of a long value).
  Changed rows: round 1's `credential.helper !f() ...\r\nremote.origin.url https://h/x` (the "key value" form) now
  passes `' '` (with the unknown separator the next line is hidden - a new row), round 9's two continuation rows
  (`' '` passed; an unclosed `{` closed in the fixture text) - commented. Tests: `TestGit458R10` 19 rows; `h.cpp`
  part 2d 9 rows. Before: all 9 LEAK (`keylike-after-brace`, `-quote`, `-backslash`, `-no-equals`, `-unknown-sep`,
  `getregexp-brace`, `subsection-space-list`, `subsection-space-getregexp`, `subsection-eq-list`) and m.cpp's
  `multiline-keylike`; after: none, `user.name=Alice` readable after each.
- **N3** (sev 1, not reached - the Git Client's clone passes no `-c`): `SalGitRedactConfigArgs` also redacts
  clone's `-c <k>=<v>`, `--config <k>=<v>`, `--config=<k>=<v>`, a glued `-c<k>=<v>` (before the command - Git
  refuses it, the log still shows what was run - and after clone). Checked which subcommands take `-c`: only `git`
  itself, `clone` and `scalar` (a program of its own) - the installed documentation's pages searched for `--config` / `-c <key>`;
  `submodule update` and `init` take none. `--config-env <k>=<variable>` / `--config-env=...` stay readable (a
  variable's name). The same leak by the command line, closed with it: the value of an option that takes a command
  (new pure `SalGitOptionTakesCommand`: clone / fetch / pull / ls-remote / fetch-pack `--upload-pack`, clone's `-u`,
  push / send-pack `--receive-pack` / `--exec`, archive `--exec`, rebase `-x` / `--exec`, difftool `-x` /
  `--extcmd`, filter-branch `--<name>-filter`; separate, `=`-attached or a glued `-x<cmd>`) and the command of
  `submodule foreach` / `bisect run` (`***` for each word; m.cpp's `submodule foreach` row). New
  `SalGitCommandIndex` (the command after Git's own options). Limit: a short option inside a cluster
  (`clone -qc <k>=<v>`) is not found. Tests: `TestGit458R10` 24 redacted + 14 unchanged argument lists +
  `SalGitOptionTakesCommand` / `SalGitCommandIndex` rows; `h.cpp` part 2e. Before: 17 LEAK (part 2e) + m.cpp's 4
  (`clone --config`, `clone -c`, `-cimap.pass=`, `submodule foreach`); after: none; controls unchanged.
- **N4** (sev 1, not reached - the Git Client reads with the classic options): `GcConfigLogOut` took Git 2.46's
  `config list` for a `--get` of a key named `list` (each line by the value rule only) and `config get --regexp`
  for a `--get` of `get`. Fix: the classification is pure now - `SalGitClassifyConfigArgs` (`salgitparse.h`):
  `--list` / `-l` / `config list` a `key=value` listing; `--get-regexp`, `config get --show-names`, `config get
  --regexp --show-names`, `--get-urlmatch` / `config get --url=<url>` of a section a `key value` listing (Git's
  `get_urlmatch` prints the keys for a section, only values for a key - checked with Git 2.51.1, scratch
  `forms.sh`); `config get --regexp` without `--show-names` prints values of unknown keys - each hidden;
  `--name-only` prints keys only - kept; `-z`, `--show-origin` / `--show-scope` as before; options with a value
  (`--file`, `--blob`, `--type`, `--default`, `--comment`, `--value`, `--url`) skipped. `SalGitConfigLogOutput`
  is the old body of `GcConfigLogOut` on that classification; `GcConfigLogOut` converts the arguments and calls it.
  Tests: `TestGit458R10` 19 classification checks (classic and new forms) and 15 log rows; `h.cpp` part 2f.
  Before: `config list`, `config list --show-origin`, `config list -z`, `config get --regexp` (2 rows),
  `config get --regexp --show-names`, `config get --all openai.key`, `--get-urlmatch foo` / `foo.key` LEAK; after:
  none, `user.name=Alice`, `http.sslverify true`, `foo.name bob`, `--get user.name`, `--name-only` readable.
  End to end (`probe/r10/fixture.sh`, the plug-in's own log through the Debug seam): before `config -z --list` 7,
  `--list` / `config list` / `config list -z` / `config list --show-origin` 9 each, `config get --regexp` 1,
  `config get --all --regexp --show-names` 1, `config get --all openai.key` 1, clone `-c` / `--config` /
  `--config=` 1 each, `submodule foreach` 1 secrets in the log; after: 0 each; controls (user.name, user.email,
  remote.origin.url, branch.main.merge) readable before and after in `config -z --list` and `config list`.

  Callers enumerated: `SalGitConfigKeyHoldsCommand` - `SalGitConfigKeyMayHoldSecret`; `SalGitConfigKeyMayHoldSecret`
  - `SalGitRedactConfigValue`, `SalGitRedactConfigOutput` (new: a later separator), `SalGitClassifyConfigArgs`;
  `SalGitRedactConfigOutput` - `SalGitConfigLogOutput` only (the plug-in) and the tests; `SalGitRedactConfigArgs` -
  `GcCommandText` (the log and two `BeginStep` texts). Nothing reads these values back from the log (round 9's
  check); no probe row reads a `*.path` of a tool, a `*key` / `*auth` value or a line-form listing from the log
  (searched `probe/`, 457's and 455's probes).
  Regression (after): `probe/r9/fixture.sh` `secrets-in-log=0` in all 10 rows, controls 1 / 1 / 1; `probe/r9/h.cpp`
  `fails=0`; round 8's `h.cpp` `fails=0`; round 5's (`review4/h.cpp`) `fails=0`; `probe/r5` v45 `toollistings=4
  temp-files-left=0`; `probe/r4` v33 `temp-files-left=0 control-kept=yes`, v33b `backup-kept=1 others-left=0
  file=half-done` - as in round 9. Build (`build_r1`): BUILD SUCCEEDED; saltests 649,697 checks, 0 failed (round 9:
  648,929); encoding guard TOTAL 0; clang-format clean on `salgitparse.h`, `gcprocess.cpp`, `git458_tests.inc`,
  `probe/r10/h.cpp`. No new or changed string ids.

### Round 11 (review round 10 findings)

Fix agent of round 11 (the maintainer's rule for this run: every Git Client finding is fixed, whatever its severity).
Builds into `build_r1`; no hidden-desktop probe, no `tandemcommander.exe` started; `probe/probe458/` untouched.
"Before" = HEAD `dceddab8` (its headers for the harnesses and the saltests rows compiled alone; the plug-in of the
round 10 tree - `src/` unchanged since - for the fixture), "after" = the fixed tree (`build_r1`). Harnesses, the
measuring scripts and results: `probe/r11/` (`t.cpp` = the reviewer's harness unchanged, `measure*.sh`,
`measured.log`, `h.cpp`, `fixture.sh`, `results.log`).

- **SHOULD 1** (sev 2, secrets in Git's stderr: the shell's and Git's echoes of a configured command reached the
  command log - `e.Err = SalGitLogExcerpt(r.Err)` - the message of a failed run - `SalGitRunMessage` - and the
  progress window - `CSalGitOutputBuffer::Add`). Measured with Git 2.51.1 first (`probe/r11/measure.sh`,
  `measure2.sh`, `measure3.sh`; private configuration, 127.0.0.1 only, never `manager`): Git runs a configured
  command as `sh -c '<command> "$@"' '<command>' ...`, so bash's `$0` IS the command text, and bash prints it before
  every error - `<command>: -c: line <n>: syntax error near unexpected token ...` plus the quoted command line,
  `<command>: line <n>: <word>: command not found`, `...: No such file or directory`, `unexpected EOF while looking
  for matching ...`; a command of several lines is printed whole, its earlier lines before the marker's line. Forms
  measured: credential helpers (syntax error, missing program, a redirect, a missing path), `core.sshCommand`,
  `GIT_SSH_COMMAND`, a `ProxyCommand` (`/usr/bin/bash: -c: ...` with the command quoted), clean / smudge / process
  filters, textconv, `diff.<driver>.command`, `diff.external`, `core.editor`, `core.fsmonitor`, a trailer command, a
  merge driver, `submodule foreach`, `submodule.<name>.update`, `remote.<name>.uploadpack` / `--upload-pack`, an
  alias, `rebase -x`. Git's own messages that print the command (measured): `fatal: credential helper '<cmd>' told us
  to quit` (also over two lines), `error: external filter '<cmd>' failed [<n>]` (also over two lines), `error:
  there was a problem with the editor '<cmd>'`, `error: running trailer command '<cmd>' failed`, `fatal: Execution
  of '<cmd> <commit>' failed in submodule path '<path>'`, `error: cannot spawn <cmd>: <error>` (gpg.program,
  gpg.ssh.program, core.gitProxy - no shell: the whole value is the program's name), `fatal: cannot start proxy
  <cmd>`, `Executing: <cmd>` / `warning: execution failed: <cmd>`. Not printed (measured): `error: cannot run` (Git
  for Windows says `cannot spawn`), `git: 'credential-<name>' is not a git command` (the helper's first word only),
  the pager / askpass / hook.<name>.command (Git 2.51 has no configured hooks) - their forms in Git's message
  catalogue (strings of `git.exe`, scratch `fmt.txt`: 190 format strings that name a filter / helper / command /
  program / editor / pager / askpass / proxy / fsmonitor / gpg / ssh) taken as well: `error reading from textconv
  command '<cmd>'`, `unable to execute pager '<cmd>'`, `unable to start editor '<cmd>'`, `unable to read askpass
  response from '<cmd>'`, `fsmonitor process '<cmd>'`, `cannot fork to run subprocess '<cmd>'` / `initialization
  for subprocess '<cmd>' failed`, `failed to run command '<cmd>'`, `failed to exec '<cmd>'`, `unable to start '<x>'
  filter`, `gpg.ssh.defaultKeyCommand failed: <out> <err>`, `bisect run failed: exit code <n> from <cmd>`.
  Fix (pure, `salgitparse.h`): `SalGitRedact` = `SalGitRedactCommandEchoes(SalGitRedactSecretLines(SalGitRedactUrls(
  text)))`, so the log excerpt, the run's message and every other `SalGitRedact` sink get it. New
  `SalGitShellEchoMarker` (bash `: line <n>: ` / `: -c: line <n>: `; dash / ash `: <n>: ` only before a known kind
  of error and not on a line of Git's own), `SalGitShellErrorKind` (the kinds of error that stay readable:
  "command not found", "No such file or directory", "syntax error", "unexpected end of file", ... - a fixed list),
  `SalGitRedactEchoLine` (one line with its stream's state: a marker line becomes `***: -c: line 1: syntax error
  near unexpected token ***` / `***: line 1: ***: command not found` - every part after the marker that is not a
  known kind, the token and the quoted command line included, is `***`; a Git phrase's command becomes `***`, and a
  quoted command that goes on over lines is hidden up to the text that ends it - `' told us to quit`, the line's
  last `'`, `' failed in submodule path`, ...), `SalGitLineIsGitOwn` and `SalGitRedactCommandEchoes` (the whole
  text: the lines before a marker line - the earlier lines of a command of several lines - are hidden back to a
  line of Git's own: `fatal: ` / `error: ` / `warning: ` / `hint: ` / `remote: ` / `Cloning into ` / a progress
  line / a line already hidden or rewritten). `CSalGitOutputBuffer` (`salgitprogress.h`) keeps a `CSalGitEchoState`
  per stream (a quoted command over two pieces) and hides the earlier lines of an echoed command already in the
  window. Decided readable: a script file's own error - `$0` one word with a folder and no shell special character
  (`.git/hooks/pre-commit: line 2: npx: command not found`, a helper that is a script file): it holds no argument,
  and what follows comes from the file, not from a configured value; a shell's own name (`bash`, `/usr/bin/bash`,
  `environment` - bash's name for a function's line) is no script. Hidden on the safe side (no information is
  lost but a name): a one-word program in `cannot spawn <name>`. Documented limit: what a configured program prints
  itself (`cat: /nonexistent/<path>: No such file or directory` from inside a helper) is its own output, not an echo
  of the command - not recognisable, not changed (h.cpp's one `LEAK` after, marked as the limit and not counted).
  Callers enumerated: `SalGitRedact` - `SalGitLogExcerpt` (the log's out / err), `SalGitRunMessage` (twice: idempotent -
  saltests rows), `CSalGitOutputBuffer::Add` / `AddCommand`, `GcCommandText` (the log's command and two `BeginStep`
  texts), `gcdialogs.cpp` / `gcsignin.cpp` remote URL lists, the clone dialog's subject - none of them reads text back
  that a rewrite could break (a false match in a command line only shows `***`).
  Tests: saltests `TestGit458R11` - 29 measured stderr texts (the reviewer's three among them) through the log,
  the message and the progress window, exact results of 17, idempotence, two progress-window rows, 16
  controls unchanged (`fatal: repository ... not found`, `error: failed to push some refs`, `Permission denied
  (publickey).`, `Could not resolve host`, a refused connection, a hook's and a helper script's own error, a
  rejected push, a conflict, local changes, a pathspec, not a repository, unrelated histories, a filter driver's
  name, progress lines, a bad config line), `bash:` / `/usr/bin/bash:` as `$0` and the dash forms. Before: the
  reviewer's `t.cpp` `leaks=8` (3 of them S1), `h.cpp` part 1: 44 blocks LEAK in all three sinks (132 fails);
  after: `t.cpp` `leaks=0`, `h.cpp` part 1 0 fails (44 blocks whose secret Git echoed; the 45th is the limit above), the 14 `control-*` blocks of `measured.log` `readable`. End to
  end (`fixture.sh`, the plug-in's own log and message through the Debug seam, which now prints the log's
  `  err:` and, for a failed run, `message:`): clean filter with a syntax error / a missing program, a repository's
  `core.sshCommand` with a syntax error / a missing program, a helper that says `quit` and one with a syntax error
  against a local 401 server - Git echoed the secret 5 / 3 / 3 / 1 / 1 / 3 times (`echoed-by-git`), the log and the
  message keep 0; Git's "does not appear to be a git repository" readable. (The round 10 plug-in's seam printed
  neither the log's err nor the message: its S1 rows show only Git's echo; the pure rows are the before.)
- **N1** (sev 1, not reached): `SalGitRedactConfigArgs` skipped the values of config's `--default`, `--value`,
  `--comment` (and did not see their `=` forms). Now each value is kept aside and, once the key is known, redacted
  by `SalGitRedactConfigValue` under that key (`--default` / `--value`: a default or a value pattern of the key);
  `--comment` (free text the user chose) is always `***`; no key: `***`. `--fixed-value` takes no value (a flag);
  `--type` / `--file` / `--blob` / `--url` values stay readable (no secret). `SalGitClassifyConfigArgs` already
  skipped those values (rows added). Tests: `TestGit458R11` 15 rows; `h.cpp` part 2; the reviewer's 4 rows. Before:
  `config-default`, `config-value-eq`, `config-value-sep`, `config-comment` LEAK (t.cpp), h.cpp's 9 N1 rows LEAK;
  after: none; controls (`--default main init.defaultBranch`, `--value=^bob$ user.name`, `--type bool`) unchanged.
- **N2** (sev 1, not reached): `GcConfigLogOut` (`gcprocess.cpp`) returned the output unredacted unless `run.Args[0]`
  was `config` - a `-c <k>=<v> config --get openai.key` or `-C <dir> config --list` kept its values. The guard is
  gone: `SalGitConfigLogOutput` finds the command after Git's own options itself (`SalGitClassifyConfigArgs` /
  `SalGitCommandIndex`) and returns any other command's output unchanged (rows). Tests: `TestGit458R11` 5 rows,
  `h.cpp` part 3 (before: HEAD's guard copied - 4 LEAK; after 0), `fixture.sh` end to end: before `-c config
  --get openai.key` 1, `-c config --list` 2, `-C config get alias.x` 1 secrets in the log; after 0 each;
  `user.name` readable before and after.
- **4** (documented limit of round 10, fixed): a short option in a cluster. `SalGitRedactConfigArgs` reads a single-
  dash option of clone / rebase / difftool as Git's parse-options does: letter by letter; the first letter that takes
  a value takes the rest of the word or, when nothing follows it, the next argument (`git clone -h`: `-j -o -b -u
  -c`; `git rebase -h`: `-C -s -X -x`, `-S` / `-r` an optional value in the same word; `git difftool -h`: `-t -x`).
  Clone's `c` value is redacted as a `<key>=<value>`, a command option's (`-u`, `-x`) hidden. Replaces round 10's
  separate rules for clone's glued `-c<k>=<v>` and a glued `-x<cmd>` (now the same path). Tests: `TestGit458R11` 22
  rows (`clone -qc`, `-qc<k>=<v>`, `-nlqc`, `-qu`, `-qu<cmd>`, `rebase -ix`, `-ix<cmd>`, `difftool -yx`, ...; controls
  `clone -bc` - `c` is the branch -, `-qb`, `-qo`, `-j 4`, `rebase -Sx`, `-rx`, `-Xours -C3`, `switch -qc`, `commit
  -qam`); `h.cpp` part 2; the reviewer's `clone-cluster`. Before: 8 LEAK; after: none, controls unchanged.

  Before / after of the round's rows: `TestGit458R11` compiled alone against HEAD's headers (scratch `q.cpp`): 128 of
  180 checks fail; after 0. `h.cpp` `fails=153` -> `fails=0`; `t.cpp` `leaks=8` -> `leaks=0`.
  Regression (after): `probe/r10/fixture.sh` and `probe/r9/fixture.sh` `secrets-in-log=0` in every row (their log
  now has the `  err:` lines and a failed run's `message:` too), controls readable; `probe/r10` `m.cpp` 0 LEAK,
  `h.cpp` `fails=0`; `probe/r9/h.cpp` `fails=0`; round 8's `h.cpp` `fails=0`; round 5's (`review4/h.cpp`) `fails=0`;
  `probe/r5` v45 `toollistings=4 temp-files-left=0`; `probe/r4` v33 `temp-files-left=0 control-kept=yes`, v33b
  `backup-kept=1 others-left=0 file=half-done` - as in round 10. Build (`build_r1`): BUILD SUCCEEDED; saltests
  649,877 checks, 0 failed (round 10: 649,697); encoding guard TOTAL 0; clang-format clean on `salgitparse.h`,
  `gcprocess.cpp`, `git458_tests.inc`, `probe/r11/h.cpp`; `salgitprogress.h` - the file was not clang-formatted
  before (52 findings at HEAD), its new lines add none (50 now). Checked, not changed: `SalGitRunMessage` falls back
  to a run's output when stderr is empty - for a config read that output is not passed through the config rules, but
  a failed config read prints nothing on stdout (exit 1 / Git's message on stderr), so it is not reached. No new or
  changed string ids.

### Round 12 (review round 11 findings)

Fix agent of round 12 (the maintainer's rule for this run: every Git Client finding is fixed, whatever its severity).
Builds into `build_r1`; no hidden-desktop probe, no `tandemcommander.exe` started; `probe/probe458/` untouched.
"Before" = HEAD `3faf0a9e` (its headers for the harnesses and the saltests rows compiled alone; the round 11
plug-in for the fixture), "after" = the fixed tree. Harnesses and results: `probe/r12/` (`o.cpp`, `w.cpp`, `p.cpp`,
`l.cpp`, `f.err` = the reviewer's, unchanged; `fixture.sh`; `results.log`). Round 11's goal stays: a configured
command's secret does not reach the command log, the message of a failed run or the progress window; now an error
the user needs to understand a failure stays readable, the work is linear, and hiding never runs on past the echoed
command.

- **SHOULD 1** (sev 5, an echo hid everything before it; a script's path with a space or a backslash was taken for
  a command). Measured (the reviewer's `o.cpp` D, K, `w.cpp`): a hook's script under `.../my repo/scripts/check.sh`
  printed lint output and then `<path>: line 1: nosuchtool_y: command not found` - every line became `***`, in the
  progress window across both streams and both steps (`From https://h/x`, the ref update, `Updating ...`,
  `Fast-forward`, ` src/a.c | 2 +-`). Fix (`salgitparse.h`):
  (a) `SalGitEchoPathLike` / `SalGitEchoIsScript`: `$0` is a script file's path when it has a folder and only path
  characters - a space allowed, but only from a root (`/`, `X:/`, `X:\`, `./`, `../`, `.\`, `~/`, `.git/`), no option
  word after a space (`" -x"`; `OneDrive - Contoso` is a folder), a `:` only after a drive letter, no shell syntax
  (`; | & < > ( ) $ `` ` `` ' " = * ? [ ] { } # ! %`), no control character - and it is no shell's own name and not
  the command the shell failed to run: a program with arguments whose first word failed (`/opt/helper store S: line
  1: /opt/helper: No such file or directory`, also bash's reading of an unquoted Windows path without its
  backslashes: `C:\tools\helper.exe S` fails as `C:toolshelper.exe`) or the whole `$0` as the failed word (the last
  line of a command of several lines: `export T=S<LF>/usr/local/bin/helper: line 2: /usr/local/bin/helper: ...` - a
  script's own error never names the script). Decided: a folder-less one-word `$0` (`lint.sh: line 4: ...` of a hook's
  `sh lint.sh`) stays hidden as in round 11 - it cannot be told from the last line of a command of several lines whose
  earlier lines hold the secret (`printf S |<LF>nosuch: line 1: ...`); a path with parentheses (`Program Files (x86)`)
  is hidden (the reviewer's list counts parentheses as shell syntax).
  (b) `SalGitRedactEchoLine` returns 2 (the lines before may be the command's: hide back) only when `$0`'s last line
  shows the shell syntax of a command's end (`; | & ( ) { }` `` ` `` or a quote), when the error is on a line after
  the first (bash counts the lines of the `-c` command, so the command has earlier lines; my addition) or when the
  word that failed is not on that line (`nosuchtool --pw S<LF>echo done: line 1: nosuchtool: ...`: the failed word
  is on an earlier line; my addition, a word of at most 256 bytes); 3 when only earlier lines that go on into the next
  (`SalGitEchoContinues`: a trailing `\`, `|`, `&`, `{`, `(`) can be the command's; 1 for a shell's own name or a
  hidden `$0` (nothing printed before). The scan (`SalGitRedactCommandEchoes`, `CSalGitOutputBuffer::Add`) stops at
  a line of Git's own (`SalGitLineIsGitOwn`, extended: `> ` window command lines, `From `, `To `, ref updates
  `   1111111..2222222  main -> origin/main` / ` * [new branch]` / ` ! [rejected]` / ` + ...`, `Updating `,
  `Fast-forward`, `Already up to date`, `Auto-merging `, `CONFLICT (`, `Automatic merge failed`, `Merge made by`, a
  diffstat line ` <path> | 2 +-` / `| Bin `, ` N files changed`, ` create mode `, `Switched to `, `Your branch `,
  `HEAD is now at `, `Successfully rebased`, `Rebasing (`, `Total `, besides round 11's `fatal: ` / `error: ` /
  `warning: ` / `hint: ` / `remote: ` / `Cloning into ` / progress / `***`), an empty line, a line rewritten here,
  any other shell echo (a readable script line too), in the window the other stream (each line keeps its stream:
  `Kinds`) and the window's command line, i.e. the step's start - and after `SALGIT_ECHO_MAX_LINES` = 64 lines
  (chosen: a configuration value of more lines is not written by hand; the cap bounds a false match and the work).
  Documented limit (as round 11): a command of several lines whose last line is a plain path and whose earlier line
  failed (`nosuch --t S<LF>/usr/bin/helper: line 1: nosuch: ...`) reads as that script's own error; an empty line
  inside a command ends the scan (the reviewer's stop list).
  Tests: `TestGit458R12` - 7 readable rows (spaces, backslashes, `OneDrive - Contoso`, `~/`, dash's form) through
  the redaction, the log and the window; the window over two steps and two streams (exact text; an echo hides only
  its own stream's lines of the step); 7 leak rows still hidden (first word, path with a space, backslash path,
  option, the failed word above, a continuation, the whole `$0` failed); the stops (empty line, `Total `, a single-line
  command, the 64-line cap in the text and the window). Before: o.cpp D `***` x3, K `***`, w.cpp 8 lines `***`; after:
  all readable; `fixture.sh` (a commit-msg hook in `my repo`, Git 2.51.1): before `lint-readable=0
  script-error-readable=0 hidden-lines=4`, after `2 2 0`.
- **SHOULD 2** (sev 4, ssh's `<file>: line <n>: Bad configuration option: <x>` has bash's marker). Fix:
  `SalGitEchoIsSshConfig` - readable when the text after the marker is one of ssh's configuration messages (`Bad
  configuration option`, `Missing argument`, `keyword `, `garbage at end of line`, `Unsupported option`, `Deprecated
  option`, `Bad key types`, `Bad yes/no`, `Bad number`, `Bad SSH2 `, `Bad protocol`, `Bad escape character`, `Bad
  forwarding`, `Bad Match `) or the file ends in `/.ssh/config`, `\.ssh\config`, `\.ssh/config`, `/ssh_config`,
  `\ssh_config` (case folded), and the file is path-like (parentheses allowed when both hold); a home folder with a
  space and Windows OpenSSH's `C:\\Users\\x/.ssh/config` already pass (a). Tests: `TestGit458R12` 5 readable rows, a
  command naming `~/.ssh/config` with shell syntax still hidden. Before: o.cpp A and C `***: line 2: ***: ***`; after:
  readable; `fixture.sh` (`HOME=<work>/John Doe`): before `ssh-message-readable=0 hidden-lines=2`, after `2 0`.
- **SHOULD 3** (sev 4, quadratic). The dash form's search rescanned the rest of the line for every `: <n>: `
  candidate (64 KiB: 26 s). Fix: bash's first marker is taken; of dash's form at most 8 candidates, the kind tested
  only right after the marker (its first part, or the second for `<word>: not found`); the backward scan capped at 64
  lines; the phrase search sorted in a fixed array, preceded by a cheap test (a phrase holds `'` or `:` or is `cannot
  start proxy `), `SalGitShellErrorKind` / `SalGitLineIsGitOwn` tables of `std::string_view` (the length compared
  first). Found on the way, fixed (same class, reachable from a server's or the repository's text):
  `SalGitRedactUrls` built a scheme by inserting each letter at the front (a long run of letters before `://` was
  quadratic), `SalGitProgressClassify` erased the spaces after `remote: ` one by one and copied the rest of a
  progress line's tail per item, `CSalGitOutputBuffer::IsMessage` erased spaces one by one - all now linear.
  Timings (Release, `p.cpp`: one commit-body line through the log excerpt): before 4 KiB 102 ms, 16 KiB 1,568 ms,
  64 KiB 25,528 ms; after 0 / 0 / 1 ms. `o.cpp` costs: before 64 KiB `a: 1: b ` 30,276 ms, `x: 1: ` 53,394 ms;
  after 1 / 1 ms; 100k echo lines through the message 126 -> 101 ms, the window 154 -> 56 ms. saltests guard
  (`TestGit458R12`): 15 inputs - a 1 MiB line (`x: 1: `, `a: 1: b `, `a: line 1: `, a commit body, letters before
  `://`, `remote: ` + spaces, a progress tail of items, a phrase's end repeated, quotes, `cannot spawn ` + `: `) or
  100,000 lines (a command of several lines, a pending phrase, script errors, continuations, command echoes) - each
  under 10 s per sink (the log's redaction, the message, the window). Measured in Debug: a 1 MiB line at most 0.15 s,
  100,000 lines through the message 0.8 - 1.9 s (it redacts twice; the higher beside a build) - so the reviewer's
  example of 2 s would flake; 10 s still catches any quadratic rule (HEAD: 64 KiB took 17 - 65 s per sink, 1 MiB would
  take hours). Before (the rows compiled alone against HEAD, the cost rows at 64 KiB): 3 inputs x 3 sinks over the
  bound (17,609 - 64,609 ms); after: all far under it.
- **SHOULD 4** (sev 3, a secret of a quoted command of several lines leaked). `{"external filter '", "'"}` took the
  line's last quote as the end - an inner quote on the first line (`sh -c 'cat >/dev/null'`), the next line stayed.
  Fix: `CSalGitEchoPhrase` with Git's own texts after the command, from Git 2.51's message catalogue (scratch
  `impl/R11/fmt.txt`, the format strings of `git.exe`): `credential helper '%s' told us to quit`, `external filter
  '%s' failed [%d]` / `' is not available anymore` / `' signaled that '`, `cannot fork to run external filter '%s'`,
  `cannot feed the input to external filter '%s'`, `cannot fork to run subprocess '%s'`, `initialization for
  subprocess '%s' failed`, `subprocess '%s' requested unsupported capability '`, `error reading from textconv command
  '%s'`, `there was a problem with the editor '%s'`, `unable to start editor '%s'`, `unable to execute pager '%s'`,
  `unable to read askpass response from '%s'`, `fsmonitor process '%s'` / `' returned `, `running trailer command '%s'
  failed`, `Execution of '%s %s' failed in submodule path '`, `failed to run command '%s': `, `failed to exec '%s'`,
  `unable to start '%s' filter`, `cannot spawn %s: %s` (its last `: `), and the rest-of-line forms of round 11. An end
  (a text, or a quote that ends the line for the forms that end with `'%s'`) is taken only after an even number of
  `'` of the command - counted across its lines (`CSalGitEchoState::OddQuotes`) - so a quote of the command's own is
  never Git's closing quote; the first such end wins. Tests: `TestGit458R12` - the reviewer's text (exact), the same
  over two pieces of the window, `cannot fork to run external filter`, the editor, a credential helper, a trailer
  command, `failed to run command` over two lines with a quote on the first, `'a 'b' failed c' failed 1`. Before:
  `l.cpp` `leaks: log=1 message=1 window=1`; after `0 0 0`; `fixture.sh` (`filter.sek.clean` of two lines, Git
  2.51.1 echoed the secret twice): before `secrets-in-log=4`, after `0`.
- **SHOULD 5** (sev 3, a phrase's start without its end hid all later output). Fix: a pending command ends at a line
  of Git's own (`SalGitLineIsGitOwn`) - the line is then read normally - or after 64 lines; `unable to start '%s'
  filter` needs its end on the same line, else it is another message (`unable to start 'show' for object '<id>'`) and
  stays; `cannot spawn ` never goes on over lines; the window resets both streams' state when a step begins
  (`AddCommand`). Tests: `TestGit458R12` - the reviewer's `unable to start 'show'` with later lines readable, `unable
  to start '<cmd>' filter` still hidden, a pending command ended by `fatal: `, the 64-line cap (text and window), a new
  step. Before: o.cpp H and w.cpp's second window `***` to the end; after readable.
- **6** (note, sev 2). `remote: <server hook>: line 3: jq: command not found` - a server's line is skipped by
  `SalGitShellEchoMarker` in both forms (a server's hook holds no configured command of the user's); `cannot spawn
  <hook>` - a path (as in (a), spaces from a root) whose file name is one of Git's hook names (`pre-commit`,
  `commit-msg`, `pre-push`, ... - covers `core.hooksPath`) stays; `Execution of 'git <command> [-<option>]... <id>'`
  (lower-case command, options of letters and `-`, a hex id) stays - any other word (`git -c k=S fetch`, `git fetch S
  <id>`) is hidden; `external filter '%s' signaled that '%s'` keeps the path after `signaled that` (its own end
  text). Tests: `TestGit458R12` 7 readable rows (with a space and backslashes), 4 still hidden. Before: o.cpp E, F, G,
  I changed; after readable. Left as it is: o.cpp L - a program printing `Executing: <x>` at a line's start reads as
  `rebase -x`'s `Executing: %s` (only its text after `Executing: ` is hidden).

  Before / after of the round's rows: `TestGit458R12` compiled alone against HEAD's headers (scratch `q.cpp`): 91 of
  168 checks fail; after 0. Regression (after): `probe/r11` `h.cpp` `fails=0` (its one documented `LEAK`, the
  program's own output, unchanged), `t.cpp` `leaks=0`, `fixture.sh` `secrets-in-log=0` in every row, controls
  readable (its `filter-missing` row's exit depends on whether Git runs the filter again for an unchanged file - the
  round 11 plug-in shows the same; recorded in `results.log`); `probe/r10` `m.cpp` 0 LEAK, `h.cpp` `fails=0`,
  `fixture.sh` and `probe/r9/fixture.sh` `secrets-in-log=0` in every row, controls readable; `probe/r9/h.cpp`
  `fails=0`; round 8's `h.cpp` `fails=0`; round 5's (`review4/h.cpp`) `fails=0`; `probe/r5` v45 `toollistings=4
  temp-files-left=0`; `probe/r4` v33 `temp-files-left=0 control-kept=yes`, v33b `backup-kept=1 others-left=0
  file=half-done` - as in round 11. Build (`build_r1`): BUILD SUCCEEDED; saltests 650,045 checks, 0 failed (round
  11: 649,877); encoding guard TOTAL 0; clang-format clean on `salgitparse.h`, `git458_tests.inc`; `salgitprogress.h`
  50 findings as at HEAD (none on the new lines). No new or changed string ids.

### Round 13 (review round 12 findings)

Fix agent of round 13 (the maintainer's rule for this run: every Git Client finding is fixed, whatever its severity).
Builds into `build_r1`; no hidden-desktop probe, no `tandemcommander.exe` started; `probe/probe458/` untouched.
"Before" = HEAD `61e1b309` (its headers for the harnesses and the matrix), "after" = the fixed tree. Harnesses and
results: `probe/r13/` (`h.cpp`, `h2.cpp`, `h3.cpp`, `p2.cpp`, `measure.sh`, `over.sh` and their output `err/` = the
reviewer's, unchanged; `matrix.sh`, `mkmatrix.py`, `matrix.cpp`; `results.log`). The round's goal besides the findings:
the rule converges - a matrix measured with real bash and Git 2.51.1, every combination of the dimensions, kept in
saltests as data.

- **The matrix** (`probe/r13/matrix.sh` -> `mkmatrix.py` -> `src/saltests/git458_matrix.inc`, checked by
  `src/saltests/git458_matrix_check.inc` in saltests' `TestGit458R13` and by `probe/r13/matrix.cpp`). Measured with
  Git for Windows 2.51.1 and its bash 5.2, private HOME / GIT_CONFIG_GLOBAL / XDG_CONFIG_HOME, GIT_CONFIG_NOSYSTEM=1,
  no askpass, no helper but the case's own (never `manager`), 127.0.0.1 only, MSYS path conversion off (it rewrote
  `~/bin/x` into `~C:/Program Files/Git/usr/bin/x` in git.exe's arguments - the first run was discarded). Hidden side,
  every combination: 6 sources (credential.helper `!` via `git credential fill`, core.sshCommand and GIT_SSH_COMMAND
  via `ls-remote ssh://127.0.0.1:9` with `ssh.variant=ssh` - Git refuses a port for an unknown program's "simple"
  variant before running it -, a clean filter, textconv, an alias `!`) x 14 shapes (one line; 2 / 3 lines with the
  secret first / middle / last; a quoted secret; an inner quote on line 1; a `\` continuation; a function body;
  parentheses on one line and over two lines; the same program again on a later line, after the secret's line or
  after an export) x 7 failures (command not found; a directory; permission denied - a redirect into a read-only
  file, MSYS has no exec bit: a text file without `#!` runs as a script -; a missing input file; non-zero exit with
  the program's own output; a syntax error on line 1; on the last line) x 7 program words (bare, `~/`, `C:/`, `C:\`,
  an escaped space, a quoted path with a space, a quoted path with parentheses) = 4,116 runs. Readable side (214 runs):
  a hook, a script an alias runs (by its path and by `sh <path>`) and a credential helper that is a script, under
  `my repo`, `Program Files (x86)/Tool`, `project (1)`, `OneDrive - Contoso/repo`, `plain`, `John Doe/x (old)` in
  mixed and Windows paths, printing lint output and failing four ways (command not found, a missing file, `exit 1`, a
  directory); ssh's configuration error under such homes (`ssh -F`, never the real `~/.ssh`); ordinary Git errors
  (not a repository, a pathspec, a revision, a missing remote, a refused ssh connection, prompts disabled, a conflict,
  a rejected push, a server's hook, a bad config line). 4,330 measured cases, 3,180 distinct texts (3,048 hidden, 132
  readable; the work folder written `C:/W` in every spelling). The check: each text through `SalGitRedact`, the log
  excerpt, the run's message and the progress window - fed as the plug-in's reader splits it (`CSalGitLineBuffer`)
  with a stdout line put in at every position and once between every two pieces -, and after a line of Git's own;
  hidden: the secret reaches no sink and Git's / ssh's / the program's own lines that hold no part of the command
  (`fatal: ...`, `Please make sure ...`, `fails13: cannot reach the server`) stay; readable: every line stays.
  Before: hidden 1,423 / 3,048 pass, readable 75 / 132, measured cases 2,303 / 4,330 (sinks: redaction / log /
  message 235 each, window 1,625, kept lines 57 - all of them a folder with parentheses); after: 3,048 / 3,048,
  132 / 132, 4,330 / 4,330 (0.3 s Release).
- **1** (SHOULD, sev 3, a syntax error on line 1 of a command of several lines leaked line 1 - T3 - and a failed word
  with a space, T4). Fix (`salgitparse.h`, `SalGitRedactEchoLine`): a `: -c:` marker always hides back (a script
  file's error never has `-c:`); the word bash names is compared with the command words of `$0`'s last line as bash
  reads them (`SalGitEchoBashWords` / `SalGitEchoIsCommandWord`: quotes removed, a backslash keeps the next
  character, a word is a command's in the first position, after `; | & ( )`, a keyword or `NAME=value`), whatever
  characters it holds - not on it: hide back. Before: T3, T4 leak in the log, the message and the window; after: 0.
- **2** (SHOULD, sev 3, `SalGitEchoIsScript` ignored bash's rewriting of the failed word: T1 `~/bin/x S` fails as
  `/home/.../bin/x`, T2 `C:/Program\ Files/...` as `C:/Program Files/...`, T5 / T6 the last line `~/bin/x` /
  `C:\nosuch\helper.exe` as `C:nosuchhelper.exe`). Fix: the first word of `$0` as bash reads it
  (`SalGitEchoBashWords`), `~/<rest>` matching any path that ends in `/<rest>` (`SalGitEchoWordIs`). Before: T1, T2,
  T5, T6 leak in all three sinks (h.cpp `total-leaks=18` with T3 / T4); after: `total-leaks=0`.
- **3** (SHOULD, sev 3, over-hiding: a hook under `Program Files (x86)` / `project (1)`). Fix: parentheses of a
  name are allowed in a script's / hook's / ssh configuration file's path (`SalGitEchoParensAreNames`: balanced, not
  nested, not first, something inside, no folder separator inside; `SalGitEchoFileLike`) - unquoted, such a word is a
  syntax error for bash, which always prints the `-c:` form, so before a marker without `-c` it is a script's name.
  The one way it is not (measured): a command whose last line has such a word and whose earlier line failed first
  (`nosuch S<LF>C:/W/Tools (x86)/x: line 1: nosuch: ...`) - bash then reports the syntax error of the last line with
  the same `$0`, and a later echo of the same `$0` hides the earlier one and its lines (below, 6). Before: O1 and the
  matrix's 57 readable cases with parentheses (lint output and the error) hidden; after: readable; Windows OpenSSH's
  `C:\\W\\Program Files (x86)\\...\\config` too.
- **4** (SHOULD, sev 2, the window's scan stopped at a stdout line between the command's stderr lines - the reader
  threads, `gcprocess.cpp`). Fix (`salgitprogress.h`, `CSalGitOutputBuffer::Add`): the other stream's lines are
  stepped over (not hidden, not counted), the scan stops at the window's command line (the step's start). Before:
  h2 row 2 `leak=1`, the matrix's window 1,625 failures; after: 0.
- **5** (NOTE, sev 2, the log excerpt redacted only to the end of the line its cut falls in). Fix (`salgitcred.h`,
  `SalGitLogExcerpt`): the text is redacted up to `SALGIT_EXCERPT_AHEAD` = 1 MiB past the cut (the plug-in keeps at
  most 1 MiB of stderr: the whole of it), then cut. Cost (Release, p2.cpp): the 100k-line rows' log 0 -> 12 - 35 ms;
  saltests row: 1 MiB through a 16 KiB excerpt under 10 s. Before: h2 row 1 `log=1`; after `log=0`, Git's "Entering
  '...'" lines before it kept (now a line of Git's own, `SalGitLineIsGitOwn`).
- **6** (NOTE, sev 1, the 64-line caps). Decided, closing the leak where the evidence is unambiguous: (a) bash's line
  number - a command that failed on line n and is a command word of `$0`'s last line, or a `-c:` syntax error on
  line n (n - 1 for "unexpected end of file", measured: bash counts the line after the last) - makes n - 1 earlier
  lines the command's for sure: hidden whatever they look like (an empty line, a line like Git's), up to an earlier
  echo, a hidden line or the step's start (`CSalGitEchoBack::Must`); after them the usual stops apply; (b) a `-c:`
  marker hides back without the cap (`Unbounded`) - its extent past line n is unknown; (c) a message of Git's own
  (`error: ` / `fatal: ` / `warning: ` + the phrase) hides its quoted command to Git's end text or a line of Git's own
  without the cap (`CSalGitEchoState::Certain`); (d) an earlier echo of the same `$0` (kept as a script's error, or
  rewritten when bash's line 1 made it read as a command of one line: `nosuch S<LF>nosuch` fails on line 1 and line 2)
  is hidden with its own lines when a later one shows more (`Zero`, per line in the window: `Zeros`). Kept: the 64-line
  cap for an uncertain echo (a folder-less one-word `$0`, a word that is not on the last line) and a phrase without
  Git's prefix. A first draft stopped exactly after n - 1 lines; the matrix's "same program again" shapes (added for
  it) showed the last line may repeat the failed command - replaced by (a) + the usual scan. Before: h2 rows 3, 4
  leak; after: 0. Linear: a line is hidden once, a hidden line or another echo ends every later scan (saltests: 9
  adversarial inputs of 1 MiB - line numbers far past the text, 200,000 lines before a `-c:` marker, kept echoes
  proved commands, long words of quotes / backslashes, a pending phrase over 1 MiB of lines - each under 10 s per
  sink; Release 2.6 s for all of TestGit458R12 + R13).
- **7** (NOTE, sev 1, `> ` was Git's own in the text sinks). `> ` is no longer in `SalGitLineIsGitOwn` - the window's
  command line is a line of its own kind there. Before: h2 row 5 `> /dev/null; curl ...` `log=1`; after `log=0`.
- **8** (NOTE, sev 1, the tests' gaps) - the matrix above; and `TestGit458R13`'s rows: T1 - T6, O1, parentheses
  rules, the same `$0` twice, the window with a stdout line between, the excerpt's cut, a 66-line command with an
  empty line in it, a 67-line quoted command, the `-c:` marker without a cap, the remaining caps, `> `, the bash words
  (`C:/Program\ Files/x.exe`, `"my tool"`, `C:\x\y.exe`, assignments, keywords, redirections), idempotence. Changed
  rows of `TestGit458R12`: its cap rows now use an uncertain echo (`a b c: line 2: ...`) and a phrase without
  `error: ` - with `-c:` / `error: ` there is no cap any more.

  Regression (after): `probe/r12` o / w / l outputs identical to round 12's (times aside), `p.cpp` unchanged;
  `probe/r11` `h.cpp` `fails=0` (its documented `LEAK`, the program's own output, unchanged), `t.cpp` `leaks=0`;
  `probe/r10` `m.cpp` 0 LEAK, `h.cpp` `fails=0`; `probe/r9/h.cpp`, round 8's and round 5's `h.cpp` `fails=0`;
  fixtures `probe/r12` (`secrets-in-log=0`, lint / script error / ssh message readable, `hidden-lines=0`),
  `probe/r11`, `probe/r10`, `probe/r9` `secrets-in-log=0` in every row, controls readable; `probe/r5` v45
  `toollistings=4 temp-files-left=0`; `probe/r4` v33 `temp-files-left=0 control-kept=yes`, v33b `backup-kept=1
  others-left=0 file=half-done` - as in round 12. Build (`build_r1`): BUILD SUCCEEDED; saltests 653,360 checks, 0
  failed (round 12: 650,045); encoding guard TOTAL 0; clang-format clean on `salgitparse.h`, `salgitcred.h`,
  `git458_tests.inc`, `git458_matrix_check.inc`, `probe/r13/matrix.cpp`; `salgitprogress.h` 50 findings as at HEAD
  (none on the new lines). Documented limits: what a configured program prints itself (round 11); a command of
  several lines whose last line is only the failed word of line 1 as a plain command that then runs without an
  error (no shell syntax on that line, so nothing shows the earlier lines) reads as a command of one line - when the
  last line's command fails too, its echo hides the first (6 d). No new or changed string ids.

### Round 14 (review round 13 findings)

Fix agent of round 14 (every Git Client finding is fixed, whatever its severity). Builds into `build_r1`; no
hidden-desktop probe, no `tandemcommander.exe` started; `probe/probe458/` untouched. "Before" = HEAD `8a2ca451` (its
`salgitparse.h` / `salgitprogress.h`, unchanged since `378e2900`), "after" = the fixed tree. Harnesses and results:
`probe/r14/` (`h.cpp`, `m.sh`, `m2.sh`, `cmp.py` and `err/` = the reviewer's, unchanged but for `L4.err`'s scratch
folder written `/tmp/scratch`; `README.md`; `results.log`); the matrix of round 13 (`probe/r13/matrix.sh`,
`mkmatrix.py`, `matrix.cpp`) extended and measured again.

- **The engine.** The text sink (`SalGitRedactCommandEchoes`) and the progress window (`CSalGitOutputBuffer`) now
  share one scan back, `SalGitEchoScanBack` (a template over the text's lines and a `CSalGitEchoMeta` per line: the
  raw line, its stream, `$0`'s last line, whether a scan back hid it and which echo did, the text before it for an
  undo). The window's `Kinds` / `Zeros` deques became one `std::deque<CSalGitEchoMeta>`. An echo `<$0>: line N: ...`
  that hides lines back goes through three rules in order:
  1. *pair* - the previous echo of the same stream has the same `$0` and the C lines between the two equal (raw text)
     the C lines before the earlier one: the earlier scan is undone past C and both echoes hide exactly C lines (bash
     printed the program's output once per failure; the command is what repeats);
  2. *the line that failed* - a runtime error (not a syntax error, not `-c:`, not a placeholder): the lines that
     hold the failed word as a command word or a redirect's file (`SalGitEchoLineHoldsWord`; `CSalGitBashWord` got
     `File`) are counted among `$0`'s last line and up to N - 1 + 64 lines back (stopping at a marker or a hidden
     line; a line that goes on into the found one with `\`, `|` or `&` belongs to it); exactly one such line: hide
     exactly N - 1 lines before it (+ the lines it continues);
  3. otherwise round 13's scan, but its Must phase stops only at a marker or a hidden line.
- **1 (MUST) a line only a phrase rewrote broke the hiding** (L1 `Executing: <cmd>` on line 2, L1b): the Must phase
  no longer stops at a line some phrase rewrote (`scan 1`) - only at a shell's echo or a line hidden already. Before:
  L1 / L1b leak in redaction, log and message; after: nothing leaks (`results.log`).
- **2 (MUST) a pending phrase started on any line and swallowed bash's marker** (L2 `textconv command '` on line 2):
  a phrase without its end may go on over later lines only when its line is Git's own message (`error: `, `fatal: `,
  `warning: ` at the line's start, or `failed to run command '` at position 0 - git.c's `fprintf` without a prefix);
  checked in the Git 2.51.1 source: every multi-line quoting of a command comes from `error()` / `die()` /
  `die_message()` / `warning()` but that one. Elsewhere a phrase without its end hides only the rest of its line. A
  pending phrase ends at its end text or at a shell's echo marker - never later than the marker, the marker is then
  read as one. The pending cap and `Certain` are gone (`CSalGitEchoState` = {Pending, OddQuotes}). The matrix then
  showed that a line *like* one of Git's own inside the command Git quotes (a here-document's `Executing: deploy`,
  `fatal: no way`, `From ...` in `error: external filter '<cmd>' failed 127`) ended the pending phrase and the next
  quoted lines leaked (21 measured cases, all `clean phrase-*-heredoc-before`): Git's own line no longer ends a
  pending phrase (round 12's row "a pending phrase ends at a Git line such as `fatal: could not run trailer`" changed
  accordingly: the marker or the end text ends it; new rows with `SEKP0` / `SEKL2C`, failing before).
  `Executing: ` and `failed to run command '` were added to `SalGitLineIsGitOwn`.
- **3 (SHOULD) a program's own diagnostic before the echo was hidden** (O1 / O3 lint lines, P2 / P3 `vault is
  locked`): (a) the pair rule uses the count bash's duplicated echo proves (P2: the syntax error and its quoted line);
  (b) the line-that-failed rule stops exactly where the command begins (P3, P4 if/fi, P9 a pipeline). Kept lines in
  the log / window, before -> after: O1 0 -> 2, O3 0 -> 2, P2 0 -> 1, P3 0 -> 1 (O2, P1 unchanged 2 / 1).
- **4 (SHOULD) a placeholder `$0`** (`bash -c '<cmd>' --` of pre-commit, `sh -c '<cmd>' _`, `xargs sh -c ... _`,
  `-`): an echo whose `$0` is `--`, `-` or `_` is rewritten (its `$0` kept) and hides nothing back, unless the failed
  word stands on the shape's last line of a several-line command or it is a `-c:` syntax error (there `$0` is proven
  to be no program's name). `sh` / `bash` were already a shell's own name. Measured: the matrix's readable idioms
  (`bashdash`, `shunder`, `xargs`, `findexec`, `shsh`, `bashbash` x command not found / a missing file) keep every
  line of the hook's own output; the echo line itself is rewritten by design (the matrix's `Exempt` prefix).
- **5 (NOTE) `while expanding alias '<name>': '<command>'`**: phrase flag `SALGIT_PH_ALIAS` - the command after
  `': ` is hidden up to the last `': ` (L9 `nosuch13SEKL9` leaked in every sink before, nothing after; a quoted
  variant `'a 'b': c'` too).
- **6 (NOTE)** the generated `src/saltests/git458_matrix.inc` is wrapped in `// clang-format off` / `on`
  (`mkmatrix.py`).
- **7 (NOTE)** absolute scratch paths and the user name in committed files are written as placeholders, the meaning
  kept: `evidence/R2`, `R4`, `R5`, `R8`, `probe/g5/results.log`, `probe/r12/o.cpp` + `results.log`,
  `probe/r13/err/O1`, `O2`, `O4`, `T1`, `T5` (a rooted path stays rooted: `C:/scratch`, `/tmp/scratch`),
  `probe/regress457/result_*.txt`, `probe/store458/results.log`, an ssh-config row of `git458_tests.inc` (`user`).
  Left alone: `probe/probe458/` (the coordinator's running probe) and `git449_tests.inc`'s `SalGitInitials` row
  (feature 449's test data, the initials of a name).
- **The matrix, extended** (`probe/r13/matrix.sh`): a program `vault13` that prints its own diagnostic (1 / 3 lines,
  with and without `error:` / `warning:`; on a line of its own before the shape or on the shape's first line) x 14
  shapes x 3 failures; phrase-like lines of the command (`Executing: `, `error: ... '`, `external filter '`,
  `textconv command '`, `fatal: `, `hint: `, `remote: `, `From `, `To `, a progress line) by `echo ... >&2` or a
  here-document's line, before / after the secret's line x 3 failures; the readable idioms of item 4. **A bug of the
  matrix itself fixed**: `PATH="$W/home/bin:$PATH"` with `$W` written `C:/...` split PATH at its `:` - round 13's bare
  `fails13` (the program's own output, `owncode`) was never found and measured "command not found"; now
  `$(cygpath -u "$W")`. 22 texts of round 13 changed by that (the program now runs and prints `fails13: cannot reach
  the server`). Size: 7,078 measured cases, 5,372 distinct texts (5,230 hidden, 142 readable; round 13: 4,330 /
  3,180). Before: hidden 4,400 / 5,230, readable 138 / 142, measured cases 6,082 / 7,078 (kept lines 721, the
  redaction 113, log 113, message 110, window 83; all failures in the new dimensions); after: 5,230 / 5,230, 142 /
  142, 7,078 / 7,078 (750 ms). Round 13's 3,180 old texts: 3,108 regenerated identically, 22 changed (the PATH bug),
  50 merged into another case's text (`owncode` with another program word: now the same output). saltests' size check raised to >= 7,000 / >= 5,300.
- **Tests first**: `TestGit458R14` (205 checks: L1 - L1d, L2 and the pending rules, P2 - P9, the pair, a redirect,
  `|| exit`, output between, placeholders, the alias, `SalGitEchoLineHoldsWord` / `SalGitLineIsGitOwn`, idempotence,
  cost inputs) - compiled alone against HEAD's headers: 68 of 193 failed (the late rows `SEKP0` / `SEKL2C` leak at
  HEAD too, `results.log`); after: 0 failed. Changed expectations of earlier rounds: R12's capped pending phrase (all
  later lines now readable), R13's c3 (`x running trailer command '***`).
- **Cost**: the reviewer's `h.cpp cost` inputs before / after within a factor of 2.7 (largest: 100k same `$0` with
  plain lines, message 190 -> 221 ms; `-c: line 2` repeated, redaction 24 -> 64 ms); round 12's / 13's guards: 100k
  echo lines message 132 ms, window 81 ms, 100k markers message 130 ms - linear.

  Regression (after): `probe/r13` `h.cpp` `total-leaks=0`, `h2.cpp` no `leak=1` row, `h3.cpp` / `p2.cpp` as in
  round 13; `probe/r12` o (no marker hidden) / w / l (`leaks: log=0 message=0 window=0`) / p; `probe/r11` `h.cpp`
  `fails=0` (its documented `LEAK`, the program's own output, unchanged), `t.cpp` `leaks=0`; `probe/r10` `m.cpp` 0
  LEAK, `h.cpp` `fails=0`; `probe/r9/h.cpp`, round 8's and round 5's `h.cpp` `fails=0`; fixtures `probe/r12`
  (`secrets-in-log=0`, lint / script error / ssh message readable, `hidden-lines=0`), `probe/r11`, `probe/r10`,
  `probe/r9` `secrets-in-log=0` in every row, controls readable; `probe/r5` v45 `toollistings=4 temp-files-left=0`;
  `probe/r4` v33 `temp-files-left=0 control-kept=yes`, v33b `backup-kept=1 others-left=0 file=half-done` - as in
  round 13. Build (`build_r1`): BUILD SUCCEEDED; saltests 655,758 checks, 0 failed (round 13: 653,360); encoding
  guard TOTAL 0; clang-format clean on `salgitparse.h`, `git458_tests.inc`, `git458_matrix_check.inc`,
  `probe/r13/matrix.cpp` (the matrix `.inc` is off); `salgitprogress.h` 50 findings as at HEAD. Documented limits:
  what a configured program prints itself (round 11); the line-that-failed rule needs the failed word on a line of
  the command - a word run indirectly (`eval`, a variable, a function defined elsewhere) or a last line bash never
  reached falls back to rule 3, which may hide a program's own diagnostic before the echo (the safe side); the
  progress window shows a line that a later echo hides for the moment between the two; a shell's echo of a
  placeholder (`--: line 1: ...`) is rewritten by design. No new or changed string ids.

- **Probe correction (coordinator, after review round 13)**: the full GUI probe on the build of 378e2900 ended
  31 pass / 1 fail / 1 owed to a person - commit 553582bd's subject says 32 pass, which is wrong (8a2ca451 corrects
  it). G5-R7-1c failed because the main window answered 1 of 34 pings before Options showed; the row on its own
  passed three times (0 of 33 / 34). A timing of the probe, not of the product (round 13 touched only the
  redaction headers): the probe now excuses only a ping answered in the first 1.5 s and before any Git connected
  to the hanging pipe - a later one still fails the row (no pumping, 143 / 421).

### Round 15 (review round 14 findings)

Fix agent of round 15 (every Git Client finding is fixed, whatever its severity). Builds into `build_r1`; no
hidden-desktop probe, no `tandemcommander.exe` started; `probe/probe458/` untouched. "Before" = HEAD `08b55e1a` (its
`salgitparse.h` / `salgitprogress.h` / `salgitcred.h`), "after" = the fixed tree. Harnesses and results:
`probe/r15/` (`m.sh`, `m2.sh`, `h.cpp`, `rv.cpp` and `err/` = the reviewer's, unchanged; `README.md`; `results.log`);
the matrix of round 13 (`probe/r13/matrix.sh`, `mkmatrix.py`, `matrix.cpp`) extended and measured again.

- **Security before readability - the maintainer's decision of 2026-12-08** (binding, `decisions.md`; it replaced
  the coordinator's first design rule of this round - "a readability rule may hide less only on positive proof" -
  midway; a first fix in that form, which kept round 13's line numbers as a minimum and turned round 14's two
  inferences into rules that only add, passed the whole matrix too, and was then replaced by the simpler rule).
  The rule (`SalGitEchoScanBack`, the comment there): a shell's echo whose `$0` is not proved no command's text hides
  its `$0` and every earlier line of the same stream back to the step's start, except the lines of Git's own
  unambiguous form (`SalGitLineIsGitOwn`: `fatal:` / `error:` / `warning:` / `hint:` / `remote:`, `From ` / `To `,
  ref updates, progress, `Executing: ` ..., a line hidden already) and empty lines - no line numbers, no cap, no
  pair of echoes, no "the last line holds the failed word". Proofs that keep lines (SalGitRedactEchoLine): a
  script's path with a folder (`SalGitEchoIsScript`), ssh's message about its configuration file, a shell's own
  name (`bash: line 1:`, `environment`), a placeholder `$0` (`--`, `-`, `_`; not when it failed itself or for a
  `-c:` syntax error); the other stream and the step's start (the window). A pending quoted phrase of Git's own
  `error:` / `fatal:` / `warning:` line ends at its end text or a shell's echo marker, no cap (round 14's stricter
  form of the maintainer's "or the next Git-own line": ending at a line of Git's form inside the quoted command
  leaked 21 measured cases in round 14). **The accepted cost**: a program's own output and a hook's lint output
  before such an echo are hidden (the matrix: a program's own lines before an echo, `locked13`, kept 1,992 / 1,992
  before -> 558 / 1,992 after - those kept have Git's own form, `error: vault13: ...`, `warning: ...`; the
  scripts named without a folder, Exempt `*`: their lines hidden).
  **Deleted** (existed only to keep echoed text readable): round 13's line-number `Must` and `Unbounded`, the 64-line
  cap `SALGIT_ECHO_MAX_LINES`, round 13's "one line" reading (return value 3) and `SalGitEchoContinues`, the crossing
  of an earlier echo of the same `$0`, round 14's pair of echoes with its undo (`Snap`, `SnapKept`, `By`), the line
  that failed (`Runtime`, `OnLast`, `LineNo`), `SalGitEchoIsCommandWord`, `CSalGitEchoBack::Zero` /
  `CSalGitEchoMeta::Zero`, the line number out of `SalGitShellEchoMarker`. Linear: a scan stops at the stream's
  previous scanned echo (`CSalGitEchoMeta::Scanned`).
- **1 (MUST, sev 5) the line that failed un-hid line 1** (A1 `"${VAULT:-vault15}" login || exit 1`, A2 `command
  vault15`, A4 `P=vault15; $P`, A3 the window between two echoes). Fixed by the rule (no line count at all).
  Before: A1, A2, A4 leak in all four sinks; after: no sink (`results.log`; saltests `TestGit458R15` rows A1 - A5,
  A3's window after the first echo alone).
- **2 (MUST, sev 5) the pair's undo restored a secret** (B4 `export T=S<LF>f15` and `f15`; B1 a suffix, C > 0). The
  pair is gone; nothing a scan hid is shown again. Before: B1, B4 leak in all four sinks; after: none (rows B4, B1,
  B5 and bash's syntax-error pair over a here-document's `Executing: ` line - the matrix's phrase cases).
- **3 (SHOULD, sev 3) a CR at the end of `$0`'s lines split the echo** (C9 `export T=S\r\nnosuch15 x\r: line 2:
  ...`). A CR directly before `": "` is no line end (`SalGitCrInLine`, `SalGitLineEnd`): the text sinks
  (`SalGitRedactCommandEchoes`, `SalGitDropInternalLines`), the window's reader `CSalGitLineBuffer` (a CR is held
  until the next two characters show it, across pieces; `Rest()` returns a held CR with the line) and
  `CSalGitOutputBuffer::Add` (such a piece is one line). Before: C9 leaks in all four sinks; after: none (rows C9,
  `nosuch13\r: line 2: nosuch13\r: command not found`, a `-c:` pair with CRs, the reader fed byte by byte: progress
  lines still end at their CR, `\r\n` as before). The matrix's `crlf` dimension: `$(...)` of Git for Windows' bash
  dropped the last line's CR - the generator appends it (`CMD="${CMD%$'\r'}"$'\r'`).
- **4 (NOTE, sev 2) a script named without a folder** (`bash check.sh` in a hook): **decided - a documented limit**,
  over-hidden on the safe side. The file system is not asked: the sinks are pure text rules shared by four sinks,
  the log excerpt and the message are made after the run (the files may have changed), and an existing file of that
  name is no proof - a configured command whose last line runs `check.sh` from PATH prints the same echo (the same
  hole this round found for a path with a folder, below). Row: `check.sh: line 3: clang-tidy: ...` hides the lint
  line; the matrix's `bash lint13.sh` / `sh lint13.sh` cases are Exempt `*`.
- **5 (NOTE, sev 2) line 1 with the failed word alone on the last line** (C17 `"${P:-nosuch15}" S || exit 2<LF>echo
  ok<LF>nosuch15: line 1: ...`). Fixed by the rule (no "one line" reading). Before: leaks in all four sinks; after:
  none (row C17).
- **6 (NOTE, sev 1) pointers to scratch folders**: `salgitparse.h`'s phrase comment names Git 2.51.1's source lines
  (`convert.c:667, :694, :735, :790`, `credential.c:538`, `diff.c:7368`, `editor.c:97, :116`, `sub-process.c:106`,
  `trailer.c:238`, `git.c:1003`); `probe/r14/cmp2.py` committed and `probe/r14/README.md` points to it.
- **Met on the way (sev 5, fixed): a script's path with a folder proves nothing when an earlier line holds its
  failed word** - a configured command whose last line runs a script: `export TOK=S<LF>nosuch13 --x<LF>./check13.sh`
  prints `export TOK=S<LF>nosuch13 --x<LF>./check13.sh: line 2: nosuch13: command not found` (measured, the matrix's
  `lastscript` cases: 17 texts leaked in every sink at HEAD). An echo kept as a script's error with a runtime error
  (`CSalGitEchoBack::Script`) is hidden and scanned as a command's when a line before it (back to the stream's
  previous echo) holds the failed word as a command's name or a redirection's file (`SalGitEchoLineHoldsWord`).
  Rows `SEKLS`, `SEKLS2`; a hook's own error after its lint output stays readable. Left (the maintainer's proof
  stands): such a command whose earlier line runs the program indirectly (`$P x<LF>./check.sh`) keeps the echo.
- **The matrix, extended** (`probe/r13/matrix.sh`, header): `indirect` (5 forms x 3 fallbacks x 3 layouts), `crlf`
  (16 shapes x 2 failures), `lastscript` (3 forms x 3 layouts) at each of the six sources; source `multi` (7 relations
  x 2 failures x 3 combinations); readable `bash lint13.sh` / `bash ./lint13.sh` hooks and aliases. Size: 7,648
  measured cases, 5,830 distinct texts (5,684 hidden, 146 readable; round 14: 7,078 / 5,372). The check
  (`git458_matrix_check.inc`): `locked13` lines may be hidden (the accepted cost), Exempt `*` = every line may change.
  Before: hidden 5,459 / 5,684, readable 146 / 146, measured cases 7,365 / 7,648 (failing: redaction / log / message
  221, window 225 - indirect, crlf, lastscript, multi); after: 5,684 / 5,684, 146 / 146, 7,648 / 7,648 (735 ms
  Release). Ordinary Git errors without a marker (not a repository, pathspec, revision, missing remote, refused ssh,
  prompts disabled, conflict, rejected push, a server's hook, a bad config line) and ssh's configuration errors under
  folders with spaces / parentheses stay readable (the readable side passes whole).
- **Tests first**: `TestGit458R15` (133 checks) - compiled alone against HEAD's headers 86 failed; after 0. Changed
  expectations of earlier rounds (the rule): R12 `r6` / `SEKRA` / `SEKR8` (the line before an echo of line 1 is
  hidden), R12 / R13 cap rows (`text 35` / `text 36`: no cap, every earlier line hidden), R13 `kept before` (hidden),
  R14 item 3 rows P2 - P9 and `SEKO4` (the program's own diagnostic / lint line hidden), R13's
  `SalGitEchoIsCommandWord` rows now check `SalGitEchoLineHoldsWord`. The round's rows R12 - R15 compiled alone:
  before 332 of 6,471 failed (the matrix's new data in R13), after 0.
- **Cost** (Release): the reviewer's `rv.cpp cost` before / after - rule 2's 2,000 echoes x 50 lines redaction 59 ->
  28 ms, the window 80 -> 50 ms; pairs 28 -> 27 ms; 100k lines + 20k adjacent echoes 68 -> 41 ms; `h.cpp cost` all
  within the same range (100k same `$0` with plain lines: message 117 ms, window 135 ms); round 12's guards (100k echo
  lines message 123 ms, window 78 ms) - linear.

  Regression (after): `probe/r14` `h.cpp` files no leak, hand rows no leak; `probe/r13` `h.cpp` `total-leaks=0`,
  `h2.cpp` no `leak=1` row, `h3.cpp` / `p2.cpp` as in round 14; `probe/r12` o (no marker hidden) / w / l (`leaks:
  log=0 message=0 window=0`) / p; `probe/r11` `h.cpp` `fails=0` (its documented `LEAK`, the program's own output,
  unchanged), `t.cpp` `leaks=0`; `probe/r10` `m.cpp` 0 LEAK, `h.cpp` `fails=0`; `probe/r9/h.cpp`, round 8's and round
  5's `h.cpp` `fails=0`; fixtures `probe/r12` (`secrets-in-log=0`, lint / script error / ssh message readable,
  `hidden-lines=0`), `probe/r11`, `probe/r10`, `probe/r9` `secrets-in-log=0` in every row, controls readable;
  `probe/r5` v45 `toollistings=4 temp-files-left=0`; `probe/r4` v33 `temp-files-left=0 control-kept=yes`, v33b
  `backup-kept=1 others-left=0 file=half-done` - as in round 14. Build (`build_r1`): BUILD SUCCEEDED; saltests
  656,348 checks, 0 failed (round 14: 655,758); encoding guard TOTAL 0; clang-format clean on `salgitparse.h`,
  `salgitcred.h`, `git458_tests.inc`, `git458_matrix_check.inc`, `probe/r13/matrix.cpp`; `salgitprogress.h` 51
  findings (HEAD 50; the new `CSalGitLineBuffer::Put` is written as the file's own `Feed`). Documented limits: what a
  configured program prints itself (round 11); a script named without a folder (4); a command whose last line runs a
  script by its path after an indirect failure (above); a configured command's line that has Git's own form keeps
  its text (the maintainer's exception). No new or changed string ids.

- **Probe notes (coordinator, after review round 14)**: the full GUI probe on the build of fd2c08fe ended 31 pass /
  1 fail / 1 owed to a person: R1-V1-4 read the history's rows 800 ms after the command (rows -1); on its own it
  passed twice (rows 1) and now waits up to 5 s for the first page - the product is unchanged. Review 14 N3: G5-R7-1c
  excuses only the first ping (in the first 1.5 s, before any Git connected to the hanging pipe). Review 14 N4: the
  probe writes the user's profile folder as `<profile>` in every spelling, and the committed result files were
  cleaned the same way (4110fff7). The two rows again: 2 pass, the registry and the Git Client folder identical.

### Round 16 (review round 15 findings)

Fix agent of round 16 (every Git Client finding is fixed, whatever its severity). Builds into `build_r1`; no
hidden-desktop probe, no `tandemcommander.exe` started; `probe/probe458/` untouched. "Before" = HEAD `ea2cec8e` (its
`salgitparse.h` / `salgitprogress.h` / `salgitcred.h`), "after" = the fixed tree. Harnesses and results: `probe/r16/`
(`m.sh`, `h.cpp`, `err/` = the reviewer's, with E1 - E4 added and `GIT_SSH_VARIANT=ssh` set; `p16.cpp` the round's
costs; `README.md`; `results.log`); the matrix of round 13 (`probe/r13/`) extended and measured again.

- **The maintainer's final rule (binding, 2026-12-08)**: every stderr line with a shell's echo marker hides EVERY
  earlier line of the same stream back to the step's start, except lines of Git's own unambiguous form and empty
  lines. No proof skips the backward hiding: a shell's name, an empty `$0`, a placeholder, `environment`, a script's
  path or ssh's configuration file decide only whether the marker line keeps its `$0`. `SalGitEchoScanBack` runs for
  every echo (`SalGitRedactEchoLine` returns 2 for each); the skips of round 15 are deleted - the shell-name,
  placeholder and subject branches of `SalGitRedactEchoLine`, `CSalGitBashWord`, `SalGitEchoBashWords`,
  `SalGitEchoWordIs`, `SalGitEchoLineHoldsWord`, `CSalGitEchoBack::Script`, `CSalGitEchoMeta::Raw` / `Seq`.
  `SalGitLineIsGitOwn` is now exactly `fatal: ` / `error: ` / `warning: ` / `hint: ` / `remote: `, `From ` / `To `, a
  ref update in Git's exact form (` <flag> [new branch]` and Git's other fixed brackets, ` <flag> <hex>..<hex>` /
  `...`) and a progress line in Git's exact form (new `SalGitLineIsGitProgress`: `<Name>: <n>% (<a>/<b>)` / `<Name>:
  <n>`, then only `, done.`, `, completed with N local object(s).`, `, <amount>[ | <rate>]` with Git's / Git LFS's
  units; `Rebasing (a/b)`; at most 256 characters). Removed from the list (E2, SHOULD): diffstat, `rename `,
  `Total `, `Updating `, `Fast-forward`, `Your branch `, `Switched to `, `Cloning into `, `Entering '`, `Executing: `,
  `failed to run command '`, a line starting `***`. Quoted phrases keep round 15's behaviour.
  What keeps `$0` on the marker line: a script's path (`SalGitEchoIsScript`: path-like, not a shell's name or
  `environment`; with a space, the file's name must hold none and end `.sh` / `.bash` or be a hook - review round 13's
  `x (old)/check (1).sh` is no longer a proof) or ssh's configuration file **with ssh's own message after it**
  (`SalGitEchoIsSshConfig` now requires it); never for a `-c:` syntax error. When the scan hid a line before such a
  kept echo, the echo's failed word is hidden too (met on the way, sev 5: bash names the expanded word -
  `export T=S; $T<LF>/usr/bin/true` prints `/usr/bin/true: line 1: S: command not found`); ssh's configuration
  message stays whole.
- **MUST 1 - D1, D2, D3, D4, D10, D12, D13, E1, E3, E4** (`$0` empty / CRLF-empty / `bash` / `/usr/bin/bash` /
  `/bin/sh` / `exec /bin/bash` / `environment` / a placeholder `--`; `core.sshCommand` / `GIT_SSH_COMMAND` ending in
  or beginning with an empty line): before - every case leaks the secret in all four sinks (redaction, log excerpt,
  message, window); after - none (`probe/r16/results.log`: `leak redact=0 log=0 msg=0 win=0` for all 17 files; D8,
  D9, D11 did not leak before either). Rows `TestGit458R16` MUST 1, the placeholders `-` / `_`, `bash: -c:`.
- **MUST 2 - D5, D6, D7 and the case left in round 15 (`$P x<LF>./check.sh`)**: a script's path as `$0`'s last line
  hid nothing before it (`set -u` unbound, read-only `UID`, `/usr/bin/false get`). Before: D5, D6, D7 leak in all
  four sinks; after: none - `/usr/bin/true: line 2: ***: unbound variable`, `/usr/bin/ssh: line 1: ***: readonly
  variable`, `./check.sh: line 2: ***: command not found` (rows D5, D6, D7, `SEK16X`, `SEK16F`, `SEK16L` /
  `SEK16M`, `SEK16B`, `SEK16H`, `SEK16S`, `SEK16T`).
- **SHOULD - E2** (`  printf %s S | 2>/dev/null tee /dev/null` looked like a diffstat line): before leaks in all four
  sinks; after none; the rows list the removed look-alike forms (hidden before an echo) and Git's own forms (kept).
- **NOTE - a held CR delayed progress**: `CSalGitLineBuffer::Put` passes a line that a CR ends at once when it is a
  progress line of Git's exact form (`SalGitLineIsGitProgress`); any other CR is still held until the next two
  characters show it (round 15, 3). Safe: such a line can hold no part of a command, and a marker that follows (`\r:
  line 2:`) still hides it as an earlier line (rows `SEK16N`, `SEK16O`, the reader fed piece by piece). **Copy
  Output** (`GC_PW_BTN_COPY` -> `OutputText()`) copies the window's lines as they are at the click: a line a later
  marker will hide can be copied before that marker arrives - the same as what the window showed at that moment;
  accepted and documented (the window cannot know the future; the log excerpt and the message are made after the run
  and hold the hidden form).
- **Met on the way (sev 3, fixed): the window's status line read the wider classifier** - `CGcOpRun::Output` set
  `Snap.Line = SalGitProgressClassify(piece)`, which puts any text after a comma into `Amount` (shown in the status
  line): an echoed command's line `Token: 5, <secret>` reached it unredacted while the output hid it. New
  `SalGitProgressForStatus` (`salgitprogress.h`) takes Git's exact form only; rows `SEK16W` and 11 real progress lines
  read the same as before. **Met on the way (sev 5, fixed): `warning: invalid credential line: <text>`** (Git echoes
  a credential helper's bad line) leaked the matrix's helper-1277 / 1278 cases once the shell skips were gone - a
  phrase (`SALGIT_PH_REST`) now hides its rest.
- **The matrix, extended** (`probe/r13/matrix.sh`, `hidden_r16`): `lastline` (12 last lines - empty, CRLF-empty,
  `bash`, `/usr/bin/bash`, `/bin/sh`, `exec /bin/bash`, `environment`, `--`, `-`, `_`, `/usr/bin/true`,
  `/usr/bin/false get` - x 4 failures: not found, `|| exit 1`, `set -u`, read-only), `gitlike` (12 look-alike lines
  x 2 layouts), `leadempty` (2 x 2); readable: ssh's configuration with two bad options, a nested `bash -c`, Git's own
  lines before a hook's error. `mkmatrix.py` writes Git's textconv temporary files as `git-blob-XXXXXX` and the temp
  folder's Windows / mixed spellings as `C:\T` / `C:/T` (they held a user path). Size: 8,107 measured cases, 6,211
  distinct texts (6,062 hidden, 149 readable; round 15: 7,648 / 5,830); of round 15's 5,830 texts 5,827 are
  identical. The check (`git458_matrix_check.inc`): a line before the last marker that is not of Git's own form may
  be hidden (the cost), and the last marker line's tail may change when such a line precedes it.
  Before: hidden 5,790 / 6,062, readable 149 / 149, measured 7,774 / 8,107 (272 failing in each sink); after: 6,062 /
  6,062, 149 / 149, 8,107 / 8,107 (766 ms Release).
- **The accepted cost (the maintainer's)**, counted by `matrix.cpp`: lines before the last echo marker that are not of
  Git's own form - kept 0 of 20,198 in the hidden cases (before 324 of 19,728) and 0 of 245 in the readable cases
  (before 242 of 245); readable cases with such a line hidden: 124 of 149 (before 2); a program's own lines before an
  echo (`locked13`) kept 498 of 1,992 (round 15: 558). **Ordinary Git
  failures without a marker** (not a repository, pathspec, revision, missing remote, refused ssh, prompts disabled,
  conflict, rejected push, a server's hook, a bad config line, publickey, an unknown host, LFS): asserted whole - 12 /
  12 matrix cases pass unchanged, and the `readable` rows of `TestGit458R16`. Changed expectations of earlier rounds
  (the rule, each with a comment): R11 `e60` / the Cloning window row, R12 SHOULD 1 (7 rows: the lint lines and the
  failed word hidden, the script's path kept; its error alone stays whole) / the post-merge window / `r5` / the
  `Total ` row, R13 `t5` / `t6` (a path without an argument keeps `$0`) / the scripts with spaces and parentheses
  (`check (1).sh` no longer a proof) / `x` / `rr2` / the log excerpt's noise (now `remote: ` lines), R14 `L1` and
  the placeholder rows, R15 `SEKLS` and the hook row; R13's matrix size checks raised to 8,000 / 6,100. The plug-in
  fixture `probe/r12` hook row now expects `lint-readable=0 script-error-readable=0`, new `script-path-readable=2`.
- **Tests first**: `TestGit458R16` (769 checks) compiled alone against HEAD's headers: 319 failed; after 0. The whole
  `git458_tests.inc` alone: 9,753 checks, 0 failed.
- **Cost** (Release, linear): `p16.cpp` before / after - a 1 MiB line and a 1 MiB `$0`: 0 - 16 ms each sink; 100k
  plain lines before one echo: 16 - 46 ms; 1 MiB of empty-`$0` / `bash:` / script echoes: <= 47 ms; 1 MiB of CR
  progress + an echo: <= 47 ms; 100k markers in a row: redaction 47 - 63 ms, message 78 - 94 ms, window 63 - 78 ms over two runs (before 62 / 78 /
  79; `GetTickCount`, 16 ms steps).
  `h.cpp cost` (the reviewer's) within before's range (100k same `$0` with plain lines: message 116 ms, window
  138 ms); round 12's guards (100k echo lines message 151 ms); `TestGit458R16`'s six cost rows each < 10 s in Debug.

  Regression (after): `probe/r16` `h.cpp` 17 files no leak; `probe/r15` `h.cpp` files and hand rows no leak, `rv.cpp`
  (ordinary output: `hook bash check.sh`, `make lint`, `npm`, `pre-commit`, LFS, ssh with spaces - as in round 15;
  costs as before); `probe/r14` `h.cpp` no leak; `probe/r13` `h.cpp` `total-leaks=0`, `h2.cpp` no `leak=1` row,
  `h3.cpp` / `p2.cpp` as before; `probe/r12` o / w / l (`leaks: log=0 message=0 window=0`) / p; `probe/r11` `h.cpp`
  `fails=0`, `t.cpp` `leaks=0`; `probe/r10` `m.cpp` 0 LEAK, `h.cpp` `fails=0`; `probe/r9`, round 8's and round 5's
  `h.cpp` `fails=0`; fixtures `probe/r12` (`secrets-in-log=0`; the hook row's cost above; ssh's message readable),
  `probe/r11`, `probe/r10`, `probe/r9` `secrets-in-log=0` in every row, controls readable (r11 `filter-missing`
  `exit=0 / 128` as in earlier rounds - Git's racy index); `probe/r5` v45 `toollistings=4 temp-files-left=0`;
  `probe/r4` v33 `temp-files-left=0 control-kept=yes`, v33b `backup-kept=1 others-left=0 file=half-done`.
  Build (`build_r1`): BUILD SUCCEEDED; saltests 657,487 checks, 0 failed (round 15: 656,348); encoding guard
  TOTAL 0; clang-format clean on `salgitparse.h`, `git458_tests.inc`, `git458_matrix_check.inc`, `gcprogress.cpp`,
  `probe/r13/matrix.cpp`, `probe/r16/p16.cpp`; `salgitprogress.h` 51 findings (HEAD 51). Documented limits: what a
  configured program prints itself (round 11); Copy Output before a later marker (above); a configured command's
  line that has Git's own form keeps its text (the maintainer's exception). No new or changed string ids.

### Round 17 (review round 16 findings)

Fix agent of round 17. Builds into `build_r1`; no hidden-desktop probe, no `tandemcommander.exe` started;
`probe/probe458/` untouched. "Before" = HEAD `90cb99ea`, "after" = the fixed tree. Harnesses and results: `probe/r17/`
(`m.sh`, `m2.sh`, `h.cpp` = the reviewer's, unchanged; `err/G1.err` - `G5.err`; `h17.cpp` the cut sweep with the
plug-in's flag and the costs; `fe.sh` / `err/F1.err` met on the way; `README.md`; `results.log`).
**The maintainer's decision of 2026-12-08 (midway through this round)**: findings of severity 1 - 3 are no longer fixed
in this run - they go to the backlog's Inbox. So this round fixes MUST 1 (sev 5) only; MUST 2, MUST 3 and the NOTE
are left undone (below). A first draft of MUST 2 / MUST 3, not tested, was discarded (the tree has none of it).

- **MUST 1 (sev 5) a cut text ended inside a shell's echo before its marker.** GcRun keeps the first 1 MiB of stderr
  (`errAll`), stdout to the run's limit (`OutCut`), `SalGitLogExcerpt` cuts at its limit + 1 MiB; a cut between a
  command's first line and bash's marker line left the first line unhidden (m2.sh's G6b: 263 of 1,171 cuts leaked in
  the message and the log; the whole stream leaked in the log through `SalGitLogExcerpt`'s own cut). Now a cut text
  ends as if an echo marker followed it: `SalGitRedactCommandEchoes(text, cut)` / `SalGitRedact(text, cut)` run
  `SalGitEchoScanBack` from a line after the last (not part of the result) - every line back to the previous echo or
  the start but Git's own and empty ones is hidden, the cut last line too; a cut last line that holds `://` is hidden
  even in Git's own form (an address cut before its `@` is none for `SalGitRedactUrls`). The flag:
  `CGcResult::ErrCut` (new, set by GcRun when stderr went past 1 MiB) and `OutCut` -> `SalGitRunMessage(err, out,
  secret, errCut, outCut)` (`CGcResult::Message`) and `SalGitLogExcerpt(text, limit, cut)` (the command log, stderr and
  stdout); `SalGitLogExcerpt`'s own cut sets it too. `gcops.cpp`: a result whose `Err` the plug-in replaces by its own
  text clears `ErrCut`; one it appends "the changes are still in the stash" to redacts Git's cut text as such first,
  so the line added stays readable.
  **Met on the way, the same finding in the window (sev 5, fixed)**: the window's reader (`CSalGitLineBuffer`) passes
  at most 64 KiB of a line and drops the rest - an echo line longer than that lost its marker ("export T=S3CRET" /
  "<70,000 x>: line 2: ..." showed the secret in the window: `trunc.cpp` before `window leak=1`, after 0).
  `CSalGitOutputBuffer::Add` takes a piece of `SALGIT_WINDOW_CUT_LINE` (64 KiB) or more as a cut line: hidden unless of
  Git's own form, then the scan back as for an echo (the plug-in's stdout reader passes a longer line in such parts).
  Before: `probe/r17/h.cpp cap` 263 / 1,171 cuts leak, whole stream `log=1`; after: `h17 cut` / `h17 sweep` 0 / 1,171
  in the message and the log, as stderr and as stdout, for G6b, G6 and the generated fixture; whole stream `log=0`.
  Tests: `TestGit458R17` (19 checks) - a sweep of 320 cuts over a 40 files' fixture (message and log, stderr and
  stdout: 0 leak; without the flag at least one cut leaks - the sweep sees the finding), `SalGitLogExcerpt` of the
  400 files' stream, hand rows (a cut command line, a cut inside Git's quoted command, a cut address, Git's own lines
  kept, an uncut text unchanged), the window's 70,000-byte echo line and a long `remote: ` line kept. The rows need
  the new parameters, so they cannot compile against HEAD; "before" is the reviewer's harness and `trunc.cpp`.
  Cost (`h17 cost`, Release, linear): a 64 MiB cut text - message 31 ms, log 16 ms, the whole text's redaction 1,265 ms;
  100k plain lines / a 1 MiB line / 100k markers, cut: <= 78 ms each.
- **Left undone (the maintainer's decision; the coordinator adds them to the Inbox)**:
  - MUST 2 (sev 3, G3): `SalGitShellEchoMarker` returns no marker for a line that starts `remote: `, so a configured
    command whose last line starts so hides nothing before its marker (`err/G3.err` leaks in all four sinks). Note
    for the fix: once such a line triggers the scan back, a push with `--progress` (the plug-in's) prints
    `Delta compression using up to N threads` and `Total N (delta N), ...` before the server's `remote: ` lines -
    lines not of Git's own form today: the server hook's lines after them would be hidden by the NOTE's rule unless
    those two numeric forms become Git's own.
  - MUST 3 (sev 3, G5): `SalGitEchoPhraseEnd`'s parity counts only `'`; a `'` inside double quotes ends the phrase
    early (`err/G5.err` leaks in all four sinks). Met on the way, same family, not fixed: an exact tail does not close
    it - a command's own line may end in Git's text exactly (a here-document's `x' failed`, `fe.sh`, `err/F1.err`:
    leaks in all four sinks); a fix needs the lines after such a phrase hidden too (not only up to its end text).
  - NOTE (sev 2, G1): in a scan region a line of Git's own form after a hidden line keeps its text
    (`err/G1.err` leaks); `SalGitProgressForStatus` may take a progress-form line that a later scan hides.
- Regression (after): `probe/r16` `h.cpp` 17 files no leak; `probe/r15` files / hand rows no leak, `rv.cpp` as in
  round 16; `probe/r14` no leak; `probe/r13` `h.cpp` `total-leaks=0`, `h2.cpp` no `leak=1` row, `h3.cpp` / `p2.cpp` as
  before; `probe/r12` o / l (`leaks: log=0 message=0 window=0`) / p; `probe/r11` `h.cpp` `fails=0` (its documented
  `LEAK` unchanged), `t.cpp` `leaks=0`; `probe/r10` `m.cpp` 0 LEAK, `h.cpp` `fails=0`; `probe/r9`, round 8's and round
  5's `h.cpp` `fails=0`; fixtures `probe/r12` (`secrets-in-log=0`, the hook row as in round 16), `probe/r11`,
  `probe/r10`, `probe/r9` `secrets-in-log=0` in every row, controls readable; `probe/r5` v45 `toollistings=4
  temp-files-left=0`; `probe/r4` v33 `temp-files-left=0 control-kept=yes`, v33b `backup-kept=1 others-left=0
  file=half-done`. The matrix (saltests' `git458_matrix.inc`) unchanged and passing - it was not extended (its G1 /
  G3 / G5 dimensions belong to the findings left undone). Build (`build_r1`): BUILD SUCCEEDED; saltests 657,506
  checks, 0 failed (round 16: 657,487); encoding guard TOTAL 0; clang-format clean on `salgitparse.h`,
  `salgitcred.h`, `git458_tests.inc`, `gcprocess.cpp`, `gcprocess.h`, `gcops.cpp`, `probe/r17/h17.cpp`;
  `salgitprogress.h` as at HEAD. No new or changed string ids.

- **Probe notes (coordinator, after review rounds 15 and 16)**:
  - **Round 15:** the full GUI probe after round 15 ended 32 pass / 0 fail / 1 owed to a person (ea2cec8e).
  - **Round 16, first start:** the full probe was refused at its start (`REFUSED: tandemcommander.exe already runs`), because the installed program ran in the user's session. That program shares the registry key. The result file was restored, the probe waited until the program was closed, and then the run passed: 32 / 0 / 1 (863b8e0c).
  - **Registry hash:** it differs from the earlier runs (A8F74D88... -> 2A7D267B...). The installed program wrote its settings when it closed. Before and after the run the hash is identical.
- **The maintainer (2026-12-08, after review round 16)**: findings of severity 1, 2 or 3 are no longer fixed in this run; they go to the backlog's Inbox. Round 17 therefore fixed only review 16's MUST 1 (severity 5). Review 16's MUST 2 (3), MUST 3 (3) and NOTE (2) became Inbox items (7cf6ff4c):
  - `git-client-log-shows-a-configured-command-when-its-last-line`
  - `git-client-log-ends-a-quoted-command-early-at-a-quote-or-end`
  - `git-client-log-keeps-a-command-line-that-looks-like-a-git`
