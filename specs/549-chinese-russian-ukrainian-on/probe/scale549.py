"""Feature 549: gives EVERY dialog of one language in a COPY of the program's folder (program and plug-ins) the font
size Windows takes at another display scaling (8 points at 144 DPI = 12 points at 96 DPI). All places of a dialog are
in units of that font, so the layout is the one of 150 % (12) or 200 % (16). Follows specs/547-*/probe/scale547.py.

usage: python scale549.py <copy of the program's folder> <language.slg> <points>
"""
import ctypes, glob, os, struct, sys

if len(sys.argv) != 4:
    sys.exit(__doc__)
k = ctypes.WinDLL("kernel32", use_last_error=True)
k.LoadLibraryExW.restype = k.FindResourceW.restype = k.LoadResource.restype = k.LockResource.restype = ctypes.c_void_p
k.LoadLibraryExW.argtypes = [ctypes.c_wchar_p, ctypes.c_void_p, ctypes.c_uint]
k.FindResourceW.argtypes = [ctypes.c_void_p] * 3
k.LoadResource.argtypes = k.SizeofResource.argtypes = [ctypes.c_void_p] * 2
k.LockResource.argtypes = k.FreeLibrary.argtypes = [ctypes.c_void_p]
PROC = ctypes.WINFUNCTYPE(ctypes.c_int, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p)
k.EnumResourceNamesW.argtypes = [ctypes.c_void_p, ctypes.c_void_p, PROC, ctypes.c_void_p]
total = 0
for path in sorted(glob.glob(os.path.join(sys.argv[1], "**", "lang", sys.argv[2]), recursive=True)):
    m = k.LoadLibraryExW(path, None, 2)  # as a data file
    ids, found = [], []
    k.EnumResourceNamesW(m, 5, PROC(lambda h, t, n, p: ids.append(n) or 1), None)
    for i in ids:
        r = k.FindResourceW(m, i, 5)
        found.append(ctypes.string_at(k.LockResource(k.LoadResource(m, r)), k.SizeofResource(m, r)))
    k.FreeLibrary(m)
    data = open(path, "rb").read()
    n = 0
    for t in found:
        ex = t[:4] == b"\x01\x00\xff\xff"  # DLGTEMPLATEEX
        style = struct.unpack_from("<I", t, 12 if ex else 0)[0]
        if not style & 0x40:  # DS_SETFONT
            continue
        p = 26 if ex else 18
        for _ in range(3):  # menu, class, title
            if t[p:p + 2] == b"\xff\xff":
                p += 4
            else:
                while t[p:p + 2] != b"\0\0":
                    p += 2
                p += 2
        assert struct.unpack_from("<H", t, p)[0] in (8, 9), path
        new = t[:p] + struct.pack("<H", int(sys.argv[3])) + t[p + 2:]
        assert data.count(t) >= 1, path
        data = data.replace(t, new)
        n += 1
    open(path, "wb").write(data)
    print(os.path.relpath(path, sys.argv[1]), n, "of", len(ids), "dialogs")
    total += n
sys.exit(0 if total else "no dialog changed")
