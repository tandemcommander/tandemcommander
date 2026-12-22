zlib 1.4 (4 November 2026) - the library without its gzip file functions
======================================================================

Source: https://zlib.net/zlib-1.4.tar.gz (tag v1.4 of https://github.com/madler/zlib)
SHA-256 of the archive: 02dd159783677a749c04adbdd02b55b8a2bcc7e054f51b76b549199a916ad584
Vendored by feature 532 (specs/532-update-vendored-libs) on 2026-12-22; replaced 1.2.11
(CVE-2018-25032: deflate with Z_FIXED wrote over its own symbol buffer; reproduced by the
saltests of src/saltests/zlib532_tests.inc).

Files from the archive: adler32.c, compress.c, crc32.c, crc32.h, deflate.c, deflate.h, gzguts.h,
inffast.c, inffast.h, inffixed.h, inflate.c, inflate.h, inftrees.c, inftrees.h, trees.c, trees.h,
zconf.h, zlib.h, zutil.c, zutil.h, README, LICENSE. Not taken: gz*.c, infback.c, uncompr.c, contrib.

Local changes: none (byte-equal to the archive, apart from line ends).

Users:
- the core (src/vcxproj/salamand.vcxproj) - src/salzlib.cpp, the CSalamanderZLIBAbstract service
  plug-ins use (FTP MODE Z, UnISO DMG and ISZ blocks), and pnglite;
- saltests (src/vcxproj/saltests/saltests.vcxproj) - src/saltests/zlib532_tests.inc.
ZIP, TAR and src/salinflt.cpp have their own (Info-ZIP) inflate, libssh2 is built without zlib.

IMPORTANT build note (Debug builds): these files must be compiled without /RTCc
(SmallerTypeCheck=false, set for each file in src/vcxproj/salamand.vcxproj). The code cuts integers
to smaller types on purpose; /RTCc ends the program on it:
with 1.4 the Debug build stopped in deflate_slow while saving the plug-in icons at exit (feature 532).

Licence: LICENSE (zlib licence); shipped as doc/license/license_zlib.txt.
To update: replace the files listed above from a newer release, update this file,
doc/third_party.txt and architecture/04-dependencies.md (tools/check_vendored_versions.py, run by
build.cmd, compares them) and run saltests.
