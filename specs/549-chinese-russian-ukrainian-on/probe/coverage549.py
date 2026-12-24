"""Feature 549: what the texts of a language still lack.

    python coverage549.py [language ...] [--brief]

Rows: a text left in English (english_fallback, or the same as English while the eight languages translate it),
a letter of another script inside a word, placeholders / escapes / plural syntax against English, an access key
that is missing, stands twice or twice in one window more often than in English, a stale pin, a Chinese key
before a Chinese letter, wrong plural forms (Russian / Ukrainian without three forms).
"""
import collections, json, os, re, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools')); sys.path.insert(0, os.path.dirname(__file__))
from texts549 import rows
from translate.validate import check, duplicate_accelerators
sys.stdout.reconfigure(encoding='utf-8', errors='replace')
langs = [a for a in sys.argv[1:] if not a.startswith('-')] or ['chinesesimplified', 'russian', 'ukrainian']
others = ['czech', 'german', 'hungarian', 'slovak', 'spanish', 'french']
same = collections.Counter()
for o in others:
    for r in rows(o):
        same[(r[0], r[1], r[2], r[8], r[4])] += r[5] == r[4]
over = json.load(open(os.path.join(ROOT, 'translations/ui-overrides.json'), encoding='utf-8'))
CYR, LAT = '[Ѐ-ӿ]', '[A-Za-z]'
NAMES = {'Space': '空格|Пробел|Пробіл', 'Enter': '回车|Ввод|Введення', 'Up Arrow': '上箭头|Стрелка вверх|Стрілка вгору', 'Down Arrow': '下箭头|Стрелка вниз|Стрілка вниз',
         'Left Arrow': '左箭头|Стрелка влево|Стрілка вліво', 'Right Arrow': '右箭头|Стрелка вправо|Стрілка вправо', 'Up': 'Вверх|Вгору', 'Down': 'Вниз'}
def KEY(t):  # the shortcut with English key names; a text in the tail that is no key gives ''
    t = t.split('\\t')[-1]
    for k, v in NAMES.items():
        t = re.sub(v, k, t, flags=re.I)
    t = t.replace(' Arrow', '')
    return t if re.fullmatch(r'[A-Za-z0-9+/*\- .,;=]+', t) and ' ' not in t.strip().replace('Num ', '') else ''
total = 0
for l in langs:
    n = collections.Counter()
    show = collections.defaultdict(list)
    def hit(kind, text):
        n[kind] += 1
        show[kind].append(text)
    keys = collections.defaultdict(list)
    used = collections.defaultdict(set)
    for mod, kind, num, sym, en, tr, org, cap, id_ in rows(l):
        where = '%s %s %s %s' % (mod, kind[0], num, sym or id_)
        used[mod].add(sym); used[mod].add('#' + en)
        if org == 'english_fallback':
            hit('fallback', where + ' | ' + en[:90])
        elif tr == en and same[(mod, kind, num, id_, en)] < 3 and re.search('[a-z]{3}', en):
            hit('same as English', where + ' | ' + en[:90])
        v = check(en, tr)
        # a key's name in the language and a closing quote are no findings; another key is
        bad = [str(x) for x in v.problems if 'trailing-quote' not in str(x)
               and not ('shortcut' in str(x) and (KEY(en) == KEY(tr)))]
        if bad:
            hit('check', where + ' | ' + en[:60] + ' => ' + tr[:60] + ' ' + '; '.join(bad)[:140])
        if l != 'chinesesimplified':
            w = [x for x in re.findall(r'\w+', re.sub(r'\\[nrt]|%[a-z]|[{}|&]|\d', lambda m: '' if m[0] == '&' else ' ', tr)) if re.search(CYR, x) and re.search(LAT, x)]
            if w:
                hit('mixed script', where + ' | ' + tr[:80] + ' ' + str(w))
            if '{!}' in tr:
                for b in re.findall(r'\{([^{}!]+)\}', tr):
                    lim = b.split(':', 1)[-1].split('|')[1::2]
                    if '1' in lim and '4' not in lim and not re.search(r'(ах|ях|их|ых|ом|их)', tr):
                        hit('two forms', where + ' | ' + tr[:120])
                        break
        else:
            if re.search('&(?!&)[㐀-鿿]', tr.replace('&&', '')):
                hit('key before Chinese', where + ' | ' + tr[:60])
            if re.search('[你]', tr):
                hit('informal', where + ' | ' + tr[:80])
        if org != 'english_fallback' and kind != 'STRINGTABLE':
            keys[(mod, kind, num)].append((en, tr))
    for (mod, kind, num), v in keys.items():
        a, b = duplicate_accelerators([x[0] for x in v]), duplicate_accelerators([x[1] for x in v])
        if kind == 'DIALOG' and len(b) > len(a):
            hit('repeated key', '%s %s %s: %s' % (mod, kind, num, b))
    for mod, d in over.items():
        if isinstance(d, dict) and mod in used:
            for k in d.get(l, {}):
                if k not in used[mod]:
                    hit('stale pin', mod + ' ' + k[:90])
    print('==', l, dict(n))
    total += sum(n.values())
    if '--brief' not in sys.argv:
        for k, v in show.items():
            for t in v[:60]:
                print('  %s: %s' % (k, t))
print('TOTAL:', total)
