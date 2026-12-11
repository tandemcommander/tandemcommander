"""Feature 462: access-key (&) clashes in the Git Client's menus, per language.

Reads the menus from the source (src/plugins/gitclient/*.cpp): inside each function, the items
added to one menu variable - `item(m, CM_X, IDS_Y)`, `GcMenuAdd(m, ..., GcStr(IDS_Y) / GcFormatStr(IDS_Y`,
`GcMenuAddSub(m, sub, GcStr(IDS_Y))`, the menu bar's `sub(IDS_Y)` - form one menu; the branches of a
switch or an else chain are separate menus (never shown together). Takes the texts from
lang/lang.rc2 (English) and translations/<language>/gitclient.slt, then reports every menu in which
two items share an access key.

usage: python menu_keys.py [--slt-dir DIR] [--out FILE] [--english-only]
                           [--suggest LANG|english --suggest-out FILE.json]
  --slt-dir: a folder with <language>/gitclient.slt files (default: translations/)
  --suggest: moves the access keys of clashing items (the item in fewer menus moves; a letter that
             begins a word first) and writes {SYMBOL: new text} for the moved items
Exit code: the number of clashes (English ones included - every one of them is a defect now).
"""
import io
import json
import os
import re
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
GC = os.path.join(ROOT, 'src', 'plugins', 'gitclient')
LANGS = ['czech', 'slovak', 'german', 'french', 'dutch', 'spanish', 'hungarian', 'romanian']
CALLS = [
    re.compile(r'\bitem\(\s*(\w+)\s*,\s*CM_\w+\s*,\s*(IDS_\w+)\s*\)'),
    re.compile(r'\bGcMenuAdd\(\s*(\w+)\s*,[^;]*?\b(?:GcStr|GcFormatStr)\(\s*(IDS_\w+)'),
    re.compile(r'\bGcMenuAddSub\(\s*(\w+)\s*,[^;]*?\bGcStr\(\s*(IDS_\w+)'),
]
SUBBAR = re.compile(r'\b(?:HMENU\s+)?\w+\s*=\s*sub\(\s*(IDS_\w+)\s*\)')


def read(p):
    return io.open(p, encoding='utf-8-sig').read()


def _strip(text):
    """comments and string / char literals blanked (same length), so braces inside them do not count"""
    out, i, n = [], 0, len(text)
    while i < n:
        c = text[i]
        if text.startswith('//', i):
            j = text.find('\n', i)
            j = n if j < 0 else j
            out.append(' ' * (j - i)); i = j
        elif text.startswith('/*', i):
            j = text.find('*/', i + 2)
            j = n if j < 0 else j + 2
            out.append(re.sub(r'[^\n]', ' ', text[i:j])); i = j
        elif c in '"\'':
            j = i + 1
            while j < n and text[j] != c:
                j += 2 if text[j] == '\\' else 1
            j = min(j + 1, n)
            out.append(c + ' ' * (j - i - 2) + c if j - i >= 2 else text[i:j]); i = j
        else:
            out.append(c); i += 1
    return ''.join(out)


class _Parser:
    """a small statement parser of one function body: every menu item gets the path of the
    branches it lies in ((chain id, branch index) of each if / else / switch around it)"""

    def __init__(self, raw, code, items, fname, fline):
        self.raw, self.code, self.i, self.items = raw, code, 0, items
        self.f, self.fl, self.ids, self.inst = fname, fline, 0, {}

    def ws(self):
        while self.i < len(self.code) and self.code[self.i].isspace():
            self.i += 1

    def word(self):
        self.ws()
        m = re.match(r'[A-Za-z_]\w*', self.code[self.i:])
        return m.group(0) if m else None

    def balanced(self, open_c, close_c):
        # at open_c: skip to after the matching close_c
        depth = 0
        while self.i < len(self.code):
            c = self.code[self.i]
            self.i += 1
            if c == open_c:
                depth += 1
            elif c == close_c:
                depth -= 1
                if depth == 0:
                    return

    def block(self, path):
        # after '{' : statements up to the matching '}'
        while True:
            self.ws()
            if self.i >= len(self.code):
                return
            if self.code[self.i] == '}':
                self.i += 1
                return
            self.statement(path)

    def statement(self, path):
        self.ws()
        if self.i >= len(self.code):
            return
        if self.code[self.i] == '{':
            self.i += 1
            self.block(path)
            return
        w = self.word()
        if w == 'if':
            self.i += 2
            self.ws()
            self.balanced('(', ')')
            self.ids += 1
            cid, br = self.ids, 0
            self.statement(path + [(cid, br)])
            while self.word() == 'else':
                self.i += 4
                br += 1
                if self.word() == 'if':
                    self.i += 2
                    self.ws()
                    self.balanced('(', ')')
                    self.statement(path + [(cid, br)])
                else:
                    self.statement(path + [(cid, br)])
                    break
            return
        if w in ('for', 'while'):
            self.i += len(w)
            self.ws()
            self.balanced('(', ')')
            self.statement(path)
            return
        if w == 'switch':
            self.i += 6
            self.ws()
            self.balanced('(', ')')
            self.ws()
            self.i += 1  # '{'
            self.ids += 1
            cid, br, fresh = self.ids, 0, True
            while True:
                self.ws()
                if self.i >= len(self.code) or self.code[self.i] == '}':
                    self.i += 1
                    return
                w2 = self.word()
                if w2 in ('case', 'default'):
                    j = self.code.find(':', self.i)
                    while self.code.startswith('::', j):
                        j = self.code.find(':', j + 2)
                    self.i = j + 1
                    if not fresh:
                        br += 1
                        fresh = True
                    continue
                fresh = False
                self.statement(path + [(cid, br)])
        # an ordinary statement: to ';' outside parentheses and braces
        a = self.i
        depth = 0
        while self.i < len(self.code):
            c = self.code[self.i]
            if c in '([{':
                depth += 1
            elif c in ')]}':
                if depth == 0:
                    break
                depth -= 1
            elif c == ';' and depth == 0:
                self.i += 1
                break
            self.i += 1
        if self.i == a:
            self.i += 1
            return
        stmt = self.raw[a:self.i]
        m = re.search(r'\b(?:HMENU\s+)?(\w+)\s*=\s*CreatePopupMenu\(', stmt)
        if m:
            self.inst[m.group(1)] = self.inst.get(m.group(1), 0) + 1
        for rx in CALLS:
            for m in rx.finditer(stmt):
                var = m.group(1)
                self.items.append(((self.f, self.fl, '%s/%d' % (var, self.inst.get(var, 0))), m.group(2), tuple(path)))
        for m in SUBBAR.finditer(stmt):
            self.items.append(((self.f, self.fl, '<menu bar>'), m.group(1), tuple(path)))
        # dialogs (CGcForm): controls of one form instance; a page is a branch of its own, the
        # buttons are on every page
        m = re.search(r'\bCGcForm\s+(\w+)\s*[;({]', stmt)
        if m:
            self.inst['form:' + m.group(1)] = self.inst.get('form:' + m.group(1), 0) + 1
            self.page = getattr(self, 'page', {})
            self.page[m.group(1)] = 0
        for m in re.finditer(r'\b(\w+)\.(AddPage|Add\w+|Buttons|LeftButtons)\b', stmt):
            var, what = m.group(1), m.group(2)
            if 'form:' + var not in self.inst:
                continue
            self.page = getattr(self, 'page', {})
            if what == 'AddPage':
                self.page[var] = self.page.get(var, 0) + 1
                continue
            inst = '%s/%d' % (var, self.inst['form:' + var])
            pg = () if what in ('AddButton', 'Buttons', 'LeftButtons') else ((('page', self.f, self.fl, inst), self.page.get(var, 0)),)
            tail = stmt[m.end():]
            if what.startswith('Add'):
                tail = tail[:tail.find(';')] if ';' in tail else tail
            for sm in re.finditer(r'\b(IDS_\w+)', tail):
                self.items.append(((self.f, self.fl, 'dialog ' + inst), sm.group(1), tuple(path) + pg))
                if what.startswith('Add') and what != 'AddButton':
                    break  # the label only (the other ids are values, cues, items)


def load_menus(gc=GC):
    """{(file, function line, variable/instance): [(symbol, branch path)]}"""
    items = []
    for f in sorted(os.listdir(gc)):
        if not f.endswith('.cpp'):
            continue
        raw = read(os.path.join(gc, f))
        code = _strip(raw)
        starts = [m.start() for m in re.finditer(r'^\{', code, re.M)]
        for a in starts:
            p = _Parser(raw, code, items, f, raw.count('\n', 0, a) + 1)
            p.i = a + 1
            p.block([])
    menus = {}
    for mk, sym, path in items:
        lst = menus.setdefault(mk, [])
        if (sym, path) not in lst:
            lst.append((sym, path))
    return {k: v for k, v in menus.items() if len(set(s for s, _ in v)) >= 2}


def together(p, q):
    """two items can be in the menu at the same time: the same branch of every chain both are in"""
    dp = dict(p)
    return all(dp.get(c, b) == b for c, b in q)


def load_texts(lang, slt_dir, gc=GC):
    rh = read(os.path.join(gc, 'gitclient.rh2'))
    sym2id = {m.group(1): int(m.group(2)) for m in re.finditer(r'#define\s+(IDS_\w+)\s+(\d+)', rh)}
    en = {}
    for m in re.finditer(r'^\s*(IDS_\w+)\s*,\s*"((?:[^"]|"")*)"', read(os.path.join(gc, 'lang', 'lang.rc2')), re.M):
        en[m.group(1)] = m.group(2)
    if lang == 'english':
        return en
    rows = {}
    for line in io.open(os.path.join(slt_dir, lang, 'gitclient.slt'), encoding='utf-8-sig'):
        m = re.match(r'^(\d+),(\d+),"(.*)"\s*$', line.rstrip('\r\n'))
        if m:
            rows[int(m.group(1))] = m.group(3)
    return {s: rows.get(i, en.get(s, '')) for s, i in sym2id.items()}


def key(s):
    s = s.split('\\t')[0].replace('&&', '')
    m = re.search(r'&(.)', s)
    return m.group(1).lower() if m else None


def clashes(menus, texts):
    res = []
    for mk, entries in sorted(menus.items()):
        for x in range(len(entries)):
            for y in range(x + 1, len(entries)):
                (a, pa), (b, pb) = entries[x], entries[y]
                k = key(texts.get(a, ''))
                if a != b and k is not None and k == key(texts.get(b, '')) and together(pa, pb):
                    res.append((mk, k, a, b))
    return res


def move_key(text, used):
    """the text with its & on another letter not in `used`, or None; the order of preference: an
    ASCII letter beginning a word, any ASCII letter, a letter beginning a word, any letter"""
    head, sep, tail = text.partition('\\t')
    plain = head.replace('&&', '\x00').replace('&', '').replace('\x00', '&&')
    skip = set()
    for m in re.finditer(r'%(?:\d+|[-+ #0]*\d*(?:\.\d+)?[a-zA-Z])|&&', plain):
        skip.update(range(m.start(), m.end()))
    cand = [i for i, c in enumerate(plain) if c.isalnum() and i not in skip]
    start = lambda i: i == 0 or not plain[i - 1].isalnum()
    asc = lambda i: plain[i].isascii()
    order = [i for i in cand if asc(i) and start(i)] + [i for i in cand if asc(i) and not start(i)]
    order += [i for i in cand if not asc(i) and start(i)] + [i for i in cand if not asc(i) and not start(i)]
    for i in order:
        if plain[i].lower() not in used:
            return plain[:i] + '&' + plain[i:] + sep + tail
    return None


def _used(menus, texts, sym):
    used = set()
    for v in menus.values():
        for e, pe in v:
            if e == sym:
                used.update(key(texts.get(s, '')) for s, ps in v if s != sym and together(pe, ps))
    return used


def suggest(menus, texts):
    texts = dict(texts)
    moved, stuck = {}, set()
    count = lambda s: sum(1 for v in menus.values() if s in [e for e, _ in v])
    natural = lambda s: texts.get(s, '').startswith('&')  # the key on the first letter: keep it
    for _ in range(200):
        cl = [c for c in clashes(menus, texts) if (c[2], c[3]) not in stuck]
        if not cl:
            break
        mk, k, a, b = cl[0]
        order = sorted([a, b], key=lambda s: (natural(s), s in moved, count(s), [a, b].index(s) == 0))
        for mover in order:
            new = move_key(texts[mover], _used(menus, texts, mover))
            if new is not None:
                texts[mover] = new
                moved[mover] = new
                break
        else:
            if not _free_by_moving_another(menus, texts, moved, order):
                stuck.add((a, b))
    return moved, clashes(menus, texts)


def _letters(text):
    head = text.split('\\t')[0].replace('&&', '').replace('&', '')
    head = re.sub(r'%(?:\d+|[-+ #0]*\d*(?:\.\d+)?[a-zA-Z])', '', head)
    out = []
    for c in head:
        if c.isalnum() and c.lower() not in out:
            out.append(c.lower())
    return out


def _free_by_moving_another(menus, texts, moved, movers):
    """the mover takes letter L of its text; every item now holding L next to it moves elsewhere"""
    for mover in movers:
        for letter in sorted(_letters(texts[mover]), key=lambda c: not c.isascii()):
            trial = dict(texts)
            blockers = set()
            for v in menus.values():
                for e, pe in v:
                    if e == mover:
                        blockers.update(s for s, ps in v if s != mover and together(pe, ps) and key(trial.get(s, '')) == letter)
            if not blockers or any(trial.get(bk, '').startswith('&') for bk in blockers):
                continue
            ok = True
            # the mover first takes the letter, then each blocker looks for a new one
            head, sep, tail = trial[mover].partition('\\t')
            plain = head.replace('&&', '\x00').replace('&', '').replace('\x00', '&&')
            i = next(i for i, c in enumerate(plain) if c.lower() == letter)
            trial[mover] = plain[:i] + '&' + plain[i:] + sep + tail
            for bk in blockers:
                nb = move_key(trial[bk], _used(menus, trial, bk) | {letter})
                if nb is None:
                    ok = False
                    break
                trial[bk] = nb
            if ok and len(clashes(menus, trial)) < len(clashes(menus, texts)):
                for sym in [mover] + sorted(blockers):
                    texts[sym] = trial[sym]
                    moved[sym] = trial[sym]
                return True
    return False


def main(argv):
    slt_dir = argv[argv.index('--slt-dir') + 1] if '--slt-dir' in argv else os.path.join(ROOT, 'translations')
    out = argv[argv.index('--out') + 1] if '--out' in argv else None
    menus = load_menus()
    if '--suggest' in argv:
        lang = argv[argv.index('--suggest') + 1]
        moved, left = suggest(menus, load_texts(lang, slt_dir))
        so = argv[argv.index('--suggest-out') + 1]
        io.open(so, 'w', encoding='utf-8', newline='\n').write(json.dumps(moved, ensure_ascii=False, indent=2) + '\n')
        print('%s: %d items moved, %d clashes left' % (lang, len(moved), len(left)))
        for mk, k, a, b in left:
            print('  left %s:%d %s "%s" %s / %s' % (mk[0], mk[1], mk[2], k, a, b))
        return len(left)
    langs = ['english'] + ([] if '--english-only' in argv else LANGS)
    lines, total = [], 0
    for lang in langs:
        for mk, k, a, b in clashes(menus, load_texts(lang, slt_dir)):
            total += 1
            lines.append('%-9s %s:%d %s: "%s" - %s / %s' % (lang, mk[0], mk[1], mk[2], k, a, b))
    head = 'menu_keys: %d menus (%d items) read from the source; %s: %d clashes' % (
        len(menus), sum(len(v) for v in menus.values()), '+'.join(langs) if len(langs) < 3 else 'english + 8 languages', total)
    text = '\n'.join([head] + lines) + '\n'
    if out:
        io.open(out, 'w', encoding='utf-8', newline='\n').write(text)
    print(text if not out else head)
    return total


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
