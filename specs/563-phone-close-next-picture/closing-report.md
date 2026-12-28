# Closing report - 563-phone-close-next-picture

Backlog item: phone-panel-close-of-the-wait-window-and-next-picture - found by the maintainer on a real phone
Outcome: closed

## What changed

- **Close of the wait window** (`src/common/salwaitpress.h`, `src/salamdr2.cpp`, `src/dialogs3.cpp`): a click nobody has read yet is never cleared, and the click no longer changes the active window. In the phone
  panel the window goes away at the click; it comes back when the device still has to be cleaned up.
- **Next / previous for files of a phone** (`src/viewnext.*`, `src/common/salviewnext.h`, `src/fileswnb.cpp`, `src/salamdr6.cpp`, PictView, Database Viewer): the panel says which file follows, the idle main
  loop has it copied by the plug-in as for F3. The plug-in interface is unchanged (114).
- `CHANGELOG.md`: two entries. `PRIVACY.md` (temporary copies are described there already) and `README.md`: read, no change needed.

## Measurements (before / after, commands)

`wpd562_probe.ps1 -RowsFile rows563.ps1`, simulated device, hidden desktop: clicks lost 5 of 5 before, 0 of 5 after; Space / Backspace stayed on the same picture before, go through the folder after.
The time in which a click was lost is 0.3-0.5 ms, so on a real computer it is lost by chance; how often is not known.

## Checks (encoding guard, build, saltests, probes - with numbers)

Encoding guard TOTAL: 0; `build.cmd` and `build.cmd portable` (Debug) BUILD SUCCEEDED; `translator.vcxproj` (Release, Win32) from scratch built; `saltests` 794,598 checks, 0 failed. Rows of 563: 52 PASS, 0 FAIL; all rows of 562:
128 PASS, 0 FAIL. No Release build of the program was made.

## Reviews (findings and what was done)

Two rounds by independent reviewers: 3 MUST in the first (a crash, a covered wait window, press rows that proved nothing), none in the second. Tables in `fix-log.md`, *Review*. `agy` gave no usable answer.

## Owed to a person (the lines added to the release checklist)

One line: the click on Close, and next / previous, on a real phone.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

End of the program with several "next" commands typed ahead; memory leak report of the Debug build at the end; next / previous after Delete in PictView. `fix-log.md`, *Review*.

## Limits

- The commands are not greyed at the first and the last file of a phone folder. Code Viewer and PictView copy a file they step over because of its content.
- Not driven: Esc during a copy, a real mouse, a real phone, the focus with a viewer in front on a real desktop.

## New Inbox items (slug - title)

None.
