# Feature 528 probe fixture: python -I mkhostile528.py <ZIP|TAR|GNU> <what> <out>; "-" as <out> prints the item's Windows path.
# TAR = PAX headers, GNU = long name members. mkhostile528.py RMTREE - <folder> removes a folder of any depth.
import io
import os
import sys
import tarfile
import zipfile

sys.stdout.reconfigure(encoding='utf-8')
kind, what, out = sys.argv[1:4]
if kind == 'RMTREE':
    # a loop, not shutil: the recursion of Python ends at 1000
    dirs = [out]
    for d in dirs:
        for e in os.scandir(d):
            if e.is_dir(follow_symlinks=False):
                dirs.append(e.path)
            else:
                os.remove(e.path)
    for d in reversed(dirs):
        os.rmdir(d)
    sys.exit(0)
if what == 'D4000':
    folders = ['d'] * 4000
elif what == 'D4001':
    folders = ['d'] * 4001
elif what == 'D30000':
    folders = ['d'] * (30000 if kind == 'ZIP' else 300000)
elif what == 'NAME60K':
    folders = ['n' * 60000]
elif what == 'NAME255':
    folders = [chr(0x4E00) * 255]
elif what == 'DEVICE':
    folders = ['CON'] * 2000
name = '/'.join(folders + ['deep.txt'])
if out == '-':
    print(name.replace('/', '\\'))
    sys.exit(0)
members = [(name, b'D'), ('ok.txt', b'K'), ('a/last.txt', b'L')]
if kind == 'ZIP':
    with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as z:
        for n, c in members:
            z.writestr(n, c)
else:
    with tarfile.open(out, 'w', format=tarfile.PAX_FORMAT if kind == 'TAR' else tarfile.GNU_FORMAT) as t:
        for n, c in members:
            ti = tarfile.TarInfo(n)
            ti.size = len(c)
            ti.mtime = 1000000000
            t.addfile(ti, io.BytesIO(c))
