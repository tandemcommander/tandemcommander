# Tasks: A long text in a core dialog field or list edit is refused, never cut

**Input**: `specs/468-refuse-long-field-text/` - plan.md, spec.md, research.md, contracts/refusal.md, quickstart.md
**Tests**: the GUI probe (quickstart) and `saltests`; the item asks for the measured defect to be gone.

## Phase 1: Setup

- [X] T001 Start `specs/468-refuse-long-field-text/fix-log.md` with the step-3 measurement at 992298da (command, row `limit-elb-cjk100`: 86 letters stored, nothing asked)
- [X] T002 Write the probe `specs/468-refuse-long-field-text/probe/ft468_probe.ps1` (from `specs/465-window-text-reads/probe/wt_probe.ps1`: rows `elb-cjk100-enter`, `elb-cjk100-tab`, `elb-cjk100-killfocus`, `elb-cjk86-enter`, `prefix-cjk34`, `prefix-cjk33`) and run it on the HEAD0 build (`result_before.txt`)

## Phase 2: Foundational

- [X] T003 Add `WLS_TEXT_TOO_LONG`, grow `WinLibStrings` to 256 and give `SetWinLibStrings` an optional third text in `src/common/winlib.h` / `src/common/winlib.cpp`; pass `LoadStr(IDS_TEXTTOOLONG)` in `src/salamdr1.cpp`
- [X] T004 Give `DlgItemTextFitsU8` a message parameter (default `IDS_TOOLONGPATH`) in `src/dialogs.h` / `src/dialogs3.cpp`

## Phase 3: User Story 1 - the in-place list edit (P1)

**Goal**: a too-long name in an edit list box's in-place edit is refused, the edit stays open.
**Independent test**: probe rows `elb-*`.

- [X] T005 [US1] `CEditListBox`: `EditRefused` / `ShowingRefusal` / `RefusalPosted` members, `ELB_PATHITEMS`, `WM_USER_EDTLB_TOOLONG` in `src/edtlbwnd.h`
- [X] T006 [US1] `OnSaveEdit` measures whole and refuses; Enter, Tab, kill focus, a click in the list and `EN_KILLFOCUS` keep a refused edit open; the posted handler shows the message and refocuses the edit in `src/edtlbwnd.cpp`
- [X] T007 [P] [US1] `ELB_PATHITEMS` for the path lists in `src/finddlg2.cpp` (ignore list) and `src/packac.cpp` (drive list)

## Phase 4: User Story 2 - core dialog fields (P1)

**Goal**: no core dialog field is stored cut; refused in `Validate`, the generic transfer as the last guard.
**Independent test**: probe rows `prefix-*`.

- [X] T008 [US2] `CTransferInfo::EditLine(char*)` whole or refused (message, `ErrorOn`, buffer unchanged) in `src/common/winlib.cpp`; header comment of `SalGetWindowTextU8` / `EditLine` updated in `src/common/winlib.h`
- [X] T009 [P] [US2] `Validate` checks: Enter network password (user, password; text), Pack (new `Validate`, target; path), Copy/Move More (name mask; text) in `src/dialogs3.cpp` and `src/dialogs.h`
- [X] T010 [P] [US2] Command Shell page `Validate` (program: path; arguments: text) in `src/dialogs4.cpp`
- [X] T011 [P] [US2] Main Window page `Validate` (title bar prefix; text) in `src/dialogs5.cpp`
- [X] T012 [P] [US2] Shell Extensions page `Validate` (submenu name; text) in `src/dialogse.cpp` - not done: the whole file is a comment (the page is not built); recorded in fix-log.md

## Phase 5: Polish

- [X] T013 `python tools/check_encoding.py --strict`, `.\build.cmd`, `saltests` - record in fix-log.md
- [X] T014 Probe after (`result_after.txt`), all rows PASS; 465's `wt_probe.ps1` (plain) and 251's `dlg251_probe.ps1` again - record in fix-log.md
- [X] T015 fix-log.md complete (before / after, deviations, translations: none - no string added or changed)

## Dependencies

T001-T002 first (measure before). T003-T004 before US1/US2. US1 and US2 are independent. T013-T015 last.

## Parallel examples

T007 with T006 (different files); T009-T012 with each other.

## Implementation strategy

MVP = US1 (the measured defect). US2 closes the generic transfer path the item names.
