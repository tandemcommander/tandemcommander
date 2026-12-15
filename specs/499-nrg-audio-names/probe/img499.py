"""Feature 499: NRG (Nero) images whose CD-Text labels are unsafe or not UTF-8, for nrg499_probe.ps1.

  python -I img499.py <kind> <out.nrg>

The layout of feature 350's img350.py (kind ok): two audio tracks of 10 raw sectors (silence), then
the chunks CUEX (16 bytes of header, 16 bytes a track), DAOX (0x16 bytes of header, 0x2A bytes a
track), CDTX, SINF (one session of two tracks), END!, and the footer "NER5" + the chunks' offset.
The CDTX chunk holds raw CD-Text packs, as nrg.cpp reads them (salnrgcdtext.h): 18 bytes a pack - a
4-byte header (pack type 0x80 = title), 12 text bytes and a 2-byte CRC (zeros here - the reader does
not check it); the text is the album title and one title per track, each 0-terminated.

Kinds (album title; track 1 title; track 2 title):
  plain   "Album"; "One"; "Two"                         control: "01 One", "02 Two"
  bslash  "Album"; "..\\..\\X"; "a:b|c"                 "01 .._.._X", "02 a_b_c" (before: as stored)
  latin1  "Album"; "Caf\\xE9"; "na\\xEFve."              "01 Caf\\u00E9", "02 na\\u00EFve_" (ISO 8859-1, CD-Text's
                                                         default; before: invalid UTF-8)
  utf8    "Album"; "Caf\\xC3\\xA9" (valid UTF-8); "x"    "01 Caf\\u00E9" kept byte for byte, "02 x"
  cp1252  "Album"; "Don\\x92t"; "\\x93x\\x94"           review 1: 0x80..0x9F as windows-1252 - "01 Don\\u2019t",
                                                         "02 \\u201Cx\\u201D" (before: invalid UTF-8)
  empty   "Album"; ""; "con"                            "Audio Track 01", "02 con" (a safe name as it is)
"""
import struct
import sys

RAW = 2352

KINDS = {
    "plain": [b"Album", b"One", b"Two"],
    "bslash": [b"Album", b"..\\..\\X", b"a:b|c"],
    "latin1": [b"Album", b"Caf\xe9", b"na\xefve."],
    "utf8": [b"Album", b"Caf\xc3\xa9", b"x"],
    "empty": [b"Album", b"", b"con"],
    "cp1252": [b"Album", b"Don\x92t", b"\x93x\x94"],
}


def chunk(cid, body):
    return cid + struct.pack(">I", len(body)) + body


def cdtx(labels):
    text = b"".join(l + b"\x00" for l in labels)
    if len(text) % 12:
        text += bytes(12 - len(text) % 12)
    body = b""
    for i in range(0, len(text), 12):
        body += bytes([0x80, 0, i // 12, 0]) + text[i:i + 12] + bytes(2)
    return body


def main(argv):
    if len(argv) != 2 or argv[0] not in KINDS:
        print(__doc__)
        return 2
    kind, dst = argv
    tracks = [(0, 10 * RAW), (10 * RAW, 20 * RAW)]
    data = bytes(20 * RAW)
    cuex = bytes(16) + b"".join(bytes(4) + struct.pack(">I", 0) + bytes(8) for _ in tracks)
    daox = bytearray(0x16)
    daox[0x14] = 1
    daox[0x15] = len(tracks)
    for start, end in tracks:
        t = bytearray(0x2A)
        t[0x0C:0x0E] = struct.pack(">H", RAW)
        t[0x0E] = 0x07
        t[0x1A:0x22] = struct.pack(">Q", start)
        t[0x22:0x2A] = struct.pack(">Q", end)
        daox += t
    sinf = struct.pack(">I", len(tracks))
    chunks = (chunk(b"CUEX", cuex) + chunk(b"DAOX", bytes(daox)) + chunk(b"CDTX", cdtx(KINDS[kind])) +
              chunk(b"SINF", sinf) + chunk(b"END!", b""))
    img = data + chunks + b"NER5" + struct.pack(">Q", len(data))
    with open(dst, "wb") as f:
        f.write(img)
    print("%s: %d bytes, labels %s" % (kind, len(img), " / ".join(repr(l) for l in KINDS[kind])))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
