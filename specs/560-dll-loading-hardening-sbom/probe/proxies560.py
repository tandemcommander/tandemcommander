r"""Feature 560 probe: builds forwarding proxies of Windows' libraries for plant560_probe.py.

Usage: python proxies560.py <work folder> [name.dll ...]      -> <work folder>\dll\<name>.dll

Every export of a proxy goes to the real library in System32; its start writes a line into the file TC560_LOG
names (marker560.c). Give a work folder below TEMP and remove it when the probe has ended.
"""
import os, struct, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
HERE = os.path.dirname(os.path.abspath(__file__))
SYS32 = os.path.join(os.environ['SystemRoot'], 'System32')
NAMES = ('aclui bcrypt cabinet cldapi comctl32 concrt140 crypt32 cryptbase cryptui cscapi dwmapi gdiplus icu imageres mapi32 mpr mscoree '
         'msimg32 netapi32 normaliz profapi propsys secur32 shcore uiautomationcore userenv uxtheme version windowscodecs winhttp '
         'winspool.drv wintrust wsock32 wtsapi32').split()
VSWHERE = os.path.join(os.environ['ProgramFiles(x86)'], 'Microsoft Visual Studio', 'Installer', 'vswhere.exe')

def header(name):
    data = open(os.path.join(SYS32, name), 'rb').read()
    pe, = struct.unpack_from('<I', data, 60); ns, = struct.unpack_from('<H', data, pe + 6); osz, = struct.unpack_from('<H', data, pe + 20)
    opt = pe + 24; erva, = struct.unpack_from('<I', data, opt + 112)
    secs = [struct.unpack_from('<IIII', data, opt + osz + i * 40 + 8) for i in range(ns)]
    def off(r): return next(rp + r - va for vs, va, rs, rp in secs if va <= r < va + max(vs, rs))
    def text(o): return data[o:data.index(b'\0', o)].decode()
    if not erva: return ''
    e = off(erva); base, nf, nn, af, an, ao = struct.unpack_from('<IIIIII', data, e + 16)
    stem = os.path.join(SYS32, os.path.splitext(name)[0]).replace('\\', '\\\\'); named = set(); out = []
    for i in range(nn):
        o, = struct.unpack_from('<H', data, off(ao) + 2 * i); named.add(o)
        n = text(off(struct.unpack_from('<I', data, off(an) + 4 * i)[0]))
        out.append('#pragma comment(linker,"/export:%s=%s.%s,@%d")\n' % (n, stem, n, o + base))
    for o in range(nf):
        if o not in named and struct.unpack_from('<I', data, off(af) + 4 * o)[0]:
            out.append('#pragma comment(linker,"/export:ord%d=%s.#%d,@%d,NONAME")\n' % (o + base, stem, o + base, o + base))
    return ''.join(out)

def main():
    work = os.path.abspath(sys.argv[1]); names = [n.lower() if '.' in n else n + '.dll' for n in (sys.argv[2:] or NAMES)]
    vs = subprocess.run([VSWHERE, '-latest', '-property', 'installationPath'], capture_output=True, text=True).stdout.strip()
    env = dict(l.split('=', 1) for l in subprocess.run('"%s" >nul && set' % os.path.join(vs, 'VC', 'Auxiliary', 'Build', 'vcvars64.bat'),
                                                       shell=True, capture_output=True, text=True).stdout.splitlines() if '=' in l)
    os.makedirs(os.path.join(work, 'dll'), exist_ok=True)
    def one(n):
        d = os.path.join(work, 'w_' + n); os.makedirs(d, exist_ok=True); fwd = os.path.exists(os.path.join(SYS32, n))
        if fwd: open(os.path.join(d, n + '.h'), 'w').write(header(n))
        a = ['cl', '/nologo', '/O1', '/GS-', '/LD', os.path.join(HERE, 'marker560.c')] + (['/DFWD="%s.h"' % n, '/I' + d] if fwd else []) + [
            '/link', '/OUT:' + os.path.join(work, 'dll', n), '/NODEFAULTLIB', '/ENTRY:DllMain', 'kernel32.lib', 'user32.lib']
        r = subprocess.run(subprocess.list2cmdline(a), cwd=d, env=env, capture_output=True, text=True, shell=True)
        return n, r.returncode, r.stdout[-300:] if r.returncode else ''
    with ThreadPoolExecutor(8) as ex: res = list(ex.map(one, names))
    for r in res:
        if r[1]: print(*r)
    print('built %d of %d' % (sum(not r[1] for r in res), len(res)))

if __name__ == '__main__':
    main()
