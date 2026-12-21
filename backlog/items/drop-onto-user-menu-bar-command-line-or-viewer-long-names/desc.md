---
title: Drop and paste of files: long names unsafe, code-page fallbacks
type: bug
status: in-progress
severity: 7
area: long-paths
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-21
verified: 2026-12-21 eb5178e6a
effort: M
feature: 516
related: [forbid-code-page-windows-file-calls-in-the-core, paste-and-drop-of-our-own-files-keep-a-code-page-fallback]
depends-on: []
reason: -
---

# Drop and paste of files: long names unsafe, code-page fallbacks

## Problem

Three drop targets read the dropped path into a 260-byte buffer. The user menu bar copies a code-page
path without a length check, so a longer one overwrites the stack. All three fall back to a lossy
code-page conversion or a cut path when the UTF-8 form does not fit, so a name of about 87 Chinese
letters is refused or may lead to another file.

Merged from `paste-and-drop-of-our-own-files-keep-a-code-page-fallback` (Paste and drop of our own files keep a code-page fallback for a name on low memory):

Paste and drag & drop of files into a disk folder (our own copy / move routine, `CImpDropTarget::ProcessClipboardData`) store each source and map name through `CCopyMoveRecord::AllocChars`. When the UTF-8 conversion fails, the wide overload converts the name through the ANSI code page (`WideCharToMultiByte(CP_ACP, ...)` - best-fit mapping, "voilà" -> "voila" = another file, a Move would act on it), and the narrow overload keeps the raw code-page bytes as if they were UTF-8. `SalWToU8Alloc` takes every UTF-16 text (WTF-8, feature 066), so the wide fallback is reached only on low memory; its comment ("invalid UTF-16") is out of date. Feature 259 removed the same fallbacks from `IsSimpleSelection`; these two were outside its item.

## Evidence

By reading at f48b4167:

- `src/toolbar5.cpp`, `GetPathFromDataObject`: `strcpy(path, fileA)` into the caller's
  `char[MAX_PATH]` when the data has narrow names (`fWide` = 0). The wide branch falls back to
  `WideCharToMultiByte(CP_ACP, ...)`.
- `src/editwnd.cpp`, around line 1374: paths of 260 and more units are ignored; the same code-page
  fallback.
- `src/viewer3.cpp`, `WM_DROPFILES`: `DragQueryFileW` into `WCHAR[MAX_PATH]` returns a cut name that
  is not recognised as cut; `DragQueryFile` (A) is the fallback.

The overflow needs a source program that offers narrow names; not driven.

Merged from `paste-and-drop-of-our-own-files-keep-a-code-page-fallback` (Paste and drop of our own files keep a code-page fallback for a name on low memory):

By reading at 16c7b517: `src/shellib.cpp:101-121` `CCopyMoveRecord::AllocChars(const wchar_t*)` (CP_ACP fallback), `src/shellib.cpp:82-99` `CCopyMoveRecord::AllocChars(const char*)` (raw bytes when `LegacyAToU8Alloc` fails). Found by the review of feature 259 (`specs/259-long-name-refusals/fix-log.md` *Review*, SHOULD 2, and *Limits left*).

## Expected

All three take the whole wide path of any length the program supports, or refuse it with a message.
Nothing is cut or converted through the code page, and a malformed or narrow data block cannot write
past a buffer.

Merged from `paste-and-drop-of-our-own-files-keep-a-code-page-fallback` (Paste and drop of our own files keep a code-page fallback for a name on low memory):

A failed conversion leaves the record without a name (NULL) and the caller refuses the operation (as for low memory - the caller already stops when a record cannot be created); no code-page or raw-byte name ever reaches the copy / move. The wide overload's comment says what really fails.

## Decisions

- Path and name lengths follow Windows: count UTF-16 units as Windows does, never UTF-8 bytes, and apply the limit Windows has at that place. Compatibility with Windows has priority over every other reason to keep a limit (2026-12-20)
- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20)

## Approach

One shared reader of the first path of a `CF_HDROP` block into a heap string, bounded by the size of the
memory block, with a pure part tested in `saltests`.

## Notes

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

Merged from `paste-and-drop-of-our-own-files-keep-a-code-page-fallback` (Paste and drop of our own files keep a code-page fallback for a name on low memory):

Check the callers of `CCopyMoveRecord` (`ProcessClipboardData` wide / ANSI loops, the `mapA` / `mapW` map names) for how a NULL `FileName` / `MapName` is treated before changing - a NULL `MapName` means "no map name" today, so a failed map conversion must be told apart from "none".

2026-12-20: see also `drop-onto-user-menu-bar-command-line-or-viewer-long-names`, the same fallback in three other drop targets.

2026-12-20: the maintainer merged related items into this one to save runs; every *Expected* above, its own and the merged ones, is part of this item.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — relations added
- 2026-12-20 — moved to Next
- 2026-12-20 — maintainer decision 2026-12-20 recorded: lengths follow Windows
- 2026-12-20 — Problem of paste-and-drop-of-our-own-files-keep-a-code-page-fallback merged in
- 2026-12-20 — Evidence of paste-and-drop-of-our-own-files-keep-a-code-page-fallback merged in
- 2026-12-20 — Expected of paste-and-drop-of-our-own-files-keep-a-code-page-fallback merged in
- 2026-12-20 — Notes of paste-and-drop-of-our-own-files-keep-a-code-page-fallback merged in
- 2026-12-20 — merged with paste-and-drop-of-our-own-files-keep-a-code-page-fallback to save runs (maintainer 2026-12-20)
- 2026-12-20 — merge note
- 2026-12-20 — maintainer decisions 2026-12-20: never split, ten attempts
- 2026-12-21 — verified at eb5178e6a: still present at eb5178e6a: copied branches in a scratch program - narrow 400-byte name overwrites past char[MAX_PATH], 87 CJK fall back to CP_ACP question marks, command line refuses 300 units, viewer DragQueryFileW cuts 300 to 259
- 2026-12-21 — run started, feature 516
