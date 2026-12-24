"""Feature 550: judges the pictures of panel550.ps1. Usage: python judge550.py <folder with before\\ and after\\>
Exit code = number of FAIL rows."""
import os, sys
import numpy as np
from PIL import Image

root = sys.argv[1]
fails = 0
ROW, TOP = 19, 19                                  # 100 %: height of a row, of the header line
NAMES = ['..', 'Alpha', 'Beta', 'Hidden', 'archive', 'hidden', 'letter', 'page', 'picture', 'program', 'secret', 'sheet']


def load(run, name):
    return np.asarray(Image.open(os.path.join(root, run, name + '.png')).convert('RGB')).astype(int)


def row(name, ok, text):
    global fails
    fails += not ok
    print('%-34s %-5s %s' % (name, 'PASS' if ok else 'FAIL', text))


def same(name, a, b, note=''):
    if a.shape == b.shape and a.shape[1] == 739:  # a whole panel: the free space of the drive is not the program's
        a, b = a.copy(), b.copy()
        a[29:52, 675:], b[29:52, 675:] = 0, 0
    d = -1 if a.shape != b.shape else int((a != b).any(axis=2).sum())
    row(name, d == 0, '%d pixels differ %s' % (d, note))


def dim(c, bg):
    """the dimming of an icon, asked from the composed colour: it is linear, so it holds for every alpha"""
    gray = (55 * c[..., 0] + 183 * c[..., 1] + 19 * c[..., 2]) / 255
    sat = gray[..., None] + (c - gray[..., None]) * 205 / 256
    gb = (55 * bg[0] + 183 * bg[1] + 19 * bg[2]) / 255
    sb = gb + (np.array(bg) - gb) * 205 / 256
    return bg + (sat - sb) * 210 / 256


def edges(img):
    """the right edges of the columns, from the lines between the captions"""
    h = img[4:TOP - 3]
    all_ = [x for x in range(2, img.shape[1] - 20) if (h[:, x] == h[0, x]).all() and (h[0, x] != h[0, x - 1]).any() and (h[0, x + 1] != h[0, x]).any()]
    return [x for x in all_ if x - 1 not in all_]  # a line is two pixels: dark and light


def zone(img, r, x0, x1):
    p = img[TOP + r * ROW:TOP + (r + 1) * ROW, x0:x1]
    bg = p[0, -1]
    ink = p[(np.abs(p - bg).sum(axis=2) > 12)]
    return tuple(int(v) for v in ink.max(axis=0)) if len(ink) else None


def rows(name, img, want, cols):
    """want: {row name: (name colour, ext colour, columns colour)}: the brightest value of each channel of the text"""
    x1, x2, x3 = cols
    for n, colours in want.items():
        r = NAMES.index(n)
        got = (zone(img, r, 21, x1 - 1), zone(img, r, x1 + 2, x2 - 1), zone(img, r, x2 + 2, x3 - 1))
        ok = True
        for g, w in zip(got, colours):
            if w is None or g is None:
                continue
            ok &= all(gc <= wc for gc, wc in zip(g, w)) and all(gc >= wc - 14 for gc, wc in zip(g, w))
        row(name + ' ' + n, ok, 'name/ext/columns %s, wanted %s' % (got, colours))


def g(v):
    return (v, v, v)


# --- the Default theme: not one pixel ---------------------------------------------------------------
default = sorted(f[:-4] for f in os.listdir(os.path.join(root, 'before')) if f.startswith('default_') and f.endswith('.png'))
for n in default:
    if '_btn' in n or '_live1' in n or n[8:13] in ('login', 'list_'):
        continue
    if n in ('default_many', 'default_manyend'):  # .ico files show their own icons since the last source commit of the feature: only the icons differ
        d = (load('before', n) != load('after', n)).any(axis=2)
        ys, xs = np.where(d)
        top = 0 if n == 'default_many' else 20    # the first line of icons in the picture; a cell is 75 x 75
        row('DEFAULT ' + n, len(ys) > 0 and ((ys - top) % 75).max() < 36 and (xs % 75).min() >= 20 and (xs % 75).max() < 55,
            '%d pixels differ, all of them inside the icons of .ico files (each shows its own)' % len(ys))
        continue
    same('DEFAULT ' + n, load('before', n), load('after', n))

# --- the states of a row (picture 04 of the brief) --------------------------------------------------
a = load('after', 'dark_det_cursor')
e = edges(load('before', 'dark_det_cursor'))
cols = (e[0], e[1], e[-1])
print('column edges', e)
RED, GREEN = (232, 108, 108), None
plain = (g(200), g(200), g(142))
rows('ROW', a, {n: plain for n in ('archive', 'letter', 'picture', 'program', 'sheet', 'hidden')}, cols)
rows('ROW', a, {'Hidden': (g(200), None, g(142))}, cols)
rows('ROW cursor', a, {'Alpha': (None, None, g(158))}, cols)
rows('ROW selected', a, {'Beta': (RED, None, g(142)), 'page': (RED, g(200), g(142))}, cols)
s = load('after', 'dark_det_cursel')
rows('ROW cursor+selected', s, {'Beta': (None, None, g(158))}, cols)
frame = s[TOP + 2 * ROW:TOP + 3 * ROW, 20:cols[0]].reshape(-1, 3)
row('ROW cursor+selected frame', (frame == (232, 148, 148)).all(axis=1).any() and (frame <= (244, 148, 148)).all(), 'the frame has 232,148,148')
frame = a[TOP + ROW:TOP + 2 * ROW, 20:cols[0]].reshape(-1, 3)
row('ROW cursor frame', (frame == 219).all(axis=1).any() and int(frame.max()) == 232 or int(frame.max()) in range(219, 233), 'the frame 219, brightest %d (name 232)' % frame.max())
b = load('before', 'dark_det_cursor')
r = NAMES.index('secret')
same('ROW coloured by a mask', b[TOP + r * ROW:TOP + (r + 1) * ROW, 20:], a[TOP + r * ROW:TOP + (r + 1) * ROW, 20:], '(green in every column, as before)')
q = load('after', 'dark_quick')
rowsq = [zone(q, k, cols[1] + 2, cols[2] - 1) for k in range(5)]
row('ROW quick search', all(v is not None and max(v) <= 158 and max(v) >= 145 for v in rowsq), 'columns %s, wanted up to 158' % (rowsq,))
f = load('after', 'dark_full_cursor')
rows('FULLROW', f, {n: plain for n in ('archive', 'letter', 'sheet')}, cols)
rows('FULLROW cursor', f, {'Alpha': (None, None, g(232))}, cols)
rows('FULLROW selected', f, {'Beta': (RED, None, RED), 'page': (RED, RED, RED)}, cols)

# --- icons: every pixel is the dimmed one of the state before ----------------------------------------
BG, HL = (32, 32, 32), (48, 48, 48)


def icons(name, before, after, area, bg=BG, tol=3):
    x0, y0, x1, y1 = area
    p, t = before[y0:y1, x0:x1], after[y0:y1, x0:x1]
    d = np.abs(dim(p, np.array(bg)) - t).max(axis=2)
    ink = (np.abs(p - bg).max(axis=2) > 8)
    row('ICONS ' + name, d[ink].max(initial=0) <= tol and ink.sum() > 20, '%d icon pixels, the furthest from the rule %.1f, brightest %d -> %d' % (ink.sum(), d[ink].max(initial=0), p.max(), t.max()))


for n in ('Hidden', 'archive', 'hidden', 'letter', 'picture', 'program', 'secret', 'sheet'):
    k = TOP + NAMES.index(n) * ROW
    icons('detailed ' + n, b, a, (0, k + 1, 18, k + ROW - 1))
arch_b, arch_a = load('before', 'dark_archive'), load('after', 'dark_archive')
for k in range(1, 6):
    icons('archive row %d' % k, arch_b, arch_a, (0, TOP + k * ROW + 1, 18, TOP + (k + 1) * ROW - 1))
row('ARCHIVE columns', max(max(zone(arch_a, k, 120, 340)) for k in range(1, 6)) <= 142, 'brightest %s' % [max(zone(arch_a, k, 120, 340)) for k in range(1, 6)])
if os.path.exists(os.path.join(root, 'after', 'dark_sftp.png')):
    sb, sa = load('before', 'dark_sftp'), load('after', 'dark_sftp')
    for k in range(1, 6):
        icons('sftp row %d' % k, sb, sa, (0, TOP + k * ROW + 1, 18, TOP + (k + 1) * ROW - 1))
for v, w, area in (('icons', 'dark_icons', (75, 0, 700, 36)), ('icons 2nd line', 'dark_icons', (0, 75, 250, 110))):
    icons(v, load('before', w), load('after', w), area)
for run in ('before', 'after'):  # nothing returns to its full colours after the reading in the background
    m = load(run, 'dark_many')
    print('    brightest pixel of 400 icons read in the background, %s: %d' % (run, m[:, :700].max()))
row('MANY after the reading', load('after', 'dark_many')[:, 75:700].max() <= 219 and load('after', 'dark_manyend')[70:480, 75:560].max() <= 219, 'nothing brighter than 219 (full colours: 255)')
th = load('after', 'dark_thumbs')
tb = load('before', 'dark_thumbs')
row('THUMBNAIL picture', (th[150:235, 240:330] == tb[150:235, 240:330]).all() and th[150:235, 240:330].max() >= 250, 'the picture itself is not dimmed')
icons('thumbs folder', tb, th, (145, 30, 200, 70))
ti, tj = load('before', 'dark_tiles'), load('after', 'dark_tiles')
icons('tiles', ti, tj, (170, 8, 218, 50))
icons('tiles, hidden file', ti, tj, (170, 60, 212, 105))
br, bs = load('before', 'dark_brief'), load('after', 'dark_brief')
icons('brief', br, bs, (0, 5 * ROW + 1, 18, 9 * ROW - 1))
tr, ts = load('before', 'dark_tree'), load('after', 'dark_tree')
icons('tree', tr, ts, (20, 90, 37, 300))
for d in (120, 144):  # with the sizes of the scaling: a fringe would be a pixel far from the rule
    x, y = load('before', 'dark_dpi%d' % d), load('after', 'dark_dpi%d' % d)
    size = 16 * d // 96
    icons('%d dpi' % d, x, y, (1, 60, size, 280))
    x, y = load('before', 'dark_dpi%d_icons' % d), load('after', 'dark_dpi%d_icons' % d)
    icons('%d dpi, large' % d, x, y, (75 * d // 96, 0, 460, 32 * d // 96 + 2))

# --- the theme changed while running ----------------------------------------------------------------
same('LIVE dark-default-dark', load('after', 'dark_live0'), load('after', 'dark_live2'))
same('LIVE default-dark-default', load('after', 'default_live0'), load('after', 'default_live2'))
same('LIVE default -> dark = started dark', load('after', 'default_live1'), load('after', 'dark_live0'))
same('LIVE dark -> default = started default', load('after', 'dark_live1'), load('after', 'default_live0'))

# --- header, information line, tab ------------------------------------------------------------------
pb, pa = load('before', 'dark_panel'), load('after', 'dark_panel')
head = pa[54:70, 1:cols[2]]
row('HEADER', 165 <= head[..., 0].max() <= 176, 'brightest %d, wanted 176 (before %d)' % (head.max(), pb[54:70, 1:cols[2]].max()))
info = pa[600:618, 5:730]
row('INFORMATION LINE', 165 <= info.max() <= 176, 'brightest %d, wanted 176 (before %d)' % (info.max(), pb[600:618, 5:730].max()))
icons('tab', pb, pa, (17, 8, 34, 24), tuple(int(v) for v in pb[12, 60 + 40]), 4)
same('TAB, PATH LINE', np.where(np.zeros_like(pb[:52, 36:670]) > 0, 0, pb[:52, 36:670]), pa[:52, 36:670], '(the text of the tab and the path line)')

# --- backgrounds: where nothing is drawn ------------------------------------------------------------
same('BACKGROUND', b[300:, :], a[300:, :])
# --- buttons (ftp550.ps1) ----------------------------------------------------------------------------
# the outline of a state is read from its straight part: the brightest pixel of the second row, in the middle
ARC = ((2, 2), (3, 2), (2, 3), (4, 2), (2, 4))
for f in sorted(f[:-4] for f in os.listdir(os.path.join(root, 'after')) if f.startswith('dark_btn') and not f.endswith('_dialog.png')):
    a, b = load('after', f), load('before', f)
    h, w = a.shape[:2]
    ring = a[1, w // 2].max()
    at = [((x if c % 2 == 0 else w - 1 - x), (y if c < 2 else h - 1 - y)) for c in range(4) for x, y in ARC]
    now, old = [a[y, x].max() for x, y in at], [b[y, x].max() for x, y in at]
    d = (a != b).any(axis=2)
    for x, y in at:
        d[y, x] = False
    exact = '_rest' not in f or all(a[y, x].tolist() == [ring] * 3 for x, y in ((2, 2), (3, 2), (2, 3), (w - 3, 2), (2, h - 3), (w - 3, h - 3)))
    row('BUTTON ' + f[5:], max(now) <= ring and not d.any() and exact, 'outline %02X, brightest corner %02X -> %02X, other pixels changed %d' % (ring, max(old), max(now), d.sum()))
for f in sorted(f[:-4] for f in os.listdir(os.path.join(root, 'after')) if f.startswith('default_btn')):
    same('DEFAULT ' + f[8:], load('before', f), load('after', f))

# --- the wait windows of FTP --------------------------------------------------------------------------
for kind in ('dark_login', 'dark_list'):
    for run in ('before', 'after'):
        names = sorted(f[:-4] for f in os.listdir(os.path.join(root, run)) if f.startswith(kind + '_0'))
        light, inks = [], []
        for n in names:
            m = load(run, n)
            light.append(float((m.min(axis=2) > 200).mean()))
            top = m[:int(m.shape[0] * (0.72 if 'list' in kind else 1))]
            inks.append(int((top.max(axis=2) > 200).sum()))
        text = '%d pictures, share of light pixels %.3f to %.3f, pixels of the texts %d to %d, background %s' % (len(names), min(light), max(light), min(inks), max(inks), tuple(int(v) for v in m[2, 2]))
        if run == 'before':
            print('    before: %s %s' % (kind, text))
        else:
            row('WAIT ' + kind, max(light) < 0.05 and min(inks) > 150 and max(m[2, 2]) < 70, text)
for kind in ('default_login', 'default_list'):
    x, y = load('before', kind + '_020'), load('after', kind + '_020')
    same('DEFAULT ' + kind, x[:60], y[:60], '(above the texts that change)')
print('FAIL rows: %d' % fails)
sys.exit(fails)
