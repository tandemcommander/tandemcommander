import re
import sys

ENTRY = re.compile(r'\{"([^"]+)", (true|false), "([^"]*)", (\d+),\n((?:\s+"(?:[^"\\]|\\.)*"\n?)+)\}')
PIECE = re.compile(r'"((?:[^"\\]|\\.)*)"')


def load(p):
    t = open(p, encoding="utf-8-sig").read()
    d = {}
    for m in ENTRY.finditer(t):
        d[m.group(1)] = (m.group(3), "".join(PIECE.findall(m.group(5))))
    return d


a = load(sys.argv[1])
b = load(sys.argv[2])
same = diff = missing = 0
for k, v in b.items():
    if k not in a:
        missing += 1
        continue
    if a[k][1] == v[1]:
        same += 1
    else:
        diff += 1
        if diff <= 4:
            print("DIFF", k, "\n committed:", a[k][1][:300], "\n mine     :", v[1][:300])
print("committed", len(a), "mine", len(b), "same", same, "diff", diff, "not-in-committed", missing)
