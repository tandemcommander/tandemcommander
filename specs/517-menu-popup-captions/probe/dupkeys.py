"""Measure: duplicate entry keys in committed .slt files (all languages).

Usage: python dupkeys.py <repo root> [<git rev>]
Without a rev the working tree is read; with one, `git show <rev>:<path>`.
"""
import subprocess
import sys
from collections import Counter, defaultdict
from pathlib import Path

root = Path(sys.argv[1])
rev = sys.argv[2] if len(sys.argv) > 2 else None
sys.path.insert(0, str(root / "tools"))
from translate.slt import parse  # noqa: E402

def files():
    if rev is None:
        return sorted((root / "translations").glob("*/*.slt"))
    out = subprocess.run(["git", "-C", str(root), "ls-tree", "-r", "--name-only", rev, "translations"],
                         capture_output=True, text=True, encoding="utf-8").stdout.split()
    return [p for p in out if p.endswith(".slt")]

def read(p):
    if rev is None:
        return Path(p).read_bytes()
    return subprocess.run(["git", "-C", str(root), "show", f"{rev}:{p}"], capture_output=True).stdout.replace(b"\r\n", b"\n").replace(b"\n", b"\r\n")

menus_broken = 0
other = Counter()
for p in files():
    text = read(p)
    slt = parse(text, str(p))
    rel = str(p).replace(str(root) + "\\", "").replace("\\", "/")
    for s in slt.sections:
        ids = Counter()
        for i, r in enumerate(s.rows):
            if s.kind == "DIALOG" and i == 0:
                continue
            ids[r.entry_id] += 1
        if s.kind == "MENU":
            pops = [r.text for r in s.rows if r.entry_id == 0]
            norm = {t.replace("&&", "\0").replace("&", "").replace("\0", "&").casefold().strip() for t in pops}
            if len(pops) > 1 and len(norm) == 1:
                menus_broken += 1
                print(f"MENU-SAME {rel} [MENU {s.number}] {len(pops)} popups all {pops[0]!r}")
            elif len(pops) > 1 and len(norm) < len(pops):
                print(f"MENU-REPEAT {rel} [MENU {s.number}] {pops}")
        for k, c in ids.items():
            if c > 1 and not (s.kind == "MENU" and k == 0):
                other[(s.kind, k)] += 1
                print(f"DUPID {rel} [{s.kind} {s.number}] id {k} x{c}")
print("menus with one caption on every popup:", menus_broken)
print("other duplicate ids:", sum(other.values()))
