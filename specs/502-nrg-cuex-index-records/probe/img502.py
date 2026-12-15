"""NRG (Nero) disc-at-once images whose CUEX chunks carry index points, for nrg502_probe.ps1 (feature 502).

  python -I img502.py <kind> <s1.iso> <s2.iso> <s2.lba> <out.nrg>

s1.iso (a.txt "A1", from sector 0) and s2.iso (b.txt "B2", addressed from the sector in s2.lba - session 1's
sectors + 11400, the lead-out / lead-in / pregap no image holds) come from feature 365's mkimg365.sh.

NRG layout ("NER5", src/plugins/uniso/nrg.cpp): the track data (session 1's sectors, then session 2's),
then per session a CUEX chunk (Nero's 8-byte index records: mode, track (BCD, 0xAA = lead-out), index (BCD),
0, LBA (big-endian, signed) - the lead-in, per track index 0 and each index 1..n, the lead-out; libmirage's
NRG_CUE_Block), a DAOX chunk (0x16 bytes of header, first / last track at 0x14 / 0x15, then 0x2A bytes a
track: sector size at 0x0C, mode at 0x0E, start / end byte offsets at 0x1A / 0x22) and a SINF chunk (the
session's track count), then END! and the footer "NER5" + the chunks' offset.

Kinds:
  d_plain   (control) two sessions, one Mode 1 / 2048 data track each, every track index 0 and 1 only
  d_idx3    as d_plain, track 1 with index points 1..3 (a data track with index points is rare but valid)
  d_idx99   as d_plain, track 1 with index points 1..99
  a_idx     session 1 two audio tracks (silence, together as many sectors as s1.iso) with index points
            1..3, session 2 the data track of s2.iso
  a_plain   (control) as a_idx, every track index 0 and 1 only
"""
import struct
import sys

SECTOR = 2048
RAW = 2352


def chunk(cid, body):
    return cid + struct.pack(">I", len(body)) + body


def bcd(n):
    return ((n // 10) << 4) | (n % 10)


def rec(mode, track, index, lba):
    return struct.pack(">BBBBi", mode, track, index, 0, lba)


def cuex(tracks, leadout):
    # tracks: [(number, mode byte, [LBA of index 1, LBA of index 2, ...])]
    out = rec(tracks[0][1], 0, 0, tracks[0][2][0] - 150)
    for number, mode, idx in tracks:
        out += rec(mode, bcd(number), 0, idx[0] - 150)
        for i, lba in enumerate(idx):
            out += rec(mode, bcd(number), bcd(i + 1), lba)
    out += rec(tracks[-1][1], 0xAA, 1, leadout)
    return out


def daox(first, entries):
    # entries: [(sector size, Nero mode, start byte, end byte)]
    d = bytearray(0x16)
    d[0x14] = first
    d[0x15] = first + len(entries) - 1
    for size, mode, start, end in entries:
        e = bytearray(0x2A)
        e[0x0C:0x0E] = struct.pack(">H", size)
        e[0x0E] = mode
        e[0x1A:0x22] = struct.pack(">Q", start)
        e[0x22:0x2A] = struct.pack(">Q", end)
        d += e
    return bytes(d)


def points(start, length, n):
    return [start + (i * length) // n for i in range(n)]


def main(argv):
    kinds = ("d_plain", "d_idx3", "d_idx99", "a_idx", "a_plain")
    if len(argv) != 5 or argv[0] not in kinds:
        print(__doc__)
        return 2
    kind, p1, p2, plba, dst = argv
    s1 = open(p1, "rb").read()
    s2 = open(p2, "rb").read()
    lba2 = int(open(plba).read().strip())
    n1 = len(s1) // SECTOR
    n2 = len(s2) // SECTOR
    if kind.startswith("d_"):
        nidx = {"d_plain": 1, "d_idx3": 3, "d_idx99": 99}[kind]
        data1 = s1
        c1 = cuex([(1, 0x41, points(0, n1, nidx))], n1)
        d1 = daox(1, [(SECTOR, 0x00, 0, len(s1))])
        sinf1 = 1
        t2 = 2
    else:
        nidx = 3 if kind == "a_idx" else 1
        half = n1 // 2
        data1 = bytes(n1 * RAW)
        c1 = cuex([(1, 0x01, points(0, half, nidx)), (2, 0x01, points(half, n1 - half, nidx))], n1)
        d1 = daox(1, [(RAW, 0x07, 0, half * RAW), (RAW, 0x07, half * RAW, n1 * RAW)])
        sinf1 = 2
        t2 = 3
    off2 = len(data1)
    c2 = cuex([(t2, 0x41, [lba2])], lba2 + n2)
    d2 = daox(t2, [(SECTOR, 0x00, off2, off2 + len(s2))])
    data = data1 + s2
    chunks = (chunk(b"CUEX", c1) + chunk(b"DAOX", d1) + chunk(b"SINF", struct.pack(">I", sinf1)) +
              chunk(b"CUEX", c2) + chunk(b"DAOX", d2) + chunk(b"SINF", struct.pack(">I", 1)) + chunk(b"END!", b""))
    img = data + chunks + b"NER5" + struct.pack(">Q", len(data))
    with open(dst, "wb") as f:
        f.write(img)
    print("%s: %d bytes; session 1 %d sectors, CUEX %d records (%d of the old reader's 16-byte entries); session 2 track %d at LBA %d" %
          (kind, len(img), n1, len(c1) // 8, (len(c1) - 16) // 16, t2, lba2))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
