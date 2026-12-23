# Tasks: Closing a window while its menu is open never crashes the program

**Input**: spec.md, plan.md, research.md, contracts/menu-loop-close.md

## Phase 1: Setup
- [X] T001 Record the measurements before the fix in specs/540-menu-bar-close-crash/fix-log.md and the probe's results in specs/540-menu-bar-close-crash/probe/result_before.txt

## Phase 2: Foundational
- [X] T002 Write the pure rules (messages that end a menu loop, depth, deferred deletes) in src/common/salmenuloop.h (FR-002, FR-004, C1, C4)
- [X] T003 [P] Check them in src/saltests/menuloop540_tests.inc, included and called from src/saltests/saltests.cpp
- [X] T004 Add the thread's state, CMenuLoopScope, SalDestroyMenuBar, SalDestroyMenuPopup, SalMenuLoopRequestEnd and the replay to src/menu.h and src/menu1.cpp (FR-001, C3)

## Phase 3: User Story 1 - a viewer closed with its menu open (P1)
**Goal**: no crash, no thread left. **Independent test**: probe rows DB-*
- [X] T005 [US1] End the popup's loop for a close request or a destroyed window in src/menu2.cpp (Track, TrackInternal, DoDispatchMessage)
- [X] T006 [US1] The same for the menu bar in src/menubar.cpp (EnterMenuInternal, TrackHotIndex, IsMenuBarMessageEx, WindowProc, DrawItem)
- [X] T007 [US1] Destroy a plug-in's menu bar and menu through the new functions in src/plugins3.cpp (FR-005)

## Phase 4: User Story 2 - the other windows (P1)
**Goal**: PictView, Batch Rename, Find. **Independent test**: probe rows PV-*, RN-*, FI-*, MW-*
- [X] T008 [US2] Find: destroy through the new functions, WM_USER_CLOSEFIND waits for the menu, in src/finddlg1.cpp
- [X] T009 [US2] The close notice to a menu of another thread is posted, in src/menu1.cpp (DispatchCloseMenu)

## Phase 5: User Story 3 - menus work as before (P2)
**Goal**: no change in normal use (FR-006). **Independent test**: probe rows *-USE, DB-CMD before and after
- [X] T010 [US3] Compare the rows of normal use before and after in specs/540-menu-bar-close-crash/fix-log.md

## Phase 6: Polish
- [X] T011 Build, saltests, encoding guard, all probe rows; specs/540-menu-bar-close-crash/probe/result_after.txt
- [ ] T012 Independent review, findings in specs/540-menu-bar-close-crash/fix-log.md
- [ ] T013 CHANGELOG.md, specs/FEATURE-HISTORY.md, closing-report.md, the standing rule of 143 in CLAUDE.md if it needs a word

## Dependencies
T002 -> T003, T004 -> T005-T009 -> T010, T011 -> T012 -> T013. T003 can run beside T004.

## Strategy
MVP = phases 1-3; phase 4 uses the same code.
