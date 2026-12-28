---
title: Binary hardening: safe DLL loading, compiler mitigations, SBOM and CVE check
type: improvement
status: in-progress
severity: 5
area: enterprise
source: manual
who: agent
created: 2026-12-13
updated: 2026-12-28
verified: 2026-12-28 2dcd435ed
effort: L
feature: 560
related: [binary-hardening-flags-cetcompat-qspectre, sbom-and-vendored-cve-check-per-release]
depends-on: []
reason: -
---

# Binary hardening: safe DLL loading, compiler mitigations, SBOM and CVE check

## Problem

The core never restricts the DLL search order, its current directory follows the active panel (a Downloads folder or a share), several DLLs that are not on the protected list are loaded by bare name, and plug-ins load with a plain `LoadLibraryW`. Penetration tests and Procmon-based reviews report this as DLL planting.

Merged from `binary-hardening-flags-cetcompat-qspectre` (Add CET shadow-stack and Spectre mitigations; give fcremote GS and CFG):

None of the 27 code binaries is marked `/CETCOMPAT`, `/Qspectre` is not used, and `fcremote.exe` has neither Control Flow Guard nor buffer security checks. BinSkim and similar scanners report each.

Merged from `sbom-and-vendored-cve-check-per-release` (Generate an SBOM per release and check vendored versions for known CVEs):

No SBOM (SPDX or CycloneDX) exists and nothing tracks CVEs in the vendored code; `doc/third_party.txt` is a licence notice without versions for SQLite, md4c and the Code Viewer's npm bundle.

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

Merged from `binary-hardening-flags-cetcompat-qspectre` (Add CET shadow-stack and Spectre mitigations; give fcremote GS and CFG):

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §9 item 6.

dumpbin of the 0.6.0 Release tree (read-only check during the analysis); `src/Directory.Build.targets:64-78`; `fcremote_base.props:13,21`.

Analysis: [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-20; [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-022, TC-SEC-044

Measured 2026-12-13 with dumpbin on the local 0.6.0 Release tree (built 2026-12-12):
1. `utils/sqlite.dll` ships with `/GS-` (`sqlite_base.props:18`) - turn it on, or retire the DLL
   (see `update-vendored-zlib-sqlite-libssh2`).
2. CETCOMPAT is 0 on all 27 own binaries (the Microsoft runtime DLLs have it). `fcremote.exe` has no
   load config at all (no CRT, `fcremote_base.props:13,21,29`), so `/GS` and CFG there need the CRT
   or `/guard:cf` with a load config.
3. The 9 `plugins/7zip/lang/*.slg` lack DYNAMIC_BASE (the other `.slg` have it; resource-only,
   `NoEntryPoint`), so the planned check should cover `.slg` too.
4. Optional: `/ZH:SHA_256`; decide on `/sdl` for the core and the parser plug-ins (tcgitaskpass
   already has it plus `/DEPENDENTLOADFLAG:0x800`). The central place is
   `src/Directory.Build.targets:71-78` (167).
Utils-only projects (salopen, salext, sfx7zip, remove) are not shipped; exclude them from the check
(their removal is `retire-never-built-legacy-utilities-and-dead-vendored-trees`).

Merged from `sbom-and-vendored-cve-check-per-release` (Generate an SBOM per release and check vendored versions for known CVEs):

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §9 item 2.

`src/common/dep/`, `doc/third_party.txt`, `architecture/04-dependencies.md`.

Analysis: [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-18; [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) section 8.1, TC-SEC-006, TC-SEC-046

Verified at 1c165131 (2026-12-13) - why the check is needed, and what the manifest must hold:
- On 2026-12-13, 7-Zip 26.03 was already three security releases behind (26.04-26.06) while
  `architecture/13-enterprise-readiness.md` §9 and Antigravity's inventory called it current;
  libssh2 1.11.1 carried CVE-2026-66032; libssh2's version string `1.11.1_DEV` matches no release,
  so the manifest must carry the tag and commit from `readme.txt`.
- Missing from today's lists: libexif (`src/plugins/pictview/exif/libexif`, shipped as
  `plugins\pictview\exif.dll`, no version marker, code of 0.6.20 or older with local patches 132
  and 142); the ZIP plug-in's Info-ZIP code (unshrink 1.21, inflate, explode - no recorded upstream
  version); the dormant OpenSSL 1.0.1c headers in `src/plugins/ftp/openssl/`.
- Per component the manifest records the compiled subset, the local patches and the consuming
  binaries, not only name and version - e.g. the 7za subset plus `TC-PATCHES.md`; NanoSVG as a local
  fork (premultiplied BGRA, the 416 arc fix); pnglite 0.1.17 (abandoned); Gladman crypt 2003;
  LibTomCrypt hash-only; the EZB ISZ code; `fmt` unused. `doc/third_party.txt` also lacks versions for
  pnglite and NanoSVG (besides SQLite, md4c, Code Viewer).

## Expected

`SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_DEFAULT_DIRS)` and `SetDllDirectoryW(L"")` early at start; `/DEPENDENTLOADFLAG:0x800`; plug-ins loaded with `LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_DEFAULT_DIRS`; bare-name loads use full system paths; every shipped plug-in that loads its own helper DLL (7zip `7za.dll`, pictview `exif.dll`, ftp, filecomp) still works (probe per plug-in).

Merged from `binary-hardening-flags-cetcompat-qspectre` (Add CET shadow-stack and Spectre mitigations; give fcremote GS and CFG):

Release builds link with `/CETCOMPAT` and compile with `/Qspectre`; `fcremote.exe` has `/GS` and CFG; a build check (dumpbin or BinSkim) fails when a shipped binary lacks ASLR, high-entropy ASLR, NX, CFG or CET.

Merged from `sbom-and-vendored-cve-check-per-release` (Generate an SBOM per release and check vendored versions for known CVEs):

A component manifest in the repository (name, version, licence, upstream URL per vendored component) feeds a CycloneDX SBOM attached to every release (`release.py artifacts` checks it) and a CI check that compares the versions with a vulnerability source and fails on a known critical CVE.

## Approach

Order of the parts: DLL loading, then the compiler and linker flags, then one build check of the shipped binaries, then the component manifest, the SBOM and the CVE check. The first two change the linker settings of the same binaries, so one Release build and one round of plug-in probes cover both.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — extended from analysis:2026_12_13 (SEC-19, TC-SEC-013)
- 2026-12-13 — moved to Next
- 2026-12-25 — Problem extended by the merge of binary-hardening-flags-cetcompat-qspectre, sbom-and-vendored-cve-check-per-release
- 2026-12-25 — Evidence extended by the merge of binary-hardening-flags-cetcompat-qspectre, sbom-and-vendored-cve-check-per-release
- 2026-12-25 — Expected extended by the merge of binary-hardening-flags-cetcompat-qspectre, sbom-and-vendored-cve-check-per-release
- 2026-12-25 — Approach extended by the merge of binary-hardening-flags-cetcompat-qspectre, sbom-and-vendored-cve-check-per-release
- 2026-12-25 — merged with binary-hardening-flags-cetcompat-qspectre, sbom-and-vendored-cve-check-per-release to save runs; maintainer 2026-12-25
- 2026-12-26 — related item update-the-7-zip-engine-from-26-03-to-26-06 done in feature 553
- 2026-12-28 — verified at 2dcd435ed: planting probe at 2dcd435ed: 8 DLLs planted in the program folder were loaded at start, none from the browsed folder or PATH; 0 of 27 own binaries CET, fcremote without CFG and GS
- 2026-12-28 — run started, feature 560
