"""Feature 549: sends the text batches to agy (reads only) and gathers its corrections.

    python review549.py <language> <folder with bNNN.txt> <glossary file> [--jobs 4] [--strict] [--helper agy|codex]

A batch with an answer file rNNN.txt is not sent again. The corrections (JSON lines) go to corrections.jsonl.
"""
import concurrent.futures as cf, glob, json, os, re, shutil, subprocess, sys, time
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
lang, folder, gloss = sys.argv[1:4]
jobs = int(sys.argv[sys.argv.index('--jobs') + 1]) if '--jobs' in sys.argv else 4
helper = sys.argv[sys.argv.index('--helper') + 1] if '--helper' in sys.argv else 'agy'
NAME = {'chinesesimplified': 'Simplified Chinese', 'russian': 'Russian', 'ukrainian': 'Ukrainian'}[lang]
rel = os.path.relpath(os.path.abspath(folder), ROOT).replace('\\', '/')
pre = 'r' if helper == 'agy' else 'c'
PROMPT = '''You are a native {name} speaker and a professional software localizer. Read the file {rel}/{b} (UTF-8, whole file) and the glossary {gloss}.
The file holds user interface texts of a two-panel file manager for Windows (menus, dialogs, messages, and its plug-ins: FTP, SFTP, archives, registry editor, picture viewer, file compare, Git client, database viewer, disk map, ...). Each entry has an id, the module, the place and the symbol, then EN: the English original and TR: the {name} translation.
Check EVERY entry. Report ONLY entries whose translation is really wrong: wrong meaning, wrong sense of a word for this place (file manager, Git, registry, network), untranslated English that should be translated, a grammar or spelling error, an unnatural word-for-word phrase a user would not understand, a term that contradicts the glossary, an informal address, a lost or added statement. Do not report matters of taste or a mere synonym.
Rules for a corrected text: keep every placeholder (%s, %d, %1, $(Name)), escapes written as backslash letters (\\n, \\t, \\r) and their order; keep the shortcut after \\t untouched; when the English has the access key mark & the corrected text has exactly one & {amp}; keep a text beginning with {{!}} in its plural syntax ({{form|limit|form|...}}); keep the trailing colon, dots and spaces; a button or label should stay short.
Answer with JSON lines only, one object per line, nothing else: {{"id": 12, "new": "corrected text", "why": "short reason in English"}}. In JSON write a backslash as two. If nothing is wrong answer with the single line NONE. Do not write any file, do not run any command except reading.'''
amp = 'written as (&X) with a Latin letter after the text, before the colon or dots' if lang == 'chinesesimplified' else 'before a letter of the {n} word'.format(n=NAME)


def one(b):
    ans = os.path.join(folder, pre + b[1:])
    if os.path.exists(ans):
        return b, 0, 'kept'
    p = PROMPT.format(name=NAME, rel=rel, b=b, gloss=os.path.relpath(os.path.abspath(gloss), ROOT).replace('\\', '/'), amp=amp)
    t = time.time()
    for attempt in range(3):
        if helper == 'codex':  # the batch travels in the prompt: no file reading in its sandbox
            q = p + '\n\nDo not run any command: both files follow.\n\n=== glossary\n' + open(gloss, encoding='utf-8').read() \
                + '\n=== ' + b + '\n' + open(os.path.join(folder, b), encoding='utf-8').read()
        cmd = (['agy', '--mode', 'plan', '--print-timeout', '14m', '-p', p] if helper == 'agy'
               else [shutil.which('codex'), 'exec', '-s', 'read-only', '--ephemeral', '-'])
        try:
            r = subprocess.run(cmd, cwd=ROOT, capture_output=True, timeout=900,
                               **({'stdin': subprocess.DEVNULL} if helper == 'agy' else {'input': q.encode('utf-8')}))
        except subprocess.TimeoutExpired:
            continue
        o = r.stdout.decode('utf-8', 'replace')
        if '{"id"' in o or re.search(r'^\s*NONE\s*$', o, re.M):
            open(ans, 'w', encoding='utf-8', newline='\n').write(o)
            return b, time.time() - t, 'ok'
        err = (o + r.stderr.decode('utf-8', 'replace'))[-300:]
        if 'usage limit' in err:
            return b, time.time() - t, 'LIMIT'
    return b, time.time() - t, 'FAILED ' + (err if 'err' in dir() else 'timeout')


bs = sorted(os.path.basename(p) for p in glob.glob(os.path.join(folder, 'b*.txt')))
if '--only' in sys.argv:
    bs = sys.argv[sys.argv.index('--only') + 1].split(',')
with cf.ThreadPoolExecutor(jobs) as ex:
    for b, s, st in ex.map(one, bs):
        print(b, '%.0f s' % s, st, flush=True)
n = 0
with open(os.path.join(folder, 'corrections%s.jsonl' % ('' if helper == 'agy' else '_codex')), 'w', encoding='utf-8', newline='\n') as f:
    for p in sorted(glob.glob(os.path.join(folder, pre + '[0-9]*.txt'))):
        for ln in open(p, encoding='utf-8'):
            ln = ln.strip().strip('`')
            if ln.startswith('{'):
                try:
                    d = json.loads(ln)
                    int(d['id']), d['new']
                except Exception as e:
                    print('BAD LINE', p, ln[:120])
                    continue
                f.write(json.dumps(d, ensure_ascii=False) + '\n')
                n += 1
print(n, 'corrections')
