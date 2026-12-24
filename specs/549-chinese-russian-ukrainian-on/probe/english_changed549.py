"""Feature 549: which English texts changed since a commit.

The three languages were filled at 220cb72b8 (feature 038) and were off afterwards, so a text whose English
changed kept its old translation. The resources of the old commit are compiled with rc.exe and compared, entry by
entry, with the templates exported from the build at HEAD.

    python english_changed549.py <old commit> <templates> <work folder> [<out.json>]

Prints per module the entries whose English differs and writes {module: {entry key: [old, new]}}.
"""
import glob, io, json, os, re, struct, subprocess, sys, tarfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
from translate.config import load_enabled_modules  # noqa: E402
from translate.match import origin_key, section_keys  # noqa: E402
from translate.slt import load  # noqa: E402

RC = sorted(glob.glob(r'C:\Program Files (x86)\Windows Kits\10\bin\10.*\x64\rc.exe'))[-1]
KITS = sorted(glob.glob(r'C:\Program Files (x86)\Windows Kits\10\Include\10.*'))[-1]
MFC = glob.glob(r'C:\Program Files*\Microsoft Visual Studio\2022\*\VC\Tools\MSVC\*\include')


def esc(s):
    return s.replace('\\', '\\\\').replace('\r', '\\r').replace('\n', '\\n').replace('\t', '\\t')


def resources(path):
    """(type, name, data) of a .res file"""
    b = open(path, 'rb').read()
    p = 0
    while p + 8 <= len(b):
        size, head = struct.unpack_from('<II', b, p)
        q = p + 8

        def name(q):
            if struct.unpack_from('<H', b, q)[0] == 0xFFFF:
                return struct.unpack_from('<H', b, q + 2)[0], q + 4
            e = q
            while b[e:e + 2] != b'\0\0':
                e += 2
            return b[q:e].decode('utf-16-le'), e + 2
        typ, q = name(q)
        nam, q = name(q)
        yield typ, nam, b[p + head:p + head + size]
        p = (p + head + size + 3) & ~3


def sz(b, p):
    if struct.unpack_from('<H', b, p)[0] == 0xFFFF:
        return struct.unpack_from('<H', b, p + 2)[0], p + 4
    e = p
    while b[e:e + 2] != b'\0\0':
        e += 2
    return b[p:e].decode('utf-16-le'), e + 2


def dialog(b):
    """[(id, text)] - the caption first with id None"""
    ex = struct.unpack_from('<HH', b, 0) == (1, 0xFFFF)
    if ex:
        style, n = struct.unpack_from('<IH', b, 12)
        p = 26
    else:
        style, _, n = struct.unpack_from('<IIH', b, 0)
        p = 18
    _, p = sz(b, p)
    _, p = sz(b, p)
    cap, p = sz(b, p)
    if style & 0x40:
        p += 6 if ex else 2
        _, p = sz(b, p)
    out = [(None, cap if isinstance(cap, str) else '')]
    for _ in range(n):
        p = (p + 3) & ~3
        if ex:
            cid = struct.unpack_from('<I', b, p + 20)[0]
            p += 24
        else:
            cid = struct.unpack_from('<H', b, p + 16)[0]
            p += 18
        _, p = sz(b, p)
        t, p = sz(b, p)
        extra = struct.unpack_from('<H', b, p)[0]
        p += 2 + extra
        out.append((cid & 0xFFFF, t if isinstance(t, str) else ''))
    return out


def menu(b):
    """{command id: text}; popups are left out (their key depends on the neighbours)"""
    out = {}
    ver, off = struct.unpack_from('<HH', b, 0)
    if ver == 0:
        p = 4
        while p + 2 <= len(b):
            fl = struct.unpack_from('<H', b, p)[0]
            p += 2
            cid = None
            if not fl & 0x10:
                cid = struct.unpack_from('<H', b, p)[0]
                p += 2
            t, p = sz(b, p)
            if cid:
                out[cid] = t
        return out
    p = 4 + off
    while p + 14 <= len(b):
        p = (p + 3) & ~3
        _, _, cid, res = struct.unpack_from('<IIIH', b, p)
        t, p = sz(b, p + 14)
        if res & 1:
            p = ((p + 3) & ~3) + 4
        if cid and not res & 1:
            out[cid & 0xFFFF] = t
    return out


def main():
    old, templates, work = sys.argv[1:4]
    src = os.path.join(work, 'src_' + old)
    if not os.path.isdir(src):
        data = subprocess.run(['git', 'archive', old, 'src/lang', 'src/plugins', 'src/versinfo.rh2', 'src/plugins/shared']
                              + sorted({x for x in subprocess.run(['git', 'ls-tree', '--name-only', old, 'src/'], cwd=ROOT, capture_output=True, text=True).stdout.split()
                                        if re.search(r'\.(rh2?|h|rc2)$', x)}), cwd=ROOT, capture_output=True, check=True).stdout
        with tarfile.open(fileobj=io.BytesIO(data)) as t:
            t.extractall(src, filter='data')
    result, total = {}, 0
    for m in load_enabled_modules():
        d = os.path.join(src, 'src', 'lang') if m.name == 'salamand' else os.path.join(src, 'src', 'plugins', m.name, 'lang')
        if not os.path.isdir(d):
            print(f'{m.name}: not in {old}')
            continue
        res = os.path.join(work, f'{m.name}_{old}.res')
        inc = [d, os.path.dirname(d), os.path.join(src, 'src'), os.path.join(src, 'src', 'plugins', 'shared'), KITS + r'\um', KITS + r'\shared', KITS + r'\ucrt'] + MFC
        r = subprocess.run([RC, '/nologo', '/d', '_LANG', '/d', '_WIN64'] + (['/d', '_LANG_SALAMANDER'] if m.name == 'salamand' else ['/d', '_LANG_PLUGIN'])
                           + [x for i in inc for x in ('/i', i)] + ['/fo', res, os.path.join(d, 'lang.rc')], capture_output=True, text=True, cwd=d)
        if r.returncode:
            print(m.name, 'rc failed', (r.stdout + r.stderr)[-300:])
            continue
        dlg, mnu, strs = {}, {}, {}
        for typ, nam, b in resources(res):
            if typ == 5:
                dlg[nam] = dialog(b)
            elif typ == 4:
                mnu[nam] = menu(b)
            elif typ == 6:
                p = 0
                for i in range(16):
                    n = struct.unpack_from('<H', b, p)[0]
                    if n:
                        strs[(nam - 1) * 16 + i] = b[p + 2:p + 2 + 2 * n].decode('utf-16-le')
                    p += 2 + 2 * n
        diff = {}
        for s in load(os.path.join(templates, m.name + '.slt')).sections:
            by = {}
            for cid, t in dlg.get(s.number, []) if s.kind == 'DIALOG' else []:
                by.setdefault(cid, []).append(t)
            for key, row in zip(section_keys(s), s.rows):
                if s.kind == 'DIALOG':
                    was = by.get(row.entry_id)
                    was = was[-1] if was else None   # the merge keeps the last row of a repeated id
                elif s.kind == 'MENU':
                    was = mnu.get(s.number, {}).get(row.entry_id) if row.entry_id else None
                else:
                    was = strs.get(row.entry_id)
                if was is not None and esc(was) != row.text:
                    diff[origin_key(key)] = [esc(was), row.text]
        result[m.name] = diff
        total += len(diff)
        print(f'{m.name}: {len(diff)} changed')
    print('total', total)
    if len(sys.argv) > 4:
        json.dump(result, open(sys.argv[4], 'w', encoding='utf-8'), indent=1, ensure_ascii=False)


main()
