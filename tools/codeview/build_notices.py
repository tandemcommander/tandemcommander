#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Generate doc/license/codeview_third_party.txt - the licence notices of the Code Viewer (feature 456).

The Code Viewer ships 224 TextMate grammars and the 13 language modules they embed, 12 colour themes
and a WebAssembly regular-expression engine. Their licences (MIT, BSD, ISC, Apache-2.0, MPL-2.0, ...) ask a binary distribution to carry
each asset's copyright notice and licence text. This script writes them into the file both packages
carry (doc/license/*.txt, feature 441):

1. installs the pinned npm packages of tools/codeview/pins.json ("npm" + "notice_npm") into a work
   folder, or reuses one given with --work (the only step that needs the network);
2. reads the shipped assets from src/plugins/codeview/web/licence-manifest.json and the language
   modules in web/shiki/langs/ (the grammars and the modules they embed, less the licence stubs);
   refuses an embedded module whose licence build_web.py would not ship;
3. copies, for every shipped asset, the verbatim licence block of tm-grammars/NOTICE or
   tm-themes/NOTICE; the assets the upstream NOTICE lacks take their text from
   tools/codeview/manual-licence-texts.json;
4. rebuilds web/shiki/engine.js as build_web.py does, with esbuild's metafile, refuses unless the
   result has about the size of the shipped file (within 2 %: only the top-level packages are pinned), and adds the licence file of every npm package the
   bundle contains (Shiki, @shikijs/vscode-textmate, hast-util-to-html, ...); adds the notices of the
   engine (vscode-oniguruma MIT, Oniguruma BSD-2-Clause) after checking that the installed
   vscode-oniguruma onig.wasm is byte-identical to the module inlined in engine.js; records the
   SHA-256 of the module and of engine.js;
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
sys.path.insert(0, HERE)
import build_web as bw  # noqa: E402  (the licences an asset may ship under)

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
    subprocess.run([npm, 'install', '--no-audit', '--no-fund'], cwd=work, check=True)
    try:  # esbuild needs its postinstall to place the platform binary (as in build_web.py)
        subprocess.run([npm, 'approve-scripts', 'esbuild'], cwd=work, check=True)
    except subprocess.CalledProcessError:
        pass


# The entry build_web.py write_engine() bundles into web/shiki/engine.js - keep the two equal
ENGINE_ENTRY = ("export { createHighlighterCore, getLastGrammarState } from '@shikijs/core'\n"
                "export { createOnigurumaEngine } from '@shikijs/engine-oniguruma'\n"
                "export { default as wasmBinary } from 'shiki/wasm'\n")
LICENCE_FILES = ('LICENSE', 'LICENSE.md', 'LICENSE.txt', 'license', 'license.md', 'license.txt',
                 'LICENCE', 'LICENCE.md', 'LICENCE.txt')


def bundled_packages(work):
    """Rebuild engine.js exactly as build_web.py does, with esbuild's metafile, and return the npm
    packages whose code the bundle contains: [(name, version, licence id, licence text)]. Refuses
    when the rebuilt bundle differs in size from the shipped web/shiki/engine.js by more than 2 %."""
    with open(os.path.join(work, 'engine-entry.mjs'), 'w', encoding='utf-8') as f:
        f.write(ENGINE_ENTRY)
    npx = 'npx.cmd' if os.name == 'nt' else 'npx'
    out = os.path.join(work, 'engine-check.js')
    meta = os.path.join(work, 'engine-meta.json')
    subprocess.run([npx, '--no-install', 'esbuild', 'engine-entry.mjs', '--bundle', '--format=esm',
                    '--minify', '--target=es2022', '--outfile=' + out, '--metafile=' + meta],
                   cwd=work, check=True)
    # build_web.py pins the top-level packages only (no lockfile), so a later rebuild may resolve
    # newer transitive versions and differ in minified names: accept a bundle of about the same size
    # (the same package graph), refuse a different one
    norm = lambda b: b.replace(b'\r\n', b'\n')
    rebuilt, shipped = len(norm(open(out, 'rb').read())), len(norm(open(ENGINE, 'rb').read()))
    if abs(rebuilt - shipped) > shipped * 0.02:
        raise SystemExit(f'FATAL: the pinned packages rebuild engine.js with {rebuilt} bytes, the shipped '
                         f'one has {shipped}: regenerate it with build_web.py first')
    names = set()
    for path in json.load(open(meta, encoding='utf-8'))['inputs']:
        parts = path.replace('\\', '/').split('/')
        if 'node_modules' not in parts:
            continue
        i = len(parts) - 1 - parts[::-1].index('node_modules')
        names.add('/'.join(parts[i + 1:i + 3]) if parts[i + 1].startswith('@') else parts[i + 1])
    pkgs = []
    for name in sorted(names):
        d = os.path.join(work, 'node_modules', *name.split('/'))
        pj = json.load(open(os.path.join(d, 'package.json'), encoding='utf-8'))
        texts = [read(os.path.join(d, n)) for n in LICENCE_FILES if os.path.isfile(os.path.join(d, n))]
        if not texts:
            raise SystemExit(f'FATAL: bundled package {name} has no licence file - add its text by hand')
        pkgs.append((name, pj['version'], pj.get('license', '?'), texts[0]))
    return pkgs


def grammar_metadata(work):
    """name -> (licence, source, embeddedIn) of every grammar and injection tm-grammars describes."""
    p = os.path.join(work, '_meta456.mjs')
    with open(p, 'w', encoding='utf-8') as f:
        f.write("import * as tg from 'tm-grammars';\n"
                "const out = [];\n"
                "for (const k of ['grammars', 'injections']) for (const g of (tg[k] || []))\n"
                "  out.push({name: g.name, license: g.license || null, source: g.source || '',\n"
                "            embeddedIn: g.embeddedIn || []});\n"
                "process.stdout.write(JSON.stringify(out));\n")
    out = subprocess.run(['node', p], cwd=work, check=True, capture_output=True).stdout
    return {g['name']: g for g in json.loads(out)}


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
    manual_all = json.load(open(MANUAL, encoding='utf-8'))
    manual = manual_all['texts']
    apache_notices = manual_all.get('apache_notices', {})
    used_notices = set()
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

    bundles = bundled_packages(work)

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
    # the language modules a shipped grammar embeds (build_web.py collect_langs copies its imports:
    # Angular, Vue, ... templates); build_web.py's audit never saw them, so their licence is checked here
    meta = grammar_metadata(work)
    resolved = json.load(open(os.path.join(HERE, 'resolved-licences.json'), encoding='utf-8'))['resolved']
    embedded = sorted(chk.shipped_grammar_modules(ROOT) - {k for k, v in man['shipped'].items()
                                                           if v['kind'] == 'grammar'})
    for name in embedded:
        g = meta.get(name)
        if g is None:
            raise SystemExit(f'FATAL: embedded language module {name} is not described by tm-grammars')
        lic, src = g['license'], g['source']
        if lic in (None, 'NOASSERTION') and resolved.get(name, {}).get('spdx'):
            lic, src = resolved[name]['spdx'], resolved[name].get('url', src)
        if lic not in bw.COMPATIBLE:
            raise SystemExit(f'FATAL: embedded language module {name} has licence {lic!r}, which may not '
                             'ship (build_web.py COMPATIBLE) - exclude it or the grammar that embeds it')
        src = f'{src} (embedded by {", ".join(g["embeddedIn"]) or "?"})'
        fname = name + '.json'
        if fname in gby:
            used.setdefault(('g', gby[fname]), []).append((fname, lic, src))
        elif name in manual:
            manual_used.append((fname, name, {'licence': lic, 'source': src}))
        else:
            missing.append(name)
    if missing:
        raise SystemExit('FATAL: no licence text for shipped asset(s): ' + ', '.join(missing))

    out = []
    w = out.append
    w('Code Viewer - Third Party Software Notices\n')
    w('\n')
    w('The Code Viewer (codeview) plugin of Tandem Commander highlights source code with Shiki and the\n'
      'npm packages bundled with it, its WebAssembly regular-expression engine (vscode-oniguruma,\n'
      'embedding Oniguruma), and the TextMate grammars (with the language modules they embed) and\n'
      'colour themes listed below. Each is distributed under its own licence; the\n'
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
    w(f'{chk.ENGINE_JS_KEY} {chk.file_sha256(ENGINE)}\n')
    w('Bundled packages: ' + ', '.join(f'{n} {v}' for n, v, _, _ in bundles) + '\n')
    n_g = sum(1 for v in man['shipped'].values() if v['kind'] == 'grammar')
    n_t = sum(1 for v in man['shipped'].values() if v['kind'] == 'theme')
    w(f'Assets: {n_g} grammars, {len(embedded)} language modules they embed, {n_t} themes\n')

    def section(title, parts):
        w('\n' + EQ + '\n')
        w(title + '\n')
        w(DASH + '\n')
        w(parts.rstrip('\n') + '\n')

    w('\n\n' + '#' * 80 + '\nThe highlighting engine (web/shiki/engine.js)\n' + '#' * 80 + '\n')
    w('engine.js is one JavaScript file that esbuild bundles from the npm packages below (the list is\n'
      'read from esbuild\'s metafile of a rebuild from the pinned packages; the versions shown are\n'
      'those that rebuild resolved for the packages pulled in by the pinned ones). It inlines\n'
      'onig.wasm of vscode-oniguruma.\n')
    for name, ver, lic, text in bundles:
        section(f'Component: {name} {ver} (bundled into engine.js)\nLicence: {lic}\n'
                f'Source:  https://www.npmjs.com/package/{name}/v/{ver}', text)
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
        for f, _, _ in items:
            n = apache_notices.get(f[:-5])
            if n:
                used_notices.add(f[:-5])
                w(f'\nNOTICE of the upstream project of {f} (Apache License 2.0, section 4(d); from {n["url"]}):\n')
                w(n['text'].replace('\r\n', '\n').rstrip('\n') + '\n')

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
    if set(apache_notices) - used_notices:
        raise SystemExit('FATAL: upstream NOTICE stored for an asset that is not shipped: '
                         + ', '.join(sorted(set(apache_notices) - used_notices)))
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
           not os.path.isdir(os.path.join(work, 'node_modules', 'vscode-oniguruma')) or \
           not os.path.isdir(os.path.join(work, 'node_modules', 'esbuild')):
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
