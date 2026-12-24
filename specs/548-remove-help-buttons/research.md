# Research: No Help buttons and commands without a manual

## 1. Remove the button from the template, or hide it at run time

- **Decision**: remove it from every template.
- **Rationale**: a hidden control keeps its access key and its tab place (547), leaves the gap, and every dialog would need code.
- **Alternatives considered**: hiding in `CDialog` - 15 modules use three window libraries; the rows would still have to be moved.

## 2. How the rest of the row is placed

- **Decision**: one rule, applied by a script to every template: (a) row centred in the dialog -> centred again, spacing kept;
  (b) row at the right edge -> the buttons joined to Help move right by the place it left, a group set apart at the left stays;
  (c) Help in a column -> the group it closed at the bottom edge moves down, otherwise nothing moves.
- **Rationale**: these are the only three arrangements in the 107 dialogs (measured from the templates).

## 3. What an older plug-in gets

- **Decision**: `OpenHtmlHelp` opens the file given by `SetHelpFileName` when it lies in the help folder, else returns FALSE without a
  box; `OpenHtmlHelpForSalamander` returns FALSE. `MSGBOXEX_HELP` keeps its button (the plug-in's callback may show anything).
- **Rationale**: append-only interface; a box about a missing file is what the item complains about.
- **Alternatives considered**: always FALSE - would break a foreign plug-in that ships its help.

## 4. Stored tool bars

- **Decision**: the entries 52 and 53 of the button table stay as retired entries (image 0xFFFF), which loading skips.
- **Rationale**: the positions of the table are stored numbers; the table has the same mechanism for older retired buttons.

## 5. Shift+F1

- **Decision**: the mode of the main window is removed with everything only it used; `SetHelpMode` of the menu bar service stays.
- **Rationale**: feature 019 removed the key; the stored tool bar button was the last way in.

## 6. The check

- **Decision**: a source scan like the project's other checks; exceptions are marked in the source with a reason.
- **Rationale**: the compiler cannot see templates; a scan sees both.
