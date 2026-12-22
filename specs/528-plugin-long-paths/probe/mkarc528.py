# Feature 528 probe fixture: python -I mkarc528.py <ZIP|7Z|TAR> <length> <cjk 0/1> <out> <7z.exe>
# Members (content = one short text each):
#   ok.txt 'K'; <deep>/one.txt 'ONE'; <deep>/two.txt 'TWO'; <deep>/sub/three.txt 'THREE'
# <deep> = folders of 50 characters, <length> characters in all. Prints <deep>. Pure ASCII.
import io
import os
import subprocess
import sys
import tarfile
import tempfile
import zipfile


def deep(length, cjk):
    parts, left, i = [], length, 0
    while left > 0:
        n = min(50, left)
        if left - n == 1:
            n -= 1
        parts.append((chr(0x4E00 + i % 100) if cjk else chr(97 + i % 26)) * n)
        left -= n + 1
        i += 1
    return '/'.join(parts)


kind, length, cjk, out, exe = sys.argv[1], int(sys.argv[2]), sys.argv[3] == '1', sys.argv[4], sys.argv[5]
d = deep(length, cjk)
members = [('ok.txt', b'K'), (d + '/one.txt', b'ONE'), (d + '/two.txt', b'TWO'), (d + '/sub/three.txt', b'THREE')]
if kind == 'ZIP':
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
        for n, c in members:
            z.writestr(n, c)
elif kind == 'TAR':
    with tarfile.open(out, 'w', format=tarfile.PAX_FORMAT) as t:
        for n, c in members:
            ti = tarfile.TarInfo(n)
            ti.size = len(c)
            ti.mtime = 1000000000
            t.addfile(ti, io.BytesIO(c))
elif kind == '7Z':
    for n, c in members:
        r = subprocess.run([exe, 'a', '-t7z', '-bd', out, '-si' + n], input=c, capture_output=True)
        if r.returncode:
            raise SystemExit('7z failed: ' + r.stdout.decode('ascii', 'replace')[-300:])
else:
    raise SystemExit('unknown kind')
sys.stdout.buffer.write(d.encode('utf-8'))
