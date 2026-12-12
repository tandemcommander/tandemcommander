# Research - 468 refuse long field text

## R1 Where is a dialog field refused?

- Decision: in `Validate` with `DlgItemTextFitsU8` per site; `EditLine(char*)` itself refuses as the
  last guard (message, `ErrorOn`, buffer unchanged).
- Rationale: `CDialog::TransferData` / `CPropSheetPage` `PSN_APPLY` run `Transfer` after earlier
  fields (and earlier pages) were written back - a refusal there leaves a partly applied dialog
  (465 trap). `Validate` runs before anything is written. Standing rule 214 / 251.
- Alternatives: (a) a generic pre-check in `ValidateData` driven by the sizes `EditLine` saw at
  `ttDataToWindow` (a window property) - rejected: sites write a field with one size and never read
  it (Views page writes width fields with size 1 and reads them as numbers), and Make File List keeps
  an unused too-long name on purpose (251) - a generic pre-check would refuse valid dialogs.
  (b) Only the generic refusal in `EditLine` - rejected: partial apply on property sheets.

## R2 Audit of core `EditLine(char*)` sites (INSIDE_SALAMANDER, 37 sites)

Already measured whole before the read (no change): Make File List (251), Compare Args (389),
Filter (whole-text check above), Copy/Move path (214), Copy/Move More path (214), Unpack path + mask
(299), Change Icon (389), Viewer masks (291), System recycle masks (291), Drives "go to" (251),
Appearance info line (465), Tree View exclude masks (454), Compare Directories masks (291), Find
viewer text (311, only copied when it fits).

Read in `Transfer` with no whole-text check (fixed here):

| Dialog / page | Field | Buffer | Message |
|---|---|---|---|
| Enter network password (`CEnterPasswdDialog`) | user | `USERNAME_MAXLEN` 514 | text |
| | password | `PASSWORD_MAXLEN` 257 | text |
| Pack (`CPackDialog`, no Validate before) | target archive | `MAX_PATH` | path |
| Copy/Move More (`CCopyMoveMoreDialog`) | name mask (stored whatever the check box) | `MAX_PATH - 1` | text |
| Command Shell page | program | `SAL_MAX_PATH_UTF8` | path |
| | arguments | `SAL_SHELL_ARGS_MAX` | text |
| Main Window page | title bar prefix | `TITLE_PREFIX_MAX` 100 | text |
| Shell Extensions page | submenu name | `SEC_SUBMENUNAME_MAX` 100 | not changed: `src/dialogse.cpp` is one block comment - not built |

Not changed: `src/translator`, `src/tserver` (built without `INSIDE_SALAMANDER`, the `#else` branch
reads code-page text; not shipped), plug-ins (`winliblt`).

## R3 The in-place edit of an edit list box

- Decision: `OnSaveEdit` measures the edit's whole text (`SalWindowTextFitsU8(edit, MAX_PATH)`); a
  refusal sets `EditRefused` and posts one private message (`WM_USER_EDTLB_TOOLONG`) to the list box;
  every caller of `OnSaveEdit` that ends the edit (Enter, Tab, a click in the list, `EN_KILLFOCUS`)
  keeps it open while `EditRefused`. The posted handler releases a mouse capture (a button pressed
  while the focus left the edit must not complete its click under the message), shows the message
  (guard `ShowingRefusal`: the box takes the focus - the edit's kill focus does nothing), then
  `SetFocus` + select all when the edit is still visible.
- Rationale: a modal message inside `WM_KILLFOCUS` runs a message loop in the middle of a focus
  change; posting it runs after the focus change has finished. `SetFocus` only changes the thread's
  focus, it never brings the window to the foreground.
- Buffer: the owners copy from the fixed `EDTLB_DISPINFO::Buffer[MAX_PATH]` into their storage
  (some fixed `MAX_PATH`); a bigger buffer would change the owners' storage - refused.
- Message: `IDS_TEXTTOOLONG`; `IDS_TOOLONGPATH` for list boxes created with the new flag
  `ELB_PATHITEMS` (Find ignore list `IDC_FFI_NAMES`, archiver auto-configuration `IDC_ACDRVLIST`).

## R4 WinLib's message string

`WinLibStrings` is `TCHAR[WLS_COUNT][101]`; a translated message in the code page of the UTF-8 ACP can
pass 100 bytes. The array grows to 256 and `SetWinLibStrings` takes an optional third text (NULL keeps
the English default) so the translator tool keeps its call.
