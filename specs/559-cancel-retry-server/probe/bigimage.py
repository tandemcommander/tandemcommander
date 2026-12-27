# An exFAT disk image (an ordinary file) with one deleted file big.bin of <megabytes>, whose bytes say their position.
#   python bigimage.py <image> <megabytes>      prints the SHA-256 of the file
import hashlib
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "114-undelete-names", "probe"))
sys.dont_write_bytecode = True
from make_images import SECTOR, exfat_file_set, u16  # noqa: E402

path, size = sys.argv[1], int(sys.argv[2]) << 20
shift = 6  # 32 KB clusters
cluster = SECTOR << shift
need = size // cluster
clusters = need + 64
fat_off, heap_off = 24, 1024
fat_len = (clusters * 4 + 8 + SECTOR - 1) // SECTOR
assert fat_off + fat_len <= heap_off
volume = heap_off + (clusters << shift)

boot = bytearray(SECTOR)
boot[0:3] = b"\xEB\x76\x90"
boot[3:11] = b"EXFAT   "
struct.pack_into("<QQIIIIIIHHBBBBB", boot, 64, 0, volume, fat_off, fat_len, heap_off, clusters, 5, 0x559559, 0x0100, 0, 9, shift, 1, 0x80, 0)
boot[510:512] = b"\x55\xAA"
bitmap = bytearray((clusters + 7) // 8)
bitmap[0] = 0x0F  # bitmap 2, upcase 3, free 4, root 5
upcase = b"".join(struct.pack("<H", ord(chr(c).upper()) if "a" <= chr(c) <= "z" else c) for c in range(128))
check = 0
for b in upcase:
    check = ((((check << 31) & 0xFFFFFFFF) | (check >> 1)) + b) & 0xFFFFFFFF
root = struct.pack("<BB11H8s", 0x83, 5, *(u16("TC559") + [0] * 6), b"\0" * 8)
root += struct.pack("<BB18sIQ", 0x81, 0, b"\0" * 18, 2, len(bitmap))
root += struct.pack("<B3sI12sIQ", 0x82, b"\0" * 3, check, b"\0" * 12, 3, len(upcase))
root += exfat_file_set(u16("big.bin"), 8, size, True)
sha = hashlib.sha256()
with open(path, "wb") as f:
    f.truncate(volume * SECTOR)
    f.seek(0)
    f.write(boot)
    f.seek(fat_off * SECTOR)
    f.write(struct.pack("<6I", 0xFFFFFFF8, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0, 0xFFFFFFFF))
    for number, data in ((2, bitmap), (3, upcase), (5, root)):
        f.seek(heap_off * SECTOR + (number - 2) * cluster)
        f.write(data)
    f.seek(heap_off * SECTOR + 6 * cluster)
    for i in range(0, size, 1 << 20):
        part = struct.pack("<131072Q", *range(i + 1, i + 1 + (1 << 20), 8))
        sha.update(part)
        f.write(part)
print(sha.hexdigest().upper())
