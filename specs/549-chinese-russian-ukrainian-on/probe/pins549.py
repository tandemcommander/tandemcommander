"""Feature 549: adds pins of a JSON file {module: {language: {key: text}}} to translations/ui-overrides.json.

    python pins549.py <pins.json> ["note for _feature_549" ...]

Keeps the layout of the file (one line per pin). A note goes to every module of the pins file.
"""
import json, os, sys
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
P = os.path.join(ROOT, 'translations', 'ui-overrides.json')
raw = open(P, encoding='utf-8', newline='').read()
d = json.loads(raw)
new = json.load(open(sys.argv[1], encoding='utf-8'))
n = 0
for mod, langs in new.items():
    for lang, pins in langs.items():
        t = d.setdefault(mod, {}).setdefault(lang, {})
        for k, v in pins.items():
            n += t.get(k) != v
            t[k] = v
    notes = d[mod].setdefault('_feature_549', [])
    notes += [x for x in sys.argv[2:] if x not in notes]
indent = 1 if '\n "' in raw else 2 if '\n  "' in raw else 4
out = json.dumps(d, ensure_ascii=False, indent=indent)
if raw.endswith('\n'):
    out += '\n'
if '\r\n' in raw:
    out = out.replace('\n', '\r\n')
open(P, 'w', encoding='utf-8', newline='').write(out)
print(n, 'pins new or changed')
