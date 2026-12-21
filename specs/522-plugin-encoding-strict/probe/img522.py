"""Feature 522: the fixtures of enc522_probe.ps1.

  python -I img522.py patch <in.iso> <out.iso> hfs|jol
      replace the UTF-16 big-endian placeholder of mkimg522.sh by the case's name (same number of
      units, so every record keeps its layout; the file is alone in its folder, so the catalog / the
      directory stays in order): hfs  LoneQ.txt -> Lone<U+D800>.txt
                                 jol  aQQ.txt   -> a<U+D800><U+010D>.txt
  python -I img522.py tar <out.tar>
      a ustar archive whose names are raw bytes:
        a<ED A0 80><C4 8D>.txt  (T1)  WTF-8 of a<U+D800><U+010D>.txt - the item
        b<C3 A9>.txt            (T2)  valid UTF-8 b<U+00E9>.txt      - control, kept before and after
        cp<E8>.txt              (T3)  not UTF-8: the system code page  - control, converted as before
  python -I img522.py dbf <out.dbf>
      a FoxPro table (version 0xF5): LONGTXT, a character field of 1024 bytes (FoxPro stores the high
      byte where the decimal count is), and SHORTTXT of 10 bytes; one record.

The names live here, not on a command line. Prints what it wrote; exit 1 when a placeholder is missing.
"""

import struct
import sys

PATCH = {
    "hfs": ("LoneQ.txt", "Lone\ud800.txt"),
    "jol": ("aQQ.txt", "a\ud800\u010d.txt"),
}


def u16be(s):
    return s.encode("utf-16-be", "surrogatepass")


def patch(src, dst, which):
    old, new = PATCH[which]
    data = open(src, "rb").read()
    o, n = u16be(old), u16be(new)
    assert len(o) == len(n)
    count = data.count(o)
    if count == 0:
        print("placeholder %r not found in %s" % (old, src))
        return 1
    open(dst, "wb").write(data.replace(o, n))
    print("patched %d occurrence(s) of %r in %s" % (count, old, dst))
    return 0


def octal(v, size):
    return ("%0*o" % (size - 1, v)).encode("ascii") + b"\0"


def tar_header(name, size):
    h = bytearray(512)
    h[0:len(name)] = name
    h[100:108] = octal(0o644, 8)
    h[108:116] = octal(0, 8)
    h[116:124] = octal(0, 8)
    h[124:136] = octal(size, 12)
    h[136:148] = octal(0x60000000, 12)
    h[148:156] = b"        "
    h[156] = ord("0")
    h[257:263] = b"ustar\0"
    h[263:265] = b"00"
    chk = sum(h)
    h[148:156] = ("%06o" % chk).encode("ascii") + b"\0 "
    return bytes(h)


def tar(dst):
    entries = [
        (b"a\xed\xa0\x80\xc4\x8d.txt", b"T1"),
        (b"b\xc3\xa9.txt", b"T2"),
        (b"cp\xe8.txt", b"T3"),
    ]
    out = bytearray()
    for name, content in entries:
        out += tar_header(name, len(content))
        out += content + b"\0" * (-len(content) % 512)
    out += b"\0" * 1024
    open(dst, "wb").write(out)
    print("wrote %s (%d entries)" % (dst, len(entries)))
    return 0


def dbf(dst):
    fields = [(b"LONGTXT", 1024), (b"SHORTTXT", 10)]
    record_len = 1 + sum(l for _, l in fields)
    header_len = 32 + 32 * len(fields) + 1
    hdr = struct.pack("<BBBBIHH", 0xF5, 126, 12, 21, 1, header_len, record_len) + b"\0" * 20
    body = b""
    for name, length in fields:
        f = bytearray(32)
        f[0:len(name)] = name
        f[11] = ord("C")
        f[16] = length & 0xFF
        f[17] = length >> 8  # FoxPro: the high byte of a character field's length
        body += bytes(f)
    rec = b" " + b"X" * 1024 + b"short     "
    open(dst, "wb").write(hdr + body + b"\x0d" + rec + b"\x1a")
    print("wrote %s (record %d bytes)" % (dst, record_len))
    return 0


def main(argv):
    if len(argv) >= 5 and argv[1] == "patch":
        return patch(argv[2], argv[3], argv[4])
    if len(argv) >= 3 and argv[1] == "tar":
        return tar(argv[2])
    if len(argv) >= 3 and argv[1] == "dbf":
        return dbf(argv[2])
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv))
