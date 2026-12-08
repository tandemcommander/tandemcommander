# GUI probe rows of feature 458 (run serially at the end, hidden desktop)

Each row: id, setup, action, expected before / after. Groups append their rows.

## G1 (pure rules; the plug-in's use of them)

- **G1-R3-1** setup: a repository whose remote names the default port explicitly,
  `http://127.0.0.1:80/x.git` (the R3 `srv.py` 401 server on port 80), the Git Client's store mode. action: Fetch, answer the password question with
  *Remember* ticked. before: the question shows the "not one of this repository's servers" warning
  and nothing is remembered; after: no warning, the store holds an entry for host `127.0.0.1:80`,
  the next fetch asks nothing.
- **G1-R3-2** setup: remote `https://User%40Corp.com@<host>/x.git`. action: Sign In dialog, select
  the remote. before: *Stored for* / *Enter Password* name the user `User%40Corp.com`; after:
  `User@Corp.com`, and *Remove* removes the entry Git's request finds.
- **G1-R4-10** setup: `git config remote.bad.url "https://example.com/a%0Ab.git"`. action: Sign In
  dialog, select `bad`. before: the details describe it as an http remote and *Enter Password*
  fails with "A user name cannot contain a line break..."; after: the details show
  `IDS_SI_BADURL` ("This remote's address contains a line break or another control character...")
  and the buttons are disabled.
- **G1-R5-5** setup: remote `ssh://git@127.0.0.1:2222/x.git` against `evidence/R5/sshsrv.py`
  (unknown host key). action: Fetch, look at the host key question. before: the question carries
  the "not one of this repository's servers" warning for `[127.0.0.1]:2222`; after: no warning.

## G4 (process, SSH, the one refusal)

The seam (`g4/`) measured these on the plug-in's own run code; the rows check the same in the
program with the real dialog. SSH rows use `evidence/R5/sshsrv.py` (127.0.0.1, password auth,
user `alice`) with its host key in the probe's private `known_hosts`.

- **G4-R8-2** setup: an LFS repository whose `lfs.url` is `ssh://alice@127.0.0.1:<port>/repo.git`
  and whose origin has a new LFS file (`g4/fixture.sh` t4). action: Pull, *Cancel* the password
  question. before: one question, the pull's job ended, `.git/index.lock` left behind; after: one
  question (not one per LFS object), no `index.lock`, the next switch works, the server logged no
  empty password. (Amended in the probe's triage: "the next switch" is `git reset -q` first - a
  `switch -c` without a start point never takes the index lock, Git's fast path, and succeeded with the
  lock left, measured.)
- **G4-R5-1** setup: a blobless clone (`--filter=blob:none`) whose origin is the SSH server.
  action: Checkout of a branch whose blobs are missing, *Cancel* the question. before: no question
  shown (the step had no session), the server logged 6 empty passwords; after: one question with no
  "not one of this repository's servers" warning, 0 empty passwords, no `index.lock`.
- **G4-R5-2** setup: the blobless clone with `git config core.sshCommand ssh`. action: wait for a
  background fetch (or trigger it by focus). before: 6 empty passwords per background fetch; after:
  0, the band shows the background sign-in note.
- **G4-R5-5** setup: `~/.ssh/config` of the probe's private HOME with `Host g4alias` /
  `HostName 127.0.0.1` / `Port <port>`, origin `g4alias:repo.git`, the Git Client using Git for
  Windows' own git.exe (no *Git program* override outside its folder: GcGitOwnSsh looks for
  `usr\bin\ssh.exe` up to three folders above it). action: Fetch, look at the question. before: the
  "not one of this repository's servers" warning; after: no warning.
- **G4-R5-6** setup: a merge conflict and a merge tool configured (`merge.tool`). action: start the
  merge tool from the Git window. before: the tool's Git ran with `SSH_ASKPASS_REQUIRE=force`,
  `LC_ALL=C`; after: the tool starts in the user's language environment (an editor tool shows its
  normal texts), nothing forced.
- **G4-https-bg** setup: an https remote on a local 401 server. action: wait for a background
  fetch. expected (regression of the one refusal): the band's note names the server (Git's "could
  not read Username for '...'" message is still there - an https refusal without the user is a
  "no" only).

## G2 (the askpass channel)

The channel itself was measured on the plug-in's own server code (`chan458/`, `results.log`); the
rows check what only the running program shows.

- **G2-R5-4** setup: a repository whose `core.sshCommand` is a script that starts
  `"$SSH_ASKPASS" "Confirm user presence for key ED25519-SK SHA256:probe"` in the background, sleeps 3 s,
  ends that askpass process (as ssh ends a FIDO key's notice once the key is touched), sleeps 2 s
  and exits 0. action: Fetch from the Git window. before: the question dialog (with an answer field)
  stays open after the askpass ended, until the fetch ends or the user closes it - and its Cancel
  then ended the fetch; after: the dialog closes by itself within about 0.5 s of the askpass's end,
  the fetch is not ended (exit 0), no failure band. Review round 6: the notice names no server - before:
  title "Sign In to The server", lead "The server The server asks:"; after: "Sign In" / "The server asks:".
- **G2-R1-2 NEEDS PERSON** (an elevated program; the probe cannot elevate) setup: Tandem Commander
  started *as administrator*, a Git window open, a fetch with a question pending (an https remote on
  the R4 401 server). action: from a normal (not elevated) shell, list `\\.\pipe\` for
  `TandemGitClient-*` and run `r1.exe squat <that name>` (built from `evidence/R1/r1.cpp`) (an extra instance of the pipe).
  before: `squat: extra instance CREATED` (the askpass could then talk to the squatter: its F2 check
  names the pipe's creator, not the instance); after: `squat: extra instance REFUSED, error 5` (the
  pipe carries the elevated program's High label, NW). Also `r1.exe stall <name> 45 r` from that shell:
  refused, error 5.
- **G2-R7-3** (Debug build, DebugView or a debugger attached) setup: a fetch that asks (the 401
  server), the question queued while a menu of the Git window is open. action: close the Git
  window from the taskbar while the menu is open, then unload the plug-in (exit Tandem Commander).
  before / after: no "Git Client: sign-in requests still alive at unload" line in the debug output
  after (the seam `chan458 purge` measured the leak before: requests-alive=1). (Amended in the
  probe's triage, measured: a posted SC_CLOSE inside the menu's loop is dropped by the system, so
  the close is WM_CLOSE; R7-4 makes it ask "An operation is running. Close the window when it
  finishes?" - Yes, the question is cancelled once the menu ends, the window closes after the fetch.
  A second part exits the program while the menu is open: the plug-in refuses the unload, Tandem
  Commander offers to force it - Yes. Both parts: no "still alive" line.)

## G3 (the store and the Passwords page)

The store's file rules were measured on the extracted store code (`store458/`, `results.log`); the
rows check what only the running program shows. Every row runs with the probe's own user-data
folder (the real `%LOCALAPPDATA%\Tandem Commander\Git Client\credentials.dat` moved aside and
restored), a repository on the R4 401 server (`evidence/R4/srv401.py`, https stand-in or loopback
http), the Git Client's store chosen in Options unless the row says otherwise.

- **G3-R2-5a** (no Remember box when the store is unreadable) setup: Git's setup mode (Options), the
  store file replaced by one this account cannot decrypt (`store458.exe`'s `WriteForeign` shape, or
  any file starting `TCGITCRED 1` followed by garbage). action: Fetch, look at the password
  question. before: the question offers *Remember it in the Git Client's store*, and a ticked
  Remember is dropped without a word; after: no Remember box - a warning line "Not remembered: The
  Git Client's store cannot be decrypted..." (`IDS_SI_NOTREMEMBERED` + the reason) instead.
- **G3-R2-5b** (the run's outcome says it) setup: store mode; the question shows with the store
  readable; before answering, make the store unwritable (an ACL denying this account write on the
  `Git Client` folder, or a `credentials.dat.lock` file this account cannot open - S5's
  SYSTEM-only lock). action: answer the question (the fetch succeeds). before: the run ends "done",
  nothing says the password was not kept; after: the progress window's note line reads "Not
  remembered: <the system's reason> (<...>.lock)" with the Warning icon. Same for a refused mark:
  a stored entry the server refuses (wrong password stored) while the store is unwritable - the
  failure's text is followed by the "Not remembered" line.
- **G3-R2-6a** (edit in place) setup: an entry `https://<host>` user `bob` marked refused, stored a
  few days ago (its date shown on the page), with an `Extra` line (a later version's key, written
  into the store with a DPAPI tool of the `store458.cpp` shape). action: Options, Passwords, Edit, change the
  user name to `robert`, leave the password empty, OK, OK. before: the entry's *last used* date is
  gone ("-"), the `[refused]` mark is gone, the Extra line is dropped (decrypt the file and look); after: the user name changed, the date, the `[refused]` mark and the
  Extra line stay. Then Edit again with a new password: the `[refused]` mark goes.
- **G3-R2-6b** (a path entry's server is read-only) setup: an entry stored with
  `credential.useHttpPath` (host and path `org/repo.git`). action: Options, Passwords, Edit. before:
  the Server field shows `https://<host>` without the path, and changing it to another server
  carried the path to that server silently; after: the field shows `https://<host>/org/repo.git` and
  cannot be edited (read-only, the text can be selected); user name and password can be changed.
- **G3-R3-7** setup: `git config credential.useHttpPath true`, a path entry for the repository marked
  refused (store a wrong password, let the server refuse it). action: Fetch, look at the question.
  before: no "The password stored for ... was refused" line; after: the line is shown.
- **G3-R2-2** (portable edition; NEEDS the portable build) setup: the portable edition's
  `settings\Git Client` holding a `credentials-<SID>.dat` written by the 457 build on this computer.
  action: start the 458 build, open Options, Passwords. before: the page names
  `credentials-<SID>.dat`; after: it names `credentials-<SID>-<16 hex>.dat`, lists the same entries,
  and the old file is gone (moved). Copy a `credentials-<SID>.dat` from another computer (or the
  `WriteForeign` shape) instead: after - it stays as it is, the page starts empty. Review round 6: the
  page's "File: <path>" line shows the whole path - before: the static cut the file name at its right edge
  ("...-1001-5b66807939868e9" without "2.dat", the third measured line empty); after: the name breaks onto
  the next line and ends with ".dat" (both themes: the static paints itself, the core's Dark subclass
  repaints only a disabled one).

## G5 (the Sign In dialog, the sign-in question, the Git window)

The Sign In dialog's Git calls were measured through the Debug seam `GcTest458SignIn` (`g5/`,
`results.log`); the rows check what only the running program shows. Private `HOME` /
`GIT_CONFIG_GLOBAL` as in `g5/fixture.sh`; the real Credential Manager is never reached.

- **G5-R7-1a** (the window answers while a helper does not) setup: a repository whose
  `credential.helper` is `store --file=//./pipe/g5hang` and a pipe server that accepts and never
  writes (`g5/fixture.sh` case `limit`), Git's setup mode. action: Sign In... of the tab; while the
  dialog opens, `SendMessageTimeout(<Git window>, WM_NULL, 0, 0, SMTO_ABORTIFHUNG, 1000)` every
  second from the probe. before: the Git window does not answer for as long as the helper waits (the
  dialog's `credential fill` ran on the window's thread, no limit); after: every `WM_NULL` answered
  within 1 s; after about 0.5 s a box "Waiting for the Git operation to finish..." with Cancel; after
  30 s the box closes and the details end with "Git or its credential helper did not answer within 30
  seconds and was stopped." (`IDS_SI_E_NOANSWER`).
- **G5-R7-1b** (approve / reject end only on Cancel) setup: `credential.helper = "!sh -c 'sleep 60'"`
  in the repository (Git runs it for approve and reject; the dialog's fill never runs a command helper).
  action: Enter Password..., OK. before: the Git window frozen for the 60 s (approve ran on its thread,
  no cancel - a write); after: the window answers, the waiting box shows, nothing ends the run by
  itself; Cancel ends its job at once and no error box follows.
- **G5-R7-1c** (the Passwords page) setup: `GIT_CONFIG_SYSTEM` naming a pipe that never answers (or a
  `--system` include of it), the Git Client's Git detected first (a Git window opened, or Options'
  *Detect Again* - while the pipe still answers: the probe's pipe answers an empty configuration until
  then; without a detection the page runs no Git at all, see the triage's product findings). action:
  Options from Tandem Commander's menu, Git Client, Passwords.
  after: the page opens within about 10 s with "Git or its credential helper did not answer within 10
  seconds..." in the helpers' list; Tandem Commander's main window never dispatches a message
  meanwhile (no pumping: rules 143 / 421); before: the open waited for ever.
- **G5-R7-2** (thread-modal question) setup: a fetch that asks (the R4 401 server), its progress
  window shown (the question's owner). action: while the question shows, read
  `IsWindowEnabled(<Git window>)` and the enabled state of any other visible window of its thread
  (a diff window of the Git window open). before: the Git window enabled (input reached it, a
  nested Options held the answer); after: FALSE for every one of them while the question shows, TRUE
  again after Cancel / Sign In (those still existing). Also: with Options opened before the fetch
  started, the question never shows inside Options (rule 143: GcSiPump defers it while a box of the
  thread is open) and comes once Options is closed. (Amended in the probe's triage: the first text
  had Options open while the question shows, which the deferral makes unreachable - measured.)
- **G5-R7-4** (closing during a clone) setup: a clone of a large repository from a local server, or
  over the R5 SSH server with its question open. action: close the Git window (X). before: the window
  closed at once, the clone's job ended, its folder left behind; after: "An operation is running. Close
  the window when it finishes?" (`IDS_Q_CLOSEBUSY`); Yes - the window closes when the clone ends; a
  clone cancelled meanwhile removes its folder first ("The half-made folder was removed").
- **G5-R8-1** (a cancelled clone question) setup: Clone `ssh://alice@127.0.0.1:<port>/repo.git` (R5
  SSH server). action: Cancel the password question. before: the clone fails, the target folder stays
  (25 items, `.git`); after: the folder is removed, the outcome names it (`IDS_PW_OUT_CLONEGONE`).
  (The seam measured the same: `g4/fixture.sh t13`.)
- **G5-R8-6** setup: a fetch that failed signing in (the progress window offers Sign In...).
  action: Show output (the window expands), then drag its bottom edge down 200 px. before: Sign In...
  stays where it was (over the output) while the other buttons move; after: it moves with the row.
- **G5-R3-8** setup: a fetch whose credential question names a server that is not one of the
  repository's remotes (a redirect to another host, the R3 `srv.py` redirect). action: look at the
  question. before: the "not one of this repository's servers" warning and a *Remember* box (a ticked
  Remember was dropped); after: the warning, no Remember box and no "The Git Client will keep it" line.
- **G5-R3-4** (background pause) setup: background fetch every 1 minute, an https remote on the R4
  401 server answering 403 to the stored password (or 401 with a wrong stored password). action: wait
  3 minutes, count the server's requests. before: one refused request per minute (the stored
  password resent every interval); after: one, then none - the band keeps the failure text; a Fetch
  from the toolbar that works, a Sign In Enter / Replace for that server, or a Passwords page change
  of its entry lets the next background fetch run; closing the tab / restarting ends the pause.

## G6 (secrets do not linger)

- **G6-R6-1** (memory scan, Release build) setup: an https remote on the R6 `srv401.py` server, a
  fixed 25-character password. action: Fetch, type the password into the sign-in question (Remember
  off; with the real keyboard - NOT DRIVEN on the hidden desktop unless typed by WM_CHAR as
  `evidence/R6/edit.cpp` does), press OK, let the fetch end, close the question's owner tab; then scan
  the Tandem Commander process's readable memory for the password's UTF-8 bytes (the R6 `edit.cpp`
  scanner run against the process, `ReadProcessMemory`). before (`25a60858`): UTF-8 copies found (the
  freed conversion buffers of every keystroke's form read); after: 0 UTF-8 copies (UTF-16 copies in the
  Windows edit control's own freed buffer are the system's, reported, not counted). The Debug seam
  measured the plug-in's part: `g6/fixture.sh` (`form`: 64 reads of the password field while typing and
  4 freed copies before; 0 reads and 0 freed copies after).

## Review round 1

- **R1-V1-4** setup: Debug build; Tandem Commander started with `GC458_FAILASYNC=1` in its
  environment after the Git window is open on a repository (or `GC458_FAILASYNC` set so that the n-th
  `GcAsync` call of the window fails - the counter goes down by one with every call). action: run a
  local operation (Stage all), then Refresh, then open History, then close the window. before (the seam
  `g4/async.cpp`, `GcTest458Async(1)`: `busy-after=1 caller-told=0`): the operation's band stays
  "running", the window's Close waits for ever ("waiting for the operation"); after (`busy-after=0
  caller-told=1 error=8`): the band shows the operation failed with "Not enough memory resources are
  available to process this command." (the system's text of the error), Refresh / History work again,
  the window closes at once.
- **R1-N1** setup: Debug build; a repository whose `git remote` reads are slow (a network-drive
  repository, or `GIT_TRACE` to a named pipe the probe reads slowly). action: open the Sign In dialog
  and, while its remote reads wait (the wait dispatches posted messages, never user input), post the
  window `WM_COMMAND` `CM_CLOSETAB` (the probe's `PostMessageW`, the tab's Ctrl+W command). before:
  the dialog then reads the closed tab's paths and title through the freed tab pointer (Debug heap:
  garbage or an access violation); after: no dialog opens, the window goes on.
- (Review round 3: both rows are driven by `probe458/probe458.ps1`. R1-V1-4 with the Debug seam
  `GC458_FAILASYNCFILE=<file>` - the count of `GcAsync` calls that fail is read from that file, which the
  probe writes once the window shows its repository (an environment variable cannot be changed in the
  running program); PASS: the fault consumed, the window not busy after the failed Stage All, the run's
  view says the system's text of error 8 (in the system's language), Refresh ends, History has rows, the
  window closes at once. R1-N1 with `GIT_CONFIG_SYSTEM` naming `probe458/hangpipe.ps1`'s pipe, which
  answers an empty configuration until the Sign In dialog is asked for and never answers after, and
  `GC458_LIMITMS=8000`; PASS: the tab is closed, no Sign In dialog opens, the window answers throughout.)

## Review round 2

- **R2-ASYNC** (moved here from fix-log *Round 2*) setup: Debug build; the `GcAsync` fault armed once the
  Git window shows a repository (`GC458_FAILASYNC=1` in the program's environment, or round 3's
  `GC458_FAILASYNCFILE`). action: Jump To a commit, View a file of a selected commit, Reset to a commit.
  before: nothing happens (the request dropped in silence); after: a box / the error band with the
  system's text, the window goes on. (Round 3's probe drives Reset to a commit - the older commit
  selected, the reset's form answered OK, then the error band's Details; View a file and Jump To are
  the same `GcAsyncSay` with a box, covered by the seam `g4/async.cpp` mode 2.)

## Review round 3

- **G4-R8-2** (defect A): the pull's merge step ran with the job's network class, so the cancelled LFS
  smudge question of the merge ended the whole job (`TerminateJobObject`, exit 1 after about 1.4 s)
  and `index.lock` stayed. after: the merge step's run is a write run - the cancel ends the asking ssh
  only, Git's merge fails as plain Git's does and removes its lock; PASS as written above.
- **G5-R8-1** (defect B): amended - a quick clone never makes its progress window; the probe opens it
  with the band's *Details* (`CM_B_DETAILS`) after the run ended, as a user does. before: the note is
  "The sign-in was cancelled." only (the outcome was shown for a cancelled run, this run failed);
  after: "The sign-in was cancelled." and "The folder ... was removed." (also in the failed band's
  tooltip, before Git's message).
- **G5-R7-1c** (defects C and F): amended - PASS also needs the control's first opening (no Git window,
  no Detect Again before) to name the system's helper `probe458sys` (before: "Git keeps no passwords",
  the Git Client knew no git.exe yet) and the hang run's page to say "did not answer within 10 seconds"
  exactly once (before: twice, once per level).
- **G2-R7-3** (after defect E): amended - the row wanted debug lines of the program (> 0) as its capture's
  control, and they had been only the Debug heap's leak report; with E fixed the program writes none. The
  control is a second DBWIN test line written by the probe after both exits and read (the first is read
  before them).

## Review round 4

- **R4-V3-1** (the user's ssh command without a session): setup: Debug build, `tcgitaskpass.exe` renamed
  away from the plug-in's folder (restored afterwards), a repository whose `core.sshCommand` is `ssh` and
  whose remote is the R5 logging SSH server; action: Fetch from the Git window, and let the background
  fetch run once. before: Git runs, the server logs 6 empty passwords per run; after: the run is not
  started, the error band / progress window says "Git was not started: the ssh command chosen in your Git
  setup ... tcgitaskpass.exe is missing next to the plugin ...", the server logs no connection; with
  `tcgitaskpass.exe` back the next fetch asks in the sign-in question. (Seam: `probe/r4/fixture.sh v31fg
  v31bg v31chan`.) Review round 6: that question (the server's keyboard-interactive "(alice@127.0.0.1)
  Password:") reads "Sign In" / "The server asks:" - before "Sign In to The server" / "The server The
  server asks:".
- **R4-V3-3** (Cancel of a merge tool): setup: a repository with one conflicted file `f.txt`,
  `merge.tool=slow`, `mergetool.slow.cmd=sleep 30`, an untracked `f_BASE_99999.txt` made before; action:
  select the conflicted file, Resolve with the merge tool, Cancel in the progress window after a few
  seconds. before: the outcome line says "Nothing was changed in this repository.", `f_BACKUP_<pid>.txt`,
  `f_BASE_<pid>.txt`, `f_LOCAL_<pid>.txt`, `f_REMOTE_<pid>.txt` stay untracked in the panel; after: the
  outcome line says "The merge tool was stopped. The files are still in conflict.", none of the four
  files left, `f_BASE_99999.txt` kept, `f.txt` still listed as a conflict. (Seam: `probe/r4/fixture.sh v33`.)
  Amended by review round 5 (V4-2): the outcome line now says "The merge tool's run was stopped (a tool
  window may still be open). The files are still in conflict." (English; the other languages once the
  run's `.slt` refresh has run).
