"""Feature 553 engine probe: what the 087 probe does not cover, on a new 7za.dll and against the old one.

    python engine553_probe.py <7za.dll> --old <older 7za.dll> [--version 26.06]

Needs specs/087-7zip-2603-rar/probe/obj (build_7zdrive.cmd) and C:\\Program Files\\7-Zip\\7z.exe as the reference.

  ENGINE  file version, exactly the formats 7z, Rar, Rar5, the same exports as the old engine
  PPMD    RAR 1.5-4 archives with PPMd: identical to the reference; the damaged ones refused
  READ    reading fails in the middle of an archive (E_ABORT, E_FAIL): an error as from the old engine, no crash
  METHOD  7z archives of every method and filter the engine reads, made by the reference
  CROSS   archives written by one engine read by the other, both directions, five variants
  UPDATE  files added to an archive (the packed data of the others are copied)
  THREADS every engine thread passes the plug-in's call-stack object (TC_7ZIP_CALLSTACK)
  DAMAGE  600 archives with changed bytes: never a crash, the same answer as the old engine
  TIME    listing 10,000 entries: at most 1.5 times the old engine's time (best of 7)

Exit code 0 = every check passed.
"""

import argparse
import concurrent.futures
import ctypes
import filecmp
import os
import random
import shutil
import subprocess
import sys
import tempfile
import time

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..', '..'))
P087 = os.path.join(ROOT, 'specs', '087-7zip-2603-rar', 'probe', 'obj')
DRIVE = os.path.join(P087, '7zdrive.exe')
SPL = os.path.join(P087, 'spl', '7zip.spl')
SEVEN = r'C:\Program Files\7-Zip\7z.exe'
RAR84 = os.path.join(ROOT, 'specs', '084-archiver-cleanup', 'probe', 'fixtures', 'rar')
FIX = os.path.join(HERE, 'fixtures')
PPMD = 'test_read_format_rar_ppmd_lzss_conversion.rar'

failures = 0


def check(name, ok, detail=''):
    global failures
    print(('PASS ' if ok else 'FAIL ') + name + (' - ' + detail if detail else ''), flush=True)
    failures += 0 if ok else 1


def drive(cmd, dll, *args):
    r = subprocess.run([DRIVE, cmd, dll, *args], capture_output=True, text=True, encoding='utf-8',
                       errors='replace', timeout=120)
    return r.returncode, r.stdout + r.stderr


def last(out):
    return out.strip().splitlines()[-1] if out.strip() else ''


def seven(*args):
    return subprocess.run([SEVEN, *args], capture_output=True, timeout=120).returncode


def same(a, b):
    c = filecmp.dircmp(a, b)
    if c.left_only or c.right_only or c.funny_files:
        return False
    if filecmp.cmpfiles(a, b, c.common_files, shallow=False)[1:] != ([], []):
        return False
    return all(same(os.path.join(a, d), os.path.join(b, d)) for d in c.common_dirs)


def file_version(path):
    v = ctypes.windll.version
    size = v.GetFileVersionInfoSizeW(path, None)
    buf = ctypes.create_string_buffer(size)
    v.GetFileVersionInfoW(path, 0, size, buf)
    p, n = ctypes.c_void_p(), ctypes.c_uint()
    v.VerQueryValueW(buf, '\\', ctypes.byref(p), ctypes.byref(n))
    ms = ctypes.cast(p, ctypes.POINTER(ctypes.c_uint32))[2]
    return '%d.%02d' % (ms >> 16, ms & 0xFFFF)


def exports(path):
    """Names in the export table of a PE file."""
    b = open(path, 'rb').read()
    u32 = lambda o: int.from_bytes(b[o:o + 4], 'little')
    u16 = lambda o: int.from_bytes(b[o:o + 2], 'little')
    pe = u32(0x3C)
    sect = pe + 24 + u16(pe + 20)
    secs = [(u32(sect + 40 * i + 12), u32(sect + 40 * i + 16), u32(sect + 40 * i + 20)) for i in range(u16(pe + 6))]
    off = lambda rva: next(rva - va + raw for va, size, raw in secs if va <= rva < va + size)
    exp = off(u32(pe + 24 + 112))
    names = off(u32(exp + 32))
    out = []
    for i in range(u32(exp + 24)):
        o = off(u32(names + 4 * i))
        out.append(b[o:b.index(b'\0', o)].decode())
    return sorted(out)


def make_source(src):
    os.makedirs(os.path.join(src, 'sub dir'))
    rnd = random.Random(553)
    words = [bytes(rnd.choices(b'abcdefghijklmnopqrstuvwxyz', k=rnd.randint(2, 9))) for _ in range(2000)]
    open(os.path.join(src, 'text.txt'), 'wb').write(b' '.join(rnd.choices(words, k=120000)))
    open(os.path.join(src, 'sub dir', '\u010d\u00e1st \u4e2d\u6587.bin'), 'wb').write(rnd.randbytes(200000))
    open(os.path.join(src, 'empty.txt'), 'wb').close()
    shutil.copy(DRIVE, os.path.join(src, 'code.exe'))  # x86 code for the BCJ / BCJ2 filters


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('dll')
    ap.add_argument('--old', required=True)
    ap.add_argument('--version', default='26.06')
    a = ap.parse_args()
    new, old = os.path.abspath(a.dll), os.path.abspath(a.old)
    work = tempfile.mkdtemp(prefix='p553_')
    try:
        run(new, old, a.version, work)
    finally:
        shutil.rmtree(work, ignore_errors=True)
    print('engine553 probe: %d failed' % failures)
    return 1 if failures else 0


def run(new, old, version, work):
    j = lambda *p: os.path.join(work, *p)
    # ENGINE
    check('ENGINE file version', file_version(new) == version, '%s (old %s)' % (file_version(new), file_version(old)))
    rc, out = drive('formats', new)
    check('ENGINE formats', (rc, out) == drive('formats', old) and sorted(out.split()) == ['3', '7z', 'Rar', 'Rar5', 'formats:'],
          ' '.join(out.split()))
    check('ENGINE exports unchanged', exports(new) == exports(old), ', '.join(exports(new)))

    # PPMD
    for f in ('test_read_format_rar_compress_best.rar', PPMD):
        rc, out = drive('extract', new, os.path.join(FIX, f), j('got', f))
        seven('x', '-y', '-o' + j('ref', f), os.path.join(FIX, f))
        links = [l.split('skipped link: ', 1)[1].strip() for l in out.splitlines() if 'skipped link: ' in l]
        for link in links:  # the reference makes them, the plug-in never
            if os.path.lexists(j('ref', f, link)):
                os.remove(j('ref', f, link))
        check('PPMD %s identical' % f, rc == 0 and same(j('ref', f), j('got', f)), last(out))
    for f in ('test_read_format_rar_ppmd_use_after_free.rar', 'test_read_format_rar_ppmd_use_after_free2.rar'):
        rc, out = drive('extract', new, os.path.join(FIX, f), j('got', f))
        check('PPMD %s refused' % f, rc == 1, last(out))

    # READ
    src = j('src')
    make_source(src)
    seven('a', '-m0=lzma2', j('read.7z'), src + '\\*')
    cases = [(os.path.join(FIX, PPMD), 'RAR PPMd', (95, 1000, 100000)),
             (os.path.join(RAR84, 'test_read_format_rar_multivolume.part0001.rar'), 'RAR LZ', (1000, 30000)),
             (os.path.join(RAR84, 'test_read_format_rar5_compressed.rar'), 'RAR5', (100, 200)),
             (j('read.7z'), '7z', (1000, 100000))]
    for arc, name, offsets in cases:
        for off in offsets:
            for hr in ('80004004', '80004005'):
                args = (arc, '-failat=%d:%s' % (off, hr))
                rc, out = drive('test', new, *args)
                # RAR5 gives an item that breaks in its first block a data error, as the old engine
                failed = 'result 0x' + hr in out or 'errors 1' in out
                check('READ %s fails at %d with %s, as before' % (name, off, hr),
                      rc == 1 and 'read refused' in out and failed and (rc, out) == drive('test', old, *args), last(out))

    # METHOD
    methods = {'LZMA': ['-m0=lzma'], 'LZMA2': ['-m0=lzma2'], 'PPMd': ['-m0=ppmd'], 'BZip2': ['-m0=bzip2'],
               'Deflate': ['-m0=deflate'], 'Copy': ['-m0=copy'], 'BCJ': ['-m0=bcj', '-m1=lzma'],
               'BCJ2': ['-m0=bcj2', '-m1=lzma', '-m2=lzma', '-m3=lzma', '-mb0:1', '-mb0s1:2', '-mb0s2:3'],
               'ARM': ['-m0=arm', '-m1=lzma'], 'ARMT': ['-m0=armt', '-m1=lzma'], 'IA64': ['-m0=ia64', '-m1=lzma'],
               'PPC': ['-m0=ppc', '-m1=lzma'], 'SPARC': ['-m0=sparc', '-m1=lzma'], 'Delta': ['-m0=delta:4', '-m1=lzma'],
               'Deflate + AES': ['-m0=deflate', '-pZz553']}
    for name, args in methods.items():
        arc, out_dir = j('m.7z'), j('m', name)
        if os.path.exists(arc):
            os.remove(arc)
        made = seven('a', '-ms=off', *args, arc, src + '\\*')
        rc, out = drive('extract', new, arc, out_dir, *[x for x in args if x.startswith('-p')])
        check('METHOD %s identical' % name, made == 0 and rc == 0 and same(src, out_dir), last(out))

    # CROSS
    variants = {'plain': [], 'store': ['-mx=0'], 'nonsolid': ['-ms=off'], 'encrypted': ['-pZz553'],
                'encrypted names': ['-pZz553', '-mhe']}
    for name, args in variants.items():
        pw = [x for x in args if x.startswith('-p')]
        for wr, rd, what in ((old, new, 'old -> new'), (new, old, 'new -> old')):
            arc, out_dir = j('c.7z'), j('c', name + what[:3])
            rc1, _ = drive('create', wr, arc, src, *args)
            rc2, out = drive('extract', rd, arc, out_dir, *pw)
            check('CROSS %s %s identical' % (name, what), rc1 == 0 and rc2 == 0 and same(src, out_dir), last(out))

    # UPDATE
    add = j('add')
    os.makedirs(add)
    open(os.path.join(add, 'added \u4e2d.txt'), 'wb').write(b'feature 553\r\n' * 1000)
    both = j('both')
    shutil.copytree(src, both)
    shutil.copytree(add, both, dirs_exist_ok=True)
    for name, args in (('solid', []), ('not solid', ['-ms=off']), ('stored', ['-mx=0'])):
        drive('create', old, j('u.7z'), src, *args)
        rc1, out1 = drive('update', new, j('u.7z'), j('u2.7z'), add)
        ref = seven('t', j('u2.7z'))
        rc2, _ = drive('extract', new, j('u2.7z'), j('u', name))
        check('UPDATE %s: reference tests OK, identical' % name,
              rc1 == 0 and ref == 0 and rc2 == 0 and same(both, j('u', name)), last(out1))

    # THREADS
    rc, out = drive('create', new, j('t.7z'), src, '-spl=' + SPL)
    check('THREADS while packing', rc == 0 and 'engine 0,' not in out and 'NOT wrapped 0' in out, last(out))
    rc, out = drive('test', new, j('t.7z'), '-spl=' + SPL)
    check('THREADS while testing', rc == 0 and 'NOT wrapped 0' in out, last(out))

    # DAMAGE
    seven('a', '-m0=ppmd', j('d_ppmd.7z'), os.path.join(src, 'text.txt'))
    seven('a', '-m0=deflate', j('d_deflate.7z'), os.path.join(src, 'text.txt'))
    seeds = [os.path.join(FIX, 'test_read_format_rar_compress_best.rar'), os.path.join(FIX, PPMD),
             os.path.join(RAR84, 'test_read_format_rar5_compressed.rar'),
             os.path.join(RAR84, 'test_read_format_rar_unicode.rar'), j('d_ppmd.7z'), j('d_deflate.7z')]
    rnd = random.Random(2606)
    jobs = []
    for s, path in enumerate(seeds):
        data = open(path, 'rb').read()
        for i in range(100):
            b = bytearray(data)
            for _ in range(rnd.choice((1, 2, 8, 64))):
                b[rnd.randrange(8, len(b))] = rnd.randrange(256)
            p = j('dmg_%d_%03d%s' % (s, i, os.path.splitext(path)[1]))
            open(p, 'wb').write(b)
            jobs.append(p)
    with concurrent.futures.ThreadPoolExecutor(8) as pool:
        res = list(pool.map(lambda p: drive('test', new, p), jobs))
        was = list(pool.map(lambda p: drive('test', old, p), jobs))
    codes = [r[0] for r in res]
    bad = [(os.path.basename(p), r[0]) for p, r in zip(jobs, res) if r[0] not in (0, 1)]
    check('DAMAGE 600 archives, no crash', not bad,
          'unpacked %d, refused %d%s' % (codes.count(0), codes.count(1), ', bad %s' % bad[:5] if bad else ''))
    other = [(os.path.basename(p), last(n[1]), last(o[1])) for p, n, o in zip(jobs, res, was) if n != o]
    check('DAMAGE the same answer as the old engine', not other, '%d differ %s' % (len(other), other[:3] if other else ''))

    # TIME
    drive('bigtree', new, j('big.7z'), '10000')
    best = {}
    for _ in range(7):
        for dll in (old, new):
            t = time.perf_counter()
            drive('list', dll, j('big.7z'))
            best[dll] = min(best.get(dll, 9), time.perf_counter() - t)
    check('TIME listing 10,000 entries', best[new] <= 1.5 * best[old], 'new %.3f s, old %.3f s' % (best[new], best[old]))


if __name__ == '__main__':
    sys.exit(main())
