# Closing report - 468-refuse-long-field-text
Backlog item: core-dialog-fields-and-list-edits-cut-a-long-name-at-a-whole - Core dialog fields and list edits cut a long name at a whole letter instead of refusing it
Outcome: closed

## What changed

- In-place edits of the edit lists (`CEditListBox`, `src/edtlbwnd.*`): the text is measured whole
  before it is handed to the owner (`SalWindowTextFitsU8(edit, MAX_PATH)`); a text that does not fit is
  refused with one posted message ("The text is too long. Please shorten it.", or "The path specified is
  too long." for the `ELB_PATHITEMS` lists - Find ignore list, archiver auto-configuration folders), the
  edit stays open with the text. Enter, Tab, a click in the list, the loss of focus and header commands
  keep a refused edit open; the focus going to the dialog's Cancel gives it up; the focus going to
  another program asks nothing. The edit is saved into the item it was opened on (`EditIndex`), the list
  takes no key while a refused edit is open, and the owner changing the list under it moves `EditIndex`
  or gives the edit up (`OnItemsChanging`).
- Dialog fields measured whole in `Validate` (`DlgItemTextFitsU8(..., msgID)`): Enter network password
  (user, password), Pack (archive name), Copy/Move More (name mask), Command Shell page (program,
  arguments), Main Window page (title bar prefix).
- `CTransferInfo::EditLine(char*)` refuses a text that does not fit as a last guard (message
  `WLS_TEXT_TOO_LONG`, set by `SetWinLibStrings`' new third text).
- Find options: a stored name longer than the edit's buffer handed back unchanged keeps the whole name.

## Measurements (before / after, commands)

- Before (HEAD0 992298da): 465's `wt_probe.ps1 -Only limit-elb` - 100 CJK letters stored as 86, nothing
  asked. `ft468_probe.ps1` on the HEAD0 build: PASS 12 / FAIL 7.
- After: `powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\468-refuse-long-field-text\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\468-refuse-long-field-text\probe\ft468_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"`
  - PASS 47 / FAIL 0 (refusals in the list edit by Enter / Tab / focus to OK, silent keep on focus to
  another program, give-up on Cancel, retry stored whole, wrong-item rows, title bar prefix, Command Shell).
- Negative control (review 4: `main`'s program, the same probe): PASS 24 / FAIL 19.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict`: TOTAL: 0 finding(s).
- `.\build.cmd`: BUILD SUCCEEDED.
- `saltests.exe`: 657848 checks, 0 failed.
- Probes: `ft468_probe.ps1` 47 / 0; 465 `wt_probe.ps1` 34 / 0; 251 `dlg251_probe.ps1` 42 / 0 (its stale
  page indices fixed on the way).

## Reviews (findings and what was done)

- Review 1: MUST (a refused edit saved into another item after a list key / page switch) fixed with
  `EditIndex` and key blocking; SHOULDs fixed (no focus taken from another program, Find options long name,
  Command Shell probe rows); NOTEs accepted or Inboxed (Find ignore list overflow).
- Review 2: no MUST; SHOULD severity 3 (stale `EditIndex` when the owner changes the list) fixed with
  `OnItemsChanging`.
- Review 3: MUST severity 7 (the constructor read the edit state before setting it) fixed; the probe
  claim of the submenu row corrected (reading only for `OnItemsChanging`'s branches).
- Review 4: no MUST; only severity 1-2 findings - by the maintainer's rule recorded, not fixed: one Inbox
  item, two notes accepted.
- Details: `fix-log.md`, section *Review*.

## Owed to a person (the lines added to the release checklist)

`manual-checks-owed-before-the-next-release`, one line with three checks: a real mouse click on OK under
the refusal (User Menu, 100 Chinese letters pasted), real focus moves (Alt+Tab, a Configuration page
clicked and back, Down in the list), paths of more than 259 bytes in the Find ignore list and the
archivers auto-configuration folder list.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- Severity 2: 251's `dlg251_probe.ps1` opened stale Configuration page indices (pages inserted by 312
  and 454) - Viewers 21, Editors 23 now; 42 / 0.

## New Inbox items (slug - title)

- `the-find-ignore-list-copies-a-path-longer-than-259-bytes` - The Find ignore list copies a path longer
  than 259 bytes into a fixed buffer (severity 7, review:468).
- `the-archiver-auto-configuration-folder-list-shows-a-259-byte` - The archiver auto-configuration folder
  list shows a 259-byte path cut and stores it cut (severity 2, review:468).
