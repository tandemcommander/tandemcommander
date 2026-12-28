r"""Feature 560 probe: the running program has its shadow stack, and a crash still writes the report.

  python crash560_probe.py --exe <portable tree>\tandemcommander.exe      (hidden desktop)
A copy of the portable tree is started; the mitigation policies of the process and the version of the common controls
are read; then a thread that writes to address 0 ends the program: the report (*.TXT) must appear in the copy's
own folder and the closing message name it.
"""
import argparse, ctypes, os, shutil, sys, time
from ctypes import wintypes
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import plant560_probe as Q  # noqa: E402
P = Q.P
k = ctypes.WinDLL('kernel32', use_last_error=True)
k.OpenProcess.restype = k.CreateRemoteThread.restype = ctypes.c_void_p
k.CreateRemoteThread.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p, ctypes.c_void_p, wintypes.DWORD, ctypes.c_void_p]

def policy(h, number):
    v = wintypes.DWORD(); k.GetProcessMitigationPolicy.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_void_p, ctypes.c_size_t]
    return v.value if k.GetProcessMitigationPolicy(h, number, ctypes.byref(v), 4) else -1

a = argparse.ArgumentParser(); a.add_argument('--exe', required=True); a = a.parse_args()
base = os.path.join(os.environ['TEMP'], 'tc560', 'crash'); shutil.rmtree(base, ignore_errors=True); tc = os.path.join(base, 'TC'); docs = os.path.join(base, 'docs')
shutil.copytree(os.path.dirname(os.path.abspath(a.exe)), tc, ignore=shutil.ignore_patterns('settings')); os.makedirs(docs)
p, _ = P.start(os.path.join(tc, 'tandemcommander.exe'), docs)
h = k.OpenProcess(0x1FFFFF, False, p.pid)
cfg, dep, cet = policy(h, 7), policy(h, 0), policy(h, 15)
P.row('shadow stack on in the running program', cet & 1 == 1, 'user shadow stack 0x%x, CFG 0x%x, DEP 0x%x' % (cet, cfg, dep))
cc = [m for m in Q.modules(p.pid) if m.lower().endswith('\\comctl32.dll')]
P.row('common controls 6 from WinSxS', any('winsxs' in m.lower() and 'common-controls_6595b64144ccf1df_6.' in m.lower() for m in cc), '%s' % cc)
before = {os.path.join(r, f) for r, _, fs in os.walk(base) for f in fs}
code = b'\x31\xc0\x89\x00\xc3'  # xor eax, eax; mov [rax], eax: writes to address 0
k.VirtualAllocEx.restype = ctypes.c_void_p; k.VirtualAllocEx.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t, wintypes.DWORD, wintypes.DWORD]
k.WriteProcessMemory.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_char_p, ctypes.c_size_t, ctypes.c_void_p]
at = k.VirtualAllocEx(h, None, 4096, 0x3000, 0x40); k.WriteProcessMemory(h, at, code, len(code), None)
k.CreateRemoteThread(h, None, 0, at, None, 0, None)
box, new, t0 = '', [], time.time()
while time.time() - t0 < 40 and not (box and new):
    box = next((P.describe(w) for w in P.tops(p.pid) if P.cls(w) == '#32770' and '.TXT' in P.describe(w).upper()), box)
    new = [f for f in ({os.path.join(r, f) for r, _, fs in os.walk(base) for f in fs} - before) if f.upper().endswith('.TXT')]
    time.sleep(0.3)
time.sleep(1); text = open(new[0], 'rb').read().decode('utf-8', 'replace') if new else ''
if new: print('      ', [l.strip() for l in text.splitlines() if 'xception' in l][:3])
P.row('the crash report is written', bool(new) and 'Exception: access violation' in text, '%s, %d bytes, exception named: %s' % ([os.path.relpath(n, base) for n in new], len(text), 'Exception: access violation' in text))
P.row('the closing message names it', bool(box), box.replace(base, '<copy>')[:260])
t0 = time.time()
while P.alive(p) and time.time() - t0 < 15:
    for w in P.tops(p.pid):
        if P.cls(w) == '#32770':
            for ident in (1, 2): P.u32.PostMessageW(w, P.WM_COMMAND, ident, 0)  # the OK button of a box with one button has the id 2
    time.sleep(0.5)
P.row('the program ends after it', not P.alive(p), 'exit %s' % p.poll())
if P.alive(p): p.kill()
time.sleep(1); shutil.rmtree(base, ignore_errors=True)
