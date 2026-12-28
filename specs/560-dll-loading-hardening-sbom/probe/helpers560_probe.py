r"""Feature 560 probe: the libraries and helper programs of the shipped plug-ins still work.

Usage (hidden desktop - tools\run_on_hidden_desktop.ps1):
  python helpers560_probe.py --exe <portable tree>\tandemcommander.exe --loader <cwdload.exe> --marker <marker.dll> [--where plain,cjk,subst]

Works on a copy of a portable tree in %TEMP%\tc560\help (settings in its own folder, the registry of the user is
not touched). plain: a normal folder; cjk: a folder with letters outside the code page; subst: a drive letter made by
subst (removed again). Rows: 7-Zip lists and unpacks (7za.dll), PictView shows EXIF (exif.dll), fcremote.exe opens File
Comparator, the Google Drive database (utils\sqlite.dll), a program started from the panel finds a library in its folder
of work (cwdload.exe + marker.dll, made from cwdload560.c / marker560.c).
"""
import argparse, os, shutil, sqlite3, subprocess, sys, threading, time
HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.environ.get('TC_REPO') or os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
sys.path[:0] = [os.path.join(REPO, 'specs', '428-portable-build', 'probe'), HERE]
import notrace_probe as P  # noqa: E402
from plant560_probe import modules  # noqa: E402

ROOT = os.path.join(os.environ['TEMP'], 'tc560', 'help')
CM_COPYFILES, CM_ACTIVESELECTALL, CM_VIEW, CM_LCHANGEDRIVE, CMD_IMG_EXIF = 727, 842, 742, 707, 115
VK_RETURN, VK_DOWN, VK_ESCAPE = 13, 40, 27

def wait(f, seconds=20):
    t0 = time.time()
    while time.time() - t0 < seconds:
        r = f()
        if r: return r
        time.sleep(0.2)
    return None

def mod(p, name):
    return [m for m in modules(p.pid) if m.lower().endswith('\\' + name)]

def fixtures(docs):
    from PIL import Image
    for d in ('z', 'img', 'out', 'run', 'txt'): os.makedirs(os.path.join(docs, d))
    src = os.path.join(docs, 'txt', 'inside.txt'); open(src, 'w').write('unpacked by the plug-in 560\n' * 50)
    subprocess.run([r'C:\Program Files\7-Zip\7z.exe', 'a', os.path.join(docs, 'z', 'a.7z'), src], check=True, stdout=subprocess.DEVNULL)
    ex = Image.Exif(); ex[0x010F] = 'Probe560'; ex[0x0110] = 'Model560'; ex[0x0132] = '2026:12:28 10:00:00'
    Image.new('RGB', (64, 48), (200, 30, 30)).save(os.path.join(docs, 'img', 'a.jpg'), exif=ex)
    open(os.path.join(docs, 'txt', 'two.txt'), 'w').write('other\n')

def go(exe, left, right, env=None, started=None):
    p = subprocess.Popen([exe, '-l', left, '-r', right], env=env)
    if started: started(p)
    if not wait(lambda: P.main_win(p.pid) or not P.alive(p) or P.serve(p, 1) and None, 60): return p
    if P.alive(p): P.send(P.main_win(p.pid), 0, 0, 0); time.sleep(2); P.serve(p, 8)
    return p

def others(p):
    return [h for h in P.tops(p.pid) if P.cls(h) not in (P.MAIN_CLASS, 'tooltips_class32')]

def scenario(where, exe, loader, marker):
    base = os.path.join(ROOT, where); shutil.rmtree(base, ignore_errors=True)
    real = os.path.join(base, '\u7a0b\u5e8f \u016f' if where == 'cjk' else 'TC'); drive = None
    shutil.copytree(os.path.dirname(os.path.abspath(exe)), real, ignore=shutil.ignore_patterns('Intermediate', 'saltests', '*.pdb', '*.ilk', '*.lib', '*.exp', 'settings'))
    docs = os.path.join(base, 'docs'); os.makedirs(docs); fixtures(docs)
    tc = real
    if where == 'subst':
        drive = next(c for c in 'QWVUTSR' if not os.path.exists(c + ':\\')) + ':'
        subprocess.run(['subst', drive, real], check=True); tc = drive + '\\'
    try: rows(where, os.path.join(tc, 'tandemcommander.exe'), tc, docs, loader, marker)
    finally:
        if drive: subprocess.run(['subst', drive, '/d'])

def rows(where, exe, tc, docs, loader, marker):
    d = lambda *a: os.path.join(docs, *a)  # noqa: E731
    # Google Drive database, first start of the copy
    prof = d('profile')
    for s in ('AppData\\Local', 'AppData\\Roaming', 'Documents', 'Desktop'): os.makedirs(os.path.join(prof, s))
    db = os.path.join(prof, 'AppData', 'Local', 'Google', 'Drive', 'user_default', 'sync_config.db'); os.makedirs(os.path.dirname(db), exist_ok=True)
    subprocess.run([sys.executable, '-I', os.path.join(REPO, 'specs', '532-update-vendored-libs', 'probe', 'mkdb532.py'), 'good', db, d('out')], check=True)
    c = sqlite3.connect(db); row = c.execute("SELECT * FROM data WHERE entry_key='local_sync_root_path'").fetchone()
    c.execute("DELETE FROM data WHERE entry_key='local_sync_root_path'")  # the searched row last: the library stays loaded long enough to be seen
    c.executemany('INSERT INTO data VALUES (?, ?, ?)', (('k%d' % i, 'value', 'x' * 40) for i in range(1500000)))
    c.execute('INSERT INTO data VALUES (?, ?, ?)', row); c.commit(); c.close()
    seen = []; stop = threading.Event()  # asked once, at the start: look from the first moment on
    def look(p):
        while not stop.is_set() and not seen:
            try: seen.extend(mod(p, 'sqlite.dll'))
            except Exception: time.sleep(0.05)  # the process is not ready to be read yet
    p = go(exe, d('txt'), d('out'), dict(os.environ, USERPROFILE=prof), lambda p: threading.Thread(target=look, args=(p,), daemon=True).start())
    P.u32.PostMessageW(P.main_win(p.pid), P.WM_COMMAND, CM_LCHANGEDRIVE, 0); got = wait(lambda: seen, 10); stop.set()
    for h in wait(lambda: others(p), 5) or []: P.u32.PostMessageW(h, P.WM_KEYDOWN, VK_ESCAPE, 1)
    rt = [m for n in ('vcruntime140.dll', 'vcruntime140_1.dll', 'msvcp140.dll', 'concrt140.dll') for m in mod(p, n)]
    P.row(where + ': the runtime comes from the program folder', len(rt) == 4 and all('\\windows\\' not in m.lower() for m in rt), '%d files' % len(rt))
    time.sleep(1)
    # File Comparator through fcremote.exe, the first start has all plug-ins loaded
    r = subprocess.Popen([os.path.join(tc, 'plugins', 'filecomp', 'fcremote.exe'), 'inside.txt', 'two.txt'], cwd=d('txt'))
    w = wait(lambda: [h for h in others(p) if 'inside.txt' in P.txt(h)], 15)
    try: code = r.wait(10)
    except subprocess.TimeoutExpired: code = 'runs: ' + ' / '.join(P.describe(h) for h in P.tops(r.pid)); r.kill()
    P.row(where + ': fcremote opens File Comparator', bool(w) and code == 0, 'exit %s, %s' % (code, [P.txt(h) for h in w or []]))
    for h in w or []: P.u32.PostMessageW(h, P.WM_CLOSE, 0, 0)
    stopped = P.stop(p)
    P.row(where + ': Google Drive database (sqlite.dll)', bool(got), '%s; close %s' % ([os.path.basename(os.path.dirname(g)) for g in (got or [])[:1]], [s for s in stopped if 'KILLED' in s]))
    # 7-Zip: open the archive, copy the file out
    p = go(exe, d('z'), d('out')); P.key(p.pid, VK_DOWN); P.key(p.pid, VK_RETURN)
    got = wait(lambda: mod(p, '7za.dll'), 15); time.sleep(1); P.key(p.pid, VK_DOWN)
    P.u32.PostMessageW(P.main_win(p.pid), P.WM_COMMAND, CM_ACTIVESELECTALL, 0); time.sleep(1); P.u32.PostMessageW(P.main_win(p.pid), P.WM_COMMAND, CM_COPYFILES, 0); wait(lambda: others(p), 10); said = P.serve(p, 15)
    f = d('out', 'inside.txt'); ok = os.path.exists(f) and open(f).read() == open(d('txt', 'inside.txt')).read()
    P.row(where + ': 7-Zip unpacks (7za.dll)', bool(got) and ok, '%s, %s' % (bool(got), [s[:120] for s in said]))
    if not ok: print('       ', os.listdir(d('out')), P.all_windows(p.pid))
    P.stop(p)
    # PictView: view the picture, show EXIF
    p = go(exe, d('img'), d('out')); P.key(p.pid, VK_DOWN); P.u32.PostMessageW(P.main_win(p.pid), P.WM_COMMAND, CM_VIEW, 0)
    v = wait(lambda: [h for h in others(p) if 'a.jpg' in P.txt(h)], 15); dlg = None
    if v:
        time.sleep(1); P.u32.PostMessageW(v[0], P.WM_COMMAND, CMD_IMG_EXIF, 0)
        dlg = wait(lambda: [h for h in others(p) if P.cls(h) == '#32770'], 10)
    text = P.describe(dlg[0]) if dlg else ''
    P.row(where + ': PictView shows EXIF (exif.dll)', bool(dlg) and bool(mod(p, 'exif.dll')), '%s, %s' % ([P.txt(h) for h in v or []], text[:120]))
    for h in dlg or []: P.u32.PostMessageW(h, P.WM_COMMAND, 2, 0)
    time.sleep(0.5)
    for h in v or []: P.u32.PostMessageW(h, P.WM_CLOSE, 0, 0)
    time.sleep(1.5); P.stop(p, 8)
    # a program started from the panel loads a library from its own folder of work
    run = d('run'); shutil.copy2(loader, os.path.join(run, 'cwdload.exe')); os.makedirs(os.path.join(run, 'x'))
    p = go(exe, run, d('out')); shutil.copy2(marker, os.path.join(run, 'cwdonly560.dll')); time.sleep(1)
    P.key(p.pid, VK_DOWN); P.key(p.pid, VK_DOWN); P.key(p.pid, VK_RETURN)
    res = os.path.join(run, 'cwdload.txt'); wait(lambda: os.path.exists(res), 15); time.sleep(0.5)
    t = open(res).read().strip() if os.path.exists(res) else '(not started)'
    P.row(where + ': a started program finds a library in its folder of work', t == 'loaded', t)
    said = P.stop(p); P.row(where + ': closed', not [s for s in said if 'KILLED' in s] and not P.fatal_in(said), '%s' % p.poll())

if __name__ == '__main__':
    a = argparse.ArgumentParser(); a.add_argument('--exe', required=True); a.add_argument('--loader', required=True)
    a.add_argument('--marker', required=True); a.add_argument('--where', default='plain,cjk,subst'); a = a.parse_args()
    for w in a.where.split(','): scenario(w, a.exe, a.loader, a.marker)
    shutil.rmtree(ROOT, ignore_errors=True)
