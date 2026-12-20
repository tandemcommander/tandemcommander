# Closing report - 515-viewer-close-in-box
Backlog item: heap-corruption-after-f3-on-a-32-000-character-path - Heap corruption after F3 on a 32,000-character path
Outcome: closed

## What changed

- `src/common/salloopclose.h` (extends feature 143's close-in-loop rule to the core's internal viewer):
  `CSalNestedCloseState` (depth of the viewer's own frames on its thread, a pending close, whether the program's
  exit asked for it) with `SalNestedEnter` / `Leave` / `CloseRequest` / `TakePending` / `Forget`, and
  `SalLoopCancelCommand` (Cancel, else No, else Abort; OK only when the program exits; else nothing).
- `src/viewer3.cpp`: the viewer's window procedure counts its frames (thread-local, never in the object a handler
  may delete); `WM_CLOSE` and both `CM_EXIT` sites close at once at depth <= 1, deeper the close is pending: the
  viewer's menu is ended (`EndMenu`), its own dialogs get the conservative button, a 100 ms timer
  (`IDT_VIEWERCLOSEPENDING`, `consts.h`) repeats that for a box opened later.
- `src/viewer2.cpp`: the thread body counts its direct `OpenFile` and the window's creation, and carries a
  pending close out once it is back at depth 0.
- `src/mainwnd3.cpp`: the exit's `WM_CLOSE` to every viewer carries `VIEWER_WMCLOSE_PROGRAMEXIT` (`viewer.h`),
  so an OK-only box ends too when the program exits (review 3).
- `src/saltests/saltests.cpp`: `TestNestedClose515`.
- Probe `specs/515-viewer-close-in-box/probe/hcf3_probe.ps1` (hidden desktop; Windows Sandbox through
  `run_sandbox.ps1` / `sbx_run.ps1`).

CHANGELOG entry (the tree has no `## [Unreleased]` section - the newest is the published 0.6.1; the maintainer
adds it where the next release puts it):

```text
- **The program crashed when it was closed while the internal viewer asked about a very long line**
  (feature 515): with the question "This file contains line with more than 10000 characters ...
  hexadecimal mode?" open - first seen after F3 on a 32,000-character path - closing the program, or
  closing the viewer from the taskbar, corrupted the program's memory; it ended with an error and the
  next start said the configuration was corrupted. The same happened with the viewer's context menu
  open. Now the viewer closes only after its question, dialog or menu has ended: the question is
  answered No (the file stays in text mode), a dialog is cancelled, a menu closes without a command. A
  box that only informs (OK alone) waits for you when you close the viewer, and is closed for you when
  the program exits.
```

## Measurements (before / after, commands)

Before (`fix-log.md`, *Measurements before the fix*; `probe/before/`):
- Windows Sandbox, 0.6.1 Release: the item's L32000 row ended with 0xC0000374 and "configuration corrupted";
  under full page heap the close during the question 8 of 8 FAIL (access violation write in
  `FindPreviousEOL` into the freed viewer), the close during the context menu 2 of 2 FAIL.
- Hidden desktop: Debug of HEAD0 Q/X 4 of 4 access violation; 0.6.1 Release Q32000 x2 / X32000 0xC0000374.
- Review 3 on 0.6.1: K (OK-only box) 2 of 2 FAIL.

After (`probe/after/`):
- Hidden desktop, Debug, all rows: 30 PASS, 0 FAIL, 3 NOT DRIVEN (the clipboard rows - Sandbox only);
  K/Y/Z x2: 8 PASS (the exit takes 1.3 s with an OK-only box open; 0 disk-cache copies left).
- Windows Sandbox, final Release: phase A 36 PASS, phase B (full page heap) 40 PASS, phase C
  (`LongPathsEnabled` 0) 9 PASS, K/Y/Z under page heap 8 PASS; no dump, no bug report; the clipboard holds the
  whole 1,000 / 10,000 / 32,000-character name.

Commands: `powershell -File tools\run_on_hidden_desktop.ps1 ... probe\hcf3_probe.ps1 -Exe <build>`;
`powershell -File specs\515-viewer-close-in-box\probe\run_sandbox.ps1 -Build <Release tree> -Out <folder>
[-Phases B -RowsB K1000,Y1000,Z1000]`.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict`: TOTAL: 0 finding(s).
- `build.cmd` (Debug x64) and `build.cmd release`: BUILD SUCCEEDED.
- `saltests`: 661,891 checks, 0 failed.
- Probes: as above.

## Reviews (findings and what was done)

Four independent refute-first reviews (details in `fix-log.md`, *Review*):

1. No defect in the code; MUST: the Sandbox rows of *Expected* not recorded yet (recorded); SHOULD: the
   `WM_DROPFILES` change overlapped an open item (reverted); NOTEs: `WM_ENTERIDLE` busy loop (dropped),
   forget after the body's `WM_DESTROY` (moved).
2. No MUST; SHOULD: an OK-only box was dismissed unread (now left for the person), the clipboard rows proved
   only "no crash" (now compare the whole name); NOTE: the window's creation was not counted (now counted).
   Second opinion (codex, read-only): the same OK-box and creation points.
3. MUST: an OK-only box left open at the program's exit - the exit killed the viewer thread, the disk-cache
   copy stayed in TEMP, a Debug build hung (fixed: the exit marks its close, OK is pressed then); SHOULD: its
   rows K / Y / Z ported into the probe; NOTEs: a spec edge case, the saltests counts, the Sandbox record
   (all corrected).
4. No MUST, no SHOULD (its own rows 10 of 10 PASS, saltests 661,891 / 0 failed); three NOTEs of severity 3 or
   less went to the Inbox (below); its probe's `Restore-Reg` failure is the existing item
   `probe-library-fails-to-verify-the-registry-restore-when`.

## Owed to a person (the lines added to the release checklist)

- One line in `manual-checks-owed-before-the-next-release`: a real close (Alt+F4 / X of the main window, the
  taskbar's Close window of the viewer) while the long-line question is open, and an exit during a held drag
  of a text selection (not driven by the probe).
- Add the CHANGELOG entry above (no `## [Unreleased]` section in the tree).
- The clipboard incident: the first probe runs of the clipboard rows on the hidden desktop (2026-12-20 about
  21:37) replaced the maintainer's clipboard; its earlier content is lost (the rows are now Sandbox only).

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- None kept. The first build also read a long name dropped onto the viewer whole (`WM_DROPFILES`); review 1
  found the open item `drop-onto-user-menu-bar-command-line-or-viewer-long-names` naming this site - reverted,
  left to that item.

## New Inbox items (slug - title)

- `viewer-exit-presses-ok-on-the-only-copy-in-temp-message` - Viewer exit presses OK on the only-copy-in-temp message unread
- `viewer-exit-after-the-long-line-question-still-scans-a-huge` - Viewer exit after the long-line question still scans a huge line
- `viewer-close-pending-on-an-ok-box-closes-its-system-menu` - Viewer close pending on an OK box closes its system menu every tick
