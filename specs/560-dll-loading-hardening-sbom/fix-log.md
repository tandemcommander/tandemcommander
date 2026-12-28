# Fix log: 560-dll-loading-hardening-sbom

Backlog item `dll-search-order-hardening` (three merged items). HEAD at the start: `2dcd435ed`.

## Before (measured at `2dcd435ed`, Release x64, 2026-12-28)

| Measurement | Result |
|---|---|
| `probe/plant560_probe.py`: 32 harmless copies of Windows libraries planted in the program's folder | 8 loaded and run, some before the program's own code; the program ended (`probe/result_plant_before.txt`) |
| the same in the folder shown in the panel / in PATH | 0 / 0 with the shipped plug-ins |
| `tools/check_binary_hardening.py` on the old tree | 39 findings: no CET and no restricted imports anywhere, `fcremote.exe` without CFG and `/GS`, the language files of the 7-Zip plug-in without ASLR (`probe/result_hardening_before.txt`) |
| `sqlite.dll` | compiled with `/GS-` (`sqlite_base.props`), as the item says; its header does not show it, because the C runtime brings a cookie |
| loads by bare name or without a search rule | core: mapi, shiconov, shellib, shellsup, salamdr1, shexreg; plug-ins: 7zip, filecomp, fcremote, ftp, gitclient, peviewer, pictview, regedt, renamer, undelete, zip |
| SBOM, check of known vulnerabilities | none; `doc/third_party.txt` without versions for 8 parts |

The missing ASLR of `7zip.slg` came from swapped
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
| TAR plug-in, `gunzip.cpp`: a block naming 31 or 32 distance codes (the format has 30) wrote two numbers (0 to 15) past the end of `ll[286 + 30]` on the stack and read past `cpdist`; `nd > 32` could never be true. Opening such an archive ended the program at once (0xC0000409, the stack cookie). Met while reading the code for CVE-2008-0888 | `nd > 30`, as zlib does; `probe/targz560_probe.py`. The two copies of the ZIP code have room for 288 + 32 |
| `lang_7zip.vcxproj`: debug and release sheets swapped | swapped back; `check_binary_hardening.py` |
| `sqlite_base.props`: `BufferSecurityCheck` off without a reason | removed |
| the feature's own `sbom.py verify` refused its file under Python 3.12 (Ubuntu of the server check), so the check would have been red from its first run | `parse_intermixed_args`; the tests run in WSL as well |

## Known vulnerabilities (live, 2026-12-28)

`sbom.py cve`, the final list: 23 shipped parts; 42 entries, 8 of them critical (libssh2 CVE-2026-55200 and CVE-2026-7598, LibTomCrypt CVE-2019-17362, Info-ZIP CVE-2008-0888,
CVE-2018-1000033, CVE-2018-1000034, CVE-2004-1010, CVE-2020-36561). The critical ones and 11 others were read against the vendored code and assessed in `components.json`; 23 lower ones of
Info-ZIP (the program UnZip) are only listed. The assessed ones are corrected here (upstream corrections taken over by feature 538) or in a part we do
not have. After it: exit 0, nothing critical without an assessment, no database without an answer. Negative control: zlib 1.2.11 -> 2 critical, exit 1.

## After (final sources, Release x64, a build folder of the run)

| Measurement | Result |
|---|---|
| `plant560_probe.py`, 32 planted libraries, 21 plug-ins loaded | 0 loaded from the program's folder, the browsed folder, PATH (`probe/result_plant_after.txt`) |
| `helpers560_probe.py`: normal folder, folder with letters outside the code page, `subst` drive | 21 rows PASS: runtime from the program's folder, `fcremote.exe`, `sqlite.dll`, `7za.dll`, `exif.dll`, a started program finds a library in its folder of work, closed (`probe/result_helpers_after.txt`) |
| `sbx560.ps1`: Windows Sandbox, no runtime installed | 5 rows PASS (`probe/result_sandbox.txt`) |
| `crash560_probe.py`: shadow stack of the running program, crash report | on (before: off); the report is written and named with it on (`probe/result_crash.txt`) |
| `targz560_probe.py`: a `.tar.gz` with 32 distance codes | refused with a message; before: the program ended, 0xC0000409 (`probe/result_targz.txt`) |
| `check_binary_hardening.py` | before 39 findings, now `TOTAL: 0`, normal and portable tree |
| `sbom.py check --tree` | `TOTAL: 0` |

The first form of the crash probe started a thread in `RaiseException`: Windows ended the process (0xC0000409) on the old build as well, so it said nothing.
A thread that writes to address 0 is a crash the program handles.

## Checks

| Check | Result |
|---|---|
| `build.cmd` Debug x64 | BUILD SUCCEEDED |
| `build.cmd full release` and `full release portable`, own build folder | BUILD SUCCEEDED, every guard `TOTAL: 0` |
| `saltests` | 794365 checks, 0 failed (final sources) |
| `translator.vcxproj` Release Win32 from scratch | builds |
| `check_encoding.py --strict` | `TOTAL: 0 finding(s)` |
| Python tests: sbom 16 (Windows and Ubuntu), release 57, dist_summary 11, check_dll_loads 2, check_binary_hardening 5 | OK |

Not driven here (owed to a person): sending a file by e-mail with a real mail program (MAPI), a scanner, FTPS with OpenSSL libraries of the user, the
first run of `vulnerabilities.yml` on the server.

## Review

All rows of *After* were repeated on the build with the corrections of review 1, but the sandbox one (nothing it looks at was changed).

### Review 1 (independent agent, refute-first): 1 MUST, 5 SHOULD, 6 NOTE; second opinion of an outside tool (read only): 15 findings

Loading, CET, plug-ins, viewers with WebView2, the crash report and the SBOM (schema) held in everything the reviewer ran. All findings are corrected here:

| Finding | Correction |
|---|---|
| MUST: Info-ZIP was never asked about, with a reason that was not true; NVD files its entries under `unzip_project:unzip` too, among them the critical CVE-2008-0888 about `inflate_dynamic` | `cpe` may be a list; three names are asked; a part without a version meets every entry; five critical entries read against the code and assessed |
| the header check cannot see `/GS-` (the C runtime brings a cookie), and this log said it did | the project files of shipped binaries are searched for a switched-off protection (`switched_off`); the log corrected |
| the reason for CVE-2026-7598 was wrong (the sum wraps on x64 too); the verdict holds | reason and `readme.txt` of libssh2 corrected |
| a wrong product name, an entry without a score, a commit as a version (NanoSVG), an answer without a total were passed over in silence | each is told: no answer, or critical until somebody looks |
| `fcremote.exe`: libraries of Windows load others by the rules of the process | not reproduced (0 of the 32 planted ones loaded beside it, in the current folder and PATH, before and after); `SetDefaultDllDirectories` first all the same, as in the Git helper |
| the mail program's library: its imports were searched in PATH, `\x.dll` passed as a full path | `SalDllPathIsFull`, `SAL_DLL_LOAD_OWN` |
| `check_dll_loads.py`: conditions among the flags, `DLL_LOAD_DIR` with a bare name, `LoadLibraryExU8`, `SetDllDirectory`, a comment behind `=on` in `plugins.cfg`, `<file>` entries in the Debug manifest | each found now, with a test; the limits (pointer, macro, `CLibrary::Load`) are in its help |
| `check_binary_hardening.py`: a debug entry without a place in the file read "MZ" as flags | refused, test |
| `sbom.py`: notices not compared for parts without `version_source`, a purl of another kind, order of pre-releases; `release.py` did not check the list first | corrected, tests |
| changelog promised too much; a missing runtime file stops the program | wording; a paragraph in the contract |

Not changed: when a delay-loaded library is missing in System32, the helper of the C++ runtime tries itself with the rules of the process (System32, `AddDllDirectory` folders);
all of ours are part of Windows (severity 2).

### Review 2 (another independent agent): no MUST, 3 SHOULD (severity 2 to 3), 4 NOTE (severity 1 to 2)

Repeated the measurements on the final tree, loaded the two mail libraries registered here with the old and the new flags (both load), read the callers of the TAR decoder and the assessments.
All findings corrected; the round had no MUST, so no further review:

| Finding | Correction |
|---|---|
| `SetDllDirectoryW(L"C:\\x")` passed the guard: a literal looks empty there | emptiness is read from the source text; two rows in the test |
| an answer that is cut off (`IncompleteRead`) ended the check with a traceback and the exit code of a finding | tried again, then "not answered" (3); test |
| the numbers of entries and of `saltests` in this log were older than review 1 | corrected |
| three parts have entries under a second name in NVD | both names are asked: 7-Zip, bzip2, libexif |
| `switched_off`: `;` before the switch, `-GS-`, an element with a condition | found, test |
| a comment in `salfileio.cpp` named the program's folder | corrected |

Left: a search flag hidden in a nested call among the arguments passes `check_dll_loads.py` (contrived, severity 1).
