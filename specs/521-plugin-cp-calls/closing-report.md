# Closing report - 521-plugin-cp-calls
Backlog item: forbid-code-page-windows-file-calls-in-plug-ins - The compiler refuses code-page Windows file calls in the plug-ins
Outcome: closed

## What changed

- The guard of feature 520 (`src/common/salnocpcalls.h`: 188 code-page Windows functions
  `#pragma deprecated`, C4995 an error) now binds the shipped plug-ins, their helpers and the shell
  extension: the 21 on plug-ins' `precomp.h` include it last; fcremote (`precomp.h`), tcgitaskpass,
  MD View's `remotefetch.cpp`, DB Viewer's `csvlib.cpp` / `dbflib.cpp` (compiled without the
  precompiled header) and the shell extension's sources (`src/shellext/precomp.h`, the four `.c`
  files, `src/shexreg.c`) include it themselves. The header is not part of the public plug-in SDK:
  plug-ins of other authors are unaffected.
- The 183 C4995 sites of the Debug build were treated (fix-log *Work*): ASCII-only places (resources,
  system DLLs, drive roots, Windows folders) use the wide function; members and local functions named
  like a listed function were renamed; places that pass a user's or the program's name were converted
  (FTP's OpenSSL folder through the new `SplGetModuleFileNameU8`, ZIP's self-extractor icon change and
  settings dialogs, Checksum / PE Viewer code-page fallbacks removed, Portables' configuration key,
  Undelete's drive enumeration); 36 exceptions are marked with their reason
  (`python tools/check_cp_calls.py --list`).
- `tools/check_cp_calls.py`: finds the guarded projects from `salamand.sln` and `plugins.cfg`, scans
  their sources and every file they include, checks the precompiled header and the opt-out sources,
  fails closed on project items it cannot read, reports (never fails) the off plug-ins, the vendored
  projects and the projects not built in x64; `--negative-control` also compiles an added call
  against Checksum's precompiled header (Debug and Release).
- Docs: the 520 line of `CLAUDE.md` extended (since 521 the plug-ins too), `architecture/08-code-standards.md`
  section *The plug-ins (since feature 521)*, the header's comment.

## Measurements (before / after, commands)

- Before (main 4fb089cbe): no plug-in source or project included the guard; the check scanned the core
  only. The guard appended to the 21 plug-ins' `precomp.h`, `build.cmd` Debug: 183 distinct C4995
  sites (`evidence/c4995_debug_before.txt`).
- After: `build.cmd` (Debug x64) and `build.cmd release` - `BUILD SUCCEEDED`, 0 C4995; the shell
  extension built directly (Debug / Release) - 0 C4995; `check_cp_calls.py` - `OK (188 names listed,
  24 guarded plug-in project(s), 90 marked exception(s))`; `--negative-control` Debug and Release - an
  added `CreateFile` / `::GetDriveTypeA` fails with C4995 in the core and in Checksum, a marked one
  compiles (6/6 each). Reviewers' controls: all 54 source folders of the 21 plug-ins refuse an added
  call; every file the guarded compiles read (`CL.read` logs) is scanned.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` - `TOTAL: 0 finding(s)`.
- `python tools/check_cp_calls.py --self-test` - 78 checks, 0 failed.
- `build.cmd full` and `build.cmd full release` (before the reviews), `build.cmd` / `build.cmd release`
  after every review round - succeeded.
- `saltests` - `662211 checks, 0 failed` (`TestModuleName521`).
- GUI probe `probe/cp521_probe.ps1` (hidden desktop, ACP 1250, Debug): 10 PASS / 0 FAIL / 3 NOT DRIVEN
  - F3 on Chinese / Czech names opens CodeView, MD View, DB Viewer and PictView; F5 packs a Chinese
  name into a ZIP in a Czech folder; every exit clean, no handle-tracker message; FTPS-FOLDER,
  SFX-ICON, SFX-SETTINGS unreachable in the shipped build. Registry restored and identical.
- The 085 fetch probe (compiles `remotefetch.cpp` alone, now with `src/plugins/shared` on the include
  path) - PASS.

## Reviews (findings and what was done)

- Second opinion (codex, read-only; agy at its limit): 5 findings, all confirmed and fixed (ZIP folder
  never cut, guard include in a comment / `#if 0`, `.inc` files, `PathIsPrefixA` and shlwapi literals,
  Undelete's uninitialized drive buffer).
- Round 1: no MUST; `Directory.Build.*` scanned; SFX measured unreachable; small notes.
- Round 2: MUST - DB Viewer's sources without the precompiled header (an empty `<PrecompiledHeader>`)
  were not guarded and the check read them as "Use" - fixed; FTPS measured unreachable; sqlite reported.
- Round 3: MUST - Git Client's `..\gc*.cpp` wildcard item was never scanned - fixed (items parsed,
  wildcards expanded, an item naming no file is a finding); other forms of the setting read.
- Round 4: MUST (severity 3) - resource headers and vendored headers read after the guard were not
  scanned - fixed; unreadable item forms fail closed; an opt-out source's guard before its code and
  outside a warning push.
- Round 5: no MUST; severity 1-2 findings (nested imports, a push / pop split across files, a second
  precompiled header) - Inbox by the maintainer's rule.

## Owed to a person (the lines added to the release checklist)

- None. The three rows the probe does not drive are unreachable in the shipped build (no `.sfx`
  package and no OpenSSL libraries ship), so a person cannot check them either.
- No CHANGELOG entry: nothing changes for a user of the shipped build (the user-facing conversions are
  in unreachable code; the rest keeps behaviour and adds a build-time guard). The tree has no
  `[Unreleased]` section anyway.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- `CResEdit::BeginUpdateResource` tested `!File` after `CreateFile` (which fails with
  `INVALID_HANDLE_VALUE`) - now refused (3; SFX path, unreachable in the shipped build).
- FTP: FTPS looked for OpenSSL under a `?` folder outside the code page (4; unreachable - OpenSSL does
  not ship).
- ZIP: the SFX icon change refused a name outside the code page; Export of the SFX settings used the
  best-fit code-page dialog (5; unreachable - no `.sfx` ships).
- Undelete `OS_GetLogicalDriveStrings` left the caller's buffer uninitialized on failure (second
  opinion).

## New Inbox items (slug - title)

- `the-plug-in-code-page-call-check-misses-items-of-nested` - The plug-in code-page call check misses
  items of nested imports and a split push/pop
