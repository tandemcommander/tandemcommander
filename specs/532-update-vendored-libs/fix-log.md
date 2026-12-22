# Fix log - 532-update-vendored-libs

## Measured at d26a94365 (before)

- Marks in the Debug build: `tandemcommander.exe` "inflate 1.2.11 Copyright", `utils\sqlite.dll` "3.28.0",
  `sftp.spl` "SSH-2.0-libssh2_1.11.1_DEV" (`grep -aoE` over the files).
- Local edits in the old copies: zlib none, `sqlite3.c` none (byte-equal to upstream's 3.28.0 amalgamation, line ends
  aside), `sqlite3.h` only reformatted (clang-format, an SPDX line). libssh2: the six files of the patches in its
  `readme.txt`, nothing else.
- CVE-2018-25032 reproduced on the vendored 1.2.11 (`Z_FIXED`, matches coded in 31 bits): the stream is damaged at
  memLevel 1-5 while `deflate` / `deflateEnd` report success; 1.4: 9 of 9 right. Not reachable in the program (every
  caller uses the default strategy).
- `probe/gdrive532_probe.ps1` on the old build: 7 / 0 (`probe/result_before.txt`).
- `run_hostile_open.cmd`: 8 / 8.

## Done

- zlib 1.4 (21 files of the archive + `LICENSE`), SQLite 3.55.0 (2 files), both unmodified; archives checked against
  the checksums on zlib.net / sqlite.org.
- libssh2: 1.11.1 is the newest release; tag and archive differ only in the version block of `libssh2.h`. The
  archive's headers replace the tag's; local patches untouched.
- `sqlite.rc`, `doc/third_party.txt`, `architecture/04` (it also named wrong users: ZIP for zlib, dbviewer for
  SQLite), `12`, `13`, `PRIVACY.md` (the quoted SSH version text).
- `tools/check_vendored_versions.py` in `build.cmd`; `tools/test_check_vendored_versions.py`: 5 tests, each place broken
  once.
- `src/saltests/zlib532_tests.inc`.

## Procedure

- `tasks.md` was written together with the plan and only then checked against the rules of `speckit-tasks`; the
  specify input was put straight into `spec.md`.

## Findings

- libssh2's development branch holds fixes of faults a server can trigger that no release has -> Inbox (below).

## Fix attempt 1: the Debug build ended at exit

- First run of the probes on the new build: 1 / 6 in the Google Drive probe and every row of the others FAIL ("the
  program did not show its main window"). Cause (stack by cdb): `deflate_slow` of zlib 1.4 truncates integers on
  purpose, the core's Debug build has `/RTCc` on for every zlib file except `trees.c` -> `_RTC_Check_2_to_1` in
  `CPlugins::Save` -> `png_set_data` -> `compress`, in the middle of saving the configuration; the mark "Save In
  Progress" then stopped every later start of the probe with the "configuration is corrupted" question.
- `saltests` had passed: it is built without `/RTCc`. Release does not use it either.
- Fix: `SmallerTypeCheck` off for all nine zlib files and for `sqlite.dll` (Debug), noted in both `readme.txt`.
- The maintainer's registry key: every probe restored it, SHA-256 00D5C69D... before and after. A start test of mine was
  begun while probe 531 still ran and backed up that probe's state; 531's own restore came later and was verified.

## After the fix (Debug, commit c0293c593)

- `probe/regress532.ps1`, the logs in `probe/regress_*_after.txt`: Google Drive 7 / 0, 484 34 / 0, 475 40 / 0,
  481 14 / 0; 258 and 531 see *Final checks*. Every probe left the registry key identical.

## Review

Round 1 (independent agent, refute-first): no MUST. The origins, the unmodified files, the libssh2 patches, the
callers, SQLite 3.28 against 3.55 on eight databases and the negative control of `zlib532_tests.inc` (10 failures on
1.2.11) were confirmed.

- S1 (severity 8, older than 532): the Inbox item missed upstream 97acf3df (a 32-bit sum lets a length near 4 GB
  through) -> added as its first case, with the other fixes that name no advisory; severity 7 -> 8.
- S2: probes and Release to be repeated on the fixed build -> *Final checks*.
- S3: the placeholder in `FEATURE-HISTORY.md` -> filled at closing.
- N1: the BOM of `FEATURE-HISTORY.md` and `saltests.vcxproj` as on `main` again. N2: `architecture/13`, SQLite's version.
  N3: `architecture/12` is compared too.
- N4 / N6: see below.

## Findings fixed on the way

- `pnglite.c`, `png_write_idats` (severity 3, older than 532): the block for the saved plug-in icons had no reserve for
  data that do not compress; `compress` was given 4 bytes too many and its result was ignored. Now `compressBound`, the
  result goes up to `CIconList::SaveToPNG`, which also frees its buffer on a failure. `saltests` compiles pnglite and
  zlib's `compress.c` (own object name). Negative control with the old file: 4 failures (a write past the block, a
  picture that does not come back); new: 7,146 checks, 0 failed.
