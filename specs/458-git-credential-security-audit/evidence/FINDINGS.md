# Consolidated findings (feature 458) - working list

## R3 (password-to-host routing) - no wrong-host leak; 9 findings
- R3-1 (4) explicit default port :443/:80 dropped by SalGitParseCredUrl (salgitcred.h:142) -> remote's own host not allowed, Remember silently dropped, Sign-In stores host w/o port. Fix: keep port as written; normalize default port only in SalGitCredUrlMatch / compare.
- R3-2 (4) percent-encoded user (User%40Corp.com) kept encoded (salgitcred.h:123, comment :90 wrong) -> Sign-In Stored-for/Enter/Remove wrong user; Remove silently does nothing. Fix: URL-decode User (+Host), decoded C0/DEL => not Ok.
- R3-3 (3) upper-case host: ParseFields lower-cases host, SalGitPromptNames compares exactly with Git's prompt (keeps case) -> gapOther. Fix: protocol://host part case-insensitive in PromptNames.
- R3-4 (3) 403 refusals: no erase -> background fetch resends stored password every interval (lock-out). Fix: after background failure gafRefused, stop background fetches of the tab until a foreground network run / sign-in succeeds.
- R3-5 (2) redirect target 401 marks redirecting remote refused - Git's behaviour; no fix recommended (decide).
- R3-6 (2) percent-encoded host / IPv6 zone never allowed - fixed by R3-2 decode on host.
- R3-7 (2) refused warning never shown for useHttpPath entries (gccred.cpp:1093 lookup w/o f.Path = last.Path).
- R3-8 (2) Remember offered when !HostIsRemote then silently dropped (gcsignin.cpp:165-175 storage()).
- R3-9 (2) refused entry stays refused after same password succeeds (salgitcred.h:1250 SalGitCredDecide: same&&refused -> gcaReplace).
Artifacts: audit\R3\ harness.cpp, srv.py, helper.sh, askpass.sh, genv.sh, run-measure.sh, measure.log.

## R5 (askpass + SSH) - empty SSH passwords reproduced (local paramiko sshd, audit\R5\sshsrv.py)
- R5-1 (7) write runs outside GcMayRunSsh/GcCredWants list (checkout/reset/merge... -> LFS smudge, partial-clone lazy fetch) get forced channel-less askpass, no BatchMode -> ssh sends empty passwords (6/conn; LFS reset 78). Fix: BatchMode for every non-gccRead run without session unless user chose ssh command (gcprocess.cpp:434-454, 334-350, 366-370).
- R5-2 (6) user's core.sshCommand/GIT_SSH + background fetch -> background session askpass answers ok=0 (gccred.cpp:1004-1009) -> 6 empty attempts per fetch. Fix: any refused ssh question (gapSsh*/gapOther) ends the session's job before answering, like Cancel (gccred.cpp:1203-1211); optionally BatchMode for user's OpenSSH in background.
- R5-3 (3) abandoned SSH question (window destroyed, PostMessage fail, stop event, Owner NULL, RM WM_CLOSE) doesn't end the job -> covered by R5-2 fix.
- R5-4 (3) FIDO SSH_ASKPASS_PROMPT=none|confirm -> gapOther dialog with answer field outlives notifier; server never notices client disconnect. Fix: askpass handles none (notice/exit 0) / confirm (yes/no); server watches pipe for broken pipe and abandons question.
- R5-5 (2) "not a remote" warning false for ssh non-default port ([host]:port) or ssh_config alias (gccred.cpp:1111, SshHosts w/o port :955). Fix: normalize [host]:port; for gapSshPassword drop warning or ssh -G.
- R5-6 (2) mergetool run (gccommands.cpp:3239) leaks SSH_ASKPASS_REQUIRE=force/plug-in SSH_ASKPASS/GIT_TERMINAL_PROMPT=0/LC_ALL=C to the merge tool. Fix: no forced askpass for mergetool.

## R6 (secrets hygiene) - 8 findings <=3 (audit\R6\ heap.cpp, edit.cpp, texts.cpp)
- R6-1 (3) GcU8 (gitclient.cpp:183) vector buf freed unwiped; gcform.cpp:683 SecretU8=GcU8(v); Store() reads secret field on every Get/EN_CHANGE (UpdateRequired gcform.cpp:708/976) -> copy per keystroke. Fix: wipe buf in GcU8 (and GcW?); Store() reads secret only on Secret(). Breaks credential-store.md + PRIVACY claim.
- R6-2 (2) gcprocess.cpp:749 malloc(65536) freed unwiped (:784); r.Out.append no reserve for Secret runs. Fix: SecureZeroMemory before free; reserve.
- R6-3 (2) recs.erase at gcsignin.cpp:960 and :1481 leaves secret in spare slot. Fix: SalGitCredEraseWiped (like SalGitPushWiped).
- R6-4 (1) gccred.cpp:1304, :1384 key copies of record leave Extra unwiped. Fix: key from Protocol/Host/Path/User only.
- R6-5 (1) Start a New Store Entries.clear() at gcsignin.cpp:1433 without wipe.
- R6-6 (2) inline credential helper '!f(){ echo password=..}' shown verbatim by GcStorageName (gcsignin.cpp:34) in dialogs/failure texts and in the command log of config --get-regexp ^credential. Fix: fixed text for '!' helpers; placeholder log for that run's stdout.
- R6-7 (2) token-as-user name shown via SalGitUrlWithoutPassword in remote lists (gcsignin.cpp:629, gcdialogs.cpp:1273), Stored for. Fix: display via SalGitRedact.
- R6-8 (1) 'https://u:pa/ss@h/x' - note only, no change.
NEEDS PROBE: memory scan of tandemcommander.exe for typed password P after sign-in question / Passwords page / Stored for (cross-process VirtualQueryEx scan, edit.cpp Count()).

## R4 (Git config, trust, Sign-In git calls) - 10 findings <=4 (audit\R4\ test1..7.ps1, h4.cpp, mark.exe)
- R4-1 (4) Sign-In fill/approve/reject send path= only when GcSiHttpPath says useHttpPath (gcsignin.cpp:519/872/976) -> path-scoped helper [credential "https://dev.azure.com/org"] never runs; Enter stores nothing, Remove removes nothing, exit 0. Fix: always send decoded path; Git applies useHttpPath; GcSiHttpPath only for own store record.
- R4-2 (4) = R3-2 user %-decoding (R4 says: decode at dialog points of use, keep raw for prompt matching - check vs R3-2 fix which decodes in ParseCredUrl and says prompt matching OK with %40...). Resolve in design.
- R4-3 (4) Use GCM: reads only exact credential.helper w/o includes (gcsignin.cpp:1027, IDS_SI_G_EARLIER :1086) -> URL-scoped and included helpers still answer first; confirmation false. Fix: list --includes --show-origin -z --get-regexp '^credential\..*helper$', unset each in its own file; at least name remaining.
- R4-4 (3) untrusted repo write commands (switch/reset/...) -> LFS smudge -> credential fill asks user's helpers (GCM window) for host the repo's .lfsconfig names; -c credential.helper= only inside GcCredWants (gcprocess.cpp:211-226). Fix: -c credential.helper= on every untrusted run; GIT_ASKPASS = own askpass (answers nothing) for untrusted runs without session; inherited GIT_ASKPASS/SSH_ASKPASS kept in untrusted foreground (GcCredEnvironment ignores Untrusted).
- R4-5 (3) SalGitCredUrlMatch (salgitcred.h:169) needs :// - Git matches scheme-less pattern by host (match_partial_url); dialog drops user from URL (gcsignin.cpp:706). Fix: partial-host match + user in URL.
- R4-6 (3) GcSiHttpPath uses config --get-urlmatch (most specific wins) - Git credential applies all matching usehttppath in file order, last wins, partial hosts too. Fix: compute with Git's rule (pure rule + saltests).
- R4-7 (2) GCM confirmation names %USERPROFILE%\.gitconfig while Git uses HOMEDRIVE+HOMEPATH when HOME unset; linked worktree names .git\worktrees\<n>\config. Fix: git var GIT_CONFIG_GLOBAL / Git for Windows home rule; Paths.CommonDir.
- R4-8 (2) GCM setup unset-all in every file then --add; add fails -> helpers gone. Fix: --replace-all on target first, then unset others.
- R4-9 (2) dialog reads remote.*.url raw (gcsignin.cpp:620), no insteadOf / pushurl. Fix: ls-remote --get-url <name> (no network) + push URL.
- R4-10 (1) GcSiHttpPath trims then decodes (Git decodes then trims); control char in path refused with IDS_SI_E_USERCHARS (user name text). Fix: decode first; path-specific message.

## R7 (UI, threads, unload) - 4 findings (audit\R7\ purge.cpp, slowhelper.sh)
- R7-1 (4) Sign-In dialog runs GcRun on window thread, no pump, no cancel, INFINITE (approve gcsignin.cpp:888, reject :984 are gccWrite -> cancel ignored gcprocess.cpp:720, wait :788); also readRemotes 620, GcSiHttpPath 564, GcSiReadConfig 550, fill 531, credential-manager --version 1004, GCM config 1121/1129; Passwords page config --system/--global 1256 on TC main thread. Fix: GcRunPumped + cancel/time limit (30 s -> TerminateJobObject + "helper did not answer").
- R7-2 (3) question owned by progress window leaves Git window enabled -> nested modal (Options) holds the answer; reverse case Sign-In nested in question; tab switch hides owner. Fix: thread-modal question (disable all enabled top-level windows of thread except Q during Show).
- R7-3 (1) DestroyWindow purges posted WM_GC_SIGNIN -> request ref leak; also WM_GC_OPENPATH std::wstring. Fix: post under s->Lock; WM_DESTROY drains via PeekMessage PM_REMOVE + free (GcDropQueuedAsync pattern); fix comment gcframe.cpp:270.
- R7-4 (3) closing Git window during clone: AnyBusy() ignores clone -> CloneCancel kills job, cleanup completion posted to dead window dropped -> partial folder left. Fix: count running clone in AnyBusy().
- note (R7 refuted 6): abandoned SSH answer ok=0 w/o ending job - overlaps R5-2/R5-3 fix.

## R8 (run plumbing, 455 regressions) - 8 findings <=4 (audit\R8\ clonekill.ps1, killwrite.ps1, queries.ps1)
- R8-1 (4) cancelling question during Clone -> TerminateJobObject (gccred.cpp:1202-1211) but r.Cancelled not set -> gcdialogs.cpp:624 keeps half-made folder (reproduced: 25 items incl .git). Fix: remove when (res->Cancelled || res->SignIn.Cancelled) && created; IDS_PW_OUT_CLONEGONE.
- R8-2 (4) cancelled question kills a write step (one-command pull = write step w/ session; LFS smudge question cancel -> index.lock left, half checkout). Fix: terminate job only when run may be cancelled (run.Cancel != nullptr); else https answer no; ssh end only asking ssh process (askpass client's parent in job).
- R8-3 (4) = R5-1 (writes reaching remote implicitly: no session/no BatchMode; https Store mode helper missing -> switch stops part-way). Fix: pure rule "may reach a remote" true for every non-read run.
- R8-4 (3) = R5-3 (unanswered ssh question -> ok=0 w/o ending run; also session never attached when job create/assign failed -> server refuses, run had KbdInteractive=no not BatchMode gcprocess.cpp:378,646). Fix: treat as cancel; when session can't attach, BatchMode.
- R8-5 (2) clone core.askPass query lacks --includes (gcprocess.cpp:515-516) unlike sshCommand query. Fix: --includes + includeif counts.
- R8-6 (2) 457 regression: WM_SIZE of expanded progress window (gcprogress.cpp:1656) doesn't move GC_PW_BTN_SIGNIN.
- R8-7 (1) child pipe ends briefly inheritable (gcprocess.cpp:624-633) vs core CreateProcess bInherit=TRUE; fix comment (455 S6 claim overstated) - or use a lock/attribute? comment fix.
- R8-8 (2) (a) GcSessionAllowed 2N+2 git processes per first request, concurrent recompute; (b) remote add/rename/set-url/remove, lfs track/untrack/install get needless session. Fix: one config -z --get-regexp + pure insteadOf rule + computing flag; exclude subcommands.

## R1 (askpass channel) - 4 findings (audit\R1\ r1.cpp/r1.exe; R1_LABEL / R1_BOUNDED switches)
- R1-1 (4) FlushFileBuffers in GcServeClient (gccred.cpp:1429) blocks until client reads; non-reading client pins worker forever; no mandatory label -> Low-IL can open read-only and pin unbounded threads (1000 conns -> 1005 threads); stuck workers keep DLL mapped. Fix: bounded wait for client close (GcPipeIo read 1 byte, 10 s) instead of Flush; SD label S:(ML;;NWNR;;;<own IL SID>); optional worker cap.
- R1-2 (6) F2 check GetNamedPipeServerProcessId identifies the pipe's first creator, not the instance -> squatter instance (same IL; Medium vs elevated TC crosses IL) gets token, request, phase-2 password, forges answer (ssh host-key yes). Fix: label at server's own IL (no-write-up blocks lower-IL instance creation); correct F2 claim in contract/research. (Same-IL squat out of threat model; optional nonce/HMAC.)
- R1-3 (3) accept thread exits on failed next instance (gccred.cpp:1497/1475) but GcSrvThread stays -> channel dead, GcCredCanAsk TRUE, every sign-in fails until restart. Fix: retry next instance (5x200 ms watching stop); Ensure treats exited thread as no server -> restart.
- R1-4 (1) env block vector with token freed unwiped (gcprocess.cpp:569, GcEnvironment vars). Fix: wipe after CreateProcessW.

## R2 (DPAPI store) - 9 findings (audit\R2\ store.cpp + store_copy.inc, stress.ps1, fuzz.cpp 585,781 checks 0 fail)
- R2-1 (6) GcOwnedHere (gccred.cpp:319-336): on FAT/exFAT/CDFS GetNamedSecurityInfoW returns stand-in SD with owner Everyone -> FALSE -> left copies never recovered; then deleted two writes later (:575-583) -> newest/only passwords lost. PRIVACY.md:188-190 claim false. Fix: TRUE when volume lacks FILE_PERSISTENT_ACLS (DPAPI decides). Test S2/S3.
- R2-2 (4) portable store named by SID only; domain/Entra account same SID on 2 PCs, DPAPI key per machine -> stores set each other aside; Remember dropped. Fix: per-computer part credentials-<SID>-<hash MachineGuid>.dat + migration of the existing SID-only file (read if decryptable) + docs/PRIVACY.
- R2-3 (3) newer copy undecryptable by this account deleted two writes later. Fix: delete only copies that read successfully. Test S4.
- R2-4 (2) lock file access denied (another account / read-only stale lock) treated as busy -> 10 s wait + fail every call (CGcStoreLock :237-243). Fix: busy only on STATUS_DELETE_PENDING when status known. Test S5.
- R2-5 (3) store unreadable / lock busy -> Remember and refused mark silently dropped (gccred.cpp:1280-1285, :1347, :1386). Fix: report "not remembered: reason" in run result/band, or disable Remember with reason.
- R2-6 (2) Passwords page: path invisible in edit form and follows changed host; Apply rebuilds changed entry -> Created reset, Extra dropped, Refused cleared. Fix: path read-only shown; edit key fields in place, keep Created/Extra/Refused unless new secret typed.
- R2-7 (1) write >16 MiB succeeds, read refuses (:450). Fix: refuse write above limit.
- R2-8 (1) ReplaceFileW leaves credentials.dat~RF<hex>.TMP under contention; failure reported for an update that later landed via recovery.
- R2-9 (1) contracts/credential-store.md mismatches code (entropy UTF-16LE vs UTF-8, description, lock design). Fix contract text.
