r"""Feature 560 probe: a .tar.gz whose block names 32 distance codes (the format has 30) is refused by the TAR plug-in.

  python targz560_probe.py --exe <portable tree>\tandemcommander.exe      (hidden desktop)
  python targz560_probe.py --make <folder>                                 (only the two archives)
good.tar.gz and bad.tar.gz have one block with dynamic codes and differ in the number of distance codes (30 / 32); with 32 the
lengths did not fit the plug-in's array of 316 and were written past its end. zlib refuses bad.tar.gz ("too many ... distance symbols").
Copies a portable tree to %TEMP%\tc560\targz; the settings stay in the copy.
"""
import argparse, io, os, shutil, struct, sys, tarfile, time, zlib
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)

class Bits:
    def __init__(self): self.v = self.n = 0
    def put(self, value, count): self.v |= value << self.n; self.n += count
    def code(self, c): self.put(int(format(c[0], '0%db' % c[1])[::-1], 2), c[1])  # a Huffman code goes from its highest bit

def canonical(lengths):
    out, code = {}, 0
    for size in range(1, 16):
        code <<= 1
        for s, l in enumerate(lengths):
            if l == size: out[s] = (code, size); code += 1
    return out

def gz(data, distances):
    lit = [8] * 226 + [9] * 60  # 286 codes, complete
    dist = [5] * 32 if distances == 32 else [5] * 28 + [4] * 2  # complete
    sizes = [2 if i in (4, 5, 8, 9) else 0 for i in range(19)]
    order = [16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15]
    b = Bits(); b.put(1, 1); b.put(2, 2); b.put(286 - 257, 5); b.put(distances - 1, 5); b.put(19 - 4, 4)
    for i in order: b.put(sizes[i], 3)
    cl, codes = canonical(sizes), canonical(lit)
    for l in lit + dist: b.code(cl[l])
    for x in data: b.code(codes[x])
    b.code(codes[256])
    return b'\x1f\x8b\x08\0\0\0\0\0\0\x0b' + b.v.to_bytes((b.n + 7) // 8, 'little') + struct.pack('<II', zlib.crc32(data), len(data))

def make(folder):
    f = io.BytesIO(); t = tarfile.open(fileobj=f, mode='w', format=tarfile.USTAR_FORMAT); i = tarfile.TarInfo('inside.txt'); i.size = 600
    t.addfile(i, io.BytesIO(b'text 560 \r\n\0' * 50)); t.close()
    for name, n in (('good', 30), ('bad', 32)):
        data = gz(f.getvalue(), n); os.makedirs(os.path.join(folder, name)); open(os.path.join(folder, name, name + '.tar.gz'), 'wb').write(data)
        try: said = 'ok' if zlib.decompress(data, 31) == f.getvalue() else 'other data'
        except zlib.error as e: said = str(e)
        print('      zlib about %s: %s' % (name, said))

def main():
    a = argparse.ArgumentParser(); a.add_argument('--exe'); a.add_argument('--make'); a = a.parse_args()
    if a.make: return make(a.make)
    import helpers560_probe as H
    P = H.P; base = os.path.join(os.environ['TEMP'], 'tc560', 'targz'); shutil.rmtree(base, ignore_errors=True); tc = os.path.join(base, 'TC')
    shutil.copytree(os.path.dirname(os.path.abspath(a.exe)), tc, ignore=shutil.ignore_patterns('settings')); make(os.path.join(base, 'docs'))
    for name in ('good', 'bad'):
        out = os.path.join(base, 'out_' + name); os.makedirs(out)
        p = H.go(os.path.join(tc, 'tandemcommander.exe'), os.path.join(base, 'docs', name), out); P.key(p.pid, H.VK_DOWN); P.key(p.pid, H.VK_RETURN); time.sleep(3)
        said = [P.describe(h) for h in H.others(p)]
        if not P.alive(p):
            P.row(name + ': the program goes on', False, 'it ended by itself, exit 0x%X' % (p.poll() & 0xFFFFFFFF)); continue
        if not said:  # opened: copy the file out
            P.key(p.pid, H.VK_DOWN); P.u32.PostMessageW(P.main_win(p.pid), P.WM_COMMAND, H.CM_ACTIVESELECTALL, 0); time.sleep(1)
            P.u32.PostMessageW(P.main_win(p.pid), P.WM_COMMAND, H.CM_COPYFILES, 0); H.wait(lambda: H.others(p), 10)
        served = P.serve(p, 12); f = os.path.join(out, 'inside.txt'); size = os.path.getsize(f) if os.path.exists(f) else -1
        what = '%d bytes unpacked, said %s' % (size, [s[:170].replace(base, '<copy>') for s in said or served])
        P.row('good: 30 distance codes, opened and unpacked' if name == 'good' else 'bad: 32 distance codes, refused with a message',
              size == 600 if name == 'good' else size == -1 and bool(said) and P.alive(p), what)
        P.stop(p)
    time.sleep(1); shutil.rmtree(base, ignore_errors=True)

if __name__ == '__main__': main()
