"""Feature 549: a second, independent translation of the texts DeepL does not cover.

    python second549.py make <language> <out.txt> <pins.json> [...]     English texts of the pins, numbered
    python second549.py ask <language> <in.txt> <answers.jsonl>         sends them to codex (reads only)
    python second549.py compare <language> <in.txt> <answers.jsonl>     lists where the answer differs from the pin

The person who chose the texts (Claude) reads the list and takes the better one.
"""
import json, os, re, shutil, subprocess, sys
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
sys.path[:0] = [HERE, os.path.join(ROOT, 'tools')]
sys.stdout.reconfigure(encoding='utf-8')
NAME = {'chinesesimplified': 'Simplified Chinese', 'russian': 'Russian', 'ukrainian': 'Ukrainian'}
RULE = {'chinesesimplified': 'Chinese has one form: write {!}%d text{}.',
        'russian': 'Write three forms by the pattern {!}%d файл{ов|0||1|а|4|ов}: for 0, for 1, for 2-4, for 5 and more; 21 counts as 1, 22 as 2.',
        'ukrainian': 'Write three forms by the pattern {!}%d файл{ів|0||1|и|4|ів}: for 0, for 1, for 2-4, for 5 and more; 21 counts as 1, 22 as 2.'}
PROMPT = '''You are a native {name} speaker and a professional software localizer. Translate the user interface texts below (a two-panel file manager for Windows and its plug-ins: FTP, SFTP, archives, Git client, file compare, picture viewer) from English to {name}. Each line is: number | module symbol | English.
Keep every placeholder (%s, %d, ...) and its order, escapes written as backslash letters (\\n, \\t, \\r), and exactly one access key mark & when the English has one{amp}. Address the user formally or impersonally. Folder and directory are the same thing: use the usual Windows word for a folder. Keep buttons and labels short.
A text beginning with {{!}} is a plural pattern: {{form|limit|form|limit|form}} - a form is used for numbers up to its limit; %d inserts the number. {rule}
Answer with JSON lines only, one per text: {{"id": 12, "new": "translation"}}. In JSON write a backslash as two. Do not run any command.

'''


def entries(path):
    for ln in open(path, encoding='utf-8'):
        n, sym, en = ln.rstrip('\n').split(' | ', 2)
        yield int(n), sym, en


def pinned(lang):
    from texts549 import rows
    return {(r[0] + ' ' + str(r[3]), r[4]): r[5] for r in rows(lang)}


def main(what, lang, *a):
    if what == 'make':
        from texts549 import rows
        want = set()
        for p in a[1:]:
            for mod, langs in json.load(open(p, encoding='utf-8')).items():
                want |= {(mod, k) for k in (langs.get(lang, {}) if isinstance(langs, dict) else {})}
        seen, n = set(), 0
        with open(a[0], 'w', encoding='utf-8', newline='\n') as f:
            for r in rows(lang):
                if ((r[0], r[3]) in want or (r[0], '#' + r[4]) in want) and (r[0], r[4]) not in seen:
                    seen.add((r[0], r[4])); n += 1
                    f.write('%d | %s %s | %s\n' % (n, r[0], r[3], r[4]))
        print(n, 'texts')
    elif what == 'ask':
        q = PROMPT.format(name=NAME[lang], rule=RULE[lang], amp=' written as (&X) after the text' if lang.startswith('ch') else '') + open(a[0], encoding='utf-8').read()
        r = subprocess.run([shutil.which('codex'), 'exec', '-s', 'read-only', '--ephemeral', '-'], cwd=ROOT, capture_output=True, timeout=900, input=q.encode('utf-8'))
        o = [x.strip() for x in r.stdout.decode('utf-8', 'replace').splitlines() if x.strip().startswith('{"id"')]
        open(a[1], 'w', encoding='utf-8', newline='\n').write('\n'.join(o) + '\n')
        print(len(o), 'answers', '' if o else r.stderr.decode('utf-8', 'replace')[-300:])
    else:
        have, got = pinned(lang), {}
        for ln in open(a[1], encoding='utf-8'):
            if ln.strip():
                d = json.loads(ln); got[d['id']] = d['new'].replace('\n', '\\n').replace('\t', '\\t').replace('\r', '\\r')
        same = 0
        for n, sym, en in entries(a[0]):
            mine = have.get((sym, en))
            if got.get(n) == mine:
                same += 1; continue
            print('%d %s\n   EN     %s\n   Claude %s\n   codex  %s' % (n, sym, en, mine, got.get(n)))
        print(same, 'the same')


main(*sys.argv[1:])
