"""Feature 506 fixtures: small NTFS, FAT12 (long names) and exFAT disk images written byte by byte
(ordinary files, no admin, no volume touched). Each image holds a deleted folder "top" in its root, with a deleted folder "wrap" and a file "zz.txt";
"wrap" holds the case's deleted items - files and folders whose names, read from the image, are not one
name (a path, a stream, a dots-only name) - and a well-named control file "ok.txt" (the control case also
a well-named folder "okdir"). The Undelete plug-in opens them through Change Directory "del:<image>\\wrap".

    python make_images506.py <out-dir>          writes the images and cases.json
    python make_images506.py --selftest          checks the generator

The NTFS record writers are feature 489's (make_images489.py), the FAT long-name writers feature 114's
(make_images.py); both imported from their probe folders.

Cases (per file system; the items in "wrap" besides ok.txt):
  fbs      file   "..\\..\\tc506_fbs_<fs>.txt"      a restore into <case>\\x\\out wrote <case>\\tc506_fbs_<fs>.txt
  ffs      file   "a/../../../tc506_ffs_<fs>.txt"   the same with '/'
  fcolon   file   "tc506_fc_<fs>:x.txt"             a stream "x.txt" of a file "tc506_fc_<fs>" in the target
  fdots    file   ".."                              the target's parent folder named as the file
  dbs      folder "..\\..\\tc506_dbs_<fs>" + inner.txt   the folder and its file made two folders up
  ddots    folder ".." + tc506_dd_<fs>.txt          the folder's file written into the target's parent
  dsp      folder ".. " + tc506_dsp_<fs>.txt        a dots-and-spaces name
  skipall  two files ("..\\..\\..", "a/../../..")    Skip all on the first: one box, both left out
  cancel   file "..\\..\\tc506_cn_<fs>.txt"          Cancel: nothing restored (ok.txt sorts after it)
  partial  file "a_part.txt" (NTFS only)            its runs hold one of its three clusters: the question
                                                    "recover only part?" answered No - only that file left out
  ok       folder "okdir" + inner.txt               the control: everything restored, no box
  dup      two files ".." (NTFS, exFAT)             a name refused is never numbered: two boxes, no ".. (1)"
                                                    or ".. (2)" in the target (FAT numbers equal deleted
                                                    names itself while it reads the volume)
  fdmg     file, short name only, first byte lost (FAT only): the "Damaged Filename" dialog answered with
           "..\\..\\tc506_dm_fat.txt" and OK - the name typed there is refused like a name read
  ddmg     folder, short name only, first byte lost, + inner.txt (FAT only): the dialog answered with
           "..\\..\\tc506_ddm_fat" and OK
  dmgcancel  folder, short name only, first byte lost (FAT only): the dialog answered Cancel - the
           restore ends (wrap\\ok.txt and zz.txt not written)
  fnul     files "NUL" and "COM1.txt" (review 1 NOTE 1): device names are one name - no box; the restore
           writes them as ordinary files (the target is opened in the "\\\\?\\" form), their data kept

cases.json: per image its name, file system, case, the crafted names, the escape paths (relative to the
case root) a broken restore writes, the button the probe answers the name box with (173 Skip, 174 Skip
all, 2 Cancel), the number of name boxes expected, the files expected in the target (relative path ->
content), the files that must not be there, and the "Damaged Filename" dialogs expected (the text typed,
the button, how many).
"""
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', '..', '489-undelete-disk-structures', 'probe'))
sys.path.insert(0, os.path.join(HERE, '..', '..', '114-undelete-names', 'probe'))
import make_images489 as m  # noqa: E402
import make_images as m114  # noqa: E402

SECTOR = 512
CP = 437  # the OEM code page of the short names written here (ASCII only)


def content(tag):
    s = ('TC506 %s\r\n' % tag).encode('ascii')
    return s + b'.' * (30 + (sum(s) % 19))


# an item: ('file', name, tag) or ('dir', name, [items]); the case's items live in top\wrap, the probe
# restores top's contents (the folder wrap and the control file zz.txt) into <case>\x\out
def cases_for(fs):
    s = fs
    W = 'wrap\\'
    return [
        # case, items, escapes (relative to the case root), pick, boxes, present (relative to out), absent
        ('fbs', [('file', '..\\..\\tc506_fbs_%s.txt' % s, 'fbs')], ['x\\tc506_fbs_%s.txt' % s], 173, 1,
         [W + 'ok.txt', 'zz.txt'], []),
        ('ffs', [('file', 'a/../../../tc506_ffs_%s.txt' % s, 'ffs')], ['x\\tc506_ffs_%s.txt' % s], 173, 1,
         [W + 'ok.txt', 'zz.txt'], []),
        ('fcolon', [('file', 'tc506_fc_%s:x.txt' % s, 'fcolon')], [], 173, 1,
         [W + 'ok.txt', 'zz.txt'], [W + 'tc506_fc_%s' % s]),
        ('fdots', [('file', '..', 'fdots')], [], 173, 1, [W + 'ok.txt', 'zz.txt'], []),
        ('dbs', [('dir', '..\\..\\tc506_dbs_%s' % s, [('file', 'inner.txt', 'dbs-inner')])],
         ['x\\tc506_dbs_%s' % s, 'x\\tc506_dbs_%s\\inner.txt' % s], 173, 1, [W + 'ok.txt', 'zz.txt'], [W + 'inner.txt']),
        # a folder ".." in a folder "..": every level one folder up - the file lands in <case>\x
        ('ddots', [('dir', '..', [('dir', '..', [('file', 'tc506_dd_%s.txt' % s, 'ddots-inner')])])],
         ['x\\tc506_dd_%s.txt' % s], 173, 1, [W + 'ok.txt', 'zz.txt'], ['tc506_dd_%s.txt' % s]),
        ('dsp', [('dir', '.. ', [('file', 'tc506_dsp_%s.txt' % s, 'dsp-inner')])],
         [], 173, 1, [W + 'ok.txt', 'zz.txt'], ['tc506_dsp_%s.txt' % s]),
        ('skipall', [('file', '..\\..\\tc506_sa1_%s.txt' % s, 'sa1'), ('file', 'a/../../../tc506_sa2_%s.txt' % s, 'sa2')],
         ['x\\tc506_sa1_%s.txt' % s, 'x\\tc506_sa2_%s.txt' % s], 174, 1, [W + 'ok.txt', 'zz.txt'], []),
        # Cancel inside wrap ends the whole restore: neither wrap\ok.txt nor the later zz.txt is written
        ('cancel', [('file', '..\\..\\tc506_cn_%s.txt' % s, 'cancel')], ['x\\tc506_cn_%s.txt' % s], 2, 1, [],
         [W + 'ok.txt', 'zz.txt']),
        # found on the way: the partial-recovery question answered No ended the rest of the folder (ok.txt)
        ('partial', [('pfile', 'a_part.txt', 'partial')], [], 173, 0, [W + 'ok.txt', 'zz.txt'], [W + 'a_part.txt']),
        ('ok', [('dir', 'okdir', [('file', 'inner.txt', 'ok-inner')])], [], 173, 0,
         [W + 'ok.txt', W + 'okdir\\inner.txt', 'zz.txt'], []),
        # review 1 S1 (FR-005): two items of one refused name - numbered, both would be restored as ".. (n)"
        ('dup', [('file', '..', 'dup1'), ('file', '..', 'dup2')], [], 173, 2,
         [W + 'ok.txt', 'zz.txt'], [W + '.. (1)', W + '.. (2)']),
        # review 1 S1 (FR-004): the name typed in the Damaged Filename dialog is checked too
        ('fdmg', [('dfile', 'DMGF', 'TXT', 'fdmg')], ['x\\tc506_dm_%s.txt' % s], 173, 1,
         [W + 'ok.txt', 'zz.txt'], []),
        ('ddmg', [('ddir', 'DMGD', [('file', 'inner.txt', 'ddmg-inner')])],
         ['x\\tc506_ddm_%s' % s, 'x\\tc506_ddm_%s\\inner.txt' % s], 173, 1, [W + 'ok.txt', 'zz.txt'],
         [W + 'inner.txt']),
        # review 1 S1 (F4): Cancel in the dialog of a folder ends the restore ('$' sorts before ok.txt)
        ('dmgcancel', [('ddir', 'DMGC', [('file', 'inner.txt', 'dmgc-inner')])], [], 173, 0,
         [], [W + 'ok.txt', 'zz.txt']),
        # review 1 NOTE 1: a deleted "NUL" was feared to go into the null device - measured instead
        ('fnul', [('file', 'NUL', 'nul'), ('file', 'COM1.txt', 'com1')], [], 173, 0,
         [W + 'NUL', W + 'COM1.txt', W + 'ok.txt', 'zz.txt'], []),
    ]


# the "Damaged Filename" dialogs a case expects: case -> (text typed, button: 1 OK / 2 Cancel, count)
DAMAGED = {'fdmg': ('..\\..\\tc506_dm_%s.txt', 1, 1), 'ddmg': ('..\\..\\tc506_ddm_%s', 1, 1),
           'dmgcancel': ('', 2, 1)}
# the file systems a case is made for (default: all three)
CASE_FS = {'partial': ('ntfs',), 'dup': ('ntfs', 'exfat'), 'fdmg': ('fat',), 'ddmg': ('fat',),
           'dmgcancel': ('fat',)}


def expected_files(items, prefix=''):
    """relative path -> content of every well-named file a correct restore writes"""
    out = {}
    for it in items:
        if it[0] == 'file':
            out[prefix + it[1]] = content(it[2]).decode('ascii')
        elif it[0] == 'dir':
            out.update(expected_files(it[2], prefix + it[1] + '\\'))
    return out


def shown_name(it):
    """the name the plug-in lists for an item (a damaged short name: '$' for the lost first byte)"""
    if it[0] == 'dfile':
        return '$' + it[1][1:] + '.' + it[2]
    if it[0] == 'ddir':
        return '$' + it[1][1:]
    return it[1]


def crafted_names(items):
    names = []
    for it in items:
        names.append(shown_name(it))
        if it[0] in ('dir', 'ddir'):
            names += crafted_names(it[2])
    return names


# ================================================================ NTFS
def make_ntfs(items):
    img = bytearray(m.NT_SECTORS * SECTOR)
    bs = bytearray(SECTOR)
    bs[0:3] = b'\xEB\x52\x90'
    bs[3:11] = b'NTFS    '
    struct.pack_into('<HB', bs, 11, SECTOR, m.NT_CLUSTER // SECTOR)
    bs[21] = 0xF8
    struct.pack_into('<HH', bs, 24, 63, 255)
    struct.pack_into('<QQQbxxxbxxxQ', bs, 40, m.NT_SECTORS, m.NT_MFT_LCN, 12, -10, 1, 0x5060506050605060)
    bs[510:512] = b'\x55\xAA'
    img[0:SECTOR] = bs

    mftcl = m.NT_MFT_CLUSTERS
    mftsize = mftcl * m.NT_CLUSTER
    recs = {}
    flags = {}
    recs[0] = [m.nt_resident(0x10, m.nt_si()), m.nt_resident(0x30, m.nt_fn('$MFT', size=mftsize)),
               m.nt_nonresident(0x80, m.nt_run(mftcl, m.NT_MFT_LCN) + b'\0', mftsize, mftcl - 1)]
    flags[0] = (True, False)
    recs[5] = [m.nt_resident(0x10, m.nt_si()), m.nt_resident(0x30, m.nt_fn('.', isdir=True))]
    flags[5] = (True, True)
    bm = bytearray(m.NT_SECTORS * SECTOR // m.NT_CLUSTER // 8)
    for c in range(m.NT_DATA_LCN):
        bm[c // 8] |= 1 << (c % 8)
    recs[6] = [m.nt_resident(0x10, m.nt_si()), m.nt_resident(0x30, m.nt_fn('$Bitmap')), m.nt_resident(0x80, bytes(bm))]
    flags[6] = (True, False)

    nxt = [24]

    def add(it, parent):
        n = nxt[0]
        nxt[0] += 1
        assert n < mftcl * m.NT_CLUSTER // m.NT_REC
        if it[0] == 'file':
            d = content(it[2])
            recs[n] = [m.nt_resident(0x10, m.nt_si()), m.nt_resident(0x30, m.nt_fn(it[1], parent=parent, size=len(d))),
                       m.nt_resident(0x80, d)]
            flags[n] = (False, False)
        elif it[0] == 'pfile':
            # its data runs hold one cluster, its size claims more: the restore asks "recover only part?"
            d = content(it[2])
            lcn = m.NT_DATA_LCN + 1
            img[lcn * m.NT_CLUSTER:lcn * m.NT_CLUSTER + len(d)] = d
            size = 2 * m.NT_CLUSTER + 10
            recs[n] = [m.nt_resident(0x10, m.nt_si()), m.nt_resident(0x30, m.nt_fn(it[1], parent=parent, size=size)),
                       m.nt_nonresident(0x80, m.nt_run(1, lcn) + b'\0', size, 2)]
            flags[n] = (False, False)
        else:
            recs[n] = [m.nt_resident(0x10, m.nt_si()), m.nt_resident(0x30, m.nt_fn(it[1], parent=parent, isdir=True))]
            flags[n] = (False, True)
            for sub in it[2]:
                add(sub, n)

    add(('dir', 'top', items), 5)
    for n, a in recs.items():
        inuse, isdir = flags[n]
        r = m.nt_record(n, a, inuse, isdir, 0)
        m.nt_fixup(r)
        o = m.NT_MFT_LCN * m.NT_CLUSTER + n * m.NT_REC
        img[o:o + m.NT_REC] = r
    return bytes(img)


# ================================================================ FAT12 (long names)
def make_fat(items):
    total = 2880
    rsvd, nfats, fatsz, rootents = 1, 2, 9, 224
    rootsecs = rootents * 32 // SECTOR
    first_data = rsvd + nfats * fatsz + rootsecs
    img = bytearray(total * SECTOR)
    bs = bytearray(SECTOR)
    bs[0:3] = b'\xEB\x3C\x90'
    bs[3:11] = b'MSDOS5.0'
    struct.pack_into('<HBHBHHBHHHII', bs, 11, SECTOR, 1, rsvd, nfats, rootents, total, 0xF0, fatsz, 18, 2, 0, 0)
    struct.pack_into('<BBBI11s8s', bs, 36, 0, 0, 0x29, 0x506506, b'TC506      ', b'FAT12   ')
    bs[510:512] = b'\x55\xAA'
    img[0:SECTOR] = bs
    nxt = [3]
    serial = [0]

    def put_cluster(cl, data):
        off = (first_data + cl - 2) * SECTOR
        assert len(data) <= SECTOR
        img[off:off + len(data)] = data

    def entries_for(it, parent_cl):
        """the deleted entries (long name + short name) naming 'it'; writes its cluster"""
        cl = nxt[0]
        nxt[0] += 1
        serial[0] += 1
        if it[0] in ('dfile', 'ddir'):
            # a short name only (no long name), deleted: its first byte is lost - listed as '$' + the rest
            raw = it[1].ljust(8).encode('ascii') + (it[2] if it[0] == 'dfile' else '').ljust(3).encode('ascii')
            if it[0] == 'dfile':
                d = content(it[3])
                put_cluster(cl, d)
                return [m114.sfn_entry(raw, 0x20, cl, len(d), 0, True)]
            sub = []
            for x in it[2]:
                sub += entries_for(x, cl)
            put_cluster(cl, m114.dot_entries(cl, parent_cl) + b''.join(sub))
            return [m114.sfn_entry(raw, 0x10, cl, 0, 0, True)]
        # a short name whose lost first byte the plug-in finds again (SalFatLostFirstByteCandidates, its
        # first candidate: the first character Windows keeps, upper case; none kept - the character after
        # up to four leading dots), then a unique tail
        kept = [c for c in it[1] if c > ' ' and c != '.']
        if kept:
            first = kept[0].upper()
        else:
            j = 0
            while j < 4 and j < len(it[1]) and it[1][j] == '.':
                j += 1
            first = it[1][j].upper() if j < len(it[1]) else '\0'
        raw = first.encode('ascii') + ('%05d~1' % serial[0]).encode('ascii') + (b'TXT' if it[0] == 'file' else b'   ')
        ents = m114.lfn_entries(m114.u16(it[1]), m114.fat_checksum(raw), True)
        if it[0] == 'file':
            d = content(it[2])
            put_cluster(cl, d)
            ents.append(m114.sfn_entry(raw, 0x20, cl, len(d), 0, True))
        else:
            sub = []
            for s in it[2]:
                sub += entries_for(s, cl)
            put_cluster(cl, m114.dot_entries(cl, parent_cl) + b''.join(sub))
            ents.append(m114.sfn_entry(raw, 0x10, cl, 0, 0, True))
        return ents

    root = [m114.sfn_entry(b'TC506      ', 0x08, 0, 0)]
    root += entries_for(('dir', 'top', items), 0)
    rootoff = (rsvd + nfats * fatsz) * SECTOR
    rb = b''.join(root)
    assert len(rb) <= rootents * 32
    img[rootoff:rootoff + len(rb)] = rb
    fatb = bytearray(fatsz * SECTOR)
    for cl, v in ((0, 0xFF0), (1, 0xFFF)):
        m.fat12_pack(fatb, cl, v)
    for i in range(nfats):
        o = (rsvd + i * fatsz) * SECTOR
        img[o:o + len(fatb)] = fatb
    return bytes(img)


# ================================================================ exFAT
def make_exfat(items):
    bps_exp, spc_exp = 9, 0
    vol_sectors = 8192
    fat_off, fat_len, heap_off = 24, 64, 128
    bpc = (1 << bps_exp) << spc_exp
    clusters = (vol_sectors - heap_off) >> spc_exp
    img = bytearray(vol_sectors * SECTOR)
    bs = bytearray(SECTOR)
    bs[0:3] = b'\xEB\x76\x90'
    bs[3:11] = b'EXFAT   '
    struct.pack_into('<QQIIIIIIHHBBBBB', bs, 64, 0, vol_sectors, fat_off, fat_len, heap_off, clusters, 5,
                     0x506506, 0x0100, 0, bps_exp, spc_exp, 1, 0x80, 0)
    bs[510:512] = b'\x55\xAA'
    img[0:SECTOR] = bs

    def cl_off(cl):
        return heap_off * SECTOR + (cl - 2) * bpc

    fat = {0: 0xFFFFFFF8, 1: 0xFFFFFFFF, 2: 0xFFFFFFFF, 3: 0xFFFFFFFF, 4: 0xFFFFFFFF, 5: 0xFFFFFFFF}
    used = {2, 3, 4, 5}
    bitmap_len = (clusters + 7) // 8
    up = bytearray()
    for c in range(128):
        up += struct.pack('<H', ord(chr(c).upper()) if 'a' <= chr(c) <= 'z' else c)
    upcs = 0
    for b in up:
        upcs = ((((upcs << 31) & 0xFFFFFFFF) | (upcs >> 1)) + b) & 0xFFFFFFFF
    img[cl_off(4):cl_off(4) + len(up)] = up
    nxt = [6]

    def set_for(it):
        cl = nxt[0]
        nxt[0] += 1
        if it[0] == 'file':
            d = content(it[2])
            img[cl_off(cl):cl_off(cl) + len(d)] = d
            return m.exfat_file_set(it[1], cl, len(d), True)
        sub = b''.join(set_for(s) for s in it[2])
        assert len(sub) <= bpc
        img[cl_off(cl):cl_off(cl) + len(sub)] = sub
        return m.exfat_file_set(it[1], cl, bpc, True, attr=0x10)

    root = bytearray()
    label = [ord(c) for c in 'TC506']
    root += struct.pack('<BB11H8s', 0x83, len(label), *(label + [0] * (11 - len(label))), b'\0' * 8)
    root += struct.pack('<BB18sIQ', 0x81, 0, b'\0' * 18, 2, bitmap_len)
    root += struct.pack('<B3sI12sIQ', 0x82, b'\0' * 3, upcs, b'\0' * 12, 4, len(up))
    root += set_for(('dir', 'top', items))
    assert len(root) <= bpc
    img[cl_off(5):cl_off(5) + len(root)] = root
    bm = bytearray(bitmap_len)
    for c in used:
        bm[(c - 2) // 8] |= 1 << ((c - 2) % 8)
    img[cl_off(2):cl_off(2) + len(bm)] = bm
    fb = bytearray(fat_len * SECTOR)
    for c, v in fat.items():
        struct.pack_into('<I', fb, c * 4, v)
    img[fat_off * SECTOR:fat_off * SECTOR + len(fb)] = fb
    return bytes(img)


# boxes other than the name box a case expects: case -> (regex of the box text, button answered, count)
OTHER_BOXES = {'partial': ('could not be entirely recovered', 7, 1)}

MAKERS = {'ntfs': make_ntfs, 'fat': make_fat, 'exfat': make_exfat}


def all_cases():
    for fs in ('ntfs', 'fat', 'exfat'):
        for case, crafted, escapes, pick, boxes, present, absent in cases_for(fs):
            if fs not in CASE_FS.get(case, (fs,)):
                continue  # partial: the question comes from the restore, the same on every file system
            items = [('dir', 'wrap', list(crafted) + [('file', 'ok.txt', 'ok-' + fs)]), ('file', 'zz.txt', 'zz-' + fs)]
            yield fs, case, items, escapes, pick, boxes, present, absent


def damaged_for(case, fs):
    text, pick, count = DAMAGED.get(case, ('', 0, 0))
    return {'text': text % fs if '%s' in text else text, 'pick': pick, 'count': count}


def main_(out):
    os.makedirs(out, exist_ok=True)
    cases = []
    for fs, case, items, escapes, pick, boxes, present, absent in all_cases():
        img = MAKERS[fs](items)
        name = '%s-%s.img' % (fs, case)
        with open(os.path.join(out, name), 'wb') as f:
            f.write(img)
        exp = expected_files(items)
        cases.append({'image': name, 'fs': fs, 'case': case, 'names': crafted_names(items[0][2][:-1]), 'escapes': escapes,
                      'pick': pick, 'boxes': boxes,
                      'present': {k: exp[k] for k in present},
                      'absent': absent,
                      'other': dict(zip(('rx', 'pick', 'count'), OTHER_BOXES.get(case, ('', 0, 0)))),
                      'damaged': damaged_for(case, fs)})
    with open(os.path.join(out, 'cases.json'), 'w', encoding='ascii') as f:
        json.dump(cases, f, indent=1)
    print('%d images' % len(cases))


def selftest():
    n = 0
    for fs, case, items, escapes, pick, boxes, present, absent in all_cases():
        img = MAKERS[fs](items)
        exp = expected_files(items)
        assert all(k in exp for k in present), (fs, case, present)
        for name in crafted_names(items):
            if name.startswith('$'):
                # a damaged short name: the rest of it is in the image (8.3, space padded)
                assert name[1:].split('.')[0].encode('ascii') in img, (fs, case, name)
                continue
            # exFAT stores a name in entries of 15 units, FAT long names in pieces of 5, 6 and 2
            part = {'ntfs': name, 'exfat': name[:15], 'fat': name[:5]}[fs]
            assert part.encode('utf-16-le') in img, (fs, case, name)
        n += 1
    print('selftest OK (%d images)' % n)


if __name__ == '__main__':
    if len(sys.argv) > 1 and sys.argv[1] == '--selftest':
        selftest()
    elif len(sys.argv) > 1:
        main_(sys.argv[1])
    else:
        print(__doc__)
