---
title: Harden DLL loading: safe search order for the program and its plug-ins
type: improvement
status: new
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

## Expected

`SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_DEFAULT_DIRS)` and `SetDllDirectoryW(L"")` early at start; `/DEPENDENTLOADFLAG:0x800`; plug-ins loaded with `LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS`; bare-name loads use full system paths; every shipped plug-in that loads its own helper DLL (7zip `7za.dll`, pictview `exif.dll`, ftp, filecomp) still works (probe per plug-in).

## Log

- 2026-12-13 — created (source manual)
