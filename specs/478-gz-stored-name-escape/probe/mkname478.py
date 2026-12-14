# Probe fixture of the backlog item tar-a-gz-stored-name-with-dotdot-is-extracted-outside-target:
# writes one archive per probe row - a .gz whose header stores a crafted original name (FNAME),
# a tar (Python's tarfile) or a newc cpio whose member names hold ':', a trailing dot, a device
# name or a character Windows refuses.
# Usage: python -I mkname478.py <ROW> <out>. Pure ASCII.
import io
import struct
import sys
import tarfile
import zlib

MTIME = 1000000000


def gz(stored, data):
    # RFC 1952 by hand: Python's gzip module writes only os.path.basename of its name
    co = zlib.compressobj(9, zlib.DEFLATED, -15)
    body = co.compress(data) + co.flush()
    hdr = b'\x1f\x8b\x08' + bytes([0x08 if stored is not None else 0]) + struct.pack('<I', MTIME) + b'\x00\xff'
    if stored is not None:
        hdr += stored + b'\x00'
    return hdr + body + struct.pack('<II', zlib.crc32(data) & 0xffffffff, len(data) & 0xffffffff)


def add(tf, name, data):
    ti = tarfile.TarInfo(name)
    ti.size = len(data)
    ti.mtime = MTIME
    ti.mode = 0o644
    tf.addfile(ti, io.BytesIO(data))


def link(tf, name, target):
    ti = tarfile.TarInfo(name)
    ti.type = tarfile.LNKTYPE
    ti.linkname = target
    ti.mtime = MTIME
    ti.mode = 0o644
    tf.addfile(ti)


def pad(n, a):
    return (a - n % a) % a


def newc(members):
    out = bytearray()
    ino = 100
    for name, mode, data in members + [('TRAILER!!!', 0, b'')]:
        ino += 1
        nb = name.encode('utf-8') + b'\0'
        fields = [0 if name == 'TRAILER!!!' else ino, mode, 0, 0, 1, MTIME, len(data), 8, 1, 0, 0, len(nb), 0]
        hdr = b'070701' + b''.join(b'%08X' % f for f in fields)
        out += hdr + nb
        out += b'\0' * pad(len(hdr) + len(nb), 4)
        out += data
        out += b'\0' * pad(len(data), 4)
    out += b'\0' * pad(len(out), 512)
    return bytes(out)


TAR_NAMES = [
    ('a.txt', b'A'),
    ('a.txt:hid', b'H'),       # an NTFS stream of a.txt
    ('t.txt.', b'T'),          # Windows drops the trailing dot: t.txt
    ('CON', b'C'),             # a device name
    ('nul.txt', b'N'),         # a device name with an extension
    ('q?.txt', b'Q'),          # a character Windows refuses
    ('d./x.txt', b'X'),        # a folder with a trailing dot
]


def deep(comp):
    # review 1: a ustar name filling both fields - prefix 38 x "xxx/" + "xxx" = 155 bytes, name
    # 23 x "xxx/" + "f.txt" = 97 bytes; "aux" becomes "_aux" in all 62 folders (folder part > 255 bytes)
    return '/'.join([comp] * 39) + '/' + '/'.join([comp] * 23) + '/f.txt'


def main():
    row, out = sys.argv[1], sys.argv[2]
    if row.startswith('GZ-BS'):
        data = gz(b'..\\..\\esc478.txt', b'G')
    elif row.startswith('GZ-MIX'):
        data = gz(b'up/..\\..\\esc478.txt', b'G')     # the '/' part is dropped already, the '\' part not
    elif row.startswith('GZ-DEV'):
        data = gz(b'Con.txt.', b'G')
    elif row.startswith('GZ-DOTDOT'):
        data = gz(b'..', b'G')
    elif row.startswith('GZ-EMPTY'):
        data = gz(b'dir/', b'G')
    elif row.startswith('GZ-PLAIN'):
        data = gz(b'plain478.txt', b'G')               # a safe stored name stays as stored
    elif row.startswith('GZ-NONAME') or row.startswith('GZ-DOTARC'):
        data = gz(None, b'G')                          # no stored name: the archive's own name
    elif row.startswith('TAR-NAMES'):
        buf = io.BytesIO()
        with tarfile.open(fileobj=buf, mode='w', format=tarfile.USTAR_FORMAT) as tf:
            for n, d in TAR_NAMES:
                add(tf, n, d)
        data = buf.getvalue()
    elif row.startswith('TAR-LINK'):
        buf = io.BytesIO()
        with tarfile.open(fileobj=buf, mode='w', format=tarfile.USTAR_FORMAT) as tf:
            add(tf, 'c:x.txt', b'L')
            link(tf, 'b.txt', 'c:x.txt')               # the link names the member by its stored name
        data = buf.getvalue()
    elif row.startswith('DEEP-AUX') or row.startswith('DEEP-ABC'):
        buf = io.BytesIO()
        with tarfile.open(fileobj=buf, mode='w', format=tarfile.USTAR_FORMAT) as tf:
            add(tf, 'ok.txt', b'O')
            add(tf, deep('aux' if row.startswith('DEEP-AUX') else 'abc'), b'D')
        data = buf.getvalue()
    elif row.startswith('CPIO-NAMES'):
        data = newc([('a.txt', 0o100644, b'A'), ('a.txt:hid', 0o100644, b'H'), ('t.txt.', 0o100644, b'T')])
    else:
        raise SystemExit('unknown row ' + row)
    with open(out, 'wb') as f:
        f.write(data)


main()
