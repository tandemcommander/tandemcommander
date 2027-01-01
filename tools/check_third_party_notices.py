r"""Feature 456: the packages' third-party notices match what the packages ship.

Both packages (the installer and the portable ZIP) carry LICENSE.txt, doc\third_party.txt and every
doc\license\*.txt (one list: tools\portable\make_portable_zip.py licence_files(), feature 441). This
check, run by build.cmd, fails when:

1. a grammar or colour theme the Code Viewer ships (src\plugins\codeview\web\licence-manifest.json,
   "shipped", and every language module in web\shiki\langs\ - also those a shipped grammar only
   embeds - less the licence stubs) has no "Files:" entry in doc\license\codeview_third_party.txt,
   or an excluded grammar has one;
2. the "Engine-SHA256:" of that file differs from the WebAssembly module inlined in
   src\plugins\codeview\web\shiki\engine.js (the engine whose notices the file holds);
3. doc\third_party.txt names a doc\ or iconsets\ file the packages do not carry;
4. doc\third_party.txt names a source-tree file (src\...) that is a licence text (LICENSE, COPYING,
   NOTICE, licence-manifest): the licence text must be a file the packages carry;
5. the "Engine-JS-SHA256:" of doc\license\codeview_third_party.txt differs from engine.js (the bundle
   changed: its package list may have changed);
6. doc\license\libssh_file_notices.txt differs from what tools\build_vendored_notices.py computes
   from the libssh files the SFTP plugin contains (573); the same for openssl_file_notices.txt (572).

A reference may be wrapped over two lines ("see" at the end of one, the path on the next).

Regenerate the Code Viewer notices with tools\codeview\build_notices.py.

Usage: python tools/check_third_party_notices.py [--root DIR]
Exit: 0 OK, 1 findings (one line each), 2 usage.
"""

import base64
import hashlib
import importlib.util
import json
import os
import re
import sys

ENGINE_KEY = 'Engine-SHA256:'
ENGINE_JS_KEY = 'Engine-JS-SHA256:'
EQ80 = '=' * 80


def file_sha256(path):
    """SHA-256 of a text file with CRLF read as LF (a checkout may convert line ends)."""
    with open(path, 'rb') as f:
        return hashlib.sha256(f.read().replace(b'\r\n', b'\n')).hexdigest()


def engine_sha256(path):
    """SHA-256 of the WebAssembly module inlined (base64) in Shiki's engine.js."""
    with open(path, encoding='utf-8') as f:
        text = f.read()
    runs = re.findall(r'[A-Za-z0-9+/]{100000,}={0,2}', text)
    if not runs:
        raise ValueError('no inlined WebAssembly module in ' + path)
    data = base64.b64decode(max(runs, key=len) + '=' * (-len(max(runs, key=len)) % 4))
    if data[:4] != b'\0asm':
        raise ValueError('the inlined module of ' + path + ' is not WebAssembly')
    return hashlib.sha256(data).hexdigest()


def read_text(path):
    with open(path, encoding='utf-8-sig') as f:
        return f.read().replace('\r\n', '\n')


def notice_files(text):
    """The "Files:" names of the generator's own block headers (the line after a line of exactly
    80 '='); the upstream blocks copied below a header keep their own "Files:" lines, which list
    files that may not be shipped and are not counted."""
    lines = text.split('\n')
    out = []
    for i in range(len(lines) - 1):
        if lines[i] == EQ80 and lines[i + 1].startswith('Files:'):
            out += [x.strip() for x in lines[i + 1][6:].split(',') if x.strip()]
    return out


def package_names(root):
    """The licence files both packages carry, as package paths with backslashes, lower case."""
    spec = importlib.util.spec_from_file_location(
        'make_portable_zip_456', os.path.join(root, 'tools', 'portable', 'make_portable_zip.py'))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    mod.ROOT = root
    names = {n.replace('/', '\\').lower() for n, _ in mod.licence_files()}
    # files of the Release tree the notice names (copied by the build from src\res)
    res = os.path.join(root, 'src', 'res')
    for dp, _, fn in os.walk(os.path.join(res, 'iconsets')):
        for f in fn:
            if f.lower().endswith('.txt'):
                names.add(os.path.relpath(os.path.join(dp, f), res).replace('/', '\\').lower())
    return names


def shipped_grammar_modules(root):
    """The language modules codeview.spl carries: every web/shiki/langs/*.mjs (the shipped grammars
    and the modules they embed - Angular, Vue, ... templates that build_web.py collect_langs pulls in
    as imports), less the licence stubs that stand in for excluded grammars (manifest "stubs")."""
    web = os.path.join(root, 'src', 'plugins', 'codeview', 'web')
    man = json.load(open(os.path.join(web, 'licence-manifest.json'), encoding='utf-8'))
    langs = os.path.join(web, 'shiki', 'langs')
    names = {f[:-4] for f in os.listdir(langs) if f.endswith('.mjs')} if os.path.isdir(langs) else set()
    return names - set(man.get('stubs', []))


REF = re.compile(r'\b((?:doc|iconsets|src)[\\/][^\s,;()]+)', re.I)
LICENCE_NAME = re.compile(r'licen[cs]e|copying|notice', re.I)


def check(root):
    problems = []
    man = json.load(open(os.path.join(root, 'src', 'plugins', 'codeview', 'web', 'licence-manifest.json'),
                         encoding='utf-8'))
    cv_path = os.path.join(root, 'doc', 'license', 'codeview_third_party.txt')
    if not os.path.isfile(cv_path):
        problems.append('doc\\license\\codeview_third_party.txt is missing - run tools\\codeview\\build_notices.py')
        cv = ''
    else:
        cv = read_text(cv_path)
    listed = notice_files(cv)
    seen = {}
    for f in listed:
        seen[f] = seen.get(f, 0) + 1
    want = set()
    for key, v in man['shipped'].items():
        want.add((key.split(':', 1)[1] if v['kind'] == 'theme' else key) + '.json')
    # ... and every module the plugin embeds, also those only imported by a shipped grammar
    want |= {n + '.json' for n in shipped_grammar_modules(root)}
    for f in sorted(want - set(seen)):
        problems.append(f'codeview_third_party.txt: shipped asset {f} has no notice block')
    for f in sorted(f for f, c in seen.items() if c > 1):
        problems.append(f'codeview_third_party.txt: {f} is listed in {seen[f]} blocks')
    for name in sorted(man.get('excluded', {})):
        if name + '.json' in seen:
            problems.append(f'codeview_third_party.txt: excluded asset {name}.json is listed as shipped')
    for f in sorted(set(seen) - want):
        if f[:-5] not in man.get('excluded', {}):
            problems.append(f'codeview_third_party.txt: {f} is not a shipped asset')

    m = re.search(r'^' + re.escape(ENGINE_KEY) + r'\s*([0-9a-f]{64})\s*$', cv, re.M)
    try:
        sha = engine_sha256(os.path.join(root, 'src', 'plugins', 'codeview', 'web', 'shiki', 'engine.js'))
    except (OSError, ValueError) as e:
        problems.append(f'engine: {e}')
        sha = None
    if cv and not m:
        problems.append(f'codeview_third_party.txt: no "{ENGINE_KEY}" line')
    elif m and sha and m.group(1) != sha:
        problems.append(f'codeview_third_party.txt: {ENGINE_KEY} {m.group(1)} but engine.js holds {sha} - '
                        'the engine changed; check its licences and run tools\\codeview\\build_notices.py')
    # the bundle itself: a package added to engine.js needs its notice (build_notices.py lists them)
    mj = re.search(r'^' + re.escape(ENGINE_JS_KEY) + r'\s*([0-9a-f]{64})\s*$', cv, re.M)
    engine_js = os.path.join(root, 'src', 'plugins', 'codeview', 'web', 'shiki', 'engine.js')
    if cv and not mj:
        problems.append(f'codeview_third_party.txt: no "{ENGINE_JS_KEY}" line')
    elif mj and os.path.isfile(engine_js) and mj.group(1) != file_sha256(engine_js):
        problems.append(f'codeview_third_party.txt: {ENGINE_JS_KEY} differs from engine.js - the bundle '
                        'changed; run tools\\codeview\\build_notices.py (it lists the bundled packages)')

    # the per-file notices of libssh and OpenSSL: recomputed from the sources the SFTP plugin compiles
    spec = importlib.util.spec_from_file_location(
        'build_vendored_notices_456', os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                                   'build_vendored_notices.py'))
    bvn = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(bvn)
    for lib, rel, make in bvn.NOTICES:
        vn_path = os.path.join(root, *rel)
        want_vn = make(root).encode('utf-8')
        have_vn = open(vn_path, 'rb').read().replace(b'\r\n', b'\n') if os.path.isfile(vn_path) else None
        if have_vn is None:
            problems.append('doc\\license\\' + rel[-1] + ' is missing - run tools\\build_vendored_notices.py')
        elif have_vn != want_vn:
            problems.append(rel[-1] + ' differs from the notices of the ' + lib + ' files the SFTP '
                            'plugin compiles - run tools\\build_vendored_notices.py')

    tp_path = os.path.join(root, 'doc', 'third_party.txt')
    tp = read_text(tp_path)
    names = package_names(root)
    refs = 0
    # a reference may be wrapped over two lines: scan the text with line breaks as spaces
    # ... and a line may end inside a path, right after a folder's backslash: join those first
    flat = re.sub(r'\\\n[ \t]*', lambda m: '\\', tp).replace('\n', ' ')
    for mm in REF.finditer(flat):
        lineno = tp.count('\n', 0, mm.start()) + 1
        ref = mm.group(1).rstrip('.').replace('/', '\\')
        low = ref.lower()
        if low.startswith('src\\'):
            if LICENCE_NAME.search(low.rstrip('\\').rsplit('\\', 1)[-1]):
                problems.append(f'third_party.txt:{lineno}: {ref} - a licence text must be a file the '
                                'packages carry (doc\\license\\...), not a source-tree path')
            continue
        refs += 1
        if low.endswith('\\'):
            if not any(n.startswith(low) for n in names):
                problems.append(f'third_party.txt:{lineno}: folder {ref} holds no file the packages carry')
        elif low not in names:
            problems.append(f'third_party.txt:{lineno}: {ref} is not a file the packages carry')
    return problems, len(want), refs


def main(argv):
    if any(a in ('-h', '--help', '/?') for a in argv):
        print(__doc__.strip())
        return 0
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    if argv:
        if len(argv) != 2 or argv[0] != '--root':
            print('usage: check_third_party_notices.py [--root DIR]', file=sys.stderr)
            return 2
        root = os.path.abspath(argv[1])
    problems, assets, refs = check(root)
    for p in problems:
        print('third-party notices: ' + p)
    if problems:
        print(f'third-party notices: FAILED - {len(problems)} finding(s)')
        return 1
    print(f'third-party notices: OK ({assets} Code Viewer assets, {refs} file references)')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
