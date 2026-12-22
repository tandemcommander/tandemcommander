---
title: Path limits in the core count bytes instead of characters as Windows does
type: bug
status: in-progress
severity: 5
area: long-paths
source: leftover:097
who: agent
created: 2026-10-03
updated: 2026-12-22
verified: 2026-12-22 66a4223ab
effort: L
feature: 524
related: [archive-update-copy-selected-to-refuses-long-targets, compare-directories-misses-a-case-only-pair-beside-a-soft, compare-directories-refuses-paths-over-259-bytes, fixed-path-buffers-in-the-core-replaced-by-a-path-type, plug-in-interface-for-long-paths, rescue-path-goes-to-the-windows-drive-root-when-documents, the-archiver-auto-configuration-folder-list-shows-a-259-byte, user-menu-list-commands-refused-when-the-first-selected-item]
depends-on: []
reason: -
---

# Path limits in the core count bytes instead of characters as Windows does

## Problem

Several limits were kept at 259 or 519 bytes of UTF-8 (features 097 and 101). Windows does not count
bytes: it counts characters, exactly UTF-16 units. A path of 87 Chinese or 130 Cyrillic letters is
therefore refused although Windows and the external program would accept it. Some of these limits do not
exist in Windows at all for a program that supports long paths, as this one does.

Merged from `compare-directories-refuses-paths-over-259-bytes` (Compare Directories stops at paths over 259 bytes):

Comparing with subfolders or by content puts full paths into 260-byte buffers. One deeper file or folder
ends the whole comparison with "name too long", although the panels and copying work with such paths.
With Chinese names about 87 letters are enough.

Merged from `archive-update-copy-selected-to-refuses-long-targets` (Archive Update: Copy Selected To refuses an edited member whose target path is over 259 units):

When leaving an archive with edited members, the Archive Update dialog offers *Copy Selected To...* as the way to keep an edit that cannot be packed back. It copies each copy to the chosen folder + the member's folder inside the archive + its name through `SHFileOperationW`, and refuses with "too long name" when that target (or the source) has more than `MAX_PATH - 1` UTF-16 units. Since feature 275, F4 edits members whose path inside the archive has up to about 1,021 bytes (a folder part of up to 255 bytes + a name of up to 255 units), so for a deep member with long names the escape route is always refused; the user is left with *Update All* (which works) or *Ignore*, which discards the edit. Nothing is cut and nothing is lost silently - the refusal is shown.

Merged from `user-menu-list-commands-refused-when-the-first-selected-item` (User Menu list commands refused when the first selected item does not fit 259 bytes):

A User Menu command that handles the items as a group (`$(ListOfSelectedNames)`,
`$(ListOfSelectedFullNames)`) is still expanded with the FIRST selected item's folder and name
(for `$(FullName)`-like variables and the Initial Directory). When that first item's folder + name
has 260 or more bytes, the command is refused with "too long name" although the list itself holds
every name whole (feature 280 made the panel's full-name list whole). The same selection with a
short item sorting first runs. In a folder of 260 or more bytes the list is built but always
refused (the item's folder is the command's current folder - MAX_PATH).

Merged from `rescue-path-goes-to-the-windows-drive-root-when-documents` (Rescue path goes to the Windows drive root when Documents needs more than 259 bytes):

The rescue path ("If the path is inaccessible, go to Documents", Configuration > Drives) holds
`MAX_PATH` bytes. Since feature 386 a Documents folder whose UTF-8 path needs more than 259 bytes
(fewer than 260 UTF-16 units, e.g. 90 CJK letters) is refused there instead of cut, and the panel
falls back to the root of the Windows drive - no longer another folder, but not Documents either.
The settings page shows the drive root in its field for such a user, and plug-ins asking for
`SALCFG_IFPATHISINACCESSIBLEGOTO` get it as well.

Merged from `the-archiver-auto-configuration-folder-list-shows-a-259-byte` (The archiver auto-configuration folder list shows a 259-byte path cut and stores it cut):

In Options > Configuration > Archivers auto-configuration, the in-place edit of a folder accepts a path of 259 UTF-8 bytes (feature 468 measures it whole), but when the folder is opened again with F2 the list hands the edit only 258 bytes of it, cut by bytes - possibly in the middle of a letter. Pressing Enter without a change then stores the shorter path, possibly ending in half a character (invalid UTF-8): the folder the user entered is silently replaced by another one.

## Evidence

specs/NEXT-WORK.md item 5, *An archive whose path is longer than 259 bytes could not be opened* - *Left by 097, each with its reason* (L1532-1542 at 7993914c); `specs/097-archive-long-path/fix-log.md`; `specs/101-small-leftovers/fix-log.md` (the relative path refusal at about level 129, ~L264). Migrated from specs/NEXT-WORK.md §C *Decided - not to do* (L478, at 7993914c).

At f48b4167, by reading:

- External archivers: `src/pack1.cpp` (listing and unpacking) and `src/pack2.cpp` (packing) hold archive,
  folder and list-file names in `char[MAX_PATH]` and refuse a longer name in bytes.
- `-L`, `-R`, `-A`: `src/tasklist.h`, `CCommandLineParams` has `char[2 * MAX_PATH]` for each path; the
  structure lies in memory shared between running instances, also of different versions.
- Hot paths: `SetUnescapedHotPath` in `src/fileswn1.cpp` and the callers of `GetExpandedHotPath` work
  with `2 * MAX_PATH` bytes.
- The program declares `longPathAware` (`src/manifest.xml`) and uses the `\\?\` form for its own work.

Merged from `compare-directories-refuses-paths-over-259-bytes` (Compare Directories stops at paths over 259 bytes):

By reading at f48b4167, `src/mainwnd5.cpp`: the directory reader around line 555 (`char path[MAX_PATH]`),
the recursion around line 1228, and the comparison by content around line 1563 (`leftFilePath`,
`rightFilePath`). A path that does not fit sets `canceled` and shows `IDS_TOOLONGNAME`. The files are
then opened with wrappers that do support long paths. A Sandbox test with paths of about 300 characters
passed; it may not have reached these places. Measure first.

Merged from `archive-update-copy-selected-to-refuses-long-targets` (Archive Update: Copy Selected To refuses an edited member whose target path is over 259 units):

At 97384331 (+ feature 275's branch): `src/salamdr3.cpp` `CFileTimeStamps::CopyFilesTo` - `tooLongName |= SalU8ToW(name, -1, NULL, 0) > MAX_PATH;` for the source and for `path + ZIPRoot + FileName`, the wide names in `WCHAR nameW[MAX_PATH]`, then `SalMessageBox(parent, LoadStr(IDS_TOOLONGNAME), ...)`; `char path[MAX_PATH]` from `GetTargetDirectory`. Review of feature 275, N1 (`specs/275-arcmember-long-path/fix-log.md`, *Review*). By reading; driving it needs the folder browser (the person-step `editing-long-named-archive-members-the-rows-the-feature-260` names it).

Merged from `user-menu-list-commands-refused-when-the-first-selected-item` (User Menu list commands refused when the first selected item does not fit 259 bytes):

Feature 280, review 1 NOTE (`specs/280-user-menu-long-paths/fix-log.md`, section *Review*):
`s3` holding `0<90 CJK letters>.txt` and `a.txt`, both selected, an item with
`$(ListOfSelectedFullNames)` - "too long name"; the same pair where `a.txt` sorts first - runs.
Sites at the merge of 280: `src/mainwnd4.cpp` `CMainWindow::UserMenu` (the refusal of an item of
MAX_PATH+ bytes after `getNextFile`) and `ExpandCommand2` (folder + name over 259 bytes).
Behaviour unchanged from before 280 (not a regression).

Merged from `rescue-path-goes-to-the-windows-drive-root-when-documents` (Rescue path goes to the Windows drive root when Documents needs more than 259 bytes):

Feature 386 (`specs/386-mydocs-path-whole/spec.md`, *Clarifications* and *Assumptions*;
`fix-log.md`, *T005-T011*), branch `386-mydocs-path-whole`: `src/salamdr6.cpp`
`GetIfPathIsInaccessibleGoTo(char* path, BOOL forceIsMyDocs)` calls
`GetMyDocumentsOrDesktopPath(path, MAX_PATH)`; its callers hold `MAX_PATH` buffers:
`src/fileswn2.cpp` `ChangeToRescuePathOrFixedDrive` (`ifPathIsInaccessibleGoTo[MAX_PATH]`),
`CFilesWindow::ChangePathToDisk` (`ifPathIsInaccessibleGoTo[MAX_PATH]`; the third call writes into
the `SAL_MAX_PATH_UTF8` heap `changedPath`), `src/dialogs5.cpp` (the settings page,
`EditLine(IDE_DRVSPEC_ONERRGOTO, path, MAX_PATH)`), `src/mainwnd2.cpp` (configuration load),
`src/zip.cpp` (`SALCFG_IFPATHISINACCESSIBLEGOTO`, limited to `MAX_PATH` for plug-ins). The
configuration value `Configuration.IfPathIsInaccessibleGoTo` is `MAX_PATH` too. Not driven in the
GUI: the rescue route needs a root that exists but cannot be listed (386 fix-log).

Merged from `the-archiver-auto-configuration-folder-list-shows-a-259-byte` (The archiver auto-configuration folder list shows a 259-byte path cut and stores it cut):

Review 4 of feature 468 (reading, not driven): src/packac.cpp, the EDTLBN_GETDISPINFO edtlbGetData handler copies with strncpy_s(dispInfo->Buffer, dispInfo->BufferLen /* MAX_PATH - 1 = 259 */, path, _TRUNCATE) - at most 258 bytes plus the terminator, cut by bytes. CEditListBox::OnSaveEdit (src/edtlbwnd.cpp) accepts up to 259 bytes (SalWindowTextFitsU8(edit, MAX_PATH)). Pre-existing on main (992298da). The same mechanism was fixed for Find options in feature 468 (src/finddlg2.cpp, edtlbSetData: an unchanged cut text keeps the whole name).

## Expected

Lengths are the ones of Windows, counted in UTF-16 units:

| Where | Limit |
|---|---|
| The program's own work with files; `-L`, `-R`, `-A`; hot paths | the long-path limit of Windows, about 32,767 units |
| A place where Windows itself has the short limit, or an external program without long-path support | `MAX_PATH`: 260 units with the terminating zero, so 259 usable |
| One file or folder name on a disk | what the file system allows, 255 units on NTFS |

- A path of 259 Chinese letters works wherever a path of 259 English letters works.
- A path over the limit is refused with a message, never cut.
- Two running versions of the program still hand paths over to each other; an older one gets a path it
  cannot hold refused, not cut.
- The only byte limit left is the buffer of a plug-in built for an interface older than 107.

Merged from `compare-directories-refuses-paths-over-259-bytes` (Compare Directories stops at paths over 259 bytes):

Comparing by content and with subfolders works for any path the program can open. If one item really
cannot be read, the user can skip it and the rest is compared.

Merged from `archive-update-copy-selected-to-refuses-long-targets` (Archive Update: Copy Selected To refuses an edited member whose target path is over 259 units):

*Copy Selected To...* copies an edited member to a target of any length the file system takes (a long-path capable copy instead of the `MAX_PATH`-limited shell call, or a copy without the member's inner folders when the user agrees), and refuses with a message only when the file system itself cannot take the path.

Merged from `user-menu-list-commands-refused-when-the-first-selected-item` (User Menu list commands refused when the first selected item does not fit 259 bytes):

A group command whose variables do not use the item's own name (only the lists, panel paths,
compare names) runs when the lists hold the names whole, as long as the folder it runs in fits;
otherwise "too long name" as now. Or a recorded decision that the current refusal stays.

Merged from `rescue-path-goes-to-the-windows-drive-root-when-documents` (Rescue path goes to the Windows drive root when Documents needs more than 259 bytes):

With the rescue path set to Documents, a panel whose path became inaccessible opens the whole
Documents folder, however long its UTF-8 form; the settings page shows it whole. What plug-ins get
for `SALCFG_IFPATHISINACCESSIBLEGOTO` stays within the plug-in interface (append-only).

Merged from `the-archiver-auto-configuration-folder-list-shows-a-259-byte` (The archiver auto-configuration folder list shows a 259-byte path cut and stores it cut):

A folder of 259 bytes is shown whole in the in-place edit (copy with the buffer's real size, MAX_PATH), and a path that cannot be shown whole is never stored cut: handed back unchanged it keeps the stored path, or it is cut only at a whole letter and refused on save (CLAUDE.md: a path is never cut). A probe row: a 259-byte folder (CJK letters), F2 + Enter, the stored path unchanged.

## Decisions

- Path and name lengths follow Windows: count UTF-16 units as Windows does, never UTF-8 bytes, and apply the limit Windows has at that place. Compatibility with Windows has priority over every other reason to keep a limit (2026-12-20)
- The limits kept by features 097 and 101 are open again (2026-12-20)
- Support Windows as fully as possible, or better: where the system allows more than its own tools such as Explorer do, the program uses it (2026-12-20)
- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20)

## Approach

1. Use the length function of `one-path-length-rule-and-the-recycle-bin-limit`; add no second one.
2. Enlarge the buffers before changing a check: 259 units can take 777 bytes of UTF-8. A check changed
   first would turn a refusal into an overflow.
3. External archivers: measure with the supported programs what each accepts at 259 and 260 units, also
   as working folder and inside a list file. Where a program supports long paths, do not limit it. A
   16-bit archiver keeps its own rules.
4. Command-line paths: the shared structure may only grow at its end and by raising its `Version`
   (comment in `tasklist.h`), and an older running instance has created a smaller block. Measure new with
   old in both directions.
5. Test at 259 and 260 units with English, accented and Chinese names and with an emoji, which counts as
   two units in Windows.

## Notes

- Windows counts UTF-16 units, not visible characters: an emoji is two units, a decomposed accent one more.
- Folder paths inside an archive, names relative to a packed folder and paths of plug-in file systems
  depend on the plug-in interface: `plug-in-interface-for-long-paths`.
- A plug-in built for an interface older than 107 has buffers of 260 bytes in its own code. Handing it more
  would overwrite its memory, so this one limit stays in bytes for such plug-ins only.
- Clipboard copy from and drop into an archive with a long name were done by feature 160.
- The slug keeps the old wording because slugs never change.

Merged from `compare-directories-refuses-paths-over-259-bytes` (Compare Directories stops at paths over 259 bytes):

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

Merged from `archive-update-copy-selected-to-refuses-long-targets` (Archive Update: Copy Selected To refuses an edited member whose target path is over 259 units):

Low severity: *Update All* packs such edits back correctly (probe 275 row EDITDEEP, 857 bytes); the limit is the shell call's, a refusal with a message.

2026-12-20: use the length rule of `one-path-length-rule-and-the-recycle-bin-limit`; `recycle-bin-delete-that-ends-half-done-is-not-reported` measures `SHFileOperationW` and `IFileOperation`.

Merged from `user-menu-list-commands-refused-when-the-first-selected-item` (User Menu list commands refused when the first selected item does not fit 259 bytes):

Low severity: only selections whose first item has a 260+ byte full name; the user can reorder
the selection. Not verified beyond the review's reproduction.

2026-12-20: part of the long-path series that starts with `one-path-length-rule-and-the-recycle-bin-limit`.

Merged from `rescue-path-goes-to-the-windows-drive-root-when-documents` (Rescue path goes to the Windows drive root when Documents needs more than 259 bytes):

Review 1 of 386 (NOTE 2): the settings page (`src/dialogs5.cpp`, `IDE_DRVSPEC_ONERRGOTO`) and the
configuration load (`src/mainwnd2.cpp`, a configuration without the "Go To My Docs" value) compare
the typed or stored path with `GetIfPathIsInaccessibleGoTo(path, TRUE)` - for such a user that is
the drive root, so the page shows `C:\` for "Documents" and a typed `C:\` switches to the
Documents mode. The same feature's probe drives the rescue route (rows RESCUE-SHORT /
RESCUE-LONG: a subst drive whose folder denies listing).

The plug-in value and the stored configuration are maintainer-owned areas (plug-in interface,
stored data); a feature may need a decision first. Severity 2: only users with such a Documents
folder, and the fallback is a safe folder, not another one.

2026-12-20: part of the long-path series that starts with `one-path-length-rule-and-the-recycle-bin-limit`.

Merged from `the-archiver-auto-configuration-folder-list-shows-a-259-byte` (The archiver auto-configuration folder list shows a 259-byte path cut and stores it cut):

2026-12-20: part of the long-path series that starts with `one-path-length-rule-and-the-recycle-bin-limit`.

2026-12-20: the maintainer merged related items into this one to save runs; every *Expected* above, its own and the merged ones, is part of this item.

## Log

- 2026-10-03 — feature 097: external archivers, older plug-ins and the inner path stay at 259 bytes, -L/-R/-A and hot paths at 519 bytes
- 2026-10-17 — migrated from specs/NEXT-WORK.md §C and 'Recorded, deliberately not on the list' (feature 242)
- 2026-12-20 — extended after the check of the fork comparison, 2026-12-20
- 2026-12-20 — moved to Next position 18 (reopened: reopened: lengths must be counted and limited the way Windows does it, compatibility with Windows has priority; maintainer 2026-12-20)
- 2026-12-20 — severity 3 -> 4: short Chinese or Cyrillic paths are refused although Windows accepts them
- 2026-12-20 — rewritten: lengths follow Windows
- 2026-12-20 — present places listed
- 2026-12-20 — rewritten: lengths follow Windows
- 2026-12-20 — maintainer decision 2026-12-20 recorded
- 2026-12-20 — added
- 2026-12-20 — brought in line with the decision
- 2026-12-20 — maintainer decision 2026-12-20 recorded: as good as Windows or better
- 2026-12-20 — Problem of compare-directories-refuses-paths-over-259-bytes merged in
- 2026-12-20 — Evidence of compare-directories-refuses-paths-over-259-bytes merged in
- 2026-12-20 — Expected of compare-directories-refuses-paths-over-259-bytes merged in
- 2026-12-20 — Notes of compare-directories-refuses-paths-over-259-bytes merged in
- 2026-12-20 — Problem of archive-update-copy-selected-to-refuses-long-targets merged in
- 2026-12-20 — Evidence of archive-update-copy-selected-to-refuses-long-targets merged in
- 2026-12-20 — Expected of archive-update-copy-selected-to-refuses-long-targets merged in
- 2026-12-20 — Notes of archive-update-copy-selected-to-refuses-long-targets merged in
- 2026-12-20 — Problem of user-menu-list-commands-refused-when-the-first-selected-item merged in
- 2026-12-20 — Evidence of user-menu-list-commands-refused-when-the-first-selected-item merged in
- 2026-12-20 — Expected of user-menu-list-commands-refused-when-the-first-selected-item merged in
- 2026-12-20 — Notes of user-menu-list-commands-refused-when-the-first-selected-item merged in
- 2026-12-20 — Problem of rescue-path-goes-to-the-windows-drive-root-when-documents merged in
- 2026-12-20 — Evidence of rescue-path-goes-to-the-windows-drive-root-when-documents merged in
- 2026-12-20 — Expected of rescue-path-goes-to-the-windows-drive-root-when-documents merged in
- 2026-12-20 — Notes of rescue-path-goes-to-the-windows-drive-root-when-documents merged in
- 2026-12-20 — Problem of the-archiver-auto-configuration-folder-list-shows-a-259-byte merged in
- 2026-12-20 — Evidence of the-archiver-auto-configuration-folder-list-shows-a-259-byte merged in
- 2026-12-20 — Expected of the-archiver-auto-configuration-folder-list-shows-a-259-byte merged in
- 2026-12-20 — Notes of the-archiver-auto-configuration-folder-list-shows-a-259-byte merged in
- 2026-12-20 — merged with compare-directories-refuses-paths-over-259-bytes, archive-update-copy-selected-to-refuses-long-targets, user-menu-list-commands-refused-when-the-first-selected-item, rescue-path-goes-to-the-windows-drive-root-when-documents, the-archiver-auto-configuration-folder-list-shows-a-259-byte to save runs (maintainer 2026-12-20)
- 2026-12-20 — merge note
- 2026-12-20 — maintainer decisions 2026-12-20: never split, ten attempts
- 2026-12-21 — review:516 - one more site: user menu item names and commands are stored, loaded (mainwnd2.cpp registry load), checked (dialogs4.cpp feature 251) and run (mainwnd4.cpp ExpandCommand2) in MAX_PATH bytes; feature 516 therefore refuses aloud a file dropped onto the user menu bar whose name or command does not fit 259 bytes (SalUMDropItemTexts); lifting that limit belongs here
- 2026-12-21 — review:516 (round 2) - the previous line is superseded: 516 lifted the user menu limits for an item name and command (load, configuration check, run, icon, tooltip, import) to fewer than 32767 UTF-16 units; still byte-limited here: arguments (USRMNUARGS_MAXLEN), initial directory and icon (MAX_PATH), a name typed in the configuration list (shared list buffer)
- 2026-12-21 — dependency one-path-length-rule-and-the-recycle-bin-limit done in feature 518
- 2026-12-22 — verified at 66a4223ab: present at 66a4223a by reading: pack1/pack2 MAX_PATH bytes for external archivers, -L/-R/-A 520-byte fields, hot paths 2*MAX_PATH, CompareDirs MAX_PATH buffers, CopyFilesTo MAX_PATH, user menu first item, rescue path MAX_PATH, packac strncpy_s 258
- 2026-12-22 — run started, feature 524
