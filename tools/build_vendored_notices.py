#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Generate the per-file notices of libssh2 (feature 456) and OpenSSL (feature 572) in doc/license:
libssh2_file_notices.txt and openssl_file_notices.txt.

The SFTP plugin compiles libssh2 (src/common/dep/libssh2). Besides its COPYING (shipped as
doc/license/libssh2_license.txt) several of its files carry their own copyright notice and licence
- Niels Provos's Blowfish (BSD), Ted Unangst's bcrypt_pbkdf and Damien Miller's ChaCha20-Poly1305
(ISC-style) - and many name copyright holders that COPYING
lists only in part. BSD and ISC terms ask a binary distribution to carry those notices.

This script takes the files the SFTP plugin's project compiles (src/plugins/sftp/vcxproj/sftp.vcxproj)
and every libssh2 file they #include "..." (transitively; blowfish.c and openssl.c are included that
way), reads the comments that open each file, and writes them verbatim, one block per distinct
text, with the files that carry it. Offline and deterministic: tools/check_third_party_notices.py
(run by build.cmd) recomputes the text and fails when the committed file differs.

OpenSSL (src/common/dep/openssl, inside the same plugin) is under the Apache License 2.0; the files
compiled from it that name other holders or carry terms of their own (BSD) are listed the same way.

Usage: python tools/build_vendored_notices.py [--check] [--root DIR]
Exit: 0 written (or --check equal), 1 differs, 2 usage.
"""

import itertools
import os
import re
import sys

OUT_REL = ('doc', 'license', 'libssh2_file_notices.txt')
PROJECT_REL = ('src', 'plugins', 'sftp', 'vcxproj', 'sftp.vcxproj')
LIB_REL = ('src', 'common', 'dep', 'libssh2')
# crypto.c / crypto.h #include every crypto backend under #if; the plugin defines LIBSSH2_OPENSSL
# (sftp.props), so only openssl.c / openssl.h are compiled - the others are left out
INACTIVE = {'wincng.c', 'wincng.h', 'libgcrypt.c', 'libgcrypt.h', 'mbedtls.c', 'mbedtls.h',
            'os400qc3.c', 'os400qc3.h'}
OPENSSL_OUT_REL = ('doc', 'license', 'openssl_file_notices.txt')
OPENSSL_REL = ('src', 'common', 'dep', 'openssl')
OPENSSL_LIST_REL = OPENSSL_REL + ('vcxproj', 'openssl_files.props')
OPENSSL_INCLUDES = ('.', 'include', 'crypto', 'providers/common/include', 'providers/implementations/include')
EQ = '=' * 80
DASH = '-' * 80


def read(path):
    with open(path, encoding='utf-8', errors='surrogateescape') as f:
        return f.read().replace('\r\n', '\n')


def compiled_files(root):
    """Absolute paths of the libssh2 files compiled into the SFTP plugin, includes resolved."""
    lib = os.path.normcase(os.path.join(root, *LIB_REL))
    proj = os.path.join(root, *PROJECT_REL)
    base = os.path.dirname(proj)
    todo = []
    for m in re.finditer(r'<(?:ClCompile|ClInclude) Include="([^"]+)"', read(proj)):
        p = os.path.normpath(os.path.join(base, m.group(1).replace('\\', os.sep)))
        if os.path.normcase(p).startswith(lib + os.sep):
            todo.append(p)
    dirs = [os.path.join(root, *LIB_REL, 'src'), os.path.join(root, *LIB_REL, 'include')]
    seen = set()
    while todo:
        p = todo.pop()
        key = os.path.normcase(p)
        if key in seen or not os.path.isfile(p) or os.path.basename(key) in INACTIVE:
            continue
        seen.add(key)
        for inc in re.findall(r'^\s*#\s*include\s+"([^"]+)"', read(p), re.M):
            for d in [os.path.dirname(p)] + dirs:
                q = os.path.normpath(os.path.join(d, inc))
                if os.path.isfile(q):
                    todo.append(q)
                    break
    return sorted((os.path.join(root, *LIB_REL, os.path.relpath(k, lib)) for k in seen),
                  key=lambda p: os.path.relpath(p, root).replace('\\', '/').lower())


def leading_comments(text):
    """The comments that open a file (block and line comments, blank lines between them)."""
    out, i, n = [], 0, len(text)
    while i < n:
        while i < n and text[i] in ' \t\n':
            i += 1
        if text.startswith('/*', i):
            j = text.find('*/', i + 2)
            if j < 0:
                break
            out.append(text[i:j + 2])
            i = j + 2
        elif text.startswith('//', i):
            j = text.find('\n', i)
            j = n if j < 0 else j
            out.append(text[i:j])
            i = j
        else:
            break
    return '\n'.join(out)


def render(root):
    files = compiled_files(root)
    blocks = {}
    for p in files:
        c = leading_comments(read(p))
        if not re.search(r'copyright|licen[cs]e|public domain|permission', c, re.I):
            continue
        blocks.setdefault(c, []).append(os.path.relpath(p, os.path.join(root, *LIB_REL)).replace('\\', '/'))
    w = ['libssh2 - notices of its individual files\n',
         '\n',
         'The SFTP plugin (plugins\\sftp\\sftp.spl) contains libssh2. Its general copyright notice and\n',
         'licence are doc\\license\\libssh2_license.txt (libssh2\'s COPYING). The files below, compiled into\n',
         'the plugin, carry their own copyright notices and, some of them, their own licence terms; each\n',
         'is reproduced verbatim from the opening comment of the file, with the files that carry it.\n',
         '\n',
         'Generated by tools/build_vendored_notices.py (feature 456) - do not edit.\n',
         f'Files compiled: {len(files)}; distinct notices: {len(blocks)}\n']
    for c in sorted(blocks, key=lambda c: blocks[c][0].lower()):
        w.append('\n' + EQ + '\n')
        w.append('Files:   ' + ', '.join(blocks[c]) + '\n')
        w.append(DASH + '\n')
        w.append(c.rstrip('\n') + '\n')
    return ''.join(w)


def openssl_files(root):
    """{path relative to the library: text} of the C files in the project's list and what they include."""
    lib = os.path.join(root, *OPENSSL_REL)
    todo = [m.replace('\\', '/').split(')')[-1].lstrip('./')
            for m in re.findall(r'<ClCompile Include="([^"]+)"', read(os.path.join(root, *OPENSSL_LIST_REL)))]
    seen = {}
    while todo:
        rel = todo.pop()
        if rel in seen:
            continue
        text = seen[rel] = read(os.path.join(lib, rel))
        for inc in re.findall(r'^\s*#\s*include\s+["<]([^">]+)[">]', text, re.M):
            for d in (os.path.dirname(rel),) + OPENSSL_INCLUDES:
                q = os.path.normpath(os.path.join(d, inc)).replace('\\', '/')
                if not q.startswith('..') and os.path.isfile(os.path.join(lib, q)):
                    todo.append(q)
                    break
    return seen


def openssl_scripts(root):
    """{path: opening comment} of the scripts the assembler files of the project's list were generated from."""
    lib = os.path.join(root, *OPENSSL_REL)
    found = {}
    for m in re.findall(r'<MASM Include="([^"]+)\.asm"', read(os.path.join(root, *OPENSSL_LIST_REL))):
        folder, name = os.path.split(m.replace('\\', '/').split(')')[-1].lstrip('./'))
        rel = '%s/asm/%s.pl' % (folder, name)
        if os.path.isfile(os.path.join(lib, rel)):
            lines = itertools.takewhile(lambda x: x.startswith('#') or not x.strip(), read(os.path.join(lib, rel)).split('\n'))
            found[rel] = '\n'.join(x for x in lines if not x.startswith('#!')).strip('\n')
    return found


def render_openssl(root):
    blocks = {}
    opening = {rel: leading_comments(text) for rel, text in openssl_files(root).items()}
    opening.update(openssl_scripts(root))
    for rel, c in sorted(opening.items()):
        others = [x for x in re.findall(r'copyright[^\n]*', c, re.I)
                  if re.search(r'[0-9]{4}|\(c\)', x, re.I) and 'The OpenSSL Project Authors' not in x]
        if others or re.search(r'Redistribution and use|Permission (?:is hereby|to use)', c):
            blocks.setdefault(c, []).append(rel)
    w = ['OpenSSL - notices of its individual files\n',
         '\n',
         'The SFTP plugin (plugins\\sftp\\sftp.spl) contains the cryptographic library of OpenSSL, Copyright (c)\n',
         '1998-2026 The OpenSSL Project Authors, Copyright (c) 1995-1998 Eric A. Young, Tim J. Hudson, under the\n',
         'Apache License 2.0 (doc\\license\\license_apache2.txt). The files below, compiled into the plugin, name\n',
         'other copyright holders and, some of them, terms of their own; each notice is reproduced verbatim from\n',
         'the opening comments of the file, with the files that carry it.\n',
         '\n',
         'Generated by tools/build_vendored_notices.py (feature 572) - do not edit.\n',
         f'Distinct notices: {len(blocks)}\n']
    for c in sorted(blocks, key=lambda c: blocks[c][0].lower()):
        w.append('\n' + EQ + '\nFiles:   ' + ', '.join(blocks[c]) + '\n' + DASH + '\n' + c.rstrip('\n') + '\n')
    return ''.join(w)


# what is generated: (library, file, function that makes its text)
NOTICES = (('libssh2', OUT_REL, render), ('OpenSSL', OPENSSL_OUT_REL, render_openssl))


def main(argv):
    if any(a in ('-h', '--help', '/?') for a in argv):
        print(__doc__.strip())
        return 0
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    check = False
    args = list(argv)
    while args:
        a = args.pop(0)
        if a == '--check':
            check = True
        elif a == '--root' and args:
            root = os.path.abspath(args.pop(0))
        else:
            print('usage: build_vendored_notices.py [--check] [--root DIR]', file=sys.stderr)
            return 2
    bad = 0
    for name, rel, make in NOTICES:
        text = make(root).encode('utf-8')
        out = os.path.join(root, *rel)
        if check:
            old = open(out, 'rb').read().replace(b'\r\n', b'\n') if os.path.isfile(out) else b''
            print(name + ' file notices: ' + ('equal' if old == text else 'DIFFER - run tools/build_vendored_notices.py'))
            bad |= old != text
        else:
            with open(out, 'wb') as f:
                f.write(text)
            print(f'written {os.path.relpath(out, root)}: {len(text)} bytes')
    return int(bad)


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
