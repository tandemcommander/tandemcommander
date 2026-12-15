"""A Joliet ISO 9660 image in which two folder records name one directory (feature 492, review 2).

A Joliet volume has no fit walk and no Rock Ridge count walks in the ISO plug-in (CISO9660::ListDirectory
runs them only for a non-Joliet volume), so the listing walk alone can mark a folder met again - a probe
row on this image tells "the listing walk marks" from "a quiet walk marks" (on 401's plain images the fit
walk meets the same folders first). Written from scratch (the layout of 401's img401.py), no seed, no WSL:

  python -I img492.py jolhlink <out>   Joliet root: A (dir at block S, 2048 bytes), B (the same block and
                                       length), TOP.TXT; S holds X.TXT. The primary volume's root lists
                                       nothing (the plug-in lists the Joliet tree when there is one)

Prints what it wrote.
"""

import struct
import sys

SECTOR = 2048


def both32(v):
    return struct.pack("<I", v) + struct.pack(">I", v)


def both16(v):
    return struct.pack("<H", v) + struct.pack(">H", v)


def dirrec(ident, lba, size, isdir):
    n = len(ident)
    length = 33 + n + (1 if n % 2 == 0 else 0)
    r = bytearray(length)
    r[0] = length
    r[2:10] = both32(lba)
    r[10:18] = both32(size)
    r[18:25] = bytes([126, 12, 15, 12, 0, 0, 0])  # 2026-12-15 12:00:00 GMT
    r[25] = 0x02 if isdir else 0x00
    r[28:32] = both16(1)
    r[32] = n
    r[33 : 33 + n] = ident
    return bytes(r)


def jname(s):
    return s.encode("utf-16-be")


def dot(lba, size):
    return dirrec(b"\x00", lba, size, True)


def dotdot(lba, size):
    return dirrec(b"\x01", lba, size, True)


def sect(*recs):
    b = b"".join(recs)
    assert len(b) <= SECTOR
    return b + b"\x00" * (SECTOR - len(b))


def descriptor(kind, nsect, root_lba, label, joliet):
    d = bytearray(SECTOR)
    d[0] = kind
    d[1:6] = b"CD001"
    d[6] = 1
    if joliet:
        d[8:40] = jname(" " * 16)
        lab = jname(label.ljust(16))
        d[40:72] = lab
        d[88:91] = b"%/E"  # Joliet UCS-2 level 3
    else:
        d[8:40] = b" " * 32
        d[40:72] = label.encode("ascii").ljust(32)
    d[80:88] = both32(nsect)
    d[120:124] = both16(1)
    d[124:128] = both16(1)
    d[128:132] = both16(SECTOR)
    d[132:140] = both32(10)
    d[140:144] = struct.pack("<I", 19)
    d[148:152] = struct.pack(">I", 19)
    d[156:190] = dirrec(b"\x00", root_lba, SECTOR, True)
    d[190:813] = b" " * (813 - 190)
    d[881] = 1
    return bytes(d)


def cmd_jolhlink(dst):
    proot, jroot, S, x, top, nsect = 20, 21, 22, 23, 24, 25
    img = bytearray(SECTOR * nsect)
    img[16 * SECTOR : 17 * SECTOR] = descriptor(1, nsect, proot, "TC492", False)
    img[17 * SECTOR : 18 * SECTOR] = descriptor(2, nsect, jroot, "TC492", True)
    term = bytearray(SECTOR)
    term[0] = 0xFF
    term[1:6] = b"CD001"
    term[6] = 1
    img[18 * SECTOR : 19 * SECTOR] = term
    sectors = {
        proot: sect(dot(proot, SECTOR), dotdot(proot, SECTOR)),
        jroot: sect(dot(jroot, SECTOR), dotdot(jroot, SECTOR), dirrec(jname("A"), S, SECTOR, True),
                    dirrec(jname("B"), S, SECTOR, True), dirrec(jname("TOP.TXT"), top, 3, False)),
        S: sect(dot(S, SECTOR), dotdot(jroot, SECTOR), dirrec(jname("X.TXT"), x, 1, False)),
        x: b"X",
        top: b"TOP",
    }
    for s, c in sectors.items():
        img[s * SECTOR : s * SECTOR + len(c)] = c
    open(dst, "wb").write(bytes(img))
    print("jolhlink: Joliet A and B (block %d, %d bytes), TOP.TXT" % (S, SECTOR))
    return 0


def main(argv):
    if len(argv) == 2 and argv[0] == "jolhlink":
        return cmd_jolhlink(argv[1])
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
