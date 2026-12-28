# Fix log - 563

## Before (f095282a2, portable Debug, simulated device)

`rows563.ps1` through `wpd562_probe.ps1 -RowsFile`:

- `CLOSE-ONCE-plain`: PASS (free after 0.4 s) - the press alone works.
- `CLOSE-ONCE-click-*` (the press while the main window is told that it is active again): 5 of 5 FAIL - still reading after 6 s, the whole folder read.
- `NEXT-PICTURE`: FAIL - Space and Backspace stay on `p02.png`; one file read from the device.

How the row was found: the first version sent one change of activation with the press. It failed 4 of 5 times once, then passed 60 of 60 on the same old build (found by the run's
own negative control and by review 1): a chance, not a proof. A build of the old code with times written showed the gap of 0.3-0.5 ms (research.md 1); the row now covers it for sure. Variants that did not
hit it: other delays, 10 ms between the two messages, up to 400 messages before the press. The probe also repeats a press when the real mouse of the person moved meanwhile.

## What was changed

- **The press**: `src/common/salwaitpress.h` (none / pressed / read) used by `src/salamdr2.cpp`; the wait window stores the press before it activates anything and answers
  `WM_MOUSEACTIVATE` with `MA_NOACTIVATE` (`src/dialogs3.cpp`). The phone panel closes the window at the press (`CWpdWait::Close`); not while the device is being changed: there the window
  says what is waited for.
- **Next picture**: `src/viewnext.cpp` (request of a viewer's thread, run by the idle part of the main loop through the file system's own `ViewFile`), `src/common/salviewnext.h` (rules), the panel's answer in
  `src/fileswnb.cpp`, the wait in `src/salamdr6.cpp`; the panel gets a new number when it changes the folder inside a file system (`src/fileswn2.cpp`).
- **The main window is disabled while the file system works for a viewer**, and the wait window lies over a viewer that is topmost (full screen) - review 1.
- **Nothing is copied to enable a button**: "only ask" for the menu of the built-in viewer; PictView and Database Viewer ask only about their own file when they show a temporary copy.

## After (portable Debug, simulated device)

- `CLOSE-ONCE-*`: 6 of 6 PASS (before 1 of 6: only the press alone).
- `NEXT-*`: order, cancel by Close with Esc sent to the viewer meanwhile (main window and viewer answer within 63 ms), a file that cannot be read, ends of the folder, selected files, another folder with files of
  the same names, refresh, dialog open in the main window, built-in viewer, Code Viewer, two viewers, a disk, exit of the program: all PASS.
- `NEXT-TEXT` failed three times for reasons of the row: `.txt` belongs to Code Viewer, command ids of Code Viewer, and the "last" file was a picture the built-in viewer shows too.
- Several parts of the probe can run at the same time (`-Part`), each in a folder of its own.

## Not driven

- The Esc key itself during a copy (the hidden desktop has no keyboard state), a real click of a mouse and a real phone: lines of the release checklist.
- `NEXT-LEFT`, `NEXT-REFRESH`: no build without `EnumFileNamesChangeSourceUID` was measured by the run.

## Review

**Review 1** (independent, 071c3a16a): 3 MUST, 2 SHOULD, 4 NOTE; no deadlock, no wrong file, no loss of data.

| Finding | Done |
|---|---|
| M1 main window usable while the message of a failed "next" waits; unloading the plug-in then crashes (6) | main window disabled meanwhile; row `NEXT-FAIL-LOCKED` |
| M2 the wait window under a topmost viewer (5) | topmost as the viewer is; row `NEXT-TOPMOST` |
| M3 the press rows do not fail on the old build (5) | the cause measured, the row made certain (above) |
| S1 files stepped over are copied (4) | unavoidable: only the content tells it; spec clarified (FR-006). The copy on the screen no longer loses its lock meanwhile |
| S2 end of the program after several "next" commands: "PictView has rejected to unload" (4) | two causes: every command waited for a main thread that waits for the viewer; PictView took the commands and the close out of the queue while it drew. Rows `NEXT-EXIT-QUEUED-0/-100/-400` |
| N1 no window while a cancelled upload cleans up (3) | shown again for a step that changes the device |
| N2 next / previous grey after Delete in PictView (2) | enabled |
| N3 a Space typed ahead could close the message (2) | not driven: no keyboard on the hidden desktop |
| N4 fix-log about Database Viewer (1) | corrected |

On the way: the list of held copies was a container in every thread of the program and showed "Detected memory leaks" in the Debug build at the end; now a fixed array.

**Review 2** (independent, 1fc73e585): no MUST, 1 SHOULD, 4 NOTE. The repairs of round 1 hold (unloading, closing and commands typed ahead tried again).

| Finding | Done |
|---|---|
| S1 when the main window is enabled again, its `WM_ENABLE` takes the focus although a viewer is in front (4; shown in a model, not in the program) | not for a viewer's copy (`src/mainwnd3.cpp`); a real desktop: release checklist |
| N1 `ViewNextClosing` can miss the close when a sent message waits too (2) | looked for twice |
| N2 after 8 files stepped over the copy on the screen loses its lock (2) | accepted: the picture stays shown, only loading it again would fail |
| N3 no row for the window shown again during a clean-up, and for next after Delete in PictView (2) | by reading only |
| N4 `REGISTRY CHECK` of the probe failed once with parts at the same time (1) | not seen in the run's own parts; cause not known |

These two small changes were not reviewed again; all rows of 563 were repeated after them (52 PASS), those of 562 ran on the code of review 2.

Results: `probe/result_after.txt` (563: 52 PASS; 562: 128 PASS; 0 FAIL), `probe/result_before.txt` (build of ada70f5b4: 5 of 5 clicks and three `NEXT-*` rows FAIL).
