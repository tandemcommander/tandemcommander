# Closing report - 532-update-vendored-libs

Backlog item: update-vendored-zlib-sqlite-libssh2 - Update vendored zlib, SQLite and libssh2 to current releases
Outcome: closed

## What changed

- **zlib** 1.2.11 -> 1.4 and **SQLite** 3.28.0 -> 3.55.0, unmodified, checked against the checksums of the projects' sites.
- **libssh2** stays at 1.11.1, still the newest release, but is now the released archive: the plug-in no longer announces
  "1.11.1_DEV". The local patches are untouched.
- `doc/third_party.txt`, `architecture/04`, `12`, `13`, `PRIVACY.md` (the version text SSH servers see), the version shown by `sqlite.dll`.
- `tools/check_vendored_versions.py`, run by every `build.cmd`: fails when one of these places names another version than the source.
- Saving the plug-in icons no longer writes past its buffer when they do not compress (found by the review, older).

### CHANGELOG entry (no `[Unreleased]` section exists - for the maintainer to add)

- **Bundled libraries were years old** (feature 532): zlib is now 1.4 (was 1.2.11), SQLite 3.55.0 (was 3.28.0), and the SFTP plug-in
  identifies libssh2 as the release 1.11.1 instead of a development version, so security scanners recognise it. No known fault of the
  old versions was reachable in the program. Limit: libssh2's security fixes made after 1.11.1 are not in any release yet.

## Measurements (before / after)

- Marks in the built files: before "inflate 1.2.11", "3.28.0", "SSH-2.0-libssh2_1.11.1_DEV"; after "inflate 1.4", "3.55.0",
  "SSH-2.0-libssh2_1.11.1". In Release the linker drops zlib's copyright text: the program holds the version text "1.4", no "1.2.11".
- CVE-2018-25032 on a test stream: 1.2.11 damaged at memLevel 1-5 of 9; 1.4 right at all 9.

## Checks

Encoding guard `TOTAL: 0`; `build.cmd full` Debug and `build.cmd full release` succeeded; `saltests` 776,591 checks, 0 failed; hostile
file test 8 / 8; SFTP harness 280 / 0. Probes: Google Drive 7 / 0, 484 34 / 0, 475 40 / 0, 481 (ZIP) 14 / 0, 531 (SFTP) 39 / 0, 258 (SFTP)
19 / 1 - the row DROPDIR2, which fails by design since feature 279. The first run failed everywhere: zlib 1.4 stopped the Debug build
under `/RTCc` at exit; fixed by switching that check off for the vendored files. The probes ran on Debug; on Release the program was
started, its drive menu opened and closed six times, and its `sqlite.dll` read the probe's four databases right.

## Reviews

1. 0 MUST, 3 SHOULD, 6 NOTE. The Inbox item for libssh2 got its worst case; the icon buffer was fixed; the rest are records.
2. 0 MUST, 1 SHOULD, 6 NOTE, highest severity 2: records corrected.

## Owed to a person

One line added to `manual-checks-owed-before-the-next-release`: the overlay icons of a real Google Drive, a login to a real SSH server,
the key login harness against the Docker server (not available during the run). For information: the text of `PRIVACY.md` changed (the
quoted SSH version only).

## Findings fixed on the way

- `png_write_idats` in `pnglite.c` (severity 3): no reserve for data that do not compress, the result of `compress` ignored.
- `architecture/04-dependencies.md` named wrong users of zlib and SQLite.

## New Inbox items

- sftp-libssh2-security-fixes-made-after-1-11-1 - SFTP: take over libssh2's security fixes made after 1.11.1
