"""Feature 454 test phase G2: compares two CRT debug-heap dumps of tree454_heap.ps1 (probe seam op 13).

Usage: python tree454_heapdiff.py heap_a.txt heap_b.txt [--top N]

Prints the allocation sites (file(line), or <no file> for blocks allocated without one, e.g. by the STL)
whose live bytes changed between the dumps, with their block counts; then the blocks of each changed
site whose size is not present at the other dump (a block reallocated larger keeps the count and changes
the size), with their request numbers and first bytes.
"""
import re
import sys
from collections import defaultdict

# "file(line) : {req} normal block at 0x..., N bytes long." or "{req} normal block at ..." (no file)
HEAD = re.compile(r"^(?:(.*)\((\d+)\)\s*:\s*)?\{(\d+)\}\s*(normal|client) block at (0x[0-9A-Fa-f]+), (?:subtype [0-9a-fA-F]+, )?(\d+) bytes long\.")


def parse(path, handles=None):
    blocks = []
    with open(path, encoding="latin-1") as f:
        last = None
        for line in f:
            if line.startswith("HND\t"):
                if handles is not None:
                    p = line.rstrip("\r\n").split("\t")
                    handles.append({"site": "%s(%s)" % (p[1], p[2]), "type": p[3], "origin": p[4], "handle": p[5]})
                continue
            m = HEAD.match(line)
            if m:
                last = {
                    "req": int(m.group(3)),
                    "site": (m.group(1) or "<no file>") + ("(" + m.group(2) + ")" if m.group(2) else ""),
                    "kind": m.group(4),
                    "addr": m.group(5),
                    "size": int(m.group(6)),
                    "data": "",
                }
                blocks.append(last)
            elif last is not None and line.startswith(" Data:"):
                last["data"] = line[6:].strip()
    return blocks


def main():
    ha, hb = [], []
    a = parse(sys.argv[1], ha)
    b = parse(sys.argv[2], hb)
    if ha or hb:
        print("HANDLES monitor: A %d entries, B %d entries" % (len(ha), len(hb)))
        ca, cb = defaultdict(int), defaultdict(int)
        for h in ha:
            ca[(h["site"], h["type"], h["origin"])] += 1
        for h in hb:
            cb[(h["site"], h["type"], h["origin"])] += 1
        diff = sorted(((cb[k] - ca[k], k) for k in set(ca) | set(cb) if cb[k] != ca[k]), key=lambda x: -abs(x[0]))
        for d, k in diff[:20]:
            print("  %+5d  %s type=%s origin=%s  (A %d, B %d)" % (d, k[0], k[1], k[2], ca[k], cb[k]))
    top = 15
    if "--top" in sys.argv:
        top = int(sys.argv[sys.argv.index("--top") + 1])
    print("A: %d blocks, %d bytes; B: %d blocks, %d bytes" % (len(a), sum(x["size"] for x in a), len(b), sum(x["size"] for x in b)))
    ga, gb = defaultdict(list), defaultdict(list)
    for x in a:
        ga[x["site"]].append(x)
    for x in b:
        gb[x["site"]].append(x)
    rows = []
    for site in set(ga) | set(gb):
        ca, cb = len(ga[site]), len(gb[site])
        sa, sb = sum(x["size"] for x in ga[site]), sum(x["size"] for x in gb[site])
        if sa != sb or ca != cb:
            rows.append((sb - sa, cb - ca, site, ca, sa, cb, sb))
    rows.sort(key=lambda r: -abs(r[0]))
    print("\nsites whose live bytes changed (bytes delta, blocks delta, site, A blocks/bytes, B blocks/bytes):")
    for r in rows[:top]:
        print("  %+9d B %+5d blk  %s   A %d/%d  B %d/%d" % r)
    print("\nper changed site: blocks whose size appears only in A or only in B (count constant = a block grew):")
    for r in rows[:top]:
        site = r[2]
        sizes_a = defaultdict(int)
        sizes_b = defaultdict(int)
        for x in ga[site]:
            sizes_a[x["size"]] += 1
        for x in gb[site]:
            sizes_b[x["size"]] += 1
        only_a = [x for x in ga[site] if sizes_a[x["size"]] > sizes_b.get(x["size"], 0)]
        only_b = [x for x in gb[site] if sizes_b[x["size"]] > sizes_a.get(x["size"], 0)]
        print("  %s" % site)
        for tag, lst in (("A", only_a), ("B", only_b)):
            lst = sorted(lst, key=lambda x: -x["size"])[:8]
            for x in lst:
                print("     %s {%d} %d bytes %s data %s" % (tag, x["req"], x["size"], x["addr"], x["data"][:120]))
    print("\nlargest blocks in B:")
    for x in sorted(b, key=lambda x: -x["size"])[:top]:
        print("  {%d} %8d bytes  %s  %s" % (x["req"], x["size"], x["site"], x["data"][:100]))


if __name__ == "__main__":
    main()
