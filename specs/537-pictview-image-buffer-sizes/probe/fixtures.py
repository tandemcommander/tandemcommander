"""Feature 537: small image files whose headers claim huge sizes (the pixels are missing or
compress to almost nothing). Usage: fixtures.py <output folder>"""
import os
import struct
import sys
import zlib

OUT = sys.argv[1]
os.makedirs(OUT, exist_ok=True)


def save(name, data):
    with open(os.path.join(OUT, name), 'wb') as f:
        f.write(data)


def png(w, h):
    def chunk(t, d):
        return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xFFFFFFFF)
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 1, 0, 0, 0, 0)) +
            chunk(b'IDAT', zlib.compress(b'\0' * 4096)) + chunk(b'IEND', b''))


def bmp(w, h, bpp=1, dx=2835, dy=2835):
    pal = b'\0\0\0\0\xff\xff\xff\0' if bpp == 1 else b''
    off = 54 + len(pal)
    return (struct.pack('<2sIHHI', b'BM', off + 4096, 0, 0, off) +
            struct.pack('<IiiHHIIiiII', 40, w, h, 1, bpp, 0, 0, dx, dy, len(pal) // 4, 0) + pal + b'\0' * 4096)


def tiff(w, h):
    tags = [(256, 4, w), (257, 4, h), (258, 3, 1), (259, 3, 1), (262, 3, 1), (273, 4, 8), (277, 3, 1),
            (278, 4, h), (279, 4, 4096)]
    ifd = struct.pack('<H', len(tags))
    for t, ty, v in tags:
        ifd += struct.pack('<HHI', t, ty, 1) + (struct.pack('<HH', v, 0) if ty == 3 else struct.pack('<I', v))
    return struct.pack('<2sHI', b'II', 42, 8 + 4096) + b'\0' * 4096 + ifd + b'\0' * 4


save('bmp_10x10.bmp', bmp(10, 10))
save('bmp_flat_1000x1.bmp', bmp(1000, 1, 1, 2835, 11811))  # 72 x 300 dpi: shown 0 points high
SIZES = [(65536, 16385), (40000, 30000), (0x40000010, 1), (0x40000001, 4), (1, 0x40000010), (0x90000000, 1), (30000, 30000)]
for w, h in SIZES:
    save('png_%dx%d.png' % (w, h), png(w, h))
    if w <= 0x7FFFFFFF:  # a signed field in a BMP
        save('bmp_%dx%d.bmp' % (w, h), bmp(w, h))
    save('tif_%dx%d.tif' % (w, h), tiff(w, h))
