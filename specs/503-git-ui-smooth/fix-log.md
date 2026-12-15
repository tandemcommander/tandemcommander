# Fix log - 503 smooth Git Client operation feedback

Backlog item `git-client-ui-is-not-smooth-the-progress-window-flickers-and`. HEAD0 `bf4aca21`.

## Maintainer decision

"The fix is tested several times, independently ... repeated measurements of the repaints and of
the visibility timeline before and after the fix, each confirmed by an independent check" - binding:
probe503 three runs before (HEAD and HEAD + seam), three runs after, plus the independent
reviewer's own run.

## Measurement at HEAD (before any change)

Probe `probe/probe503.ps1` (written for this item; fixture as probe 461: bare remote, the window's
clone 'work' through 461's slow ext:: relay or the plain path, the colleague's clone 'other').
Command (PowerShell, from the repository root):

    powershell -File tools\run_on_hidden_desktop.ps1 -Log %TEMP%\tc503work\result_head_r3.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File %TEMP%\tc503work\probe503.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Runs 3 -RepoRoot D:\Projects\tandemcommander"

Result `probe/result_head_before.txt` (18 rows, 3 PASS - BANNER-OFF and the two EXIT rows):
- SHORT run 1 (fast 998 ms, relay 1,112 ms): window 642 / 767 ms, veil 641 / 767 ms (alpha 150
  constant), strip 533 / 673 ms, toolbar locked look the whole operation from 0.04 s, History list
  343 -> 325 px (the strip moves the views). Runs 2-3 SHORT: a probe defect (BANNER-TAB wrote
  `touched_N.txt` into 'other', the pull then refused to overwrite the same untracked name in 'work'
  - the run kept a failure window for 7.9 s); fixed in the probe (`touched_other_N.txt`).
- LONG x3 (6.4 - 6.8 s running): heights constant (no write step lasted 1 s); bar mode switches 2;
  one backward jump of 99 (run 1); phases "Server: Compressing objects" 94 ms, "Resolving deltas"
  187 - 191 ms; percent / detail texts 7.3 - 7.5 changes a second; pixel-marker repaints bar
  19.5 - 20.5 / s, percent and detail 7.3 - 7.5 / s, elapsed 0.9 - 1.0 / s.
- BANNER x3: the stale banner seen before the activation, then 421 - 458 ms after it; views moved
  343 <-> 325 px. BANNER-TAB x3: 411 - 455 ms.
- BANNER-OFF: shown and kept (wanted).

Reachability: every row is a user action of the default configuration (Pull from the toolbar,
returning to the window with AutoRefresh on, switching tabs).

## Accepted analyze findings

C1 / U1 / T1 (LOW): the independent probe run is the review's (step 7); the 461 rows that change by
design are listed below under *Regression*; "linger" = "stays its minimum time".

## Measurement on HEAD + the probe seams (T002 - T003)

The seams of `contracts/smooth-feedback.md` added without changing behaviour: `TcGit.Seam503`,
`TcGit.TbLocked`, `TcGit.Stale` on the Git window (UpdateLock), `TcGit.PwPaint` / `TcGit.PwScreen`
on the progress window (every control and the dialog counted; "screen" = painted without an
off-screen buffer). Three separate probe processes, one run each:

    foreach ($n in 1..3) { powershell -File tools\run_on_hidden_desktop.ps1 -Log "specs\503-git-ui-smooth\probe\result_before_seam_$n.txt" -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\503-git-ui-smooth\probe\probe503.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Runs 1 -Tag _before_seam_$n" }

Results `probe/result_before_seam_{1,2,3}.txt`, each 8 rows, 3 PASS / 5 FAIL (exit code 5 = the
FAIL rows), registry restored identical (SHA-256 5963B8BA...):

| row | run 1 | run 2 | run 3 |
|---|---|---|---|
| SHORT fast: lock / window / veil / strip / toolbar look | 1,045 / 699 / 699 / 591 / 1,045 ms | 1,095 / 734 / 749 / 641 / 1,095 | 945 / 599 / 599 / 488 / 945 |
| SHORT relay | 1,207 / 878 / 878 / 783 / 1,207 | 1,225 / 867 / 867 / 773 / 1,225 | 1,089 / 755 / 755 / 644 / 1,089 |
| SHORT list heights | 343 -> 325 (all) | | |
| LONG: back jumps, short inner phases | 1 (max 98), 1 ("Server: Compressing objects" 62 ms) | 0, 0 | 0, 0 |
| LONG: percent / detail changes/s | 7.2 / 7.2 | 7.0 / 7.0 | 7.2 / 7.2 |
| LONG: paints/s, straight to the screen/s | 38.3 / 38.3 | 37.4 / 37.4 | 37.8 / 37.8 |
| BANNER: after activation | 502 ms | 518 ms | 444 ms |
| BANNER-TAB | 484 ms | 455 ms | 394 ms |
| BANNER-OFF | PASS (kept 4 s) | PASS | PASS |

Every paint of the window is made straight to the screen (38 a second while the bar moves); the
toolbar greys at 0.04 - 0.06 s, long before the veil (0.39 s); the veil's opacity is one step (150).
The `TcGit.Stale` seam is written only by the run timer (UpdateLock): with nothing running it is
stale - it is written by UpdateBanner too from the fix on (probe seam only).

## The fix (T004 - T012)

- Pure rules (`src/common/salgitprogress.h`, 461 block): `SALGIT_STRIP_DELAY_MS` 400 -> 300,
  `SALGIT_MIN_SHOWN_MS` 1000, `SALGIT_PHASE_DWELL_MS` 800, `SALGIT_NUMBER_PACE_MS` 250, the veil
  fades 150 / 200 ms; `CSalGitPaced<T>` (a value shown at most every N ms, an urgent one at once),
  `SalGitPhaseBand` / `SalGitOverallPercent` (each phase owns a band of the overall bar - one bar
  0-100 for a whole step, never back), `CSalGitBarPace` (monotonic within a step, resets on a new
  step, a stop / an indeterminate phase passes), `CSalGitShowHold` (shown at least 1 s),
  `SalGitLingerMs`, `SalGitFadeAlpha`.
- Tests: `src/saltests/git503_tests.inc` (`TestGit503`: pace, bands, monotonic bar, hold, fade),
  included from saltests.cpp after git460. tasks.md named it `TestGitSmooth503` inside
  saltests.cpp; it follows the project's one-file-per-feature `.inc` pattern instead. The 451
  strip test moved to 10299 / 10300 ms (the new delay).
- Progress window (`gcprogress.cpp`): every static and the bar paint into an off-screen buffer
  (`CGcBuffer`), the dialog's background too (WM_ERASEBKGND does nothing); a static's WM_SETTEXT no
  longer paints at once (redraw off around it, one invalidate); the bar's range is set once, its
  position only when it changes; Layout invalidates only what moved and keeps the note line while a
  write step exists (FR-007); the run's shown phase / detail / percent / bar go through the pace
  (`GcRunPace`) - window, strip and taskbar show the same numbers (FR-006); urgent: stopping, a
  wait window, waiting for the background download, the end.
- Quick operation (US2): a window shown less than 1 s after a clean success stays as "finished"
  (heading of success, bar full, disabled) until it has been shown 1 s (`CGcFrame::PwLinger`,
  `EndLingers`; destroyed earlier when its tab closes, the frame is minimised or another operation
  starts; in a modal loop it is hidden and destroyed afterwards). The lock ends exactly as before
  (461's rule) - only the look lingers. `HoldRun` no longer hides the window (it did before the
  auto-close; now `GcNoteQuestion` hides the asking run's window, so a question is still never
  under it - 461's R5).
- Veil (`gcveil.*`): fades in 150 ms and out 200 ms (timer, `SalGitFadeAlpha`; HC full alpha 170),
  stays at least 1 s (`VeilHold`), lets the mouse through (HTTRANSPARENT) once the lock ended;
  `LockShown` = the veil is shown, and the toolbar / commit bar take their locked look from it
  (`CmdEnabled(id, look=true)`) - the commands themselves keep the lock's rule.
- Strip: appears at 0.3 s, held 1 s with "finished" after a success, and lies over the views of the
  locked active tab instead of moving them (`StripOverlay`, WS_CLIPSIBLINGS on the details view,
  raised to the top after Layout).
- Banner (US3): with AutoRefresh on the stale banner is not shown; the view is read again when the
  Git window or a progress window is activated (`RefreshStaleOnActivate`). With AutoRefresh off, and
  after "Stop reading" (`StaleAsk`), the banner stays as before.

## Measurement after the fix (T013)

Three separate probe processes, one run each (same command as above with `-Tag _after_N`; the
hidden-desktop logs kept as `probe/result_after_{1,2,3}.txt`), each 8 / 8 PASS, registry restored
identical:

| row | run 1 | run 2 | run 3 |
|---|---|---|---|
| SHORT fast: lock / window / veil / strip / toolbar look | 943 / 1,081 / 1,286 / 1,081 / 1,081 ms | 955 / 1,098 / 1,177 / 1,098 / 973 | 1,036 / 1,084 / 1,288 / 1,084 / 1,084 |
| SHORT relay | 1,085 / 1,083 / 1,178 / 1,083 / 975 | 1,103 / 1,072 / 1,275 / 1,072 / 1,072 | 1,073 / 1,086 / 1,292 / 1,086 / 1,086 |
| veil alpha | ramps 0 -> 150 -> 0 in 15 - 23 steps | same | same |
| SHORT list heights | [343] constant | [343] | [343] |
| LONG: heights, back jumps | [290] constant, 0 | [290], 0 | [290], 0 |
| LONG: shortest phase | 456 ms (Working...) | 392 ms (Merging...) | 455 ms (Merging...) |
| LONG: percent / detail changes/s | 2.5 / 2.5 | 2.6 / 2.6 | 2.5 / 2.5 |
| LONG: paints/s, straight to the screen/s | 25.3 / 0.4 | 25.8 / 0.5 | 26.2 / 0.4 |
| BANNER / BANNER-TAB | none, stale 0 at the end | none | none |
| BANNER-OFF | kept 3,996 ms (wanted) | 3,993 ms | 3,994 ms |

(The phases seen shorter than 0.8 s are the first "Working..." - its dwell runs from the run's
start, the window appears only at 0.4 s - and the last "Merging..." - the end is urgent by FR-005;
every inner phase stays >= 0.8 s.) The paints still made
straight to the screen (0.4 - 0.5 a second) are the push buttons (state change at the end, the
first paint); FR-001 covers texts, bar and background.

Attempts on the way: `probe/result_try1_no_linger.txt` (6 / 8: the window was 599 / 693 ms -
`HoldRun` hid it before `AckRun` could keep it; moved the hide to `GcNoteQuestion`),
`probe/result_try2.txt` (8 / 8).

Visual check (`-Only SHOT`, `probe/result_after_shots.txt`, 3 / 3 PASS): every control of a running
window is painted (colours per control 15 - 80, none blank), `shot_running.png`; the lingering
window reads "Pull finished.", disabled, `shot_linger.png`.

## Negative control of the rules

`probe/neg_rules.py` builds `probe/neg_harness/main.cpp` with copies of the header and the tests
in %TEMP% and mutates the rules; the result `probe/result_neg_rules.txt`: the harness alone 66
checks 0 failed; "bar may go back" 2 failed, "no pace" 4, "no hold" 2, "strip at 0.4 s" 1, "bands
overlap" 12 - every mutation is caught. The probe's own negative control is the "before" above:
the same probe on the seam build fails 5 rows in each of three runs.

## Regression probes

- 461 (`specs/461-git-progress-autoclose/probe/probe461.ps1 -Tag _503regress`, all sessions,
  `probe/result_regress_461.txt`): 65 PASS, 0 FAIL, 4 NOT DRIVEN (the same real-pointer / keyboard /
  icon-look rows as 461's own runs). The 461 runs are longer than 1.3 s, so its "window gone
  within 0.15 s of the last git exit" rows are unaffected by the linger.
- 457 flicker (`specs/457-git-sign-in-credentials/probe/flicker.ps1`,
  `probe/result_regress_457_flicker.txt`): after a failed pull no control repaints in 3.5 s, 0
  WinEvents over 8 s with the pointer away and over the window - as 457's result after its fix.

## Checks

- `python tools/check_encoding.py --strict`: TOTAL: 0 finding(s).
- `.\build.cmd`: BUILD SUCCEEDED (exit 0).
- saltests: 659853 checks, 0 failed.

## Findings fixed on the way (severity <= 5)

- (1) `gcframe.cpp` WM_DESTROY left the window props of 461 (`TcGit.ProgressHwnd`, ...) on the
  destroyed window; removed there together with the new 503 props (seam commit 903b3a38).
- (3) "Stop reading" (CM_B_STOPREADS) relied on the stale banner to say the view is no longer
  updated; with the AutoRefresh rule it would have vanished - `StaleAsk` keeps it for that case.

## Review

### Review 1 (refute-first, independent agent, commit d687f02a)

No MUST. Its own probe503 run on the hidden desktop: 8 / 8 PASS, values inside the *after* table
(window 1,080 - 1,101 ms, veil 1,284 - 1,290 ms with ramps, lists [343], back jumps 0, 2.6 changes
a second, 25.8 paints a second, 0.5 straight to the screen) - the maintainer's independent
confirmation. Its own negative control: the harness with 3 more mutations (urgent ignored, no
minimum window time, the fade jumping to its goal) - all caught (1, 1, 3 failed); a second shot
120 ms later showed the lingering window "finished". Callers checked: `CmdEnabled`, `AckRun` /
`HoldRun` / `GcNoteQuestion`, `EndOp` and Undo, the diff windows' veils, the lingering window's
ownership.

- SHOULD 1 (severity 2, fixed): a strip held after a failure or a cancel kept showing it with its
  buttons once the user had closed it (`StripRun` gone - *Details* then opened the window's own
  stale error text); the window's own error closed within the second went only at its end. Now
  only a success the strip showed is held ("finished"); anything else the user closes goes at once
  (`UpdateProgressStrip`).
- SHOULD 2 (severity 2, fixed): `shot_linger.png` showed the running state - the shot was taken
  right at the unlock, before the window's repaint, and the row checked only texts. The SHOT row
  now waits for the "finished" text and 120 ms, and checks the pixels (the bar full at 10 % and 90 %
  of its width) and that the window is still there; re-run `probe/result_review1_shots.txt` 3 / 3
  PASS, the new shot shows "Pull finished.", the bar full, the buttons unavailable.
- NOTE (fixed): the lingering window was disabled but its *Show Output* button was drawn as
  available - `Linger()` now disables the buttons too (the SHOT row checks it).
- NOTE (spec wording): the strip held after the unlock lies over the views for up to its 1 s hold;
  they are still under the veil then (its hold ends no earlier, then it fades 200 ms - measured
  strip end 1.47 - 1.51 s, veil end 1.58 - 1.73 s). The clarification now says "never covered once
  the veil is gone".
- NOTE (recorded): the LONG row's "straight to the screen > 0.5 a second" threshold equals the
  measured 0.4 - 0.5 (push buttons) - no margin; the threshold was set before the fix from the
  spec (texts, bar, background buffered) and is not moved after seeing the numbers.
- NOTE (recorded): BANNER-TAB does not check that the other tab really went stale (the seam
  follows the active tab); the same steps made the banner every time before the fix.
- NOTE (recorded): themes are not measured (one theme on the hidden desktop) - the release
  checklist line of T014; `WM_SETREDRAW` around a static's text: phase announcements go through
  `Announce`, unchanged.

After the fixes: build succeeded, saltests 659853 / 0, probe503 full run
`probe/result_after_review1.txt` 8 / 8 PASS (window 1,081 / 1,084 ms, lists [343], back jumps 0),
probe 461 again `probe/result_regress_461_review1.txt` 65 PASS / 0 FAIL.

### Review 2 (refute-first, independent agent, commit 69a1d828)

No MUST. Its own probe503 run 8 / 8 PASS (window 1,084 - 1,094 ms, veil 1,273 - 1,282 ms, lists
[343], back jumps 0, 2.6 changes a second, 26.1 paints a second, 0.5 straight to the screen) and
`-Only SHOT` 3 / 3 PASS - the second independent confirmation. It drove review 1's SHOULD 1 path
with its own probe (a pull failing at 0.5 s on an untracked-file clash, the window closed by Close
or WM_CLOSE): the strip went from failed to hidden in 40 - 50 ms, 4 / 4 PASS.

- SHOULD (reviewer: severity 3; the run takes it as 4 - a regression of 451's "Updating files:
  45%" on a branch switch, a frequent action, against FR-013 - and fixes it): the fixed phase bands
  assumed every step runs Git's whole fetch sequence once - a branch switch's "Updating files"
  read 92 - 96 %, an LFS upload filled the bar before the pack upload, a filter after the files
  sat at 100 %, `fetch --all`'s second remote stayed at ~90 %. Now `CSalGitBarPace` works per
  activity: the ordered pack phases count from the first one seen (its band start is 0 %), an
  earlier pack phase again starts the next sequence, every other activity (LFS, filtering,
  rebasing, refreshing) starts again from 0 % (never the activity bar), an unknown phase moves the
  bar only as the step's first. FR-004 says so now. saltests +24 checks (switch 0 / 45 / 100,
  filter after the files, `fetch --all`, push with LFS, a late first phase, unknown phases);
  negative control +2 mutations ("bands from 0 % always" 5 failed, "no new pack sequence" 2
  failed), `probe/result_neg_rules.txt` 8 / 8 OK.
- NOTE 2 (severity 1, fixed): `CGcVeil::Place` set `Blocking` on every call, so a Layout during the
  held second made the veil eat clicks until the next lock tick (~100 ms); now only when the veil
  comes.
- NOTE 1 (recorded, by design): after a quick success the toolbar keeps its locked look while the
  veil is held (up to ~1 s), and the toolbar ignores clicks on a disabled button - FR-010 (the
  look follows the veil, no grey flash) chosen over clicks in that second; menus and keys work.

After the fixes: build succeeded, saltests 659877 / 0, probe503 full run
`probe/result_after_review2.txt` 8 / 8 PASS (window 1,071 / 1,081 ms, lists [343], back jumps 0),
probe 461 `probe/result_regress_461_review2.txt` 65 PASS / 0 FAIL.

### Review 3 (refute-first, independent agent, commit fb54334c)

No MUST, no SHOULD. Its own probe503 run 8 / 8 PASS (window 1,078 - 1,095 ms, veil 1,297 - 1,298
ms with fades, lists [343], back jumps 0, 2.5 changes a second, 26.3 paints a second, 0.4 straight
to the screen) - the third independent confirmation. It traced Git 2.51.1 / git-lfs 3.7.1 output
through `SalGitProgressForStatus` and `CSalGitBarPace`: clone, push, pull (merge), branch switch
fill the bar without a back jump; the server flag only on `remote:` lines, phases in band order;
never back to the activity bar inside a step. Its control: `git503_tests.inc` against fb54334c~1's
header fails 16 of 90 checks (all review 2's), against HEAD 0.

- NOTE 1 (severity 2) -> Inbox `git-client-progress-bar-jumps-back-to-0-when-an-lfs-filter`: LFS
  repositories (Updating files 100 % -> Filtering content 1 %) and a one-step rebasing pull still
  see one back jump - FR-004's exception of review 2.
- NOTE 2 (severity 1, recorded): `git fetch --all --progress` prints no progress (its children run
  without `--progress`), so review 2's `fetch --all` case does not occur; the restart rule stays
  for other multi-pack sequences.
- NOTE 3 (severity 1) -> Inbox `git-client-progress-window-shows-its-first-phase-text-only`: the
  first phase text is seen ~0.5 s (its dwell counts from the run's start, the window appears at
  0.3 - 0.4 s).

Only severity 1-2 findings: by the maintainer's rule (a round with only severity 1-3 findings goes
to the Inbox) the run closes.

## Decisions of the run

- The note line is reserved while a write step exists (FR-007). A 451 UX review had disliked an
  empty band under the bar; FR-007 (no resize during a run) takes precedence, and the band is
  there only for operations that write.
- 461's lock ending is unchanged; the window's lingering "finished" look and the veil's hold are
  visual only (the veil lets the mouse through after the unlock).
