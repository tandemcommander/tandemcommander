#!/usr/bin/env python3
"""Feature 527: rewrites the string table of language modules (.slg) of a COPIED program tree so that
their texts hold letters outside the code page 1250: every 'e' becomes U+0436 (Cyrillic zh) and every
'o' becomes U+4E2D (a Chinese character). Format specifiers and the plural syntax use neither letter.

Usage: patch_slg.py <module.slg> [<module.slg> ...]      (each file is changed in place)
"""
import ctypes
import struct
import sys
from ctypes import wintypes as w

k = ctypes.WinDLL("kernel32", use_last_error=True)
RT_STRING = 6
ENUMN = ctypes.WINFUNCTYPE(w.BOOL, w.HMODULE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p)
ENUML = ctypes.WINFUNCTYPE(w.BOOL, w.HMODULE, ctypes.c_void_p, ctypes.c_void_p, w.WORD, ctypes.c_void_p)
k.LoadLibraryExW.restype = w.HMODULE
k.LoadLibraryExW.argtypes = [w.LPCWSTR, w.HANDLE, w.DWORD]
k.FreeLibrary.argtypes = [w.HMODULE]
k.EnumResourceNamesW.argtypes = [w.HMODULE, ctypes.c_void_p, ENUMN, ctypes.c_void_p]
k.EnumResourceLanguagesW.argtypes = [w.HMODULE, ctypes.c_void_p, ctypes.c_void_p, ENUML, ctypes.c_void_p]
k.FindResourceExW.restype = w.HANDLE
k.FindResourceExW.argtypes = [w.HMODULE, ctypes.c_void_p, ctypes.c_void_p, w.WORD]
k.LoadResource.restype = w.HANDLE
k.LoadResource.argtypes = [w.HMODULE, w.HANDLE]
k.LockResource.restype = ctypes.c_void_p
k.LockResource.argtypes = [w.HANDLE]
k.SizeofResource.argtypes = [w.HMODULE, w.HANDLE]
k.BeginUpdateResourceW.restype = w.HANDLE
k.BeginUpdateResourceW.argtypes = [w.LPCWSTR, w.BOOL]
k.UpdateResourceW.argtypes = [w.HANDLE, ctypes.c_void_p, ctypes.c_void_p, w.WORD, ctypes.c_char_p, w.DWORD]
k.EndUpdateResourceW.argtypes = [w.HANDLE, w.BOOL]


def change(text):
    return text.replace("e", "\u0436").replace("o", "\u4e2d")


def patch(path):
    mod = k.LoadLibraryExW(path, None, 2)  # LOAD_LIBRARY_AS_DATAFILE
    if not mod:
        raise ctypes.WinError(ctypes.get_last_error())
    blocks = []

    def on_lang(m, t, n, lang, p):
        r = k.FindResourceExW(m, t, n, lang)
        data = ctypes.string_at(k.LockResource(k.LoadResource(m, r)), k.SizeofResource(m, r))
        blocks.append((n, lang, data))
        return True

    cb_lang = ENUML(on_lang)

    def on_name(m, t, n, p):
        k.EnumResourceLanguagesW(m, t, n, cb_lang, None)
        return True

    cb_name = ENUMN(on_name)
    k.EnumResourceNamesW(mod, RT_STRING, cb_name, None)
    k.FreeLibrary(mod)
    upd = k.BeginUpdateResourceW(path, False)
    if not upd:
        raise ctypes.WinError(ctypes.get_last_error())
    count = 0
    for name, lang, data in blocks:
        out = b""
        pos = 0
        for _ in range(16):
            n = struct.unpack_from("<H", data, pos)[0]
            text = data[pos + 2:pos + 2 + 2 * n].decode("utf-16-le", "surrogatepass")
            pos += 2 + 2 * n
            new = change(text)
            count += new != text
            raw = new.encode("utf-16-le", "surrogatepass")
            out += struct.pack("<H", len(raw) // 2) + raw
        if not k.UpdateResourceW(upd, RT_STRING, name, lang, out, len(out)):
            raise ctypes.WinError(ctypes.get_last_error())
    if not k.EndUpdateResourceW(upd, False):
        raise ctypes.WinError(ctypes.get_last_error())
    print(f"{path}: {count} strings changed")


if len(sys.argv) < 2 or sys.argv[1] in ("-h", "--help"):
    print(__doc__)
    sys.exit(0 if len(sys.argv) > 1 else 2)
for p in sys.argv[1:]:
    patch(p)
