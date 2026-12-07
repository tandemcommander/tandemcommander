# R6 host integration / config / compat - report essentials

F1 sev6 CONFIRMED code: no SetWindowClosesUnattended anywhere in gitclient (frame gcframe.cpp:415, diff window gcdiffwnd.cpp:243). DecideCloseApp (mainwnd3.cpp:1132) counts windows without SALCLOSEAPP_WINDOW_PROP as foreign (salcloseapp.cpp:30) -> scadForeignWindow -> installer update and silent auto-install (421/422) refused while ANY Git window open. Breaks FR-016 of 449; research D22/task T043 marked done but missing.
Fix: SetWindowClosesUnattended(frame, TRUE) when idle; FALSE while NoteOps counts a foreground op or clone, background fetch, unsaved commit draft; same for diff windows. Test: update_close_probe of 118 with Git window: idle agree, write decline, fresh draft decline.

F2 sev5 CONFIRMED: panel refresh posted for git's TopLevel (resolved UNC for mapped drives //localhost/C$/..., real path for SUBST and junction). gcops.cpp:733, 1190, gcdialogs.cpp:626 GcPostMainRequest(gmrPanelRefresh, TopLevel); gitclient.cpp:264; fileswn7.cpp:2645-2675 AcceptChangeOnPathNotification prefix match fails -> network-drive panel (no auto refresh) stale after checkout/pull/discard; Show in Panel jumps to UNC/real path.
Fix: keep the folder the tab was opened from; panel-side top = folder minus rev-parse --show-prefix; notify both spellings; Show in Panel prefers panel spelling. Pure rule + saltests.

F3 sev4 CONFIRMED: dubious ownership opened from inside .git (or .git/worktrees/x): GcOwnershipDialog (gcdialogs.cpp:108-139), gcframe.cpp:534-545 trusts top, then reopens res->Folder (.git) which git checks by gitdir path -> dialog loops, each Trust runs git config --global --add safe.directory <top> again (duplicates in ~/.gitconfig). "This time only" ends in error box.
Fix: after either answer open top (OpenPath(top), GcOpenWithSafeDir(top,value)); skip --add if --get-all already has the value. Test with GIT_TEST_ASSUME_DIFFERENT_OWNER=1.

F4 sev4: background fetch (gcframe.cpp:2096-2103, git fetch --all --prune, ref-writing) not counted as op; WM_GC_CLOSEALL (gcframe.cpp:2296-2305) cancels t->Cancel -> TerminateJobObject (gcprocess.cpp:470-476) -> stale refs/*.lock, packed-refs.lock -> next fetch fails. gitclient.cpp:424 attended path counts only GcFrameOpsRunning.
Fix: do not cancel background gccNetwork run in CLOSEALL; let GcWorkersStop wait (10 s) or count it.

F5 sev3: temp copies View/Compare collide: gccommands.cpp:85-110 GcExtractTemp (tags <oid10>, ours, theirs), gcdiffwnd.cpp:767-794 GcDiffExtract (HEAD-a, index-b, <oid10>-a); path %TEMP%\TandemGitClient\<tag>\<leaf> - docs/README.md vs src/README.md, two repos, HEAD-vs-index at different times overwrite each other; open viewer re-read shows other content.
Fix: unique folder per request <tag>-<counter>\<leaf>; pure naming rule + saltests.

F6 sev3 CONFIRMED: gcframe.cpp:509 _wcsicmp(p2.TopLevel, focused) fails for SUBST/junction/mapped -> FR-008 focused-folder fallback shows New Tab page. Fix: GcIdentityOf(focused)==p2.Identity, fallback SalPathEqualOrdinalCI.

F7 sev3: gcconfig.cpp:29-34 GcSameRepo identity-only when both set; re-clone at same path -> duplicate recent entry; path fallback _wcsicmp (rule 092 wants SalPathEqualOrdinalCI); load no dedupe (270-286). Fix: GcRepoTouch drops entries with same Path by SalPathEqualOrdinalCI; dedupe on load.

F8 sev3: ownership dialog runs GcDiscover (2x) and git config --global --add synchronously on UI thread (gcdialogs.cpp:108-118, :130) from GcAsync completion gcframe.cpp:539. Fix: discover in OpenPath worker, pass top to completion.

F9 sev2 hardening: GcRunVersion (gcgit.cpp:83-97) runs git lfs version with run.Dir empty (process cwd; gcprocess.cpp:361 NULL) -> repo-local alias.lfs=!cmd could run if git-lfs missing and cwd is a repo (race). Fix: run.Dir = git.exe folder + GIT_CEILING_DIRECTORIES.

Sound: interface 111 queue copies; ABI; Release refuses in modal loop; config via plug-in registry interface, caps; discovery for bare/.git/worktrees/submodules/SHA-256/unicode/UNC; version parse; long paths refused with git message; partial clone no lazy fetch.
