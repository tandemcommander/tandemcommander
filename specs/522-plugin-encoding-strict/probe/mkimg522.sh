#!/bin/sh
# Feature 522: the seed images of enc522_probe.ps1, made in WSL Ubuntu by xorriso (fetched without root
# into ~/tc-xorriso once, as features 322 / 329 / 332 / 349 / 500 / 505). The names are ASCII
# placeholders; img522.py patches them to the lone surrogate afterwards (same length in UTF-16 units).
# $1 = the output folder (a /mnt/... path inside the probe's fixture)
# Writes: hfs0.iso  ISO 9660 + HFS+ (no Rock Ridge, no Joliet), volume id TC522H:
#                   LoneQ.txt (H1) - the only file of its folder
#         jol0.iso  ISO 9660 + Joliet (no Rock Ridge, no HFS+), volume id TC522J:
#                   aQQ.txt (J1) - the only file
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
XO="env LD_LIBRARY_PATH=$X/usr/lib/x86_64-linux-gnu $X/usr/bin/xorriso"
out="$1"

rm -rf "$out/srcH" "$out/srcJ"
rm -f "$out/hfs0.iso" "$out/jol0.iso"
mkdir -p "$out/srcH" "$out/srcJ"
printf 'H1' > "$out/srcH/LoneQ.txt"
printf 'J1' > "$out/srcJ/aQQ.txt"
$XO -outdev "$out/hfs0.iso" -volid TC522H -rockridge off -joliet off -hfsplus on -map "$out/srcH" / -- >/dev/null 2>&1
$XO -outdev "$out/jol0.iso" -volid TC522J -rockridge off -joliet on -hfsplus off -map "$out/srcJ" / -- >/dev/null 2>&1
ls -l "$out/hfs0.iso" "$out/jol0.iso"
