r"""Feature 560: does the Spectre option slow the unpacker and the checksums down?

  python speed560.py <old 7za.dll> <new 7za.dll> <work folder>
Unpacks (test only) with the driver of feature 087 (specs/087-7zip-2603-rar/probe/build_7zdrive.cmd), old and new engine in turn, the best of
the runs; hashes with bench560.exe, built from the checksum plug-in's sources with and without /Qspectre.
"""
import os, random, subprocess, sys, time
HERE = os.path.dirname(os.path.abspath(__file__)); REPO = os.path.abspath(os.path.join(HERE, '..', '..', '..'))
DRIVE = os.path.join(REPO, 'specs', '087-7zip-2603-rar', 'probe', 'obj', '7zdrive.exe')
old, new, work = sys.argv[1:4]; os.makedirs(work, exist_ok=True)
data = os.path.join(work, 'data.bin')
if not os.path.exists(data):
    r = random.Random(560); words = [bytes(r.randrange(97, 123) for _ in range(r.randrange(2, 11))) + b' ' for _ in range(20000)]
    with open(data, 'wb') as f:
        for _ in range(60): f.write(b''.join(r.choices(words, k=150000)) + r.randbytes(200000))
print('data', os.path.getsize(data) >> 20, 'MB')
for m in ('LZMA2', 'BZip2', 'Deflate', 'PPMd'):
    a = os.path.join(work, m + '.7z')
    if not os.path.exists(a): subprocess.run([r'C:\Program Files\7-Zip\7z.exe', 'a', '-mx=3', '-m0=' + m, a, data], check=True, stdout=subprocess.DEVNULL)
    best = {}
    for _ in range(7):
        for name, dll in (('old', old), ('new', new)):
            t = time.perf_counter(); subprocess.run([DRIVE, 'test', dll, a], check=True, stdout=subprocess.DEVNULL); t = time.perf_counter() - t
            best[name] = min(t, best.get(name, 99))
    print('%-8s old %.3f s  new %.3f s  %+.1f %%' % (m, best['old'], best['new'], 100 * (best['new'] / best['old'] - 1)))
exes = [os.path.join(work, 'bench_%s.exe' % n) for n in ('old', 'new')]
if all(map(os.path.exists, exes)):
    res = [{}, {}]
    for _ in range(5):
        for i, e in enumerate(exes):
            for line in subprocess.run([e, data], capture_output=True, text=True, check=True).stdout.splitlines():
                n, t = line.split()[:2]; res[i][n] = min(float(t), res[i].get(n, 99))
    for n in res[0]: print('%-8s old %.3f s  new %.3f s  %+.1f %%' % (n, res[0][n], res[1][n], 100 * (res[1][n] / res[0][n] - 1)))
