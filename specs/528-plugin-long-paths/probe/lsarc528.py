# Feature 528: python -I lsarc528.py <archive> <7z.exe> -> one line per file: length of the name, the last 12 characters, content
import subprocess
import sys
import tarfile
import zipfile

arc, exe = sys.argv[1], sys.argv[2]
rows = []
if arc.endswith('.zip'):
    with zipfile.ZipFile(arc) as z:
        assert z.testzip() is None
        rows = [(i.filename, z.read(i)) for i in z.infolist() if not i.is_dir()]
elif arc.endswith('.tar'):
    with tarfile.open(arc) as t:
        rows = [(m.name, t.extractfile(m).read()) for m in t if m.isfile()]
else:
    r = subprocess.run([exe, 'l', '-slt', '-ba', '-sccUTF-8', arc], capture_output=True)
    names = []
    for b in r.stdout.decode('utf-8').replace('\r', '').split('\n\n'):
        f = dict(x.split(' = ', 1) for x in b.split('\n') if ' = ' in x)
        if f.get('Path') and not f.get('Attributes', '').startswith('D'):
            names.append(f['Path'])
    for n in names:
        # by the end of the name: -r with a pattern keeps the command line short enough
        c = subprocess.run([exe, 'e', '-so', '-r', arc, n.split('\\')[-1]], capture_output=True).stdout
        rows.append((n.replace('\\', '/'), c))
for n, c in sorted(rows, key=lambda r: (len(r[0]), r[0])):
    print(len(n), ascii(n[-12:]), ascii(c))
