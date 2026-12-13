---
title: Registry Editor export deletes the old file before the new export succeeds
type: bug
status: new
severity: 7
area: data-safety
source: review:474
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: S
feature: -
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

## Expected

The old file stays untouched until the new export is complete: the tool exports into a temporary file in the target folder, and only a successful, non-empty export replaces the target (safe replace, feature 105); a failed export leaves the old file as it was and says so.

## Notes

- Severity 7: data loss in a narrow case (overwrite confirmed and the export then fails).
- Pre-existing, not introduced by 474; 474 only adds a policy check before the delete.
- Not verified: whether `reg.exe EXPORT` refuses an existing target without `/y` (the current code avoids the question by deleting first), and how `regedit /e` behaves on an existing file.

## Log

- 2026-12-13 — created (source review:474)
