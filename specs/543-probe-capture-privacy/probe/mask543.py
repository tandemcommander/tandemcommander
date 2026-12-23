#!/usr/bin/env python3
r"""Feature 543: the parts of committed pictures that showed the maintainer's screen or private names, painted grey.

masks543.tsv, one line each:  file or glob <TAB> rules (separated by ';') <TAB> what was hidden
    below:<y>              everything from the line y down
    rect:<x>,<y>,<w>,<h>   a rectangle
    frame:<l>,<t>,<r>,<b>,<c>  strips along the four edges and a c x c square in each corner

Usage:
  python mask543.py            paint the masks (a second run changes nothing)
  python mask543.py --check    exit 1 when a pixel of a mask is not grey, or a file is missing
Needs Pillow. Grey is (128,128,128), as in tools/probe_capture.cs.
"""
import glob
import os
import sys

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
GREY = (128, 128, 128)


def boxes(rules, w, h):
    for rule in rules.split(";"):
        kind, _, arg = rule.strip().partition(":")
        v = [int(x) for x in arg.split(",")]
        if kind == "below":
            yield 0, v[0], w, h
        elif kind == "rect":
            yield v[0], v[1], v[0] + v[2], v[1] + v[3]
        elif kind == "frame":
            l, t, r, b, c = v
            yield from ((0, 0, l, h), (0, 0, w, t), (w - r, 0, w, h), (0, h - b, w, h))
            yield from ((0, 0, l + c, t + c), (w - r - c, 0, w, t + c))
            if b:
                yield from ((0, h - b - c, l + c, h), (w - r - c, h - b - c, w, h))
        else:
            raise SystemExit("unknown rule: " + rule)


def main():
    if len(sys.argv) > 1 and sys.argv[1] != "--check":
        print(__doc__)
        return 0 if sys.argv[1] in ("-h", "--help") else 2
    check, bad, n, changed = len(sys.argv) > 1, 0, 0, 0
    with open(os.path.join(HERE, "masks543.tsv"), encoding="utf-8") as f:
        lines = [x.rstrip("\n").split("\t") for x in f if x.strip() and not x.startswith("#")]
    for pattern, rules, _ in lines:
        files = sorted(glob.glob(os.path.join(ROOT, *pattern.split("/"))))
        if not files:
            print("missing: " + pattern)
            bad += 1
        for p in files:
            n += 1
            src = Image.open(p)
            im = src.convert("RGB")
            areas = [(max(0, a), max(0, b), min(im.width, c), min(im.height, d)) for a, b, c, d in boxes(rules, *im.size)]
            areas = [a for a in areas if a[2] > a[0] and a[3] > a[1]]
            if all(im.crop(a).getextrema() == ((128, 128),) * 3 for a in areas):
                continue
            if check:
                print("not masked: " + os.path.relpath(p, ROOT))
                bad += 1
                continue
            d = ImageDraw.Draw(im)
            for a in areas:
                d.rectangle((a[0], a[1], a[2] - 1, a[3] - 1), fill=GREY)
            im.save(p, optimize=True)  # a new file: no text chunk, thumbnail or alpha of the old one stays
            changed += 1
    print("%d pictures, %d changed, %d findings" % (n, changed, bad))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
