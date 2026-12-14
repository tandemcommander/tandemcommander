---
title: Registry Editor export deletes the old file before the new export succeeds
type: bug
status: in-progress
severity: 7
area: data-safety
source: review:474
who: agent
created: 2026-12-13
updated: 2026-12-14
verified: 2026-12-14 d2166cae
effort: M
feature: 486
related: []
depends-on: []
reason: -
---

# Registry Editor export deletes the old file before the new export succeeds

## Problem

When the Registry Editor plug-in's Export (plug-in menu, or a key's context menu) writes into a `.reg` file that already exists and the user answers *Yes* to the overwrite question, the plug-in deletes the existing file first and only then starts `reg.exe EXPORT` / `regedit.exe /e`. If that export fails (the key vanished meanwhile, access denied, the disk is full, the tool is blocked), the user ends with no file at all: the old content they kept is gone and nothing replaces it.

## Evidence

Found by review 1 of feature 474 (reading, not reproduced), at commit c2e33e6a on branch `474-regedt-registry-policy`:

- `src/plugins/regedt/export.cpp:84-91`, `ExportKey`: after `SG->DialogQuestion(... IDS_OVERWRITE ...)` = Yes, `ClearReadOnlyAttr` and `DeleteFileW(fileW)` remove the target.
- `src/plugins/regedt/export.cpp:~155-158`: after `WaitForSingleObject(pi.hProcess, ...)` the only check is `SalGetFileAttributes(file) == -1` -> `Error(IDS_BADEXPORT)`; the deleted file is not restored.
- Standing rule of `CLAUDE.md` (*Never lose the user's data*): replacing a user's file goes through a temporary file + `SalReplaceWithTempW` (`salsafereplace.h`, feature 105).

Analysis: [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-15; [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-020 (part 3)

Verified at 1c165131 (2026-12-13), in addition to the above:
- The exit code of the export tool is never read, and `ExportKey` returns TRUE even after
  `IDS_BADEXPORT` (`src/plugins/regedt/export.cpp:158-173`).
- The wait is `WaitForSingleObject(INFINITE)` on the main thread under a wait window without a
  close button (`:152-156`). A fix that keeps the old file must not let `reg.exe EXPORT` reach its
  "overwrite?" prompt (export to a fresh unique name in the target folder, or `/y`), or the program
  hangs.
- Probably a certain loss path (needs measuring): `regedit.exe /e` (export of the whole registry,
  `root == -1`) asks for `highestAvailable` elevation, so for a UAC admin `CreateProcessW` should
  fail with error 740 after the old file was already deleted.
- The key argument is put in quotes without escaping (`:121`, `:137`); key names may contain `"`
  and `/`, so a crafted key name can change `reg.exe`'s arguments (another target file, `/y`).
  Escape by the CommandLineToArgvW rules, or refuse such names.
- Minor: if `GetSystemDirectoryW` / `GetWindowsDirectoryW` fails, the bare program name is searched
  for (`:110-111`, `:126-127`).
Effort S -> M.

## Expected

The old file stays untouched until the new export is complete: the tool exports into a temporary file in the target folder, and only a successful, non-empty export replaces the target (safe replace, feature 105); a failed export leaves the old file as it was and says so.

## Notes

- Severity 7: data loss in a narrow case (overwrite confirmed and the export then fails).
- Pre-existing, not introduced by 474; 474 only adds a policy check before the delete.
- Not verified: whether `reg.exe EXPORT` refuses an existing target without `/y` (the current code avoids the question by deleting first), and how `regedit /e` behaves on an existing file.

## Log

- 2026-12-13 — created (source review:474)
- 2026-12-13 — extended from analysis:2026_12_13 (SEC-15, TC-SEC-020)
- 2026-12-13 — relations from analysis:2026_12_13
- 2026-12-13 — moved to Next
- 2026-12-14 — verified at d2166cae: reproduced at d2166cae: hidden-desktop probe regexport486 4 PASS / 4 FAIL - key gone during question, quote in key name, folder denying create, whole registry (CreateProcess 740) each left no file
- 2026-12-14 — run started, feature 486
