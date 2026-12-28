# Fix log: 560-dll-loading-hardening-sbom

Backlog item `dll-search-order-hardening` (three merged items). HEAD at the start: `2dcd435ed`.

## Before (measured at `2dcd435ed`, Release x64, 2026-12-28)

| Measurement | Result |
|---|---|
| `probe/plant560_probe.py`: 32 harmless copies of Windows libraries planted in the program's folder | 8 loaded and run, some before the program's own code; the program ended (`probe/result_plant_before.txt`) |
| the same in the folder shown in the panel / in PATH | 0 / 0 with the shipped plug-ins |
| `tools/check_binary_hardening.py` on the old tree | 39 findings: no CET and no restricted imports anywhere, `fcremote.exe` without CFG and `/GS`, `sqlite.dll` without `/GS`, the language files of the 7-Zip plug-in without ASLR (`probe/result_hardening_before.txt`) |
| loads by bare name or without a search rule | core: mapi, shiconov, shellib, shellsup, salamdr1, shexreg; plug-ins: 7zip, filecomp, fcremote, ftp, gitclient, peviewer, pictview, regedt, renamer, undelete, zip |
| SBOM, check of known vulnerabilities | none; `doc/third_party.txt` without versions for 8 parts |

The item's evidence said that `sqlite.dll` has `/GS`; it was switched off in `sqlite_base.props`. The missing ASLR of `7zip.slg` came from swapped
debug and release property sheets in `lang_7zip.vcxproj`.

## Design changes found by measuring

1. `/DEPENDENTLOADFLAG:0x800` alone: the program does not start on a computer without an installed runtime. The four runtime files are named in
   `src/manifest_release.xml` (a guard compares it with `copy_vc_runtime.cmd` and `src/manifest.xml`).
2. `LOAD_LIBRARY_SEARCH_DEFAULT_DIRS`, as the item writes, contains the program's folder: 7 of the 32 were still loaded, by libraries of Windows
   that load each other with the rules of the process. The process now has `SYSTEM32 | USER_DIRS`: 0 loaded.
   Limit, told in the changelog and to plug-in authors: a library asked for by bare name is no longer found in the program's folder.
3. `/Qspectre` as the plain option: the property `SpectreMitigation` needs an optional part of Visual Studio (MSB8040).
4. The Spectre fences made the ZIP decoder 15 % slower (a fence before every copied match): `inflate_codes` is left out by
   `__declspec(spectre(nomitigation))`, 0 % now. bzip2 is 11 to 15 % slower: accepted (vendored code stays as published, a rare format,
   one core decodes 34 MB/s before and 30 MB/s after). Others within 3 % (`probe/result_speed.txt`).

## Analyze (Spec Kit)

First run: two corrections (commit `7232ab8a0`), no CRITICAL or HIGH left.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

| Finding | Correction, test |
|---|---|
| NanoSVG: two `sscanf` without a length write past buffers of 32 characters (CVE-2019-1010258 and the attribute next to it); reachable only with a changed SVG file of the icon sets | lengths given; `TestNanoSvg560` |
| `lang_7zip.vcxproj`: debug and release sheets swapped | swapped back; `check_binary_hardening.py` |
| `sqlite_base.props`: `BufferSecurityCheck` off without a reason | removed |
| the feature's own `sbom.py verify` refused its file under Python 3.12 (Ubuntu of the server check), so the check would have been red from its first run | `parse_intermixed_args`; the tests run in WSL as well |

## Known vulnerabilities (live, 2026-12-28)

`sbom.py cve`: 23 shipped parts; 14 entries found, 3 of them critical (libssh2 CVE-2026-55200 and CVE-2026-7598, LibTomCrypt CVE-2019-17362). Each
was read against the vendored code and assessed in `components.json`: corrected here (upstream corrections taken over by feature 538) or in a part we do
not have. After it: exit 0, nothing critical without an assessment, no database without an answer. Negative control: zlib 1.2.11 -> 2 critical, exit 1.

## After (final sources, Release x64, a build folder of the run)

| Measurement | Result |
|---|---|
| `plant560_probe.py`, 32 planted libraries, 21 plug-ins loaded | 0 loaded from the program's folder, the browsed folder, PATH (`probe/result_plant_after.txt`) |
| `helpers560_probe.py`: normal folder, folder with letters outside the code page, `subst` drive | 21 rows PASS: runtime from the program's folder, `fcremote.exe`, `sqlite.dll`, `7za.dll`, `exif.dll`, a started program finds a library in its folder of work, closed (`probe/result_helpers_after.txt`) |
| `sbx560.ps1`: Windows Sandbox, no runtime installed | 5 rows PASS (`probe/result_sandbox.txt`) |
| `crash560_probe.py`: shadow stack of the running program, crash report | on (before: off); the report is written and named with it on (`probe/result_crash.txt`) |
| `check_binary_hardening.py` | before 39 findings, now `TOTAL: 0`, normal and portable tree |
| `sbom.py check --tree` | `TOTAL: 0` |

The first form of the crash probe started a thread in `RaiseException`: Windows ended the process (0xC0000409) on the old build as well, so it said nothing.
A thread that writes to address 0 is a crash the program handles.

## Checks

| Check | Result |
|---|---|
| `build.cmd` Debug x64 | BUILD SUCCEEDED |
| `build.cmd full release` and `full release portable`, own build folder | BUILD SUCCEEDED, every guard `TOTAL: 0` |
| `saltests` | 794363 checks, 0 failed before the last two source changes; the run on the final sources is recorded with the review |
| `translator.vcxproj` Release Win32 from scratch | builds |
| `check_encoding.py --strict` | `TOTAL: 0 finding(s)` |
| Python tests: sbom 14 (Windows and Ubuntu), release 57, dist_summary 11, check_dll_loads 3, check_binary_hardening 2 | OK |

Not driven here (owed to a person): sending a file by e-mail with a real mail program (MAPI), a scanner, FTPS with OpenSSL libraries of the user, the
first run of `vulnerabilities.yml` on the server.

## Review
