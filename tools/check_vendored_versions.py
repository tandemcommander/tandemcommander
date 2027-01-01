#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""The versions of the vendored zlib, SQLite, libssh, OpenSSL and 7-Zip are named alike everywhere (features 532, 553, 572, 573).

A security review reads the version from the built file and from doc/third_party.txt; an update that
misses one place makes the two disagree. This check takes the version from the library's own header
or source (a pattern with several groups: the parts of the number) and compares every place that
repeats it. It also refuses a development version text ("3.55.0_DEV").
Run by build.cmd. Offline.

Usage: python tools/check_vendored_versions.py [--root DIR]
Exit: 0 all equal, 1 findings, 2 usage.
"""

import argparse
import os
import re
import sys

VER = r'([0-9]+(?:\.[0-9]+)+(?:[-_][0-9A-Za-z]+)?)'
DEP = 'src/common/dep/'
THIRD = 'doc/third_party.txt'
ARCH = 'architecture/04-dependencies.md'
ZIP7 = 'src/plugins/7zip/7za/'

# library -> (file with the version, pattern), [(file, pattern, how many places)]
LIBS = {
    'zlib': ((DEP + 'zlib/zlib.h', r'#define ZLIB_VERSION "([^"]+)"'), [
        (DEP + 'zlib/readme.txt', r'\Azlib ' + VER, 1),
        (THIRD, r'zlib compression library, version\s+' + VER, 1),
        (ARCH, r'\| zlib ' + VER + r' \|', 1),
    ]),
    'SQLite': ((DEP + 'sqlite/sqlite3.c', r'#define SQLITE_VERSION\s+"([^"]+)"'), [
        ('src/plugins/shared/sqlite/sqlite3.h', r'#define SQLITE_VERSION\s+"([^"]+)"', 1),
        ('src/vcxproj/sqlite/sqlite.rc', r'#define SQLITE_RC_VERSION_TXT "([^"]+)"', 1),
        ('src/vcxproj/sqlite/sqlite.rc', r'FILEVERSION ([0-9]+,[0-9]+,[0-9]+),0', 1),
        (DEP + 'sqlite/readme.txt', r'\ASQLite ' + VER, 1),
        (THIRD, r'uses SQLite, version\s+' + VER, 1),
        (ARCH, r'\| SQLite ' + VER + r' \|', 1),
    ]),
    'libssh': ((DEP + 'libssh/include/libssh/libssh_version.h', r'#define LIBSSH_VERSION_MAJOR\s+([0-9]+)\s+'
                r'#define LIBSSH_VERSION_MINOR\s+([0-9]+)\s+#define LIBSSH_VERSION_MICRO\s+([0-9]+)'), [
        (DEP + 'libssh/readme.txt', r'Vendored version: release ' + VER, 1),
        (DEP + 'libssh/readme.txt', r'archive libssh-' + VER + r'\.tar\.xz', 1),
        (THIRD, r'\(https://www\.libssh\.org\), version\s+' + VER, 1),
        (ARCH, r'\| libssh ' + VER + r' \|', 1),
        ('architecture/12-project-reference.md', r'SFTP plugin: vendored libssh ' + VER, 1),
        ('PRIVACY.md', r'SSH-2\.0-libssh_' + VER, 1),
    ]),
    'OpenSSL': ((DEP + 'openssl/include/openssl/opensslv.h', r'define OPENSSL_VERSION_STR "([^"]+)"'), [
        (DEP + 'openssl/readme.txt', r'Vendored version: release ' + VER, 1),
        (DEP + 'openssl/readme.txt', r'archive openssl-' + VER + r'\.tar\.gz', 1),
        (THIRD, r'\(https://openssl-library\.org\), version\s+' + VER, 1),
        (ARCH, r'\| OpenSSL ' + VER + r' \|', 1),
    ]),
    '7-Zip': ((ZIP7 + 'C/7zVersion.h', r'#define MY_VERSION_NUMBERS "([^"]+)"'), [
        (ZIP7 + 'TC-PATCHES.md', r'pristine subset of 7-Zip ' + VER + r'\*\*', 1),
        (ZIP7 + 'TC-PATCHES.md', r'\| Version \| 7-Zip \*\*' + VER + r'\*\*', 1),
        (ZIP7 + 'TC-PATCHES.md', r'releases/download/' + VER + '/7z', 1),
        (ZIP7 + 'TC-PATCHES.md', r'\| Archive \| `7z([0-9]+)-src', 1),
        (ZIP7 + 'TC-PATCHES.md', r'/7z([0-9]+)-src', 1),
        (THIRD, r'\(7za\.dll, version ' + VER + ',', 1),
        ('README.md', r'\(7-Zip engine ' + VER + r'\)', 1),
        ('architecture/02-solution-structure.md', r'7-Zip archive engine \(' + VER + ';', 1),
        (ARCH, r'source-built engine — 7-Zip ' + VER + ' —', 1),
        ('architecture/09-plugin-catalog.md', r'bundled 7-Zip ' + VER + ' engine', 1),
        ('architecture/12-project-reference.md', r'own engine \(feature 087\), 7-Zip ' + VER + ' since', 1),
        ('architecture/13-enterprise-readiness.md', r'feature 553; the engine is 7-Zip ' + VER + r'\.\*', 1),
    ]),
}


def read(root, rel):
    with open(os.path.join(root, *rel.split('/')), encoding='utf-8-sig', errors='surrogateescape') as f:
        return f.read()


def check(root):
    """The list of findings (texts)."""
    out = []
    for lib, ((src, pat), places) in LIBS.items():
        try:
            m = re.search(pat, read(root, src))
        except OSError as e:
            out.append('%s: cannot read %s (%s)' % (lib, src, e.strerror))
            continue
        if not m:
            out.append('%s: no version in %s' % (lib, src))
            continue
        want = '.'.join(m.groups())
        if not re.fullmatch(r'[0-9]+(\.[0-9]+)+', want):
            out.append('%s: "%s" in %s is not a released version' % (lib, want, src))
        for rel, p, count in places:
            try:
                got = re.findall(p, read(root, rel))
            except OSError as e:
                out.append('%s: cannot read %s (%s)' % (lib, rel, e.strerror))
                continue
            if len(got) != count:
                out.append('%s: %s names the version %d times, expected %d (%s)' % (lib, rel, len(got), count, p))
            for g in got:
                # an archive's name has no dots: 7z2606-src is 26.06
                if g.replace(',', '.') != (want.replace('.', '') if g.isdigit() else want):
                    out.append('%s: %s says %s, the source is %s' % (lib, rel, g, want))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--root', default=os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    findings = check(ap.parse_args().root)
    for f in findings:
        print(f)
    print('check_vendored_versions TOTAL: %d' % len(findings))
    return 1 if findings else 0


if __name__ == '__main__':
    sys.exit(main())
