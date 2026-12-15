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
  dots     ".. "                          a name of dots and spaces (trimmed by Windows)
  ok       none                           only the well-named stream (the control: it is restored)

cases.json: per image its name, the case, the escape file name a broken copy writes, the content
of the file's own data, of the well-named stream and of the crafted stream.
"""
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', '489-undelete-disk-structures', 'probe'))
import make_images489 as m  # noqa: E402

CASES = [
    ('bs', '\\..\\..\\tc491_esc_bs.txt', 'tc491_esc_bs.txt'),
    ('fs', '/../../tc491_esc_fs.txt', 'tc491_esc_fs.txt'),
    ('colon', ':$DATA', ''),
    ('dots', '.. ', ''),
    ('ok', None, ''),
]


def content(tag):
    s = ('TC491 %s\r\n' % tag).encode('ascii')
    return s + b'.' * (30 + (sum(s) % 17))


def make_image(bad_name):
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
    attrs = [m.nt_resident(0x10, m.nt_si()), m.nt_resident(0x30, m.nt_fn('ntthird.txt', size=len(main))),
             m.nt_resident(0x80, main)]
    if bad_name is not None:
        attrs.append(m.nt_resident(0x80, bad, name=bad_name))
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
    for case, bad_name, esc in CASES:
        img, main, good, bad = make_image(bad_name)
        name = 'ntfs-%s.img' % case
        with open(os.path.join(out, name), 'wb') as f:
            f.write(img)
        cases.append({'image': name, 'case': case, 'stream': bad_name, 'escape': esc,
                      'main': main.decode('ascii'), 'good': good.decode('ascii'), 'bad': bad.decode('ascii')})
    with open(os.path.join(out, 'cases.json'), 'w', encoding='ascii') as f:
        json.dump(cases, f, indent=1)
    print('%d images' % len(cases))


def selftest():
    for case, bad_name, esc in CASES:
        img, main, good, bad = make_image(bad_name)
        assert len(img) == m.NT_SECTORS * m.SECTOR
        o = m.NT_MFT_LCN * m.NT_CLUSTER + 26 * m.NT_REC
        assert img[o:o + 4] == b'FILE'
        if bad_name:
            assert bad_name.encode('utf-16-le') in img[o:o + m.NT_REC]
    print('selftest OK')


if __name__ == '__main__':
    if len(sys.argv) > 1 and sys.argv[1] == '--selftest':
        selftest()
    elif len(sys.argv) > 1:
        main_(sys.argv[1])
    else:
        print(__doc__)
