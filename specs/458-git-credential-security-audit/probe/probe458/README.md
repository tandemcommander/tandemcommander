# probe458 - the GUI rows of feature 458

`probe458.ps1` drives the rows of [`../ROWS.md`](../ROWS.md) in the running program on the hidden
desktop: the sign-in question, the Sign In dialog, the Passwords page, the progress window, the Git
window's close, background fetches. The rules already covered by the seam tests (`../g4`, `../g5`,
`../chan458`, `../store458`) are not repeated; a row is driven here when ROWS.md asks for the
window's behaviour.

Output: exactly one line per row, `ROW <id> PASS|FAIL|NOT DRIVEN <detail>`, then
`TOTAL pass=<n> fail=<n> notdriven=<n>`. Every other line starts with `# `.

## Files

| File | What it is |
|------|------------|
| `probe458.ps1` | the probe (PowerShell 5.1; dot-sources `specs/098-long-path-overruns/probe/fix_probe_lib.ps1` and `specs/449-git-client-plugin/probe/gc_probe_lib.ps1`) |
| `srv458.py` | one local HTTP server, started per row: `git` (smart HTTP through `git http-backend`, Basic auth, password read from a file), `gitopen`, `401`, `401then403`, `redir`. It logs one line per request with the password's length only, never the password |
| `hangpipe.ps1` | a named pipe that accepts clients and never answers (a credential helper's file or a system Git configuration that hangs) |
| `../../evidence/R5/sshsrv.py` | the audit's SSH server (paramiko): refuses every sign-in, logs every attempt (used unchanged) |
| `shots/` | screenshots written by G4-R5-2, G4-https-bg, G3-R2-5b, G3-R2-2, G5-R8-1, R4-V3-1 and R4-V3-3 (created at run time) |

## Prerequisites

- a build of the program; a **Debug** build for G2-R7-3 (the unload line is `_DEBUG` only);
- Python on `PATH` (not the WindowsApps stub); `paramiko` for the SSH rows (G1-R5-5, G4-*, G5-R7-4,
  G5-R8-1, R4-V3-1 - else NOT DRIVEN);
- for R4-V3-1 `tcgitaskpass.exe` next to the plug-in (`<Exe dir>\plugins\gitclient`) and no
  `tcgitaskpass.exe.tc458-aside` there (else NOT DRIVEN);
- Git for Windows with `ssh-keyscan.exe` in `usr\bin` and `git lfs` (G4-R8-2, else NOT DRIVEN);
- free ports 127.0.0.1:18458-18464 and 22458, and 127.0.0.2:18462; 127.0.0.1:80 for G1-R3-1 (else
  NOT DRIVEN);
- no `tandemcommander.exe` running (the probe refuses with exit 99);
- for G3-R2-2 the portable edition (`build.cmd portable`) passed as `-PortableExe`.

## Running it

Only through the hidden-desktop runner (the library refuses any other desktop, exit 3), from the
repository root, with the PowerShell tool. The full run takes about 30 minutes - longer than the
tool's 10-minute limit - so start it with `run_in_background: true`:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools\run_on_hidden_desktop.ps1 -WaitSeconds 4800 -Log specs\458-git-credential-security-audit\probe\probe458\result_probe458.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File D:\Projects\tandemcommander\specs\458-git-credential-security-audit\probe\probe458\probe458.ps1 -Exe D:\Projects\tandemcommander\build\tandemcommander\Debug_x64\tandemcommander.exe -PortableExe D:\Projects\tandemcommander\build\tandemcommander\Debug_x64_portable\tandemcommander.exe -MaxMinutes 75"
```

A subset fits into one foreground call (PowerShell tool `timeout` 600000) when its rows are short:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools\run_on_hidden_desktop.ps1 -WaitSeconds 560 -Log specs\458-git-credential-security-audit\probe\probe458\result_g1.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File D:\Projects\tandemcommander\specs\458-git-credential-security-audit\probe\probe458\probe458.ps1 -Exe D:\Projects\tandemcommander\build\tandemcommander\Debug_x64\tandemcommander.exe -Rows G1-R3-1,G1-R3-2,G1-R4-10,G1-R5-5 -MaxMinutes 8"
```

`-WaitSeconds` of the runner is the outer guard; `-MaxMinutes` of the probe is its own hard deadline
(rows not started by then are NOT DRIVEN, a running row's waits are cut short and a FAIL it gives
then becomes NOT DRIVEN), and every wait inside has its own timeout. Keep `-MaxMinutes` a few
minutes below `-WaitSeconds` so the probe's `finally` (restores) runs before the runner gives up.

Parameters: `-Exe` (required), `-Rows` (ids, comma or space separated; default all, in ROWS.md
order), `-Log` (a copy of every line), `-MaxMinutes` (default 75), `-PortableExe`, `-ShotDir`.

Long rows: G4-R5-2 and G4-https-bg wait up to 150 s each for the first background fetch; G5-R3-4
runs about 8 minutes (first background fetch, 160 s of the pause, a restart, the next fetch).

## Isolation (CLAUDE.md probe rules)

- **Git configuration and credentials**: the probe's own process environment, which every Git run,
  server and `tandemcommander.exe` it starts inherits, is private: `HOME`, `XDG_CONFIG_HOME` and
  `GIT_CONFIG_GLOBAL` in `%TEMP%\tc458`, `GIT_CONFIG_NOSYSTEM=1`, `GCM_INTERACTIVE=never`,
  `GIT_TERMINAL_PROMPT=0`; `GIT_ASKPASS`, `SSH_ASKPASS(_REQUIRE)`, `TC_GITCLIENT_ASKPASS`,
  `SSH_AUTH_SOCK`, `GIT_SSH(_COMMAND)`, `LC_ALL`, `LANGUAGE`, `GIT_CONFIG_SYSTEM` and the like are
  cleared. Before anything is touched, `git config --list --show-origin` under that environment must
  name only files under `%TEMP%\tc458` and no `credential.helper`, or the probe refuses (exit 97). So
  the program never reads the user's `~/.gitconfig`, `~/.ssh` or the system configuration and never
  reaches Git Credential Manager. (457's `signin.ps1` set only `GIT_CONFIG_GLOBAL` /
  `GIT_CONFIG_NOSYSTEM`; `HOME` and `~/.ssh` stayed the user's.) G5-R7-1c and R1-N1 (review round 3) start the
  program with `GIT_CONFIG_SYSTEM` naming the never-answering pipe instead of `GIT_CONFIG_NOSYSTEM` - nothing
  of the real system configuration is read there either. A *Git program* override in the saved
  configuration (`GitPath`) is deleted for the run (`Set-GcOpt`; restored with the registry): the
  probe tests the Git found on `PATH`.
- **Registry**: `HKCU\Software\Tandem Commander` is exported to `%TEMP%\tc458_backup.reg` before and
  imported after (verified by a second export, SHA-256 equal); the backup file is deleted only when
  equal. If the export itself failed nothing is deleted or imported. A left backup refuses the next
  run (exit 96).
- **The Git Client's store**: the whole folder `%LOCALAPPDATA%\Tandem Commander\Git Client`
  (`credentials.dat`, its lock and any left copy) is renamed to `Git Client.tc458-aside` for the run
  and renamed back at the end (file list and SHA-256 compared, printed as a `#` line); every row
  starts with an empty probe folder. A left aside folder refuses the next run (exit 95).
- **The plug-in's sign-in program** (R4-V3-1): `<Exe dir>\plugins\gitclient\tcgitaskpass.exe` is renamed
  to `tcgitaskpass.exe.tc458-aside` for the row's first fetch and renamed back in the row's `finally`
  (SHA-256 compared); the probe's `finally` renames a left aside file back too, never over an existing
  `tcgitaskpass.exe` (both present: left as they are and said). The row refuses (NOT DRIVEN, nothing
  touched) when the aside name already exists. Do not build while a run with this row is going.
- Servers listen on 127.0.0.1 (one on 127.0.0.2) only; fixtures live in `%TEMP%\tc458` and are
  removed at the end. Test passwords are random per run and never printed (`<PW>` if one would be).
- Only processes this probe started are closed or ended, by their process objects (a reused pid is
  never taken) and their descendants.
- No real keyboard, clipboard or wallpaper: everything is window messages.

## What each row checks

| Row | Drives | PASS when |
|-----|--------|-----------|
| G1-R3-1 | store mode; remote `http://127.0.0.1:80/x.git` (default port written out), authenticating `git` server on port 80; fetch, answer the question | no not-a-remote warning; the store holds `http://127.0.0.1:80 probeuser`; the next fetch asks nothing; both fetches arrive |
| G1-R3-2 | remote `https://User%40Corp.com@127.0.0.1:18459/x.git` (nothing contacted); Sign In, Enter Password, then Remove Password | details say `User@Corp.com`, not `%40`; the form's user field is `User@Corp.com`; the store gets that user; Remove empties it |
| G1-R4-10 | only remote `bad` = `https://example.com/a%0Ab.git` (set by `git config`); Sign In | details carry the control-character text; Enter and Remove disabled |
| G1-R5-5 | SSH server on 22458, empty `known_hosts`; fetch | the "Unknown SSH Host" question has no not-a-remote warning |
| G4-R8-2 | LFS clone whose `lfs.url` is the SSH server; Pull, Cancel each question | exactly 1 question; the job ended before the lock is judged; no `index.lock`; a later `git reset -q` and `git switch -c` work (`switch -c` alone never takes the lock); no empty password at the server |
| G4-R5-1 | blobless clone (`--filter=blob:none`), origin = SSH; Check Out `other` | 1 question without the warning; no empty password; no `index.lock` |
| G4-R5-2 | the same clone with `core.sshCommand ssh`; background fetch every minute | the background fetch reaches the server with no question and no empty password; screenshot of the band in `shots/` |
| G4-R5-5 | private `~/.ssh/config` alias `g4alias` -> 127.0.0.1:22458; origin `g4alias:repo.git`; fetch | the question has no not-a-remote warning |
| G4-R5-6 | a merge conflict; `merge.tool` whose command dumps `env`; Merge Tool | the tool's environment has none of `SSH_ASKPASS_REQUIRE=force`, `LC_ALL=C`, `LANGUAGE=C` |
| G4-https-bg | Git's setup mode; 401 server; background fetch every minute | no question; Git's `could not read Username for 'http://127.0.0.1:18460'` in the command log; band screenshot |
| G2-R5-4 | `core.sshCommand` = a script that starts `$SSH_ASKPASS` (a FIDO-style confirm), kills it after 3 s, then serves the fetch with `git upload-pack` | the question closes within 1 s of the askpass client's death (before the ssh command goes on); the fetch arrives; no failure view; (review round 6) the notice names no server: title `Sign In`, lead `The server asks:` - never `Sign In to The server` / `The server The server asks:` (`QWordingBad`) |
| G2-R1-2 | - | NOT DRIVEN: needs an elevated program and a second non-elevated shell (person) |
| G2-R7-3 | Debug build; own DBWIN capture (self-tested); the question queued while the Git window's menu is open (`SC_KEYMENU`); (A) `WM_CLOSE` in the menu (a posted `SC_CLOSE` is dropped there), the R7-4 box answered Yes, the question cancelled after the menu, program exited; (B) program exited in the menu, the force-unload box answered Yes; the Debug heap's leak box answered OK and reported | both parts end; no `sign-in requests still alive at unload` line from the program; NOT DRIVEN when not Debug, when DBWIN is held by another debugger, or when menu mode was not reached |
| G3-R2-5a | Git's setup mode; an undecryptable `credentials.dat`; fetch | the question has no Remember box and shows `Not remembered:`; the file is untouched |
| G3-R2-5b | store mode; (1) the lock file made inaccessible while the question shows, right answer; (2) a refused stored password with the lock inaccessible | (1) the fetch arrives and the note says `Not remembered: ... .lock`; (2) the note keeps the refusal and adds `Not remembered` |
| G3-R2-6a | a stored entry (refused, 3 days old, an unknown `futurekey458=` line); Options > Passwords > Edit, user changed, password empty; then Edit with a new password | the record keeps created / last used / refused / the unknown line and changes the user; a new password clears refused |
| G3-R2-6b | a path entry `org/repo.git`; Edit | the Server field reads `https://git458.example/org/repo.git` and is read-only; saving keeps the path |
| G3-R3-7 | store mode, `credential.useHttpPath`; a refused path entry; two fetches | the store marks the path entry refused; a question says "was refused by the server" |
| G3-R2-2 | `-PortableExe` copy in `%TEMP%\tc458\portable`; a 457-named `credentials-<SID>.dat` | (1) adopted: the page names `credentials-<SID>-<16 hex>.dat`, the entry is listed, the old file is gone (checked right after part 1); (2) an undecryptable old file stays byte for byte and the page is empty; (review round 6) in both parts the store file's line shows the whole path: `Fit458::Measure` measures the static's text with the static's own DrawText flags (`DT_EDITCONTROL` only with `SS_EDITCONTROL`) and the form's font in its client rectangle - `fits=1` when no word runs past the right edge and every line fits the height. NOT DRIVEN without `-PortableExe` |
| G5-R7-1a | Git's setup mode; `credential.helper` = `store --file=//./pipe/tc458hang` (never answers); Sign In | the Git window answers `WM_NULL` every second; the waiting box shows within 3 s and closes at 25-40 s; the details say "did not answer within 30 seconds" |
| G5-R7-1b | `credential.helper` = `!sh -c 'sleep 60'`; Sign In > Enter Password > OK | the window answers throughout; the waiting box is still there after 10 s; its Cancel closes it within 3 s; no error window; no `sleep.exe` of the helper left |
| G5-R7-1c | control: `GIT_CONFIG_SYSTEM` = a file naming helper `probe458sys`, Options before and after *Detect Again*; then the program started with `GIT_CONFIG_SYSTEM` = a pipe that answers an empty configuration until the Git Client detected its Git (Options, *Detect Again*) and never answers after; Options of the Git Client from the main window's plug-in menu (`7001 + index`) | the main window answers no `WM_NULL` until the page shows; it shows within about 16 s with "did not answer within 10 seconds"; (review round 3) the control's first opening names `probe458sys` and the hang run's page says the limit exactly once |
| G5-R7-2 | a diff window open; Options open, then a fetch that asks; Options closed | no question inside Options (deferred, rule 143); once it shows, every other visible window of the Git window's thread (diff window included) is disabled; all enabled again after Cancel |
| G5-R7-4 | a clone over SSH, its question open; close the Git window | the "An operation is running" box comes; after Yes the window stays until the cancelled clone ends, then closes; the clone's folder is removed |
| G5-R8-1 | a clone over SSH; Cancel its question; the run's window opened by the band's *Details* when the quick run made none (review round 3) | the folder is removed and the note says so |
| G5-R8-6 | store mode, a refused stored password -> failure view with Sign In...; output shown; window 200 px taller | Close moves >= 150 px and Sign In... moves with it (within 3 px) |
| G5-R3-8 | remote on 127.0.0.1:18461 redirecting to a 401 server on 127.0.0.2; once in Git's setup mode, once in store mode | the question warns that 127.0.0.2 is not a server of the remotes, offers no Remember box and no "The Git Client will keep it" line |
| R1-V1-4 | Debug; `GC458_FAILASYNCFILE` (the count of failing `GcAsync` calls, written once the window shows the repository); Stage All, the band's Details, Refresh, History, close | the fault consumed; not busy; the run's view says the system's text of error 8; Refresh ends; History has rows; the window closes at once |
| R1-N1 | Debug; `GIT_CONFIG_SYSTEM` = the hang pipe (answers until the Sign In is asked for), `GC458_LIMITMS=8000`; Sign In, then `CM_CLOSETAB` posted while its remote reads wait | the tab closed, no Sign In dialog, the window answers throughout |
| R2-ASYNC | Debug; `GC458_FAILASYNCFILE`; the older commit selected, Reset to a commit, its form answered OK; the error band's Details | no question after the form; the Details say the system's text of error 8; the window answers, not busy (View a file / Jump To: the seam `g4/async.cpp`) |
| G5-R3-4 | store mode; a stored password the server answers 403; background fetch every minute | exactly one request with the password over about 4.5 minutes; after a restart a new one comes |
| R4-V3-1 | (review round 4, V3-1) `tcgitaskpass.exe` renamed aside; remote = the SSH server, `core.sshCommand ssh`; Fetch; the progress window's texts (or, for a band-only failure, the band's *Details*); then the file renamed back and Fetch again, its question cancelled | first fetch: no question, no connection and no empty password at the server, the window says `tcgitaskpass.exe is missing`; the file back byte for byte; the second fetch shows a sign-in question (the background fetch: seam `../r4/fixture.sh v31bg`) whose wording is natural (review round 6: the server's keyboard-interactive question names no server - no `Sign In to The server`, no `The server The server`) |
| R4-V3-3 | (review round 4, V3-3) one conflicted `f.txt`, `merge.tool=slow` with `mergetool.slow.cmd=sleep 30`, `mergetool.prompt=false`, an untracked `f_BASE_99999.txt` made before; `f.txt` selected, Merge Tool (`CM_MERGETOOL`), Cancel in the progress window once the tool's `sleep.exe` runs and at least 4 s after the command (Git for Windows' `sleep.exe` is not in the program's process tree: found by its start time) | at Cancel the tool runs and Git's temporary files exist (>= 3); the run ends within 15 s of Cancel; no `sleep.exe` of the tool left; the note says `The merge tool was stopped. The files are still in conflict.`; no `f_(BASE\|LOCAL\|REMOTE\|BACKUP)_<n>.txt` left; `f_BASE_99999.txt` kept byte for byte; `git status` shows `UU f.txt` |

## Not driven by this probe (person steps)

- G2-R1-2 - elevation plus a second shell.
- G3-R2-2 - only with `-PortableExe`; the FAT stick and the second computer variants of ROWS.md
  remain a person's.
- Conditional NOT DRIVEN lines name their reason: port 80 or another port taken, no Python /
  paramiko / git-lfs, a Release build or DBWIN unavailable (G2-R7-3), menu mode not reached.
