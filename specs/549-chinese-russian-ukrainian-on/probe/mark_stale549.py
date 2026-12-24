"""Feature 549: texts whose English changed while a language was off become gaps (stop-rules 2.13 step 2).

    python mark_stale549.py <changed.json of english_changed549.py> <templates> [--write]

A change that is only the name of the product (the rebrand step already handled it) is left out.
"""
import json, os, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
from translate.match import identity, index_identities, origin_key, section_keys  # noqa: E402
from translate.slt import load  # noqa: E402

changed = json.load(open(sys.argv[1], encoding='utf-8'))


def brand(t):
    for a, b in (('newtcommander', 'tandemcommander'), ('NEWTCOMMANDER', 'TANDEMCOMMANDER'), ('Newt Commander', 'Tandem Commander'), ('newt', 'tandem')):
        t = t.replace(a, b)
    return t


for lang in ('chinesesimplified', 'russian', 'ukrainian'):
    n = 0
    for mod, diff in changed.items():
        real = {k for k, (a, b) in diff.items() if brand(a) != b}
        p = os.path.join(ROOT, 'translations', lang, mod)
        if not real or not os.path.isfile(p + '.origin'):
            continue
        origin = json.load(open(p + '.origin', encoding='utf-8'))
        legacy = index_identities(load(p + '.slt'))
        for s in load(os.path.join(sys.argv[2], mod + '.slt')).sections:
            for key in section_keys(s):
                if origin_key(key) in real and identity(key) in legacy:
                    old = origin_key(legacy[identity(key)][1])
                    if origin.get(old) in ('human', 'machine'):
                        origin[old] = 'english_fallback'
                        n += 1
                        if lang == 'russian':
                            print('  ', mod, old, '|', legacy[identity(key)][0].text[:70], '| now:', diff[origin_key(key)][1][:70])
        if '--write' in sys.argv:
            open(p + '.origin', 'w', encoding='utf-8').write(json.dumps(origin, indent=0, sort_keys=True, ensure_ascii=False))
    print(lang, n, 'marked')
