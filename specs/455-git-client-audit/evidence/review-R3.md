# R3 threads / lifetime - report essentials (harness scratchpad\gcrev-thr\harness.cpp; fixtures C:\gcrev_thr\hook, fsm, mt)

F1 sev7 = R5 F1 (follow-ups run in active tab): gcops.cpp:444 GcRunJob uses f->Repo(); GcPullAfter gccommands.cpp:657-706 (Merge/Rebase, stash pop on Cancel), GcPushAfter 1010-1059 (1052 posts CM_PULL; 1054 GcForcePush->GcSimpleJob->GcRunJob), 2206-2228 forced branch delete. Fix: CGcJob carries target tab id; GcRunJob activates it (like ApplySel gcdiffwnd.cpp:741-746) or refuses.

F2 sev6 CONFIRMED: Resolve with merge tool (gccommands.cpp:~2960-2978, gccWrite) with merge.tool=vimdiff hangs forever: hidden vim (CREATE_NO_WINDOW gcprocess.cpp:360), write step not cancellable (gcprogress.cpp:94); tab busy forever, close waits, installer refused.
Fix: mergetool step cancellable (tool writes only on save); refuse known terminal tools (vimdiff*, nvimdiff*, emerge...) with existing "no merge tool" message, or --gui only when merge.guitool set.

F3 sev6 CONFIRMED: GcRun hangs after git exits while a hook's background process holds stderr pipe (post-commit 'sleep 12 &' -> procExit 125ms, stderrEOF 12125ms). gcprocess.cpp:519-523 joins after WaitForSingleObject(INFINITE); cancel thread stops at 456-467.
Fix: after git exits wait for reader threads with timeout 1-2 s, then CancelSynchronousIo / TerminateJobObject and join. Test: hook fixture, GcRun returns within ~2 s.

F4 sev4 CONFIRMED: KILL_ON_JOB_CLOSE (gcprocess.cpp:354, 535-536) kills what a successful command leaves running (detached hook work; fsmonitor daemon killed after each status -> full rescan each refresh; maybe gpg-agent). Fix: on normal completion clear limit (SetInformationJobObject LimitFlags=0) before CloseHandle(job); cancel still TerminateJobObject.

F5 sev6 PLAUSIBLE: forced unload while a write runs: gitclient.cpp:458-467; gcframe.cpp:131-134 GcWorkersStop KillAll(FALSE) never terminates; core FreeLibrary after forced Release (plugins1.cpp:2759-2767, 3253-3262) -> worker returns into unmapped code. Fix: registry of running jobs; on force TerminateJobObject all, wait, KillAll(TRUE) before returning TRUE.

F6 sev4 CONFIRMED: write-tree (gcops.cpp:22-26 GcWriteIndexTree) takes index.lock even with GIT_OPTIONAL_LOCKS=0; lock collision -> IndexAfter "" (495, 682) -> Undo skips "index unchanged since" check (947: !e.IndexAfter.empty() && ...) -> read-tree IndexBefore over later staging (fails open, rule 098). Fix: refuse Undo for index ops when IndexAfter empty (also IndexBefore empty = R2 F8); optional retry.

F7 sev4 PLAUSIBLE: git on UI thread: gccommands.cpp:599 GcAutostashAsked status, 349 for-each-ref --contains, 533, 2214, 2334 rev-list --count, 772 config --list; gcdialogs.cpp:1154, 1235, 1277. Fix: GcAsync, at least status and --contains.

F8 sev3: big diffs read whole before too-large decision (gcdiffwnd.cpp:338-348; OutLimit 256 MiB gcprocess.h:112). Fix: smaller OutLimit for diffs (32 MiB), too-large notice on OutCut.

F9 sev2: GcRunVersion (gcgit.cpp:83-97) swaps global git exe (GcSetGitExe) while workers run. Fix: carry exe in CGcRun.

F10 sev2: unattended close refused while any read worker runs (gitclient.cpp:422).

F11 sev1-2: superseded history load not cancelled (gcframe.cpp:747-776); stderr line buffer unbounded with OnOutput (gcprocess.cpp:422); gcdarkmenu.cpp:98/166 menu text cut at 399 chars mid surrogate (display); gcgit.cpp:285 gitdir file read up to 4095 bytes (long path cut).

Sound: three pipe threads, stdin closed, GIT_TERMINAL_PROMPT=0, handles, GcPostAsync registry, tab lookup by id, rule 143 counted, watcher overflow, GDI balance, _s buffers.
