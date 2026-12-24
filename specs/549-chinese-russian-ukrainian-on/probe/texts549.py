"""Feature 549: the texts of one language for a reader, and corrections back to pins.

    python texts549.py dump <language> <out folder> [--origin machine|human|all] [--size 220]
    python texts549.py pins <language> <corrections.jsonl> <pins.json> [--apply]

``dump`` writes numbered batches (id, module, place, English, translation; a text that stands at several
places of a module once) and index.json. ``pins`` reads lines {"id": n, "new": "..."} and makes the pins
of them - "#<English>" when the whole module may have the new text, else the symbol - after the same
check the merge does (placeholders, escapes, access key, shortcut, plural syntax).
"""
import json, os, re, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
from pathlib import Path
from translate import TRANSLATIONS_DIR
from translate.config import load_enabled_modules
from translate.match import section_keys, origin_key, is_translatable
from translate.slt import load
from translate.uicontext import load_symbols
from translate.validate import check, split_accel, split_shortcut, normalize_bracket_accel

TPL = Path(ROOT) / 'build/tandemcommander/translator/templates'


def rows(language, only=None):
    """(module, kind, number, symbol, english, text, origin, caption) of every translatable row."""
    for m in load_enabled_modules():
        if only and m.name not in only:
            continue
        tf = TPL / f'{m.name}.slt'
        lf = TRANSLATIONS_DIR / language / f'{m.name}.slt'
        t, l = load(tf), load(lf)
        org = json.loads((TRANSLATIONS_DIR / language / f'{m.name}.origin').read_text(encoding='utf-8'))
        sym = load_symbols(m)
        for ts, ls in zip(t.sections, l.sections):
            assert ts.key == ls.key and len(ts.rows) == len(ls.rows), (m.name, ts.key)
            cap = ts.rows[0].text if ts.kind == 'DIALOG' and ts.rows else ''
            for key, a, b in zip(section_keys(ts), ts.rows, ls.rows):
                if not is_translatable(a.text):
                    continue
                s = sym.get(a.entry_id) if a.entry_id else None
                yield m.name, ts.kind, ts.number, s, a.text, b.text, org.get(origin_key(key), '?'), cap, a.entry_id


def dump(language, out, origin, size):
    os.makedirs(out, exist_ok=True)
    groups = {}
    for r in rows(language):
        if origin != 'all' and r[6] not in origin.split(','):
            continue
        g = groups.setdefault((r[0], r[4], r[5]), {'places': [], 'cap': r[7], 'kind': r[1]})
        g['places'].append([r[1], r[2], r[3]])
    index, lines, n = {}, [], 0
    for (mod, en, tr), g in groups.items():
        n += 1
        index[n] = {'module': mod, 'en': en, 'tr': tr, 'places': g['places']}
        syms = [p[2] for p in g['places'] if p[2]][:1]
        place = {'DIALOG': 'dialog "%s"' % g['cap'], 'MENU': 'menu', 'STRINGTABLE': 'text'}[g['kind']]
        lines.append('%d\t%s\t%s\t%s\n  EN: %s\n  TR: %s' % (n, mod, place, syms[0] if syms else '', en, tr))
    json.dump(index, open(os.path.join(out, 'index.json'), 'w', encoding='utf-8'), ensure_ascii=False)
    k = 0
    # a batch ends at a size of characters, never inside an entry
    cur, length = [], 0
    for ln in lines + [None]:
        if ln is None or length + len(ln) > size * 100:
            k += 1
            open(os.path.join(out, 'b%03d.txt' % k), 'w', encoding='utf-8', newline='\n').write('\n'.join(cur) + '\n')
            cur, length = [], 0
        if ln is not None:
            cur.append(ln)
            length += len(ln)
    print(language, n, 'texts', k, 'batches')


def pins(language, corr, target, apply_):
    index = json.load(open(os.path.join(os.path.dirname(corr), 'index.json'), encoding='utf-8'))
    zh = language == 'chinesesimplified'
    cur = {}
    for r in rows(language):
        cur.setdefault((r[0], r[4]), set()).add(r[5])
    out = json.load(open(target, encoding='utf-8')) if os.path.exists(target) else {}
    bad = 0
    have = json.load(open(os.path.join(ROOT, 'translations/ui-overrides.json'), encoding='utf-8'))
    for ln in open(corr, encoding='utf-8'):
        ln = ln.strip()
        if not ln.startswith('{'):
            continue
        d = json.loads(ln)
        e = index[str(d['id'])]
        new = d['new'].replace('\r', '\\r').replace('\n', '\\n').replace('\t', '\\t')
        if new == e['tr']:
            continue
        if (e['module'], e['en']) not in cur:   # the English text changed since the review
            print('GONE', d['id'], e['en'][:90], '->', new)
            continue
        if zh:
            new = normalize_bracket_accel(e['en'], new)
        v = check(e['en'], new)
        tail = e['en'].split('\\t')[-1]
        soft = {'trailing-quote'} | (set() if re.match(r'(Ctrl|Alt|Shift|F\d|Num|Space|Enter|Del|Ins|Back|Esc|.$)', tail) else {'shortcut'})
        if not v.ok and not ({p.kind for p in v.problems} <= soft and e['en'].count('\\t') == new.count('\\t')):
            print('REFUSED', d['id'], e['en'][:70], '->', new[:70], v)
            bad += 1
            continue
        t = out.setdefault(e['module'], {}).setdefault(language, {})
        old = have.get(e['module'], {}).get(language, {})
        syms = {p[2] for p in e['places'] if p[2]}
        if len(cur[(e['module'], e['en'])]) > 1 and all(p[2] for p in e['places']) and e['places'][0][0] == 'STRINGTABLE':
            keys = syms   # the English text has several translations here on purpose
        else:
            keys = (syms & set(old)) | {'#' + e['en']}
        for k in keys:    # a pin by symbol wins over one by text
            t[k] = new
    json.dump(out, open(target, 'w', encoding='utf-8', newline='\n'), ensure_ascii=False, indent=1)
    print(sum(len(p) for m in out.values() for p in m.values()), 'pins in', target, bad, 'refused')


if __name__ == '__main__':
    a = sys.argv
    if a[1] == 'dump':
        o = a[a.index('--origin') + 1] if '--origin' in a else 'all'
        s = int(a[a.index('--size') + 1]) if '--size' in a else 220
        dump(a[2], a[3], o, s)
    else:
        pins(a[2], a[3], a[4], '--apply' in a)
