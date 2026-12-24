"""Feature 547: gives the Change Directory dialog (455) of every language module in a COPY of the program's folder
the font size Windows takes at another display scaling (8 points at 144 DPI = 12 points at 96 DPI). All places of a
dialog are in units of that font, so the layout is the one of 150 % (12) or 200 % (16).

usage: python scale547.py <copy of the program's folder> <points>
"""
import ctypes, glob, os, struct, sys

if len(sys.argv) != 3:
    sys.exit(__doc__)
k = ctypes.WinDLL("kernel32", use_last_error=True)
k.LoadLibraryExW.restype = k.FindResourceW.restype = k.LoadResource.restype = k.LockResource.restype = ctypes.c_void_p
k.LoadLibraryExW.argtypes = [ctypes.c_wchar_p, ctypes.c_void_p, ctypes.c_uint]
k.FindResourceW.argtypes = [ctypes.c_void_p] * 3
k.LoadResource.argtypes = k.SizeofResource.argtypes = [ctypes.c_void_p] * 2
k.LockResource.argtypes = k.FreeLibrary.argtypes = [ctypes.c_void_p]
for path in sorted(glob.glob(os.path.join(sys.argv[1], "lang", "*.slg"))):
    m = k.LoadLibraryExW(path, None, 2)  # as a data file
    r = k.FindResourceW(m, 455, 5)
    t = ctypes.string_at(k.LockResource(k.LoadResource(m, r)), k.SizeofResource(m, r))
    k.FreeLibrary(m)
    assert t[:4] == b"\x01\x00\xff\xff", path  # DLGTEMPLATEEX
    p = 26
    for _ in range(3):  # menu, class, title
        if t[p:p + 2] == b"\xff\xff":
            p += 4
        else:
            while t[p:p + 2] != b"\0\0":
                p += 2
            p += 2
    data = open(path, "rb").read()
    assert data.count(t) == 1, path
    at = data.index(t) + p
    print(os.path.basename(path), struct.unpack_from("<H", data, at)[0], "->", sys.argv[2])
    data = data[:at] + struct.pack("<H", int(sys.argv[2])) + data[at + 2:]
    open(path, "wb").write(data)
