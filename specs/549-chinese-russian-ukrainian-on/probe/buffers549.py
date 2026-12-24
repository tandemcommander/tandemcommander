"""Feature 549: fixed buffers that take a text of the program, against the longest text of every language.

    python buffers549.py [--all] [--langs a,b]

For every call that formats or copies a LoadStr*/LangStr* text into a named buffer, finds the buffer's
declaration in the same file (char/WCHAR x[N]) and compares N with the text: bytes of UTF-8 for a char
buffer, UTF-16 units for a WCHAR one; a format argument counts as 0 (the least the call needs). Prints the
rows where the bare text of a language needs more than the buffer, and those over 60 % (--all: every row),
the sums of copies and appends into one buffer (SUM) and with --unknown the calls whose buffer it cannot size.
"""
import collections, os, re, subprocess, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
sys.path.insert(0, os.path.dirname(__file__))
from texts549 import rows
from translate.config import load_enabled_modules, load_languages
sys.stdout.reconfigure(encoding='utf-8', errors='replace')
langs = [l.folder for l in load_languages(include_disabled=True)]
if '--langs' in sys.argv:
    langs = sys.argv[sys.argv.index('--langs') + 1].split(',')
text = collections.defaultdict(dict)   # (module, symbol) -> language -> text
for l in langs:
    for mod, kind, num, sym, en, tr, org, cap, id_ in rows(l):
        if kind == 'STRINGTABLE' and sym:
            text[(mod, sym)][l] = tr
            text[(mod, sym)]['english'] = en
un = lambda s: s.replace('\\r', '\r').replace('\\n', '\n').replace('\\t', '\t').replace('\\\\', '\\')
mods = {m.name for m in load_enabled_modules()}
defs = {}
for h in subprocess.run(['git', 'grep', '-h', '-E', r'^#define +[A-Z_0-9]+ +\(?[0-9]+\)?', '--', 'src'], cwd=ROOT, capture_output=True, text=True, encoding='utf-8', errors='replace').stdout.splitlines():
    m = re.match(r'#define +(\w+) +\(?(\d+)\)?', h)
    if m:
        defs.setdefault(m[1], int(m[2]))
defs['MAX_PATH'] = 260
defs['SAL_FIND_NAME_U8'] = 0  # the name itself takes that part
CALL = re.compile(r'\b(\w*(?:printf|cpy|cat|cpyn|CpyN|LoadString|StringCch\w+|ExpandPlural\w*)\w*)\s*\(\s*([^;]*?(?:LoadStr\w*|LangStr\w*)\s*\([^;]*);', re.S)
unknown = []
chain = collections.defaultdict(list)
out = []
files = subprocess.run(['git', 'grep', '-l', '-E', 'LoadStr|LangStr', '--', 'src/*.cpp', 'src/*.h', 'src/plugins/*.cpp', 'src/plugins/*.h', 'src/common/*.cpp'], cwd=ROOT, capture_output=True, text=True).stdout.split()
for f in files:
    p = f.split('/')
    mod = p[2] if p[1] == 'plugins' else 'salamand'
    if mod not in mods or p[1] in ('translator', 'setup', 'saltests', 'shellext'):
        continue
    s = open(os.path.join(ROOT, f), encoding='utf-8-sig', errors='replace').read()
    s = re.sub(r'//[^\n]*', '', s)  # a call in a comment is no call
    for m in CALL.finditer(s):
        args = m[2]
        buf = re.match(r'(?:\((?:char\s*\*|LPSTR|LPWSTR)\))?\s*(\w+)(\s*\+[^,]*)?', args)
        if not buf:
            continue
        name = buf[1]
        decl = [d for d in re.finditer(r'\b(char|WCHAR|wchar_t|TCHAR)\s+(?:[^;()=]*?[,\s])?' + re.escape(name) + r'\s*\[([^\]]+)\]', s)]
        near = [d for d in decl if d.start() < m.start()]
        d = near[-1] if near else (decl[0] if decl else None)
        ids = set(re.findall(r'\b(IDS_\w+)', args))
        line = s.count('\n', 0, m.start()) + 1
        if not d:
            unknown.append((max([len(un(t).encode('utf-8')) for i in ids for t in text.get((mod, i), {}).values()] or [0]), f, line, args[:110].replace('\n', ' ')))
            continue
        if 'printf' not in m[1]:   # copies and appends to the same buffer, close to each other: their sum
            chain[(f, name, d.start())].append((line, m[1], ids, mod, d[1], d[2].strip()))
        size = d[2].strip()
        try:
            n = eval(re.sub(r'[A-Z_]\w+', lambda x: str(defs[x[0]]), size), {})
        except Exception:
            unknown.append((max([len(un(t).encode('utf-8')) for i in ids for t in text.get((mod, i), {}).values()] or [0]), f, line, d[0] + ' <- ' + args[:90].replace('\n', ' ')))
            continue
        if n == 0:
            continue
        for i in ids:
            for l, t in text.get((mod, i), {}).items():
                t = un(t)
                bare = re.sub(r'%[-0-9.*]*(?:l|ll|I64|h)?[sduxXcSpi]', '', t) if 'printf' in m[1] else t
                need = len(bare.encode('utf-8')) if d[1] in ('char', 'TCHAR') else len(bare.encode('utf-16-le')) // 2
                out.append((need / n, f, s.count('\n', 0, m.start()) + 1, m[1], name, n, i, l, need, bool(buf[2])))
best = {}
for r in out:
    k = r[1:7]
    if k not in best or r[0] > best[k][0]:
        best[k] = r
bad = 0
for r in sorted(best.values(), reverse=True):
    if r[0] <= 0.6 and '--all' not in sys.argv:
        break
    over = r[0] >= 1
    bad += over
    print('%s %3d %% %s:%d %s(%s[%d]%s) %s %s needs %d' % ('OVER' if over else 'near', r[0] * 100, r[1], r[2], r[3], r[4], r[5], ' +' if r[9] else '', r[6], r[7], r[8] + 1))
for (f, name, _), v in chain.items():
    if any('cat' in x[1] for x in v):
        for l in langs:
            total = sum(max([len(un(text[(mod, i)].get(l, '')).encode('utf-8' if ty in ('char', 'TCHAR') else 'utf-16-le')) // (1 if ty in ('char', 'TCHAR') else 2) for i in ids] or [0]) for _, _, ids, mod, ty, _ in v)
            if l in ('russian', 'ukrainian', 'chinesesimplified') or total > 400:
                print('SUM  %s:%d %s[%s] %s all copies and appends together %d' % (f, v[0][0], name, v[0][5], l, total))
if '--unknown' in sys.argv:
    for u in sorted(unknown, reverse=True):
        print('UNKNOWN %d bytes at most, %s:%d %s' % u)
print(len(best), 'calls with a known buffer;', bad, 'over')
# the panel keeps the names (and the descriptions) of the columns Name and Ext one after the other in one buffer (fileswn9.cpp)
for a, b, size in (('IDS_COLUMN_NAME_NAME', 'IDS_COLUMN_NAME_EXT', 30), ('IDS_COLUMN_DESC_NAME', 'IDS_COLUMN_DESC_EXT', 100)):
    for l in langs:
        need = sum(len(text[('salamand', x)][l].encode('utf-8')) + 1 for x in (a, b))
        if need > size:
            print('OVER', a, '+', b, l, need, '>', size)
