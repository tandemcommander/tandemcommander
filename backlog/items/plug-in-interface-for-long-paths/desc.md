---
title: Plug-in file systems and archives work with paths longer than 259 bytes
type: feature
status: in-progress
severity: 4
area: plugin-api
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-22
verified: 2026-12-22 ea4a42b4f
effort: L
feature: 528
related: [changing-to-a-plug-in-path-cuts-the-name-to-focus-at-259, ftp-local-long-paths, registry-editor-shows-up-to-five-too-long-boxes-on-each, relative-path-under-a-deep-plug-in-file-system-path-is]
depends-on: []
reason: -
---

# Plug-in file systems and archives work with paths longer than 259 bytes

## Problem

Paths of plug-in file systems (FTP, SFTP, Registry Editor, portable devices) and folder paths inside
archives are limited to 259 bytes by the plug-in interface. A longer archive member is left out of the
listing with a message; a deep remote folder cannot be opened.

Merged from `relative-path-under-a-deep-plug-in-file-system-path-is` (Relative path under a deep plug-in file-system path is refused: the core buffer for GetFullFSPath is MAX_PATH):

When the user types a path relative to the current location of a plug-in file system (Change
Directory, Shift+F7, or the command line `cd`), the core asks the plug-in for the full path into
`char absFSPath[MAX_PATH]`. A full path over 259 bytes of UTF-8 (`fs-name:` included) cannot be
returned, so feature 380 makes the Registry Editor refuse it ("too long path name") instead of
handing back a cut path. Under a deep key (for example 150 Latin or 60 CJK letters of key names)
every relative path is therefore refused, although the plug-in can show and open such keys when the
whole path is typed. Other FS plug-ins (FTP, SFTP, Folders, Undelete, Portables, Nethood, demoplug)
get the same 260-byte buffer.

Merged from `registry-editor-shows-up-to-five-too-long-boxes-on-each` (Registry Editor shows up to five too-long boxes on each Enter below a 259-byte key):

When the Registry Editor's panel shows a key whose `reg:` path is longer than 259 bytes (reached by
Enter down a chain of keys - the plug-in allows a key path of up to 511 characters), every Enter,
also on "..", shows three to five boxes "Unable to finish operation because of too long path name"
that the user has to confirm one by one. The core asks the plug-in for its current path into
`char[MAX_PATH]` buffers (directory line, path history, the backup of the current path before a
change, ...); the plug-in cannot return it there and, since feature 380, refuses with a box instead of
cutting it. Nothing is lost - the panel does reach and list the key - but walking through deep keys
means a stream of error boxes.

Merged from `changing-to-a-plug-in-path-cuts-the-name-to-focus-at-259` (Changing to a plug-in path cuts the name to focus at 259 bytes and may focus another item):

`CFilesWindow::ChangePathToPluginFS` copies the name it should focus after the change
(`suggestedFocusName`) into `char backup3[MAX_PATH]` with `lstrcpyn`. A name over 259 bytes of UTF-8
is cut, possibly inside a character, and the panel then focuses the item whose name is the cut text
(if one exists) or nothing. Reached for example by the Registry Editor's Find window, *Focus*, on a
value or key whose UTF-8 name is over 259 bytes (a key name may hold 255 characters - up to 765
bytes; the plug-in's value names up to 511 characters), and by every plug-in that calls
`ChangePanelPathToPluginFS` with a focus name. The path itself is refused correctly when it is too
long (`strlen(fsUserPart) >= MAX_PATH` → `IDS_TOOLONGPATH`). Breaks "a path or name is never cut";
the wrong focus may lead the user's next key press to another item.

## Evidence

At f48b4167: `src/fileswn3.cpp`, around line 2095 (user part of a plug-in path), `src/fileswn8.cpp:763` and
`:1001` (copy into an archive or plug-in path), `src/common/sallistingname.h` (folder part of an archive
listing at most 255 bytes), `src/plugins/sftp/fs.cpp:672, 756`. Interface: `src/plugins/shared/spl_fs.h`,
version 111. The archive limit was confirmed by a Sandbox test of 0.6.1.

Merged from `relative-path-under-a-deep-plug-in-file-system-path-is` (Relative path under a deep plug-in file-system path is refused: the core buffer for GetFullFSPath is MAX_PATH):

- Core caller: `src/fileswn3.cpp` (at 89c410a1 around line 2011 `char absFSPath[MAX_PATH]; // plugin
  FS paths keep the legacy convention`, and around line 2280 the call
  `GetFullFSPath(HWindow, ..., absFSPath, MAX_PATH, success)` in the `IDS_INCOMLETEFILENAME` branch).
- Interface: `src/plugins/shared/spl_fs.h` `CPluginFSInterfaceAbstract::GetFullFSPath` - "'path' is a
  buffer of 'pathSize' characters ... the buffer size is a BYTE count".
- Feature 380 probe `specs/380-regedt-full-path-cut/probe/regpath380_probe.ps1`, rows LONG and CJK:
  the refusal at 294 / over 259 bytes.

Merged from `registry-editor-shows-up-to-five-too-long-boxes-on-each` (Registry Editor shows up to five too-long boxes on each Enter below a 259-byte key):

- Probe `specs/494-regedt-topindex-deep/probe/topindex494_probe.ps1`, `result_after.txt` (at the
  494 branch): row DEEP `done: down 1 (3 msg), down 2 (5 msg), down 3 (5 msg), up 1 (5 msg),
  up 2 (5 msg), up 3 (2 msg)` - the counts are boxes answered OK; the first run of the probe before
  494 showed their text: `[#32770 'Registry Editor - Error'] Unable to finish operation because of
  too long path name.`
- Plug-in: `src/plugins/regedt/fs2.cpp` `CPluginFSInterface::GetCurrentPath` (`WCHAR buf[MAX_PATH]`,
  `GetCurrentPathW(buf, MAX_PATH)`, `Error(IDS_LONGNAME)` through `GetCurrentPathW`, and
  `WStrToU8(userPart, MAX_PATH, buf)`).
- Core callers with `char[MAX_PATH]` buffers (at cc7e41fd): `src/fileswn2.cpp`
  `ChangePathToPluginFS` (`char currentPath[MAX_PATH]` before the change), `src/fileswn1.cpp`
  `GetGeneralPath`, `src/fileswn2.cpp` `ChangeActualPathData` callers (`char curPath[MAX_PATH]`),
  `src/mainwnd4.cpp` (`DirHistory->RemoveActualPath`).
- Interface: `src/plugins/shared/spl_fs.h` `CPluginFSInterfaceAbstract::GetCurrentPath(char* userPart)`
  - a `MAX_PATH` buffer by contract.

Merged from `changing-to-a-plug-in-path-cuts-the-name-to-focus-at-259` (Changing to a plug-in path cuts the name to focus at 259 bytes and may focus another item):

Found by the independent review of feature 380 (`specs/380-regedt-full-path-cut/fix-log.md`,
*Review*, NOTE 3); confirmed by reading at 89c410a1: `src/fileswn2.cpp`
`CFilesWindow::ChangePathToPluginFS`, `char backup3[MAX_PATH]; ... lstrcpyn(backup3,
suggestedFocusName, MAX_PATH);` (around line 3114). Entry from plug-ins:
`src/zip.cpp` `CSalamanderGeneral::ChangePanelPathToPluginFS`; Registry Editor caller
`src/plugins/regedt/menu.cpp` `MID_FOCUS` (name buffer `3 * MAX_KEYNAME` bytes). Not reproduced in
the GUI.

## Expected

- A plug-in that declares support gets and returns long paths through functions added to the interface.
- Older plug-ins keep loading and working with the present limit.
- SFTP, FTP and the archive plug-ins use it; a path over the new limit is still refused, never cut.
- The contract is in `specs/NNN-*/contracts/` and the version in `spl_vers.h`.

Merged from `relative-path-under-a-deep-plug-in-file-system-path-is` (Relative path under a deep plug-in file-system path is refused: the core buffer for GetFullFSPath is MAX_PATH):

The core passes a buffer large enough for any plug-in FS path (for example `SAL_MAX_PATH_UTF8`
bytes) with that size as `pathSize`, and the code after the call (`CHANGE_AGAIN_NO_DLG`, the
`ChangePathToPluginFS` route) accepts a path of that length; each FS plug-in's `GetFullFSPath` is
checked for assuming `MAX_PATH` instead of `pathSize`. A relative path under a deep registry key then
works; a full path over the new limit is still refused, never cut.

Merged from `registry-editor-shows-up-to-five-too-long-boxes-on-each` (Registry Editor shows up to five too-long boxes on each Enter below a 259-byte key):

Walking down and up a chain of keys deeper than 259 bytes shows no error box when nothing failed for
the user; the directory line and history either hold the whole path or leave the deep path out
without a message - never a cut path.

Merged from `changing-to-a-plug-in-path-cuts-the-name-to-focus-at-259` (Changing to a plug-in path cuts the name to focus at 259 bytes and may focus another item):

The focus name is kept whole (a heap copy or a `SAL_MAX_PATH_UTF8` buffer), or, when it cannot be
kept, no focus name is used - never a cut one. A probe (Registry Editor Find on a value with a
300-byte name next to a value named by its first 259 bytes) shows the right item focused.

## Decisions

- Extend the plug-in interface for long paths by adding functions; existing ones do not change and older plug-ins keep loading (2026-12-20)
- Path and name lengths follow Windows: count UTF-16 units as Windows does, never UTF-8 bytes, and apply the limit Windows has at that place. Compatibility with Windows has priority over every other reason to keep a limit (2026-12-20)
- Support Windows as fully as possible, or better: where the system allows more than its own tools such as Explorer do, the program uses it (2026-12-20)
- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20)

## Approach

Write the contract first and review it independently. Archive listings and file systems may become two
runs; then the first one delivers the contract and one plug-in as proof.

## Notes

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

2026-12-20: the maintainer decided the question of the code-page services (option B, `plugin-ansi-services-interface-decision`). That item comes first and sets the rules for new services (encoding, buffer sizes); follow its contract here.

Merged from `relative-path-under-a-deep-plug-in-file-system-path-is` (Relative path under a deep plug-in file-system path is refused: the core buffer for GetFullFSPath is MAX_PATH):

Not verified: whether the code after the call (path history, the panel's stored FS path) accepts
paths over `MAX_PATH` - measure first. Plug-ins that ignore `pathSize` would then overrun nothing (a
larger buffer), but those that write `MAX_PATH` into it explicitly need a look. Severity 3: a refusal,
not a wrong result, reached only under deep keys.

2026-12-20: `plug-in-interface-for-long-paths` adds long paths to the interface. Do this item after it and use its path type.

Merged from `registry-editor-shows-up-to-five-too-long-boxes-on-each` (Registry Editor shows up to five too-long boxes on each Enter below a 259-byte key):

Severity 4: a nuisance (several boxes per step), no data at risk. A real fix needs a longer current
path from the plug-in (a plug-in interface change - maintainer-owned) or a core decision to ask
without a message; related to `relative-path-under-a-deep-plug-in-file-system-path-is` (the same
260-byte buffer for typed relative paths). Found while measuring feature 494; not fixed there (the
fix needs the plug-in interface).

A plug-in-only option exists (review of 494): `CPluginFSInterface::GetCurrentPath` (`fs2.cpp`) could
return FALSE without a box; the core callers that only display or record the path then skip
(`fileswn2.cpp` around 1734 / 1846 / 1877, `mainwnd4.cpp` around 91, `fileswn1.cpp` around 201). It
was not taken in 494 because it reverses feature 380's deliberate choice (refuse with a message) and
leaves the directory line and history silently without the deep path - a trade-off for the
maintainer, and every core caller (also `fileswn2.cpp` `ChangePathToPluginFS`'s backup of the
current path) would have to be checked for what a silent FALSE does there.

Merged from `changing-to-a-plug-in-path-cuts-the-name-to-focus-at-259` (Changing to a plug-in path cuts the name to focus at 259 bytes and may focus another item):

Severity 3: focus only, narrow (names over 259 bytes); raise it if a probe shows the cut name
focusing an existing other item.

2026-12-20: part of the long-path series; see `plug-in-interface-for-long-paths`.

2026-12-20: the maintainer merged related items into this one to save runs; every *Expected* above, its own and the merged ones, is part of this item.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — edited Decisions
- 2026-12-20 — relations added
- 2026-12-20 — moved to Next
- 2026-12-20 — order against the code-page services recorded
- 2026-12-20 — the limits of 097 and 101 are open again; rule of Windows lengths added
- 2026-12-20 — maintainer decision 2026-12-20 recorded: as good as Windows or better
- 2026-12-20 — Problem of relative-path-under-a-deep-plug-in-file-system-path-is merged in
- 2026-12-20 — Evidence of relative-path-under-a-deep-plug-in-file-system-path-is merged in
- 2026-12-20 — Expected of relative-path-under-a-deep-plug-in-file-system-path-is merged in
- 2026-12-20 — Notes of relative-path-under-a-deep-plug-in-file-system-path-is merged in
- 2026-12-20 — Problem of registry-editor-shows-up-to-five-too-long-boxes-on-each merged in
- 2026-12-20 — Evidence of registry-editor-shows-up-to-five-too-long-boxes-on-each merged in
- 2026-12-20 — Expected of registry-editor-shows-up-to-five-too-long-boxes-on-each merged in
- 2026-12-20 — Notes of registry-editor-shows-up-to-five-too-long-boxes-on-each merged in
- 2026-12-20 — Problem of changing-to-a-plug-in-path-cuts-the-name-to-focus-at-259 merged in
- 2026-12-20 — Evidence of changing-to-a-plug-in-path-cuts-the-name-to-focus-at-259 merged in
- 2026-12-20 — Expected of changing-to-a-plug-in-path-cuts-the-name-to-focus-at-259 merged in
- 2026-12-20 — Notes of changing-to-a-plug-in-path-cuts-the-name-to-focus-at-259 merged in
- 2026-12-20 — merged with relative-path-under-a-deep-plug-in-file-system-path-is, registry-editor-shows-up-to-five-too-long-boxes-on-each, changing-to-a-plug-in-path-cuts-the-name-to-focus-at-259 to save runs (maintainer 2026-12-20)
- 2026-12-20 — merge note
- 2026-12-20 — maintainer decisions 2026-12-20: never split, ten attempts
- 2026-12-21 — dependency one-path-length-rule-and-the-recycle-bin-limit done in feature 518
- 2026-12-22 — related item 259-byte-limits-kept done in feature 524
- 2026-12-22 — related item plugin-ansi-services-interface-decision done in feature 527
- 2026-12-22 — verified at ea4a42b4f: measured at ea4a42b4f: probe 494 DEEP shows 3 to 5 too-long boxes per step, probe 380 LONG and CJK refuse a relative path over 259 bytes; archive listing limit of 255 bytes read in sallistingname.h
- 2026-12-22 — run started, feature 528
