"""Feature 549: adds to the test data of mkfix546.py a database, and a Git repository with a changed file.

    python -I mkdata549.py <data folder>"""
import os, struct, subprocess, sys
root = sys.argv[1]
name = "p\u0159\u00edli\u0161 \u65e5\u672c"
os.makedirs(os.path.join(root, "db"), exist_ok=True)
fields, rows = [("NAME", 12), ("CITY", 10)], [("Alpha", "Brno"), ("Beta", "Praha"), ("Gamma", "Plzen")]
rec = 1 + sum(n for _, n in fields)
with open(os.path.join(root, "db", name + ".dbf"), "wb") as f:
    f.write(struct.pack("<BBBBIHH20x", 3, 126, 12, 24, len(rows), 32 + 32 * len(fields) + 1, rec))
    for n, size in fields:
        f.write(struct.pack("<11sc4xBB14x", n.encode(), b"C", size, 0))
    f.write(b"\r" + b"".join(b" " + b"".join(v.encode().ljust(s) for v, (_, s) in zip(r, fields)) for r in rows) + b"\x1a")
g = os.path.join(root, "git")
os.makedirs(g, exist_ok=True)
run = lambda *a: subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@t", "-c", "commit.gpgsign=false", *a], cwd=g, check=True, capture_output=True)
run("init", "-b", "main")
open(os.path.join(g, "a.txt"), "w").write("one\n")
run("add", "-A"); run("commit", "-m", "first")
open(os.path.join(g, "a.txt"), "w").write("two\n")
