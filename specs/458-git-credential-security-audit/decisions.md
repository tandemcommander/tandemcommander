# Decisions of the run (458)

The maintainer is AFK and asked that a separate agent analyse every question of the run and decide
by best judgment for them. The decision agent read the code, the 457 contracts, PRIVACY.md, the
constitution and the findings, and decided Q1-Q9 (`evidence/QUESTIONS.md`). Summary, binding for
the plan and the tasks of this run:

- **Q1 / R3-5** - not a defect: Git sends `erase` for the redirecting remote's credential; the
  plug-in marks it refused (gentler than wincred / GCM, which delete it); it heals through R3-9.
  Recorded in research, no code change.
- **Q2 / R1-2** - option A: a mandatory label `S:(ML;;NWNR;;;<the token's own integrity SID>)` on
  every pipe instance (read from `TokenIntegrityLevel`), shared with R1-1; no askpass protocol
  change (same-integrity squatting is outside the threat model - such a process can read the
  token from Git's environment anyway). Correct F2 in the 457 contract / research.
- **Q3 / R2-2** - option A: portable edition only, `credentials-<SID>-<16 hex of
  SHA-256(MachineGuid + SID)>.dat`; MachineGuid read-only from
  `HKLM\SOFTWARE\Microsoft\Cryptography` (KEY_WOW64_64KEY), missing -> today's SID-only name;
  one-time adoption: only when the new file is missing and the old SID-only file (after its own
  recovery, under its own lock) decrypts here, `MoveFileExW` without replace; an old file that
  does not decrypt here is never moved, renamed or deleted. PRIVACY.md updated; saltests for the
  name rule; probe row for the adoption.
- **Q4 / R3-4** - pause the background fetch of a tab after a background run failed as
  `gafRefused`; in memory, per tab; lifted by a successful foreground network run of the tab, a
  successful Sign-In Enter / Replace for that host, a Passwords page change of that entry; never
  mark the entry refused on a 403. Foreground runs never blocked.
- **Q5 / R8-2, R5-2, R5-3, R8-4** - one refusal function for every refusal path (cancel,
  abandoned, background, untrusted, no owner, window closing, unload). Network-class and
  background runs: terminate the job. Write-class runs: https kinds answer `ok=0` only; SSH kinds
  and `gapOther` end the asking ssh: walk the ancestor chain from the askpass client's parent,
  each process opened with terminate + query, must be in the run's job and not newer than its
  child; end every `ssh.exe` in the chain, stop at the first non-ssh; never the run's top-level
  Git (its pid passed at attach). No verified ssh ancestor in a write run: answer no and record,
  never kill the job. `Out.Cancelled` still set. Measure against the R5 paramiko sshd.
  - **Q5 amended by review round 1 (V1-5, decision of the run)**: a question whose askpass client
    went away (R5-4's watch) is refused by the same rule as any refusal nobody chose (not "by the
    user": an https kind answers no; a network-class or background SSH kind ends the job; a
    write-class SSH kind ends the asking ssh) - except a notice (`gapOther`, a FIDO key's "Confirm
    user presence"), which ends nothing: ssh ends the notice itself once the key is touched and its
    sign-in goes on. Before, a client gone ended nothing for every kind: OpenSSH's
    `read_passphrase` reads an askpass that died as an empty answer, so the empty SSH password this
    feature removes could still be sent. Rule: `SalGitRefuseActionFor(..., clientGone)`; saltests
    `TestGitClientGone458`; chan458 `askwatch` / `askwatch_notice`.
  - **Merge tool cancel (review round 3)** (V3-3, decision of the run): Cancel of a merge tool's step
    keeps ending the tool (455 P1's intent: a hung or unwanted tool can be stopped); afterwards the
    plug-in removes the temporary files Git's mergetool left for the step - only files that are new
    since a list taken right before the step, untracked, plain files (never a folder or a link), named
    `<stem>_(BASE|LOCAL|REMOTE|BACKUP)_<digits><ext>` next to a conflicted path of the step
    (`SalGitMergeToolTemp`); nothing when the user keeps them (`mergetool.keepTemporaries`) or a read
    fails. Refinement of the implementer: the BACKUP (Git's copy of the conflicted file as it was before
    the tool) is removed only while the conflicted file still holds exactly its content - when the tool
    saved something, the backup is the only copy of the file as it was and stays (Git's own failure path
    would move it back over the file; the plug-in never overwrites the user's file). The outcome says
    the truth: "The merge tool was stopped. The files are still in conflict." (`IDS_PW_OUT_TOOLSTOPPED`,
    `SalGitCancelOutcome`), not "Nothing was changed in this repository".
- **Q6 / R7-2** - thread-modal question: disable the visible enabled top-level windows of the
  thread (EnumThreadWindows), re-enable those that still exist before the dialog is destroyed;
  sign-in question only.
- **Q7** - only this audit's findings; the five existing Git Client backlog items stay untouched
  (named in the closing report; `git-client-trust-value-is-a-32-bit-hash-and-a-hook-is`
  recommended next).
- **Q8** - (a) wipe always inside `GcU8` / `GcW`; `CGcForm::Store()` / `UpdateRequired` never read
  a secret field's text except in `Secret()` (length only). (b) correct the 457 contracts in place
  with a "> Corrected by feature 458: ..." blockquote; annotate research F2 / R11; details in 458.
  Never change the code's entropy or description.
- **Q9** per finding - FIX, with these refinements:
  - R3-1 keep the port as written; default ports normalised only in `SalGitCredUrlMatch`.
  - R3-2 / R3-6 / R4-2 decode user, host and path once in `SalGitParseCredUrl`; decoded C0 / DEL
    -> not Ok; fix the comment; `GcSiHttpPath` must not decode a second time.
  - R3-3 scheme and host case-insensitive in prompt matching; user and path exact.
  - R3-8 hide Remember when `!HostIsRemote` (as the plain-http case does), no new string.
  - R3-9 foreground store of the same secret clears refused (Git's-setup mode too); background
    stays a last-use touch.
  - R5-1 / R8-3 every non-read run without `Exe` gets a session plus the ssh handling (SshAsk or
    BatchMode unless the user chose the ssh command); one `git config` call for the
    sshCommand + askPass queries; measure stage / commit time; saltests for the pure rule.
  - R5-2 through the refusal function; the user's own ssh command is not rewritten.
  - R5-4 the server watches the connected pipe during a question (overlapped 1-byte read); a
    client gone -> question abandoned and dialog closed; askpass `SSH_ASKPASS_PROMPT` only if no
    new UI.
  - R5-5 normalise `[host]:port`; alias resolved by a local time-limited `ssh -G` only with Git's
    own ssh, else keep the warning.
  - R5-6 no forced `SSH_ASKPASS` / `SSH_ASKPASS_REQUIRE` in the mergetool run; keep
    `GIT_TERMINAL_PROMPT=0`; `LC_ALL=C` only if its output is parsed.
  - R6-2 Secret runs: stdout into a buffer reserved once; wipe the 64 KiB read buffer.
  - R6-6 fixed text for `!` helpers (new string); the `--get-regexp ^credential` run is Secret.
  - R6-7 URL lists through `SalGitRedact`; "Stored for" user name stays (not a defect).
  - R6-8 not a defect.
  - R4-3 read with `--includes` plus URL-scoped keys; name every helper Git still asks first; do
    not unset lines in included files or URL sections.
  - R4-4 every untrusted non-read run gets `-c credential.helper=` and the answer-nothing askpass,
    also in the foreground; inherited user askpass dropped for untrusted runs.
  - R4-7 `git var GIT_CONFIG_GLOBAL`, else HOME / HOMEDRIVE+HOMEPATH / USERPROFILE; repository
    level names the common dir's config.
  - R4-8 `--replace-all` on the target first; unset the others only after it succeeded.
  - R4-9 `git remote get-url` (and push URL), local.
  - R7-1 pumped waits everywhere; time limit only for the non-interactive calls (config reads,
    `--version`, `fill`); approve / reject not killed automatically - the dialog's Cancel ends
    their job; Passwords page reads on a worker with a short limit, never pumping TC's main thread
    (rules 143, 421).
  - R7-3 drain `WM_GC_SIGNIN` / `WM_GC_OPENPATH` at `WM_DESTROY`; fix the comment.
  - R7-4 count the running clone in `AnyBusy()`; the close waits (`ClosePending`) for the
    cancelled clone's cleanup; the clone's finish re-checks `ClosePending`.
  - R8-1 `(res->Cancelled || res->SignIn.Cancelled) && created`.
  - R8-4 no job -> no session, BatchMode; a failed assignment for a session run ends the
    suspended process and reports a start failure; never resume an unadmittable run.
  - R8-7 not a defect in the mechanism; fix the overstated 455 S6 comment, note the residual.
  - R8-8 (a) compute the allowed set once per session behind a lock / computing flag, keep Git's
    `ls-remote --get-url`; (b) not a defect.
  - R1-1 bounded wait for the client to close instead of `FlushFileBuffers`, plus the label; no
    worker cap.
  - R1-3 retry the next instance 5 x 200 ms watching stop; an exited accept thread = no server,
    restart with a new name.
  - R1-4 wipe the environment block and token strings after `CreateProcessW`.
  - R2-1 `GcOwnedHere` TRUE when the volume lacks `FILE_PERSISTENT_ACLS`.
  - R2-3 delete only left copies that read successfully.
  - R2-4 with a known NT status, busy only on `STATUS_DELETE_PENDING`; other access-denied fails
    at once with the reason.
  - R2-5 "not remembered: <reason>" in the run's outcome (new string); store unreadable at
    question time -> no Remember.
  - R2-6 edit in place, keep Created / Extra, clear refused only with a new secret, path shown
    read-only.
  - R2-7 refuse a write above the read limit.
  - R2-8 (a) `srrLeftAtTemp` reported as done; (b) after a finished write remove
    `<store>~RF*.TMP` plain files older than the store read before the write, under the lock;
    `salsafereplace.h` unchanged.
  - R2-9 documentation only.
- **Security before readability (maintainer, 2026-12-08)** - the stderr command-echo redaction
  (review round 15): security before readability is the main approach; the fix converges to a
  final solution and stops trying to keep echoed command text readable at the cost of
  regressions. The simplest rule that never leaks: when a stderr line carries a shell's echo
  marker (`: -c: line <n>:`, `: line <n>:` with a `$0` that is not a script's path with a
  folder and not a placeholder) its `$0` part is hidden AND every earlier line of the same
  stream back to the step's start, except only the lines of Git's own unambiguous form
  (`fatal:` / `error:` / `warning:` / `hint:` / `remote:`, progress lines, ref updates,
  `From ` / `To ` lines) - no line-number exactness, no echo-pair undo, no "the last line holds
  the failed word" inference, no 64-line cap. A pending quoted phrase from Git's own
  `error:` / `fatal:` / `warning:` line hides up to its end text or the next Git-own line, no cap
  (implemented, round 15, in the stricter form of review round 14: up to its end text or a
  shell's echo marker - a line of Git's own form inside the quoted command, a here-document's
  `fatal: ...`, does not end it: ending there leaked 21 measured cases). A CR before a marker
  belongs to `$0`. Over-hiding of a program's own output or of a hook's lint output before such
  an echo is the accepted cost. Readability exceptions stay only where there is positive proof:
  a script's path with a folder separator, a placeholder `$0` (`--`, `-`, `_`), Git's own lines,
  the other stream, the step's start. Code that existed only to keep echoed text readable is
  deleted. Ordinary Git errors without a shell echo marker (pathspec, a rejected push, a missing
  repository, `Permission denied (publickey)`, `Could not resolve host`, merge conflicts, ssh's
  configuration errors under a path with a folder) stay readable.
