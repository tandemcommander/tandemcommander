"""Feature 491 fixtures: small NTFS disk images (ordinary files, no admin, no volume touched), each
with ONE deleted file "ntthird.txt" that carries its unnamed data stream, one or two named streams
whose names come from the image, and a well-named stream "Zone.Identifier" after them. The Undelete
plug-in opens them through Change Directory "del:<image>\\{All Deleted Files}".

    python make_images491.py <out-dir>          writes the images and cases.json
    python make_images491.py --selftest          checks the generator

The image layout and the record writers are feature 489's (make_images489.py, imported from
specs/489-undelete-disk-structures/probe).

Cases (the crafted stream's name):
  bs       "\\..\\..\\tc491_esc_bs.txt"   a restore wrote <target>\\..\\tc491_esc_bs.txt, F3 wrote
                                          %TEMP%\\tc491_esc_bs.txt (two folders up from the copy)
  fs       "/../../tc491_esc_fs.txt"      the same with '/'
  colon    ":$DATA"                       "<name>::$DATA" is the unnamed stream: the stream's data
                                          replaced the file's own data
  dots     ".. "                          a name of dots and spaces: a real stream name (every write
                                          opens the extended-length form of "<file>:.. "), restored
                                          without a box
  ok       none                           only the well-named stream (the control: it is restored)
  skipall  two crafted names              answered Skip all on the first: one box, both left out
  cancel   one crafted name               answered Cancel: nothing of the file written, no viewer
  only     one crafted name, no own data  after Skip nothing is written, F3 opens no viewer

cases.json: per image its name, the case, the crafted names, the escape file names a broken copy
writes, the button the probe answers the stream box with, the boxes, file and viewer it expects, the
content of the file's own data, of the well-named stream and of the crafted stream.
"""
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', '489-undelete-disk-structures', 'probe'))
import make_images489 as m  # noqa: E402

# (case, crafted stream names, escape file names, own data, button answered, boxes expected,
#  restored file expected, viewer expected)
CASES = [
    ('bs', ['\\..\\..\\tc491_esc_bs.txt'], ['tc491_esc_bs.txt'], True, 173, 1, True, True),
    ('fs', ['/../../tc491_esc_fs.txt'], ['tc491_esc_fs.txt'], True, 173, 1, True, True),
    ('colon', [':$DATA'], [], True, 173, 1, True, True),
    # review 1 of 491: a name only of dots and spaces stays a stream of the file - restored, no box
    ('dots', ['.. '], [], True, 173, 0, True, True),
    ('ok', [], [], True, 173, 0, True, True),
    # Skip all on the first of two crafted streams: the second is skipped without a box
    ('skipall', ['\\..\\..\\tc491_esc_sa1.txt', '/../../tc491_esc_sa2.txt'], ['tc491_esc_sa1.txt', 'tc491_esc_sa2.txt'],
     True, 174, 1, True, True),
    # Cancel: nothing of the file is written, F3 opens no viewer
    ('cancel', ['\\..\\..\\tc491_esc_cn.txt'], ['tc491_esc_cn.txt'], True, 2, 1, False, False),
    # a record whose only stream is a crafted one: after Skip nothing is written, F3 opens no viewer
    ('only', ['\\..\\..\\tc491_esc_only.txt'], ['tc491_esc_only.txt'], False, 173, 1, False, False),
]


def content(tag):
    s = ('TC491 %s\r\n' % tag).encode('ascii')
    return s + b'.' * (30 + (sum(s) % 17))


def make_image(bad_names, with_main=True):
    img = bytearray(m.NT_SECTORS * m.SECTOR)
    bs = bytearray(m.SECTOR)
    bs[0:3] = b'\xEB\x52\x90'
    bs[3:11] = b'NTFS    '
    struct.pack_into('<HB', bs, 11, m.SECTOR, m.NT_CLUSTER // m.SECTOR)
    bs[21] = 0xF8
    struct.pack_into('<HH', bs, 24, 63, 255)
    struct.pack_into('<QQQbxxxbxxxQ', bs, 40, m.NT_SECTORS, m.NT_MFT_LCN, 12, -10, 1, 0x4891489148914891)
    bs[510:512] = b'\x55\xAA'
    img[0:m.SECTOR] = bs

    mftcl = m.NT_MFT_CLUSTERS
    mftsize = mftcl * m.NT_CLUSTER
    recs = {}
    flags = {}
    recs[0] = [m.nt_resident(0x10, m.nt_si()), m.nt_resident(0x30, m.nt_fn('$MFT', size=mftsize)),
               m.nt_nonresident(0x80, m.nt_run(mftcl, m.NT_MFT_LCN) + b'\0', mftsize, mftcl - 1)]
    flags[0] = (True, False)
    recs[5] = [m.nt_resident(0x10, m.nt_si()), m.nt_resident(0x30, m.nt_fn('.', isdir=True))]
    flags[5] = (True, True)
    bm = bytearray(m.NT_SECTORS * m.SECTOR // m.NT_CLUSTER // 8)
    for c in range(m.NT_DATA_LCN):
        bm[c // 8] |= 1 << (c % 8)
    recs[6] = [m.nt_resident(0x10, m.nt_si()), m.nt_resident(0x30, m.nt_fn('$Bitmap')), m.nt_resident(0x80, bytes(bm))]
    flags[6] = (True, False)

    main = content('main')
    good = content('zone')
    bad = content('crafted')
    attrs = [m.nt_resident(0x10, m.nt_si()), m.nt_resident(0x30, m.nt_fn('ntthird.txt', size=len(main)))]
    if with_main:
        attrs.append(m.nt_resident(0x80, main))
    for i, bad_name in enumerate(bad_names):
        attrs.append(m.nt_resident(0x80, bad + bytes([0x30 + i]), name=bad_name))
    if with_main:
        attrs.append(m.nt_resident(0x80, good, name='Zone.Identifier'))
    recs[26] = attrs
    flags[26] = (False, False)

    for n, a in recs.items():
        inuse, isdir = flags[n]
        r = m.nt_record(n, a, inuse, isdir, 0)
        m.nt_fixup(r)
        o = m.NT_MFT_LCN * m.NT_CLUSTER + n * m.NT_REC
        img[o:o + m.NT_REC] = r
    return bytes(img), main, good, bad


def main_(out):
    os.makedirs(out, exist_ok=True)
    cases = []
    for case, bads, escs, with_main, pick, boxes, restored, viewer in CASES:
        img, main, good, bad = make_image(bads, with_main)
        name = 'ntfs-%s.img' % case
        with open(os.path.join(out, name), 'wb') as f:
            f.write(img)
        kept = bads if boxes == 0 else []  # crafted-looking names that are usable: restored as streams
        cases.append({'image': name, 'case': case, 'streams': bads, 'kept': kept, 'escapes': escs, 'pick': pick,
                      'boxes': boxes, 'restored': restored, 'viewer': viewer,
                      'main': main.decode('ascii'), 'good': good.decode('ascii'), 'bad': bad.decode('ascii')})
    with open(os.path.join(out, 'cases.json'), 'w', encoding='ascii') as f:
        json.dump(cases, f, indent=1)
    print('%d images' % len(cases))


def selftest():
    for case, bads, escs, with_main, pick, boxes, restored, viewer in CASES:
        img, main, good, bad = make_image(bads, with_main)
        assert len(img) == m.NT_SECTORS * m.SECTOR
        o = m.NT_MFT_LCN * m.NT_CLUSTER + 26 * m.NT_REC
        assert img[o:o + 4] == b'FILE'
        rec = bytearray(img[o:o + m.NT_REC])
        for i in range(m.NT_REC // m.SECTOR):  # undo the fixup: the last 2 bytes of each sector
            end = (i + 1) * m.SECTOR - 2
            rec[end:end + 2] = rec[0x32 + 2 * i:0x34 + 2 * i]
        for b in bads:
            assert b.encode('utf-16-le') in rec
    print('selftest OK')


if __name__ == '__main__':
    if len(sys.argv) > 1 and sys.argv[1] == '--selftest':
        selftest()
    elif len(sys.argv) > 1:
        main_(sys.argv[1])
    else:
        print(__doc__)
