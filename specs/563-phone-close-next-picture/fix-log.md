# Fix log - 563

## Before (f095282a2, portable Debug, simulated device)

`rows563.ps1` through `wpd562_probe.ps1 -RowsFile`:

- `CLOSE-ONCE-plain`: PASS (free after 0.4 s) - the press alone works.
- `CLOSE-ONCE-click-*` (the same press with the change of activation Windows sends): 4 of 5 FAIL - still reading after 6 s, the whole folder read.
- `NEXT-PICTURE`: FAIL - Space and Backspace stay on `p02.png`; one file read from the device.

How the row was found: sending the activation *and waiting for the answer* passed, because the main thread read the press between two messages; Windows does not
wait, and then the whole change is handled in one step.

## What was changed

- **The press**: `src/common/salwaitpress.h` (none / pressed / read) used by `src/salamdr2.cpp`; the wait window stores the press before it activates anything and answers
  `WM_MOUSEACTIVATE` with `MA_NOACTIVATE` (`src/dialogs3.cpp`). The phone panel closes the window at the press (`CWpdWait::Close`); not while the device is being changed: there the window
  says what is waited for.
- **Next picture**: `src/viewnext.cpp` (request of a viewer's thread, run by the idle part of the main loop through the file system's own `ViewFile`), `src/common/salviewnext.h` (rules), the panel's answer in
  `src/fileswnb.cpp`, the wait in `src/salamdr6.cpp`; the panel gets a new number when it changes the folder inside a file system (`src/fileswn2.cpp`).
- **Nothing is copied to enable a button**: "only ask" for the menu of the built-in viewer; PictView and Database Viewer ask only about their own file when they show a temporary copy.

## After (portable Debug, simulated device)

- `CLOSE-ONCE-*`: 6 of 6 PASS (before 2 of 6).
- `NEXT-*`: order, cancel by Close with Esc sent to the viewer meanwhile (main window and viewer answer within 63 ms), a file that cannot be read, ends of the folder, selected files, another folder with files of
  the same names, refresh, dialog open in the main window, built-in viewer, Code Viewer, two viewers, a disk, exit of the program: all PASS.
- `NEXT-TEXT` failed three times for reasons of the row: `.txt` belongs to Code Viewer, command ids of Code Viewer, and the "last" file was a picture the built-in viewer shows too.
- Several parts of the probe can run at the same time (`-Part`), each in a folder of its own.

## Not driven

- The Esc key itself during a copy (the hidden desktop has no keyboard state), a real click of a mouse and a real phone: lines of the release checklist.
- Database Viewer: only by reading (the same change as PictView).
- `NEXT-LEFT`, `NEXT-REFRESH`: no build without `EnumFileNamesChangeSourceUID` was measured by the run.
