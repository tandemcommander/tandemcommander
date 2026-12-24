"""Feature 549: every dialog of a translation before (a commit) and now: did the new layout lose anything?

    python dialogs549.py [--base 91f0775c1] [<language> ...]        nothing named = the eight languages that shipped

Reports a control that is gone (LOST), outside its dialog (OUTSIDE), on another line (ROW), over another one (OVERLAP) or
on the other side of a neighbour of its line (ORDER), each only when it was not so before, and access keys repeated in more
dialogs than before (KEYS). The lines of the dialogs in MOVED are not compared. A module the base does not have is compared with the English template.
"""
import re, subprocess, sys
from pathlib import Path
ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / 'tools'))
sys.stdout.reconfigure(encoding='utf-8')
from translate import fit, slt
from translate.config import load_enabled_modules
TEMPLATES = ROOT / 'build/tandemcommander/translator/templates'
#: Dialogs whose English layout got more room in this feature, so their lines moved on purpose (looked at in the pictures).
MOVED = {410, 550, 2600}


def dialogs(data, name):
    return {s.number: s for s in slt.parse(data, name).sections if s.kind == 'DIALOG'}


def crossing(a, b):
    return a[0] < b[0] + b[2] and b[0] < a[0] + a[2] and a[1] < b[1] + b[3] and b[1] < a[1] + a[3]


def repeated(section):
    k = [c.lower() for r in section.rows[1:] for c in re.findall(r'&([^&\s])', r.text.replace('&&', ''))]
    return len(k) - len(set(k))


def compare(language, module, number, old, new, kinds, hit):
    ids = lambda s: [r.numbers[0] for r in s.rows[1:]]
    if ids(old) != ids(new):
        return hit('LOST', number, 'the dialog has other controls')
    known = kinds is not None and len(kinds) == len(new.rows) - 1
    name = lambda i: kinds[i].name if known else 'group'
    rect = lambda s, i: s.rows[i + 1].numbers[1:5]
    high = lambda s, i: [*rect(s, i)[:3], min(rect(s, i)[3], 14) if name(i) == 'combo' else rect(s, i)[3]]
    (w, h), w0 = new.rows[0].numbers[:2], old.rows[0].numbers[0]
    seen = [i for i in range(len(new.rows) - 1) if rect(new, i)[2] and rect(new, i)[3]]
    for n, i in enumerate(seen):
        a, b, text = high(new, i), high(old, i), new.rows[i + 1].text[:40]
        if a[0] >= w and b[0] >= w0:
            continue  # parked outside the window on purpose
        if a[0] + a[2] > max(w, b[0] + b[2]) or a[1] + a[3] > max(h, b[1] + b[3]) or a[0] < min(0, b[0]):
            hit('OUTSIDE', number, new.rows[i + 1].numbers[0], a, b, text)
        if a[1] != b[1] and number not in MOVED:
            hit('ROW', number, new.rows[i + 1].numbers[0], a, b, text)
        for j in seen[n + 1:]:
            if 'group' in (name(i), name(j)):
                continue
            c, d = high(new, j), high(old, j)
            pair = (new.rows[i + 1].numbers[0], new.rows[j + 1].numbers[0], a, c)
            if crossing(a, c) and not crossing(b, d):
                hit('OVERLAP', number, *pair, text)
            if abs(b[1] - d[1]) < 4 and b[0] != d[0] and (b[0] < d[0]) != (a[0] < c[0]):
                hit('ORDER', number, *pair, text)
    if repeated(new) > repeated(old):
        hit('KEYS', number, repeated(old), '->', repeated(new))


def main():
    a = sys.argv[1:]
    base = a.pop(a.index('--base') + 1) if '--base' in a else '91f0775c1'
    langs = [x for x in a if x != '--base'] or 'czech dutch french german hungarian romanian slovak spanish'.split()
    total = {x: dict(dialogs=0, controls=0, LOST=0, OUTSIDE=0, ROW=0, OVERLAP=0, ORDER=0, KEYS=0) for x in langs}
    for m in load_enabled_modules():
        folder = ROOT / ('src/lang' if m.name == 'salamand' else f'src/plugins/{m.name}/lang')
        kinds = fit.load_kinds(folder)
        for x in langs:
            file = f'translations/{x}/{m.name}.slt'
            r = subprocess.run(['git', 'show', f'{base}:{file}'], cwd=ROOT, capture_output=True).stdout
            r = r.replace(b'\r\n', b'\n').replace(b'\n', b'\r\n') or (TEMPLATES / f'{m.name}.slt').read_bytes()
            old, new = dialogs(r, file), dialogs((ROOT / file).read_bytes(), file)

            def hit(what, number, *more):
                total[x][what] += 1
                print(what, x, m.name, number, *more)
            for number, s in new.items():
                total[x]['dialogs'] += 1
                total[x]['controls'] += len(s.rows) - 1
                if number in old:
                    compare(x, m.name, number, old[number], s, kinds.get(number), hit)
    for x, t in total.items():
        print(x, t)
    sys.exit(any(v for t in total.values() for k, v in t.items() if k.isupper()))


if __name__ == '__main__':
    main()
