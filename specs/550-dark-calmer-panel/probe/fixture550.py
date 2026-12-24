"""Test data of feature 550 (neutral names, fixed dates). Usage: python fixture550.py <folder>
The folder must not exist; the one who makes it removes it."""
import io, os, random, shutil, subprocess, sys, zipfile
from PIL import Image, ImageDraw

root = os.path.abspath(sys.argv[1])
os.makedirs(root)
left, right, many = (os.path.join(root, n) for n in ('left', 'right', 'many'))
for d in (left, right, many, os.path.join(left, 'Alpha'), os.path.join(left, 'Beta'), os.path.join(left, 'Hidden')):
    os.makedirs(d)


def put(name, data):
    with open(os.path.join(left, name), 'wb') as f:
        f.write(data if isinstance(data, bytes) else data.encode())


put('letter.txt', 'A letter.\r\n' * 40)
put('page.html', '<html><body>A page</body></html>')
put('sheet.csv', 'a;b\r\n1;2\r\n' * 90)
put('hidden.txt', 'hidden')
put('secret.txt', 'the read-only file: coloured by the highlighting of the probe\r\n')
pic = Image.new('RGB', (640, 480), (255, 255, 255))
g = ImageDraw.Draw(pic)
for i, c in enumerate(((255, 0, 0), (255, 217, 0), (0, 160, 255), (0, 200, 0))):
    g.rectangle((60 + i * 130, 120, 160 + i * 130, 360), fill=c)
b = io.BytesIO()
pic.save(b, 'PNG')
put('picture.png', b.getvalue())
shutil.copyfile(os.path.join(os.environ['WINDIR'], 'System32', 'notepad.exe'), os.path.join(left, 'program.exe'))
z = os.path.join(left, 'archive.zip')
with zipfile.ZipFile(z, 'w') as f:
    for n in ('Folder/inner.txt', 'letter.txt', 'page.html', 'picture.png', 'table.csv'):
        f.writestr(zipfile.ZipInfo(n, (2026, 5, 4, 10, 20, 30)), 'x' * 2000)
random.seed(550)
for i in range(400):  # every file with an icon of its own: read in the background
    im = Image.new('RGBA', (48, 48), (0, 0, 0, 0))
    g = ImageDraw.Draw(im)
    c = tuple(random.randrange(40, 256) for _ in range(3))
    g.ellipse((2, 2, 45, 45), fill=(255, 255, 255, 255))
    g.pieslice((6, 6, 41, 41), 0, 30 + i * 13 % 330, fill=c + (255,))
    im.save(os.path.join(many, 'icon%03d.ico' % i), sizes=[(16, 16), (24, 24), (32, 32), (48, 48)])
for n in ('srv1', 'srv2'):  # the folders of the two SFTP servers
    os.makedirs(os.path.join(root, n, 'Alpha'))
    for f in ('letter.txt', 'page.html', 'sheet.csv', 'picture.png', 'archive.zip'):
        shutil.copyfile(os.path.join(left, f), os.path.join(root, n, f))
stamp = 1777880000
for d, ds, fs in os.walk(root, topdown=False):
    for n in fs + ds:
        os.utime(os.path.join(d, n), (stamp, stamp))
subprocess.run(['attrib', '+h', os.path.join(left, 'hidden.txt')], check=True)
subprocess.run(['attrib', '+h', os.path.join(left, 'Hidden')], check=True)
subprocess.run(['attrib', '+r', os.path.join(left, 'secret.txt')], check=True)
print('fixture', root)
