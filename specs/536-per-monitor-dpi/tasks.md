# Tasks: Per-monitor DPI awareness

- [ ] T001 [US1] Pure rules in src/common/saldpiscale.h, saltests TestDpiRules536 (FR-002, FR-008)
- [ ] T002 [US1] src/saldpi.h / src/saldpi.cpp: thread mode, DPI queries, metrics, fonts, sets; project files (FR-001, FR-009)
- [ ] T003 [US1] Graphics sets: consts.h, svg.h, salamdr1.cpp, mainwnd1.cpp fonts; IconSizes users on other threads (FR-002, FR-004)
- [ ] T004 [US1] Main thread enters the mode; main window start DPI, WM_DPICHANGED, icon caches, rebar, columns, placement (FR-001..003, FR-006, FR-008)
- [ ] T005 [US1] Menus, tooltip, scroll bar metrics, themes.cpp, logo (FR-002, FR-010)
- [ ] T006 [US2] SalDpiScaleDialog; Find window (FR-004, FR-005)
- [ ] T007 [US2] Auto-configuration dialog and configuration window (FR-005)
- [ ] T008 [US2] Internal viewer: per-window character size, WM_DPICHANGED (FR-004)
- [ ] T009 [US2] Progress, safe-wait and worker threads enter the mode; font pages of the configuration (FR-001)
- [ ] T010 [US3] Rectangles for plug-ins: fileswn5.cpp, zip.cpp, DiskMap (FR-007)
- [ ] T011 Probe after in both themes, 100 % geometry against the before build (SC-001..003), viewers' probe (SC-004)
- [ ] T012 Documents: architecture 11 and 13, manifest comment, fix-log
