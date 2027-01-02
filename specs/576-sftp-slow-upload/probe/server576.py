#!/usr/bin/env python3
"""Feature 576: the server of feature 575 (server575.py) with two more faults: exchanges at one exact moment.

    "swap_here": {"kind path": [local file, text]}   when that request comes, the local file is replaced by another one with this
                                                     text and the date of the old one, once
    "other_at": {path: [n, seed]}                    before its n-th open for reading the file is replaced by another one of the same size
"""
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "575-sftp-audit-defects", "probe"))
import server575 as s  # noqa: E402

s.FAULTS.update(swap_here={}, other_at={})
STEP = s.step


def step(kind, path):
    if kind + " " + path in s.F["swap_here"]:
        name, text = s.F["swap_here"].pop(kind + " " + path)
        old = os.stat(name)
        with open(name + ".other", "w") as f:
            f.write(text)
        os.utime(name + ".other", ns=(old.st_atime_ns, old.st_mtime_ns))
        os.replace(name + ".other", name)
    if kind == "open" and path in s.F["other_at"]:
        s.F["other_at"][path][0] -= 1
        if s.F["other_at"][path][0] == 0:
            with s.LOCK:
                old = s.TREE[path]
                s.TREE[path] = s.Node("f", s.content(len(old.data), s.F["other_at"][path][1]))
    STEP(kind, path)


s.step = step
if __name__ == "__main__":
    s.reset()
    KEY = s.paramiko.ECDSAKey.generate()
    s.listen(int(sys.argv[1]), lambda c: s.serve(c, KEY))
    s.listen(int(sys.argv[2]), s.control)
    while True:
        time.sleep(1)
