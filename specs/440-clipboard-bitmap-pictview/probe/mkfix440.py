"""Feature 440 probe fixture: a large JPEG whose Exif Orientation is 6 (turn right).

Usage: python mkfix440.py <output.jpg> <width> <height>
Prints "ok <width>x<height>" on success. Needs Pillow (as feature 267's mkfix267.py).
"""
import sys

from PIL import Image


def main():
    out, w, h = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
    img = Image.new("RGB", (w, h), (30, 120, 200))
    # a corner mark, so a turn is visible if a person opens the file
    img.paste((240, 200, 20), (0, 0, max(1, w // 8), max(1, h // 8)))
    exif = Image.Exif()
    exif[0x0112] = 6  # Orientation: rotate 90 CW to view
    img.save(out, "JPEG", quality=80, exif=exif.tobytes())
    print("ok %dx%d" % (w, h))


if __name__ == "__main__":
    main()
