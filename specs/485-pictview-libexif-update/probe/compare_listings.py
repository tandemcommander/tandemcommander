# SPDX-FileCopyrightText: 2026 Tandem Commander contributors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compare what the Exif window lists for real photos with the old and the new library.

Each harness build prints, per file, every entry as EXIF.DLL hands it to the window: the number
(the Exif tag, or MakerNote id + 0x5678 with the counter of repeated ids - the number a stored
highlight uses), the title and the value. For every file the script reports:

  LOST     a number the old library listed and the new one does not (a stored highlight would
           no longer mark anything) - must be explained
  TITLE    a number listed by both with another title (the highlight now marks another entry?)
  VALUE    the same number and title, another value text
  NEW      a number only the new library lists

usage: compare_listings.py <old harness.exe> <new harness.exe> <seed list> <report file> [<old mode> <new mode>]
  the modes are the harness's list modes: "list" (the rule before 485, the default) or "list485"
"""
import collections
import subprocess
import sys


def listing(exe, path, mode="list"):
    out = subprocess.run([exe, mode, path], capture_output=True, timeout=120)
    text = out.stdout.decode("utf-8", errors="replace")
    entries = []
    for line in text.splitlines():
        if line.startswith("### ") or not line.strip():
            continue
        parts = line.split("\t")
        if len(parts) < 3:
            continue
        entries.append((int(parts[0]), parts[1], parts[2]))
    return out.returncode, entries


def by_number(entries):
    d = collections.OrderedDict()
    for n, t, v in entries:
        d.setdefault(n, []).append((t, v))
    return d


def main():
    old_exe, new_exe, seeds, report = sys.argv[1:5]
    old_mode = sys.argv[5] if len(sys.argv) > 5 else "list"
    new_mode = sys.argv[6] if len(sys.argv) > 6 else "list"
    files = [l.strip() for l in open(seeds, encoding="utf-8") if l.strip()]
    totals = collections.Counter()
    kinds = collections.Counter()
    lines = []
    for f in files:
        rc_o, old = listing(old_exe, f, old_mode)
        rc_n, new = listing(new_exe, f, new_mode)
        if rc_o or rc_n:
            lines.append("%s: exit old %d new %d" % (f, rc_o, rc_n))
            totals["exit"] += 1
        o, n = by_number(old), by_number(new)
        totals["files"] += 1
        totals["old entries"] += len(old)
        totals["new entries"] += len(new)
        name = f.split("\\")[-1]
        for num, ov in o.items():
            if num not in n:
                totals["LOST"] += 1
                kinds[("LOST", ov[0][0])] += 1
                lines.append("%s LOST  %d %s = %s" % (name, num, ov[0][0], ov[0][1]))
                continue
            nv = n[num]
            for i, (t, v) in enumerate(ov):
                if i >= len(nv):
                    totals["LOST"] += 1
                    kinds[("LOST(repeat)", t)] += 1
                    lines.append("%s LOST  %d (repeat %d) %s = %s" % (name, num, i, t, v))
                    continue
                t2, v2 = nv[i]
                if t2 != t:
                    totals["TITLE"] += 1
                    kinds[("TITLE", "%s -> %s" % (t, t2))] += 1
                    lines.append("%s TITLE %d %s -> %s" % (name, num, t, t2))
                elif v2 != v:
                    totals["VALUE"] += 1
                    kinds[("VALUE", t)] += 1
                    lines.append("%s VALUE %d %s: %s -> %s" % (name, num, t, v, v2))
                else:
                    totals["same"] += 1
        for num, nv in n.items():
            if num not in o:
                totals["NEW"] += 1
                kinds[("NEW", nv[0][0])] += 1
    with open(report, "w", encoding="utf-8") as out:
        out.write("# old: %s %s\n# new: %s %s\n" % (old_exe, old_mode, new_exe, new_mode))
        out.write("TOTALS: %s\n\n" % ", ".join("%s %d" % kv for kv in sorted(totals.items())))
        out.write("## By kind (count)\n")
        for (k, what), c in sorted(kinds.items(), key=lambda x: (x[0][0], -x[1])):
            out.write("%-6s %5d  %s\n" % (k, c, what))
        out.write("\n## Details\n")
        out.write("\n".join(lines) + "\n")
    print("TOTALS: %s" % ", ".join("%s %d" % kv for kv in sorted(totals.items())))


if __name__ == "__main__":
    main()
