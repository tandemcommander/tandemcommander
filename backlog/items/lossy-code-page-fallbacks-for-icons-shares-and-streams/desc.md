---
title: Remaining code-page conversions: fix the lossy ones, sort the rest
type: bug
status: in-progress
severity: 4
area: encoding
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-22
verified: 2026-12-22 55acc26d1
effort: L
feature: 526
related: [command-line-comspec-read-wide, decide-ship-network-plugin-nethood, encoding-sites-069-chose-not-to-convert, getshobjectname-code-page-cut-server-links, sort-the-remaining-code-page-conversions, under-a-code-page-that-cannot-write-the-ui-language-loadstr]
depends-on: []
reason: -
---

# Remaining code-page conversions: fix the lossy ones, sort the rest

## Problem

Some places turn a correct wide name into the system code page. Letters the code page does not have
become question marks or look-alikes: the icon of a program in such a folder is missing, a shared folder
with a long foreign path is not recognised, and the list of alternate streams shows question marks.

Merged from `getshobjectname-code-page-cut-server-links` (GetSHObjectName converts through CP_ACP and cuts at MAX_PATH (server links)):

`GetSHObjectName` (`shellib.cpp`) converts with `CP_ACP` into UTF-8 code and `GetSHObjectName(..., MAX_PATH)` cuts - used by the server-link branch of shortcuts, reachable only with a Network plug-in.

Merged from `command-line-comspec-read-wide` (Command line: a COMSPEC path outside ASCII is read through the code page):

A command typed into the command line under the panels is run through `%COMSPEC%` (cmd /C or /K). The program reads COMSPEC with the code-page (A) call and hands the result to `SalCreateProcess`, which takes UTF-8: a COMSPEC with letters outside ASCII (e.g. a shell in a folder with accented or CJK letters) becomes another name or `?` and the command does not start. The length limit of the command line (`GetCmdLineLimit`) is also computed from the A read. Narrow: COMSPEC almost always is `C:\Windows\system32\cmd.exe`.

Merged from `sort-the-remaining-code-page-conversions` (Sort the remaining code-page conversions into names and real code-page data):

About 300 lines still use the system code page. Some convert names, which is wrong; others read data that
really is in the code page, such as old text files and passwords of old configurations. Without the
distinction nobody can tell what the Windows setting "Beta: Use Unicode UTF-8" or the manifest option
`activeCodePage=UTF-8` would break.

## Evidence

By reading at f48b4167:

- `src/geticon.cpp`, `SalGetIconFromPIDL`: the path from `IExtractIconW` is converted with `CP_ACP`
  without a check; `IExtractIconA` is tried first.
- `src/shares.cpp`, around line 127: `CP_ACP` fallback for share name, path and remark when the UTF-8
  form does not fit 260 bytes.
- `src/fileswn6.cpp`, around line 1862: names of alternate streams are converted with `CP_ACP`.
- `src/shiconov.cpp:266, 1029` and `src/pack1.cpp`, around lines 501 and 1005: reported by two outside
  tools, not checked.

Merged from `getshobjectname-code-page-cut-server-links` (GetSHObjectName converts through CP_ACP and cuts at MAX_PATH (server links)):

Migrated from specs/NEXT-WORK.md §D "From the GitHub issues after 0.1.9" (at 7993914c), L542-544 and L801-802. Feature 128 (`specs/128-shortcut-target-unicode/`), 181.

Merged from `command-line-comspec-read-wide` (Command line: a COMSPEC path outside ASCII is read through the code page):

At 50cf9e7d (by reading):

- `src/editwnd.cpp` `GetCmdLineLimit` (~355): `GetEnvironmentVariable("COMSPEC", cmd, MAX_PATH)`.
- `src/editwnd.cpp` `CEditLine::WindowProc` (~482): `GetEnvironmentVariable("COMSPEC", cmd, SALCMDLINE_MAXLEN + MAX_PATH)`, then `AddDoubleQuotesIfNeeded`, the `/C` / `/K` and the user's command appended, `SalCreateProcess(NULL, cmd, ...)` (~552).
- The User Menu's batch route already reads it with `SalGetEnvVarU8` (`src/mainwnd4.cpp` ~1140, feature 226).
- Recorded with feature 226's leftovers ("`editwnd.cpp:355/482` read COMSPEC with the A call"); split from `user-menu-messages-and-folder-leftovers`.

Merged from `sort-the-remaining-code-page-conversions` (Sort the remaining code-page conversions into names and real code-page data):

Counted at f48b4167 in `src/*.cpp` and `src/*.h`: 181 lines with `CP_ACP` in the core, 123 in plug-ins, 43 with
`GetACP(`. The program does not set `activeCodePage` (`src/manifest.xml`; decided in
`specs/004-long-paths-unicode/research.md`, R3). Users can switch the whole system to code page 65001;
features 464 and 465 fixed defects of that mode.

## Expected

These places keep the name in UTF-8 or UTF-16 to the end. A name that does not fit gets a larger buffer,
never a conversion to the code page.

Merged from `getshobjectname-code-page-cut-server-links` (GetSHObjectName converts through CP_ACP and cuts at MAX_PATH (server links)):

A server link's name is converted wide -> UTF-8 and kept whole.

Merged from `command-line-comspec-read-wide` (Command line: a COMSPEC path outside ASCII is read through the code page):

Both sites read COMSPEC with `SalGetEnvVarU8` (UTF-8); an unset or too long COMSPEC behaves as today (empty -> the user's command alone; check what that does and keep it, or refuse aloud); `tools/check_encoding.py --strict` stays `TOTAL: 0`. A probe or a by-reading note shows a non-ASCII COMSPEC (a copy of cmd.exe in a folder with Czech letters, set for the probe's process only) runs the typed command.

Merged from `sort-the-remaining-code-page-conversions` (Sort the remaining code-page conversions into names and real code-page data):

Every such line is sorted: a name (with the item or fix that removes it), real code-page data, or a
fallback. Data that code page 65001 would misread is named, with what it would take. The result is a
recommendation to the maintainer whether to set `activeCodePage=UTF-8`; nothing is switched on here.

## Decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20)

## Notes

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

Merged from `getshobjectname-code-page-cut-server-links` (GetSHObjectName converts through CP_ACP and cuts at MAX_PATH (server links)):

Reachability: the server-link branch runs only with a Network plug-in (nethood), which is off by default (`plugins.cfg`); with the default build the defect is not reachable, hence severity 2 and a low place in *Next*. If `decide-ship-network-plugin-nethood` enables the plug-in, it becomes reachable and should move up. NEXT-WORK listed it under *Code work an agent can do* with no park decision; the migration had parked it on its own judgement, the migration review (S5) reopened it.

2026-12-20: belongs to the same series as `lossy-code-page-fallbacks-for-icons-shares-and-streams`; the two can share the wide helper.

Merged from `command-line-comspec-read-wide` (Command line: a COMSPEC path outside ASCII is read through the code page):

The policy check `SystemPolicies.GetMyCanRun(cmd)` gets the same buffer - check that it takes UTF-8.

2026-12-20: part of the encoding series that starts with `forbid-code-page-windows-file-calls-in-the-core`.

Merged from `sort-the-remaining-code-page-conversions` (Sort the remaining code-page conversions into names and real code-page data):

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

2026-12-20: the maintainer merged related items into this one to save runs; every *Expected* above, its own and the merged ones, is part of this item.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — relations added
- 2026-12-20 — moved to Next
- 2026-12-20 — Problem of getshobjectname-code-page-cut-server-links merged in
- 2026-12-20 — Evidence of getshobjectname-code-page-cut-server-links merged in
- 2026-12-20 — Expected of getshobjectname-code-page-cut-server-links merged in
- 2026-12-20 — Notes of getshobjectname-code-page-cut-server-links merged in
- 2026-12-20 — Problem of command-line-comspec-read-wide merged in
- 2026-12-20 — Evidence of command-line-comspec-read-wide merged in
- 2026-12-20 — Expected of command-line-comspec-read-wide merged in
- 2026-12-20 — Notes of command-line-comspec-read-wide merged in
- 2026-12-20 — Problem of sort-the-remaining-code-page-conversions merged in
- 2026-12-20 — Evidence of sort-the-remaining-code-page-conversions merged in
- 2026-12-20 — Expected of sort-the-remaining-code-page-conversions merged in
- 2026-12-20 — Notes of sort-the-remaining-code-page-conversions merged in
- 2026-12-20 — merged with getshobjectname-code-page-cut-server-links, command-line-comspec-read-wide, sort-the-remaining-code-page-conversions to save runs (maintainer 2026-12-20)
- 2026-12-20 — merge note
- 2026-12-20 — maintainer decisions 2026-12-20: never split, ten attempts
- 2026-12-21 — dependency forbid-code-page-windows-file-calls-in-the-core done in feature 520
- 2026-12-22 — verified at 55acc26d1: still present at 55acc26d1: sandbox probe on the before build - stream names shown as ??, list cut after 109 of 200, a COMSPEC in a CJK folder does not run the command; the rest by reading
- 2026-12-22 — run started, feature 526
