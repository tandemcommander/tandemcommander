---
title: The compiler refuses code-page Windows file calls in the core
type: tech-debt
status: in-progress
severity: 6
area: encoding
source: manual
who: agent
created: 2026-12-20
updated: 2026-12-21
verified: 2026-12-21 caf7533e8
effort: L
feature: 520
related: [logging-in-to-an-inaccessible-unc-path-with-a-non-ascii, the-core-reads-volume-names-with-the-code-page-api-on-utf-8, encoding-sites-069-chose-not-to-convert, check-encoding-skips-header-files]
depends-on: []
reason: -
---

# The compiler refuses code-page Windows file calls in the core

## Problem

The core keeps names in UTF-8 and must call Windows through wrappers that convert them to UTF-16. A plain
`CreateFile(path)` compiles without a warning, calls the code-page function and works with ASCII names;
the error appears only with accented, Chinese or long names. Nothing stops such a call: the rule
`ansi-api-on-utf8-path` of `tools/check_encoding.py` is a draft that no build runs, covers only some
functions and recognises a path by the name of the variable.

## Evidence

Measured at f48b4167 with the compiler (x64 Release settings, syntax check only, about 20 seconds): the
source files of the core (without `src/reglib`) hold 163 such places. Sorted by reading the code (attached
`core-code-page-calls.csv`, one row per place):

- 33 pass a user's path or name to the code-page function (9 with a medium effect, 24 low);
- 25 are fallbacks after a wide call; five of them, `src/zip.cpp:2622, 2640, 2652` and
  `src/salamdr5.cpp:2039, 2061`, run after any failure, not only after a failed conversion;
- 6 are deliberate (the shell extension's shared name, services for older plug-ins);
- 99 are harmless (drive roots, names of system libraries, resource numbers, debug texts).

The draft rule reports 36 places and misses `src/fileswn6.cpp:3430` and `src/drivelst.cpp:1336`.

The method was tried outside the tree (attached `forbidden-calls-trial.h`, `trial-control.cpp`,
`run-trial.ps1`): `#pragma deprecated(CreateFileA)` with `#pragma warning(error : 4995)` stops the
build for a direct call, for a call through the macro and for a function pointer; a line marked with
`#pragma warning(suppress : 4995)` and the wide functions compile.

## Expected

- Every code-page file function of Windows is refused by the compiler in the core, in Debug and Release,
  installed and portable edition.
- The only exceptions are marked on the spot with a reason; a check lists them and fails on one without
  a reason.
- The places that pass a user's path are converted to wrappers, except those that have an item of their
  own; such an exception names the item.
- A negative control shows that one added call fails the build.
- `CLAUDE.md` and `architecture/` state the rule, and the draft rule of `check_encoding.py` is
  removed or reduced to what the compiler cannot see.

## Decisions

- Keep the core in UTF-8 with wrappers around the wide Windows functions; no rewrite to UTF-16 - the core works and most defects found come from elsewhere (2026-12-20)
- Forbid the A versions of the file functions completely and allow only marked exceptions - the check must not depend on the name of a variable (2026-12-20)
- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20)

## Approach

1. Put the list into one header under `src/common/`, included after the Windows headers; compile it
   through `precomp.h`. The trial header includes `psapi.h`, which collides with `bugreprt.cpp`; leave
   it out. A class method named like a Windows function (`GetDiskFreeSpace`) is renamed by the macro and
   needs an exception.
2. Count again on Debug and the portable edition: `handles.*`, `heap.cpp` and the portable branches have
   places the trial did not compile. `HANDLES(...)` goes through `C__Handles` in Debug.
3. Convert the places of class "bug" in small groups with a probe each, remove fallbacks that cannot be
   reached or are harmful, mark the rest, then switch the warning to an error.
4. `src/reglib` has its own `precomp.h`; include it or record why not.

The compiler does not see functions taken with `GetProcAddress` or missing from the list; review the list.

## Notes

The items before this one in *Next* fix the places with a visible effect. If one of them is still open,
its places get an exception that names it. Plug-ins and the helper programs are
`forbid-code-page-windows-file-calls-in-plug-ins`.

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

The code-page services for older plug-ins (`SafeGetOpenFileName`, `EnumInstalledModules` and others) stay by the decision of 2026-12-20 in `plugin-ansi-services-interface-decision`; they are lasting marked exceptions.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — edited Decisions
- 2026-12-20 — relations added
- 2026-12-20 — attached core-code-page-calls.csv (14.7 KB)
- 2026-12-20 — attached forbidden-calls-trial.h (3.3 KB)
- 2026-12-20 — attached trial-control.cpp (439 B)
- 2026-12-20 — attached run-trial.ps1 (737 B)
- 2026-12-20 — moved to Next
- 2026-12-20 — lasting exceptions named
- 2026-12-20 — maintainer decisions 2026-12-20: never split, ten attempts
- 2026-12-21 — verified at caf7533e8: still present at caf7533e8: no pragma deprecated in src; trial header over 152 core .cpp finds 160 code-page call sites (Release 142, Debug 159, portable +1)
- 2026-12-21 — run started, feature 520
