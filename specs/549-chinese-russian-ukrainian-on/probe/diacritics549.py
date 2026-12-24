"""Feature 549: gives the inherited Romanian texts, written without diacritics, their letters back (codex, read only).

    python diacritics549.py <work folder> [--jobs 6]          makes the batches, asks, corrects the .slt files and pins

An answer is taken only when it is the same text letter by letter once its diacritics are taken away: a meaning, a
placeholder or an access key cannot change. A batch with an answer is not sent again.
"""
import concurrent.futures as cf, json, os, re, shutil, subprocess, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
sys.path[:0] = [os.path.join(ROOT, 'tools'), os.path.dirname(__file__)]
from translate import TRANSLATIONS_DIR
from translate.config import load_enabled_modules
from translate.slt import load
from texts549 import rows, TPL

PINS = os.path.join(ROOT, 'translations', 'ui-overrides.json')

FLAT = str.maketrans('ăâîșțşţĂÂÎȘȚŞŢ', 'aaiststAAISTST')
CEDILLA = str.maketrans('şţŞŢ', 'șțȘȚ')
PROMPT = '''You are a native Romanian speaker. The lines below are user interface texts of a Windows file manager in Romanian, typed without diacritics. Each line is JSON: "id", "en" (the English original, only for the sense) and "ro".
Write every "ro" text again with the correct Romanian diacritics (ă â î ș ț, comma below). Change nothing else at all: no word, no letter case, no punctuation, no spelling, no & mark, no %s, no backslash. A text that needs no diacritics is left out of the answer.
Answer with JSON lines only: {"id": 12, "ro": "text with diacritics"}. In JSON write a backslash as two. Do not run any command.
'''


def ask(work, name):
    ans = os.path.join(work, 'a' + name)
    if os.path.exists(ans):
        return name, 'kept'
    q = PROMPT + '\n' + open(os.path.join(work, name), encoding='utf-8').read()
    for _ in range(2):
        try:
            r = subprocess.run([shutil.which('codex'), 'exec', '-s', 'read-only', '--ephemeral', '-'], cwd=ROOT,
                               capture_output=True, timeout=600, input=q.encode('utf-8'))
        except subprocess.TimeoutExpired:
            continue
        o = r.stdout.decode('utf-8', 'replace')
        if '{"id"' in o:
            open(ans, 'w', encoding='utf-8', newline='\n').write(o)
            return name, 'ok'
        if 'usage limit' in o + r.stderr.decode('utf-8', 'replace'):
            return name, 'LIMIT'
    return name, 'FAILED'


def main():
    work = sys.argv[1]
    jobs = int(sys.argv[sys.argv.index('--jobs') + 1]) if '--jobs' in sys.argv else 6
    os.makedirs(work, exist_ok=True)
    index = os.path.join(work, 'index.json')
    if not os.path.exists(index):
        texts = list(dict.fromkeys((r[4], r[5]) for r in rows('romanian') if r[6] == 'human' and
                                   r[5] == r[5].translate(FLAT) and re.search('[aistAIST]', r[5])))
        json.dump(texts, open(index, 'w', encoding='utf-8'), ensure_ascii=False)
    texts = [tuple(t) for t in json.load(open(index, encoding='utf-8'))]
    names = []
    for b in range(0, len(texts), 100):
        names.append('b%03d.txt' % (b // 100))
        with open(os.path.join(work, names[-1]), 'w', encoding='utf-8', newline='\n') as f:
            for i in range(b, min(b + 100, len(texts))):
                f.write(json.dumps({'id': i, 'en': texts[i][0], 'ro': texts[i][1]}, ensure_ascii=False) + '\n')
    with cf.ThreadPoolExecutor(jobs) as ex:
        for name, state in ex.map(lambda n: ask(work, n), names):
            print(name, state, flush=True)
    new, other = {}, 0
    for name in names:
        p = os.path.join(work, 'a' + name)
        for ln in open(p, encoding='utf-8') if os.path.exists(p) else ():
            try:
                d = json.loads(ln.strip())
                i, t = int(d['id']), d['ro'].translate(CEDILLA)
            except (ValueError, KeyError, TypeError):
                continue
            if t.translate(FLAT) == texts[i][1]:
                new[texts[i]] = t
            else:
                other += 1
    # An inherited text lives only in its .slt (the merge carries it over), so it is corrected there; a pin of
    # ui-overrides.json that says the same text without diacritics is corrected with it. A Romanian text whose
    # letters depend on the English one is taken by the pair only.
    ways = {}
    for (_, old), t in new.items():
        ways.setdefault(old, set()).add(t)

    def corrected(english, old):
        t = new.get((english, old))
        if not t and len(ways.get(old, ())) == 1:
            t = next(iter(ways[old]))
        return t if t and t != old else None

    done = pins = 0
    for m in load_enabled_modules():
        path = TRANSLATIONS_DIR / 'romanian' / f'{m.name}.slt'
        f, tpl = load(path), load(TPL / f'{m.name}.slt')
        n = 0
        for (_, row), (_, en) in zip(f.iter_entries(), tpl.iter_entries(), strict=True):
            t = corrected(en.text, row.text)
            if t:
                row.text, n = t, n + 1
        if n:
            f.write(path)
            done += n
    lines, mine = open(PINS, encoding='utf-8', newline='').read().split('\n'), False
    for i, ln in enumerate(lines):
        if re.match(r'\s*"[a-z_0-9]+": \{\r?$', ln):
            mine = '"romanian"' in ln
        pin = re.match(r'(\s*)("(?:[^"\\]|\\.)*"): ("(?:[^"\\]|\\.)*")(,?\r?)$', ln) if mine else None
        if pin:
            t = corrected(json.loads(pin[2]).lstrip('#'), json.loads(pin[3]))
            if t:
                lines[i] = f'{pin[1]}{pin[2]}: {json.dumps(t, ensure_ascii=False)}{pin[4]}'
                pins += 1
    json.loads('\n'.join(lines))
    open(PINS, 'w', encoding='utf-8', newline='').write('\n'.join(lines))
    print(len(texts), 'texts,', len(new), 'answered,', other, 'answers changed something else (not taken),',
          done, 'rows corrected,', pins, 'pins corrected,',
          sum(len(v) > 1 for v in ways.values()), 'texts written in two ways')


if __name__ == '__main__':
    main()
