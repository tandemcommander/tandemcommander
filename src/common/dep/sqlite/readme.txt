SQLite 3.55.0 (7 December 2026) - the amalgamation
=================================================

Source: https://sqlite.org/2026/sqlite-amalgamation-3550000.zip
SHA3-256 of the archive: d1ae05ff834bde94ce8d795034d3727ea12fae09711b96703539ba580b824214
Vendored by feature 532 (specs/532-update-vendored-libs) on 2026-12-22; replaced 3.28.0.

Files from the archive: sqlite3.c (here) and sqlite3.h (src/plugins/shared/sqlite/sqlite3.h).
Local changes: none (byte-equal to the archive, apart from line ends). precomp.h is not SQLite's;
it only checks that the project defines SQLITE_API.

Built by src/vcxproj/sqlite/sqlite.vcxproj as utils\sqlite.dll. The only user is the core
(src/shiconov.cpp): it reads the folder of Google Backup and Sync from its sync_config.db.

IMPORTANT build note (Debug builds): these files must be compiled without /RTCc
(SmallerTypeCheck=false, src/vcxproj/sqlite/sqlite_debug.props). The code cuts integers
to smaller types on purpose; /RTCc ends the program on it.

Licence: public domain.
To update: replace the two files, set the version in src/vcxproj/sqlite/sqlite.rc (twice), update
this file, doc/third_party.txt and architecture/04-dependencies.md
(tools/check_vendored_versions.py, run by build.cmd, compares them) and run
specs/532-update-vendored-libs/probe/gdrive532_probe.ps1.
