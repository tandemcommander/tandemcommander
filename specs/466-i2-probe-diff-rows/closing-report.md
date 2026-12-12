# Closing report - 466-i2-probe-diff-rows
Backlog item: git-client-probe-449-i2-staging-one-line-and-discarding-hunk - Git Client probe 449 I2: staging one line and discarding hunk 2 in the diff window fail since 455/458 (probe or product?)
Outcome: closed

## What changed

Probes only (`git diff main -- src` empty; no build input changed). The product is right: the diff
window stages / discards exactly the row clicked - paint, hit test (`RowAt`) and the `TcGit.RowH`
seam all use the live `RowH()` of `gcdiffwnd.cpp`.

- `specs/449-git-client-plugin/probe/gc_probe_lib.ps1`: `Set-GcProbeEnv [-PinDiff]` - deletes the
  tester's `GITCLIENT` OpenTabs / OpenTabsActive and `Options\GitPath` for the run (throws when
  OpenTabs is still there); `-PinDiff` writes DiffContext 3, DiffSideBySide 0, DiffIgnoreWhitespace 0,
  DiffShowWhitespace 0, DiffTabWidth 4 and deletes `Window\DiffPlace`. The whole key is restored after
  the run.
- `probe_i2.ps1`: row height measured by a click scan on every diff window (row ROWH: measured =
  seam); selection count and a row map checked before any stage / unstage / discard is posted (else
  the row fails `probe: ... - nothing posted`, UNDO `not run`); `-PreSet none|ctx2|sbs|ws|place|tabs`
  (a tester's setting written before the environment is set; `tabs` = a decoy repository checked by
  row DECOY, tab count 1 at the start and the end), `-RowHSkew <px>` (negative control); DISCARD-RENAME
  setup race fixed (refresh wait, retries; fails without acting when the lists never refresh).
- `probe_i1.ps1`, `probe_i3.ps1`, `probe_i4.ps1`, `specs/457-git-sign-in-credentials/probe/flicker.ps1`:
  call `Set-GcProbeEnv`. All of them (and 466's diag scripts) keep the key backup unless the restore
  is identical.
- `specs/466-i2-probe-diff-rows/probe/`: diagnostic scripts (`diag_rows466.ps1`, `diag_ctx466.ps1`),
  `run_variants466.ps1`, `control_old466.ps1` (main's probe with the saved tabs removed; its key
  export is deleted once the restore is identical), results.

## Measurements (before / after, commands)

Before (main 37a59df4, Debug x64, hidden desktop): full I2 0 FAIL under defaults; the old probe with
DiffContext 2 (`diag_ctx466.ps1 -Ctx 2`) reproduces 461's LINE-PLUS / LINE-MINUS byte for byte
(index b834ee9ec3 / bfb94b4d6f) while the product staged exactly the clicked row; 461's DISCARD-HUNK
is explained only by clicks computed with 34 px rows against 22 px rows (150 % vs 100 % scaling) -
not reproducible on the machine's one 96 DPI monitor.

After (`specs/449-git-client-plugin/probe/probe_i2.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe`
on `tools\run_on_hidden_desktop.ps1`): I2 0 FAIL with defaults and with `-PreSet ctx2 | sbs | ws |
place | tabs`; ROWH 19 diff windows 22/22; `-RowHSkew 12` -> LINE-PLUS / LINE-MINUS / DISCARD-HUNK fail
`probe: ... nothing posted`, the fixture untouched; DECOY negative control (set-aside removed) fails
`tabs 2 / 2`; I1, I3, I4 0 FAIL (`result_*_r4.txt`); 457 `flicker.ps1` ran to the end. Every run:
registry restored identical (SHA-256 74295A88...).

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> TOTAL: 0 finding(s).
- `.\build.cmd` -> BUILD SUCCEEDED (no build input changed by the feature).
- saltests: not run - no `src/common` or core change.
- PowerShell parser: 0 errors on all changed scripts (probe_i2 also under PowerShell 5.1).
- Probes: as above; the earlier I1 HISTORY-TIME (1.66 s) and I4 CHERRY-PICK failures were the same on
  main (`control_old466.ps1`) and passed once `GitPath` was set aside - covered by the existing Inbox
  item `git-client-gui-probes-of-449-451-and-452-fail-rows-on-the` and the new GitPath item.
- `bin/backlog.sh check` -> TOTAL: 0.

## Reviews (findings and what was done)

Four independent refute-first reviews, none with a MUST finding (details: `fix-log.md`, *Review*).
1. DECOY vacuous (RestoreTabs 0), diag scripts and saved tabs, unsafe control backup, rename setup
   race, leaked `GitPath` in the real key, an unverifiable claim, ROWH row - all fixed; the leak went
   to the Inbox.
2. control script left its whole-key export (with stored passwords) in `%TEMP%` (severity 4), DECOY
   sampled once, spec wording - fixed; the row-height scan guard reasoned as no change.
3. probes deleted the key backup after a failed restore (severity 4), 457 `flicker.ps1` opened saved
   tabs, DISCARD-RENAME wait result ignored - fixed.
4. only severity 1-2 findings (a failed restore not reflected in the exit code when rows also fail;
   diag scripts exit 0) and more 455b leftovers in the real key - recorded in the Inbox item (the
   maintainer's rule: a round with only severity 1-3 findings closes the run).

## Owed to a person (the lines added to the release checklist)

- `manual-checks-owed-before-the-next-release`: one check - the Git Client diff window at 150 %
  display scaling, one and two monitors: stage one line, discard a hunk; probe I2's row heights equal.
- The person part of `a-git-client-probe-left-its-slow-git-wrapper-as-gitpath-in`: remove the leaked
  `GitPath` (and check `AllowForcePush` and the other 455b values) in the real configuration; delete
  the two `%TEMP%\tc455b_reg_*.reg` exports. The run changed none of the maintainer's settings.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

1. Probes I1-I4 opened the tester's saved Git Client tabs (severity 5) - set aside for the run.
2. I2 DISCARD-RENAME raced SIGNOFF's refresh (severity 3) - refresh wait and retries.

## New Inbox items (slug - title)

- a-git-client-probe-left-its-slow-git-wrapper-as-gitpath-in - A Git Client probe left its slow-git
  wrapper as GitPath in the real configuration
