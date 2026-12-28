# Closing report - 560-dll-loading-hardening-sbom

Backlog item: dll-search-order-hardening - Binary hardening: safe DLL loading, compiler mitigations, SBOM and CVE check
Outcome: closed

## What changed

- **Where libraries come from**: the first thing the program does is to leave the current folder, PATH and its own folder out of the search; static imports, delay-loaded libraries and loads by
  name take System32, plug-ins and helpers are loaded by full path with their own folder. `tools/check_dll_loads.py` refuses a load that does not say where from. The runtime beside the
  program is named by the Release manifest, so the program starts on a computer without an installed runtime.
- **Protections**: Release has `/CETCOMPAT` and `/Qspectre`; `fcremote.exe` and `sqlite.dll` have `/GS`, `fcremote.exe` CFG, the 7-Zip language files ASLR. `tools/check_binary_hardening.py` fails a
  Release build in which a file lacks one, or a project switches one off.
- **Third-party parts**: `tools/sbom/components.json` (compared with the sources by every build) -> the SBOM `tandemcommander-<version>-sbom.cdx.json`, made by `build.cmd dist`, required by
  `release.py artifacts`; a weekly workflow of its own asks NVD and OSV and is red on a critical entry nobody assessed.
- `CHANGELOG.md`, `README.md`, `backlog/RELEASE.md`, `/tandem-release`, `architecture/04`, `06` (plug-in authors), `13`. `PRIVACY.md` checked: the product makes no new connection and stores nothing new.

Differs from the item's *Approach*: `SYSTEM32 | USER_DIRS` instead of `DEFAULT_DIRS` (which contains the program's folder; 7 of 32 planted libraries were still loaded). One function of the ZIP
decoder has no Spectre fences (15 % slower with them).

## Measurements (before / after, commands)

`fix-log.md`, *Before* and *After*; results in `probe/result_*.txt`. Planted libraries loaded: 8 of 32 -> 0. Files or protections missing in the Release tree: 39 -> 0. A crafted `.tar.gz`: the program ended -> refused with
a message. Speed: `probe/result_speed.txt` (within 3 %, bzip2 11 to 15 % slower).

## Checks (encoding guard, build, saltests, probes - with numbers)

Encoding guard TOTAL: 0; `build.cmd` Debug, `build.cmd full release` and `full release portable`, `translator.vcxproj` from scratch succeeded, every guard 0; `saltests` 794,365 checks, 0 failed. Probes on the final portable Release:
planting 8 rows, helpers 21, crash 5, crafted archive 2, Windows Sandbox 5: all PASS. Python tests: sbom 16 (Windows and Ubuntu), release 57, dist_summary 11, check_dll_loads 2, check_binary_hardening 5.

## Reviews (findings and what was done)

Two independent refute-first reviews: 1 MUST, 5 SHOULD, 6 NOTE, all corrected; then no MUST, 3 SHOULD and 4 NOTE of severity 1 to 3, corrected and tested. A second opinion of an outside tool (read only): 15 findings, checked one by one. Tables in `fix-log.md`, *Review*.

## Owed to a person (the lines added to the release checklist)

Two lines: Files > Email with a real mail program and FTPS with one's own OpenSSL libraries; the first run of the workflow *Known vulnerabilities* on the server.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

NanoSVG: two texts read without a length limit; swapped property sheets of `lang_7zip.vcxproj`; `/GS` off for `sqlite.dll`; the TAR plug-in: a block with 32 distance codes ended the program. The last one was repaired here although a crash by a
crafted file can be rated higher: one line in a decoder whose vulnerability entries this feature had to assess, with a probe.

## New Inbox items (slug - title)

None. Nothing was left behind: the folder of the run below `%TEMP%` was removed, nothing was written into the root of a drive.
