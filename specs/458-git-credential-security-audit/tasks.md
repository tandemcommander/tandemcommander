# Tasks: Git Client sign-in and password storage after an independent security audit

**Input**: `specs/458-git-credential-security-audit/` - spec.md, plan.md, decisions.md, research.md,
data-model.md, contracts/refusal-and-channel.md, evidence/FINDINGS.md
**Tests**: required (the maintainer: every finding verified and tested): each task's test must fail
on the code at `25a60858` (or before the task's change) and pass after; the failing-before output
goes into `fix-log.md` *Findings fixed* with the id.

Group of the plan in brackets after the story label: implementation agents take one group each in
the order G1, G4, G2, G3, G5, G6 (files overlap - no parallel source work).

## Phase 1: Setup

- [X] T001 Create `src/saltests/git458_tests.inc` and register it in `src/saltests/saltests.cpp` next to `git457_tests.inc`; build `saltests` (G1)

## Phase 2: Foundational - pure rules (G1, blocks US1-US4)

- [X] T002 R3-1: keep the address's port as Git does in `SalGitParseCredUrl`; default ports equal to no port only in `SalGitCredUrlMatch` / host comparisons, in `src/common/salgitcred.h`; saltests: `HostOf(Parse("https://h:443/x"))=="h:443"`, allowed-host match for `h:443`, `UrlMatch("https://h/","https://h:443/x")`
- [X] T003 R3-2 / R3-6 / R4-2 / R4-10: percent-decode user, host and path once in `SalGitParseCredUrl` (decoded C0 / DEL -> not Ok; decode before trimming the path; fix the comment); every caller that decoded on its own (`GcSiHttpPath`) stops decoding twice, in `src/common/salgitcred.h`, `src/plugins/gitclient/gcsignin.cpp`; saltests: `User%40Corp.com` -> `User@Corp.com`, `a%0Ab` refused, `git%68ub.com` host, `repo%2F` path, prompt matching still matches raw and encoded prompts
- [X] T004 R3-3: `SalGitPromptNames` / `SalGitPromptMatch` compare scheme and host ASCII case-insensitively (user and path exact), in `src/common/salgitcred.h`; saltests E1 / E2 / E3 of `evidence/R3/harness.cpp`
- [X] T005 R3-9: `SalGitCredDecide`: a foreground store of the same secret for a refused entry clears refused (Git's-setup mode too); background stays a last-use touch, in `src/common/salgitcred.h`; saltests row R1 of `evidence/R3/harness.cpp`
- [X] T006 R4-5: `SalGitCredUrlMatch` matches a scheme-less pattern by host (Git's `match_partial_url`) and user-scoped patterns, in `src/common/salgitcred.h`; saltests `UrlMatch("example.com","https://example.com/x")==1`, user-scoped rows
- [X] T007 R4-6: new pure rule: the `useHttpPath` value from an ordered list of `credential.<pattern>.usehttppath` entries (every matching entry in order, last wins, partial hosts), in `src/common/salgitcred.h`; saltests for both orders of `evidence/R4/test2.ps1`
- [X] T008 R5-5: pure host normalisation for SSH (`[host]:port`, the port kept, case-insensitive host), in `src/common/salgitcred.h`; saltests: prompt host `[git.example]:2222` equals `ssh://git@Git.Example:2222/x.git`
- [X] T009 R5-1 / R8-3: pure rule "may reach a remote" = every run class except read; and the refusal action rule of `data-model.md` (run class x question kind -> end job / end ssh / answer no), in `src/common/salgitcred.h` (or `salgitrules.h`); saltests: `checkout` as write -> TRUE, every table row
- [X] T010 R2-2: pure rule for the portable store file name `credentials-<SID>-<16 hex of SHA-256(MachineGuid + SID)>.dat` (missing MachineGuid -> SID-only name), in `src/common/salgitcred.h` (hash input given, hashing by the caller); saltests
- [X] T011 R6-3: `SalGitCredEraseWiped` (wipes the erased secret and the moved-from slots) and a shared store size limit constant (R2-7), in `src/common/salgitcred.h`; saltests (moved-from tail empty after erase)
- [X] T012 G1 gate: `build.cmd`, saltests 0 failed; the new rows were seen failing before the header change (output in `fix-log.md`); commit `[458] G1 pure rules`

## Phase 3: User Story 1 - SSH never sends empty passwords (P1) (G4)

**Independent test**: `evidence/R5/sshsrv.py` + the plug-in's command lines: 0 empty attempts (6 / 78 before); `evidence/R8/killwrite.ps1`: no `index.lock`.

- [ ] T013 [US1] R5-1 / R8-3: every non-read run without `Exe` gets a session and the ssh handling (SshAsk or BatchMode unless the user chose the ssh command); sshCommand + askPass queries merged into one `git config` call; measure stage / commit time before / after, in `src/plugins/gitclient/gcprocess.cpp`, `gccred.cpp` (`GcCredWants`, `GcMayRunSsh`)
- [ ] T014 [US1] R5-2 / R5-3 / R8-4 / R8-2: one refusal function in `src/plugins/gitclient/gccred.cpp` used by every refusal path (cancel, abandoned, background, untrusted, no owner, window closing, unload, client gone); applies the T009 rule; for write runs ends only verified ssh ancestors of the askpass client (job membership, creation time, never the top-level Git - its pid recorded at `GcCredAttach`); `Out.Cancelled` still set
- [ ] T015 [US1] R8-4: no job -> no session and BatchMode; a failed `AssignProcessToJobObject` for a session run ends the suspended process and reports a start failure, in `src/plugins/gitclient/gcprocess.cpp`
- [ ] T016 [P] [US1] R5-6: the mergetool run gets no forced `SSH_ASKPASS` / `SSH_ASKPASS_REQUIRE`; `GIT_TERMINAL_PROMPT=0` kept; `LC_ALL=C` only if its output is parsed, in `src/plugins/gitclient/gcprocess.cpp`, `gccommands.cpp`
- [ ] T017 [P] [US1] R8-5: the clone's `core.askPass` query with `--includes` and `includeif` counted as the user's choice, in `src/plugins/gitclient/gcprocess.cpp`
- [ ] T018 [US1] R4-4: every untrusted non-read run carries `-c credential.helper=` and the answer-nothing askpass also in the foreground; inherited user askpass dropped for untrusted runs, in `src/plugins/gitclient/gcprocess.cpp`, `gccred.cpp`; test: `evidence/R4/test7.ps1` marker not run
- [ ] T019 [US1] Tests: Git fixture runs (partial clone + LFS clone over ssh against `sshsrv.py`; background fetch with `core.sshCommand`; cancelled question in a write step) with the plug-in's argument / environment builder driven through a test seam or the GUI probe; record before / after; commit `[458] G4 ...`

## Phase 4: User Story 2 - stored passwords never lost (P1) (G3)

**Independent test**: `probe/store458.cpp` (re-extracted from the fixed `gccred.cpp` like `evidence/R2/store.cpp`): S2-S6 and the adoption rows.

- [ ] T020 [US2] R2-1: `GcOwnedHere` TRUE when the store's volume lacks `FILE_PERSISTENT_ACLS`, in `src/plugins/gitclient/gccred.cpp`; test S2 / S3 with the CDFS stand-in owner
- [ ] T021 [US2] R2-3: a write deletes only left copies read successfully, in `gccred.cpp`; test S4
- [ ] T022 [US2] R2-4: access-denied lock file: busy only on `STATUS_DELETE_PENDING` when the status is known, else fail at once with the reason, in `gccred.cpp`; test S5 (< 1 s, was 10 s)
- [ ] T023 [US2] R2-2: portable store per computer with the one-time adoption (decisions Q3), in `gccred.cpp` (`GcCredStorePath`); tests: name rule (T010) + adoption rows (old file decrypts -> moved; does not -> untouched; new exists -> old untouched)
- [ ] T024 [US2] R2-7: refuse a write above the read limit, in `gccred.cpp`; test S6
- [ ] T025 [US2] R2-8: `srrLeftAtTemp` reported as done; remove `<store>~RF*.TMP` plain files older than the store read before the write, under the lock, after a finished write, in `gccred.cpp`; test: contention rows of `evidence/R2/stress.ps1` (no litter, no false failure)
- [ ] T026 [US2] R2-5: a Remember / refused mark that cannot be stored reported ("not remembered: <reason>", new string) in the run's outcome; no Remember box when the store is unreadable at question time, in `gccred.cpp`, `gcsignin.cpp`, `gitclient.rh2`, `lang/lang.rc2`
- [ ] T027 [US2] R2-6: Passwords page edits an entry in place (keeps Created / Extra; refused cleared only with a new secret), shows the path read-only, in `src/plugins/gitclient/gcsignin.cpp`
- [ ] T028 [US2] R6-3 / R6-4 / R6-5: `SalGitCredEraseWiped` at `gcsignin.cpp` erase sites; lookup keys from Protocol / Host / Path / User only (`gccred.cpp`); wipe before `Entries.clear()` on Start a New Store; test: `evidence/R6/heap.cpp` T2 / T8 rows against the fixed code
- [ ] T029 [US2] R3-7: the refused-warning lookup carries the path (`f.Path = last.Path`), in `gccred.cpp`; R3-9 call site uses T005; commit `[458] G3 ...`

## Phase 5: User Story 3 - the channel admits only its own runs (P1) (G2)

**Independent test**: `probe/chan458.cpp` from `evidence/R1/r1.cpp` using the real descriptor builder.

- [ ] T030 [US3] R1-1 / R1-2: `S:(ML;;NWNR;;;<own integrity SID>)` on every instance (`GcOwnerOnlySd` / `GcPipeInstance`); bounded wait for the client to close instead of `FlushFileBuffers` in `GcServeClient`, in `src/plugins/gitclient/gccred.cpp`; tests: Low-IL open refused, 1000 stalled clients -> 0 workers after stop
- [ ] T031 [US3] R1-3: retry a failed next instance 5 x 200 ms watching stop; `GcCredServerEnsure` restarts when the accept thread has exited (new name), in `gccred.cpp`; test: a Debug fault seam failing `GcPipeInstance(false)` once
- [ ] T032 [US3] R5-4: the server watches the client's pipe while its question is shown (overlapped 1-byte read); a disconnect withdraws the question (dialog closes) and refuses through T014's function, in `gccred.cpp`, `gcsignin.cpp`
- [ ] T033 [P] [US3] R1-4: wipe the environment block and token strings after `CreateProcessW`, in `src/plugins/gitclient/gcprocess.cpp`
- [ ] T034 [P] [US3] R7-3: `WM_DESTROY` drains queued `WM_GC_SIGNIN` / `WM_GC_OPENPATH` with `PeekMessageW(PM_REMOVE)` and frees them; correct the comment, in `src/plugins/gitclient/gcframe.cpp`; test: `evidence/R7/purge.cpp` pattern + a Debug live-request counter checked at unload
- [ ] T035 [US3] R8-8 a: the allowed-host set computed once per session behind a lock / computing flag, in `gccred.cpp`; commit `[458] G2 ...`

## Phase 6: User Story 4 - Sign In acts on what Git uses (P2) (G5)

- [ ] T036 [US4] R4-1: `fill / approve / reject` always carry the decoded path; `GcSiHttpPath` only for the plug-in's own record, in `src/plugins/gitclient/gcsignin.cpp`; test `evidence/R4/test3.ps1` case D
- [ ] T037 [US4] R4-3 / R4-8: GCM setup reads helpers with `--includes` plus URL-scoped keys, names every helper Git still asks first; `--replace-all` on the target first, unset the others after it succeeded, in `gcsignin.cpp`; test `test3.ps1` case A
- [ ] T038 [US4] R4-7: the confirmation names `git var GIT_CONFIG_GLOBAL` (else HOME / HOMEDRIVE+HOMEPATH / USERPROFILE) and the common dir's config, in `gcsignin.cpp`; test `test3.ps1` case C
- [ ] T039 [US4] R4-9: remotes read with `git remote get-url` (+ push URL), in `gcsignin.cpp`
- [ ] T040 [US4] R3-8: no Remember box / store line when `!HostIsRemote`, in `gcsignin.cpp`
- [ ] T041 [US4] R6-6: a fixed text for `!` helpers (new string); the `--get-regexp ^credential` run is Secret, in `gcsignin.cpp`, `gitclient.rh2`, `lang/lang.rc2`
- [ ] T042 [US4] R6-7: remote lists shown through `SalGitRedact`, in `gcsignin.cpp`, `gcdialogs.cpp`

## Phase 7: User Story 5 - no frozen window, no lost question (P2) (G5)

- [ ] T043 [US5] R7-1: pumped waits for every Git call of the Sign-In dialog; 30 s limit for non-interactive calls; approve / reject end on the dialog's Cancel; Passwords page reads on a worker with a 10 s limit (no pumping of TC's main thread), in `gcsignin.cpp`, `gcprocess.cpp`; probe row: window answers `WM_NULL` within 1 s with a 60 s helper
- [ ] T044 [US5] R7-2: thread-modal question (EnumThreadWindows disable / re-enable), in `gcsignin.cpp`; probe row: `IsWindowEnabled(Git window)` FALSE during a question
- [ ] T045 [US5] R7-4 / R8-1: a running clone counted in `AnyBusy()` (close waits, `ClosePending` re-checked at the clone's finish); a clone ended by a cancelled question removes the folder it created, in `gcframe.cpp`, `gcdialogs.cpp`; test `evidence/R8/clonekill.ps1` + probe rows
- [ ] T046 [P] [US5] R8-6: `GC_PW_BTN_SIGNIN` moved in the expanded window's `WM_SIZE`, in `gcprogress.cpp`; probe row
- [ ] T047 [US5] R3-4: in-memory per-tab pause of the background fetch after a background `gafRefused`, lifted per decisions Q4, in `gcframe.cpp`; commit `[458] G5 ...`

## Phase 8: User Story 6 - secrets do not linger or show (P3) (G6)

- [ ] T048 [US6] R6-1: `GcU8` / `GcW` wipe their temporary buffers; `CGcForm::Store()` / `UpdateRequired` never read a secret field's text except in `Secret()`, in `src/plugins/gitclient/gitclient.cpp`, `gcform.cpp`; test `evidence/R6/heap.cpp` T1 and `edit.cpp` against the real code
- [ ] T049 [US6] R6-2: Secret runs read stdout into a buffer reserved once; the 64 KiB read buffer wiped before `free`, in `gcprocess.cpp`
- [ ] T050 [US6] R2-9 / R1-2 / R8-7 / R2-2 documents: correct `specs/457-git-sign-in-credentials/contracts/askpass-channel.md`, `credential-store.md` in place ("> Corrected by feature 458: ..."), annotate `research.md` F2 / R11; correct the 455 S6 comment in `gcprocess.cpp`; `PRIVACY.md` (portable store per account and computer; recovery true on FAT); help pages `help/src/hh/salamand/configuration_gitclient.htm`, `plugins_gitclient.htm` where they describe the changed behaviour; commit `[458] G6 ...`

## Phase 9: Polish and verification

- [ ] T051 Translations: `.slt` refresh of module `gitclient` (stop-rules §2.13) for the new / changed strings; pins; `slt --verify`
- [ ] T052 `build.cmd full` BUILD SUCCEEDED; saltests 0 failed; `python tools/check_encoding.py --strict` TOTAL 0
- [ ] T053 GUI probe `specs/458-git-credential-security-audit/probe/probe458.ps1` on the hidden desktop (registry and store backed up / restored): rows for T013/T014 (ssh with the GUI), T026, T032, T043, T044, T045, T046, T047, T048 memory scan; negative control on the build at `25a60858`
- [ ] T054 Regression: 457 probes `signin.ps1`, `rm_askpass.ps1`, `flicker.ps1` PASS on the new build
- [ ] T055 Refute-first review rounds (SKILL.md step 7) until a round has nothing left to fix; every Git Client finding of a review fixed in the run (the maintainer's instruction)
- [ ] T056 Close: FEATURE-HISTORY entry, CHANGELOG `[Unreleased]`, closing report (names the five older Git Client items, Q7), release-checklist lines for person checks (FAT stick, FIDO key, elevated program, two computers), `BL remove`, run-log, fast-forward `main`

## Dependencies & Execution Order

- Phase 1 -> Phase 2 (G1) -> G4 (Phase 3, US1) -> G2 (Phase 5) -> G3 (Phase 4) -> G5 (Phases 6, 7)
  -> G6 (Phase 8) -> Phase 9.
- G4 creates the one refusal function (T014) on the T009 rule; G2's T032 (a question whose client
  disconnected) calls it.
- [P] tasks only within a group and only on different files.

## Implementation Strategy

MVP = G1 + G4 (US1, severity 7 lock-outs) - but the run closes only when every group is done and
reviewed (the maintainer's instruction: all findings fixed).
