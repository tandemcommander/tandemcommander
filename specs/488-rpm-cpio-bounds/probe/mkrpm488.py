# Probe fixture (feature 488): one .rpm or .cpio per probe row - a well-formed RPM package whose
# headers hold entries of every type, crafted variants whose header index points outside its data
# section or declares sizes the file cannot hold, and cpio archives (newc / odc / binary, plain and as
# an rpm payload) with a member whose stored name size is 0.
#
# usage: python -I mkrpm488.py <ROW> <output file>
import gzip
import struct
import sys

MTIME = 1000000000
S_IFREG = 0o100000

# RPM header types
NULL, CHAR, INT8, INT16, INT32, INT64, STRING, BIN, STRING_ARRAY, I18N = range(10)


def pad(n, a):
    return (a - n % a) % a


# ---- cpio --------------------------------------------------------------------------------------
def newc(members, name0=False):
    out = bytearray()
    ino = 100
    for name, data in members + [('TRAILER!!!', b'')]:
        ino += 1
        nb = name.encode('utf-8') + b'\0'
        if name0 and name == 'zero':
            nb = b''
        mode = S_IFREG | 0o644 if name != 'TRAILER!!!' else 0
        fields = [ino, mode, 0, 0, 1, MTIME, len(data), 8, 1, 0, 0, len(nb), 0]
        hdr = b'070701' + b''.join(b'%08X' % f for f in fields)
        out += hdr + nb
        out += b'\0' * pad(len(hdr) + len(nb), 4)
        out += data
        out += b'\0' * pad(len(data), 4)
    out += b'\0' * pad(len(out), 512)
    return bytes(out)


def odc(members, name0=False):
    out = bytearray()
    ino = 100
    for name, data in members + [('TRAILER!!!', b'')]:
        ino += 1
        nb = name.encode('utf-8') + b'\0'
        if name0 and name == 'zero':
            nb = b''
        mode = S_IFREG | 0o644 if name != 'TRAILER!!!' else 0
        hdr = b'070707' + b'%06o' % 8 + b'%06o' % ino + b'%06o' % mode + b'%06o' % 0 + b'%06o' % 0 + \
            b'%06o' % 1 + b'%06o' % 0 + b'%011o' % MTIME + b'%06o' % len(nb) + b'%011o' % len(data)
        out += hdr + nb + data
    out += b'\0' * pad(len(out), 512)
    return bytes(out)


def binary(members, name0=False):
    out = bytearray()
    ino = 100
    for name, data in members + [('TRAILER!!!', b'')]:
        ino += 1
        nb = name.encode('utf-8') + b'\0'
        if name0 and name == 'zero':
            nb = b''
        mode = S_IFREG | 0o644 if name != 'TRAILER!!!' else 0
        hdr = struct.pack('<13H', 0o070707, 8, ino, mode & 0xFFFF, 0, 0, 1, 0,
                          MTIME >> 16, MTIME & 0xFFFF, len(nb), len(data) >> 16, len(data) & 0xFFFF)
        out += hdr + nb + b'\0' * pad(len(nb), 2) + data + b'\0' * pad(len(data), 2)
    # 10240 bytes (cpio -B blocks): the plug-in recognises a binary header only with 512 bytes left after it
    out += b'\0' * pad(len(out), 10240)
    return bytes(out)


# ---- rpm ---------------------------------------------------------------------------------------
def lead(name=b'tc488-1.0-1'):
    b = b'\xed\xab\xee\xdb' + bytes([3, 0]) + struct.pack('>hh', 0, 1) + name.ljust(66, b'\0') + \
        struct.pack('>hh', 1, 5) + b'\0' * 16
    assert len(b) == 96
    return b


class Section:
    """An RPM header: index entries + data section. add() appends a value aligned for its type."""

    def __init__(self):
        self.entries = []
        self.data = bytearray()

    def add(self, tag, typ, value, count=None):
        align = {INT16: 2, INT32: 4, INT64: 8}.get(typ, 1)
        self.data += b'\0' * pad(len(self.data), align)
        off = len(self.data)
        if typ == STRING:
            raw, n = value.encode() + b'\0', 1
        elif typ in (STRING_ARRAY, I18N):
            raw, n = b''.join(v.encode() + b'\0' for v in value), len(value)
        elif typ == INT16:
            raw, n = b''.join(struct.pack('>H', v) for v in value), len(value)
        elif typ == INT32:
            raw, n = b''.join(struct.pack('>I', v) for v in value), len(value)
        elif typ == INT64:
            raw, n = b''.join(struct.pack('>Q', v) for v in value), len(value)
        else:  # CHAR, INT8, BIN, NULL: bytes
            raw, n = bytes(value), len(value)
        if typ == I18N:
            n = len(value)
        self.data += raw
        self.entries.append([tag, typ, off, n if count is None else count])
        return self.entries[-1]

    def raw_entry(self, tag, typ, off, count):
        self.entries.append([tag, typ, off, count])

    def bytes(self, nindex=None, hsize=None, sig=False):
        data = bytes(self.data)
        out = b'\x8e\xad\xe8\x01' + b'\0' * 4 + \
            struct.pack('>II', len(self.entries) if nindex is None else nindex, len(data) if hsize is None else hsize)
        for e in self.entries:
            out += struct.pack('>IIII', *e)
        out += data
        if sig:
            out += b'\0' * pad(len(data), 8)
        return out


def good_sig():
    s = Section()
    s.add(1000, INT32, [4242])                              # RPMSIGTAG_SIZE
    s.add(1004, BIN, bytes(range(16)))                      # RPMSIGTAG_MD5
    return s


def good_main():
    m = Section()
    m.add(1000, STRING, 'tc488')                            # RPMTAG_NAME
    m.add(1001, STRING, '1.0')                              # RPMTAG_VERSION
    m.add(1004, I18N, ['Probe package of feature 488'])     # RPMTAG_SUMMARY
    m.add(1028, INT32, [3, 4])                              # RPMTAG_FILESIZES
    m.add(1030, INT16, [0o100644, 0o100600])                # RPMTAG_FILEMODES
    m.add(5008, INT64, [1234567890123, 7])                  # RPMTAG_LONGFILESIZES
    m.add(1117, STRING_ARRAY, ['a.txt', 'bb.txt', 'ccc'])   # RPMTAG_BASENAMES
    m.add(1131, CHAR, b'xyz')                               # a CHAR entry
    m.add(1132, INT8, b'\x01\x02')                          # an INT8 entry
    m.add(1012, BIN, b'\xaa\xbb\xcc\xdd')                   # BIN, the last 4 bytes of the section
    return m


def payload(cpio):
    return gzip.compress(cpio, compresslevel=0, mtime=0)


GOOD_CPIO = [('a.txt', b'AAA'), ('bb.txt', b'BBBB')]


def rpm(row):
    sig, main = good_sig(), good_main()
    sig_kw, main_kw = {}, {}
    cpio = newc(GOOD_CPIO)
    tgt, kw = (sig, sig_kw) if row.startswith('SIG-') else (main, main_kw)
    kind = row[4:] if row.startswith('SIG-') else row
    n = len(tgt.data)
    if kind == 'OK':
        pass
    elif kind == 'EDGE':
        # boundary controls: a STRING whose NUL is the last byte of the section, a BIN ending at it
        tgt.data += b'END'
        tgt.raw_entry(1133, BIN, n - 1, 4)                  # the last byte before + 'END'
        tgt.data += b'\0'
        tgt.raw_entry(1134, STRING, n, 1)                   # 'END' + its NUL = the last byte
    elif kind == 'STR-FAR':
        tgt.raw_entry(1135, STRING, 0x7FFFFFF0, 1)
    elif kind == 'I64-COUNT':
        tgt.raw_entry(1136, INT64, 0, 0x02000000)
    elif kind == 'I16-WRAP':
        tgt.raw_entry(1137, INT16, 0xFFFFFFFE, 2)
    elif kind == 'BIN-PAST':
        tgt.raw_entry(1138, BIN, n - 4, 64)
    elif kind == 'STR-NONUL':
        tgt.data += b'ZZZZ'
        tgt.raw_entry(1139, STRING, n, 1)
    elif kind == 'ARR-PAST':
        tgt.raw_entry(1140, STRING_ARRAY, n - 4, 50)       # inside 'BIN' bytes, then past the end
    elif kind == 'IDX-HUGE':
        kw['nindex'] = 0xFFFFFFFF
    elif kind == 'SEC-HUGE':
        kw['hsize'] = 0xFFFFFFF0
    elif kind == 'SEC-PAST':
        kw['hsize'] = len(tgt.data) + 1000000               # more than the file holds
    else:
        raise SystemExit('unknown rpm row ' + row)
    return lead() + sig.bytes(sig=True, **sig_kw) + main.bytes(**main_kw) + payload(cpio)


def main():
    row, out = sys.argv[1], sys.argv[2]
    if row.startswith('CPIO-'):
        fmt = row.split('-')[1]
        mk = {'NEWC': newc, 'ODC': odc, 'BIN': binary}[fmt]
        members = [('a.txt', b'AAA')] + ([('zero', b'Z')] if row.endswith('-NAME0') else [])
        data = mk(members, name0=row.endswith('-NAME0'))
    elif row.startswith('RPMCPIO-'):
        members = [('a.txt', b'AAA')] + ([('zero', b'Z')] if row.endswith('-NAME0') else [])
        data = lead() + good_sig().bytes(sig=True) + good_main().bytes() + payload(newc(members, name0=row.endswith('-NAME0')))
    else:
        data = rpm(row)
    with open(out, 'wb') as f:
        f.write(data)


if __name__ == '__main__':
    main()
