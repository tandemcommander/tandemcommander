# Fix log: 553 Current 7-Zip engine (26.06)

From backlog item `update-the-7-zip-engine-from-26-03-to-26-06`. Test data: `%TEMP%\tc7z2606` (removed at the end).

## Before (main at 4002c86ba, 2026-12-26)

- `7za.dll` Debug and Release: file version 26.03. The vendored tree compared with `7z2603-src.tar.xz` file by file: 527 files, only
  `C/Threads.c` (the patch) and the line ends of `DOC/unRarLicense.txt` differ.
- `run_engine_probe.py` (087) on both engines: **0 failed**; listing 10,000 entries 0.032 s (Debug) / 0.019 s (Release).
- Read error in the middle of a RAR 1.5-4 archive with PPMd (driver option `-failat`, 95 / 1,000 / 100,000 bytes): `0x80004004`, no crash, on
  both engines; the same with LZ. Upstream's fix in `Rar3Decoder.cpp` removes undefined behaviour, not a crash we have: the engine is compiled as C++14,
  where MSVC does not enforce `throw()`.
- The reported severity 6 was too low by the item's own note (a decoder fix is in the compiled subset): 8.

## The change

- 66 of the 527 files replaced from `7z2606-src.tar.xz` (SHA-256 `a4e374c8...1ac4`, equal to GitHub's digest). The tree compared again with the
  26.06 archive: only `C/Threads.c` (our patch; upstream did not change the file) and the line ends of `DOC/unRarLicense.txt` differ. No file
  added or removed upstream in the subset; the makefile of `Format7z` is the same, so the project needs no change.
- Debug (`build.cmd`) and Release (`7za.dll.vcxproj` into a temporary folder - `build\...\Release_x64` is the prepared 0.7.0 tree and was left
  alone): no warning in the 7zip projects.
- `tools/check_vendored_versions.py` knows 7-Zip: 12 places in 8 files; its test changes each once and wants exactly that place reported.
- 7zdrive (087) got `-failat` and `update`.

## After

| Check | Result |
|---|---|
| `run_engine_probe.py`, Debug and Release 26.06 | 0 failed each (`probe/result_087_*.txt`) |
| `engine553_probe.py`, Debug and Release 26.06 against 26.03 | 0 failed each (`probe/result_after_*.txt`) |
| listing 10,000 entries, new / old | Release 0.018 / 0.018 s, Debug 0.028 / 0.031 s |
| 600 archives with changed bytes | no crash, the same answer as 26.03 for every one |

The first run of the new probe had three FAIL rows, all wrong expectations: the order of the formats, and a RAR5 item whose first
block cannot be read gets "data error" instead of the error of the reading - the same with 26.03, so the rows now compare with the old engine.

GUI probes, Debug build with the new engine, hidden desktop, registry saved and restored identical each time:

| Probe | Result |
|---|---|
| `rar553_probe.ps1` (RAR 1.5-4 PPMd, a link, RAR5 in eight parts, damaged RAR5) | PASS 8, FAIL 0 (`probe/result_rar_gui.txt`) |
| 204, 7z rows (unpacking into a folder) | PASS 4, FAIL 0 (`probe/regress_204.txt`) |
| 176, 7z rows | PASS 4, FAIL 0 (`probe/regress_176.txt`) |
| 119, 7z rows | PASS 8, FAIL 0, NOT DRIVEN 5 (`probe/regress_119.txt`) |
| 093, password | PASS 29, FAIL 0 (`probe/regress_093.txt`) |

`rar553_probe.ps1` needed three corrections of the probe itself, none of the product:

- the reference by the 7z.exe of the machine was called with wrong quoting (no files);
- Alt+F9 on a RAR offered another unpacker: the configuration of this machine carries an association made by an earlier development build
  (*7-Zip (Plugin)* only for `*.7z`, RAR given to an external program). A new installation gets `*.7z;*.rar` (`7zip.cpp`,
  `AddCustomUnpacker`); the probe sets that association inside its registry backup;
- 7z.exe without administrator rights writes the archive's link as a plain file; the plug-in never makes links and says so ("Links that were
  not unpacked: 1"). The link is left out of the reference by its name.

Checks: `build.cmd full` BUILD SUCCEEDED (264 language modules, 21 plug-ins); `check_encoding.py --strict`, `check_vendored_versions.py` TOTAL: 0;
`saltests` 0 failed.

## Findings fixed on the way

- `tools/check_vendored_versions.py` did not compare 7-Zip, so a place naming an old engine would not have been noticed (severity 3): added,
  with the test of the tool.
- A read error in the first block of a RAR5 item is reported as "data error", by 26.03 and 26.06 alike (severity 1, upstream's behaviour):
  not patched, a local patch of a decoder would have to be carried through every upgrade.

- `Restore-Reg` of the shared probe library (`specs/098-long-path-overruns/probe/fix_probe_lib.ps1`) stopped after the import, before it
  compared, when a probe was started below PowerShell 7: Windows PowerShell inherits its module path and does not find `Get-FileHash`
  (severity 3; the registry was restored, but not proved, and the backup stayed). It and `rar553_probe.ps1` now count the SHA-256 by .NET.

## Review

1. Independent, refute-first (2026-12-26): **no MUST**; 2 SHOULD, 5 NOTE. It repeated the comparison with the archives, the 087 and 553 probes on both
   configurations and the RAR GUI probe (PASS 8), tried 324 read errors (no crash, same output from both engines), found the data packed by both engines
   byte-identical, built `7zip.spl` and `7za.dll` in Release from scratch without a warning, and showed that the thread check fails
   on an unpatched engine. All seven findings corrected:
   - the version check did not look at `architecture/13` and at the archive's name in `TC-PATCHES.md` (12 places in 8 files now);
   - the contract of 087 says where the current version is;
   - records: T006, "eight parts", the compiled files without effect in R2, where the 26.03 engine is;
   - `Restore-Reg` above.

## Translations

No text, menu or dialog of the product changed; no refresh needed.
