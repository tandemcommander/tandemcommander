# Feature 490 (from feature 480's T010 runner): mutation pass over the ZIP plug-in's Explode, Unreduce and
# Inflate/Deflate64 decoders (compiled verbatim with AddressSanitizer by this script, see harness.cpp), plus
# two families of 490: 'valid' (valid Implode streams of mkimplode490.py, each confirmed by 7-Zip; the
# output must equal the original) and 'cut' (a raw Deflate stream cut at exactly 16,384 bytes).
# Usage: python mutate490.py <repo root> <work dir> <vcvars64.bat> [cases per family] [--old]
#   --old: build the harness with /DHARNESS_OLD (refill as before feature 490) against <repo root>'s code.
# The R lines of every family are written to <work dir>/<family>_R.txt (to compare two runs).
import os, re, random, shutil, struct, subprocess, sys, threading, zlib, zipfile, time

ARGS = [a for a in sys.argv[1:] if a != '--old']
OLD = '--old' in sys.argv[1:]
ROOT, WORK, VCVARS = ARGS[0], ARGS[1], ARGS[2]
N = int(ARGS[3]) if len(ARGS) > 3 else 2000
HERE = os.path.dirname(os.path.abspath(__file__))
SEVENZIP = r'C:\Program Files\7-Zip\7z.exe'
rng = random.Random(480)


def build():
    b = os.path.join(WORK, 'build')
    shutil.rmtree(b, ignore_errors=True)
    os.makedirs(b)
    for f in ['explode.cpp', 'explode.h', 'unreduce.cpp', 'unreduce.h', 'inflate.cpp', 'inflate.h', 'config.h']:
        shutil.copy(os.path.join(ROOT, 'src', 'plugins', 'zip', f), b)
    for f in os.listdir(os.path.join(HERE, 'stubs')):
        shutil.copy(os.path.join(HERE, 'stubs', f), b)
    shutil.copy(os.path.join(HERE, 'harness.cpp'), b)
    cmd = (f'"{VCVARS}" >nul 2>&1 && cd /d "{b}" && cl /nologo /EHsc /Zi /Od /MD /fsanitize=address /std:c++latest {"/DHARNESS_OLD " if OLD else ""}'
           f'/wd4996 harness.cpp explode.cpp unreduce.cpp inflate.cpp memapi_stub.cpp /Fe:harness.exe > build.log 2>&1 '
           f'&& for /f "delims=" %i in (\'where cl\') do @copy /y "%~dpi\\clang_rt.asan_dynamic-x86_64.dll" . >nul')
    subprocess.run(cmd, shell=True)
    exe = os.path.join(b, 'harness.exe')
    if not os.path.exists(exe):
        print(open(os.path.join(b, 'build.log'), errors='replace').read())
        sys.exit('build failed')
    return exe


def rec(mode, flag, ucsize, data):
    return struct.pack('<BIQI', ord(mode), flag, ucsize, len(data)) + bytes(data)


def rnd(n):
    return rng.randbytes(n)


def mutate(s):
    s = bytearray(s)
    k = rng.randrange(5)
    if k == 0 and s:
        for _ in range(rng.randint(1, 8)):
            s[rng.randrange(len(s))] = rng.getrandbits(8)
    elif k == 1 and s:
        for _ in range(rng.randint(1, 4)):
            i = rng.randrange(len(s) * 8)
            s[i // 8] ^= 1 << (i % 8)
    elif k == 2 and len(s) > 2:
        s = s[:rng.randrange(1, len(s))]
    elif k == 3:
        i = rng.randrange(len(s) + 1)
        s[i:i] = rnd(rng.randint(1, 16))
    else:
        if s:
            i = rng.randrange(len(s))
            j = min(len(s), i + rng.randint(1, 64))
            s[i:j] = rnd(j - i)
    return bytes(s)


# Shannon-Fano tree descriptions of Implode: (count byte - 1, then (count-1)<<4 | (len-1) pairs)
def sf_tree(ncodes, length):
    pairs = []
    left = ncodes
    while left:
        c = min(16, left)
        pairs.append(((c - 1) << 4) | (length - 1))
        left -= c
    return bytes([len(pairs) - 1] + pairs)


def explode_cases(n):
    out = []
    lit = sf_tree(256, 8)
    six = sf_tree(64, 6)
    sizes = [1, 100, 5000, 70000, 300000, 2000000]
    for i in range(n):
        flag = rng.choice([0, 2, 4, 6])
        trees = (lit if flag & 4 else b'') + six + six
        kind = i % 4
        if kind == 0:
            data = rnd(rng.randint(0, 600))  # random trees
        elif kind == 1:
            data = trees + rnd(rng.randint(0, 40000))
        elif kind == 2:
            data = mutate(trees + rnd(rng.randint(10, 4000)))
        else:
            data = trees + rnd(rng.randint(0, 300))  # short data, large ucsize: end of input
        out.append(rec('E', flag, rng.choice(sizes), data))
    return out


def reduce_cases(n):
    out = []
    sizes = [1, 100, 5000, 70000, 300000]
    for i in range(n):
        m = rng.choice('2345')
        if i % 3 == 0:
            data = rnd(rng.randint(0, 3000))
        elif i % 3 == 1:
            data = bytes(192) + rnd(rng.randint(0, 20000))  # empty follower sets, then random
        else:
            data = mutate(bytes(192) + rnd(rng.randint(10, 3000)))
        out.append(rec(m, 0, rng.choice(sizes), data))
    return out


def seed_text(path):
    """A repository file as of mkimplode490.SEED_COMMIT: the corpus must not change when the decoders do."""
    sys.path.insert(0, os.path.dirname(HERE))
    import mkimplode490
    return mkimplode490.seed_text(ROOT, path)


def deflate_seeds():
    texts = [seed_text(p) for p in
             ['src/plugins/zip/inflate.cpp', 'CHANGELOG.md', 'src/plugins/zip/explode.cpp']]
    texts.append(rng.randbytes(70000))
    texts.append(b'A' * 200000)
    seeds = []
    for t in texts:
        c = zlib.compressobj(9, zlib.DEFLATED, -15)
        seeds.append(('D', c.compress(t) + c.flush()))
    # Deflate64 streams from 7-Zip, raw data taken from the archive
    d = os.path.join(WORK, 'd64')
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d)
    for k, t in enumerate(texts):
        src = os.path.join(d, f's{k}.bin')
        open(src, 'wb').write(t)
        z = os.path.join(d, f's{k}.zip')
        subprocess.run([SEVENZIP, 'a', '-tzip', '-mm=Deflate64', '-mx=9', z, src], capture_output=True)
        with zipfile.ZipFile(z) as zf:
            info = zf.infolist()[0]
            raw = open(z, 'rb').read()
            off = info.header_offset
            nlen, xlen = struct.unpack('<HH', raw[off + 26:off + 30])
            start = off + 30 + nlen + xlen
            seeds.append(('L', raw[start:start + info.compress_size]))
    return seeds


def deflate_cases(n):
    seeds = deflate_seeds()
    out = [rec(m, 0, 0, s) for m, s in seeds]
    for i in range(n):
        if i % 4 == 0:
            m = rng.choice('DL')
            out.append(rec(m, 0, 0, rnd(rng.randint(0, 5000))))
        else:
            m, s = rng.choice(seeds)
            for _ in range(rng.randint(1, 3)):
                s = mutate(s)
            out.append(rec(m, 0, 0, s))
    return out


def fnv(data):
    h = 1469598103934665603
    for b in data:
        h = ((h ^ b) * 1099511628211) & 0xffffffffffffffff
    return h


VALID_EXPECT = {}


def valid_cases(n):
    sys.path.insert(0, os.path.dirname(HERE))
    import mkimplode490
    out = []
    for i, (name, flag, data, stream) in enumerate(mkimplode490.valid_members(random.Random(490), ROOT)):
        VALID_EXPECT[i] = (name, len(data), fnv(data))
        out.append(rec('E', flag, len(data), stream))
    return out


def cut_cases(n):
    t = seed_text('src/plugins/zip/inflate.cpp') * 20
    c = zlib.compressobj(9, zlib.DEFLATED, -15)
    s = c.compress(t) + c.flush()
    assert len(s) > 16384
    return [rec('D', 0, 0, s[:16384]), rec('L', 0, 0, s[:16384]), rec('D', 0, 0, s[:32768])]


def run(exe, corpus, total, log):
    """Run the corpus; restart after a crash or a hang. Returns list of (index, kind, detail)."""
    findings = []
    first = 0
    while first < total:
        p = subprocess.Popen([exe, corpus, str(first)], stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                             text=True, errors='replace')
        last = [None, time.time()]
        lines = []

        def reader():
            for line in p.stdout:
                lines.append(line)
                if line.startswith('C '):
                    last[0] = int(line.split()[1])
                    last[1] = time.time()

        err = []
        t = threading.Thread(target=reader, daemon=True)
        t.start()
        te = threading.Thread(target=lambda: err.append(p.stderr.read()), daemon=True)
        te.start()
        hang = False
        while p.poll() is None:
            time.sleep(0.2)
            if time.time() - last[1] > 20:
                hang = True
                subprocess.run(['taskkill', '/F', '/T', '/PID', str(p.pid)], capture_output=True)
                break
        p.wait()
        t.join(5)
        te.join(5)
        if any(l.startswith('END') for l in lines):
            log.extend(lines)
            break
        log.extend(lines)
        idx = last[0] if last[0] is not None else first
        if hang:
            findings.append((idx, 'HANG', 'no progress for 20 s'))
        else:
            e = ''.join(err)
            summ = [l for l in e.splitlines() if 'ERROR: AddressSanitizer' in l or l.strip().startswith('#0') or
                    l.strip().startswith('#1') or l.strip().startswith('#2') or 'READ of size' in l or
                    'WRITE of size' in l or 'is located' in l]
            findings.append((idx, 'CRASH', f'exit {p.returncode}; ' + ' | '.join(summ[:8])))
        first = idx + 1
    return findings


def main():
    os.makedirs(WORK, exist_ok=True)
    exe = build()
    report = []
    fams = [('explode', explode_cases), ('unreduce', reduce_cases), ('inflate', deflate_cases),
            ('valid', valid_cases), ('cut', cut_cases)]
    report.append(f'(harness built {"as before feature 490 (/DHARNESS_OLD)" if OLD else "with InputAtEnd"} from {ROOT})')
    if os.environ.get('HARNESS480_PAD_EOF'):
        report.append('(HARNESS480_PAD_EOF set: zeros after the end of the data)')
    for name, gen in fams:
        cases = gen(N)
        corpus = os.path.join(WORK, f'{name}.bin')
        open(corpus, 'wb').write(b''.join(cases))
        log = []
        t0 = time.time()
        f = run(exe, corpus, len(cases), log)
        rets = {}
        for l in log:
            if l.startswith('R '):
                r = l.split()[2]
                rets[r] = rets.get(r, 0) + 1
        open(os.path.join(WORK, f'{name}_R.txt'), 'w').write(''.join(l for l in log if l.startswith('R ')))
        if name == 'valid':
            for l in log:
                if l.startswith('R '):
                    _, i, ret, ob, h = l.split()
                    nm, ln, eh = VALID_EXPECT[int(i)]
                    ok = ret == '0' and int(ob) == ln and int(h, 16) == eh
                    report.append(f'   valid {nm}: ret {ret}, {ob} of {ln} bytes, {"identical" if ok else "DIFFERENT"}')
        report.append(f'== {name}: {len(cases)} cases, {time.time() - t0:.0f} s, return codes {dict(sorted(rets.items()))}, findings {len(f)}')
        kinds = {}
        for idx, kind, detail in f:
            # group by what was accessed and where, without addresses / process ids
            parts = [x.strip() for x in detail.split('|')]
            what = [re.sub(r'0x[0-9a-f]+|==\d+==|exit -?\d+;', '', x).strip() for x in parts
                    if x.startswith('READ') or x.startswith('WRITE') or x.startswith('#0') or x.startswith('#1')]
            key = (kind, ' | '.join(re.sub(r' in (\S+) \S+', r' in \1', w) for w in what[:3]) or detail[:120])
            kinds.setdefault(key, []).append(idx)
        for (kind, d), idxs in kinds.items():
            report.append(f'   {kind} x{len(idxs)} (first case {idxs[0]}): {d}')
        for idx, kind, detail in f[:3]:
            report.append(f'   case {idx}: {detail[:900]}')
            # keep the case for the record
            off = 0
            raw = open(corpus, 'rb').read()
            for _ in range(idx):
                ln = struct.unpack('<I', raw[off + 13:off + 17])[0]
                off += 17 + ln
            ln = struct.unpack('<I', raw[off + 13:off + 17])[0]
            open(os.path.join(WORK, f'{name}_case{idx}.rec'), 'wb').write(raw[off:off + 17 + ln])
    print('\n'.join(report))


main()
