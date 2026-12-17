"""Feature 512, finding N-B of UI checker B (iteration 3): masks the window frame
of every capture read from a top-level window's window DC.

On the hidden desktop a BitBlt from GetWindowDC of a top-level window returns,
in the frame the window does not paint itself (title bar, borders - drawn by
DWM), whatever is on the maintainer's real screen at that place. This script
fills that frame with neutral grey: the top 31 rows (border + caption at 96 DPI)
and 8 columns / rows at the left, right and bottom. The rule over-hides on
purpose (a dialog loses one row / column of its own edge) - it never leaks.

Targets (tracked and untracked files of the feature, found by name and by the run's index notes):
  * <id>-window-surface__<theme>.png   whole window read from the window DC
  * diag_*/<slug>__<theme>__surface.png and diag-surface.png
  * index rows noting a retake from the window DC ("captured again from the
    window DC") or a whole sheet read from it ("read from the window DC (BitBlt)")
Popup menu (-surface) and control-crop (core-config-*-surface) captures have no
frame and are not touched.

  python privacy512.py <feature dir> [--check]
--check only reports which files still have an unmasked frame (exit 1 if any).
"""
import csv, os, subprocess, sys
from PIL import Image

TOP, SIDE = 31, 8
GREY = (128, 128, 128)


def targets(root):
    files = subprocess.run(['git', 'ls-files', '-co', '--exclude-standard', '*.png'], cwd=root, capture_output=True, text=True, check=True).stdout.split('\n')
    files = [f for f in files if f.strip()]
    out = set()
    for f in files:
        b = os.path.basename(f)
        if '-window-surface__' in b or b.endswith('__surface.png') or b == 'diag-surface.png':
            out.add(f)
    fs = set(files)
    idx = subprocess.run(['git', 'ls-files', '-co', '--exclude-standard', '*index*.tsv'], cwd=root, capture_output=True, text=True, check=True).stdout.split('\n')
    for i in [x for x in idx if x.strip()]:
        d = os.path.dirname(i)
        with open(os.path.join(root, i), encoding='utf-8', errors='replace') as fh:
            for row in csv.reader(fh, delimiter='\t', quoting=csv.QUOTE_NONE):
                if len(row) < 7:
                    continue
                note = row[6]
                if 'captured again from the window DC' in note or 'read from the window DC (BitBlt)' in note:
                    p = (d + '/' + row[2]) if d else row[2]
                    if p in fs:
                        out.add(p)
    return sorted(out)


def masked(im):
    w, h = im.size
    px = im.load()
    for y in range(h):
        for x in range(w):
            if y < TOP or x < SIDE or x >= w - SIDE or y >= h - SIDE:
                if px[x, y][:3] != GREY:
                    return False
    return True


def mask(im):
    w, h = im.size
    from PIL import ImageDraw
    d = ImageDraw.Draw(im)
    d.rectangle([0, 0, w - 1, min(TOP, h) - 1], fill=GREY)
    d.rectangle([0, 0, min(SIDE, w) - 1, h - 1], fill=GREY)
    d.rectangle([max(0, w - SIDE), 0, w - 1, h - 1], fill=GREY)
    d.rectangle([0, max(0, h - SIDE), w - 1, h - 1], fill=GREY)
    return im


def main():
    root = sys.argv[1]
    check = '--check' in sys.argv
    ts = targets(root)
    left = 0
    for f in ts:
        p = os.path.join(root, f)
        im = Image.open(p).convert('RGB')
        if masked(im):
            continue
        if check:
            print('UNMASKED', f)
            left += 1
            continue
        mask(im).save(p)
        print('masked', f)
    print(f'targets {len(ts)}, unmasked {left}' if check else f'targets {len(ts)}')
    return 1 if left else 0


if __name__ == '__main__':
    sys.exit(main())
