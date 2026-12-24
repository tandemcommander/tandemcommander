#!/usr/bin/env python3
"""Feature 546: the test data of ui546_probe.ps1 and the words the probe judges by.

  python -I mkfix546.py data <folder> [<7z.exe>]
      one folder per case; every file name holds letters outside the code page:
      NAME = p<U+0159><U+00ED>li<U+0161> <U+65E5><U+672C>   (Czech and Japanese)
  python -I mkfix546.py words <tree> <out.txt>
      reads the string tables of every english.slg of a tree changed by patch_slg.py and writes, one per line,
      the words as they look when the letters the code page lacks are lost ("Fil?" for "Fil<U+0436>")
  python -I mkfix546.py rows <tree> <language.slg> <code page> <out.txt>
      the same for a real language file and a code page (1250, 1252): words that lose a letter in that page
"""
import io
import os
import re
import struct
import subprocess
import sys
import tarfile
import zipfile
import zlib

NAME = "p\u0159\u00edli\u0161 \u65e5\u672c"


def png(path):
    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    w = h = 40
    raw = b"".join(b"\0" + bytes([x * 6, 90, 160] * 1)[:3] * w for x in range(h))
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))


def data(root, seven):
    def d(*p):
        q = os.path.join(root, *p)
        os.makedirs(q, exist_ok=True)
        return q

    def put(path, content):
        with open(path, "wb") as f:
            f.write(content)

    d("start")
    core = d("core")
    put(os.path.join(core, NAME + ".txt"), b"one\r\ntwo\r\n")
    put(os.path.join(core, "b.txt"), b"three\r\n")
    d("core", "sub")
    put(os.path.join(d("core2"), NAME + ".txt"), b"other\r\n")
    put(os.path.join(d("sum"), NAME + ".bin"), b"x" * 3000)
    bad = d("sumv")
    put(os.path.join(bad, NAME + ".bin"), b"x" * 3000)
    put(os.path.join(bad, "s.md5"), ("00000000000000000000000000000000 *" + NAME + ".bin\r\n"
                                     "11111111111111111111111111111111 *missing.bin\r\n").encode("utf-8"))
    fc = d("fc")
    put(os.path.join(fc, NAME + "1.txt"), b"one\r\ntwo\r\n")
    put(os.path.join(fc, NAME + "2.txt"), b"one\r\nthree\r\n")
    ren = d("ren")
    put(os.path.join(ren, NAME + ".txt"), b"a")
    put(os.path.join(ren, "b.txt"), b"b")
    put(os.path.join(d("cv"), NAME + ".cpp"), b"int main()\r\n{\r\n    return 0;\r\n}\r\n")
    put(os.path.join(d("md"), NAME + ".md"), b"# Title\r\n\r\ntext\r\n")
    png(os.path.join(d("img"), NAME + ".png"))
    put(os.path.join(d("imgbad"), NAME + ".png"), b"\x89PNG\r\n\x1a\nbroken")
    exe = os.path.join(os.environ.get("SystemRoot", "C:\\Windows"), "System32", "where.exe")
    with open(exe, "rb") as f:
        put(os.path.join(d("pe"), NAME + ".exe"), f.read())
    put(os.path.join(d("pebad"), NAME + ".exe"), b"MZ" + b"\0" * 58 + b"\x40\0\0\0" + b"garbage" * 30)
    d("empty")
    # archives: a good one and a broken one of every kind
    good, broken = d("arc"), d("arcbad")
    with zipfile.ZipFile(os.path.join(d("arc", "zip"), NAME + ".zip"), "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr(NAME + ".txt", b"one" * 500)
    with tarfile.open(os.path.join(d("arc", "tar"), NAME + ".tar"), "w", format=tarfile.PAX_FORMAT) as t:
        ti = tarfile.TarInfo(NAME + ".txt")
        ti.size = 3
        t.addfile(ti, io.BytesIO(b"one"))
    if seven and os.path.isfile(seven):
        src = os.path.join(root, "core", NAME + ".txt")
        subprocess.run([seven, "a", "-t7z", "-bd", os.path.join(d("arc", "7z"), NAME + ".7z"), src],
                       check=True, capture_output=True)
    ddf = os.path.join(d("tmp"), "f.txt")
    put(ddf, b"one" * 500)
    subprocess.run(["makecab.exe", ddf, os.path.join(d("arc", "cab"), "a.cab")], check=True, capture_output=True)
    os.replace(os.path.join(root, "arc", "cab", "a.cab"), os.path.join(root, "arc", "cab", NAME + ".cab"))
    for ext, head in (("zip", b"PK\x03\x04"), ("7z", b"7z\xbc\xaf\x27\x1c\0\x04"), ("cab", b"MSCF\0\0\0\0"),
                      ("tar", b"broken"), ("iso", b"\0" * 40000 + b"CD001")):
        put(os.path.join(d("arcbad", ext), NAME + "." + ext), head + b"garbage \xff\xfe" * 300)
    del good, broken
    print(root)


# ---------------------------------------------------------------- words

def strings(path):
    import ctypes
    from ctypes import wintypes as w
    k = ctypes.WinDLL("kernel32", use_last_error=True)
    k.LoadLibraryExW.restype = w.HMODULE
    k.LoadLibraryExW.argtypes = [w.LPCWSTR, w.HANDLE, w.DWORD]
    k.FreeLibrary.argtypes = [w.HMODULE]
    k.FindResourceW.restype = w.HANDLE
    k.FindResourceW.argtypes = [w.HMODULE, ctypes.c_void_p, ctypes.c_void_p]
    k.LoadResource.restype = w.HANDLE
    k.LoadResource.argtypes = [w.HMODULE, w.HANDLE]
    k.LockResource.restype = ctypes.c_void_p
    k.LockResource.argtypes = [w.HANDLE]
    k.SizeofResource.argtypes = [w.HMODULE, w.HANDLE]
    m = k.LoadLibraryExW(path, None, 2)
    if not m:
        raise ctypes.WinError(ctypes.get_last_error())
    try:
        for block in range(1, 4097):
            r = k.FindResourceW(m, block, 6)
            if not r:
                continue
            raw = ctypes.string_at(k.LockResource(k.LoadResource(m, r)), k.SizeofResource(m, r))
            pos = 0
            for i in range(16):
                n = struct.unpack_from("<H", raw, pos)[0]
                if n:
                    yield (block - 1) * 16 + i, raw[pos + 2:pos + 2 + 2 * n].decode("utf-16-le", "surrogatepass")
                pos += 2 + 2 * n
    finally:
        k.FreeLibrary(m)


WORD = re.compile(r"[^\W\d_]+")


def lose(word, page):
    """what Windows makes of a word: best fit when it knows a similar letter, else '?'"""
    import ctypes
    k = ctypes.WinDLL("kernel32")
    n = len(word.encode("utf-16-le")) // 2
    buf = ctypes.create_string_buffer(8 * n + 8)
    got = k.WideCharToMultiByte(page, 0, ctypes.c_wchar_p(word), n, buf, len(buf), None, None)
    out = ctypes.create_unicode_buffer(8 * n + 8)
    k.MultiByteToWideChar(page, 0, buf, got, out, len(out))
    return out.value


def words(tree, name, page, out):
    lost, right = set(), set()
    files = 0
    for folder, _, names in os.walk(tree):
        if name in names and os.path.basename(folder).lower() == "lang":
            files += 1
            for _, s in strings(os.path.join(folder, name)):
                for one in WORD.findall(s.replace("&", "")):
                    bad = lose(one, page)
                    if bad != one:
                        lost.add(bad)
                    else:
                        right.add(one)
    lost = {x for x in lost if x not in right and len(x) > 2}
    with open(out, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(sorted(lost)) + "\n")
    print(f"{files} language files, {len(lost)} words that lose a letter in {page}")


if __name__ == "__main__":
    a = sys.argv[1:]
    if len(a) >= 2 and a[0] == "data":
        data(os.path.abspath(a[1]), a[2] if len(a) > 2 else None)
    elif len(a) == 3 and a[0] == "words":
        words(a[1], "english.slg", 1250, a[2])
    elif len(a) == 5 and a[0] == "rows":
        words(a[1], a[2], int(a[3]), a[4])
    else:
        sys.exit(__doc__)
