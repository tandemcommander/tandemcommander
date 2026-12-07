# Tasks: Git Client - clear sign-in errors, credential storage and a password prompt

**Input**: `specs/457-git-sign-in-credentials/` (spec, plan, research, data-model, contracts, quickstart)
**Tests**: the spec asks for unit rules (FR-005) and probes (every user story's *Independent Test*):
saltests and probe rows are included.

## Phase 1: Setup

- [X] T001 Create the askpass project `src/plugins/gitclient/vcxproj/tcgitaskpass.vcxproj` (+ `.filters`): Application, `wWinMain`, `/MT`, x64 + Win32, Debug + Release, OutDir = `$(OPENSAL_BUILD_DIR)tandemcommander\$(Configuration)_$(ShortPlatform)$(TcOutSuffix)\plugins\gitclient\`, IntDir `...\Intermediate\tcgitaskpass\`, Release post-build signing as `plugin_release.props`; source `src/plugins/gitclient/askpass/tcgitaskpass.cpp` (stub) with a version resource
- [X] T002 Add the project to `src/vcxproj/salamand.sln` (all four configurations) and make `gitclient.vcxproj` depend on it; check `tools/check_outdir_suffix.py` and `gen_plugins_filter.ps1` keep it under `gitclient=on`
- [X] T003 `build.cmd`: after MSBuild, when `gitclient=on`, fail if `plugins\gitclient\tcgitaskpass.exe` is missing
- [X] T004 [P] Create `src/common/salgitcred.h` (header-only, UTF-8 BOM, SPDX) and `src/saltests/git457_tests.inc`, included from `src/saltests/saltests.cpp` after `git455_tests.inc`

## Phase 2: Foundational (pure rules, run flags, the channel, the store)

- [X] T005 [P] `salgitcred.h`: `SalGitIsInternalLine` / `SalGitDropInternalLines` (lines naming `tcgitaskpass` or `TandemGitClient-no-ssh-prompts`), saltests
- [X] T006 [P] `salgitcred.h`: `SalGitAuthFailure` classifier with URL / host extraction (research R14), saltests over Git 2.41-2.51, GCM and OpenSSH message forms
- [X] T007 [P] `salgitcred.h`: `SalGitParsePrompt` (username, password, SSH passphrase, SSH password, host key, other), saltests
- [X] T008 [P] `salgitcred.h`: helper records parser (`--show-scope --show-origin -z`), `SalGitCredUrlMatch` (Git's urlmatch), `SalGitCredHelpersFor` (order, reset), `SalGitCredHelperKind`, saltests
- [X] T009 [P] `salgitcred.h`: `SalGitCredHelperValue` (the `!'path' credential` value, `'` escaping, forward slashes), saltests
- [X] T010 [P] `salgitcred.h`: store plaintext format (serialize / parse, %-escaping, validation), credential key=value request parse / build, channel framing helpers, saltests
- [X] T011 `gcprocess.h/.cpp`: `CGcRun::Secret` (no log of stdin/out/err, no `OnOutput`, wipe), `CGcRun::SignIn` (a session owner), the log line `(output hidden: credentials)`; `SalGitDropInternalLines` in `CGcResult::Message`, `CGcLogEntry` and every log write
- [X] T012 `gccred.h/.cpp`: `CGcSecret` (wiped string); the pipe server (name, DACL current user only, FIRST_PIPE_INSTANCE, REJECT_REMOTE_CLIENTS, framing, 64 KiB cap, read timeout), sessions (token via `SalGenRandom`, job duplicate, background flag, owner), admission (constant-time token, `IsProcessInJob`, client SID), start / stop on plug-in load / unload
- [X] T013 `gccred.cpp`: `CGcCredStore` (file path from `SALUSERDATA_LOCAL`, DPAPI with entropy, header, read states, safe replace through `SalCreateTempNextToW` + `SalReplaceWithTempW`, SRW lock + named mutex with the instance scope suffix, re-read before write, last-use coalescing, Start a new store), get / store / erase rules of research R8 (pending remember, refused mark)
- [X] T014 `gcprocess.cpp` `GcEnvironment` / `GcFullArgs` / `GcRun`: askpass reachable → `GIT_ASKPASS` / `SSH_ASKPASS` / `SSH_ASKPASS_REQUIRE` / `TC_GITCLIENT_ASKPASS` (user's own askpass keeps priority, `core.askPass` query); helper `-c` options per mode; BatchMode only in the background or when unreachable; remove `TandemGitClient-no-ssh-prompts.exe`; register / unregister the session around the process
- [X] T015 `askpass/tcgitaskpass.cpp`: askpass mode and credential-helper mode per `contracts/askpass-channel.md` (env parse, `SECURITY_IDENTIFICATION`, framing, 64 KiB, exit codes, wipe buffers); no file access

## Phase 3: US1 - a sign-in failure says what happened (P1)

**Independent test**: quickstart Q2 (background, 401 fixture): no internal line anywhere; the message names host and storage.

- [X] T016 [US1] `gcops.cpp`: replace `GcIsAuthError` / `IDS_E_AUTH` with `SalGitAuthFailure` + the helper list (R5) + the texts of `contracts/ui.md`; cancelled from the session; pass the remote URL to `FinishRun`
- [X] T017 [US1] `gcprogress.cpp`: drop internal lines from `CGcOpRun::Output`, the output pane and Copy; a **Sign in...** button (`GC_PW_BTN_SIGNIN`) on the HTTPS kinds that opens the Sign-in dialog for the remote
- [X] T018 [US1] `lang/lang.rc2` + `lang/lang.rh`: the failure texts and storage names (free slots in existing bundles)
- [X] T019 [US1] Probe row Q2 in `specs/457-git-sign-in-credentials/probe/signin.ps1` (registry backup / restore, fixture server, cleared askpass variables, scan of note / output / Copy / command log)

## Phase 4: US2 - the failure window does not flicker (P1)

**Independent test**: quickstart Q1.

- [X] T020 [US2] `gcprogress.cpp`: `WS_CLIPCHILDREN`; invalidate only the heading icon rectangle when the icon / state changes; `Layout` invalidates only when something moved
- [X] T021 [US2] Probe row Q1 (`flicker.ps1` made repository-relative, askpass variables cleared, markers survive 5 s, a running pull still updates)

## Phase 5: US3 - the user sees where Git keeps passwords (P1)

**Independent test**: quickstart Q7.

- [X] T022 [US3] `gcsignin.cpp`: read the helper records for a repository and for the global level (one `git config` run), the "is stored" check for local helpers (R6, `Secret` run), the details text; an untrusted repository's local helper is shown as not used
- [X] T023 [US3] `gcsignin.cpp`: the Sign-in dialog (remotes list, details, buttons); `gcdialogs.cpp` Repository Settings **Sign-in...** button; `gccommands.cpp` / `gccmds.h` the repository menu item
- [X] T024 [US3] Probe row Q7 (manager, wincred, store, none, store mode)

## Phase 6: US4 - enter, replace, update, remove (P1)

**Independent test**: quickstart Q8.

- [X] T025 [US4] `gcsignin.cpp`: Enter / Replace (`git credential approve`, stdin, `Secret`), Remove (`git credential reject` after a question), no helper → the Git Client's store offer
- [X] T026 [US4] `gcsignin.cpp`: Use Git Credential Manager (detection, global / repository choice, untrusted disabled, the confirmation naming the file and lines, `git config --replace-all`)
- [X] T027 [US4] Probe row Q8 (`store --file` fixture: Enter writes it, Remove empties it)

## Phase 7: US5 - Git asks through the Git Client's window (P1)

**Independent test**: quickstart Q3, Q4, Q9.

- [X] T028 [US5] `gcform.h/.cpp`: secret fields (masked through `EM_SETPASSWORDCHAR`, value read into a wiped buffer, never kept in `Value`), page-scoped buttons
- [X] T029 [US5] `gcsignin.cpp` + `gcframe.cpp`: the askpass request queue per frame (`WM_APP` message), the password / user / SSH passphrase / host-key dialogs of `contracts/ui.md`, owner = the progress window or the frame, close on cancel / window close / unload
- [X] T030 [US5] Probe rows Q3 (answer the dialog by window messages, the pull succeeds), Q4 (Cancel), Q9 (a foreign client: wrong token, outside the job → `ok=0`, 0 dialogs), background → 0 dialogs

## Phase 8: US6 - the Git Client's own store (P2)

**Independent test**: quickstart Q5, Q6, Q10.

- [X] T031 [US6] `gcconfig.h/.cpp`: `CredentialMode` (load / save, default 0)
- [X] T032 [US6] `gcdialogs.cpp` + `gcsignin.cpp`: the Options **Passwords** page (mode radios, global helpers, file and protection text, the entries list with Add / Edit / Delete / Delete all held until OK, unreadable file + Start a new store)
- [X] T033 [US6] Probe rows Q5 (remember: file exists, 0 secret hits UTF-8 / UTF-16, the next pull does not ask), Q6 (refused → marked, the warning line, replaced), Q10 (damaged file kept, reported, set aside on request)

## Phase 9: Polish and cross-cutting

- [ ] T034 `PRIVACY.md` *Git Client*: the store (where, DPAPI, portable), the local channel (no network), the dialog, the Use Git Credential Manager write - citing reachable code (FR-027)
- [ ] T035 [P] `help/src/hh/salamand/plugins_gitclient.htm` and `configuration_gitclient.htm`: the Sign-in dialog, the Passwords page, the failure texts
- [ ] T036 Translations: the two-stage `.slt` refresh of the `gitclient` module (stop-rules 2.13), pins for register and terms, `slt --verify`
- [ ] T037 Checks: `python tools/check_encoding.py --strict`, `build.cmd full` (Debug), `saltests`, `build.cmd full release` (the askpass in the Release tree, signed by the post-build step where a certificate is configured), `build.cmd full release portable` (the portable folder and its ZIP listing contain `plugins/gitclient/tcgitaskpass.exe`)
- [ ] T038 Security review rounds (dedicated agents: design, implementation, a final round) and independent reviews with distinct briefs (correctness / data safety, UX / texts, build / packaging / portable), the run's refute-first review; findings into `fix-log.md`
- [ ] T039 `fix-log.md` complete; NOT DRIVEN rows (SSH, a real keyboard, the pointer over the window, signed installer and portable ZIP contents) recorded as person checks

## Dependencies

- Phase 1 → Phase 2 → the user stories.
- US1 and US2 are independent of each other. US3 → US4.
- US5 needs T012-T015 and T028. US6 needs US5's dialog (remember) and T013.
- The Sign in button of T017 needs T023.

## Parallel

- T005-T010 (one header, separate functions) can be written in any order.
- T018 and T035 can run beside the code.
- T020 is independent of everything but the probe.

## Implementation strategy

1. The foundation first: the pure rules plus saltests, the run flags, the environment, the
   channel, the store.
2. Then US2 (small), US1, US5 (the main point for a user without a manager), US3, US4 and US6.
3. Every story ends with its probe row.
