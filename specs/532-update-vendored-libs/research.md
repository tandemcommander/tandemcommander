# Research - 532

## R1 zlib 1.4
- **Decision**: 1.4 (2026-11-04), from `zlib-1.4.tar.gz`, SHA-256
  `02dd159783677a749c04adbdd02b55b8a2bcc7e054f51b76b549199a916ad584` (equal to the value on zlib.net).
- **Rationale**: the newest release. Besides CVE-2018-25032 and CVE-2022-37434 it repairs faults in code compiled
  here (`inflateGetDictionary`, a window overrun after `inflateSync`, `deflatePrime`), none with a caller in the program.
- **Alternatives**: 1.3.1 / 1.3.2 - older, would be flagged again (CVE-2026-85091, CVE-2026-4738 by version).
- The compiled subset stays (adler32, compress, crc32, deflate, inffast, inflate, inftrees, trees, zutil); no `gz*`.

## R2 SQLite 3.55.0
- **Decision**: `sqlite-amalgamation-3550000.zip`, SHA3-256
  `d1ae05ff834bde94ce8d795034d3727ea12fae09711b96703539ba580b824214` (equal to sqlite.org's download page).
- **Alternatives**: dropping the DLL - the item expects a current SQLite, and the configured folder would be lost.

## R3 libssh2 1.11.1
- **Decision**: 1.11.1 is still the newest release. `git archive` of the tag and the release tarball
  (SHA-256 `d9ec76cbe34db98eec3539fe2c899d26b0c837cb3eb466a56b0f109cabf658f7`) differ, line ends aside, only in
  the version block of `include/libssh2.h`. The vendored tree differs from the tag only in the six files with
  local patches. So the update is the release's `include/*.h`; the patched files stay.
- **Alternatives**: the development branch - a snapshot no tool can match, SHA-1 methods off by default (old servers
  would stop working), internal names renamed.
- **Found**: that branch holds security fixes for faults a server can trigger, not in any release -> Inbox item.

## R4 Google Drive check
- `SHGetFolderPathW(CSIDL_LOCAL_APPDATA)` follows `%USERPROFILE%` of the process when the folder exists
  (measured), so a probe can give the program a fixture database without touching the real profile. The drive
  list is read through the seam `TC_PROBE_DRIVES_DUMP`.
