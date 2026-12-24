"""Feature 549: words of the translations a spelling dictionary does not know (words of the English texts are left out).

    python spell549.py <folder> <language>        <folder>/lib = spylls (pip install --target), <folder>/d/<language>.aff + .dic

The dictionaries are the public Hunspell ones of LibreOffice (French: wooorm/dictionaries). Prints word[count] or
word[count|module:section:id]; most of what is left are names, technical words and compounds - read the list, then compare
a correction with the English text: "Om&loog" was "Move Down", not "Move Up". REP of the Hungarian .aff is no regular
expression: spylls wants re.escape there (data/aff.py, RepPattern).
"""
import glob, os, re, sys
from collections import Counter
from pathlib import Path
ROOT = Path(__file__).resolve().parents[3]
FOLDER, LANG = Path(sys.argv[1]), sys.argv[2]
sys.path[:0] = [str(ROOT / 'tools'), str(FOLDER / 'lib')]
sys.stdout.reconfigure(encoding='utf-8')
from translate.slt import load
from spylls.hunspell import Dictionary
TEMPLATES = ROOT / 'build/tandemcommander/translator/templates'


def words(language):
    count, where = Counter(), {}
    for m in sorted(p.stem for p in TEMPLATES.glob('*.slt')):
        for s in load((TEMPLATES if language == 'english' else ROOT / 'translations' / language) / f'{m}.slt').sections:
            for r in s.rows:
                t = re.sub(r'\\[nrt]', ' ', r.text)
                t = re.sub(r'\{[^{}]*\}|\$\([^)]*\)|%[-\d.*]*[a-zA-Z]|https?://\S+|\S+@\S+|\S*[\\/]\S+|\*?\.\w+', ' ', t)
                t = re.sub(r'&(?=\w)', '', t).replace('’', "'")
                for w in re.findall(r"[^\W\d_]+(?:['-][^\W\d_]+)*", t):
                    if len(w) > 2 and not w.isupper() and not re.search(r'[a-z][A-Z]', w):
                        count[w] += 1
                        where.setdefault(w, f'{m}:{s.number}:{r.numbers[0]}')
    return count, where


count, where = words(LANG)
english = set() if LANG == 'english' else {w.lower() for w in words('english')[0]}
known = Dictionary.from_files(str(FOLDER / 'd' / LANG)).lookup
elision = re.compile(r"^(?:[ldnmtscj]|qu|jusqu|lorsqu|puisqu)'", re.I)
n = 0
for w in sorted(count, key=str.lower):
    v = elision.sub('', w) if LANG == 'french' else w
    if w.lower() in english or len(v) < 3 or known(v) or known(v.lower()) or known(v.capitalize()):
        continue
    if '-' in v and all(len(p) < 3 or known(p) or known(p.capitalize()) or p.lower() in english for p in v.split('-')):
        continue
    n += 1
    print(f'{w}[{count[w]}' + (f'|{where[w]}]' if count[w] == 1 else ']'), end=' ')
print(f'\n## {LANG} {n}')
