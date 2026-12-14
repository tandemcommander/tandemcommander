"""DMG (UDIF) images for feature 475: valid ones (ADC, zlib, bzip2, raw) and crafted ones the ISO plug-in's
DMG reader must refuse - the ADC decoder's bounds, the property list's range and the block table.

Written from scratch (no hdiutil): a small plain ISO 9660 image (TOP.TXT, BIG.TXT - repetitive text so that
the ADC encoder below emits back references, overlapping ones included) cut into chunks of 16 sectors of 512
bytes, each chunk stored as the case says, then the XML property list (one 'blkx' entry named Apple_HFS
whose <data> is the 'mish' record) and the 512-byte 'koly' footer. The footer fields are where the plug-in
reads them (dmg.h DMGFooter: the property list's offset at +32, its "size" at +40 - big-endian; the
UDIF XMLOffset / XMLLength at +0xD8 / +0xE0 are written too).

  python -I img475.py <case> <out>

Valid cases (the image must open and unpack whole):
  vadc      every non-zero chunk ADC-compressed (literals, 2- and 3-byte back references, overlapping
            copies); all-zero chunks as ZERO blocks
  vzlib     zlib chunks (type 0x80000005)
  vbzip2    bzip2 chunks (type 0x80000006)
  vraw      COPY chunks (type 1) and ZERO chunks (type 2), a COMMENT entry
  vadcpad   as vadc, but every ADC chunk carries one extra byte after its last token (input left once the
            output is full: the next token would write past the block - refused; the probe's A-PAD)

Crafted cases (sector 0 of the decompressed image is a one-sector ADC chunk - the plug-in reads sector 0 when
it opens the image; the rest is the valid image in COPY / ZERO chunks):
  aover     the item's input: ten literal runs of 128 bytes (1290 input bytes) into a 512-byte block - 768
            bytes written past it
  aref      a 4-byte literal, then 3-byte tokens of 67 bytes at offset 1 - the output runs past the block
            through back references (about 22 times the input)
  aback     a 1-byte literal, then a back reference 4096 bytes before the block start, then literals to 512
  atrunc    a literal run of 128 bytes with only 10 bytes of input after it
  ashort    tokens producing 256 bytes of the 512-byte block
  atrunc3   input ending inside a 3-byte token (its offset bytes missing)
  afile     not sector 0: the chunk at sectors 96..111 (inside BIG.TXT, read only when the file is
            extracted) an ADC chunk whose first back reference lies 4096 bytes before the block start

Crafted property list / block table:
  punder    the footer's "size" field is the offset minus 1: the size underflows to SIZE_MAX (malloc(0)
            and a 4 GiB ReadFile before)
  ppast     the property list's offset lies past the footer
  pnodata   a property list without any <data> (no block table at all)
  bhuge     the first chunk a zlib block of 2^31 sectors (1 TiB) covering everything
  binpast   the first zlib chunk's input lies past the end of the file (8 GiB)
  bshortmish a 'mish' record shorter than its fixed header (100 bytes decoded)
  bgap      review 1: no block holds sector 0 (a gap in the table) - a whole unpack must keep the image
  bcopypast review 1: sector 0 a COPY block whose input lies at the end of the file (0 bytes) - refused

  python -I img475.py bigtext <out>   writes the content of BIG.TXT (the probe compares the unpacked file)

Prints what it wrote.
"""

import base64
import bz2
import struct
import sys
import zlib

SECTOR = 2048
DSECT = 512
CHUNK = 16  # DMG sectors per chunk

T_ZERO = 0x00000002
T_COPY = 0x00000001
T_ADC = 0x80000004
T_ZLIB = 0x80000005
T_BZIP2 = 0x80000006
T_COMMENT = 0x7FFFFFFE
T_END = 0xFFFFFFFF

BIG = b"".join(b"Line %05d of the ADC test text, repeated so that the encoder finds matches.\r\n" % i for i in range(260))
BIG += b"=" * 3000 + b"\r\nend\r\n"
TOP = b"TOP"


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
    root, top, big = 20, 21, 22
    nbig = (len(BIG) + SECTOR - 1) // SECTOR
    nsect = big + nbig + 2  # two zero sectors at the end
    img = bytearray(SECTOR * nsect)
    pvd = bytearray(SECTOR)
    pvd[0] = 1
    pvd[1:6] = b"CD001"
    pvd[6] = 1
    pvd[8:40] = b" " * 32
    label = b"TC475"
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


# ---- ADC (Apple Data Compression), the token forms the plug-in decodes (dmg.cpp CADCBlock) ----
def adc_decode(src, outsize):
    out = bytearray()
    i = 0
    while i < len(src) and len(out) < outsize:
        b = src[i]
        if b & 0x80:
            n = (b & 0x7F) + 1
            if i + 1 + n > len(src):
                raise ValueError("truncated literal")
            out += src[i + 1 : i + 1 + n]
            i += 1 + n
        elif b & 0x40:
            if i + 3 > len(src):
                raise ValueError("truncated 3-byte token")
            n = (b & 0x3F) + 4
            ofs = (src[i + 1] << 8) + src[i + 2] + 1
            i += 3
            if ofs > len(out):
                raise ValueError("offset before start")
            for _ in range(n):
                out.append(out[-ofs])
        else:
            if i + 2 > len(src):
                raise ValueError("truncated 2-byte token")
            n = (b >> 2) + 3
            ofs = ((b & 3) << 8) + src[i + 1] + 1
            i += 2
            if ofs > len(out):
                raise ValueError("offset before start")
            for _ in range(n):
                out.append(out[-ofs])
        if len(out) > outsize:
            raise ValueError("output overflow")
    return bytes(out)


def adc_encode(data):
    out = bytearray()
    lit = bytearray()
    last = {}
    i = 0

    def flush():
        while lit:
            n = min(128, len(lit))
            out.append(0x80 | (n - 1))
            out.extend(lit[:n])
            del lit[:n]

    while i < len(data):
        best_n, best_ofs = 0, 0
        # an overlapping run (offset 1)
        if i >= 1:
            n = 0
            while i + n < len(data) and n < 67 and data[i + n] == data[i - 1]:
                n += 1
            if n >= 3:
                best_n, best_ofs = n, 1
        key = data[i : i + 3]
        if len(key) == 3 and key in last:
            j = last[key]
            ofs = i - j
            if ofs <= 65536:
                n = 0
                while i + n < len(data) and n < 67 and data[j + n] == data[i + n]:
                    n += 1
                if n > best_n:
                    best_n, best_ofs = n, ofs
        if len(key) == 3:
            last[key] = i
        if best_n >= 3 and (best_n <= 18 and best_ofs <= 1024 or best_n >= 4):
            flush()
            if best_n <= 18 and best_ofs <= 1024:
                out.append(((best_n - 3) << 2) | ((best_ofs - 1) >> 8))
                out.append((best_ofs - 1) & 0xFF)
            else:
                out.append(0x40 | (best_n - 4))
                out.append((best_ofs - 1) >> 8)
                out.append((best_ofs - 1) & 0xFF)
            for k in range(1, best_n):
                kk = data[i + k : i + k + 3]
                if len(kk) == 3:
                    last[kk] = i + k
            i += best_n
        else:
            lit.append(data[i])
            i += 1
    flush()
    enc = bytes(out)
    if adc_decode(enc, len(data)) != data:
        raise AssertionError("ADC encoder self-check failed")
    return enc


# ---- the DMG container ----
class Chunk:
    def __init__(self, typ, sec, count, payload=b"", in_pos=None, in_size=None):
        self.typ, self.sec, self.count, self.payload = typ, sec, count, payload
        self.in_pos, self.in_size = in_pos, in_size


def mish(chunks, data_offset=0, sector_count=0):
    m = bytearray(0xCC)
    m[0:4] = b"mish"
    m[4:8] = struct.pack(">I", 1)
    m[8:16] = struct.pack(">Q", 0)
    m[16:24] = struct.pack(">Q", sector_count)
    m[24:32] = struct.pack(">Q", data_offset)
    m[32:36] = struct.pack(">I", 0x208)
    m[200:204] = struct.pack(">I", len(chunks) + 1)
    for c in chunks:
        m += struct.pack(">IIQQQQ", c.typ, 0, c.sec, c.count, c.in_pos, c.in_size)
    m += struct.pack(">IIQQQQ", T_END, 0, 0, 0, 0, 0)
    return bytes(m)


def plist_xml(mish_bytes):
    b64 = base64.b64encode(mish_bytes).decode("ascii")
    lines = "\n".join("\t\t\t\t" + b64[k : k + 52] for k in range(0, len(b64), 52))
    x = ('<?xml version="1.0" encoding="UTF-8"?>\n'
         '<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">\n'
         '<plist version="1.0">\n<dict>\n\t<key>resource-fork</key>\n\t<dict>\n\t\t<key>blkx</key>\n\t\t<array>\n'
         '\t\t\t<dict>\n\t\t\t\t<key>Attributes</key>\n\t\t\t\t<string>0x0050</string>\n'
         '\t\t\t\t<key>CFName</key>\n\t\t\t\t<string>disk image (Apple_HFS : 1)</string>\n'
         '\t\t\t\t<key>Data</key>\n\t\t\t\t<data>\n' + lines + '\n\t\t\t\t</data>\n'
         '\t\t\t\t<key>ID</key>\n\t\t\t\t<string>0</string>\n'
         '\t\t\t\t<key>Name</key>\n\t\t\t\t<string>disk image (Apple_HFS : 1)</string>\n'
         '\t\t\t</dict>\n\t\t</array>\n\t</dict>\n</dict>\n</plist>\n')
    return x.encode("ascii")


def footer(plist_ofs, plist_len, size_field=0):
    f = bytearray(512)
    f[0:4] = b"koly"
    f[4:8] = struct.pack(">I", 4)
    f[8:12] = struct.pack(">I", 512)
    f[32:40] = struct.pack(">Q", plist_ofs)  # where dmg.cpp reads the offset (UDIF: DataForkLength)
    f[40:48] = struct.pack(">Q", size_field)  # where dmg.cpp reads the "size" (UDIF: RsrcForkOffset)
    f[0xD8:0xE0] = struct.pack(">Q", plist_ofs)
    f[0xE0:0xE8] = struct.pack(">Q", plist_len)
    return bytes(f)


def build(dst, chunks, plist=None, size_field=None, data_prefix=b""):
    data = bytearray(data_prefix)
    for c in chunks:
        if c.in_pos is None:
            c.in_pos = len(data)
            data += c.payload
        if c.in_size is None:
            c.in_size = len(c.payload)
    if plist is None:
        plist = plist_xml(mish(chunks))
    elif callable(plist):
        plist = plist(chunks)
    ofs = len(data)
    sf = 0 if size_field is None else size_field(ofs)
    blob = bytes(data) + plist + footer(ofs, len(plist), sf)
    open(dst, "wb").write(blob)
    return len(blob)


def chunks_of(img, kind, first=0):
    """the image from DMG sector 'first' on, cut into CHUNK-sector chunks stored as 'kind'"""
    res = []
    nsec = len(img) // DSECT
    s = first
    while s < nsec:
        n = min(CHUNK, nsec - s)
        part = img[s * DSECT : (s + n) * DSECT]
        if part.count(0) == len(part) and kind != "copyall":
            res.append(Chunk(T_ZERO, s, n))
        elif kind in ("copy", "copyall"):
            res.append(Chunk(T_COPY, s, n, part))
        elif kind == "adc":
            res.append(Chunk(T_ADC, s, n, adc_encode(part)))
        elif kind == "adcpad":
            res.append(Chunk(T_ADC, s, n, adc_encode(part) + b"\x00"))
        elif kind == "zlib":
            res.append(Chunk(T_ZLIB, s, n, zlib.compress(part, 9)))
        elif kind == "bzip2":
            res.append(Chunk(T_BZIP2, s, n, bz2.compress(part, 9)))
        else:
            raise ValueError(kind)
        s += n
    return res


def crafted_adc(case):
    if case == "aover":
        return b"".join(bytes([0xFF]) + bytes([0x41 + k]) * 128 for k in range(10))  # 1290 bytes -> 1280
    if case == "aref":
        return bytes([0x83]) + b"ABCD" + bytes([0x7F, 0x00, 0x00]) * 30  # 4 + 30 * 67 = 2014 bytes
    if case == "aback":
        lit = bytes([0x80]) + b"X"
        back = bytes([0x40 | (67 - 4), 0x0F, 0xFF])  # offset 0x0FFF + 1 = 4096 before
        rest = 512 - 1 - 67
        tail = b""
        while rest > 0:
            n = min(128, rest)
            tail += bytes([0x80 | (n - 1)]) + b"Y" * n
            rest -= n
        return lit + back + tail
    if case == "atrunc":
        return bytes([0xFF]) + b"Z" * 10  # claims 128, has 10
    if case == "ashort":
        return (bytes([0xFF]) + b"S" * 128) * 2  # 256 of 512
    if case == "atrunc3":
        return bytes([0x80]) + b"Q" + bytes([0x40])  # a 3-byte token without its offset bytes
    raise ValueError(case)


def main(argv):
    if len(argv) != 3:
        sys.stderr.write(__doc__)
        return 2
    case, dst = argv[1], argv[2]
    if case == "bigtext":
        open(dst, "wb").write(BIG)
        print("bigtext: %d bytes (the content of BIG.TXT)" % len(BIG))
        return 0
    img = inner_iso()
    nsec = len(img) // DSECT
    if case in ("vadc", "vzlib", "vbzip2", "vadcpad"):
        kind = {"vadc": "adc", "vzlib": "zlib", "vbzip2": "bzip2", "vadcpad": "adcpad"}[case]
        ch = chunks_of(img, kind)
        n = build(dst, ch)
        kinds = sorted(set("%08X" % c.typ for c in ch))
        print("%s: %d bytes, %d chunks (types %s), inner image %d sectors of 512" % (case, n, len(ch), ",".join(kinds), nsec))
    elif case == "vraw":
        ch = chunks_of(img, "copy")
        ch.insert(1, Chunk(T_COMMENT, 0, 0, b""))
        n = build(dst, ch)
        print("%s: %d bytes, %d chunks (COPY / ZERO / COMMENT), inner image %d sectors" % (case, n, len(ch), nsec))
    elif case in ("aover", "aref", "aback", "atrunc", "ashort", "atrunc3"):
        bad = Chunk(T_ADC, 0, 1, crafted_adc(case))
        ch = [bad] + chunks_of(img, "copy", first=1)
        n = build(dst, ch)
        print("%s: %d bytes; sector 0 = ADC chunk of %d input bytes for a 512-byte block; rest COPY / ZERO" % (case, n, len(bad.payload)))
    elif case == "afile":
        ch = chunks_of(img, "copy")
        c = [x for x in ch if x.sec == 96][0]
        part = img[96 * DSECT : (96 + CHUNK) * DSECT]
        pay = bytearray([0x80]) + b"X" + bytes([0x40 | (67 - 4), 0x0F, 0xFF])  # 4096 before the block start
        rest = part[68:]
        while rest:
            n = min(128, len(rest))
            pay += bytes([0x80 | (n - 1)]) + rest[:n]
            rest = rest[n:]
        c.typ, c.payload = T_ADC, bytes(pay)
        n = build(dst, ch)
        print("%s: %d bytes; the chunk at sectors 96..111 (inside BIG.TXT) ADC with a back reference 4096 bytes before its start" % (case, n))
    elif case == "bgap":
        ch = chunks_of(img, "copy", first=1)
        n = build(dst, ch)
        print("%s: %d bytes; no block holds sector 0 (the table starts at sector 1) - review 1's xgap" % (case, n))
    elif case == "bcopypast":
        # sector 0 a COPY block whose input starts at the end of the file and holds 0 bytes;
        # the file's length is known only after a first build, so build twice with fresh chunks
        def make(pos):
            ch = chunks_of(img, "copy", first=1)
            return [Chunk(T_COPY, 0, 1, b"", in_pos=pos, in_size=0)] + ch
        n = build(dst, make(0))
        n = build(dst, make(n))
        print("%s: %d bytes; sector 0 a COPY block whose input is the end of the file, 0 bytes - review 1's xcopy" % (case, n))
    elif case == "punder":
        ch = chunks_of(img, "copy")
        n = build(dst, ch, size_field=lambda ofs: ofs - 1)
        print("%s: %d bytes; footer size field = plist offset - 1 (size underflows to SIZE_MAX)" % (case, n))
    elif case == "ppast":
        ch = chunks_of(img, "copy")
        n = build(dst, ch)
        blob = bytearray(open(dst, "rb").read())
        blob[-512 + 32 : -512 + 40] = struct.pack(">Q", len(blob) + 4096)
        open(dst, "wb").write(bytes(blob))
        print("%s: %d bytes; plist offset %d past the end" % (case, n, len(blob) + 4096))
    elif case == "pnodata":
        ch = chunks_of(img, "copy")
        n = build(dst, ch, plist=lambda c: plist_xml(mish(c)).replace(b"<data>", b"<blob>").replace(b"</data>", b"</blob>"))
        print("%s: %d bytes; property list without <data>" % (case, n))
    elif case == "bhuge":
        ch = chunks_of(img, "copy")
        z = zlib.compress(b"\x00" * 4096, 9)
        ch.insert(0, Chunk(T_ZLIB, 0, 1 << 31, z))
        n = build(dst, ch)
        print("%s: %d bytes; first chunk zlib, 2^31 sectors (1 TiB)" % (case, n))
    elif case == "binpast":
        ch = chunks_of(img, "zlib")
        c0 = [c for c in ch if c.typ == T_ZLIB][0]
        c0.in_pos = 1 << 33
        c0.in_size = len(c0.payload)
        n = build(dst, ch)
        print("%s: %d bytes; the zlib chunk at sector %d has its input at 8 GiB (past the file)" % (case, n, c0.sec))
    elif case == "bshortmish":
        ch = chunks_of(img, "copy")
        pl = plist_xml(b"mish" + b"\x00" * 96)
        n = build(dst, ch, plist=pl)
        print("%s: %d bytes; 'mish' record of 100 bytes" % (case, n))
    else:
        sys.stderr.write("unknown case %s\n" % case)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
