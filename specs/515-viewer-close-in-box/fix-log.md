# Fix log - 515 viewer-close-in-box

Backlog item `heap-corruption-after-f3-on-a-32-000-character-path` (severity 7, area viewer).
HEAD0 = d19cf856. Branch `515-viewer-close-in-box`.

## Maintainer decisions

1. The item is never split - binding (the feature is one unit).
2. Ten fix attempts / ten review rounds - a decision about how a run works (SKILL.md step 3.0):
   not followed as a decision of the item; the run follows the same numbers anyway, from the
   maintainer's instructions for the batch of 2026-12-20.

## Measurements before the fix (step 3)

Fixture: `%TEMP%\tchc`, a chain of 100-character folders so that the full path has exactly L
characters, a 50-character file name, the text of the item's test (a line `relpath=...` of about
L characters) - probe `probe/hcf3_probe.ps1` (hidden desktop, registry backed up and restored,
identical SHA-256 each run).

1. Local machine (ACP 1250, `LongPathsEnabled` 1), Debug build of HEAD0 and the 0.6.1 Release
   tree (byte-identical to the installed 0.6.1): L1000 / L32000 / L32000c / L32000s - 24 of 24
   rows PASS (`probe/before/result_before_debug_codeviewer.txt`,
   `result_before_release_codeviewer.txt`). On this configuration `.txt` opens the Code Viewer
   plug-in, not the internal viewer: the item's path is not reached.
2. Windows Sandbox (fresh configuration - `.txt` opens the internal viewer; 0.6.1 Release; ACP
   1250; WebView2 159), `probe/before/sandbox/`:
   - phase A (no page heap): the internal viewer asks "This file contains line with more than
     10000 characters ... hexadecimal mode?" (`IDS_VIEWER_BINFILE`) for the 32,000 rows; L32000#2
     ended with exit code 0xC0000374, Application event 1000 at ntdll+0x112f75 - the item's exact
     signature; every later start reported "Configuration stored in registry is corrupted".
   - phase B (full page heap, IFEO GlobalFlag 0x02000000): 3 of 3 rows with the question -> access
     violation **write** at tandemcommander.exe+0x2A6425 into the freed `CViewerWindow`; stack
     `ThreadViewerMessageLoopBody` -> `OpenFile` -> `FileChanged` -> `HeightChanged` ->
     `FindSeekBefore(32076,46)` -> `FindPreviousEOL(31998, ...)`; the main thread in
     `WM_USER_CLOSE_MAINWND` (the probe's end of the row closes the program). L10000c x2 PASS (no
     question: the line is shorter than 10,000).
   - phase C (`LongPathsEnabled` 0): L32000c the same access violation; L10000c, L1000c PASS.
   Bug-report excerpts (user folder masked): `probe/before/bug-report-excerpts.txt`.
3. Cause (read in the code): `CViewerWindow::WindowProc` has no `WM_CLOSE` handler. The program's
   exit posts `WM_CLOSE` to every viewer (`mainwnd3.cpp`, `ViewerWindowQueue.BroadcastMessage`);
   while the thread body's direct `view->OpenFile` shows the long-line question
   (`FindPreviousEOL`, `SalMessageBoxViewerPaintBlocked`), the box's modal loop dispatches it,
   `DefWindowProc` destroys the window, WinLib deletes the `ooAllocated` object at `WM_DESTROY`,
   and `FindPreviousEOL` continues in freed memory. The path length is incidental: any line over
   10,000 characters in text mode (`.txt;*.602;*.xml` masks or forced text mode).
4. Negative control, local Debug build of HEAD0 (`.602` is in the default text-mode masks and
   claimed by no plug-in viewer, so the internal viewer asks also on this machine):
   `probe/before/result_before_debug.txt` - I32000 (question answered No) PASS; Q1000, Q32000
   (WM_CLOSE to the viewer while the question is open) and X1000, X32000 (WM_CLOSE to the main
   window) **4 of 4 FAIL**: "access violation: read on 0xFFFFFFFFFFFFFFFF", the same stack
   (`FindSeekBefore(12025, 71)` / `FindPreviousEOL(12012)` for the 1,000-character path) -
   deterministic and independent of the path length.

### Incident during the measurement

The first runs of the clipboard rows (`L*c`, command 709 Copy Full Name) on the hidden desktop
replaced the maintainer's clipboard (about 21:37): the hidden desktop shares the window station's
clipboard. The previous clipboard content is lost. The probe now runs those rows only with
`-Clipboard` (Windows Sandbox); without it they are NOT DRIVEN.

## Fix

- `src/common/salloopclose.h`: `CSalNestedCloseState` + `SalNestedEnter/Leave/CloseRequest/
  TakePending/Forget`, `SalLoopCancelCommand` (contract `contracts/viewer-close-in-loop.md`);
  `saltests` `TestNestedClose515`.
- `src/viewer3.cpp`: `CViewerWindow::WindowProc` is a thin wrapper: a thread-local depth scope,
  `WM_CLOSE` -> `CloseRequestAllowed()` (depth <= 1: close as before; deeper: pending, `EndMenu`,
  the viewer's own `#32770` dialogs get Cancel / No / Abort (OK alone: left, attempt 3), a 100 ms timer repeats that for a
  box opened later), `WM_DESTROY` forgets a pending close after the body ran; the old procedure is
  `WindowProcBody`. (The first build also handled `WM_ENTERIDLE`; dropped after review 1.) Both `CM_EXIT` sites go through `CloseRequestAllowed()`.
- `src/viewer2.cpp`: the thread body counts its direct `OpenFile` as a frame and, after it and
  after every dispatched message, carries a pending close out with `SendMessageW(WM_CLOSE)`.
- `src/consts.h`: `IDT_VIEWERCLOSEPENDING` 963.

## Findings fixed on the way

- None kept. The first build also read a file dropped onto the viewer whole (`WM_DROPFILES` cut a
  path over `MAX_PATH`); review 1 found the open backlog item
  `drop-onto-user-menu-bar-command-line-or-viewer-long-names` (severity 7, *Next*) naming exactly
  this site and asking for one shared reader with a message on refusal - the change was reverted,
  the site stays with that item (one defect, one item).

### More negative control (rows added with the fix, run on the unfixed 0.6.1 Release tree)

- Hidden desktop, 0.6.1 Release (`probe/before/result_before_release_loops.txt`): Q32000 x2 and
  X32000 x1 ended with exit code **0xC0000374** - the item's crash reproduced on this machine -
  and the next start showed "Configuration stored in registry is corrupted" (every later row of
  that run failed at START; the probe now starts the row after a failed one from the registry
  backup again). Q1000 and X1000 passed there (no page heap: the freed memory was still
  readable). D1000 / M1000 / S1000 x2 PASS (`result_before_release_loops2.txt`).
- Windows Sandbox, 0.6.1 Release, full page heap, phase B only
  (`probe/before/sandbox-pageheap-rows/`): Q1000, Q32000, X1000, X32000 **8 of 8 FAIL** (access
  violation write in `FindPreviousEOL`), M1000 **2 of 2 FAIL** (access violation read in
  `CViewerWindow::WindowProc(0x204)` - the context menu's `TrackPopupMenuEx` returned into the
  freed object), D1000, S1000, E1000 and the L rows PASS. The Find dialog row does not fail
  before the fix: after a cancelled `FindDialog.Execute()` the handler returns without touching
  the object; it is a regression row for the fix.

## Fix attempts

1. The design above, first build: every probe row PASS except E1000 - the probe posted the
   plug-ins' `CM_EXIT` value 6051; the core's is 734 (`resource.rh2`). Probe corrected, E1000
   PASS. No change of the fix.
2. After review 1: the drop change reverted (above); `WM_ENTERIDLE` no longer posts the cancel (a
   box that ignored the command would go idle again at once and keep the thread busy - the 100 ms
   timer ends a later box); `SalNestedForget` runs after the body's `WM_DESTROY`.
3. After review 2 and the second opinion (codex, read-only): a box with only OK is no longer
   dismissed - it informs, and the viewer's `IDS_VIEWERCOPYKEPTTEMP` box ("the target is gone, the
   only copy is in <temp file>") must be read; the close then waits for the person (closing the
   viewer), or the box ends with the process when the program exits after its usual short wait
   (as today). `SalLoopCancelCommand` lost its OK parameter (saltests updated: 661,881 checks, 0
   failed). The window's creation and first show in the thread body are counted as a frame too
   (a close *sent* from another thread while `CreateEx` / `ShowWindow` wait on another thread was
   still immediate). The probe's clipboard rows now compare the clipboard with the whole name.
4. After review 3 (MUST: an OK-only box left open at the program's exit): the exit's broadcast
   (`mainwnd3.cpp`) marks its `WM_CLOSE` with lParam `VIEWER_WMCLOSE_PROGRAMEXIT`; a pending close
   remembers that one of its requests came from the exit (`CSalNestedCloseState::ForExit`,
   `SalNestedClosePendingForExit`), and only then `SalLoopCancelCommand` presses OK on a box with
   only OK. A close the person gives (Alt+F4, the viewer's Exit, a close from another program)
   still leaves such a box for the person. Without it the exit's short wait for viewers ran out,
   `TerminateAuxThreads` killed the viewer's thread, its `WM_DESTROY` never ran: the disk-cache
   copy of the viewed file stayed in TEMP, and a Debug build stopped at "handles remained
   opened" (reviewer 3's rows Y / Z on 07ccf4e0). saltests: 661,891 checks, 0 failed (the OK
   rule both ways, `ForExit` set, kept, taken and forgotten). The reviewer's rows were ported into
   `probe/hcf3_probe.ps1`: K (an OK-only box of an opened viewer stays open on a close),
   Y (exit while such a box is open, then a new start), Z (the same with a file viewed through
   the disk cache - from a ZIP - and a count of copies left in TEMP).

## After the fix

- Build: `.\build.cmd` BUILD SUCCEEDED (Debug x64); `.\build.cmd release` BUILD SUCCEEDED.
- `saltests` (`TestNestedClose515`): 661,882 checks at the first build, 661,881 after attempt 3
  (one OK check fewer), **661,891** after attempt 4 - each 0 failed (review 3 NOTE 2: the counts
  of the builds were mixed in this record).
- Hidden desktop, Debug build (`probe/after/result_after_debug.txt`): 16 PASS, 0 FAIL, 3 NOT
  DRIVEN (the clipboard rows); Q1000 / Q32000: the viewer and its question gone after 0.1 s, the
  main window answers, F3 works again; X1000 / X32000: exit 0x00000000, no report, the next start
  loads the configuration.
- Hidden desktop, Debug build, the loop rows (`probe/after/result_after_debug_loops.txt`):
  D1000, M1000, S1000, E1000, P1000 - 10 PASS, 0 FAIL.
- Windows Sandbox, first build (with the drop change and `WM_ENTERIDLE`; the close logic the same),
  `probe/after/sandbox-build1/`: phase A (no page heap) 36 PASS, phase B (full page heap) 40 PASS,
  phase C (`LongPathsEnabled` 0) 9 PASS, 0 FAIL, no dump, no bug report, no Application error
  event. The clipboard rows (Copy Full Name at 1,000 / 10,000 / 32,000) ran there; `.txt` opened
  the internal viewer with the long-line question for the 32,000 rows - the item's exact path.
- Final build (after review 1), hidden desktop, Debug (`probe/after/result_after_debug.txt`, all
  rows): 26 PASS, 0 FAIL, 3 NOT DRIVEN (clipboard rows - driven in the Sandbox).
  (`result_after_debug_loops.txt` is the first build's loop rows.)
- Build 2 (after review 1), Windows Sandbox (`probe/after/sandbox-build2/`, Release, fresh configuration, ACP 1250):
  phase A (no page heap, `LongPathsEnabled` 1; L1000c, L10000c, L32000c, L32000, Q1000, Q32000,
  X1000, X32000, D1000, M1000, x2) **36 PASS**; phase B (full page heap; L32000c, L32000, L10000c,
  Q, X, D, M, S, E rows, x2) **40 PASS**; phase C (`LongPathsEnabled` 0; L1000c, L10000c, L32000c,
  Q32000, X32000) **9 PASS**; 0 FAIL, no dump, no bug report, no Application error event. Before
  the fix the same build tree of 0.6.1 failed Q / X 8 of 8 and M 2 of 2 under page heap.
- `python tools/check_encoding.py --strict`: TOTAL: 0 finding(s).
- After attempt 3 (OK-only box left, creation counted), hidden desktop Debug, all rows
  (`probe/after/result_after_debug.txt`): 26 PASS, 0 FAIL, 3 NOT DRIVEN (clipboard rows).
- Final build (attempt 3), Windows Sandbox (`probe/after/sandbox-build3/`, Release `2A22DEF5...`): phase A
  **36 PASS**, phase B (full page heap) **40 PASS**, phase C (`LongPathsEnabled` 0) **9 PASS**, 0
  FAIL, no dump, no bug report, no Application error event; the clipboard rows now check the
  clipboard: it holds the whole name - 1,000 / 10,000 / 32,000 characters - with both
  `LongPathsEnabled` values (the item's *Expected* in full).

- After attempt 4, hidden desktop, Debug, all rows (`probe/after/result_after_debug.txt`):
  **30 PASS, 0 FAIL, 3 NOT DRIVEN** (the clipboard rows - driven in the Sandbox); the new rows
  twice more (`probe/after/result_after_debug_okbox.txt`): K1000, Y1000, Z1000 - 8 PASS; Y: the
  program exits in 1.3 s with the box open and starts again; Z: 0 copies left in TEMP.
  On 07ccf4e0 (attempt 3) the same Z row left the copy, and Y hung the Debug build (review 3).
- Final build (attempt 4), Windows Sandbox (`probe/after/sandbox/`, Release `D5B25CB0...`, fresh
  configuration, ACP 1250): phase A (no page heap) **36 PASS**, phase B (full page heap) **40 PASS**,
  phase C (`LongPathsEnabled` 0) **9 PASS**, 0 FAIL, no dump, no bug report; the clipboard rows hold
  the whole 1,000 / 10,000 / 32,000-character name.
  The new rows K1000, Y1000, Z1000 x2 under full page heap (`sandbox/sbx-B-pageheap-okbox.txt`):
  **8 PASS** - the OK box stays on a close of the viewer alone, the exit takes 1.4 s with the box
  open, the next start shows no box, 0 disk-cache copies left in TEMP.

## Review

1. Review 1 (independent agent, refute-first): no MUST defect in the code; its own re-run of the
   fixed Release build on the hidden desktop Q/X/M rows x2: 16 PASS. MUST 1: the Sandbox rows of
   the item's *Expected* (page heap, `LongPathsEnabled` 0, clipboard rows) were not in the record
   yet - they were running; now recorded above (first build) and repeated with the final build.
   SHOULD 1: the drop change overlaps the open item `drop-onto-...-viewer-long-names` - reverted.
   NOTE 1 (`WM_ENTERIDLE` busy loop with a box ignoring the command) - fixed (timer only). NOTE 2
   (forget before the body's `WM_DESTROY`) - moved after. NOTE 3 (settings written by a viewer
   closing after the main thread's 300 ms wait) - the same as any slowly closing viewer today, not
   new. NOTE 4 (plug-in viewers not audited) - out of scope by the spec.
2. Review 2 (independent agent; its own Sandbox runs of the committed HEAD: phase B 40 PASS with
   page heap; the unfixed 0.6.1 with `LongPathsEnabled` 0: Q32000 / X32000 exit 0xC0000374, two WER
   dumps, "configuration corrupted" - the item reproduced again; the Vista Save dialog has
   `IDCANCEL`, so a pending close never presses Save): no MUST. SHOULD 1 (an OK-only box is
   dismissed unread - the "copy kept in <temp file>" message) - fixed (attempt 3). SHOULD 2 (the
   clipboard rows prove only "no crash") - the probe now compares the clipboard with the whole
   name. NOTE 1 (an ordinary Alt+F4 / X close takes the pending route) - accepted, FR-005 says so,
   the trace text reworded. NOTE 2 (creation outside the count) - fixed (attempt 3). NOTE 3 (a
   `SB_THUMBPOSITION` purge of `WM_TIMER` can drop one tick of the 100 ms timer) - harmless, the
   timer repeats.
   Second opinion (codex, `-s read-only`, tree unchanged): CM_EXIT ignored while the window is
   disabled - the old behaviour, kept on purpose (a close the person cannot give inside a modal
   box); the forced No to the long-line question keeps text mode and may scan a huge one-line file
   before the close - the same cost as the person's own No, recorded as a limit; creation outside
   the count and the OK-only box - fixed (attempt 3).
3. Review 3 (independent agent; its own rows on 07ccf4e0 and on 0.6.1): MUST 1 - an OK-only box
   left for the person also at the program's exit: the exit's wait ran out, the viewer's thread
   was killed, the disk-cache copy stayed in TEMP, a Debug build hung at the exit (rows Y / Z;
   K on 0.6.1: 2 of 2 FAIL - the item's crash through an OK box) - fixed (attempt 4: OK is
   pressed when the close comes from the exit). SHOULD 1 - its rows K / Y / Z belong into the
   feature's probe - ported. NOTE 1 - the spec's edge case "Find -> not found: both are
   ended" contradicted the OK-only rule - the spec says now what happens. NOTE 2 - the saltests
   counts of the builds were mixed in this record - corrected above. NOTE 3 - the Sandbox
   record of the final build - repeated with attempt 4 (above).
4. Review 4 (independent agent; its own saltests run 661,891 / 0 failed and hidden-desktop rows on the
   Debug build of c6c71e9f3, `-Repeat 2`: Q1000, X1000, K1000, Y1000 and a new row KY1000 - a close
   of the viewer alone leaves the Find "not found" OK box, then the program exits and still ends
   it - 10 of 10 PASS): **no MUST, no SHOULD**. It walked every box the viewer shows (no automatic
   answer writes or deletes the user's data), every way into the viewer's code outside the counted
   frames (none) and every core sender of `WM_CLOSE` to viewers (only the exit). Three NOTEs of
   severity 3 or less went to the Inbox (the maintainer's rule: a round with only such findings ends
   the fixing): `viewer-exit-presses-ok-on-the-only-copy-in-temp-message` (NOTE 1, not a regression -
   the box was lost before too), `viewer-exit-after-the-long-line-question-still-scans-a-huge`
   (NOTE 2, the limit codex named in review 2), `viewer-close-pending-on-an-ok-box-closes-its-system-menu`
   (NOTE 3, cosmetic). Its probe stopped in the shared library's `Restore-Reg` (`Get-FileHash` missing
   in Windows PowerShell 5.1 started from pwsh; the registry was restored and verified identical) -
   already the open item `probe-library-fails-to-verify-the-registry-restore-when`.
