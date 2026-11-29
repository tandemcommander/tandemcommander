# Quickstart - validating 430

## Automated

1. `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
2. `.\build.cmd full` -> `BUILD SUCCEEDED` (new strings and a changed dialog).
3. `build\tandemcommander\Debug_x64\saltests\saltests.exe` -> `0 failed` (TestViewRefresh430:
   the parse / format of the offset, the scroll-keep sequence, the reload wait).
4. Hidden-desktop probe `specs/430-mdview-reload/probe/reload430_probe.ps1` through
   `tools\run_on_hidden_desktop.ps1` (Debug build; registry backed up and restored). Rows:
   - `F5`: open a long file, scroll down by the wheel, append text from outside, F5 (command
     posted): the appended text is in the page, the offset is unchanged (seam log + pixels).
   - `AUTO-OFF`: the option off (default): an outside append does not reload.
   - `AUTO`: switch *View > Automatic Refresh* on, append: reload within 1.5 s, offset unchanged.
   - `BURST`: 10 appends 100 ms apart: exactly one reload.
   - `LOCKED`: the file held open without sharing for 500 ms during an automatic reload: retried,
     the new text shown, no message box. `GONE`: the file deleted with the option on: after the
     retries a message box; the old content stays.
   - `SCHEME`, `SOURCE`: scroll down, F9 / Ctrl+U: offset unchanged (clamped for the source page).
   - `RAPID`: three F9 in quick succession: the offset of before the first.
   - `CLAMP`: shorten the file below the offset, F5: the page at its end, not at the top.
   - `CFG`: the stored value `AutoRefresh` after the menu toggle; two windows follow one toggle.
   The probe seam `TC_MDVIEW_PROBE_SCROLL_LOG` (Debug only) logs reads, restores, the offset read
   back after a restore, and every reload.
5. Code Viewer: the 081 regression probe (or a smoke open of a `.cpp` in the Code Viewer) as before.

## Owed to a person

- On a real screen: wheel-scroll a long document, F5 / scheme / View Source - the reading place
  stays; live preview while an editor saves (release checklist line).
