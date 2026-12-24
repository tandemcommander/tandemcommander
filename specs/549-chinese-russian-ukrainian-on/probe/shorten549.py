"""Feature 549: asks codex for a shorter wording of the texts layout549.py found too wide or too tall, measures the answer.

    python shorten549.py <layout.json> <language.slg> <folder> <glossary> [--jobs 5] [--size 45]

Writes pins.json ({module: {language: {key: text}}}) with every answer that fits (or is at least shorter than what
stands there and the best so far); what still does not fit is listed. Run again after the merge until nothing is left.
"""
import concurrent.futures as cf, collections, json, os, re, shutil, subprocess, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools')); sys.path.insert(0, os.path.dirname(__file__))
from layout549 import use, draw
from translate.config import load_enabled_modules
from translate.uicontext import load_symbols
from translate.validate import check, normalize_bracket_accel
from translate.style import house_style
sys.stdout.reconfigure(encoding='utf-8', errors='replace')
src, slg, folder, gloss = sys.argv[1:5]
jobs = int(sys.argv[sys.argv.index('--jobs') + 1]) if '--jobs' in sys.argv else 5
size = int(sys.argv[sys.argv.index('--size') + 1]) if '--size' in sys.argv else 45
lang = slg[:-4]
NAME = {'chinesesimplified': 'Simplified Chinese', 'russian': 'Russian', 'ukrainian': 'Ukrainian'}[lang]
os.makedirs(folder, exist_ok=True)
esc = lambda t: t.replace('\\', '\\\\').replace('\r', '\\r').replace('\n', '\\n').replace('\t', '\\t')
rows = [x for x in json.load(open(src, encoding='utf-8'))[slg] if x['kind'] in ('WIDE', 'TALL')]
groups = collections.OrderedDict()
for x in rows:   # the same English text of a module at several places: all of them must fit
    groups.setdefault((x['module'], esc(x['en']), esc(x['text'])), []).append(x)
items = list(groups.items())
sc = 1.0


def fits(text, xs):
    """1.0 = fits everywhere, else the worst ratio of need to room."""
    t = text.replace('\\n', '\n').replace('\\r', '\r').replace('\\t', '\t')
    worst = 0
    for x in xs:
        for dpi in (96, 144, 192):
            bx, by = use('MS Shell Dlg', 8, 400, dpi)
            r = x['rect']
            W = (r[2] * bx * 2 + 4) // 8
            H = (r[3] * by * 2 + 8) // 16
            pad = x['pad'] * dpi // 96
            if x['kind'] == 'TALL':
                mw, mh = draw(t, W - pad, 0x10)
                q = max(mh / (H + by / 4), mw / max(W - pad, 1))
            else:
                q = (draw(t, W, 0x20)[0] + pad) / W
            worst = max(worst, q)
    return worst


for (_, en, tr), xs in items:
    for x in xs:   # what the control spends besides the text: from the measured need
        bx, by = use('MS Shell Dlg', 8, 400, x['dpi'])
        x['pad'] = 0 if x['kind'] == 'TALL' else max(0, round((x['need'] - draw(x['text'], 1, 0x20)[0]) * 96 / x['dpi']))


def budget(tr, xs):
    plain = tr.replace('&', '')
    q = fits(tr, xs)
    if xs[0]['kind'] == 'TALL' and xs[0]['rect'][3] <= 10:
        bx, by = use('MS Shell Dlg', 8, 400, 96)
        q = max(draw(x['text'], 1, 0x20)[0] / (x['rect'][2] * bx / 4) for x in xs)
    return max(3, int(len(plain) / q * 0.97))


PROMPT = '''You are a native {name} speaker and a professional software localizer. The texts below stand in dialogs of a two-panel file manager for Windows and do not fit into their controls. Write for each a SHORTER {name} text of at most "max" characters (the & mark does not count) that says the same as the English one, in natural words a user understands. Drop needless words first, use a shorter synonym, and use a common abbreviation (with a dot) only when nothing else fits. If the text describes a group of controls, keep it readable. Never exceed "max".
Rules: keep every placeholder (%s, %d) and escapes written as backslash letters; if the English has an access key mark &, the text has exactly one & {amp}; keep a trailing colon or dots; follow the glossary; no informal address.
Answer with JSON lines only, one object per line for EVERY entry: {{"id": 12, "new": "text"}}. In JSON write a backslash as two. Do not run any command.

=== glossary
{gloss}
=== entries (id, max, module, EN, now)
'''
amp = 'written as (&X) with a Latin letter after the text, before the colon or dots' if lang == 'chinesesimplified' else 'before a letter of the %s word' % NAME


def ask(part):
    body = '\n'.join(json.dumps({'id': i, 'max': budget(items[i][0][2], items[i][1]), 'module': items[i][0][0], 'EN': items[i][0][1], 'now': items[i][0][2]}, ensure_ascii=False) for i in part)
    p = PROMPT.format(name=NAME, amp=amp, gloss=open(gloss, encoding='utf-8').read()) + body
    for _ in range(2):
        try:
            r = subprocess.run([shutil.which('codex'), 'exec', '-s', 'read-only', '--ephemeral', '-'], cwd=ROOT, input=p.encode(), capture_output=True, timeout=600)
        except subprocess.TimeoutExpired:
            continue
        o = r.stdout.decode('utf-8', 'replace')
        if '{"id"' in o:
            return o
    return ''


parts = [list(range(i, min(i + size, len(items)))) for i in range(0, len(items), size)]
with cf.ThreadPoolExecutor(jobs) as ex:
    out = list(ex.map(ask, parts))
new = {}
for o in out:
    for ln in o.splitlines():
        try:
            d = json.loads(ln.strip().strip('`'))
            new[int(d['id'])] = esc(d['new']) if '\n' in d['new'] or '\t' in d['new'] or '\r' in d['new'] else d['new']
        except Exception:
            pass
syms = {m.name: load_symbols(m) for m in load_enabled_modules()}
have = json.load(open(os.path.join(ROOT, 'translations/ui-overrides.json'), encoding='utf-8'))
pins, ok, left = {}, 0, []
for i, ((mod, en, tr), xs) in enumerate(items):
    t = new.get(i)
    if t:
        t = house_style(lang, t)
        if lang == 'chinesesimplified':
            t = normalize_bracket_accel(en, t)
    v = check(en, t) if t else None
    if not t or not v.ok and any(p.kind != 'trailing-quote' for p in v.problems):
        left.append((mod, en, tr, t, 'refused ' + str(v)))
        continue
    was, now = fits(tr, xs), fits(t, xs)
    if now < was:
        t_ = pins.setdefault(mod, {}).setdefault(lang, {})
        keys = {syms[mod].get(x['id']) for x in xs} & set(have.get(mod, {}).get(lang, {}))
        for k in keys or {'#' + en}:   # a pin by symbol wins over one by text
            t_[k] = t
    if now <= 1:
        ok += 1
    else:
        left.append((mod, en, tr, t, '%.2f' % now))
json.dump(pins, open(os.path.join(folder, 'pins.json'), 'w', encoding='utf-8'), ensure_ascii=False, indent=1)
print(slg, len(items), 'texts,', ok, 'fit,', len(left), 'left')
for x in left:
    print('  ', *x, sep=' | ')
