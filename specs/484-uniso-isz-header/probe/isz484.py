"""ISZ (compressed ISO) images for the ISO plug-in's ISZ reader: valid ones (zlib, bzip2, copy, zero chunks,
pointer widths 3 and 4, sector size 512) and crafted ones whose header the reader must refuse.

Written from scratch: a small plain ISO 9660 image (TOP.TXT, BIG.TXT) cut into chunks of BLOCK bytes, each
chunk stored as the case says, behind the 48-byte ISZ header (isz.h ISZHeader, packed, little-endian) and the
chunk-pointer table. The table is XOR-ed with ~'IsZ!' (DecodeBlock of isz.cpp); a pointer is 'width' bytes
little-endian: the low bits the chunk's stored size, the top two bits of the last byte the type (0x00 zero,
0x40 copy, 0x80 zlib, 0xC0 bzip2).

  python -I isz484.py <case> <out>
  python -I isz484.py bigtext <out>     writes the content of BIG.TXT
  python -I isz484.py fartext <out>     writes the content of FAR.TXT (vmany)

Valid cases (the image must open and unpack whole):
  vzlib      zlib chunks, all-zero chunks as ZERO chunks, the last chunk shorter (the image is 36 sectors,
             the chunks 16 sectors: the last chunk holds 4 sectors, as the header's total sectors say)
  vbzip2     bzip2 chunks (the stream's 'BZh' magic written as 'ISz', as ISZ writers do)
  vcopy      stored (COPY) chunks
  vwidth4    zlib chunks, pointer width 4
  vsect512   zlib chunks, the header's sector size 512 (total sectors counted in 512-byte sectors)
  vmany      review 1: 2^24 chunks of one sector (a 32 GiB image, 32 MiB pointer table of width 2), TOP.TXT
             and FAR.TXT (2 MiB) at the end of the image - unpacking it loads 1024 chunks near the end of the
             block table (the reader searched the table linearly for each)

Crafted headers (the reader must refuse them with its "no valid ISZ header" box):
  csect0     sector size 0 (an integer divide by zero at HEAD)
  cwidth0    pointer width 0 (the reader read before its pointer table)
  cwidth5    pointer width 5 (a shift by 32 bits)
  coverflow  width 255 x 16,843,010 chunks: the 32-bit table size wraps to 254 bytes (a read gigabytes past
             the table at HEAD)
  cnblocks0  no chunks at all
  ctablepast the pointer table runs past the end of the file
  cbigblock  a chunk size of 2 GiB (one chunk for the whole image)
  cnotdiv    a chunk size that is not a multiple of the sector size
  cmore      more chunks than the total sectors need (one extra chunk)
  cfewer     fewer chunks than the total sectors need (total sectors one chunk larger)
  cbigchunk  vwidth4 with the first zlib chunk's stored size 2^30 - 1 (an allocation of 1 GiB per chunk)

Prints what it wrote.
"""

import bz2
import struct
import sys
import zlib

SECTOR = 2048
BLOCK = 16 * SECTOR

BIG = b"".join(b"Line %05d of the ISZ test text, repeated so that the compressor finds matches.\r\n" % i for i in range(260))
BIG += b"=" * 3000 + b"\r\nend\r\n"
TOP = b"TOP"

T_ZERO, T_COPY, T_ZLIB, T_BZIP2 = 0x00, 0x40, 0x80, 0xC0


def both32(v):
    return struct.pack("<I", v) + struct.pack(">I", v)


def both16(v):
    return struct.pack("<H", v) + struct.pack(">H", v)


def dirrec(name, lba, size, isdir):
    n = len(name)
    length = 33 + n + (1 if n % 2 == 0 else 0)
    r = bytearray(length)
    r[0] = length
    r[2:10] = both32(lba)
    r[10:18] = both32(size)
    r[18:25] = bytes([126, 11, 14, 12, 0, 0, 0])
    r[25] = 0x02 if isdir else 0x00
    r[28:32] = both16(1)
    r[32] = n
    r[33 : 33 + n] = name
    return bytes(r)


def sect(*recs):
    b = b"".join(recs)
    assert len(b) <= SECTOR
    return b + b"\x00" * (SECTOR - len(b))


def inner_iso():
    """a plain ISO 9660 image: 36 sectors, TOP.TXT and BIG.TXT, sectors 1..15 zero (ZERO chunks)"""
    root, top, big = 20, 21, 22
    nbig = (len(BIG) + SECTOR - 1) // SECTOR
    nsect = big + nbig + 2
    img = bytearray(SECTOR * nsect)
    pvd = bytearray(SECTOR)
    pvd[0] = 1
    pvd[1:6] = b"CD001"
    pvd[6] = 1
    pvd[8:40] = b" " * 32
    label = b"TCISZ"
    pvd[40:72] = label + b" " * (32 - len(label))
    pvd[80:88] = both32(nsect)
    pvd[120:124] = both16(1)
    pvd[124:128] = both16(1)
    pvd[128:132] = both16(SECTOR)
    pvd[132:140] = both32(10)
    pvd[140:144] = struct.pack("<I", 18)
    pvd[148:152] = struct.pack(">I", 19)
    pvd[156:190] = dirrec(b"\x00", root, SECTOR, True)
    pvd[190:813] = b" " * (813 - 190)
    pvd[881] = 1
    img[16 * SECTOR : 17 * SECTOR] = pvd
    term = bytearray(SECTOR)
    term[0] = 0xFF
    term[1:6] = b"CD001"
    term[6] = 1
    img[17 * SECTOR : 18 * SECTOR] = term
    img[18 * SECTOR : 18 * SECTOR + 10] = bytes([1, 0]) + struct.pack("<I", root) + struct.pack("<H", 1) + b"\x00\x00"
    img[19 * SECTOR : 19 * SECTOR + 10] = bytes([1, 0]) + struct.pack(">I", root) + struct.pack(">H", 1) + b"\x00\x00"
    img[root * SECTOR : (root + 1) * SECTOR] = sect(dirrec(b"\x00", root, SECTOR, True), dirrec(b"\x01", root, SECTOR, True),
                                                    dirrec(b"BIG.TXT;1", big, len(BIG), False),
                                                    dirrec(b"TOP.TXT;1", top, len(TOP), False))
    img[top * SECTOR : top * SECTOR + len(TOP)] = TOP
    img[big * SECTOR : big * SECTOR + len(BIG)] = BIG
    return bytes(img)


KEY = b"IsZ!"


def xor_table(b):
    return bytes(c ^ (~KEY[k % 4] & 0xFF) for k, c in enumerate(b))


def pointer(size, typ, width):
    v = size | (typ << ((width - 1) * 8))
    return struct.pack("<Q", v)[:width]


def header(sect_size, total_sectors, nblocks, block_size, width, ptr_offs, data_offs):
    h = struct.pack("<IBbIHIbqIIBbIIIb", 0x215A7349, 48, 1, 0x12345678, sect_size, total_sectors, 0, 0,
                    nblocks, block_size, width, 0, ptr_offs, 0, data_offs, 0)
    assert len(h) == 48
    return h


def store(img, kind):
    """(pointer type, stored bytes) per BLOCK-byte chunk of img"""
    res = []
    for o in range(0, len(img), BLOCK):
        c = img[o : o + BLOCK]
        if c.count(0) == len(c):
            res.append((T_ZERO, b""))
        elif kind == "zlib":
            res.append((T_ZLIB, zlib.compress(c, 9)))
        elif kind == "bzip2":
            b = bz2.compress(c, 9)
            assert b[:3] == b"BZh"
            res.append((T_BZIP2, b"ISz" + b[3:]))
        else:
            res.append((T_COPY, c))
    return res


def build(dst, chunks, width=3, sect_size=SECTOR, total_sectors=None, nblocks=None, block_size=BLOCK,
          table=None, sizes=None):
    img_len = len(inner_iso())
    if total_sectors is None:
        total_sectors = img_len // sect_size
    if nblocks is None:
        nblocks = len(chunks)
    if table is None:
        t = b""
        for k, (typ, data) in enumerate(chunks):
            size = len(data) if sizes is None or sizes.get(k) is None else sizes[k]
            t += pointer(size, typ, width)
        table = t
    ptr_offs = 48
    data_offs = ptr_offs + len(table)
    blob = header(sect_size, total_sectors, nblocks, block_size, width, ptr_offs, data_offs) + xor_table(table)
    blob += b"".join(d for _, d in chunks)
    open(dst, "wb").write(blob)
    return len(blob)


FAR = b"".join(b"Far line %07d of the text at the end of a 32 GiB image of one-sector chunks.\r\n" % i for i in range(27000))
FAR = FAR[: 2 * 1024 * 1024]
MANY = 1 << 24  # chunks of one 2048-byte sector: a 32 GiB image


def build_many(dst):
    """review 1 of 484: a valid image of 2^24 one-sector chunks (pointer width 2) whose FAR.TXT (2 MiB) lies
    at its end - the block lookup of the reader was linear in the chunk count for every chunk it loads"""
    far_lba = MANY - 1100
    nfar = len(FAR) // SECTOR
    root, top = 20, 21
    sectors = {}
    pvd = bytearray(SECTOR)
    pvd[0] = 1
    pvd[1:6] = b"CD001"
    pvd[6] = 1
    pvd[8:40] = b" " * 32
    pvd[40:72] = b"TCISZMANY" + b" " * 23
    pvd[80:88] = both32(MANY)
    pvd[120:124] = both16(1)
    pvd[124:128] = both16(1)
    pvd[128:132] = both16(SECTOR)
    pvd[132:140] = both32(10)
    pvd[140:144] = struct.pack("<I", 18)
    pvd[148:152] = struct.pack(">I", 19)
    pvd[156:190] = dirrec(b"\x00", root, SECTOR, True)
    pvd[190:813] = b" " * (813 - 190)
    pvd[881] = 1
    sectors[16] = bytes(pvd)
    term = bytearray(SECTOR)
    term[0] = 0xFF
    term[1:6] = b"CD001"
    term[6] = 1
    sectors[17] = bytes(term)
    sectors[18] = (bytes([1, 0]) + struct.pack("<I", root) + struct.pack("<H", 1) + b"\x00\x00").ljust(SECTOR, b"\x00")
    sectors[19] = (bytes([1, 0]) + struct.pack(">I", root) + struct.pack(">H", 1) + b"\x00\x00").ljust(SECTOR, b"\x00")
    sectors[root] = sect(dirrec(b"\x00", root, SECTOR, True), dirrec(b"\x01", root, SECTOR, True),
                         dirrec(b"FAR.TXT;1", far_lba, len(FAR), False), dirrec(b"TOP.TXT;1", top, len(TOP), False))
    sectors[top] = TOP.ljust(SECTOR, b"\x00")
    for k in range(nfar):
        sectors[far_lba + k] = FAR[k * SECTOR : (k + 1) * SECTOR]
    width = 2
    table = bytearray(MANY * width)  # ZERO chunks: pointer 0
    data = []
    for lba in sorted(sectors):
        z = zlib.compress(sectors[lba], 9)
        assert len(z) < 0x3FFF
        table[lba * width : (lba + 1) * width] = pointer(len(z), T_ZLIB, width)
        data.append(z)
    key = bytes((~k) & 0xFF for k in KEY) * (len(table) // 4)
    enc = (int.from_bytes(table, "little") ^ int.from_bytes(key, "little")).to_bytes(len(table), "little")
    ptr_offs = 48
    data_offs = ptr_offs + len(enc)
    with open(dst, "wb") as f:
        f.write(header(SECTOR, MANY, MANY, SECTOR, width, ptr_offs, data_offs))
        f.write(enc)
        for z in data:
            f.write(z)
    return 48 + len(enc) + sum(len(z) for z in data)


def main(argv):
    if len(argv) != 3:
        print(__doc__)
        return 2
    case, dst = argv[1], argv[2]
    if case == "bigtext":
        open(dst, "wb").write(BIG)
        return 0
    if case == "fartext":
        open(dst, "wb").write(FAR)
        return 0
    if case == "vmany":
        print("%s: %s (%d bytes)" % (case, dst, build_many(dst)))
        return 0
    img = inner_iso()
    z = store(img, "zlib")
    if case == "vzlib":
        n = build(dst, z)
    elif case == "vbzip2":
        n = build(dst, store(img, "bzip2"))
    elif case == "vcopy":
        n = build(dst, store(img, "copy"))
    elif case == "vwidth4":
        n = build(dst, z, width=4)
    elif case == "vsect512":
        n = build(dst, z, sect_size=512)
    elif case == "csect0":
        n = build(dst, z, sect_size=0, total_sectors=len(img) // SECTOR)
    elif case == "cwidth0":
        n = build(dst, z, width=0, table=b"\x00" * 9)
    elif case == "cwidth5":
        n = build(dst, z, width=5)
    elif case == "coverflow":
        # 16,843,010 x 255 = 4,294,967,550 = 2^32 + 254: the 32-bit size is 254 bytes, the table is 254 bytes
        n = build(dst, z, width=255, nblocks=16843010, table=b"\x41" * 254)
    elif case == "cnblocks0":
        n = build(dst, z, nblocks=0, table=b"")
    elif case == "ctablepast":
        n = build(dst, z, nblocks=0x01000000)
    elif case == "cbigblock":
        n = build(dst, z, nblocks=1, block_size=0x80000000)
    elif case == "cnotdiv":
        n = build(dst, z, block_size=BLOCK + 1)
    elif case == "cmore":
        n = build(dst, z + [(T_ZERO, b"")])
    elif case == "cfewer":
        n = build(dst, z, total_sectors=len(img) // SECTOR + BLOCK // SECTOR)
    elif case == "cbigchunk":
        n = build(dst, z, width=4, sizes={1: (1 << 30) - 1})  # chunk 0 is a ZERO chunk
    else:
        print("unknown case " + case)
        return 2
    print("%s: %s (%d bytes)" % (case, dst, n))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
