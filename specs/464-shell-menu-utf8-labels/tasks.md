# Tasks: Whole menu labels and readable UI text under the UTF-8 code page

**Input**: `specs/464-shell-menu-utf8-labels/` (spec.md, plan.md, research.md, data-model.md,
contracts/display-decoding.md, quickstart.md, evidence/gdi-sites.md)
**Tests**: requested by the maintainer (several independent rounds) - saltests for the pure rules, two GUI probes,
negative controls.

## Phase 1: Setup

- [X] T001 Keep the measurement scripts and before-captures in `specs/464-shell-menu-utf8-labels/probe/explore/` and `evidence/before/` (done at the start; record in fix-log.md)
- [X] T002 Keep an unfixed reference build: `%TEMP%\tc40_base` (Debug of d1350ae3 + `tandemcommander_u8.exe`) and `%TEMP%\tc40_base_rel` (0.5.0 Release) for the negative controls; record their paths in `specs/464-shell-menu-utf8-labels/fix-log.md`

## Phase 2: Foundational (blocking)

- [X] T003 Add `SalAcpToWDisplayCp`, `SalAcpToWDisplay`, `SalAcpToWDisplayAlloc`, `SalLegacyAnsiCodePage` to `src/common/salunicode.h` / `src/common/salunicode.cpp` per `contracts/display-decoding.md`
- [X] T004 Route `SalLegacyToU8Alloc`'s non-UTF-8 branch through `SalAcpToWDisplay` (identical except under 65001) in `src/common/salunicode.cpp`
- [X] T005 `SalSetWindowTextU8`: under ACP 65001 a non-UTF-8 text goes `SalAcpToWDisplayAlloc` + `SalSetWindowTitleW`; any other ACP keeps `SetWindowText` A, in `src/common/winlib.cpp`
- [X] T006 Create `src/salacpdraw.h` with `SalDrawTextAcp`, `SalTextOutAcp`, `SalExtTextOutAcp`, `SalGetTextExtentPoint32Acp` (display decoding + W call; stack buffer 512 units, heap above; DT_MODIFYSTRING stripped with TRACE_E)
- [X] T007 Create `src/common/salloadstr.h` (header-only) with `SalLoadStrMayBeCut(int remaining, int size, bool notAtStart)`: reload when the unused rest after the string is below 4 bytes
- [X] T008 Add saltests checks for T003 (65001 branch with legacy 1250 / 1252 / 932: "©" 0xA9, cp1250 "Příkazy", mixed UTF-8 + legacy runs, overlong / surrogate / truncated sequences as legacy, NUL, size query, too-small buffer; non-65001 = MultiByteToWideChar), T004 and T007 in `src/saltests/saltests.cpp` (a new `#include "str464_tests.inc"` block like the git4xx ones, file `src/saltests/str464_tests.inc`; `salunicode.cpp` is already linked)

**Checkpoint**: saltests green.

## Phase 3: User Story 1 - shell items whole (P1) 🎯 MVP

**Goal**: every item copied from a Windows menu is whole. **Independent test**: probe 1 rows "context menu", "folder menu", "New" under the UTF-8 copy; OCR finds "Otevřít v Terminálu".

- [X] T009 [US1] `CMenuPopup::LoadFromHandle`: `MENUITEMINFOW`, length query, heap buffer, `SalWToU8Alloc`, no 2048 cap; remove the local `MENUITEMINFOA_NEW` in `src/menu2.cpp`
- [X] T010 [US1] `ShellAction` background menu: copy "open"/"explore" with `GetMenuItemInfoW` (length query, heap buffer) and `InsertMenuItemW` in `src/shellsup.cpp`
- [X] T011 [US1] Menu fallbacks: measure (`src/menu1.cpp` 3 sites) and draw (`src/menu3.cpp` 9 sites, `src/menubar.cpp` 2 sites) code-page text with the `...Acp` wrappers
- [X] T012 [US1] System menu "Minimize"/"Maximize" labels: `GetMenuItemInfoW` / `SetMenuItemInfoW` + `LoadStrW` keys in `src/mainwnd2.cpp`

## Phase 4: User Story 2 - FTP and the viewers' Dark menus (P2)

**Goal**: plug-in menus whole. **Independent test**: probe 1 rows "CodeView Dark menu", "MDView Dark menu" (FTP is covered by T009 - same code path).

- [X] T013 [P] [US2] Port `src/plugins/codeview/darkmenu.cpp` (and its header if the item type is exposed) to wide: `std::wstring`, `GetMenuItemInfoW` length query, `SetMenuItemInfoW`, `GetTextExtentPoint32W`, `DrawTextW`, wide `WM_MENUCHAR` match
- [X] T014 [P] [US2] The same port in `src/plugins/mdview/darkmenu.cpp` (the files stay identical)

## Phase 5: User Story 3 - the program's own text right after the switch (P2)

**Goal**: no A GDI call draws or measures UI text. **Independent test**: Sandbox states M1 / M3 equal R; probe 1 header/bottom bar of the UTF-8 copy equal the plain exe.

- [X] T015 [US3] Panel header: `src/filesbx2.cpp` 8 sites (TextOut / GetTextExtentPoint32 of `column->Name` and `colExtStr`) with the wrappers, measure and draw together
- [X] T016 [US3] Toolbars / bottom bar: `src/toolbar2.cpp` (310, 664, 680), `src/toolbar3.cpp` (507), `src/toolbar4.cpp` (1505) fallbacks with the wrappers
- [X] T017 [US3] Message box: `src/msgbox.cpp` - body always wide (strict UTF-8 else `SalAcpToWDisplayAlloc`), remove the A wrap route `DuplicateStrAndInsertEOLs` and its A measures (682, 705, 724, 263), URL measured UTF-8 first (736), check box / hint measured with the wrapper (743, 749), alias button (939) fallback with the wrapper
- [X] T018 [US3] Buttons and headers that read their own window text: `src/gui.cpp` 1926 (CButton) and 2900 (CToolbarHeader) read with `GetWindowTextW` and draw W; progress bar text 245/262/270 with the wrappers; 3434/3639/3739 `L" "`
- [X] T019 [US3] `src/dialogs3.cpp` 1818 (read W), CWaitWindow 2749/2757/2916 fallbacks with the wrappers
- [X] T020 [US3] `src/finddlg2.cpp` 576 (header text with the wrapper), `src/finddlg1.cpp` 4080, 4339 (fallback: CP_ACP display → W buffer with MAX_PATH headroom, `PathCompactPathW`)
- [X] T021 [US3] `src/editwnd.cpp` 1742 / 1813, `src/edtlbwnd.cpp` 714 fallbacks with the wrappers (`PathCompactPathW` for 1742)
- [X] T022 [US3] `src/filesbx1.cpp` 437 (wrapper), `src/pack3.cpp` 1919 / 2009 (wrappers), `src/common/sheets.cpp` 636 (draw the caption wide - convert the stored code-page title with MultiByteToWideChar CP_ACP, or keep the W caption)
- [X] T023 [US3] `src/logo.cpp`: `PaintText` wide (status texts via display decoding, version ASCII, copyright as `L"" VERSINFO_COPYRIGHT_*`); 723/724 `SetDlgItemTextW` with the wide literals
- [X] T024 [US3] `src/mainwnd1.cpp` 1448 / 1486 measure `L"..."`
- [X] T025 [US3] `src/salamdr4.cpp` `CTruncatedString`: code-page text converted once to UTF-8 (offsets recomputed) and cut by the existing wide branch (295, 323, 328)
- [X] T026 [US3] Mixed producers emit UTF-8: `PrintDiskSize(..., TRUE)` at `src/stswnd.cpp:621`, `src/salamdr4.cpp:1503/1510`, `src/fileswn4.cpp:1772` (check each consumer draws UTF-8 first); `LoadStrU8(IDS_INVALID_DATEORTIME)` at `src/fileswn4.cpp` 1845/1861; `LoadStrU8(IDS_AUTOINSTALLPLUGINS)` at `src/plugins2.cpp` 3094/3110
- [X] T027 [US3] Existing A measures of UTF-8 names (defects found by the classification): `src/fileswn4.cpp` `SplitText` (1125) and `TruncateSringToFitWidth` (1702) measure the UTF-16 form and map indices back to UTF-8 bytes (pure mapping helper with saltests checks); `src/filesbx1.cpp:1997` and `src/fileswn5.cpp:2860` measure wide
- [X] T028 [US3] Remaining UTF-8-first fallbacks with the wrappers: `src/fileswn0.cpp:4473`, `src/filesmap.cpp:156`, `src/fileswn9.cpp` 1838/1888/1897, `src/stswnd.cpp` 983/1315/2462/2505 (stswnd 244/345/735 OOM-only: left, recorded)

## Phase 6: User Story 4 - the copyright sign (P3)

- [X] T029 [US4] `src/plugins2.cpp` default plug-in data (1599/1604): copyright as UTF-8 escape or through `SalLegacyToU8Alloc` (check `AddPlugin`'s contract)
- [X] T030 [P] [US4] `src/plugins/pictview/dialogs.cpp` About: `SetDlgItemTextW(..., L"" VERSINFO_COPYRIGHT)`

## Phase 7: User Story 5 - nothing changes without UTF-8 (P1) + small fixes

- [X] T031 LoadStr reload rule `SalLoadStrMayBeCut` in `src/salamdr2.cpp` (LoadStr), `src/plugins/diskmap/DiskMapPlugin/DiskMapPlugin.cpp`, `src/plugins/undelete/library/miscstr.cpp`
- [X] T032 Grep check: no A GDI text call with UI text left in the core outside the recorded exceptions (viewer content, OOM-only stswnd, fileswn2/4 invalid-name fallbacks now through the wrappers); record the list in fix-log.md

## Phase 8: Verification (several independent rounds)

- [ ] T033 `python tools/check_encoding.py --strict`, `build.cmd full`, saltests (also a UTF-8-manifest copy of saltests.exe)
- [ ] T034 Write `specs/464-shell-menu-utf8-labels/probe/probe464.ps1` (host, hidden desktop: plain / UTF-8 / ja-JP / en-US manifest copies; OCR + pixel equality; About boxes; Dark menus of CodeView/MDView); run it on the fix and as the negative control on `%TEMP%\tc40_base`; results in `probe/result_*.txt`
- [ ] T035 Write `specs/464-shell-menu-utf8-labels/probe/sbx464.ps1` (Windows Sandbox, Release build of the branch; states R / M1 / M2 / U / M3 and 1252; inside the sandbox a test shell verb under `HKCU\Software\Classes\*\shell` with a 3000-character label, a CJK + emoji label and an access key on an accented letter "&Řídit" - edge cases of spec.md) and run it on the fix and on the 0.5.0 Release; results in `probe/sbx_result_*.txt`
- [ ] T036 Independent test agent (fresh brief): re-run both probes, add own scenarios (long labels, CJK / emoji shell items via a registry verb in the sandbox, plug-in menus, Dark theme), report
- [ ] T037 Independent refute-first code review (step 7), repeated after fixes
- [ ] T038 Inbox items: unterminated `GetWindowTextA` reads under 65001 (severity 7); plug-ins' own A drawing in the switched state (severity 2); release-checklist line (system-wide setting on a real machine)
- [ ] T039 fix-log.md complete (before / after, commands, results)

## Dependencies

- Phase 2 before all stories. US1 (T009-T012) is the MVP. US3 depends on T006. US4 depends on T003-T005.
  US2 independent of the core. Phase 8 after all.

## Parallel examples

- T013 / T014 / T030 (plug-ins) in parallel with core tasks; T015-T028 touch different files and can be done in
  any order after T006.

## Implementation strategy

MVP = Phase 2 + US1 (the reported defect); then US3 (second symptom), US2, US4, small fixes; then the test
rounds.
