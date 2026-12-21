# Tasks: The compiler refuses code-page Windows file calls in the core

**Input**: `specs/520-forbid-cp-calls/spec.md`, `plan.md`
**Tests**: required (`saltests` for wrappers, the check's self-test, the negative control, a GUI probe).

## Phase 1: Setup

- [ ] T001 Start `specs/520-forbid-cp-calls/fix-log.md` with the measurement before (160 sites, four configurations, commands) and the site table skeleton

## Phase 2: Foundational (blocks every story)

- [ ] T002 Write `src/common/salnocpcalls.h` (D1: SDK includes, reviewed list of A functions, warning level 1 for now) and include it last in `src/precomp.h`
- [ ] T003 Build Debug and Release, installed and portable, with the header at warning level 1; collect every C4995 site into the fix-log site table (the work list)
- [ ] T004 [P] Write `tools/check_cp_calls.py` (scan, `--list`, `--self-test`, `--negative-control`) per D2; `--help` exits 0

## Phase 3: User Story 2 - Places that pass a user's name (P2, done before the switch to error)

- [ ] T005 Add wrappers to `src/common/salfileio.h/.cpp`: `SalGetDriveTypeU8`, `SalGetSystemDirectoryU8`, `SalGetWindowsDirectoryU8`, `SalExpandEnvU8`, `SalGetVolumeInformationU8`, `SalGetDiskFreeSpaceExU8` (and any the site review needs); `saltests` checks in `src/saltests/saltests.cpp` (non-ASCII folder, refusal of an invalid text, buffer too small)
- [ ] T006 Convert the user-path ("bug") sites without an item of their own: `SetCurrentDirectory` (fileswn3, fileswn6, fileswn7, fileswna, salamdr3, shellsup), `GetVolumeInformation` (fileswn6, salamdr6), `GetDiskFreeSpaceEx` (dialogs3, salamdr2, bugreprt), `GetDriveType` of paths, `SHGetPathFromIDList` (olespy), `SHChangeNotify` with `SHCNF_PATH` (fileswnb, mainwnd3), `ShellExecute` of a file (gui.cpp) and others the table lists
- [ ] T007 Remove harmful and unreachable fallbacks: `zip.cpp` `DeleteFileA` x3, `salamdr5.cpp` `CreateDirectoryA` (installed and portable), transitional fallbacks of core-own text (drivelst, salamdr2, dialogs3, mainwnd3, geticon, finddlg2, salamdr3, fileswn9, viewer3)
- [ ] T008 Convert the ASCII-only places to exact wide equivalents (system libraries, module handles, resource numbers, fixed web addresses, system folders, drive roots)

## Phase 4: User Story 1 - A new code-page call cannot be built (P1)

- [ ] T009 Mark the remaining places with `#pragma warning(suppress : 4995) // code-page call: <reason>` (deliberate plug-in services naming `plugin-ansi-services-interface-decision`, places of `encoding-sites-069-chose-not-to-convert`, handle-tracking wrappers, interface method `GetDiskFreeSpace`, debug-only output)
- [ ] T010 Switch the header to `#pragma warning(error : 4995)`; build Debug, Release, Debug portable, Release portable - all `BUILD SUCCEEDED`
- [ ] T011 Run `python tools/check_cp_calls.py --negative-control` for Debug and Release, installed and portable; record results; run a negative control of the check itself (a bare suppress line in a scratch copy fails it)
- [ ] T012 Wire the check into `build.cmd` (every run) and the negative control into `build.cmd full`

## Phase 5: User Story 3 - Exceptions known and justified (P3)

- [ ] T013 `python tools/check_cp_calls.py --list` → every exception with a reason; `TOTAL: 0`; record the list in fix-log
- [ ] T014 Remove the draft rule `ansi-api-on-utf8-path` from `tools/check_encoding.py` (code, docs, `--rule` choices); `--strict` TOTAL 0

## Phase 6: Polish

- [ ] T015 GUI probe `specs/520-forbid-cp-calls/probe/cp520_probe.ps1` on the hidden desktop for converted places with a visible effect (names outside the code page, and an ASCII control row each - FR-008); before (main build) and after
- [ ] T016 `saltests`, encoding guard, `build.cmd full`; record numbers
- [ ] T017 `CLAUDE.md` standing rule (one line, 520) and `architecture/08-code-standards.md` section; `CHANGELOG.md` entry under `[Unreleased]`
- [ ] T018 fix-log complete (before / after, site table, exceptions, findings fixed on the way)

## Dependencies

T002 → T003 → (T005 → T006, T007, T008) → T009 → T010 → T011 → T012; T004 before T011; T013-T018 after T010.
