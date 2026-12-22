#!/bin/sh
# Feature 528: a UDF + ISO 9660 image with the tree of mkarc528.py, by genisoimage in WSL Ubuntu
# (fetched without root into ~/tc-genisoimage once, as features 328 / 505).
# $1 = output image, $2 = the deep folder (parts of 50 characters, '/'), $3 = RR: ISO 9660 with Rock Ridge names, else UDF
set -e
G="$HOME/tc-genisoimage"
if [ ! -x "$G/root/usr/bin/genisoimage" ]; then
    mkdir -p "$G"
    cd "$G"
    apt-get download genisoimage >/dev/null 2>&1
    for f in ./*.deb; do dpkg -x "$f" root; done
    cd - >/dev/null
fi
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
printf K > "$T/ok.txt"
mkdir -p "$T/$2/sub"
printf ONE > "$T/$2/one.txt"
printf TWO > "$T/$2/two.txt"
printf THREE > "$T/$2/sub/three.txt"
# -allow-limited-size alone makes a UDF tree
F="-udf -allow-limited-size"
if [ "$3" = RR ]; then F=-R; fi
"$G/root/usr/bin/genisoimage" -quiet $F -D -V TC528 -o "$1" "$T" 2>/dev/null
