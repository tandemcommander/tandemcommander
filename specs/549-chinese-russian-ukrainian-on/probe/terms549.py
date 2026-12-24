"""Feature 549: one English text, several translations: is one thing called by one name in the program and its plug-ins?

    python terms549.py <language> [--all]

Compares texts without access key, dots and case. Prints the English texts of at most four words with more than one
translation, most used first; without --all only those that differ in more than the ending of a word.
"""
import collections, difflib, os, re, sys
sys.path.insert(0, os.path.dirname(__file__))
from texts549 import rows
sys.stdout.reconfigure(encoding='utf-8')


def bare(t):
    t = re.sub(r'\(&\w\)', '', t.split('\\t')[0]).replace('&', '')
    return re.sub(r'\s+', ' ', t).strip(' .:…').lower()


def main():
    seen = collections.defaultdict(lambda: collections.defaultdict(list))
    for r in rows(sys.argv[1]):
        en = bare(r[4])
        if en and len(en.split()) <= 4 and '%' not in en:
            seen[en][bare(r[5])].append(r[0])
    n = 0
    for en, ways in sorted(seen.items(), key=lambda x: -sum(map(len, x[1].values()))):
        if len(ways) < 2:
            continue
        a = list(ways)
        if '--all' not in sys.argv and all(difflib.SequenceMatcher(None, a[0], b).ratio() > .75 for b in a[1:]):
            continue
        n += 1
        print(en, '=>', ' | '.join('%s (%s)' % (t, ' '.join('%s:%d' % c for c in collections.Counter(m).most_common(4))) for t, m in ways.items()))
    print('TOTAL:', n, 'texts of', len(seen))


main()
