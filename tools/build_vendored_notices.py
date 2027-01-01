#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Generate the per-file notices of libssh (feature 573) and OpenSSL (feature 572) in doc/license:
libssh_file_notices.txt and openssl_file_notices.txt.

The SFTP plugin contains both (src/common/dep/libssh, src/common/dep/openssl). libssh is under the LGPL
version 2.1 (doc/license/license_lgpl21.txt) with an exception for OpenSSL, OpenSSL under the Apache
License 2.0; some of their files name other holders or carry terms of their own (BSD, ISC), and those
ask a binary distribution to carry the notice.

This script takes the files the two libraries' projects compile (vcxproj/libssh_files.props,
vcxproj/openssl_files.props) and every file of the library they #include (transitively), reads the
comments that open each file, and writes those notices verbatim, one block per distinct text, with the
files that carry it; for libssh also the exception and the holders its LGPL files name. Offline and
deterministic: tools/check_third_party_notices.py (run by build.cmd) recomputes the text and fails when
the committed file differs.

Usage: python tools/build_vendored_notices.py [--check] [--root DIR]
Exit: 0 written (or --check equal), 1 differs, 2 usage.
"""

import itertools
import os
import re
import sys

LIBSSH_OUT_REL = ('doc', 'license', 'libssh_file_notices.txt')
LIBSSH_REL = ('src', 'common', 'dep', 'libssh')
LIBSSH_LIST_REL = LIBSSH_REL + ('vcxproj', 'libssh_files.props')
LIBSSH_INCLUDES = ('include', 'src')
OPENSSL_OUT_REL = ('doc', 'license', 'openssl_file_notices.txt')
OPENSSL_REL = ('src', 'common', 'dep', 'openssl')
OPENSSL_LIST_REL = OPENSSL_REL + ('vcxproj', 'openssl_files.props')
OPENSSL_INCLUDES = ('.', 'include', 'crypto', 'providers/common/include', 'providers/implementations/include')
EQ = '=' * 80
DASH = '-' * 80


def read(path):
    with open(path, encoding='utf-8', errors='surrogateescape') as f:
        return f.read().replace('\r\n', '\n')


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


def library_files(root, lib_rel, list_rel, includes):
    """{path relative to the library: text} of the C files in the project's list and what they include."""
    lib = os.path.join(root, *lib_rel)
    todo = [m.replace('\\', '/').split(')')[-1].lstrip('./')
            for m in re.findall(r'<ClCompile Include="([^"]+)"', read(os.path.join(root, *list_rel)))]
    seen = {}
    while todo:
        rel = todo.pop()
        if rel in seen:
            continue
        text = seen[rel] = read(os.path.join(lib, rel))
        for inc in re.findall(r'^\s*#\s*include\s+["<]([^">]+)[">]', text, re.M):
            for d in (os.path.dirname(rel),) + includes:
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


def render_libssh(root):
    blocks, holders = {}, set()
    for rel, text in sorted(library_files(root, LIBSSH_REL, LIBSSH_LIST_REL, LIBSSH_INCLUDES).items()):
        c = leading_comments(text)
        if 'GNU Lesser General Public' in re.sub(r'[\s*]+', ' ', c):
            holders.update(' '.join(x.split()) for x in re.findall(r'Copyright \(c\)[^\n]*', c, re.I))
        elif re.search(r'copyright|licen[cs]e|public domain|permission', c, re.I):
            blocks.setdefault(c, []).append(rel)
    copying = read(os.path.join(root, *LIBSSH_REL, 'COPYING'))
    exception = copying[copying.index('  17. In addition'):copying.index('END OF TERMS')].rstrip()
    w = ['libssh - notices of its individual files\n',
         '\n',
         'The SFTP plugin (plugins\\sftp\\sftp.spl) contains libssh, changed for the program. libssh is under the GNU\n',
         'Lesser General Public License, version 2.1 (doc\\license\\license_lgpl21.txt), some of its files under that\n',
         'version or later, with this addition of its file COPYING:\n',
         '\n',
         exception + '\n',
         '\n',
         'Its files compiled into the plugin name these holders:\n',
         '\n'] + [x + '\n' for x in sorted(holders, key=str.lower)] + [
         '\n',
         'The files below carry terms of their own; each notice is reproduced verbatim from the opening comments of\n',
         'the file, with the files that carry it.\n',
         '\n',
         'Generated by tools/build_vendored_notices.py (feature 573) - do not edit.\n',
         f'Distinct notices: {len(blocks)}\n']
    for c in sorted(blocks, key=lambda c: blocks[c][0].lower()):
        w.append('\n' + EQ + '\nFiles:   ' + ', '.join(blocks[c]) + '\n' + DASH + '\n' + c.rstrip('\n') + '\n')
    return ''.join(w)


def render_openssl(root):
    blocks = {}
    opening = {rel: leading_comments(text) for rel, text in library_files(root, OPENSSL_REL, OPENSSL_LIST_REL, OPENSSL_INCLUDES).items()}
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
NOTICES = (('libssh', LIBSSH_OUT_REL, render_libssh), ('OpenSSL', OPENSSL_OUT_REL, render_openssl))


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
