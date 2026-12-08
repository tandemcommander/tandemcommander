# Fix log - 457-git-sign-in-credentials

Backlog item `git-client-sign-in-errors-and-credentials` (Git Client: clear sign-in errors,
credential storage and a password prompt). Run of `/tandem-backlog-implement`, started
2026-12-07 at `a914b791` (main). The maintainer is away from the keyboard from the start of the
run; open questions are analysed by an independent agent and its recommended answer is used (the
maintainer's instruction of 2026-12-07).

## Measurements before (at a914b791, Release x64 0.5.0)

Probe `probe/flicker.ps1` (+ `auth401.py`, `wev.ps1`), run on the hidden desktop through
`tools/run_on_hidden_desktop.ps1`; result `probe/result_before_flicker.txt`.

- Fixture: a repository with `origin = http://probeuser@127.0.0.1:18451/x.git`; `auth401.py`
  answers every request with 401 after 3 s; no credential helper; `GIT_CONFIG_NOSYSTEM=1`.
- Plain `git fetch` (no askpass): `fatal: could not read Password for
  'http://probeuser@127.0.0.1:18451': terminal prompts disabled`.
- Pull in the Git Client: the progress window's failure view - heading `Pull failed.`, note
  `could not read Password for 'http://***@127.0.0.1:18451': terminal prompts disabled`, the output
  pane open with the command line and the `fatal:` line.
- The `cannot spawn ...TandemGitClient-no-ssh-prompts.exe` line of the maintainer's screen did not
  appear: this session's environment carries `SSH_ASKPASS=C:/Program Files/Git/mingw64/bin/git-askpass.exe`
  (set by Git for Windows' shell; measured with `$env:SSH_ASKPASS`), the probe inherits it and
  `GcEnvironment` passes a user's `SSH_ASKPASS` through for foreground runs, so Git ran
  `git-askpass.exe` instead of the plug-in's missing program. A Tandem Commander started from the
  Start menu has no `SSH_ASKPASS`: Git reaches the missing program and prints the line. The probes
  of this feature clear `SSH_ASKPASS` / `GIT_ASKPASS` to reproduce the maintainer's case.
- Flicker: style of the progress window `0x94CC0044` (no `WS_CLIPCHILDREN`). Pixel markers painted
  from outside into its controls were repainted after 789 ms (output edit), 996 ms (note),
  1002 ms (heading), 980 ms (Close button); a child of the Git window kept its marker for 3.5 s
  (negative control). The output edit repainted 10 times in 10 s (at 484, 1478, ... 9475 ms).
  WinEvents (`SetWinEventHook`, the whole process) over 3 s: 0 - nothing changed, only repaints.
  The hover case (100 ms timer) is not drivable: the hidden desktop has no pointer.
- Cause of the flicker by reading: `CGcProgressWnd::Update` (`gcprogress.cpp`) ends with
  `InvalidateRect(Hwnd, NULL, FALSE); // the heading's icon` on every call; `CGcFrame::TickRuns`
  calls `Update` from the 1 s / 100 ms timer as long as an unacknowledged failure is shown.

## Maintainer instruction during the run (2026-12-07)

"Every defect met during the implementation is fixed in this run, whatever its severity - 6, 7 and
higher too; nothing is left to the backlog for later." This replaces stop-rules rule 11's split for
this run: findings of any severity (measure, review, security rounds) are fixed here, with a test,
and recorded under *Findings fixed on the way*; no Inbox item is added for a finding. (Person checks
the hidden desktop cannot drive stay lines of the release checklist - they are not defects.)

## Decisions of the run

(see spec.md *Clarifications*: five clarify questions were answered by an independent analysis
agent, as the maintainer instructed on 2026-12-07; each answer is marked there)

## Measurements for the design (at 887d93eb, Git 2.51.1.windows.1, OpenSSH 10.2p1)

Recorder scripts in the session scratchpad (`m457/measure.sh`, `measure2.sh`) against
`probe/gitsrv.py` (Basic authentication in front of `git http-backend`):

- `GIT_ASKPASS` is run without a shell with one argument, the prompt (`Username for '<url>': `,
  `Password for '<scheme>://<user>@<host>': `). An exit code other than 0 with no output gives
  `could not read Username ... terminal prompts disabled`. A missing program gives
  `error: cannot spawn <path>: No such file or directory`.
- `credential.helper='C:/.../h.sh' x` (quoted) is not taken as a path (`git: 'credential-'C:/...'
  is not a git command`). `credential.helper=!'C:/.../with space/h.sh' credential` works: the
  arguments are `credential get|store|erase`.
- `erase` after a refusal carries the refused password and `wwwauth[]`.
- `git credential approve` from stdin sends `store` to the helper.
- `git config --show-scope --show-origin -z --get-regexp ^credential\.` gives
  `scope NUL origin NUL key LF value NUL`.

## Analyze (speckit-analyze)

- Pass 1: 0 CRITICAL, 1 HIGH, 1 MEDIUM, 4 LOW.
  - The HIGH (U1) was an undecided admission fallback; it is now fail closed (plan *Risks*).
  - C1, U2, A1 and I1 are fixed in tasks, plan and spec.
- Pass 2: 0 CRITICAL, 0 HIGH.
- Accepted: I2. FR-001 names "a bug report", but the Git Client has none of its own and the core's
  bug report carries no Git output, so no task covers it.

## Security review

- Round 1 (design, before code; a dedicated security agent attacked the spec, plan, research and
  contracts as another local process, another user, a malicious repository, a malicious server,
  a stolen file, the portable edition, and dumps / logs):
  - 14 findings: F1 (7), F2 (6), F3 (6), F4-F6 (5), F7-F8 (4), F9 (4), F10-F12 (3), F13-F14 (2).
  - All are taken into the design (research R15, spec FR-015 / FR-015a, contracts updated) and
    implemented in this feature, per the maintainer's instruction.
  - Correctly designed per the reviewer: the token and its registration before resume, the
    window-owned background flag, the pipe flags and DACL, an identification-only client, stdin-only
    secrets, `'\''` escaping, the store-mode reset, remember only on the same run's store, refused
    instead of deleted, DPAPI user scope, never overwriting an unreadable file, GCM never probed.

- Round 2 (the implementation at e2027140, a dedicated agent attacking the code; several findings
  verified by running header functions in a scratch harness and Git 2.51.1 in throwaway
  repositories). 9 findings and one note; all fixed in this run (the maintainer's instruction of
  2026-12-07 - nothing to the backlog):
  - S2-1 (6) a remote URL with a line break (`https://github.com\nhost=evil.example/x.git`) made the
    Sign-In dialog send two `host=` lines: the typed password landed under the other host, and a
    record with a line break made the store unreadable. Now `SalGitParseCredUrl` refuses any C0 /
    DEL character, `SalGitCredFieldsOk` is checked before every `credential fill / approve /
    reject` the dialog sends, and the store write refuses a record that fails `SalGitCredRecordOk`
    (`IDS_CS_ERR_BADENTRY`). saltests.
  - S2-2 (4) a repository's own `credential.protectProtocol=false` re-opened CVE-2024-52006 for the
    user's helpers. Now every network run gets `-c credential.protectProtocol=true -c
    credential.sanitizePrompt=true` (read last), an untrusted run gets `-c credential.helper=`, and
    a repository's `credential.*` key other than `helper` / `username` / `useHttpPath` is a trust
    finding (`SalGitIsTransportKey`). saltests.
  - S2-3 (4) the askpass question took the server from the prompt when no `get` matched, or from a
    stale `LastGet`. Now a user name / password prompt is structured only when a `get` of the same
    run with the same protocol and host exists (a list of the last 32, newest first); otherwise it
    is shown as the server's own question with no Remember.
  - S2-4 (2) `127.attacker.example` counted as this computer: only a numeric `127.d.d.d`,
    `localhost` and `[::1]` do now. saltests.
  - S2-5 (2) the own helper was recognised by the substring `tcgitaskpass`: now only its exact
    value (`GcOwnHelperValue()`). saltests.
  - S2-6 (2) secrets in freed heap: `SalGitCredParse` / `SalGitCredParseFields` scan in place and
    wipe their copies; the store text, the channel messages, the helper's answer and
    `tcgitaskpass`' buffers are built in one reserved buffer each; `ReadStdin` reserves 64 KiB.
  - S2-7 (2) store hygiene: the temporary file is created with the owner-only descriptor (no
    window before its access list; a descriptor that cannot be built fails the write); the
    `Local\` mutex became a lock file next to the store (`<store>.lock`, no sharing, delete on
    close, 10 s of retries) - two sessions of the same user exclude each other too. A portable
    folder another account can modify still lets that account delete or replace the file (the
    folder's permissions are the user's; recorded, not changed).
  - S2-8 (1) `credential-manager --version` ran with `-C <repository>` (an alias could answer): now
    a plain run in the system folder.
  - S2-9 (1) server lifecycle: the first pipe instance is made synchronously in
    `GcCredServerEnsure`; the accept and worker threads hold a module reference and end with
    `FreeLibraryAndExitThread` (no code runs in an unloaded DLL).
  - Note: a server's `wwwauth[]` value with a tab refused the whole request: an unknown key's value
    is skipped whatever it holds (its key must still be clean). saltests.

## Implementation (commits fd704f78 .. 2481e11f)

- `fd704f78`: the channel in every foreground Git run (`GcEnvironment`, `GcFullArgs`, `GcRunRaw`
  with a session per run, `Secret` runs for `git credential`), the sign-in questions in the Git
  window (`WM_GC_SIGNIN`, a thread-local queue, deferred while a modal loop runs - rule 143 -
  with the timer `GC_TIMER_SIGNIN` = 13; 12 was already `GC_TIMER_PROGRESS`), the Sign-In dialog,
  the Options *Passwords* page, `CredentialMode`.
- `5475f895`: the failure texts (`GcSignInFailure`: `SalGitAuthFailure` + the helpers Git used),
  internal lines dropped from `CGcOpRun::Output`, the progress window's *Sign In...* button, the
  flicker fix (`WS_CLIPCHILDREN`; `Update` repaints the heading icon only when it changes;
  `Layout` repaints only when a control moved, appeared or went).
- `2204fe43`: the sign-in sentence is the failure view's headline (before, the headline came from
  Git's first `fatal:` line and the sentence was only in the details).

## Measurements after (Debug x64, the branch at dac68624 / 531bb718)

- `probe/flicker.ps1` (Q1), result `probe/result_after_flicker.txt`: progress window style
  `0x96CC0044` (`WS_CLIPCHILDREN` set; before `0x94CC0044`). Markers painted into the output edit,
  the note, the heading and the Close button were **not** repainted in 3.5 s (before: 789 - 1002 ms);
  the output edit repainted **0** times in 10 s (before: 10). A running pull still shows its time
  (`0:01 elapsed` then `0:02 elapsed`; a marker in that text repainted within 1.2 s). The failure
  note is now `The sign-in was cancelled.` (the probe cancels the new question), the output has no
  internal-program line. The hover case (100 ms timer) stays NOT DRIVEN (no pointer on the hidden
  desktop).
- `probe/signin.ps1` (Q2 - Q10), result `probe/result_after_signin.txt`: **16 of 16 rows PASS**.
  `gitsrv.py` with a random password per run (never printed); the user's `credentials.dat` moved
  aside and restored (it did not exist); registry restored byte-identical.
  - Q2 background fetch (no helper): the server denied 2 requests, no dialog, the command log
    (26 entries, every entry's output read) has 0 internal-program lines.
  - Q4 cancel: the note `The sign-in was cancelled.` 364 ms after Cancel.
  - Q3 the question names `probeuser` and `127.0.0.1:18457`; the answered pull succeeds
    (server: denied +2, ok +3).
  - Q5 remember: the store holds one record (`refused=0`, the typed password), the test password is
    not readable in the file (UTF-8 / UTF-16 scan); the next pull does not ask.
  - Q9 a foreign client (`tcgitaskpass.exe` started by the probe, outside the run's job, a wrong
    token): askpass mode exit 1 with no output, helper `get` returns nothing (no password), no
    window opens.
  - Q6 the server's password changed: the stored password is tried first (no question), the
    failure says the server refused the password from the Git Client's store and offers
    *Sign In...*, the record is marked `refused=1` (kept), the next question shows the warning
    line, the new password replaces it (`refused=0`).
  - Q7 the Sign-In dialog describes 5 of 5 configurations (none, global wincred, local
    `store --file`, global manager, the store mode); a pull in the store mode ignores the global
    wincred and uses the store.
  - Q8 *Enter Password* through Git's `store --file` helper writes the entry; *Remove Password*
    asks and empties the file.
  - LOG: 300 entries (the log's cap) with their outputs: no internal-program line, no test secret.
  - Q10 a damaged store: the page reports it, the file is unchanged while the page is open,
    *Start a New Store* asks and renames it (`.unreadable-<time>`, same bytes).
- `saltests`: 647,691 checks, 0 failed.

After the review fixes (Debug x64): `probe/signin.ps1` **17 of 17 rows PASS** (Q11 new, Q10 with
its control, Q2 with the band shot; registry restored byte-identical, no program left open);
`probe/flicker.ps1` unchanged (0 repaints at rest, the elapsed time still repaints, the program
ends); `probe/rm_askpass.ps1` PASS; `saltests` 647,730 checks, 0 failed; `check_encoding.py
--strict` TOTAL 0.

After the round-2 review fixes (Debug x64, 2026-12-08): `probe/signin.ps1` **19 of 19 rows PASS**
(new rows `LAYOUT`: the Passwords page shown through its tab, buttons 110 - 113 inside the window
and overlapping nothing, *Start a New Store* (114) present only for an unreadable store; Q7 reads
the new helper line and the storage name in "Stored for"; Q8's entry form shows the *Store* button;
the band shot `q2_band.png` shows "... no password is stored. Choose Sign In... to enter it, or
fetch once from the toolbar." with *Sign In...*); registry restored byte-identical, no store
left. `probe/flicker.ps1` unchanged (0 repaints at rest, the elapsed time repaints, the program
ends). `probe/rm_askpass.ps1` PASS. `saltests` 647,751 checks, 0 failed. `check_encoding.py
--strict` TOTAL 0. Access keys (`acc457.py`, the sign-in question, the Sign In dialog, the
Passwords page, the GCM choice, the entry form, the progress window, the Pull dialog, Repository
Settings): 0 duplicates in all 9 languages (before: 22, 3 of them in English).
- Probe incident: the first rerun hung because `-Exe` was not passed (PowerShell waited for the
  mandatory parameter on the hidden desktop); the guard killed it after 900 s without output. It
  had not started: no registry backup, no change, nothing to restore.

## Findings fixed on the way

- M1 (measure, severity 4): the failure view's headline was Git's first `fatal:` line
  (`could not read Password ... terminal prompts disabled`) even after the plug-in had worked out
  the reason; the sentence of `GcSignInFailure` is now the headline (`gcprogress.cpp`,
  `CGcOpRun::SignInText`). Probe Q4 / Q6 read it.
- M2 (measure, severity 5): the Sign-In dialog treated every `http` remote as unencrypted while the
  sign-in question uses `SalGitCredPlainHttp` (loopback http is not "unencrypted"); *Enter Password*
  was enabled for a loopback http remote and then dropped the typed password without a word. Both
  now use `SalGitCredPlainHttp`; the button is disabled where the Git Client keeps nothing.
- M3 (measure, severity 3): SSH failures named no host; `SalGitAuthFailure` now takes the host from
  `user@host: Permission denied (`, `Host key for X has changed` and `host key is known for X and`
  (saltests `git457_tests.inc`).
- Probe fixes (no product change): the Remember box's control id moves with the warning lines
  (the probe finds it by its text); `Read-CommandLog` returned the list as one element (the probe
  reads every entry and its output).

## Review

Three independent reviews of the branch at 2481e11f / e2027140 (correctness and data safety;
build, packaging and portable; security round 2 - above). Every finding is fixed in this run,
whatever its severity (the maintainer's instruction of 2026-12-07).

Correctness and data safety (3 MUST, 5 SHOULD, 9 NOTE; its negative control: one weakened rule in
a copy of `salgitcred.h` failed exactly one check):

- #1 MUST (5) cancelling an SSH password question sent an empty password and asked again up to 3
  times (lock-out risk; 455's protection undone); without a session ssh sent 3 empty passwords
  silently. Now `GIT_SSH_COMMAND` is chosen once the run's session exists (`CGcRun::SshAsk`,
  `GcEnvironment`: with a session `KbdInteractiveAuthentication=no`, without one `BatchMode=yes`,
  `GcCredCanAsk()` also needs the server), and a user's Cancel terminates the run's job before the
  answer goes back. NOT DRIVEN (no SSH server here): a person check.
- #2 MUST (6) *Remove Password* through Git's helpers sent `reject` without a user name: `store` and
  `wincred` erase every user of the host, in helpers the confirmation never named. Now the dialog
  asks for the user name when none is known (`IDS_SI_REMOVE_WHO`, required) and names every helper
  in the confirmation; a reject without a user is never sent.
- #3 MUST (5) the Passwords page dropped an entry's path (`credential.useHttpPath`, e.g. Azure
  DevOps): Delete reported OK and the entry stayed, Edit added a duplicate. The page keeps
  `Path` / `OPath`, shows `/path`, looks entries up with it. Probe row Q11.
- #4 SHOULD (4) sign-in failure detection matched file names, hook text and a 403 "Permission ...
  denied to"; the sign-in sentence replaced the more precise push headlines. Now only runs that may
  reach a remote are classified (`CGcResult::Remote`), indented lines (file lists) are skipped,
  "bad / invalid credentials" no longer count, a 403 counts only without "permission to ... denied
  to", and `sgfPushStale` / `sgfPushBehind` / `sgfRemoteRefused` keep their headlines. saltests.
- #5 SHOULD (3) every line naming `tcgitaskpass` was dropped (a conflict list missed the file in
  this repository): only Git's and ssh's messages about the program are dropped now. saltests.
- #6 SHOULD (4) *Start a New Store* could set aside a healthy store (a lock timeout or sharing
  violation also read as unreadable): under the lock it reads again, does nothing when the file is
  readable and refuses when the failure is not damage (`GcStoreReadLocked` reports damage).
- #7 SHOULD (3) with `WS_CLIPCHILDREN` a control moved by `Layout` kept stale pixels:
  `RedrawWindow(RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN)` when something moved. Flicker probe
  unchanged (0 repaints at rest).
- #8 SHOULD (3) a clone's session read the repository around the target folder: a clone's session
  has no folder, its `git` runs in the system folder.
- #9 NOTE (2) unknown keys of `credentials.dat` were lost at the next write: kept (`Extra`) and
  written back. saltests.
- #10 NOTE (2) the background fetch threw its result away, so `IDS_SI_F_BG` never showed: the Git
  window's band now says why the background fetch could not sign in, with *Sign In...* (key
  `bgsignin`, a new reason shows again after Dismiss; cleared after the Sign-In dialog). Probe Q2
  saves a shot of the band (`q2_band.png`: "The background fetch could not sign in to
  127.0.0.1:18457: no password is stored. Fetch once from the toolbar to enter it.").
- #11 NOTE *Use Git Credential Manager* listed lines of both global files but replaced only
  `~/.gitconfig`'s: every line is removed in its own file (`config --file <f> --unset-all`), then
  one line is added where Git writes that level (`~/.gitconfig`, else the XDG file when it exists);
  the confirmation names that file and each line's file; the fallback home is `HOME`, else the
  profile.
- #12 NOTE (2) the dialog's `credential fill` could start the user's own `core.askPass`: neutralized.
- #13 NOTE (3) submodules on another host could never be remembered: their URLs join the allowed
  hosts (`submodule.*.url`).
- #14 NOTE (2) the `Local\` mutex: the lock file (S2-7).
- #15 NOTE (2) cancelling Git Credential Manager's window falls through to the Git Client's
  question: the question now says so (`IDS_SI_D_GCMNONE`); the user may cancel it too.
- #16 NOTE (1) `Permission denied (password).` / `(keyboard-interactive)` is told apart
  (`gafSshPassword`, `IDS_SI_F_SSHPWD`). saltests.
- #17 NOTE (2) after `srrLeftAtTemp` the records stayed in the temporary file: the write retries the
  move, the next read takes the newest `.new-*` when the store is missing, and a successful write
  removes older `.new-*` files.

Build, packaging and portable (no blocker; release and portable trees, signing, installer,
runtime closure and the repository checks verified):

- P1 MUST (5) = #3.
- P2 SHOULD (4) in the portable edition a second Windows account could neither read nor set aside
  the first one's `credentials.dat`: the portable store is one file per account,
  `credentials-<SID>.dat` (no store when the SID cannot be read).
- P3 SHOULD/NOTE (3) an installer started from outside failed while a sign-in question was open
  (`tcgitaskpass.exe` had no window: Restart Manager cannot close such a process). The askpass
  mode now keeps a hidden top-level window on a thread of its own (`WM_QUERYENDSESSION` -> TRUE,
  `WM_ENDSESSION` / `WM_CLOSE` -> exit 1, the question ends as cancelled). Probe
  `probe/rm_askpass.ps1`: control (`credential get`, no window) application type 0, RmShutdown
  351, not closed; askpass type 2, RmShutdown 0, ended with exit 1 - PASS.
- P4 NOTE (2) "other computers cannot read it" was too strong (a roaming domain profile can):
  `IDS_SI_O_PROTECT`, `PRIVACY.md` and the help no longer claim it.
- NOTE `PRIVACY.md` said *Enter Password* always passes the password to Git: corrected (the Git
  Client's store when Git uses no helper for the server or the store mode is on).
- NOTE clang-format: run on every changed source (`tcgitaskpass.cpp` gets the project's namespace
  indentation).

Found while re-measuring the fixes (fixed here):

- R1 (5) the Passwords page with an entry crashed the Debug build: `GcPwDate` cast a 64-bit
  FILETIME to `DWORD` unmasked (`/RTCc`: "Run-Time Check Failure #1"); the constant-time compares
  cast a negative `char` XOR (a password above 0x7f). Both masked; saltests (bytes above 0x7f).
  Found by the new Q10 control - the program stayed open behind the run-time check dialog.
- R2 (probe) Q10 passed for the wrong reason: it matched "cannot be read" in the page's DPAPI text,
  whatever the store held. It now looks for the report itself (`The store file cannot be opened`)
  and first checks it is absent with a readable store. A program that does not end is now a FAIL
  row (`END`), not only a line.
- R3 (3) the band showed "Background fetch: The background fetch could not sign in ...": a text
  that names the fetch gets no prefix (`CGcSignInFailure::NamesBackground`).
- Probe fix: `Get-FileHash` is missing when Windows PowerShell starts from PowerShell 7: the probes
  hash through .NET (`Get-Sha256`) and give the registry restore a stand-in.

## Review round 2 (after 82579f6b): refute-first, security round 3, UX

Three more independent reviews of the branch at 82579f6b. As before, every finding is fixed in
this run, whatever its severity (the maintainer's instruction of 2026-12-07).

Refute-first review (correctness and data safety):

- M1 MUST (6) a successful write removed every `.new-*` copy beside the store - also a copy that
  held passwords newer than the store (a write interrupted after the copy, then another process's
  write). Now `GcStoreLeftCopies` lists the copies newest first (no directories, no reparse points,
  owned by the user or BUILTIN\Administrators; an owner that cannot be read - FAT - is accepted),
  `GcStoreRecoverLocked` takes the newest readable copy when the store is missing (a damaged copy is
  skipped; a copy in use or a failed move leaves the store unreadable, never empty), and after a
  write a copy is deleted only when the store existed and the copy is older than the store's
  previous last-write time.
- S1 SHOULD (4) *Use Git Credential Manager* did not say that a helper of an earlier configuration
  level (system, or global while the repository level is chosen) is still asked first and keeps
  answering: the confirmation names them (`IDS_SI_G_EARLIER`; an empty `credential.helper` value
  resets the list, as Git does).
- S2 SHOULD (4) the Sign-In dialog ignored `credential.useHttpPath` (Azure DevOps): *Enter
  Password* stored and *Remove Password* removed the host's entry, which Git never asks for. Now
  `GcSiHttpPath` asks Git (`config --type=bool --get-urlmatch credential.useHttpPath <url>`) and the
  path (trimmed, percent-decoded) goes into the store record, the `approve` / `reject` fields, the
  "Stored for" check and the user question.
- N1 NOTE `PRIVACY.md` described the interrupted-write recovery loosely: rewritten (the newest
  readable copy becomes the store only when the store is missing; older copies are removed at the
  next change; no other copy is deleted).
- N2 NOTE (2) the entry form refused `http://localhost` entries that the question accepts: it uses
  `SalGitCredPlainHttp`.
- N3 NOTE (3) on read-only media (a portable stick write-protected) every read waited 10 s for the
  lock: the lock file is opened with `FILE_FLAG_OPEN_REPARSE_POINT`, a reparse point or directory is
  refused, access denied counts as busy only when the lock file exists, and a read that could not
  take the lock for any other reason reads without it (`CGcStoreLock::Busy` / `Error` / `Why()`).
- N4 NOTE the help did not say that a repository's own `credential.*`, `http.*` and
  `url.*.insteadOf` count as programs to trust: added.
- N5 NOTE person checks: lines of the release checklist at closing.

Security round 3:

- R3-1 (5) the question matched its server by a loose substring of Git's prompt: a remote whose
  URL contained another server's name could be answered with that server's password. Now
  `SalGitPromptNames` compares the quoted part of the prompt with the run's requests exactly, in
  the raw and in Git's percent-encoded form (`SalGitPromptEncode`, Git's `URL_UNSAFE_CHARS`,
  upper-case hex), newest request first, and with the user names typed in this run. saltests.
- R3-2 (4) the SSH question took its host from the run's first request: the host of the prompt
  (`user@host's password:`) first, the run's single host only when the prompt names none.
- R3-3 (4) *Remove Password* with a path removed every entry of the host: the path filters it.
- R3-4 (3) a vector of records that grew moved secrets without wiping the old buffer:
  `SalGitPushWiped` / `SalGitCredPush` (the parser, the session, the page). saltests.
- R3-5 (4) `.new-*` copies could be links or another user's files: see M1; documented.
- R3-6 (3) the dialog's `credential fill` neutralized `core.askPass` through the environment only:
  a `-c core.askPass=` of the run (`CGcRun::Config`, appended by `GcFullArgs`).
- R3-7 (4) an inherited `GIT_SSH_COMMAND` replaced the run's own (the run's options were lost) or
  was kept beside it: the run's command wins; a user's OpenSSH command gets the run's options
  appended (`GcIsOpenSsh`); another program (plink) is kept as it is.
- Notes fixed: `ParseCredUrl` (the host ends at `/?#`, the user at the first `@`), `[::1]` and
  `[::1]:port` are this computer, `SalGitCredEscape` reserves its exact size, the GCM file follows
  `GIT_CONFIG_GLOBAL`, FAT volumes (no owner). Left as it is: `created=` saturates at the 64-bit
  limit (harmless).

UX review:

- M1 (5) a line of the Repository Settings form (`form.LeftButtons = {101}`) overwrote the page
  buttons of the form; the Passwords page buttons sat in the bottom row beside OK. Now
  `CGcForm::ButtonRow` lays a field's buttons out in a row under it on its page; the Passwords page
  has Add / Edit / Delete / Delete All under the list, *Start a New Store* only when the store is
  unreadable. Probe rows `LAYOUT` (button rectangles inside the window, no overlap).
- M2 (4) `IDS_SI_F_UNTRUSTED2` sent the user to Repository Settings, where there is no Trust: it
  names the *Trust...* button of the Git window's bar.
- M3 (4) a failed clone offered *Sign In...* for a repository that does not exist yet: a clone's
  failure says to clone again (`IDS_SI_F_CLONEAGAIN`, `IDS_SI_F_REFUSEDCLONE`), no button.
- M4 (3) access keys of the progress window and Repository Settings collided in several languages:
  pins (below).
- S1 the band offered *Sign In...* for SSH failures, where it cannot help: only for a password
  (`CGcSignInFailure::Button`, `BgSignInButton`); texts say to fetch from the toolbar.
- S2 "Stored for" said only yes / no: it names the storage, says "not checked here" for Git
  Credential Manager, and *Remove* is enabled when a helper may hold one (`MayHave`).
- S3 `IDS_SI_CANASK` was unclear: "A helper asks for passwords in its own window: %s".
- S4 - S9, S12 translations (below); S10 English wording (16 strings changed); S11 help.
- Notes fixed: "Sign In" spelled the same everywhere (menu, dialog title, buttons, help,
  `PRIVACY.md`); the reason why *Use Git Credential Manager* is off in the store mode
  (`IDS_SI_G_OFFSTORE`); *Replace* labels for GCM; a refused password Git sent from a helper
  (`IDS_SI_F_REFUSEDSENT`); `IDS_SI_HELPER_OURS`; the entry form's OK is *Store*.
- Found while checking the access keys (fixed): Repository Settings had duplicate keys in English
  (`&Ask` / `Push &after`, `&Rebase` / `&Remotes`, `&Stash` / `Add &Signed-off-by`) and the Pull
  dialog `&Remote:` / `&Rebase`. English is now `R&ebase`, `S&tash`, `Push after each &commit`;
  every language pinned to unique keys in both dialogs.

Translations of round 2: the 16 changed English strings had their `.slt` rows, `.origin` keys and
pins removed (29 pins, 128 rows) so the merge translated them again with the 6 new strings: 22
gaps per language, merge `--budget 12500` sent 12,240 DeepL characters, 0 validation failures.
Read back in all 8 languages; 179 pins: fetch / pull / push named as the toolbar commands (DeepL
made "fetch once" a command name and "to enter it" "to access it"), the passphrase term, the
product name *Git Credential Manager* left untranslated (S4), "plain-text" = unencrypted (S5), the
module's background-fetch term (S6), the count in *Delete All* (S7), cs / sk wording (S8), the
portable folder (S9), radio labels (S12), *Store* as save (fr / ro had "shop"), hu / ro formal
register, hu "a(z)" and user-name order, es " - " separators, *Trust...* translated where it was
left English (cs / hu / ro), *Remotes...* as repositories (it was "remote devices" / "remote
controls" in de / nl / hu / ro / sk). Then 75 pins of the Repository Settings / Pull access keys.
Merge again: 0 gaps, 0 validation failures; `slt --verify` byte-exact (306 files).

## Review round 3 (step 7, refute-first, of 879216f3)

No MUST. Every earlier fix confirmed (saltests rerun 647,751 / 0; its own harness 260 checks; two
negative controls - prompt matching weakened back to a substring, `SalGitPushWiped` never wiping -
each failed one check; the encoding compared with Git's `strbuf_add_percentencode`). Fixed:

- S1 (3) a copy left beside an existing store (a write ended between writing its copy and replacing
  the store) was never recovered: the next write kept it, the one after deleted it, its records
  never in the store, and *Delete All* left it on disk. Every write holds the lock and writes the
  whole store, so a readable copy newer than the store is the newest content: `GcStoreReadLocked`
  now lets `GcStoreRecoverLocked` take the newest readable copy newer than the store (or any, when
  the store is missing; `SalReplaceWithTempW` replaces the older store; a failure reads as
  unreadable, never set aside). `PRIVACY.md` says so. Probe row Q12 (a store with `olduser`, a
  newer copy with `newuser`): the page shows only `newuser`, the copy became the store - PASS
  (the old code read the store and left the copy: the row's control is the store's own record).
- N1 (2) a directory named `credentials.dat.lock` made every helper call wait 10 s and the store
  read as unreadable (`CreateFileW` refuses a directory before the attribute check): a directory or
  link of that name is refused at once; a lock file being deleted (no attributes, access denied) is
  waited for up to 1 s instead of failing at once.
- N2 (1) the R3-7 merge of an inherited `GIT_SSH_COMMAND` could not run (`GcMayRunSsh` keeps a
  user's ssh command as it is and sets none of its own): removed with `GcIsOpenSsh`; a run that sets
  its own command still drops an inherited one. The R3-7 record above describes the removed merge.
- N3 (2) with Git before 2.45.3 / 2.46.3 / 2.47.2 the unencoded prompt text can belong to two
  requests (`https://x@github.com/@evil.example`: github.com with path `@evil.example`, or
  evil.example with user `x@github.com/`); newest first then decided. `SalGitPromptMatch` names no
  server when two different requests produce the text (the question then shows the text only and
  remembers nothing). saltests (+9: the ambiguous text, each encoded form, the same request twice).

Checks: `saltests` 647,760 checks, 0 failed; `check_encoding.py --strict` TOTAL 0; Debug build
succeeded; `probe/signin.ps1` **20 of 20 rows PASS** (Q12 new; registry restored byte-identical).
Probe fix: a variable `$rows` in Q12 replaced the probe's `$script:Rows` (PowerShell names ignore
case) - renamed.

## Review round 4 (step 7, refute-first, of cb546302)

No MUST. The round-3 fixes confirmed (Q12 fails on the old code - a real control; taking a newer
copy cannot lose newer data or bring entries back: every write reads under the lock and recovers
first, so a copy newer than the store descends from it; `SalGitPromptMatch` and the removed merge
correct); saltests 647,760 / 0, `signin.ps1` 20 of 20 PASS in the reviewer's own run. Fixed:

- S1 (3) the lock could still fail at once while the last holder's lock file was being deleted:
  `CreateFileW` answered "access denied" and the attribute call a moment later found the file gone
  (FILE_NOT_FOUND), and the 1 s ran from the start of the whole wait. Measured by the reviewer: 2
  spurious "Access is denied" in 51,600 lock attempts of 8 threads (`lk\lk.cpp` in the session
  scratchpad); the helper drops a failed update silently, so a ticked *Remember* or a refused mark
  could be lost. Now "access denied" with no lock file (gone or without attributes) is tried again
  for 300 ms from the first such answer (a folder that refuses every create still fails after
  that). The same harness built with the exact new constructor (`lk\lk457.cpp`): 8 threads x 1,000,
  8,000 locks held, 0 failures (four runs; the output of the last one kept).
- N1 (2) recovery replaced a store the plug-in cannot read with a newer copy (`PRIVACY.md`: an
  unreadable store is kept as it is): only a store that reads is replaced; an unreadable one stays,
  and the copy is taken once *Start a New Store* set it aside.
- N2 (1) a copy as new as the store (FAT keeps 2 s times) was not recovered: a copy not older than
  the store is taken (every read takes such a copy before any write, so none is ever superseded by
  one). After a moved-back clock a crash's change can still be lost - recorded only.
- N3 (1) `quickstart.md` numbered Q11 / Q12 differently from the probe: rows renumbered (Q11 path
  entry, Q12 newer copy, Q13 saltests, Q14 SSH - NOT DRIVEN).

Checks: Debug build succeeded, `saltests` 647,760 checks, 0 failed, `check_encoding.py --strict`
TOTAL 0, `probe/signin.ps1` **20 of 20 rows PASS** (registry restored byte-identical).

## Review round 5 (step 7, refute-first, of 6bba2276)

No MUST. Round-4 N1 (an unreadable store is never replaced; *Start a New Store* sets it aside and the
copy comes back through the "store missing" path, merged with the page's changes at OK) and N2 (a
copy as new as the store - no path brings back an entry *Delete* removed; two processes serialised
by the lock) confirmed; saltests 647,760 / 0; the packaging, signing and the maintainer's decisions
spot-checked. Fixed:

- S1 (3) the round-4 lock fix was ineffective: its 300 ms ran from the first "access denied, no lock
  file" answer of the whole wait, so a waiter that met a second deleting holder later failed at
  once. Reviewer's harness (`r5\lkh.cpp`, HEAD code, hold 0): 7 spurious "Access is denied" in
  224,000 lock attempts (every failure saw 2-3 such answers 312-406 ms apart). Now the thread's
  NTSTATUS (`RtlGetLastNtStatus`, ntdll) tells the two apart: `STATUS_DELETE_PENDING` (the last
  holder's file being deleted) is waited for like a holder; any other refusal with no lock file
  (the folder refuses creates) fails at once; only without that export does an unbroken 300 ms of
  such answers fail (the window restarts on any other answer). Measured with the exact new
  constructor (`r5\lk6.cpp`): 10 runs of 8 threads x 4,000 = **320,000 locks, 0 failures**; the
  control with the code of 6bba2276 (`lkh`) in the same session: 5 runs, **7 failures in 160,000**.
- N1 (2) the round-4 retry made every read in a folder that refuses creates (a read-only portable
  copy, a CD) wait 300 ms: with the status a refusal fails at once - measured on a folder denying
  `WD,AD` to the user: `one lock: held=0 busy=0 error=5 after 0 ms` (the 6bba2276 code: 1 failure
  after its 300 ms).
- N2 (2) no test covered round 4's N1 / N2: new probe row **Q13** - a damaged store (10 min old) and
  a readable `.new-` copy (5 min old) holding `copyuser`: the page reports the store unreadable, the
  store and the copy stay byte for byte while it is open, *Start a New Store* changes nothing
  before OK (it is done at OK: Cancel leaves the file), and at OK the damaged file is set aside with
  the same bytes and the copy's entry is the store. The first run expected the page to list the
  copy's entry at once - FAIL, the probe's expectation (the store was right: `copyuser`, the copy
  gone); the row now checks what the page does.
- N3 (1) `IDS_SI_O_STARTNEW_ASK` promised "an empty store" and the contract "writes an empty
  store": now "start a new store" (8 translations pinned in `ui-overrides.json`) and the contract
  names the copy that may become it.
- N4 (1) `PRIVACY.md` said a copy "newer than the store" becomes it; the code takes one "not older":
  the sentence now says so.

Checks: `check_encoding.py --strict` TOTAL 0; `build.cmd full` succeeded twice (before and after the
`.slt` refresh: 0 gaps, 0 validation failures, byte-exact `slt --verify`, access-key duplicates 0);
`saltests` 647,760 checks, 0 failed; `probe/signin.ps1` **21 of 21 rows PASS** (registry restored byte-identical).

## Review round 6 (step 7, refute-first, of bac3c507)

No MUST, no SHOULD. Confirmed: `RtlGetLastNtStatus` right after `CreateFileW` - the one-time
`GetProcAddress` setup does not change the thread's status, and only `GetLastError` runs between;
statuses measured: a lock file being deleted `c0000056` (error 5), a folder refusing creates
`c0000022` (5), a directory named like the lock `c00000ba` (5), a real holder `c0000043` (32) - a
real holder never reaches the fail-at-once branch. Three processes x 4 threads x 3,000 with two
"scanner" threads opening the lock for attributes (as antivirus does): 36,000 locks, 0 failures;
the code of 6bba2276 in the same setup: 15 failures. A folder denying `WD`: error 5 after 0 ms.
**Q13 is a real negative control**: `gitclient.spl` of cb546302 in a copy of the Debug tree - Q13
FAILS (the damaged store was overwritten by the copy and never set aside: the round-4 N1 data
loss), 21 rows / 1 FAIL; HEAD's `gccred.cpp` in the same copy 21 of 21 PASS. saltests 647,760 / 0;
check_encoding TOTAL 0; the texts, the 8 pins and `PRIVACY.md` agree with the code.

- N1 (1) the lock's comment sat above `GcLastNtStatus`, not above `CGcStoreLock`: moved (Debug
  build succeeded).
- N2 (record) an open asking only for attributes succeeds while the holder keeps the lock; if such a
  handle stayed open when the holder closed, the file would stay "delete pending" and waiters would
  wait the full 10 s and then say the store is busy (round 4 failed after 300 ms). Brief handles
  cost nothing (0 busy in the stress run); the outcome is a message, never lost data.
- N3 (record) `RtlGetLastNtStatus` is an undocumented ntdll export (present since XP); if it ever
  changed, the result is the round-3 behaviour (one "Access is denied" at once), never lost data.

Six review rounds after the security rounds; the last two found nothing above NOTE. The review loop
ends here.

## Translations

Second refresh (review fixes): 7 new strings (`IDS_CS_ERR_BADENTRY`, `IDS_SI_F_SSHPWD`,
`IDS_SI_F_SSHPWD2`, `IDS_SI_D_GCMNONE`, `IDS_B_BGSIGNIN`, `IDS_B_SIGNIN`, `IDS_SI_REMOVE_WHO`) and one
changed (`IDS_SI_O_PROTECT`). Dry run 7 unique gaps / ~329 characters per language; merge
`--budget 7264`: 2,840 DeepL characters, 0 validation failures. Read back in all 8 languages:
29 pins (`IDS_SI_O_PROTECT` by hand in all 8; the module's terms for helpers, the background fetch
and the SSH key; hu formal register and no case suffix after `%s`; the band button = the existing
*Sign In...* without its access key; lower-case error fragments in de / fr / es, also
`IDS_CS_ERR_NOFOLDER`). Merge again: 0 gaps; `slt --verify` byte-exact (306 files); 0 controls
widened; `build.cmd full` BUILD SUCCEEDED.

Module `gitclient`, 8 enabled languages (stop-rules 2.13).

- Step 0: `git diff $(git merge-base main HEAD) -- src/plugins/gitclient/lang src/plugins/gitclient/*.rc* src/plugins/gitclient/*.rh*`:
  132 new strings (`IDS_SI_*`, `IDS_PW_BTN_SIGNIN`, `IDS_G_O_PASSWORDS`, `IDS_M_SIGNIN`,
  `IDS_RS_SIGNIN`, ...), no changed one at that point (`IDS_E_AUTH` is unused now but kept: removing
  it would renumber nothing, rule 084). `english_fallback` rows before: 0 in every language.
- Export `src\vcxproj\build_langs.cmd --export-templates --module gitclient`; dry run: 132 unique gaps,
  ~5,648 characters per language. Real merge `--formality prefer_more --budget 92368`: 49,896
  DeepL characters; validation failure in all 8 languages: `IDS_SI_G_CONFIRM` (DeepL dropped its
  `\n` escapes and one `%s`) - kept English, then pinned.
- Read-back of all 132 texts x 8 languages by an independent agent (brief: formal register in every
  language, wrong meanings, the same term for the same English word, placeholders / escapes /
  access keys, no Hungarian case suffix after `%s`): **241 pins** in `translations/ui-overrides.json`
  (`gitclient`, note `_feature_457`): hu 53, de 35, ro 31, cs 29, sk 29, fr 25, nl 24, es 15. Kinds:
  - informal register (hu *Valaszd*, *kulcsodat*, *Futtasd*; ro *ta / tau*, *Sterge*; sk
    infinitives for orders; de *Sollen Sie ...?*);
  - "store" (of passwords) read as a shop or memory (sk *obchod*, es *tienda*, ro *magazin*,
    nl *geheugen*, fr *etat*): one word per language; hu *jelszotar* (the corpus uses *tarolo* for
    a repository);
  - wrong meanings: ro "remote devices" for Remotes, fr "to access it" for "to enter it", es
    "opened correctly" for "opened safely", a window tab as the Tab key (cs, de, sk), de and hu
    "such as Windows Credential Manager" for "as with";
  - consistency: nl *Inloggen* vs the button *Aanmelden*, quoted button names = their translations;
  - hu: 14 rows with a case suffix glued to `%s`; cs / sk / de / hu: the storage names nominative
    and the five sentences that insert them rewritten with a label or colon;
  - `IDS_SI_G_CONFIRM` translated by hand in all 8 languages, same `%s` / `\n` structure.
  - Limit: `IDS_SI_STORED` joins "yes / no - <storage name>" in code; not fully idiomatic in
    languages with cases.
- Access keys of the new forms (script `acc457.py` in the session scratchpad: the sign-in question,
  the Sign-In dialog, the Passwords page with the Options' *Detect Again*, the entry form, the
  progress window): 11 collisions, 2 of them in English (`&Remotes` / `&Replace Password`,
  `&Delete` / `&Detect Again`). English is now `Re&place Password...` and `Dele&te` (changed
  English; cs / hu / ro keep their translations, matched by id, no collision there); pins for de, fr,
  nl, sk, es. After: 0 collisions.
- Second and third merges (pins applied as `human`): 2,053 characters (the `IDS_SI_G_CONFIRM` resend,
  then pinned), then 0. `python -m translate.slt --verify`: round-trip byte-exact for every file
  (306 files). Layout drift: 0 controls widened, 0 accelerators reassigned; `discarded legacy: 64`
  (rows of strings no longer in the module, as before).

