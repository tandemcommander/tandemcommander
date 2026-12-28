r"""Feature 560 probe: which planted DLLs does the program load?

Usage (hidden desktop - tools\run_on_hidden_desktop.ps1):
  python plant560_probe.py --exe <portable tree>\tandemcommander.exe --dlls <folder with proxies> --where clean,cwd,app,path

The tree is copied (a portable one: its settings stay in its own folder, the registry of the user is not
touched). The proxies (proxies560.py) forward every function to the real library of System32 and write a line
with their own path into TC560_LOG when they are loaded. 'cwd' puts them into the folder the panels show and
the program starts in, 'app' into the program's folder, 'path' into a folder of PATH.
"""
import argparse, ctypes, os, shutil, subprocess, sys, time
from ctypes import wintypes
HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.environ.get('TC_REPO') or os.path.dirname(os.path.dirname(os.path.dirname(HERE)))
sys.path.insert(0, os.path.join(REPO, 'specs', '428-portable-build', 'probe'))
import notrace_probe as P  # noqa: E402

ROOT = os.path.join(os.environ['TEMP'], 'tc560', 'run')
SYS = os.path.join(os.environ['SystemRoot'], '').lower()

def modules(pid):
    k = ctypes.WinDLL('kernel32', use_last_error=True); ps = ctypes.WinDLL('psapi')
    k.OpenProcess.restype = wintypes.HANDLE
    h = k.OpenProcess(0x410, False, pid); arr = (ctypes.c_void_p * 2048)(); need = wintypes.DWORD()
    ps.EnumProcessModulesEx(wintypes.HANDLE(h), arr, ctypes.sizeof(arr), ctypes.byref(need), 3)
    res = []
    for i in range(need.value // 8):
        b = ctypes.create_unicode_buffer(1024)
        ps.GetModuleFileNameExW(wintypes.HANDLE(h), ctypes.c_void_p(arr[i]), b, 1024); res.append(b.value)
    k.CloseHandle(wintypes.HANDLE(h)); return res

def run(exe, dlls, where, seconds):
    base = os.path.join(ROOT, where); shutil.rmtree(base, ignore_errors=True)
    tc, docs, pdir = (os.path.join(base, d) for d in ('TC', 'docs', 'pathdir'))
    shutil.copytree(os.path.dirname(os.path.abspath(exe)), tc, ignore=shutil.ignore_patterns('Intermediate', 'saltests', '*.pdb', '*.ilk', '*.lib', '*.exp', 'settings'))
    os.makedirs(docs); os.makedirs(pdir); open(os.path.join(docs, 'a.txt'), 'w').write('a\n')
    target = {'cwd': docs, 'app': tc, 'path': pdir}.get(where)
    if target:
        for n in os.listdir(dlls):
            if not os.path.exists(os.path.join(target, n)): shutil.copy2(os.path.join(dlls, n), target)
    log = os.path.join(base, 'loaded.txt'); os.environ['TC560_LOG'] = log
    env = dict(os.environ); env['PATH'] = pdir + ';' + env['PATH']
    p = subprocess.Popen([os.path.join(tc, 'tandemcommander.exe'), '-l', docs, '-r', docs], cwd=docs, env=env)
    t0 = time.time(); dialogs = []
    while time.time() - t0 < seconds and P.alive(p) and P.main_win(p.pid) is None:
        dialogs += P.serve(p, 2)
    started = P.main_win(p.pid) is not None
    if started:
        P.send(P.main_win(p.pid), 0, 0, 0); time.sleep(2); dialogs += P.serve(p, 8)
    mods = modules(p.pid) if P.alive(p) else []
    dialogs += P.stop(p, 20)
    text = open(log, 'rb').read().decode('utf-16-le') if os.path.exists(log) else ''
    got = sorted({l.split(' ', 1)[1].strip() for l in text.splitlines() if l.startswith(str(p.pid) + ' ')}, key=str.lower)
    foreign = sorted({m for m in mods if not m.lower().startswith(SYS) and not m.lower().startswith(tc.lower())})
    P.row('%s: the program starts' % where, started, 'exit %s, dialogs %s' % (p.poll(), dialogs[:4]))
    P.row('%s: planted DLLs loaded' % where, not got, '%d: %s' % (len(got), ', '.join(os.path.basename(g) for g in got)))
    print('       modules %d, outside Windows and the program: %s' % (len(mods), [os.path.basename(f) for f in foreign][:12]))
    spl = [os.path.basename(m) for m in mods if m.lower().endswith('.spl')]
    print('       plug-ins loaded: %d %s' % (len(spl), ' '.join(spl)))
    return mods

if __name__ == '__main__':
    a = argparse.ArgumentParser(); a.add_argument('--exe', required=True); a.add_argument('--dlls', required=True)
    a.add_argument('--where', default='clean,cwd,app,path'); a.add_argument('--seconds', type=int, default=40); a.add_argument('--modules')
    a = a.parse_args()
    for w in a.where.split(','):
        m = run(a.exe, a.dlls, w, a.seconds)
        if a.modules: open(a.modules + '_' + w + '.txt', 'w', encoding='utf-8').write('\n'.join(m))
    shutil.rmtree(ROOT, ignore_errors=True)
