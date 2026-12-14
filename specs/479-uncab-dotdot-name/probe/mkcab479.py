# SPDX-FileCopyrightText: 2026 Pavel Stupka
# SPDX-License-Identifier: GPL-2.0-or-later
"""Writes small uncompressed cabinets (MS-CAB, one folder, typeCompress 0) whose
entry names and next-cabinet names are stored byte for byte as given - the
fixture of the UnCAB unsafe-name probe. Built on specs/381-uncab-wtf8-name/probe/cab381.py
(Python has no CAB writer; makecab does not let the caller choose the stored names).

Usage: python -I mkcab479.py <case> <out folder>
  dotdot  "..\\..\\esc.txt", "sub\\..\\..\\up.txt", "c.txt"   -> dotdot.cab
  stream  "a.txt", "a.txt:s", "c.txt"                          -> stream.cab
  drive   "C:\\drv.txt", "\\root.txt", "c.txt"                  -> drive.cab
  dev     "CON", "x\\nul.txt", "t.txt.", "c.txt"               -> dev.cab
  next    first.cab names its next cabinet "..\\evil.cab" (disk "D2"), holds "c.txt";
          evil.cab (a valid second cabinet of the set, iCabinet 1) holds "evil.txt"
  nextok  first.cab names its next cabinet "second.cab" (disk "D2"), holds "c.txt";
          second.cab holds "s.txt" - the control of a working set
  nextdisk first.cab names its next cabinet "second.cab", disk "..\\D2"; second.cab holds "s.txt"
Prints one line per written cabinet: its name, size and every stored name in hex.
"""
import os
import struct
import sys

A_ARCH = 0x20
CFHDR_PREV = 0x0001
CFHDR_NEXT = 0x0002
SET_ID = 0x4790


def checksum(data, seed):
    # the MS-CAB CFDATA checksum (as libmspack's cabd_checksum computes it)
    ul = seed
    n = len(data) // 4
    for i in range(n):
        ul ^= struct.unpack_from('<I', data, i * 4)[0]
    rest = data[n * 4:]
    ul2 = 0
    if len(rest) == 3:
        ul2 = (rest[0] << 16) | (rest[1] << 8) | rest[2]
    elif len(rest) == 2:
        ul2 = (rest[0] << 8) | rest[1]
    elif len(rest) == 1:
        ul2 = rest[0]
    return (ul ^ ul2) & 0xFFFFFFFF


def build(entries, icab=0, prev=None, nxt=None):
    # entries: list of (name bytes, attribs, content bytes); prev / nxt: (cabinet bytes, disk bytes)
    flags = 0
    names = b''
    if prev is not None:
        flags |= CFHDR_PREV
        names += prev[0] + b'\0' + prev[1] + b'\0'
    if nxt is not None:
        flags |= CFHDR_NEXT
        names += nxt[0] + b'\0' + nxt[1] + b'\0'
    hdr_len = 36 + len(names)
    folder_len = 8
    files = b''
    stream = b''
    for name, attr, data in entries:
        date = ((2026 - 1980) << 9) | (12 << 5) | 14
        time = (12 << 11)
        files += struct.pack('<IIHHHH', len(data), len(stream), 0, date, time, attr) + name + b'\0'
        stream += data
    coff_files = hdr_len + folder_len
    coff_data = coff_files + len(files)
    sizes = struct.pack('<HH', len(stream), len(stream))
    csum = checksum(sizes, checksum(stream, 0))
    cfdata = struct.pack('<I', csum) + sizes + stream
    total = coff_data + len(cfdata)
    header = b'MSCF' + struct.pack('<IIIIIBBHHHHH', 0, total, 0, coff_files, 0, 3, 1, 1, len(entries), flags, SET_ID, icab)
    header += names
    folder = struct.pack('<IHH', coff_data, 1, 0)
    out = header + folder + files + cfdata
    assert len(out) == total and len(header) == hdr_len
    return out


def plain(*names):
    return [(n, A_ARCH, ('<' + n.decode('latin-1') + '>').encode('ascii', 'replace')) for n in names]


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    case, folder = sys.argv[1], sys.argv[2]
    cabs = []
    if case == 'dotdot':
        cabs.append(('dotdot.cab', plain(b'..\\..\\esc.txt', b'sub\\..\\..\\up.txt', b'c.txt'), {}))
    elif case == 'stream':
        cabs.append(('stream.cab', plain(b'a.txt', b'a.txt:s', b'c.txt'), {}))
    elif case == 'drive':
        cabs.append(('drive.cab', plain(b'C:\\drv.txt', b'\\root.txt', b'c.txt'), {}))
    elif case == 'dev':
        cabs.append(('dev.cab', plain(b'CON', b'x\\nul.txt', b't.txt.', b'c.txt'), {}))
    elif case in ('next', 'nextok', 'nextdisk'):
        second = {'next': b'..\\evil.cab', 'nextok': b'second.cab', 'nextdisk': b'second.cab'}[case]
        disk = b'..\\D2' if case == 'nextdisk' else b'D2'
        inner = b'evil.txt' if case == 'next' else b's.txt'
        cabs.append(('first.cab', plain(b'c.txt'), {'nxt': (second, disk)}))
        # the second cabinet lies where the name points (relative to first.cab's folder)
        cabs.append((second.decode('ascii'), plain(inner), {'icab': 1, 'prev': (b'first.cab', b'D1')}))
    else:
        print(__doc__)
        return 2
    for name, entries, kw in cabs:
        data = build(entries, **kw)
        path = os.path.normpath(os.path.join(folder, name))
        with open(path, 'wb') as f:
            f.write(data)
        print('%s: %d bytes, names %s' % (name, len(data), ', '.join(e[0].hex() for e in entries)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
