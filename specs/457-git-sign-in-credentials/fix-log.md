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

## Translations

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

