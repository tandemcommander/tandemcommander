# Feature 490: a small test encoder for PKZIP Implode (ZIP method 6), for fixtures only.
# Writes valid imploded members (checked independently with 7-Zip, `7z t`), a member whose data ends
# before its declared size, and raw streams for the ASan harness (mutate490.py).
#
# Usage: python mkimplode490.py <out dir>            -> archives + raw streams + originals
#        (imported by mutate490.py for the harness corpus)
#
# Format (APPNOTE 5.3, Info-ZIP explode.c): general purpose flag bit 1 = 8 KiB window (else 4 KiB),
# bit 2 = a literal tree (3 trees, minimum match 3; else 2 trees, minimum match 2). Each tree is a
# description: one byte (pairs - 1), then pairs ((count - 1) << 4 | (length - 1)). Codes are canonical
# Huffman codes of those lengths (as huft_build builds them), stored bit-inverted, first bit first, in an
# LSB-first bit stream. A token: bit 1 = literal (coded, or 8 raw bits without a literal tree); bit 0 =
# match: the low distance bits raw (6 for 4 KiB, 7 for 8 KiB), the coded high distance bits, the coded
# length (symbol 63 is followed by 8 raw extra bits).
import os
import random
import struct
import sys
import zlib


class BitWriter:
    def __init__(self):
        self.out = bytearray()
        self.acc = 0
        self.n = 0

    def raw(self, value, nbits):  # LSB first
        for i in range(nbits):
            self.bit((value >> i) & 1)

    def bit(self, b):
        self.acc |= b << self.n
        self.n += 1
        if self.n == 8:
            self.out.append(self.acc)
            self.acc = 0
            self.n = 0

    def bits_written(self):
        return len(self.out) * 8 + self.n

    def finish(self):
        if self.n:
            self.out.append(self.acc)
            self.acc = 0
            self.n = 0
        return bytes(self.out)


def describe(lengths):
    """Tree description bytes for a list of code lengths (runs of up to 16 equal lengths)."""
    pairs = []
    i = 0
    while i < len(lengths):
        j = i
        while j < len(lengths) and lengths[j] == lengths[i] and j - i < 16:
            j += 1
        pairs.append(((j - i - 1) << 4) | (lengths[i] - 1))
        i = j
    assert 1 <= len(pairs) <= 256
    return bytes([len(pairs) - 1] + pairs)


def canonical(lengths):
    """Canonical codes (code, length) per symbol: shorter first, then by symbol (huft_build)."""
    assert abs(sum(2.0 ** -l for l in lengths) - 1.0) < 1e-12, 'code set must be complete'
    codes = [None] * len(lengths)
    code = 0
    for L in range(1, 17):
        for s, l in enumerate(lengths):
            if l == L:
                codes[s] = (code, L)
                code += 1
        code <<= 1
    return codes


def put_code(bw, code_len):
    code, L = code_len
    for i in range(L - 1, -1, -1):  # first bit = most significant bit of the code, stored inverted
        bw.bit(1 - ((code >> i) & 1))


# Code length sets (all complete). Non-uniform sets so that a code can be shorter than the decoder's
# look-up width (literal look-up 9 bits, length 7, distance 7 or 8).
LIT_LENGTHS = [7] * 64 + [8] * 64 + [9] * 128          # 64/128 + 64/256 + 128/512 = 1
LEN_LENGTHS = [5] * 16 + [6] * 16 + [7] * 32           # 16/32 + 16/64 + 32/128 = 1
DIST_LENGTHS = [4] * 8 + [6] * 16 + [7] * 24 + [8] * 16  # 8/16 + 16/64 + 24/128 + 16/256 = 1


class Implode:
    def __init__(self, flag):
        self.flag = flag
        self.lit = bool(flag & 4)
        self.bdl = 7 if flag & 2 else 6
        self.window = 8192 if flag & 2 else 4096
        self.minlen = 3 if self.lit else 2
        self.maxlen = self.minlen + 62 + 255  # symbol 63 + 8 extra bits
        self.lcodes = canonical(LIT_LENGTHS)
        self.ncodes = canonical(LEN_LENGTHS)
        self.dcodes = canonical(DIST_LENGTHS)

    def header(self, bw):
        trees = (describe(LIT_LENGTHS) if self.lit else b'') + describe(LEN_LENGTHS) + describe(DIST_LENGTHS)
        for b in trees:
            bw.raw(b, 8)

    def literal(self, bw, byte):
        bw.bit(1)
        if self.lit:
            put_code(bw, self.lcodes[byte])
        else:
            bw.raw(byte, 8)

    def literal_bits(self, byte):
        return 1 + (self.lcodes[byte][1] if self.lit else 8)

    def match(self, bw, dist, length):
        assert 1 <= dist <= self.window and self.minlen <= length <= self.maxlen
        bw.bit(0)
        d = dist - 1
        bw.raw(d & ((1 << self.bdl) - 1), self.bdl)
        put_code(bw, self.dcodes[d >> self.bdl])
        sym = length - self.minlen
        if sym >= 63:
            put_code(bw, self.ncodes[63])
            bw.raw(sym - 63, 8)
        else:
            put_code(bw, self.ncodes[sym])

    def encode(self, data):
        """Greedy LZ77 with a 3-byte hash; returns the stream bytes."""
        bw = BitWriter()
        self.header(bw)
        heads = {}
        i = 0
        n = len(data)
        while i < n:
            best_len, best_dist = 0, 0
            if i + 3 <= n:
                key = data[i:i + 3]
                for j in reversed(heads.get(key, [])[-16:]):
                    dist = i - j
                    if dist > self.window:
                        break
                    L = 0
                    while L < self.maxlen and i + L < n and data[j + L] == data[i + L]:
                        L += 1
                    if L > best_len:
                        best_len, best_dist = L, dist
            if best_len >= max(self.minlen, 3):
                self.match(bw, best_dist, best_len)
                step = best_len
            else:
                self.literal(bw, data[i])
                step = 1
            for k in range(i, min(i + step, n - 2)):
                heads.setdefault(data[k:k + 3], []).append(k)
            i += step
        return bw.finish()


def boundary_stream(rng, total_bytes=16384):
    """8 KiB window + literal tree, literals only, exactly total_bytes long, ending on a byte boundary
    with a last literal whose code (7 or 8 bits) is shorter than the 9-bit look-up: the decoder must
    look ahead past the last byte."""
    enc = Implode(6)
    bw = BitWriter()
    enc.header(bw)
    target = total_bytes * 8
    out = bytearray()
    while True:
        left = target - bw.bits_written()
        if left <= 40:
            break
        b = rng.randrange(256)
        enc.literal(bw, b)
        out.append(b)
    # finish exactly: the remaining bits (<= 40) as literals of 8, 9 or 10 bits, last one 8 or 9 bits
    left = target - bw.bits_written()
    plan = None
    for a in range(6):
        for c in range(6):
            for d in range(6):
                if 8 * a + 9 * c + 10 * d == left and a + c > 0:
                    plan = (a, c, d)
                    break
            if plan:
                break
        if plan:
            break
    assert plan, left
    a, c, d = plan
    seq = [10] * d + [9] * c + [8] * a  # bits per literal including the flag bit; shorter ones last
    for bits in seq:
        L = bits - 1
        b = rng.choice([x for x in range(256) if LIT_LENGTHS[x] == L])
        enc.literal(bw, b)
        out.append(b)
    assert seq[-1] < 10
    s = bw.finish()
    assert len(s) == total_bytes and bw.bits_written() == target
    return bytes(out), s


SEED_COMMIT = '7ec78f9c'  # the sample texts as of the measurement at HEAD0, so that runs stay comparable


def seed_text(root, path):
    """A repository file as of SEED_COMMIT (the working tree's copy when git cannot give it)."""
    import subprocess
    r = subprocess.run(['git', '-C', root, 'show', f'{SEED_COMMIT}:{path}'], capture_output=True)
    if r.returncode == 0 and r.stdout:
        return r.stdout
    fp = os.path.join(root, path)
    return open(fp, 'rb').read() if os.path.exists(fp) else None


def sample_texts(root):
    texts = []
    for p in ['CHANGELOG.md', 'src/plugins/zip/explode.cpp', 'src/plugins/zip/inflate.cpp']:
        t = seed_text(root, p)
        if t:
            texts.append(t[:120000])
    return texts


def valid_members(rng, root):
    """(name, flag, original, stream) of the valid test members."""
    texts = sample_texts(root)
    rnd = bytes(rng.getrandbits(8) for _ in range(30000))
    mixed = bytearray()
    while len(mixed) < 90000:  # random runs and long repeats (length symbol 63 with extra bits)
        if rng.random() < 0.5 and len(mixed) > 400:
            start = rng.randrange(max(1, len(mixed) - 4000), len(mixed) - 300)
            mixed += mixed[start:start + rng.randint(3, 320)]
        else:
            mixed += bytes(rng.getrandbits(8) for _ in range(rng.randint(1, 60)))
    mixed = bytes(mixed)
    zeros = bytes(70000)
    members = []
    for flag, name, data in [(6, 'lit8k_text.txt', texts[0] if texts else mixed),
                             (4, 'lit4k_code.txt', texts[1] if len(texts) > 1 else mixed),
                             (2, 'nolit8k_mixed.bin', mixed),
                             (0, 'nolit4k_random.bin', rnd),
                             (0, 'nolit4k_zeros.bin', zeros),
                             (6, 'lit8k_one.bin', b'x')]:
        members.append((name, flag, data, Implode(flag).encode(data)))
    orig, s = boundary_stream(rng)
    members.append(('lit8k_boundary16k.bin', 6, orig, s))
    return members


def short_member(rng):
    """Trees and a few tokens, then the data ends; the header claims 200 MB."""
    enc = Implode(6)
    data = b'Tandem Commander 490 ' * 20
    s = enc.encode(data)
    return 'short.bin', 6, 200 * 1000 * 1000, s[:len(s) // 2], zlib.crc32(data) & 0xffffffff


def badtree_member():
    """A literal tree description that gives 255 codes instead of 256 (get_tree refuses it), then a valid
    rest; review finding of 490: the member was dropped without the data-error box."""
    enc = Implode(6)
    data = b'bad tree 490 ' * 30
    good = enc.encode(data)
    lit = describe(LIT_LENGTHS)
    bad = describe(LIT_LENGTHS[:-1])  # one code short
    assert good.startswith(lit) and len(bad) == len(lit)
    return 'badtree.bin', 6, len(data), bad + good[len(lit):], zlib.crc32(data) & 0xffffffff


def zip_bytes(entries):
    """entries: (name, method, flag, crc, csize, usize, data) -> ZIP archive bytes."""
    out = bytearray()
    central = bytearray()
    for name, method, flag, crc, csize, usize, data in entries:
        nb = name.encode('ascii')
        off = len(out)
        out += struct.pack('<IHHHHHIIIHH', 0x04034b50, 10, flag, method, 0, 0x21, crc, csize, usize, len(nb), 0)
        out += nb + data
        central += struct.pack('<IHHHHHHIIIHHHHHII', 0x02014b50, 10, 10, flag, method, 0, 0x21, crc, csize,
                               usize, len(nb), 0, 0, 0, 0, 0x20, off) + nb
    cd_off = len(out)
    out += central
    out += struct.pack('<IHHHHIIH', 0x06054b50, 0, 0, len(entries), len(entries), len(central), cd_off, 0)
    return bytes(out)


def main():
    out_dir = sys.argv[1]
    root = sys.argv[2] if len(sys.argv) > 2 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..')
    os.makedirs(out_dir, exist_ok=True)
    rng = random.Random(490)
    members = valid_members(rng, root)
    orig_dir = os.path.join(out_dir, 'orig')
    os.makedirs(orig_dir, exist_ok=True)
    entries = []
    for name, flag, data, s in members:
        open(os.path.join(orig_dir, name), 'wb').write(data)
        entries.append((name, 6, flag, zlib.crc32(data) & 0xffffffff, len(s), len(data), s))
        print(f'{name}: flag {flag}, {len(data)} -> {len(s)} bytes')
    open(os.path.join(out_dir, 'valid490.zip'), 'wb').write(zip_bytes(entries))
    name, flag, usize, s, crc = short_member(rng)
    open(os.path.join(out_dir, 'short490.zip'), 'wb').write(zip_bytes([(name, 6, flag, crc, len(s), usize, s)]))
    ok = b'ok - the member after the damaged one\r\n'
    open(os.path.join(orig_dir, 'ok.txt'), 'wb').write(ok)
    open(os.path.join(out_dir, 'mixed490.zip'), 'wb').write(zip_bytes(
        [(name, 6, flag, crc, len(s), usize, s), ('ok.txt', 0, 0, zlib.crc32(ok) & 0xffffffff, len(ok), len(ok), ok)]))
    name, flag, usize, s, crc = badtree_member()
    open(os.path.join(out_dir, 'badtree490.zip'), 'wb').write(zip_bytes(
        [(name, 6, flag, crc, len(s), usize, s), ('ok.txt', 0, 0, zlib.crc32(ok) & 0xffffffff, len(ok), len(ok), ok)]))
    print('written:', out_dir)


if __name__ == '__main__':
    main()
