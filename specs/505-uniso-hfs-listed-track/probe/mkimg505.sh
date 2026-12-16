#!/bin/sh
# Feature 505: the seed sessions of iso505_probe.ps1, made in WSL Ubuntu by xorriso (fetched without root
# into ~/tc-xorriso once, as features 322 / 329 / 332 / 349 / 500) and genisoimage (~/tc-genisoimage, as
# 328 / 329 / 330 / 334).
# $1 = the output folder (a /mnt/... path inside the probe's fixture)
# The HFS+ tree of each hybrid (ISO 9660 + HFS+, no Rock Ridge / Joliet; /a and /m hidden from the ISO
# 9660 part, so the HFS+ part holds them alone):
#   a/one.txt (ONE<v>), m/e0001 .. m/e0700 (empty - 700 catalog records, so that m/zz.txt's record index
#   is above the sector count of the data track), m/zz.txt (ZZ<v>), top.txt (TOP<v>); <v> = A or B
# Writes: hyb_a.iso  (volume id TC505A, addressed from sector 0)
#         s1.iso     (genisoimage, plain ISO 9660, volume id TC505Q: q.bin = 3000 sectors of 'Q' - more
#                     sectors than the hybrid's catalog has records)
#         hyb_b0.iso (volume id TC505B, addressed from sector 0; img505.py relocate addresses its ISO 9660
#                     part from b.lba (after s1.iso) or c.lba (after hyb_a.iso) for a second session)
#         hyb_d0.iso (as hyb_b0.iso, B contents, but volume id TC505A - session 1's name; relocated from
#                     c.lba)
#         udf2.iso   (genisoimage -udf -C 0,<b.lba>, volume id TC505U: u.txt (UDF1), top.txt (TOPU) - a
#                     UDF + ISO 9660 second session after s1.iso)
#         b.lba, c.lba (the first sector of the second session after s1.iso / hyb_a.iso, as text)
set -e
D="$HOME/tc-xorriso"
X="$D/root"
if [ ! -x "$X/usr/bin/xorriso" ]; then
    mkdir -p "$D"
    cd "$D"
    apt-get download xorriso libisoburn1t64 libisofs6t64 libburn4t64 >/dev/null 2>&1
    mkdir -p root
    for f in ./*.deb; do dpkg -x "$f" root; done
    cd - >/dev/null
fi
G="$HOME/tc-genisoimage"
if [ ! -x "$G/root/usr/bin/genisoimage" ]; then
    mkdir -p "$G"
    cd "$G"
    apt-get download genisoimage >/dev/null 2>&1
    for f in ./*.deb; do dpkg -x "$f" root; done
    cd - >/dev/null
fi
XO="env LD_LIBRARY_PATH=$X/usr/lib/x86_64-linux-gnu $X/usr/bin/xorriso"
GI="$G/root/usr/bin/genisoimage"
out="$1"

tree() {
    rm -rf "$1"
    mkdir -p "$1/a" "$1/m"
    printf 'ONE%s' "$2" > "$1/a/one.txt"
    i=1
    while [ $i -le 700 ]; do
        : > "$1/m/$(printf 'e%04d' $i)"
        i=$((i + 1))
    done
    printf 'ZZ%s' "$2" > "$1/m/zz.txt"
    printf 'TOP%s' "$2" > "$1/top.txt"
}

rm -f "$out/hyb_a.iso" "$out/s1.iso" "$out/hyb_b0.iso" "$out/hyb_d0.iso" "$out/udf2.iso" "$out/b.lba" "$out/c.lba"

tree "$out/srcA" A
$XO -outdev "$out/hyb_a.iso" -volid TC505A -rockridge off -joliet off -hfsplus on -map "$out/srcA" / -hide iso_rr /a /m -- >/dev/null 2>&1

rm -rf "$out/srcQ"
mkdir -p "$out/srcQ"
head -c $((3000 * 2048)) /dev/zero | tr '\0' 'Q' > "$out/srcQ/q.bin"
$GI -quiet -V TC505Q -o "$out/s1.iso" "$out/srcQ"
n=$(( $(stat -c %s "$out/s1.iso") / 2048 ))
printf '%s' "$n" > "$out/b.lba"

tree "$out/srcB" B
# xorriso refuses a later session with HFS+ ("May not grow ISO image while -hfsplus is enabled"): the
# hybrid is made from sector 0 and img505.py relocate addresses its ISO 9660 part from b.lba / c.lba
$XO -outdev "$out/hyb_b0.iso" -volid TC505B -rockridge off -joliet off -hfsplus on -map "$out/srcB" / -hide iso_rr /a /m -- >/dev/null 2>&1
# hyb_d0.iso: the B tree under session 1's volume name TC505A (a later session of the same disc)
$XO -outdev "$out/hyb_d0.iso" -volid TC505A -rockridge off -joliet off -hfsplus on -map "$out/srcB" / -hide iso_rr /a /m -- >/dev/null 2>&1
c=$(( $(stat -c %s "$out/hyb_a.iso") / 2048 ))
printf '%s' "$c" > "$out/c.lba"

rm -rf "$out/srcU"
mkdir -p "$out/srcU"
printf 'UDF1' > "$out/srcU/u.txt"
printf 'TOPU' > "$out/srcU/top.txt"
$GI -quiet -udf -V TC505U -C 0,$n -o "$out/udf2.iso" "$out/srcU"

rm -rf "$out/srcA" "$out/srcB" "$out/srcQ" "$out/srcU"
ls "$out"
