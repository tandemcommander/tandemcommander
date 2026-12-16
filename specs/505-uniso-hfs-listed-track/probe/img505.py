"""Feature 505: disc images of more than one track for iso505_probe.ps1.

  python -I img505.py relocate <src.iso> <dst.iso> <n>
      a copy of an image made from sector 0 whose ISO 9660 part is addressed from sector <n> (every extent
      of the volume descriptors, the path tables and the directory records + <n>), as a later session of
      a disc is. xorriso refuses a later session while HFS+ is on ("May not grow ISO image while -hfsplus
      is enabled"); an HFS+ part is addressed from its own volume's start (the track's start), so it is
      left as it is.
  python -I img505.py wipeiso <src.iso> <dst.iso>
      a copy whose volume descriptors (sectors 16..128) are no longer ISO 9660 ("CD001" -> "XXXXX"): an
      ISO 9660 + HFS+ hybrid becomes an HFS+-only track (review 1 of 505, S1).
  python -I img505.py setext <src.iso> <dst.iso> <NAME> <n> <base>
      a copy whose ISO 9660 root-folder record NAME (e.g. TOP.TXT) points to sector <n> (both byte orders):
      a record pointing into another track; <base> = the disc sector the copy starts at (its relocation).
  python -I img505.py nrg <out.nrg> <counts> <track>...
      an NRG (Nero, "NER5") image: <counts> = the tracks of each session, comma separated ("2" = one
      session of two tracks, "1,1" = two sessions); <track> = data:<file.iso>:<first sector> (Mode 1,
      2048 bytes a sector) or audio:<sectors>:<first sector> (2352 bytes a sector, a byte pattern).
      The track data, an ETNF chunk (0x14 bytes a track: start and length in bytes, the mode at 0x0B -
      0 = Mode 1, 7 = audio - the first sector at 0x0C), SINF chunks, END!, the footer (as img334.py).
"""
import struct
import sys

SECTOR = 2048


def le32(b, o):
    return struct.unpack_from("<I", b, o)[0]


def be32(b, o):
    return struct.unpack_from(">I", b, o)[0]


def put_both(b, o, v):
    struct.pack_into("<I", b, o, v)
    struct.pack_into(">I", b, o + 4, v)


def relocate(src, dst, n):
    img = bytearray(open(src, "rb").read())
    seen = set()
    dirs = []
    count = 0
    s = 16
    while True:
        o = s * SECTOR
        if img[o + 1 : o + 6] != b"CD001":
            raise SystemExit("no volume descriptor at sector %d" % s)
        kind = img[o]
        if kind == 255:
            break
        if kind in (1, 2):
            root = o + 156
            dirs.append((le32(img, root + 2), le32(img, root + 10)))
            put_both(img, root + 2, le32(img, root + 2) + n)
            # path tables: L (little-endian location) at 140 / 144, M (big-endian) at 148 / 152
            size = le32(img, o + 132)
            for at, big in ((140, False), (144, False), (148, True), (152, True)):
                loc = be32(img, o + at) if big else le32(img, o + at)
                if loc == 0:
                    continue
                p = loc * SECTOR
                q = 0
                while q < size:
                    nlen = img[p + q]
                    if nlen == 0:
                        break
                    e = p + q + 2
                    if big:
                        struct.pack_into(">I", img, e, be32(img, e) + n)
                    else:
                        struct.pack_into("<I", img, e, le32(img, e) + n)
                    q += 8 + nlen + (nlen & 1)
                struct.pack_into(">I" if big else "<I", img, o + at, loc + n)
            count += 1
        s += 1
    while dirs:
        ext, length = dirs.pop()
        if ext in seen:
            continue
        seen.add(ext)
        p = ext * SECTOR
        q = 0
        while q < length:
            rlen = img[p + q]
            if rlen == 0:
                q = (q // SECTOR + 1) * SECTOR  # records never cross a sector
                continue
            r = p + q
            e = le32(img, r + 2)
            flags = img[r + 25]
            nlen = img[r + 32]
            name = bytes(img[r + 33 : r + 33 + nlen])
            if flags & 2 and name not in (b"\x00", b"\x01"):
                dirs.append((e, le32(img, r + 10)))
            put_both(img, r + 2, e + n)
            q += rlen
    open(dst, "wb").write(img)
    print("relocate: %s -> %s, ISO 9660 part from sector %d (%d descriptor(s), %d folder(s))" % (src, dst, n, count, len(seen)))


def wipeiso(src, dst):
    img = bytearray(open(src, "rb").read())
    n = 0
    # every descriptor the plug-in's scan sees (sectors 16..128; xorriso keeps a copy of the set at 48)
    for s in range(16, min(len(img) // SECTOR, 129)):
        if img[s * SECTOR + 1 : s * SECTOR + 6] == b"CD001":
            img[s * SECTOR + 1 : s * SECTOR + 6] = b"XXXXX"
            n += 1
    open(dst, "wb").write(img)
    print("wipeiso: %s -> %s, %d descriptor(s) wiped" % (src, dst, n))


def setext(src, dst, name, n, base):
    img = bytearray(open(src, "rb").read())
    o = 16 * SECTOR
    if img[o + 1 : o + 6] != b"CD001" or img[o] != 1:
        raise SystemExit("no primary volume descriptor at sector 16")
    # the root folder's extent is a disc address; this file starts at disc sector <base>
    p = (le32(img, o + 156 + 2) - base) * SECTOR
    length = le32(img, o + 156 + 10)
    found = False
    q = 0
    while q < length:
        rlen = img[p + q]
        if rlen == 0:
            q = (q // SECTOR + 1) * SECTOR  # records never cross a sector
            continue
        nlen = img[p + q + 32]
        rec = bytes(img[p + q + 33 : p + q + 33 + nlen]).split(b";")[0].decode("ascii", "replace")
        if rec == name:
            put_both(img, p + q + 2, n)
            found = True
        q += rlen
    if not found:
        raise SystemExit("record %s not found" % name)
    open(dst, "wb").write(img)
    print("setext: %s -> %s, %s points to sector %d" % (src, dst, name, n))


def chunk(cid, body):
    return cid + struct.pack(">I", len(body)) + body


def nrg(dst, counts, tracks):
    data = b""
    etnf = b""
    for t in tracks:
        kind, a, lba = t.split(":", 2) if t.count(":") == 2 else (None, None, None)
        if kind is None:
            # a Windows path holds a drive colon: data:C:\x\y.iso:123
            kind, rest = t.split(":", 1)
            a, lba = rest.rsplit(":", 1)
        lba = int(lba)
        if kind == "data":
            body = open(a, "rb").read()
            mode = 0x00
        elif kind == "audio":
            body = bytes((i * 7) & 0xFF for i in range(2352 * int(a)))
            mode = 0x07
        else:
            raise SystemExit("unknown track kind " + kind)
        etnf += struct.pack(">II", len(data), len(body)) + bytes([0, 0, 0, mode]) + struct.pack(">I", lba) + bytes(4)
        data += body
    sinf = b"".join(chunk(b"SINF", struct.pack(">I", int(c))) for c in counts.split(","))
    chunks = chunk(b"ETNF", etnf) + sinf + chunk(b"END!", b"")
    open(dst, "wb").write(data + chunks + b"NER5" + struct.pack(">Q", len(data)))
    print("nrg: %s, sessions %s, tracks %s" % (dst, counts, " ".join(t.rsplit("\\", 1)[-1] for t in tracks)))


def main(argv):
    if len(argv) == 4 and argv[0] == "relocate":
        relocate(argv[1], argv[2], int(argv[3]))
        return 0
    if len(argv) == 3 and argv[0] == "wipeiso":
        wipeiso(argv[1], argv[2])
        return 0
    if len(argv) == 6 and argv[0] == "setext":
        setext(argv[1], argv[2], argv[3], int(argv[4]), int(argv[5]))
        return 0
    if len(argv) >= 4 and argv[0] == "nrg":
        nrg(argv[1], argv[2], argv[3:])
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
