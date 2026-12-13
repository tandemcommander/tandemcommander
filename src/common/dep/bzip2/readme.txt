bzip2/libbzip2 1.0.8 (13 July 2019) - the library only
=====================================================

Source: https://sourceware.org/pub/bzip2/bzip2-1.0.8.tar.gz
SHA-256 of the archive: ab5a03176ee106d3f0fa90e381da478ddae405918153cca248e682cd0c4a2269
Vendored by feature 471 (specs/471-bzip2-cve-fix) on 2026-12-13; replaced 1.0.6 here and the TAR
plug-in's own copy 1.0.5 (src/plugins/tar/bzip, removed). Fixes CVE-2019-12900 (selector count
beyond BZ_MAX_SELECTORS wrote past DState.selectorMtf) and, for TAR, CVE-2010-0405.

Files from the archive: blocksort.c, bzlib.c, bzlib.h, bzlib_private.h, compress.c, crctable.c,
decompress.c, huffman.c, randtable.c, LICENSE.

Local changes (everything else is byte-equal to the archive, apart from line ends and a UTF-8
byte order mark on the two headers):
- compress.c, sendMTFValues: "j = (Int32)(ryy_j - &(yy[0]));" - an explicit cast of a pointer
  difference (silences a 64-bit conversion warning; kept from the earlier vendored copy).

Not part of libbzip2: internal_e.cpp - the core's bz_internal_error (the library calls it on an
internal assertion when built with BZ_NO_STDIO).

Users (all compile these files with BZ_NO_STDIO):
- the core (src/vcxproj/salamand.vcxproj) - src/salbzip2.cpp, the CSalamanderBZIP2Abstract
  service plug-ins use (ZIP bzip2 members, UnISO DMG blocks);
- the TAR plug-in (src/plugins/tar/vcxproj/tar.vcxproj) - .bz2 / .tar.bz2 / .tbz / RPM payloads;
  its bz_internal_error is in src/plugins/tar/bzip/bunzip.cpp;
- saltests (src/vcxproj/saltests/saltests.vcxproj) - src/saltests/bz471_tests.inc.

Licence: LICENSE (bzip2 licence, BSD-style); shipped as doc/license/bzip2_license.txt.
To update: replace the files listed above from a newer release, re-apply the local changes,
update this file, doc/third_party.txt and doc/license/bzip2_license.txt, and run saltests.
