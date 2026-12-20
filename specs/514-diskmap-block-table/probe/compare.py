"""Feature 514: compares the maps of two probe runs pixel by pixel (<shots>\\<a>_map*.bmp against <b>_map*.bmp).

The line with the painting times, which a Debug build draws at the top left of the view (y 58-80), is left out.
Usage: python compare.py [--shots <folder>] [<label a> <label b>]; exit code 0 = identical.
"""
import os
import sys

from PIL import Image, ImageChops

a = [x for x in sys.argv[1:]]
shots = os.path.join(os.environ["TEMP"], "tc514", "shots")
if a[:1] == ["--shots"]:
    shots, a = a[1], a[2:]
one, two = a or ("before", "after")
bad = 0
for n in ("map0", "map1", "map_again"):
    i, j = (Image.open(os.path.join(shots, "%s_%s.bmp" % (x, n))).convert("RGB") for x in (one, two))
    same = i.size == j.size
    if same:
        for k in (i, j):
            k.paste((0, 0, 0), (0, 58, i.width, 80))
        box = ImageChops.difference(i, j).getbbox()
        same = box is None
    print("%-4s %-10s %s %s, %d colours%s" % ("PASS" if same else "FAIL", n, i.size, j.size, len(i.getcolors(1 << 24)), "" if same else ", differs in %s" % (box,)))
    bad += not same
sys.exit(bad != 0)
