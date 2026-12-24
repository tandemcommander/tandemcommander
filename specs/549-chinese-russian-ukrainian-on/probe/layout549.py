"""Feature 549: every compiled dialog of every language module measured with GDI.

    python layout549.py <folder of a built tree> <language.slg> [...] [--dpi 96,120,...] [--face NAME] [--list] [--json FILE]

For each dialog of each module (tandemcommander + plug-ins) the font of the dialog is made at each display scaling, the
units are computed as Windows does, and each text is compared with its control: one line against the width, a text that
may wrap (a field of several lines without a scroll bar too) against the height it needs (DrawText). OVERLAP: two controls that touch each other here and not in English.
The texts the program writes into a control at run time (tools/translate/runtime_texts.tsv) are measured the same way,
with the strings of the same module; kind RUN:... A finding is counted once per control, with the worst scaling. A control parked outside its window (FTP keeps some that
nobody sees) is left out; a button the program draws with an arrow (CButton) needs 14 pixels more.
"""
import ctypes, glob, json, os, struct, sys
from ctypes import wintypes as w
sys.stdout.reconfigure(encoding='utf-8', errors='replace')
g, u, k = ctypes.WinDLL('gdi32'), ctypes.WinDLL('user32'), ctypes.WinDLL('kernel32', use_last_error=True)
P = ctypes.c_void_p
k.LoadLibraryExW.restype = k.FindResourceW.restype = k.LoadResource.restype = k.LockResource.restype = P
k.LoadLibraryExW.argtypes = [ctypes.c_wchar_p, P, ctypes.c_uint]
k.FindResourceW.argtypes = [P, P, P]
k.LoadResource.argtypes = k.SizeofResource.argtypes = [P, P]
k.LockResource.argtypes = k.FreeLibrary.argtypes = [P]
ENUM = ctypes.WINFUNCTYPE(ctypes.c_int, P, P, P, P)
k.EnumResourceNamesW.argtypes = [P, P, ENUM, P]
g.CreateFontW.restype = g.CreateCompatibleDC.restype = P
g.SelectObject.argtypes = [P, P]; g.SelectObject.restype = P
g.GetTextExtentPoint32W.argtypes = [P, ctypes.c_wchar_p, ctypes.c_int, P]
g.GetTextMetricsW.argtypes = [P, P]
u.LoadStringW.argtypes = [P, ctypes.c_uint, ctypes.c_wchar_p, ctypes.c_int]
u.DrawTextW.argtypes = [P, ctypes.c_wchar_p, ctypes.c_int, P, ctypes.c_uint]
dc = g.CreateCompatibleDC(None)
A = 'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz'
fonts = {}


def use(face, pt, weight, dpi):
    key = (face, pt, weight, dpi)
    if key not in fonts:
        f = g.CreateFontW(-((pt * dpi * 2 + 72) // 144), 0, 0, 0, weight or 400, 0, 0, 0, 1, 0, 0, 0, 0, face)
        g.SelectObject(dc, f)
        s = w.SIZE(); g.GetTextExtentPoint32W(dc, A, 52, ctypes.byref(s))
        tm = (ctypes.c_long * 20)(); g.GetTextMetricsW(dc, tm)
        fonts[key] = (f, (s.cx // 26 + 1) // 2, tm[0])
    f, bx, by = fonts[key]
    g.SelectObject(dc, f)
    return bx, by


def draw(t, width, flags):
    r = w.RECT(0, 0, max(width, 1), 0)
    u.DrawTextW(dc, t, -1, ctypes.byref(r), 0x400 | 0x40 | flags)  # CALCRECT | EXPANDTABS
    return r.right, r.bottom


def dialogs(path):
    m = k.LoadLibraryExW(path, None, 2)
    ids = []
    cb = ENUM(lambda a, b, n, c: ids.append(n or 0) or 1)
    k.EnumResourceNamesW(m, 5, cb, None)
    for i in ids:
        r = k.FindResourceW(m, i, 5)
        t = ctypes.string_at(k.LockResource(k.LoadResource(m, r)), k.SizeofResource(m, r))
        yield i, parse(t)
    k.FreeLibrary(m)


def parse(t):
    def field(p):
        v = struct.unpack_from('<H', t, p)[0]
        if v == 0xFFFF:
            return struct.unpack_from('<H', t, p + 2)[0], p + 4
        q = p
        while t[q:q + 2] != b'\0\0':
            q += 2
        return t[p:q].decode('utf-16-le', 'replace'), q + 2
    ex = t[:4] == b'\x01\x00\xff\xff'
    if ex:
        style, n, x, y, cx, cy = struct.unpack_from('<IHhhhh', t, 12); p = 26
    else:
        style, _, n, x, y, cx, cy = struct.unpack_from('<IIHhhhh', t, 0); p = 18
    _, p = field(p); _, p = field(p); title, p = field(p)
    face, pt, weight = 'MS Shell Dlg', 8, 400
    if style & 0x40:
        pt = struct.unpack_from('<H', t, p)[0]; p += 2
        if ex:
            weight = struct.unpack_from('<H', t, p)[0]; p += 4
        face, p = field(p)
        if style & 0x48 == 0x48 and face.lower() == 'ms shell dlg':  # DS_SHELLFONT: Windows takes Tahoma
            face = 'MS Shell Dlg 2'
    out = []
    for _ in range(n):
        p = (p + 3) & ~3
        if ex:
            _, xs, st, x, y, a, b, id_ = struct.unpack_from('<IIIhhhhI', t, p); p += 24
        else:
            st, xs, x, y, a, b, id_ = struct.unpack_from('<IIhhhhH', t, p); p += 18
        cls, p = field(p); txt, p = field(p)
        e = struct.unpack_from('<H', t, p)[0]; p += 2 + e
        out.append((id_, cls, st, x, y, a, b, txt if isinstance(txt, str) else ''))
    return title, face, pt, weight, cx, cy, out


def arrow_ids(module):
    """The ids of the buttons of a module that the program draws with an arrow behind the text."""
    sys.path.insert(0, os.path.join(REPO, 'tools'))
    from pathlib import Path
    from translate import fit
    src = Path(REPO) / 'src' if module == 'salamand' else Path(REPO) / 'src/plugins' / module
    ids = {'IDOK': 1}
    for h in src.glob('**/*.rh*'):
        ids.update((m[1], int(m[2])) for m in fit._DEFINE.finditer(h.read_text(encoding='utf-8-sig', errors='replace')))
    return {ids[s] for s in fit.arrow_buttons(src) if s in ids}


def written(module, path, dialog, ctl):
    """The controls of a dialog with the texts of the program, one list per alternative: [(ctl, text for text)]"""
    sys.path.insert(0, os.path.join(REPO, 'tools'))
    from pathlib import Path
    from translate import runtime_texts as rt
    lang = Path(REPO) / 'src/lang' if module == 'salamand' else Path(REPO) / 'src/plugins' / module / 'lang'
    if not rt.entries(module):
        return []
    table, ids = rt.for_dialog(module, lang, dialog), rt.symbols(lang)
    if not any(c[0] in table for c in ctl):
        return []
    m = k.LoadLibraryExW(path, None, 2)

    others = {}

    def string(name):
        buf, h, i = ctypes.create_unicode_buffer(4096), m, ids.get(name)
        if ':' in name:  # a string of another module (runtime_texts.py): its language file in the same tree
            other, symbol = name.split(':')
            tree = os.path.dirname(os.path.dirname(path)) if module == 'salamand' else os.path.join(os.path.dirname(path), *['..'] * 3)
            if other not in others:
                others[other] = k.LoadLibraryExW(os.path.join(tree, 'plugins', other, 'lang', os.path.basename(path)), None, 2)
            h, i = others[other], rt.symbols(Path(REPO) / 'src/plugins' / other / 'lang')[symbol]
        if not h or not u.LoadStringW(h, i, buf, 4096):
            raise SystemExit('no string %s for %s' % (name, path))
        return buf.value
    out = []
    for n in range(max(len(v) for v in table.values())):
        row = []
        for c in ctl:
            v = table.get(c[0], [])
            row.append((*c[:7], '') if n >= len(v) else
                       (*c[:2], c[2] | 0x10000000, *c[3:5], 10000 if v[n][1] == 'edge' else c[5], c[6], rt.make(v[n][0], string, c[7])))
        out.append(row)
    for h in [m, *others.values()]:
        k.FreeLibrary(h)
    return out


REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), *['..'] * 3))


def judge(d, dpis, face_over, arrows=(), written_now=False):
    title, face, pt, weight, cx, cy, ctl = d
    bad = {}
    for dpi in dpis:
        bx, by = use(face_over or face, pt, weight, dpi)
        X = lambda v: (v * bx * 2 + 4) // 8
        Y = lambda v: (v * by * 2 + 8) // 16
        sc = dpi / 96
        for n, (id_, cls, st, x, y, a, b, t) in enumerate(ctl):
            if not t.strip() or not st & 0x10000000 or x >= cx:
                continue
            W, H = X(x + a) - X(x), Y(y + b) - Y(y)
            c = cls if isinstance(cls, int) else {'BUTTON': 0x80, 'STATIC': 0x82, 'EDIT': 0x81}.get(cls.upper(), 0)
            if a == 10000:  # the code gives it the room to the right side of the dialog
                W = X(cx - 4) - X(x)
            kind = need = have = None
            if c == 0x82:
                ty = st & 0x1F
                np = 0x800 if st & 0x80 else 0
                if ty in (0, 1, 2) and not st & 0xC000:
                    mw, mh = draw(t, W, 0x10 | np)
                    if mw > W:
                        kind, need, have = 'WIDE', mw, W
                    elif mh > H:
                        kind, need, have = 'TALL', mh, H
                elif ty in (0xB, 0xC) or st & 0xC000:
                    mw, mh = draw(t, W, np)
                    if mw > W:
                        kind, need, have = 'WIDE', mw, W
                    elif mh > H and '\n' in t:
                        kind, need, have = 'TALL', mh, H
            elif c == 0x81 and written_now:
                pad = int(10 * sc) if st & 0x800000 else int(6 * sc)
                if st & 4:  # a field of several lines: with a scroll bar everything can be read
                    mh = draw(t.replace('\r', ''), W - pad, 0x10 | 0x800 | 0x2000)[1]
                    if mh > H and not st & 0x200000:
                        kind, need, have = 'TALL', mh, H
                else:
                    mw = draw(t, W, 0x20 | 0x800)[0]
                    if mw + pad > W:
                        kind, need, have = 'WIDE', mw + pad, W
            elif c == 0x80:
                ty = st & 0xF
                if ty in (0, 1):
                    pad = int((6 + 14 * (id_ in arrows)) * sc)
                elif ty == 7:
                    pad = int(16 * sc)
                elif ty in (2, 3, 4, 5, 6, 9):
                    pad = int(16 * sc) if not st & 0x1000 else int(6 * sc)
                else:
                    continue
                if st & 0x2000 and ty != 7:
                    mw, mh = draw(t, W - pad, 0x10)
                    if mw > W - pad:
                        kind, need, have = 'WIDE', mw + pad, W
                    elif mh > H:
                        kind, need, have = 'TALL', mh, H
                else:
                    mw, _ = draw(t, W, 0x20)
                    if mw + pad > W:
                        kind, need, have = 'WIDE', mw + pad, W
            if kind:
                q = need / max(have, 1)
                if n not in bad or q > bad[n][1]:
                    bad[n] = (kind, q, need, have, dpi, id_, t, (x, y, a, b))
    return bad


def overlaps(d):
    c = d[6]
    out = set()
    for i in range(len(c)):
        for j in range(i + 1, len(c)):
            p, q = c[i], c[j]
            if any((v[1] in (0x80, 'Button') and v[2] & 0xF == 7) or not v[2] & 0x10000000 or v[5] <= 0 or v[6] <= 0 for v in (p, q)):
                continue
            ph, qh = (min(v[6], 14) if v[1] == 0x85 else v[6] for v in (p, q))
            if p[3] < q[3] + q[5] and q[3] < p[3] + p[5] and p[4] < q[4] + qh and q[4] < p[4] + ph:
                out.add((i, j))
    return out


if __name__ == '__main__':
    a = sys.argv[1:]
    opt = lambda n, d: a[a.index(n) + 1] if n in a else d
    dpis = [int(x) for x in opt('--dpi', '96,120,144,168,192,216,240,288,336').split(',')]
    face = opt('--face', None)
    root = a[0]
    langs = [x for x in a[1:] if x.endswith('.slg')]
    res = {}
    mods = [os.path.join(root, 'lang')] + sorted(glob.glob(os.path.join(root, 'plugins', '*', 'lang')))
    for l in langs:
        res[l] = []
        nd = nc = nr = 0
        for m in mods:
            f, en = os.path.join(m, l), os.path.join(m, 'english.slg')
            if not os.path.exists(f):
                print('MISSING', f); continue
            name = 'salamand' if os.path.dirname(m) == root.rstrip('/\\') or m == mods[0] else os.path.basename(os.path.dirname(m))
            base = dict(dialogs(en))
            arrows = arrow_ids(name)
            for i, d in dialogs(f):
                nd += 1; nc += len(d[6])
                eb = judge(base[i], dpis, None, arrows) if i in base else {}
                for n, (kind, q, need, have, dpi, id_, t, r) in judge(d, dpis, face, arrows).items():
                    res[l].append(dict(module=name, dialog=i, id=id_, index=n, kind=kind, ratio=round(q, 3), need=need, have=have, dpi=dpi, text=t, en=base[i][6][n][7], rect=r, english_too=n in eb))
                for alt, en_alt in zip(written(name, f, i, d[6]), written(name, en, i, base[i][6]) if i in base else ()):
                    nr += sum(bool(c[7]) for c in alt)
                    eb = judge((*base[i][:6], en_alt), dpis, None, arrows, True)
                    for n, (kind, q, need, have, dpi, id_, t, r) in judge((*d[:6], alt), dpis, face, arrows, True).items():
                        res[l].append(dict(module=name, dialog=i, id=id_, index=n, kind='RUN:' + kind, ratio=round(q, 3), need=need, have=have, dpi=dpi, text=t, en=en_alt[n][7], rect=r, english_too=n in eb))
                eo = overlaps(base[i])
                for p, q2 in overlaps(d) - eo:
                    res[l].append(dict(module=name, dialog=i, id=d[6][p][0], index=p, kind='OVERLAP', ratio=1, need=0, have=0, dpi=0, text=d[6][p][7] + ' <> ' + d[6][q2][7] + ' #%d' % d[6][q2][0], en=base[i][6][p][7], rect=d[6][p][3:7], english_too=False))
        v = res[l]
        by = {}
        for x in v:
            by[x['kind']] = by.get(x['kind'], 0) + 1
        print('%-22s %d dialogs %d controls, %d texts of the program: %s; over 5 %%: %d; not in English: %d' % (l, nd, nc, nr, by, sum(x['ratio'] > 1.05 for x in v), sum(not x['english_too'] for x in v)))
        if '--list' in a:
            for x in sorted(v, key=lambda x: -x['ratio']):
                print('  %s %.2f %s %d #%d @%d need %d have %d%s | %s' % (x['kind'], x['ratio'], x['module'], x['dialog'], x['id'], x['dpi'], x['need'], x['have'], ' (en too)' if x['english_too'] else '', x['text'][:120].replace('\n', '/')))
    if '--json' in a:
        json.dump(res, open(opt('--json', None), 'w', encoding='utf-8'), ensure_ascii=False, indent=0)
