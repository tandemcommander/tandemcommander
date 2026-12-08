# compares the texts of two generated matrices by case id (linear; the reviewer's cmp.py regex is too slow here)
import re
import sys

STR = re.compile(r'"((?:[^"\\]|\\.)*)"')


def load(p):
    d = {}
    cur, parts = None, []
    for line in open(p, encoding="utf-8-sig"):
        s = line.strip()
        if s.startswith('{"') and (", true, " in s or ", false, " in s):
            if cur:
                d[cur[0]] = (cur[1], "".join(parts))
            m = STR.findall(s)
            cur, parts = (m[0], m[1]), []
            continue
        if cur and s.startswith('"'):
            ps = STR.findall(s)
            if s.endswith("},") and len(ps) == 1 and line.startswith("         \"") and parts and not s.startswith('"' + "") is None:
                pass
            parts.extend(ps)
        if s == "};":
            if cur:
                d[cur[0]] = (cur[1], "".join(parts))
            cur = None
    return d


a, b = load(sys.argv[1]), load(sys.argv[2])
same = diff = new = 0
for k, v in b.items():
    if k not in a:
        new += 1
    elif a[k][1] == v[1]:
        same += 1
    else:
        diff += 1
        if diff <= 5:
            print("DIFF", k, "\n old:", a[k][1][:300], "\n new:", v[1][:300])
missing = [k for k in a if k not in b]
print("old", len(a), "new", len(b), "same", same, "diff", diff, "new-only", new, "old-only", len(missing), missing[:5])
