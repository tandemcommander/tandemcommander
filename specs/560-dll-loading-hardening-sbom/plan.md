# Implementation Plan: Safe DLL loading, binary hardening, SBOM and vulnerability check

**Branch**: `560-dll-loading-hardening-sbom` | **Date**: 2026-12-28 | **Spec**: [spec.md](spec.md)

## Summary

1. **DLL loading**: the entry point restricts the process' DLL directories before the C++ runtime starts; the static imports of every x64 Release
   binary come from System32 (`/DEPENDENTLOADFLAG:0x800`); the program's Release manifest names the four runtime files shipped beside it;
   delay-loaded libraries go through a hook that asks System32; every `LoadLibrary*` call of the core and the shipped plug-ins says where to look, and
   `tools/check_dll_loads.py` keeps it so.
2. **Hardening flags** at the one central place (`src/Directory.Build.targets`): `/CETCOMPAT`, `/Qspectre`; `fcremote.exe` gets the static C++ runtime
   (`/GS`, CFG), `sqlite.dll` `/GS`, the 7-Zip language files ASLR. `tools/check_binary_hardening.py` reads the finished Release tree.
3. **Component list** `tools/sbom/components.json`, one tool `tools/sbom/sbom.py` (`check`, `generate`, `verify`, `cve`), the SBOM made by
   `build.cmd dist` and checked by `release.py artifacts` / `body`; a workflow of its own asks NVD and OSV.

The item has no maintainer decisions.

## Technical Context

**Language/Version**: C++20 (MSVC v143), Python 3 standard library only, MSBuild
**Primary Dependencies**: none new; the server check reads `services.nvd.nist.gov` and `api.osv.dev`
**Storage**: none (nothing new is stored by the product)
**Testing**: `saltests` (`dll560_tests.inc`), `tools/test_check_dll_loads.py`, `tools/test_check_binary_hardening.py`, `tools/sbom/test_sbom.py`,
`tools/release/test_release.py`; hidden-desktop probes `plant560_probe.py`, `helpers560_probe.py`
**Target Platform**: Windows 11 x64
**Project Type**: desktop application + build tools
**Performance Goals**: 7z unpack and checksum within 5 % of the previous build
**Constraints**: the build needs no new component of Visual Studio and stays offline; plug-in interface unchanged; no UI text changes
**Scale/Scope**: 21 plug-ins, 27 code binaries, about 30 load sites, about 25 components

## Constitution Check

| Principle | |
|---|---|
| I. Build reproducibility | flags work with the present toolset; the libraries of Spectre mitigation are not required; the SBOM has no time stamp of the build |
| II. Backward compatibility | plug-ins of others load as before; what they find in their own folder now also works for static imports; lost: the current folder and PATH |
| III. Incremental modernization | central property file, existing guards' style |
| IV. Windows | documented Windows 8+ functions only |
| V. Plug-in architecture | no interface change |
| VI. UI consistency | no visible change |

No violation. Re-checked after the design: the same.

## Project Structure

```text
src/salamdr1.cpp                 entry point, delay-load hook
src/manifest.xml                 Debug; src/manifest_release.xml = the same + the runtime files
src/common/saldllpath.h          "is this a full path of a library" (pure, saltests)
src/common/salfileio.cpp         plug-ins, language files, sqlite.dll
src/**, src/plugins/**           the load sites
src/Directory.Build.targets      linker and compiler flags
src/plugins/filecomp/.../fcremote_base.props, fcremote.cpp; sqlite_base.props; lang_7zip
tools/check_dll_loads.py, tools/check_binary_hardening.py (+ tests)
tools/sbom/components.json, sbom.py, test_sbom.py, README.md
.github/workflows/vulnerabilities.yml
build.cmd, tools/portable/dist_summary.py, tools/release/release.py
doc/third_party.txt, architecture/04 and 13, backlog/RELEASE.md, .claude/skills/tandem-release
```
