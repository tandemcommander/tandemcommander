"""Feature 554: what Windows does with a named stream written while the file itself is held open."""
import ctypes, os, sys, shutil
from ctypes import wintypes as w
k = ctypes.WinDLL('kernel32', use_last_error=True)
k.CreateFileW.restype = w.HANDLE
k.CreateFileW.argtypes = [w.LPCWSTR, w.DWORD, w.DWORD, w.LPVOID, w.DWORD, w.DWORD, w.HANDLE]
k.WriteFile.argtypes = [w.HANDLE, w.LPCVOID, w.DWORD, ctypes.POINTER(w.DWORD), w.LPVOID]
k.CloseHandle.argtypes = [w.HANDLE]
k.GetFileInformationByHandleEx.argtypes = [w.HANDLE, ctypes.c_int, w.LPVOID, w.DWORD]
k.SetFileInformationByHandle.argtypes = [w.HANDLE, ctypes.c_int, w.LPVOID, w.DWORD]
k.GetVolumeInformationByHandleW.argtypes = [w.HANDLE, w.LPWSTR, w.DWORD, w.LPVOID, w.LPVOID, ctypes.POINTER(w.DWORD), w.LPWSTR, w.DWORD]
class Basic(ctypes.Structure):
    _fields_ = [('c', ctypes.c_longlong), ('a', ctypes.c_longlong), ('w', ctypes.c_longlong), ('ch', ctypes.c_longlong), ('attr', w.DWORD)]
BAD = w.HANDLE(-1).value
GW, GR = 0x40000000, 0x80000000
def op(p, acc, share, disp, fl=0x80):
    h = k.CreateFileW(p, acc, share, None, disp, fl, None)
    return (None, ctypes.get_last_error()) if h == BAD else (h, 0)
def write(h, b):
    n = w.DWORD(); return bool(k.WriteFile(h, b, len(b), ctypes.byref(n), None))
def basic(h):
    b = Basic(); ok = k.GetFileInformationByHandleEx(h, 0, ctypes.byref(b), ctypes.sizeof(b)); return ok, b
d = sys.argv[1]
os.makedirs(d, exist_ok=True)
M = b'[ZoneTransfer]\r\nZoneId=3\r\n'
Z = ':Zone.Identifier'
try:
    p = os.path.join(d, 'plain.txt')
    h, e = op(p, GW, 0, 2)
    s, e = op(p + Z, GW, 0, 2); print('1 stream while the file is open, share 0:', 'opened' if s else 'error %d' % e)
    if s: write(s, M); k.CloseHandle(s)
    write(h, b'data'); k.CloseHandle(h); print('  content', open(p, 'rb').read(), 'mark', open(p + Z, 'rb').read() == M)
    p = os.path.join(d, 'ro.txt')
    h, e = op(p, GW, 0, 2, 1)
    s, e = op(p + Z, GW, 0, 2); print('2 the file created READONLY:', 'opened' if s else 'error %d' % e)
    if s: k.CloseHandle(s)
    ok, b = basic(h); print('  attributes by the handle: ok', ok, hex(b.attr))
    n = Basic(attr=0x80); print('  read-only off by the handle:', k.SetFileInformationByHandle(h, 0, ctypes.byref(n), ctypes.sizeof(n)))
    s, e = op(p + Z, GW, 0, 2); print('  stream then:', 'opened' if s else 'error %d' % e)
    if s: write(s, M); k.CloseHandle(s)
    b2 = Basic(b.c, b.a, b.w, b.ch, b.attr); print('  restored:', k.SetFileInformationByHandle(h, 0, ctypes.byref(b2), ctypes.sizeof(b2)))
    write(h, b'x'); k.CloseHandle(h); print('  final attributes', hex(os.stat(p).st_file_attributes), 'mark', open(p + Z, 'rb').read() == M)
    # a finished file: time kept when put back
    p = os.path.join(d, 'old.txt'); open(p, 'wb').write(b'old'); os.utime(p, (1000000000, 1000000000)); os.chmod(p, 0o444)
    h, e = op(p, 0x180, 7, 3, 0x02200000)   # FILE_READ_ATTRIBUTES | FILE_WRITE_ATTRIBUTES, open reparse point
    ok, b = basic(h); n = Basic(attr=0x80); k.SetFileInformationByHandle(h, 0, ctypes.byref(n), ctypes.sizeof(n))
    s, e = op(p + Z, GW, 0, 2); print('3 finished read-only file, stream:', 'opened' if s else 'error %d' % e)
    if s: write(s, M); k.CloseHandle(s)
    print('  time after the stream', os.stat(p).st_mtime); k.SetFileInformationByHandle(h, 0, ctypes.byref(b), ctypes.sizeof(b)); k.CloseHandle(h)
    print('  after putting back', os.stat(p).st_mtime, hex(os.stat(p).st_file_attributes)); os.chmod(p, 0o666)
    # reading through links
    p = os.path.join(d, 'plain.txt'); l = os.path.join(d, 'link.txt')
    try:
        os.symlink(p, l); h, e = op(l + Z, GR, 7, 3); print('4 stream read through a file symbolic link:', 'opened' if h else 'error %d' % e)
        if h: k.CloseHandle(h)
    except OSError as x: print('4 no symbolic link here:', x.winerror)
    os.link(p, os.path.join(d, 'hard.txt')); print('  through a hard link:', open(os.path.join(d, 'hard.txt') + Z, 'rb').read() == M)
    h, e = op(os.path.join(d, 'none.txt') + Z, GR, 7, 3); print('5 no file: error', e)
    open(os.path.join(d, 'nomark.txt'), 'w').close(); h, e = op(os.path.join(d, 'nomark.txt') + Z, GR, 7, 3); print('  no mark: error', e)
    s, e = op(p + Z, GR | GW, 0, 3); h, e = op(p + Z, GR, 7, 3); print('  mark held by another program: error', e); k.CloseHandle(s)
    for r in sys.argv[2:]:
        q = os.path.join(r, 'tc554_' + str(os.getpid()) + '.txt')
        h, e = op(q, GW, 0, 1)
        if not h: print('6', r, 'cannot create:', e); continue
        fl = w.DWORD(); fs = ctypes.create_unicode_buffer(64); ok = k.GetVolumeInformationByHandleW(h, None, 0, None, None, ctypes.byref(fl), fs, 64)
        s, e = op(q + Z, GW, 0, 2); print('6', r, fs.value, 'query', bool(ok), 'named streams flag', bool(fl.value & 0x40000), 'stream', 'opened' if s else 'error %d' % e)
        if s: write(s, M); k.CloseHandle(s)
        k.CloseHandle(h); print('  entries:', [x for x in os.listdir(r) if x.startswith('tc554_')])
        os.remove(q)
        for x in os.listdir(r):
            if x.startswith('tc554_' + str(os.getpid())): os.remove(os.path.join(r, x))
finally:
    shutil.rmtree(d, ignore_errors=True)
