"""Feature 462 (FR-019): the Git Client's translations use Git terms, not literal everyday words.

Checks, for each enabled language:
  1. no literal rendering of a Git term that the review removed (the list below, from the
     reviewers' notes in specs/462-git-tab-order-drag/translations/) is left in gitclient.slt;
  2. every 462 pin of translations/ui-overrides.json (gitclient/<language>) is the text of its row
     in gitclient.slt (the merge applied it);
  3. the auto-stash name that gcops.cpp writes in English ("Tandem Commander: before") is quoted in
     English in IDS_E_STASHKEPT.

usage: python terms_check.py [--slt-dir DIR] [--pins-dir DIR]
  --slt-dir: folder with <language>/gitclient.slt (default translations/) - a negative control
             points it at the committed files of HEAD before 462
  --pins-dir: folder with <language>.pins.json of the review (default: the pins of
             translations/ui-overrides.json, gitclient/<language>)
Exit code: number of findings.
"""
import io
import json
import os
import re
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
FORBIDDEN = {
    'czech': [r'háč', r'odevzd', r'vynucené odeslání', r'časovým omezením', r'do fronty'],
    'slovak': [r'háči', r'úschov', r'úkryt', r'časovým obmedzením', r'Odhlásiť'],
    'german': [r'\bZweig', r'\bHaken\b', r'festschreib', r'Arbeitsbereich aufnehmen'],
    'french': [r'crochet', r'référentiel', r'[Rr]épositoire', r'\bbalise', r'Exécuteur', r'avec délai', r'Extracter'],
    'dutch': [r'\bhaak', r'\btak\b', r'\btakken\b'],
    'spanish': [r'gancho', r'selección selectiva', r'plazo de validez'],
    'hungarian': [r'horog', r'Elkötelez', r'átalapoz', r'\bmunkatár', r'Felületes'],
    'romanian': [r'cârlig', r'\bExecutor', r'perioadă de valabilitate', r'extragere'],
}
args = sys.argv[1:]
slt_dir = args[args.index('--slt-dir') + 1] if '--slt-dir' in args else os.path.join(ROOT, 'translations')
pins_dir = args[args.index('--pins-dir') + 1] if '--pins-dir' in args else None

rh = io.open(os.path.join(ROOT, 'src', 'plugins', 'gitclient', 'gitclient.rh2'), encoding='utf-8-sig').read()
sym2id = {m.group(1): int(m.group(2)) for m in re.finditer(r'#define\s+(IDS_\w+)\s+(\d+)', rh)}
findings, checked = [], 0
for lang, pats in FORBIDDEN.items():
    rows = {}
    for line in io.open(os.path.join(slt_dir, lang, 'gitclient.slt'), encoding='utf-8-sig'):
        m = re.match(r'^(\d+),(\d+),"(.*)"\s*$', line.rstrip('\r\n'))
        if m:
            rows[int(m.group(1))] = m.group(3)
    for i, t in rows.items():
        for p in pats:
            if re.search(p, t, re.I):
                findings.append('%s %d: literal term /%s/: %s' % (lang, i, p, t))
    stash = rows.get(sym2id['IDS_E_STASHKEPT'], '')
    if 'Tandem Commander: before' not in stash:
        findings.append('%s IDS_E_STASHKEPT: the auto-stash name is not the English one: %s' % (lang, stash))
    if pins_dir:
        pins = json.loads(io.open(os.path.join(pins_dir, lang + '.pins.json'), encoding='utf-8-sig').read())
    else:
        pins = json.loads(io.open(os.path.join(ROOT, 'translations', 'ui-overrides.json'), encoding='utf-8').read())
        pins = pins.get('gitclient', {}).get(lang, {})
    if True:
        for sym, text in pins.items():
            if sym not in sym2id:
                continue
            checked += 1
            if rows.get(sym2id[sym]) != text:
                findings.append('%s %s: pin not applied: %r != %r' % (lang, sym, rows.get(sym2id[sym]), text))
print('terms_check: %d languages, %d pins compared, %d findings' % (len(FORBIDDEN), checked, len(findings)))
for f in findings:
    print('  ' + f)
sys.exit(len(findings))
