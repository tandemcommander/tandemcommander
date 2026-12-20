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

## After the fix

- Build: `.\build.cmd` BUILD SUCCEEDED (Debug x64); `.\build.cmd release` BUILD SUCCEEDED.
- `saltests`: 661,882 checks, 0 failed (`TestNestedClose515`).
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
