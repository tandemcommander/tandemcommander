#!/bin/sh
# Feature 509: the one seed iso509_probe.ps1 adds to feature 505's (mkimg505.sh runs first and fetches
# genisoimage without root into ~/tc-genisoimage).
# $1 = the output folder (a /mnt/... path inside the probe's fixture)
# Writes: udf1.iso (genisoimage -udf, UDF + ISO 9660, volume id TC509V, addressed from sector 0: v.txt
#                   (VVV1), top.txt (TOPV)) - an earlier session with a UDF part
#         v.lba    (the first sector of a second session after udf1.iso, as text)
set -e
G="$HOME/tc-genisoimage"
GI="$G/root/usr/bin/genisoimage"
out="$1"
rm -f "$out/udf1.iso" "$out/v.lba"
rm -rf "$out/srcV"
mkdir -p "$out/srcV"
printf 'VVV1' > "$out/srcV/v.txt"
printf 'TOPV' > "$out/srcV/top.txt"
$GI -quiet -udf -V TC509V -o "$out/udf1.iso" "$out/srcV"
n=$(( $(stat -c %s "$out/udf1.iso") / 2048 ))
printf '%s' "$n" > "$out/v.lba"
rm -rf "$out/srcV"
ls "$out/udf1.iso" "$out/v.lba"
