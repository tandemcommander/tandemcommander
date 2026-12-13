---
title: Harden DLL loading: safe search order for the program and its plug-ins
type: improvement
status: open
severity: 5
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: -
---

# Harden DLL loading: safe search order for the program and its plug-ins

## Problem

The core never restricts the DLL search order, its current directory follows the active panel (a Downloads folder or a share), several DLLs that are not on the protected list are loaded by bare name, and plug-ins load with a plain `LoadLibraryW`. Penetration tests and Procmon-based reviews report this as DLL planting.

## Evidence

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §9 item 4.

No `SetDefaultDllDirectories` in the core (only `tcgitaskpass.cpp:453`); `SetCurrentDirectory(GetPath())` `src/fileswn3.cpp:157`; bare names `src/mapi.cpp:28-34` (`mapi32.dll`, `msoemapi.dll`), `src/shiconov.cpp:1204` (`cldapi.dll`), `src/plugins/peviewer/pefile.cpp:2526` (`mscoree.dll`); plug-ins `src/common/salfileio.cpp:266`.

Analysis: [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-19; [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-013

Verified at 1c165131 (2026-12-13): no `SetDefaultDllDirectories` in the core (only
`tcgitaskpass.cpp:453`, and `/DEPENDENTLOADFLAG:0x800` only in `tcgitaskpass.props:34` - the
pattern to copy); `SalLoadLibraryImpl` (`salfileio.cpp:266`) is a plain `LoadLibraryW`. Sites to
add:
- The delay-loaded `winhttp;wintrust;bcrypt` (`src/vcxproj/sal_base.props:28`) used to verify
  updates - needs a delay-load hook or the default DLL directories set before the first update
  check.
- `src/drivelst.cpp:757` CREDUI (dead code on Windows 7+, can go); `src/shellsup.cpp:1426` aclui
  (loaded as data); `mapi.cpp:28/34`, `shiconov.cpp:1204` (cldapi).
Correction for the problem text: with SafeDllSearchMode (the default) the current directory is
searched after System32, so planting a DLL in a browsed folder works only for names missing from
the system folders (`msoemapi.dll`, loaded only if `mapi32.dll` fails). The main exposure is the
program folder of a portable copy in a user-writable folder. Measure with Procmon.
`fileswn3.cpp:157` sets the current directory to the panel path. `exif.dll` is loaded by full path
(`pictview.cpp:1559-1568`).

## Expected

`SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_DEFAULT_DIRS)` and `SetDllDirectoryW(L"")` early at start; `/DEPENDENTLOADFLAG:0x800`; plug-ins loaded with `LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS`; bare-name loads use full system paths; every shipped plug-in that loads its own helper DLL (7zip `7za.dll`, pictview `exif.dll`, ftp, filecomp) still works (probe per plug-in).

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — extended from analysis:2026_12_13 (SEC-19, TC-SEC-013)
- 2026-12-13 — moved to Next
