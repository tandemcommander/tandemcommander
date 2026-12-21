"""FR-006 of feature 517: what changed in the committed translations between a base commit and the tree.

Every changed .slt row is classified: a menu popup (id 0) text/state, dialog geometry only (numbers
other than the state), or ANYTHING ELSE (a text or state of another entry - must be explained).
Also lists every changed `.origin` key whose kind changed for an entry that is not a popup.

Usage (repository root): python specs/517-menu-popup-captions/probe/scoped_diff.py <base commit>
"""

import json
import subprocess
import sys
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "tools"))
from translate.slt import parse  # noqa: E402


def show(rev, rel):
    r = subprocess.run(["git", "-C", str(ROOT), "show", f"{rev}:{rel}"], capture_output=True)
    return r.stdout.replace(b"\r\n", b"\n").replace(b"\n", b"\r\n") if r.returncode == 0 else None


def main():
    base = sys.argv[1]
    names = subprocess.run(["git", "-C", str(ROOT), "diff", "--name-only", base, "--", "translations"],
                           capture_output=True, text=True).stdout.split()
    counts = Counter()
    other = []
    for rel in names:
        if not rel.endswith(".slt"):
            continue
        old_b = show(base, rel)
        a = parse(old_b, rel)
        b = parse((ROOT / rel).read_bytes(), rel)
        if [(s.kind, s.number, len(s.rows)) for s in a.sections] != [(s.kind, s.number, len(s.rows)) for s in b.sections]:
            other.append(f"{rel}: structure differs")
            continue
        for sa, sb in zip(a.sections, b.sections):
            for i, (ra, rb) in enumerate(zip(sa.rows, sb.rows)):
                if ra.render() == rb.render():
                    continue
                if sa.kind == "MENU" and ra.entry_id == 0:
                    counts["popup"] += 1
                elif sa.kind == "DIALOG" and ra.text == rb.text and ra.state == rb.state:
                    counts["geometry"] += 1
                    counts["geometry " + rel.split("/")[1]] += 1
                else:
                    other.append(f"{rel} [{sa.kind} {sa.number}] row {i}: {ra.render()!r} -> {rb.render()!r}")
    for rel in names:
        if not rel.endswith(".origin"):
            continue
        old_b = show(base, rel)
        a = json.loads(old_b.decode("utf-8")) if old_b else {}
        b = json.loads((ROOT / rel).read_text(encoding="utf-8"))
        for k in sorted(set(a) | set(b)):
            if a.get(k) == b.get(k):
                continue
            if k.startswith("MENU:") and (k.split(":")[2] == "0" or k.split(":")[2].startswith("#popup")):
                counts["origin popup key"] += 1
            else:
                other.append(f"{rel} {k}: {a.get(k)} -> {b.get(k)}")
    print(dict(counts))
    for line in other:
        print("OTHER", line)
    print(f"other changes: {len(other)}")
    return 1 if other else 0


if __name__ == "__main__":
    raise SystemExit(main())
