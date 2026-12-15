#!/bin/sh
# Feature 500: the seed image of iso500_probe.ps1, made by xorriso in WSL Ubuntu (fetched without root
# into ~/tc-xorriso once, as features 322 / 329 / 332 / 349).
# $1 = the output folder (a /mnt/... path inside the probe's fixture)
# The tree: a/link1.txt (empty), b/link2.txt (empty), b/plain.txt (P), c/dlink (empty),
#           pd/iNode101 (LINKED), pdd/dir_7/in.txt (IN), top.txt (TOP).
# img500.py turns pd into the hard-link folder "<4 x U+0000>HFS+ Private Data", pdd into the directory
# hard-link folder ".HFS+ Private Directory Data<CR>", and the empty files into hard links (TN1150).
# Writes: hfs.iso (xorriso -hfsplus on, no Rock Ridge / Joliet: ISO 9660 + HFS+, volume id TC500; every
#         entry but top.txt hidden from the ISO 9660 part - the HFS+ part holds the tree).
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
src="$out/src500"
rm -rf "$src"
mkdir -p "$src/a" "$src/b" "$src/c" "$src/pd" "$src/pdd/dir_7"
: > "$src/a/link1.txt"
: > "$src/b/link2.txt"
printf 'P' > "$src/b/plain.txt"
: > "$src/c/dlink"
printf 'LINKED' > "$src/pd/iNode101"
printf 'IN' > "$src/pdd/dir_7/in.txt"
printf 'TOP' > "$src/top.txt"
rm -f "$out/hfs.iso"
$XO -outdev "$out/hfs.iso" -volid TC500 -rockridge off -joliet off -hfsplus on -map "$src" / -hide iso_rr /a /b /c /pd /pdd -- >/dev/null 2>&1
rm -rf "$src"
ls "$out"
