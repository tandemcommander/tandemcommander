# Tasks: View Bitmap from Clipboard (Ctrl+Shift+B) shows the clipboard's picture in PictView again

**Input**: `specs/440-clipboard-bitmap-pictview/` - plan.md, spec.md, research.md, data-model.md, quickstart.md
**Tests**: no new automated test (research R3: a probe may not write the maintainer's clipboard); the regression probes of the open path run; the clipboard rows are release-checklist lines.

## Phase 1: Setup

- [ ] T001 Start `specs/440-clipboard-bitmap-pictview/fix-log.md` with the measurement of step 3 (caller chain, the stub, the window-station attempts of research R3)

## Phase 2: Foundational

- [ ] T002 Factor the "Could not open file %s:\n%s" message of `CRendererWindow::OpenFile` into `CRendererWindow::ShowOpenError(LPCTSTR name, PVCODE code)` in `src/plugins/pictview/render1.cpp` (declaration in `src/plugins/pictview/renderer.h`); `OpenFile` calls it with no change in behaviour

## Phase 3: User Story 1 - Ctrl+Shift+B opens the clipboard picture (P1)

**Goal**: the viewer window opened by Ctrl+Shift+B shows the clipboard's bitmap.
**Independent test**: quickstart "By a person" 1.

- [ ] T003 [US1] Add `CRendererWindow::PasteFromClipboard()` in `src/plugins/pictview/render1.cpp` (declared in `src/plugins/pictview/renderer.h`): `OpenClipboard(HWindow)` up to 5 times 20 ms apart; `GetClipboardData(CF_BITMAP)`; `CopyImage(..., IMAGE_BITMAP, 0, 0, 0)`; `CloseClipboard`; on failure `ShowOpenError(LoadStr(IDS_CLIPBOARD_TITLE), PVC_CANNOT_OPEN_FILE | PVC_UNSUP_FILE_TYPE | PVC_OOM)` and return; else `EnumFilesSourceUID = -1`, `OpenFile(LoadStr(IDS_CLIPBOARD_TITLE), -1, copy)`, `Viewer->UpdateEnablers()`, `Viewer->UpdateToolBar()`
- [ ] T004 [US1] Replace the body of `case CMD_PASTE:` in `CRendererWindow::OnCommand` (`src/plugins/pictview/render1.cpp`) by a call of `PasteFromClipboard()`

## Phase 4: User Story 2 - Paste in an open viewer (P2)

**Goal**: Edit > Paste in an open viewer replaces the image; a failure keeps it.
**Independent test**: quickstart "By a person" 2.

- [ ] T005 [US2] Check by reading that the viewer's Paste (`pictview.cpp` `CMD_PASTE` menu / enabler `vwePaste`) reaches the same `CMD_PASTE` handler and that `OpenFile(name, -1, hBmp)` calls feature 111's `ForgetRelease` on success, keeps full screen, and keeps the old image on failure; that the enable rules (`GetMenuItemState`, `vwePaste`) are unchanged (FR-006) (`src/plugins/pictview/render1.cpp`); record in `fix-log.md`

## Phase 5: Polish

- [ ] T006 [P] Update the comment of the stub `WicLoadFromClipboard` in `src/plugins/pictview/wicengine.cpp`: no caller since feature 440 (the viewer reads the clipboard itself)
- [ ] T007 `.\build.cmd` -> `BUILD SUCCEEDED`; `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`
- [ ] T008 Regression probes of the open path on the hidden desktop: `specs/120-pictview-leftovers/probe/pv120_probe.ps1` and `specs/267-pictview-exif-rotate/probe/pv267_probe.ps1` -> same results as on `main` (results into `specs/440-clipboard-bitmap-pictview/probe/`)
- [ ] T009 Release-checklist lines for the two clipboard rows (quickstart "By a person"), `fix-log.md` complete

## Dependencies

T001 -> T002 -> T003 -> T004 -> T005; T006 any time; T007 after T004 and T006; T008 after T007; T009 last.

## Parallel opportunities

T006 is independent of T002-T005 (another file).

## Implementation strategy

MVP = US1 (T002-T004); US2 is served by the same handler and only verified.
