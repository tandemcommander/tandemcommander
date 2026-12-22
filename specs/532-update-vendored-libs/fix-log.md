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
