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

## Findings fixed on the way

## Review

## Translations
