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
