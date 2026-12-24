#!/usr/bin/env python3
"""Feature 546: compares the texts of every window in two result files of ui546_probe.ps1.

  python -I same546.py <new_1252.txt> <new_1250.txt> [--all]

The same program and language under two system code pages has to show the same texts. Numbers (sizes, times, dates,
names of temporary folders) are not compared, nor the "texts" of a list box the program draws itself (they are addresses). One row per window that differs (--all: every window); exit 1 when one does.
"""
import re
import sys

TEXT = re.compile(r"^      (.+?) \| (.*)$")
ROW = re.compile(r"^([A-Z0-9]+)\s+(.+?)\s+(PASS|FAIL|NO LETTER|NOT DRIVEN)\s")


def windows(path):
    out, texts = {}, {}
    for line in open(path, encoding="utf-8-sig").read().splitlines():
        m = TEXT.match(line)
        if m:
            t = re.sub(r"\\u([0-9A-Fa-f]{4})", lambda x: chr(int(x.group(1), 16)), m.group(2))
            if t.startswith("listbox: ") and len(t) == 12 and t[9] > "\u07ff":
                continue
            t = re.sub(r"SAL\w+\.tmp|tc546p_\w+", "<temp>", t)
            texts.setdefault(m.group(1).strip(), set()).add(re.sub(r"\d+(?:[.,]\d+)*", "#", t))
            continue
        m = ROW.match(line)
        if m and m.group(2) in texts:
            out[(m.group(1), m.group(2))] = texts.pop(m.group(2))
    return out


def main(a):
    if len(a) < 2:
        sys.exit(__doc__)
    one, two = windows(a[0]), windows(a[1])
    same = differ = 0
    for key in sorted(set(one) | set(two)):
        x, y = one.get(key), two.get(key)
        if x == y:
            same += 1
            if "--all" in a:
                print("%-10s %-32s same      %d texts" % (key[0], key[1], len(x)))
            continue
        differ += 1
        print("%-10s %-32s DIFFERENT" % key)
        for sign, only in (("  first only:  ", (x or set()) - (y or set())), ("  second only: ", (y or set()) - (x or set()))):
            for t in sorted(only)[:6]:
                print(sign + ascii(t)[1:-1][:200])
    print("windows: %d the same, %d different; texts compared: %d" % (same, differ, sum(len(t) for t in one.values())))
    return 1 if differ else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
