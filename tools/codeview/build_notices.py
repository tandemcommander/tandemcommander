#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Generate doc/license/codeview_third_party.txt - the licence notices of the Code Viewer (feature 456).

The Code Viewer ships 224 TextMate grammars, 12 colour themes and a WebAssembly regular-expression
engine. Their licences (MIT, BSD, ISC, Apache-2.0, MPL-2.0, ...) ask a binary distribution to carry
each asset's copyright notice and licence text. This script writes them into the file both packages
carry (doc/license/*.txt, feature 441):

1. installs the pinned npm packages of tools/codeview/pins.json ("npm" + "notice_npm") into a work
   folder, or reuses one given with --work (the only step that needs the network);
2. reads the shipped assets from src/plugins/codeview/web/licence-manifest.json;
3. copies, for every shipped asset, the verbatim licence block of tm-grammars/NOTICE or
   tm-themes/NOTICE; the assets the upstream NOTICE lacks take their text from
   tools/codeview/manual-licence-texts.json;
4. adds the notices of Shiki and of the engine (vscode-oniguruma MIT, Oniguruma BSD-2-Clause) and
   the engine's SHA-256 - after checking that the installed vscode-oniguruma onig.wasm is
   byte-identical to the module inlined in web/shiki/engine.js;
5. refuses (exit 1) when a shipped asset has no licence text, instead of writing a partial file.

Run it whenever pins.json or the shipped asset list changes; commit its output.
tools/check_third_party_notices.py (run by build.cmd) fails when the file and the shipped assets
or the engine no longer match.

Usage:
  python tools/codeview/build_notices.py [--work DIR] [--keep] [--check]
    --work DIR  reuse (or create) this npm work folder
    --keep      keep the temporary work folder
    --check     do not write; exit 1 when the committed file differs from what would be written
Exit: 0 written (or --check equal), 1 refused / differs, 2 usage.
"""

import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import check_third_party_notices as chk  # noqa: E402  (shared parsing rules)

MANIFEST = os.path.join(ROOT, 'src', 'plugins', 'codeview', 'web', 'licence-manifest.json')
ENGINE = os.path.join(ROOT, 'src', 'plugins', 'codeview', 'web', 'shiki', 'engine.js')
MANUAL = os.path.join(HERE, 'manual-licence-texts.json')
OUT = os.path.join(ROOT, 'doc', 'license', 'codeview_third_party.txt')
EQ = '=' * 80
DASH = '-' * 80


def npm_install(work, pins):
    # every pinned package, so that a work folder shared with build_web.py keeps what it needs
    deps = dict(pins['npm'])
    deps.update({k: v for k, v in pins['notice_npm'].items() if not k.startswith('_')})
    with open(os.path.join(work, 'package.json'), 'w', encoding='utf-8') as f:
        json.dump({'name': 'codeview-notices', 'private': True, 'dependencies': deps}, f, indent=1)
    npm = 'npm.cmd' if os.name == 'nt' else 'npm'
    subprocess.run([npm, 'install', '--no-audit', '--no-fund', '--ignore-scripts'], cwd=work, check=True)


def read(path):
    with open(path, encoding='utf-8') as f:
        return f.read().replace('\r\n', '\n')


def notice_blocks(path):
    """Upstream NOTICE -> (preamble, [(files, block_text)]). A block starts only at a line of '='
    followed by a 'Files:' line: licence texts themselves contain lines of '=' (LLVM's notice)."""
    text = read(path)
    starts = [m.start() for m in re.finditer(r'^={20,}\nFiles:', text, re.M)]
    if not starts:
        raise SystemExit('FATAL: no blocks in ' + path)
    blocks = []
    for i, s in enumerate(starts):
        e = starts[i + 1] if i + 1 < len(starts) else len(text)
        body = text[s:e].split('\n', 1)[1].rstrip('\n') + '\n'   # drop the '=' line
        files = [x.strip() for x in re.match(r'Files:\s*(.*)', body).group(1).split(',') if x.strip()]
        blocks.append((files, body))
    return text[:starts[0]], blocks


def package_version(work, name):
    return json.load(open(os.path.join(work, 'node_modules', name, 'package.json'), encoding='utf-8'))['version']


def build(work, pins):
    man = json.load(open(MANIFEST, encoding='utf-8'))
    manual = json.load(open(MANUAL, encoding='utf-8'))['texts']
    nm = os.path.join(work, 'node_modules')

    # pinned versions really installed
    for name, ver in list(pins['npm'].items()) + list(pins['notice_npm'].items()):
        if name.startswith('_') or name in ('esbuild', 'linguist-languages'):
            continue
        got = package_version(work, name)
        if got != ver:
            raise SystemExit(f'FATAL: {name} {got} installed, {ver} pinned')

    # the engine
    onig = open(os.path.join(nm, 'vscode-oniguruma', 'release', 'onig.wasm'), 'rb').read()
    shipped_sha = chk.engine_sha256(ENGINE)
    onig_sha = hashlib.sha256(onig).hexdigest()
    if shipped_sha != onig_sha:
        raise SystemExit(f'FATAL: the engine in engine.js ({shipped_sha}) is not vscode-oniguruma '
                         f'{pins["notice_npm"]["vscode-oniguruma"]} onig.wasm ({onig_sha}): find its origin '
                         'and pin the package it comes from')

    _, gblocks = notice_blocks(os.path.join(nm, 'tm-grammars', 'NOTICE'))
    _, tblocks = notice_blocks(os.path.join(nm, 'tm-themes', 'NOTICE'))
    gby = {f: i for i, (fs, _) in enumerate(gblocks) for f in fs}
    tby = {f: i for i, (fs, _) in enumerate(tblocks) for f in fs}

    used = {}        # (kind, block index) -> list of (file, licence, source)
    manual_used = []
    missing = []
    for key in sorted(man['shipped']):
        v = man['shipped'][key]
        if v['kind'] == 'grammar':
            fname, table, kind = key + '.json', gby, 'g'
        else:
            fname, table, kind = key.split(':', 1)[1] + '.json', tby, 't'
        if fname in table:
            used.setdefault((kind, table[fname]), []).append((fname, v.get('licence'), v.get('source', '')))
        elif kind == 'g' and key in manual:
            manual_used.append((fname, key, v))
        else:
            missing.append(key)
    if missing:
        raise SystemExit('FATAL: no licence text for shipped asset(s): ' + ', '.join(missing))

    out = []
    w = out.append
    w('Code Viewer - Third Party Software Notices\n')
    w('\n')
    w('The Code Viewer (codeview) plugin of Tandem Commander highlights source code with Shiki, its\n'
      'WebAssembly regular-expression engine (vscode-oniguruma, embedding Oniguruma), and the TextMate\n'
      'grammars and colour themes listed below. Each is distributed under its own licence; the\n'
      'copyright notice and the licence text of each are reproduced below, as received from the\n'
      'upstream projects (the NOTICE files of the tm-grammars and tm-themes packages, and the\n'
      'packages\' own licence files). The grammars and themes are shipped in source form inside\n'
      'codeview.spl; the same files are in the source code of Tandem Commander\n'
      '(src/plugins/codeview/web/shiki/), and each block names the upstream source.\n')
    w('\n')
    w('Generated by tools/codeview/build_notices.py (feature 456) - do not edit.\n')
    vers = [f'{n} {pins["npm"][n]}' for n in sorted(pins['npm']) if n not in ('esbuild', 'linguist-languages')]
    vers.append('vscode-oniguruma ' + pins['notice_npm']['vscode-oniguruma'])
    w('Packages: ' + ', '.join(vers) + '\n')
    w(f'{chk.ENGINE_KEY} {shipped_sha}\n')
    n_g = sum(1 for v in man['shipped'].values() if v['kind'] == 'grammar')
    n_t = sum(1 for v in man['shipped'].values() if v['kind'] == 'theme')
    w(f'Assets: {n_g} grammars, {n_t} themes\n')

    def section(title, parts):
        w('\n' + EQ + '\n')
        w(title + '\n')
        w(DASH + '\n')
        w(parts.rstrip('\n') + '\n')

    shiki_lic = read(os.path.join(nm, 'shiki', 'LICENSE'))
    for p in ('@shikijs/core', '@shikijs/engine-oniguruma', '@shikijs/langs', '@shikijs/themes'):
        if read(os.path.join(nm, *p.split('/'), 'LICENSE')) != shiki_lic:
            raise SystemExit(f'FATAL: {p} has another licence text than shiki - add it')
    section('Component: Shiki (shiki, @shikijs/core, @shikijs/engine-oniguruma, @shikijs/langs, '
            '@shikijs/themes)\nLicence: MIT\nSource:  https://github.com/shikijs/shiki', shiki_lic)
    section('Component: vscode-oniguruma (the WebAssembly engine, onig.wasm)\nLicence: MIT\n'
            'Source:  https://github.com/microsoft/vscode-oniguruma',
            read(os.path.join(nm, 'vscode-oniguruma', 'LICENSE.txt')))
    section('Component: Oniguruma, as embedded in vscode-oniguruma (third-party notices of vscode-oniguruma)\n'
            'Licence: BSD-2-Clause\nSource:  https://github.com/kkos/oniguruma',
            read(os.path.join(nm, 'vscode-oniguruma', 'NOTICES.txt')))

    def asset_block(kind, idx, items):
        body = (gblocks if kind == 'g' else tblocks)[idx][1]
        files = ', '.join(f for f, _, _ in items)
        lics = ', '.join(sorted({str(l) for _, l, _ in items}))
        w('\n' + EQ + '\n')
        w(f'Files:   {files}\n')
        w(f'Licence: {lics}\n')
        for f, _, s in items:
            w(f'Source:  {f}: {s}\n')
        w(DASH + '\n')
        w('Upstream notice block:\n')
        w(body)

    w('\n\n' + '#' * 80 + '\nTextMate grammars\n' + '#' * 80 + '\n')
    entries = [(items[0][0], k, i, items) for (k, i), items in used.items() if k == 'g']
    entries += [(f, 'm', key, v) for f, key, v in manual_used]
    for first, k, i, items in sorted(entries, key=lambda e: e[0]):
        if k == 'g':
            asset_block(k, i, items)
        else:
            m = manual[i]
            w('\n' + EQ + '\n')
            w(f'Files:   {first}\n')
            w(f'Licence: {items.get("licence")}\n')
            w(f'Source:  {first}: {items.get("source", "")}\n')
            w(DASH + '\n')
            w(f'Licence text (from {m["url"]}):\n')
            w(m['text'].replace('\r\n', '\n').rstrip('\n') + '\n')

    w('\n\n' + '#' * 80 + '\nColour themes\n' + '#' * 80 + '\n')
    for first, k, i, items in sorted([(it[0][0], k, i, it) for (k, i), it in used.items() if k == 't']):
        asset_block(k, i, items)
    return ''.join(out)


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--work', default=None)
    ap.add_argument('--keep', action='store_true')
    ap.add_argument('--check', action='store_true')
    if any(a in ('-h', '--help', '/?') for a in argv):
        print(__doc__.strip())
        return 0
    args = ap.parse_args(argv)
    pins = json.load(open(os.path.join(HERE, 'pins.json'), encoding='utf-8'))
    temp = args.work is None
    work = args.work or tempfile.mkdtemp(prefix='codeview-notices-')
    os.makedirs(work, exist_ok=True)
    try:
        if not os.path.isdir(os.path.join(work, 'node_modules', 'tm-grammars')) or \
           not os.path.isdir(os.path.join(work, 'node_modules', 'vscode-oniguruma')):
            npm_install(work, pins)
        text = build(work, pins)
    finally:
        if temp and not args.keep:
            shutil.rmtree(work, ignore_errors=True)
    data = text.encode('utf-8')
    if args.check:
        old = open(OUT, 'rb').read().replace(b'\r\n', b'\n') if os.path.exists(OUT) else b''
        if old != data:
            print('codeview notices: DIFFER from the committed file - run tools/codeview/build_notices.py')
            return 1
        print('codeview notices: equal')
        return 0
    with open(OUT, 'wb') as f:
        f.write(data)
    print(f'written {os.path.relpath(OUT, ROOT)}: {len(data)} bytes')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
