# SPDX-FileCopyrightText: 2026 Tandem Commander contributors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Feature 485 probe fixtures: python mkfix485.py <folder>; prints ok.

A real 64 x 48 JPEG picture (Pillow) with the crafted Exif blocks of make_cve_inputs.py put in
as its APP1 segment right after SOI - a photo PictView opens and whose Exif window reads the block:

    control.jpg      a valid block (Make, PrimaryChromaticities, XPTitle, a Nikon maker note)
    rational.jpg     PrimaryChromaticities with 60 RATIONAL components (CVE-2012-2814 class)
    xp.jpg           XPTitle of 8 bytes without a terminating 0 (CVE-2012-2813)
    nikon.jpg        Nikon maker note, lens with zero denominators (CVE-2012-2837)

Every block also carries Orientation 1, so the picture is shown as stored.
"""
import io
import os
import struct
import sys

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_cve_inputs as m  # noqa: E402

ORIENT = (0x0112, 3, 1, struct.pack("<H", 1))
MAKE = (0x010F, 2, 6, b"NIKON\0")


def picture():
    im = Image.new("RGB", (64, 48), (40, 120, 200))
    b = io.BytesIO()
    im.save(b, "JPEG", quality=90)
    return b.getvalue()


def with_exif(jpeg, tiff):
    block = b"Exif\0\0" + tiff
    app1 = b"\xFF\xE1" + struct.pack(">H", len(block) + 2) + block
    assert jpeg[:2] == b"\xFF\xD8"
    return jpeg[:2] + app1 + jpeg[2:]


def main():
    d = sys.argv[1]
    os.makedirs(d, exist_ok=True)
    pic = picture()
    mn = m.nikon_v2_makernote([(1, 0), (1, 0), (1, 0), (1, 0)])
    mn_ok = m.nikon_v2_makernote([(180, 10), (550, 10), (35, 10), (56, 10)])
    files = {
        "control.jpg": m.tiff(
            [MAKE, ORIENT, (0x013F, 5, 2, m.rationals([(64, 100), (33, 100)])),
             (0x9C9B, 1, 10, "ABCD".encode("utf-16-le") + b"\0\0")],
            [(0x927C, 7, len(mn_ok), mn_ok)]),
        "rational.jpg": m.tiff([MAKE, ORIENT, (0x013F, 5, 60, m.rationals([(10, 0)] + [(1, 0)] * 59))]),
        "xp.jpg": m.tiff([MAKE, ORIENT, (0x9C9B, 1, 8, "ABCD".encode("utf-16-le"))]),
        "nikon.jpg": m.tiff([MAKE, ORIENT], [(0x927C, 7, len(mn), mn)]),
    }
    for name, t in files.items():
        with open(os.path.join(d, name), "wb") as f:
            f.write(with_exif(pic, t))
    # each file must still be a picture Pillow opens with its Exif block
    for name in files:
        with Image.open(os.path.join(d, name)) as im:
            im.load()
            assert im.size == (64, 48) and im.getexif().get(0x0112) == 1, name
    print("ok")


if __name__ == "__main__":
    main()
