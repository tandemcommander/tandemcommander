"""Feature 489 fixtures: small NTFS, FAT12 and exFAT disk images written byte by byte (no admin,
no formatter, no volume touched - the images are ordinary files), each with a few deleted files,
plus mutated copies in which one on-disk value is out of range. The Undelete plug-in opens them
through Change Directory "del:<image>\\{All Deleted Files}".

    python make_images489.py <out-dir>          writes the images and cases.json
    python make_images489.py --selftest          checks the generators

cases.json lists every image: its name, the file system, what was mutated, and the deleted
files a correct listing + restore of the well-formed images gives (name and content).

Mutations (one value each; the well-formed image is the base):
  NTFS   base-huge     a deleted record's BaseRecord = 0x7FFFFFF0 (MFT[] indexed past its end)
         attr-len0     an attribute Length of 0 (the walk never advanced)
         runs-off      DataRunsOffset > Length (Length - offset wrapped to ~4 GB, copied)
         resident-len  a resident AttrLength of 0x7FFFFF00 (copied from the 1 KB record)
         usa-off       UpdateOffset 0xFFF0 (the fixup read and wrote outside the record)
         name-off      a $DATA NameOffset 0xFFF0 with NameLength 20
         fname-len     $FILE_NAME length 255 in a 0x50-byte value
         parent-huge   a $FILE_NAME ParentDir of 0x7FFFFFF0 (MFT[] read past its end)
         first-off     FirstAttrOffset 0x3F8 (the attribute header past the record)
         cpmr-neg      boot ClustersPerMFTRecord = -128 (1 << 128)
         cpmr-pos      boot ClustersPerMFTRecord = 127 (a 508 KB record, 64 KB buffer)
         mft-empty     the $MFT stream's size 0 (an array of 0 items, item 0 written)
         mix-kind      a resident $DATA followed by a non-resident one of the same stream
         cu-255        CompressionUnit 255 on a compressed non-resident stream
         mark-dag      98 directories, each named in the next two (a lattice); probed with "Show empty
                       directories" off (review 3 of 489)
         runs-wide     a data run header 0x9F (15 length bytes, 9 offset bytes)
  FAT12  fat2          a well-formed volume of 680 clusters whose 2-sector FAT holds exactly 682
                       entries (the loader wrote one entry past the array)
         fat-small     a 1-sector FAT for 2847 clusters (FAT[] indexed past its end)
         totsec-low    total sectors below the reserved + FAT + root area (data sectors underflow)
         dir-cycle     an existing subdirectory whose FAT chain points to itself
         dir-self      an existing subdirectory entry pointing to its own directory's cluster
         deldir-self   a deleted directory holding a deleted directory entry pointing to itself
         renamed       healthy: 8 deleted entries (renames) pointing to the live SUB's cluster
  FAT32  rootclus      RootClus = 0x0FFFFFF0
  exFAT  root-cycle    the root directory's FAT chain points to itself
         renamed       healthy: P and its child Q each renamed twice (deleted sets pointing to the live
                       directories); opened at the live path olddir/P/Q (review 4 of 489)
         renamed-qdel  healthy: as renamed, but Q itself deleted; its deleted file is listed at olddir/P/Q
                       (review 5 of 489: the copies of the renames were read first and hid it)
         live-dag      a 10 MB image claiming 2^30 - 16 clusters; 40 directories, each named twice in the
                       one before through live entry sets (2^40 reads without a bound; review 5 of 489)
         moved8        healthy: folder Q moved through M/A1..A8 (each move leaves a deleted set "Q"), now
                       live at M/B/Q, holding deleted folder X with a deleted file; opened at M/B/Q/X
         deforder      healthy: M holds deleted D, then live L; D holds deleted E (opened at M/D/E), L
                       holds 8 deleted sets of E (review 6 of 489: a count of reads per directory hid
                       the real path behind the copies in both)
         items-mix     a subdirectory where an unknown entry stops the counting pass, three file
                       sets after it (DirItems written past its end)
         dir-self      a deleted directory whose first cluster is its parent's (endless recursion)
         dir-empty     a deleted directory of size 0 without a FAT chain (a 0-byte buffer read)
         spc-exp       SectorsPerClusterExp 40 (1 << 40)
         fat-short     FATLength 1 sector for 8064 clusters
         big-cluster   512 KB clusters (the bitmap loader's 256 KB buffer held 0 clusters)
         root-far      RootDirFirstCluster 0xFFFFFF00
"""
import json
import os
import struct
import sys

SECTOR = 512
FT = 0x01DD5C3B12345678  # a FILETIME (2026)


def content(tag):
    s = ('TC489 %s\r\n' % tag).encode('ascii')
    return s + b'.' * (40 + (sum(s) % 23))


# ================================================================ NTFS
NT_CLUSTER = 4096
NT_SECTORS = 4096          # 2 MB
NT_MFT_LCN = 4
NT_MFT_CLUSTERS = 8        # 32 records of 1 KB
NT_REC = 1024
NT_DATA_LCN = 40           # first cluster used for non-resident file data


def nt_resident(atype, value, name=''):
    nlen = len(name)
    noff = 0x18
    voff = (noff + 2 * nlen + 7) & ~7
    length = (voff + len(value) + 7) & ~7
    h = bytearray(length)
    struct.pack_into('<IIBBHHHIHBB', h, 0, atype, length, 0, nlen, noff, 0, 0, len(value), voff, 0, 0)
    if nlen:
        h[noff:noff + 2 * nlen] = name.encode('utf-16-le')
    h[voff:voff + len(value)] = value
    return h


def nt_nonresident(atype, runs, size, lastvcn, name='', flags=0, cu=0):
    nlen = len(name)
    noff = 0x40
    roff = (noff + 2 * nlen + 7) & ~7
    length = (roff + len(runs) + 7) & ~7
    h = bytearray(length)
    alloc = (lastvcn + 1) * NT_CLUSTER
    struct.pack_into('<IIBBHHHQQHB5sQQQ', h, 0, atype, length, 1, nlen, noff, flags, 0,
                     0, lastvcn, roff, cu, b'\0' * 5, alloc, size, size)
    if nlen:
        h[noff:noff + 2 * nlen] = name.encode('utf-16-le')
    h[roff:roff + len(runs)] = runs
    return h


def nt_si():
    return struct.pack('<QQQQIIII', FT, FT, FT, FT, 0x20, 0, 0, 0)


def nt_fn(name, parent=5, size=0, isdir=False):
    u = name.encode('utf-16-le')
    return (struct.pack('<QQQQQQQIIBB', parent | (1 << 48), FT, FT, FT, FT, size, size,
                        0x10000000 if isdir else 0x20, 0, len(name), 1) + u)


def nt_record(num, attrs, inuse=True, isdir=False, base=0):
    r = bytearray(NT_REC)
    flags = (1 if inuse else 0) | (2 if isdir else 0)
    body = b''.join(bytes(a) for a in attrs) + struct.pack('<II', 0xFFFFFFFF, 0)
    real = 0x38 + len(body)
    assert real <= NT_REC - 8
    struct.pack_into('<IHHQHHHHIIQHHI', r, 0, 0x454C4946, 0x30, 3, 0, 1, 1, 0x38, flags, real, NT_REC,
                     base, 7, 0, num)
    r[0x38:0x38 + len(body)] = body
    return r


def nt_fixup(r):
    usn = 0x0001
    struct.pack_into('<H', r, 0x30, usn)
    for i in range(NT_REC // SECTOR):
        end = (i + 1) * SECTOR - 2
        struct.pack_into('<H', r, 0x32 + 2 * i, struct.unpack_from('<H', r, end)[0])
        struct.pack_into('<H', r, end, usn)
    return r


def nt_run(length, lcn):
    return bytes([0x21 if lcn > 0xFF else 0x11, length]) + (struct.pack('<H', lcn) if lcn > 0xFF else bytes([lcn]))


def make_ntfs(mut=None):
    img = bytearray(NT_SECTORS * SECTOR)
    bs = bytearray(SECTOR)
    bs[0:3] = b'\xEB\x52\x90'
    bs[3:11] = b'NTFS    '
    struct.pack_into('<HB', bs, 11, SECTOR, NT_CLUSTER // SECTOR)
    bs[21] = 0xF8
    struct.pack_into('<HH', bs, 24, 63, 255)
    cpmr = -10
    if mut == 'cpmr-neg':
        cpmr = -128
    elif mut == 'cpmr-pos':
        cpmr = 127
    struct.pack_into('<QQQbxxxbxxxQ', bs, 40, NT_SECTORS, NT_MFT_LCN, 12, cpmr, 1, 0x4890489048904890)
    bs[510:512] = b'\x55\xAA'
    img[0:SECTOR] = bs

    recs = {}
    mftcl = 32 if mut == 'mark-dag' else NT_MFT_CLUSTERS   # mark-dag: 128 records (up to LCN 36)
    mftsize = 0 if mut == 'mft-empty' else mftcl * NT_CLUSTER
    recs[0] = [nt_resident(0x10, nt_si()), nt_resident(0x30, nt_fn('$MFT', size=mftsize)),
               nt_nonresident(0x80, nt_run(mftcl, NT_MFT_LCN) + b'\0', mftsize, mftcl - 1)]
    rec_flags = {0: (True, False)}
    recs[5] = [nt_resident(0x10, nt_si()), nt_resident(0x30, nt_fn('.', isdir=True))]
    rec_flags[5] = (True, True)
    # $Bitmap: 512 clusters -> 64 bytes, resident; clusters 0..NT_DATA_LCN-1 in use
    bm = bytearray(NT_SECTORS * SECTOR // NT_CLUSTER // 8)
    for c in range(NT_DATA_LCN):
        bm[c // 8] |= 1 << (c % 8)
    recs[6] = [nt_resident(0x10, nt_si()), nt_resident(0x30, nt_fn('$Bitmap')), nt_resident(0x80, bytes(bm))]
    rec_flags[6] = (True, False)

    files = []
    # deleted files: 24 resident, 25 non-resident (one cluster), 26 resident with a named stream
    d24 = content('nt-res')
    recs[24] = [nt_resident(0x10, nt_si()), nt_resident(0x30, nt_fn('ntres.txt', size=len(d24))), nt_resident(0x80, d24)]
    files.append({'name': 'ntres.txt', 'content': d24.decode('ascii')})
    d25 = content('nt-nonres')
    img[(NT_DATA_LCN + 1) * NT_CLUSTER:(NT_DATA_LCN + 1) * NT_CLUSTER + len(d25)] = d25
    recs[25] = [nt_resident(0x10, nt_si()), nt_resident(0x30, nt_fn('ntnonres.txt', size=len(d25))),
                nt_nonresident(0x80, nt_run(1, NT_DATA_LCN + 1) + b'\0', len(d25), 0)]
    files.append({'name': 'ntnonres.txt', 'content': d25.decode('ascii')})
    d26 = content('nt-third')
    recs[26] = [nt_resident(0x10, nt_si()), nt_resident(0x30, nt_fn('ntthird.txt', size=len(d26))), nt_resident(0x80, d26)]
    files.append({'name': 'ntthird.txt', 'content': d26.decode('ascii')})
    for n in (24, 25, 26):
        rec_flags[n] = (False, False)

    base = {}
    if mut == 'mix-kind':
        # record 26: the resident stream, then a non-resident attribute of the same (unnamed) stream
        # that claims 64 KB - the restore copied 64 KB out of the resident copy of 70 bytes
        recs[26].append(nt_nonresident(0x80, nt_run(16, NT_DATA_LCN + 2) + b'\0', 65536, 15))
    if mut == 'cu-255':
        recs[25][2] = nt_nonresident(0x80, nt_run(1, NT_DATA_LCN + 1) + b'\0', len(d25), 0, flags=0x0001, cu=255)
    if mut == 'runs-wide':
        recs[25][2] = nt_nonresident(0x80, bytes([0x9F]) + b'\x01' * 24 + b'\0', len(d25), 0)
    if mut == 'mark-dag':
        # review 3 of 489: directories 30..127, each with two names whose parents are the next two
        # directories; the deleted file 24 lives in directory 30. With "Show empty directories" off
        # Mark() walked every path up to the root: Fibonacci(97) calls
        for k in range(30, 128):
            ps = [p for p in (k + 1, k + 2) if p < 128] or [5]
            recs[k] = [nt_resident(0x10, nt_si())] + [nt_resident(0x30, nt_fn('d%d_%d' % (k, p), parent=p, isdir=True)) for p in ps]
            rec_flags[k] = (True, True)
        recs[24][1] = nt_resident(0x30, nt_fn('ntres.txt', parent=30, size=len(d24)))

    for n, attrs in recs.items():
        inuse, isdir = rec_flags[n]
        r = nt_record(n, attrs, inuse, isdir, base.get(n, 0))
        if mut == 'base-huge' and n == 26:
            struct.pack_into('<Q', r, 0x20, 0x7FFFFFF0)
        if mut == 'usa-off' and n == 26:
            struct.pack_into('<H', r, 0x04, 0xFFF0)
        if mut == 'first-off' and n == 26:
            struct.pack_into('<H', r, 0x14, 0x3F8)
            struct.pack_into('<I', r, 0x3F8, 0x80)  # a $DATA type at the very end, no room for its header
        if mut in ('attr-len0', 'runs-off', 'resident-len', 'name-off', 'fname-len', 'parent-huge') and n == 26:
            off = 0x38
            # walk to the attribute to change
            want = {'attr-len0': 0x30, 'runs-off': 0x80, 'resident-len': 0x80, 'name-off': 0x80,
                    'fname-len': 0x30, 'parent-huge': 0x30}[mut]
            while struct.unpack_from('<I', r, off)[0] != want:
                off += struct.unpack_from('<I', r, off + 4)[0]
            if mut == 'attr-len0':
                struct.pack_into('<I', r, off + 4, 0)
            elif mut == 'runs-off':
                struct.pack_into('<B', r, off + 8, 1)          # make it non-resident
                struct.pack_into('<H', r, off + 32, 0x7FF0)    # runs far past Length
            elif mut == 'resident-len':
                struct.pack_into('<I', r, off + 16, 0x7FFFFF00)
            elif mut == 'name-off':
                struct.pack_into('<BH', r, off + 9, 20, 0xFFF0)
            elif mut == 'fname-len':
                voff = struct.unpack_from('<H', r, off + 20)[0]
                r[off + voff + 64] = 255
            elif mut == 'parent-huge':
                voff = struct.unpack_from('<H', r, off + 20)[0]
                struct.pack_into('<Q', r, off + voff, 0x7FFFFFF0)
        nt_fixup(r)
        o = NT_MFT_LCN * NT_CLUSTER + n * NT_REC
        img[o:o + NT_REC] = r
    return bytes(img), files


# ================================================================ FAT
DOS_DATE = ((2026 - 1980) << 9) | (12 << 5) | 14
DOS_TIME = (12 << 11) | (34 << 5) | 28


def sfn_entry(raw11, attr, cluster, size, deleted=False):
    name = bytearray(raw11)
    if deleted:
        name[0] = 0xE5
    return struct.pack('<11sBBBHHHHHHHI', bytes(name), attr, 0, 0, DOS_TIME, DOS_DATE, DOS_DATE,
                       (cluster >> 16) & 0xFFFF, DOS_TIME, DOS_DATE, cluster & 0xFFFF, size)


def fat12_pack(fatb, cl, v):
    off = cl * 3 // 2
    if cl & 1:
        fatb[off] = (fatb[off] & 0x0F) | ((v << 4) & 0xF0)
        fatb[off + 1] = (v >> 4) & 0xFF
    else:
        fatb[off] = v & 0xFF
        fatb[off + 1] = (fatb[off + 1] & 0xF0) | ((v >> 8) & 0x0F)


def make_fat12(mut=None):
    """a FAT12 volume, 1 sector per cluster; deleted files in the root and an existing subdirectory
    SUB (cluster 3) holding one deleted file"""
    if mut == 'fat2':
        total, fatsz, rootents = 699, 2, 224   # 680 clusters, the FAT holds 682 entries
    elif mut == 'fat-small':
        total, fatsz, rootents = 2880, 1, 224
    else:
        total, fatsz, rootents = 2880, 9, 224
    rsvd, nfats = 1, 2
    rootsecs = rootents * 32 // SECTOR
    first_data = rsvd + nfats * fatsz + rootsecs
    img = bytearray(max(total, 64) * SECTOR)
    bs = bytearray(SECTOR)
    bs[0:3] = b'\xEB\x3C\x90'
    bs[3:11] = b'MSDOS5.0'
    tot = total
    if mut == 'totsec-low':
        tot = first_data - 5
    struct.pack_into('<HBHBHHBHHHII', bs, 11, SECTOR, 1, rsvd, nfats, rootents, tot, 0xF0, fatsz, 18, 2, 0, 0)
    struct.pack_into('<BBBI11s8s', bs, 36, 0, 0, 0x29, 0x489489, b'TC489      ', b'FAT12   ')
    bs[510:512] = b'\x55\xAA'
    img[0:SECTOR] = bs

    fat = {0: 0xFF0, 1: 0xFFF}
    files = []

    def put(cl, data):
        off = (first_data + cl - 2) * SECTOR
        img[off:off + len(data)] = data

    root = [sfn_entry(b'TC489      ', 0x08, 0, 0)]
    keep = content('fat-keep')
    put(2, keep)
    fat[2] = 0xFFF
    root.append(sfn_entry(b'KEEP    TXT', 0x20, 2, len(keep)))
    # SUB: existing directory, cluster 3
    fat[3] = 3 if mut == 'dir-cycle' else 0xFFF
    root.append(sfn_entry(b'SUB        ', 0x10, 3, 0))
    sub = sfn_entry(b'.          ', 0x10, 3, 0) + sfn_entry(b'..         ', 0x10, 0, 0)
    for i, (nm, cl) in enumerate(((b'AXYZ    TXT', 5), (b'BQRS    TXT', 6))):
        d = content('fat-%d' % i)
        put(cl, d)
        root.append(sfn_entry(nm, 0x20, cl, len(d), True))
        files.append({'name': '$' + nm[1:8].decode().rstrip() + '.TXT', 'content': d.decode('ascii')})
    d = content('fat-sub')
    put(7, d)
    sub += sfn_entry(b'CDEL    TXT', 0x20, 7, len(d), True)
    files.append({'name': '$DEL.TXT', 'content': d.decode('ascii')})
    if mut == 'dir-self':
        # an existing subdirectory entry pointing to its own directory's cluster: every read of the
        # cluster scheduled it again (review 2 of 489)
        sub += sfn_entry(b'LOOP       ', 0x10, 3, 0)
    if mut == 'deldir-self':
        # a deleted directory (free cluster 8) holding a deleted directory entry pointing to cluster 8
        sub += sfn_entry(b'OLDDIR     ', 0x10, 8, 0, True)
        old = sfn_entry(b'.          ', 0x10, 8, 0) + sfn_entry(b'..         ', 0x10, 3, 0)
        old += sfn_entry(b'SELF       ', 0x10, 8, 0, True)
        put(8, old)
    if mut == 'renamed':
        # healthy (review 4 of 489): SUB renamed or moved 8 times, each time a deleted entry pointing to
        # its cluster was left behind - SUB must still list
        for k in range(8):
            root.append(sfn_entry(('OLDNAM%d   ' % k).encode(), 0x10, 3, 0, True))
    put(3, sub)
    rootoff = (rsvd + nfats * fatsz) * SECTOR
    rb = b''.join(root)
    img[rootoff:rootoff + len(rb)] = rb
    fatb = bytearray(fatsz * SECTOR)
    for cl, v in fat.items():
        fat12_pack(fatb, cl, v)
    for i in range(nfats):
        o = (rsvd + i * fatsz) * SECTOR
        img[o:o + len(fatb)] = fatb
    return bytes(img), files


def make_fat32(mut=None):
    """a FAT32 volume of 66000 clusters of 1 sector (FAT32 needs at least 65525): a full 34 MB image, so
    that the scan of the vacant clusters reads only inside it"""
    rsvd, nfats, spc = 32, 2, 1
    clusters = 66000
    fatsz = (clusters + 2) * 4 // SECTOR + 1
    total = rsvd + nfats * fatsz + clusters
    first_data = rsvd + nfats * fatsz
    size = total * SECTOR
    img = bytearray(size)
    bs = bytearray(SECTOR)
    bs[0:3] = b'\xEB\x58\x90'
    bs[3:11] = b'MSWIN4.1'
    rootclus = 0x0FFFFFF0 if mut == 'rootclus' else 2
    struct.pack_into('<HBHBHHBHHHII', bs, 11, SECTOR, spc, rsvd, nfats, 0, 0, 0xF8, 0, 63, 255, 0, total)
    struct.pack_into('<IHHIHH12sBBBI11s8s', bs, 36, fatsz, 0, 0, rootclus, 1, 6, b'\0' * 12, 0x80, 0, 0x29,
                     0x489032, b'TC489      ', b'FAT32   ')
    bs[510:512] = b'\x55\xAA'
    img[0:SECTOR] = bs
    fatb = bytearray(fatsz * SECTOR)
    struct.pack_into('<III', fatb, 0, 0x0FFFFFF8, 0x0FFFFFFF, 0x0FFFFFFF)
    files = []
    root = sfn_entry(b'TC489      ', 0x08, 0, 0)
    d = content('fat32-del')
    struct.pack_into('<I', fatb, 3 * 4, 0)
    img[(first_data + 3 - 2) * SECTOR:(first_data + 3 - 2) * SECTOR + len(d)] = d
    root += sfn_entry(b'XDEL    TXT', 0x20, 3, len(d), True)
    files.append({'name': '$DEL.TXT', 'content': d.decode('ascii')})
    img[first_data * SECTOR:first_data * SECTOR + len(root)] = root
    for i in range(nfats):
        o = (rsvd + i * fatsz) * SECTOR
        n = min(len(fatb), fatsz * SECTOR)
        if o + n <= len(img):
            img[o:o + n] = fatb[:n]
    return bytes(img), files


# ================================================================ exFAT
def exfat_set_checksum(entries):
    cs = 0
    for k, e in enumerate(entries):
        for i, b in enumerate(e):
            if k == 0 and i in (2, 3):
                continue
            if i == 0:
                b |= 0x80
            cs = ((((cs << 15) & 0xFFFF) | ((cs >> 1) & 0xFFFF)) + b) & 0xFFFF
    return cs


def exfat_file_set(name, cluster, size, deleted, attr=0x20, nofatchain=True):
    units = list(name.encode('utf-16-le'))
    units = [units[i] | (units[i + 1] << 8) for i in range(0, len(units), 2)]
    nname = (len(units) + 14) // 15
    stamp = (DOS_DATE << 16) | DOS_TIME
    f = bytearray(struct.pack('<BBHHH III BBBBB 7s', 0x85, 1 + nname, 0, attr, 0, stamp, stamp, stamp, 0, 0, 0, 0, 0, b'\0' * 7))
    s = bytearray(struct.pack('<BBBBHH Q 4s I Q', 0xC0, 0x03 if nofatchain else 0x01, 0, len(units), 0, 0, size, b'\0' * 4, cluster, size))
    names = []
    for i in range(nname):
        ch = units[i * 15:(i + 1) * 15]
        ch = ch + [0] * (15 - len(ch))
        names.append(bytearray(struct.pack('<BB15H', 0xC1, 0, *ch)))
    ents = [f, s] + names
    struct.pack_into('<H', ents[0], 2, exfat_set_checksum(ents))
    if deleted:
        for e in ents:
            e[0] &= 0x7F
    return b''.join(bytes(e) for e in ents)


def make_exfat(mut=None):
    bps_exp, spc_exp = 9, 0
    vol_sectors = 8192
    fat_off, fat_len, heap_off = 24, 64, 128
    if mut == 'big-cluster':
        spc_exp = 10                 # 512 KB clusters
        vol_sectors = heap_off + 12 * 1024
    bpc = (1 << bps_exp) << spc_exp
    clusters = (vol_sectors - heap_off) >> spc_exp
    img = bytearray(vol_sectors * SECTOR)
    bs = bytearray(SECTOR)
    bs[0:3] = b'\xEB\x76\x90'
    bs[3:11] = b'EXFAT   '
    flen = 1 if mut == 'fat-short' else fat_len
    rootcl = 0xFFFFFF00 if mut == 'root-far' else 5
    struct.pack_into('<QQIIIIIIHHBBBBB', bs, 64, 0, vol_sectors, fat_off, flen, heap_off, clusters, rootcl,
                     0x489489, 0x0100, 0, bps_exp, 40 if mut == 'spc-exp' else spc_exp, 1, 0x80, 0)
    bs[510:512] = b'\x55\xAA'
    img[0:SECTOR] = bs

    def cl_off(cl):
        return heap_off * SECTOR + (cl - 2) * bpc

    fat = {0: 0xFFFFFFF8, 1: 0xFFFFFFFF}
    used = {2, 3, 4, 5}
    bitmap_len = (clusters + 7) // 8
    fat[2] = 0xFFFFFFFF if bitmap_len <= bpc else 3
    fat[3] = 0xFFFFFFFF
    fat[4] = 0xFFFFFFFF
    fat[5] = 5 if mut == 'root-cycle' else 0xFFFFFFFF
    up = bytearray()
    for c in range(128):
        up += struct.pack('<H', ord(chr(c).upper()) if 'a' <= chr(c) <= 'z' else c)
    upcs = 0
    for b in up:
        upcs = ((((upcs << 31) & 0xFFFFFFFF) | (upcs >> 1)) + b) & 0xFFFFFFFF
    img[cl_off(4):cl_off(4) + len(up)] = up

    files = []
    root = bytearray()
    label = [ord(c) for c in 'TC489']
    root += struct.pack('<BB11H8s', 0x83, len(label), *(label + [0] * (11 - len(label))), b'\0' * 8)
    root += struct.pack('<BB18sIQ', 0x81, 0, b'\0' * 18, 2, bitmap_len)
    root += struct.pack('<B3sI12sIQ', 0x82, b'\0' * 3, upcs, b'\0' * 12, 4, len(up))
    nextcl = 7

    def add(name, deleted):
        nonlocal nextcl, root
        cl = nextcl
        nextcl += 1
        data = content('x-' + name)
        img[cl_off(cl):cl_off(cl) + len(data)] = data
        root += exfat_file_set(name, cl, len(data), deleted)
        if deleted:
            files.append({'name': name, 'content': data.decode('ascii')})
        else:
            used.add(cl)

    add('keep.txt', False)
    add('edel1.txt', True)
    add('edel2.txt', True)
    # a deleted directory (cluster 6) holding one deleted file - or the mutation
    sub = bytearray()
    if mut == 'items-mix':
        cl = nextcl
        nextcl += 1
        d = content('x-sub')
        img[cl_off(cl):cl_off(cl) + len(d)] = d
        sub += exfat_file_set('sub1.txt', cl, len(d), True)
        sub += bytes([0x07]) + b'\0' * 31              # unknown type: the counting pass stopped here
        for i in range(3):
            sub += exfat_file_set('more%d.txt' % i, cl, len(d), True)
    else:
        cl = nextcl
        nextcl += 1
        d = content('x-sub')
        img[cl_off(cl):cl_off(cl) + len(d)] = d
        sub += exfat_file_set('subdel.txt', cl, len(d), True)
        files.append({'name': 'subdel.txt', 'content': d.decode('ascii')})
        if mut == 'last-slot':
            # padding up to the directory's last slot, there a file entry claiming 255 secondaries: the
            # first pass jumped past the buffer and the second followed it (review of 489)
            sub += (bytes([0x21]) + b'\0' * 31) * ((bpc - len(sub)) // 32 - 1)
            sub += bytes([0x85, 255]) + b'\0' * 30
            assert len(sub) == bpc
    img[cl_off(6):cl_off(6) + len(sub)] = sub
    dircl, dirsize = 6, bpc
    if mut == 'dir-self':
        dircl = 5                                      # the root's own cluster
    if mut == 'dir-empty':
        dirsize = 0
    root += exfat_file_set('olddir', dircl, dirsize, True, attr=0x10)
    if mut in ('renamed', 'renamed-qdel'):
        # healthy (review 4 of 489): directory P (renamed twice: deleted sets P0, P1 point to its cluster)
        # holds Q (renamed twice too), Q holds one deleted file; the probe opens the live path olddir\P\Q
        pcl, qcl, fcl = nextcl, nextcl + 1, nextcl + 2
        nextcl += 3
        d = content('x-qdel')
        img[cl_off(fcl):cl_off(fcl) + len(d)] = d
        qd = exfat_file_set('qdel.txt', fcl, len(d), True)
        img[cl_off(qcl):cl_off(qcl) + len(qd)] = qd
        pd = (exfat_file_set('Q0', qcl, bpc, True, attr=0x10) + exfat_file_set('Q1', qcl, bpc, True, attr=0x10) +
              exfat_file_set('Q', qcl, bpc, mut == 'renamed-qdel', attr=0x10))
        img[cl_off(pcl):cl_off(pcl) + len(pd)] = pd
        extra = (exfat_file_set('P0', pcl, bpc, True, attr=0x10) + exfat_file_set('P1', pcl, bpc, True, attr=0x10) +
                 exfat_file_set('P', pcl, bpc, False, attr=0x10))
        assert len(sub) + len(extra) <= bpc
        img[cl_off(6) + len(sub):cl_off(6) + len(sub) + len(extra)] = extra
        used.update({pcl} if mut == 'renamed-qdel' else {pcl, qcl})
        fat[pcl] = 0xFFFFFFFF
        fat[qcl] = 0xFFFFFFFF
        files[:] = [{'name': 'qdel.txt', 'content': d.decode('ascii')}]
    img[cl_off(5):cl_off(5) + len(root)] = root

    bm = bytearray(bitmap_len)
    for c in used:
        i = c - 2
        if i // 8 < len(bm):
            bm[i // 8] |= 1 << (i % 8)
    img[cl_off(2):cl_off(2) + len(bm)] = bm
    fb = bytearray(fat_len * SECTOR)
    for c, v in fat.items():
        if c * 4 + 4 <= len(fb):
            struct.pack_into('<I', fb, c * 4, v)
    img[fat_off * SECTOR:fat_off * SECTOR + len(fb)] = fb
    return bytes(img), files


def make_exfat_live_dag(depth=40):
    """review 5 of 489: the boot sector claims 2^30 - 16 clusters of a 10 MB image; directory A (live)
    starts a chain of 'depth' directories, each holding two live sets (X, Y) naming the next one - with
    only the reads through deleted sets counted, the loader read 2^depth directories and hung"""
    vol_sectors = 20480
    fat_off, fat_len, heap_off = 24, 1 << 23, 128
    clusters = (1 << 30) - 16
    bpc = 512
    img = bytearray(vol_sectors * SECTOR)
    bs = bytearray(SECTOR)
    bs[0:3] = b'\xEB\x76\x90'
    bs[3:11] = b'EXFAT   '
    struct.pack_into('<QQIIIIIIHHBBBBB', bs, 64, 0, vol_sectors, fat_off, fat_len, heap_off, clusters, 5,
                     0x489489, 0x0100, 0, 9, 0, 1, 0x80, 0)
    bs[510:512] = b'\x55\xAA'
    img[0:SECTOR] = bs

    def cl_off(cl):
        return heap_off * SECTOR + (cl - 2) * bpc

    for c, v in {0: 0xFFFFFFF8, 1: 0xFFFFFFFF, 2: 0xFFFFFFFF, 4: 0xFFFFFFFF, 5: 0xFFFFFFFF}.items():
        struct.pack_into('<I', img, fat_off * SECTOR + c * 4, v)
    up = bytearray()
    for c in range(128):
        up += struct.pack('<H', ord(chr(c).upper()) if 'a' <= chr(c) <= 'z' else c)
    upcs = 0
    for b in up:
        upcs = ((((upcs << 31) & 0xFFFFFFFF) | (upcs >> 1)) + b) & 0xFFFFFFFF
    img[cl_off(4):cl_off(4) + len(up)] = up
    img[cl_off(2)] = 0x3F                               # the bitmap: clusters 2-7 in use
    first = 10
    last = first + depth
    dcl = last + 2                                      # a deleted file in the root
    d = content('x-dag')
    img[cl_off(dcl):cl_off(dcl) + len(d)] = d
    root = bytearray()
    label = [ord(c) for c in 'TC489']
    root += struct.pack('<BB11H8s', 0x83, len(label), *(label + [0] * (11 - len(label))), b'\0' * 8)
    root += struct.pack('<BB18sIQ', 0x81, 0, b'\0' * 18, 2, 512)
    root += struct.pack('<B3sI12sIQ', 0x82, b'\0' * 3, upcs, b'\0' * 12, 4, len(up))
    root += exfat_file_set('A', first, bpc, False, attr=0x10)
    root += exfat_file_set('dagdel.txt', dcl, len(d), True)
    img[cl_off(5):cl_off(5) + len(root)] = root
    for k in range(depth):
        cl = first + k
        e = exfat_file_set('X', cl + 1, bpc, False, attr=0x10) + exfat_file_set('Y', cl + 1, bpc, False, attr=0x10)
        img[cl_off(cl):cl_off(cl) + len(e)] = e
    fcl = last + 1
    leaf = b'TC489 dag\r\n'
    img[cl_off(fcl):cl_off(fcl) + len(leaf)] = leaf
    e = exfat_file_set('leaf.txt', fcl, len(leaf), True)
    img[cl_off(last):cl_off(last) + len(e)] = e
    return bytes(img), [{'name': 'dagdel.txt', 'content': d.decode('ascii')}]


def make_exfat_moved(nmoves):
    """review 6 of 489 (the reviewer's image): folder Q moved through M\\A1..An (each move leaves a
    deleted set "Q" in the old parent), now live at M\\B\\Q; inside Q a deleted folder X holding a
    deleted file"""
    img, _ = make_exfat(None)
    img = bytearray(img)
    bpc, heap_off = 512, 128

    def cl_off(cl):
        return heap_off * SECTOR + (cl - 2) * bpc
    mcl = 20            # M: 2 contiguous clusters 20, 21
    acl = [30 + i for i in range(nmoves)]
    bcl, qcl, xcl, fcl = 60, 61, 62, 63
    d = content('x-qdel-moved')
    img[cl_off(fcl):cl_off(fcl) + len(d)] = d
    x = exfat_file_set('qdel.txt', fcl, len(d), True)
    img[cl_off(xcl):cl_off(xcl) + len(x)] = x
    q = exfat_file_set('X', xcl, bpc, True, attr=0x10)
    img[cl_off(qcl):cl_off(qcl) + len(q)] = q
    b = exfat_file_set('Q', qcl, bpc, False, attr=0x10)
    img[cl_off(bcl):cl_off(bcl) + len(b)] = b
    m = bytearray()
    for i, c in enumerate(acl):
        a = exfat_file_set('Q', qcl, bpc, True, attr=0x10)
        img[cl_off(c):cl_off(c) + len(a)] = a
        m += exfat_file_set('A%d' % (i + 1), c, bpc, False, attr=0x10)
    m += exfat_file_set('B', bcl, bpc, False, attr=0x10)
    assert len(m) <= 2 * bpc
    img[cl_off(mcl):cl_off(mcl) + len(m)] = m
    # the root's olddir set (offset 384..480 of cluster 5) replaced by M
    mset = exfat_file_set('M', mcl, 2 * bpc, False, attr=0x10)
    assert len(mset) == 96
    img[cl_off(5) + 384:cl_off(5) + 480] = mset
    for c in [mcl, mcl + 1, bcl, qcl] + acl:
        i = c - 2
        img[cl_off(2) + i // 8] |= 1 << (i % 8)
    return bytes(img), [{'name': 'qdel.txt', 'content': d.decode('ascii')}]


def make_exfat_deforder():
    """review 6 of 489 (the reviewer's image): M holds deleted D (first) and live L (second); D holds
    deleted E (its real path M\\D\\E); L holds 8 deleted sets of E (E renamed 8 times in L, then moved
    into D, then D deleted)"""
    img, _ = make_exfat(None)
    img = bytearray(img)
    bpc, heap_off = 512, 128

    def cl_off(cl):
        return heap_off * SECTOR + (cl - 2) * bpc
    mcl, dcl, lcl, ecl, fcl = 20, 22, 23, 26, 27
    d = content('x-qdel-order')
    img[cl_off(fcl):cl_off(fcl) + len(d)] = d
    e = exfat_file_set('qdel.txt', fcl, len(d), True)
    img[cl_off(ecl):cl_off(ecl) + len(e)] = e
    dd = exfat_file_set('E', ecl, bpc, True, attr=0x10)
    img[cl_off(dcl):cl_off(dcl) + len(dd)] = dd
    sets = b''.join(exfat_file_set('E%d' % i, ecl, bpc, True, attr=0x10) for i in range(8))
    assert len(sets) <= 2 * bpc
    img[cl_off(lcl):cl_off(lcl) + len(sets)] = sets
    m = exfat_file_set('D', dcl, bpc, True, attr=0x10) + exfat_file_set('L', lcl, 2 * bpc, False, attr=0x10)
    img[cl_off(mcl):cl_off(mcl) + len(m)] = m
    img[cl_off(5) + 384:cl_off(5) + 480] = exfat_file_set('M', mcl, bpc, False, attr=0x10)
    for c in [mcl, lcl, lcl + 1]:
        i = c - 2
        img[cl_off(2) + i // 8] |= 1 << (i % 8)
    return bytes(img), [{'name': 'qdel.txt', 'content': d.decode('ascii')}]


# ================================================================ cases
NTFS_MUTS = ['base-huge', 'attr-len0', 'runs-off', 'resident-len', 'usa-off', 'name-off', 'fname-len',
             'parent-huge', 'first-off', 'cpmr-neg', 'cpmr-pos', 'mft-empty', 'mix-kind', 'cu-255', 'runs-wide',
             'mark-dag']
FAT12_MUTS = ['fat2', 'fat-small', 'totsec-low', 'dir-cycle', 'dir-self', 'deldir-self', 'renamed']
FAT32_MUTS = ['rootclus']
EXFAT_MUTS = ['root-cycle', 'items-mix', 'dir-self', 'dir-empty', 'spc-exp', 'fat-short', 'big-cluster', 'root-far', 'last-slot', 'renamed',
              'renamed-qdel']


def all_cases():
    out = []
    for fs, maker, muts in (('ntfs', make_ntfs, NTFS_MUTS), ('fat12', make_fat12, FAT12_MUTS),
                            ('fat32', make_fat32, FAT32_MUTS), ('exfat', make_exfat, EXFAT_MUTS)):
        for m in [None] + muts:
            img, files = maker(m)
            out.append({'image': '%s-%s.img' % (fs, m or 'base'), 'fs': fs, 'mutation': m or 'base',
                        'files': files, 'data': img})
    img, files = make_exfat_live_dag()
    out.append({'image': 'exfat-live-dag.img', 'fs': 'exfat', 'mutation': 'live-dag', 'files': files, 'data': img})
    img, files = make_exfat_moved(8)
    out.append({'image': 'exfat-moved8.img', 'fs': 'exfat', 'mutation': 'moved8', 'files': files, 'data': img})
    img, files = make_exfat_deforder()
    out.append({'image': 'exfat-deforder.img', 'fs': 'exfat', 'mutation': 'deforder', 'files': files, 'data': img})
    return out


def selftest():
    for c in all_cases():
        assert len(c['data']) % SECTOR == 0, c['image']
    img, files = make_ntfs()
    # record 0 carries the fixup: the last word of each sector is the USN
    o = NT_MFT_LCN * NT_CLUSTER
    assert img[o:o + 4] == b'FILE'
    assert struct.unpack_from('<H', img, o + 510)[0] == 1 and struct.unpack_from('<H', img, o + 1022)[0] == 1
    a = exfat_file_set('x.txt', 9, 5, False)
    b = exfat_file_set('x.txt', 9, 5, True)
    assert a[2:4] == b[2:4] and a[0] == 0x85 and b[0] == 0x05
    print('selftest ok: %d images' % len(all_cases()))


def main():
    if '--selftest' in sys.argv:
        selftest()
        return
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    meta = []
    for c in all_cases():
        with open(os.path.join(out, c['image']), 'wb') as f:
            f.write(c['data'])
        meta.append({k: c[k] for k in ('image', 'fs', 'mutation', 'files')})
    with open(os.path.join(out, 'cases.json'), 'w', encoding='ascii') as f:
        json.dump(meta, f, indent=1)
    print('wrote %d images' % len(meta))


if __name__ == '__main__':
    main()
